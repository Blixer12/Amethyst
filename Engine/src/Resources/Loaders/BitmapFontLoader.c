#include "BitmapFontLoader.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/FString.h"
#include "Resources/ResourceDef.h"
#include "Systems/ResourceSystem.h"

#include "LoaderUtils.h"

#include "Platform/Filesystem.h"

#include <stdio.h>  //sscanf

typedef enum BitmapFontFileType {
    BITMAP_FONT_FILE_TYPE_NOT_FOUND,
    BITMAP_FONT_FILE_TYPE_ABF,
    BITMAP_FONT_FILE_TYPE_FNT
} BitmapFontFileType;

typedef struct SupportedBitmapFontFiletype {
    char* Extension;
    BitmapFontFileType Type;
    Bool8 IsBinary;
} SupportedBitmapFontFiletype;

static Bool8 ImportFntFile(FileHandle* FntFile, const char* OutABFFilename, BitmapFontResourceData* OutData);
static Bool8 ReadABFFile(FileHandle* ABFFile, BitmapFontResourceData* Data);
static Bool8 WriteABFFile(const char* Path, BitmapFontResourceData* Data);

Bool8 BitmapFontLoaderLoad(struct ResourceLoader* Self, const char* Name, void* Parameters, Resource* OutResource) {
    (void)Parameters;
    if (!Self || !Name || !OutResource) {
        return false;
    }

    char* FormatString = "%s/%s/%s%s";
    FileHandle File;
// Supported extensions. Note that these are in order of priority when looked up.
// This is to prioritize the loading of a binary version of the bitmap font, followed by
// importing various types of bitmap fonts to binary types, which would be loaded on the
// next run.
// TODO: Might be good to be able to specify an override to always import (i.e. skip
// binary versions) for debug purposes.
#define SUPPORTED_FILETYPE_COUNT 2
    SupportedBitmapFontFiletype SupportedFiletypes[SUPPORTED_FILETYPE_COUNT];
    SupportedFiletypes[0] = (SupportedBitmapFontFiletype){".abf", BITMAP_FONT_FILE_TYPE_ABF, true};
    SupportedFiletypes[1] = (SupportedBitmapFontFiletype){".fnt", BITMAP_FONT_FILE_TYPE_FNT, false};

    char FullFilePath[512];
    BitmapFontFileType Type = BITMAP_FONT_FILE_TYPE_NOT_FOUND;
    // Try each supported extension.
    for (UInt32 i = 0; i < SUPPORTED_FILETYPE_COUNT; ++i) {
        StringFormat(FullFilePath, FormatString, ResourceSystemBasePath(), Self->TypePath, Name, SupportedFiletypes[i].Extension);
        // If the file exists, open it and stop looking.
        if (FilesystemExists(FullFilePath)) {
            if (FilesystemOpen(FullFilePath, FILE_MODE_READ, SupportedFiletypes[i].IsBinary, &File)) {
                Type = SupportedFiletypes[i].Type;
                break;
            }
        }
    }

    if (Type == BITMAP_FONT_FILE_TYPE_NOT_FOUND) {
        FLERROR("Unable to find bitmap font of supported type called '%s'.", Name);
        return false;
    }

    OutResource->FullPath = StringDuplicate(FullFilePath);

    BitmapFontResourceData ResourceData;
    ResourceData.Font.Type = FONT_TYPE_BITMAP;

    Bool8 Result = false;
    switch (Type) {
        case BITMAP_FONT_FILE_TYPE_FNT: {
            // Generate the KBF filename.
            char ABFFileName[512];
            StringFormat(ABFFileName, "%s/%s/%s%s", ResourceSystemBasePath(), Self->TypePath, Name, ".abf");
            Result = ImportFntFile(&File, ABFFileName, &ResourceData);
            break;
        }
        case BITMAP_FONT_FILE_TYPE_ABF:
            Result = ReadABFFile(&File, &ResourceData);
            break;
        case BITMAP_FONT_FILE_TYPE_NOT_FOUND:
            FLERROR("Unable to find bitmap font of supported type called '%s'.", Name);
            Result = false;
            break;
    }

    FilesystemClose(&File);

    if (!Result) {
        FLERROR("Failed to process bitmap font file '%s'.", FullFilePath);
        StringFree(OutResource->FullPath);
        OutResource->Data = 0;
        OutResource->DataSize = 0;
        return false;
    }

    OutResource->Data = FMAllocate(sizeof(BitmapFontResourceData), MEMORY_TAG_RESOURCE);
    FMCopyMemory(OutResource->Data, &ResourceData, sizeof(BitmapFontResourceData));
    OutResource->DataSize = sizeof(BitmapFontResourceData);

    return true;
}

void BitmapFontLoaderUnload(struct ResourceLoader* Self, Resource* Resource) {
    if (Self && Resource) {
        if (Resource->Data) {
            BitmapFontResourceData* Data = (BitmapFontResourceData*)Resource->Data;
            if (Data->Font.GlyphCount && Data->Font.Glyphs) {
                FMFree(Data->Font.Glyphs, sizeof(FontGlyph) * Data->Font.GlyphCount, MEMORY_TAG_ARRAY);
                Data->Font.Glyphs = 0;
            }

            if (Data->Font.KerningCount && Data->Font.Kernings) {
                FMFree(Data->Font.Kernings, sizeof(FontKerning) * Data->Font.KerningCount, MEMORY_TAG_ARRAY);
                Data->Font.Kernings = 0;
            }

            if (Data->PageCount && Data->Pages) {
                FMFree(Data->Pages, sizeof(BitmapFontPage) * Data->PageCount, MEMORY_TAG_ARRAY);
                Data->Pages = 0;
            }

            FMFree(Resource->Data, sizeof(BitmapFontResourceData), MEMORY_TAG_RESOURCE);
            Resource->Data = 0;
            Resource->DataSize = 0;
            Resource->LoaderID = InvalidID;

            if (Resource->FullPath) {
                UInt32 Length = StringLength(Resource->FullPath);
                FMFree(Resource->FullPath, sizeof(char) * Length, MEMORY_TAG_STRING);
                Resource->FullPath = 0;
            }
        }
    }
}

#define VerifyLine(LineType, LineNumber, Expected, Actual)                                                                                       \
    if (Actual != Expected) {                                                                                                                    \
        FLERROR("Error in file format reading type '%s', line %u. Expected %d element(s) but read %d.", LineType, LineNumber, Expected, Actual); \
        return false;                                                                                                                            \
    }

static Bool8 ImportFntFile(FileHandle* FntFile, const char* OutABFFilename, BitmapFontResourceData* OutData) {
    FMZeroMemory(OutData, sizeof(BitmapFontResourceData));
    char LineBuffer[512] = "";
    char* Ptr = &LineBuffer[0];
    UInt64 LineLength = 0;
    UInt32 LineNumber = 0;
    UInt32 GlyphsRead = 0;
    UInt8 PagesRead = 0;
    UInt32 KerningsRead = 0;
    while (true) {
        ++LineNumber; // Increment the number right away, since most text editors' line display is 1-indexed.

        if (!FilesystemReadLine(FntFile, 511, &Ptr, &LineLength)) {
            break;
        }

        // Skip blank lines.
        if (LineLength < 1) {
            continue;
        }

        char FirstChar = LineBuffer[0];
        switch (FirstChar) {
             case 'i': {
                // 'info' line

                // NOTE: only extract the face and size, ignore the rest.
                Int32 ElementsRead = sscanf(
                    LineBuffer,
                    "info face=\"%[^\"]\" size=%u",
                    OutData->Font.Face,
                    &OutData->Font.Size);
                VerifyLine("info", LineNumber, 2, ElementsRead);
                break;
            }

            case 'c': {
                // 'common', 'char' or 'chars' line
                if (LineBuffer[1] == 'o') {
                    // common
                    Int32 ElementsRead = sscanf(
                        LineBuffer,
                        "common lineHeight=%d base=%u scaleW=%d scaleH=%d pages=%d",  // ignore everything else.
                        &OutData->Font.LineHeight,
                        &OutData->Font.Baseline,
                        &OutData->Font.AtlasSizeX,
                        &OutData->Font.AtlasSizeY,
                        &OutData->PageCount);
                    
                    VerifyLine("common", LineNumber, 5, ElementsRead);
                    
                    // Allocate the pages array.
                    if (OutData->PageCount > 0) {
                        if (!OutData->Pages) {
                            OutData->Pages = FMAllocate(sizeof(BitmapFontPage) * OutData->PageCount, MEMORY_TAG_ARRAY);
                        }
                    } else {
                        FLERROR("Pages is 0, which should not be possible. Font file reading aborted.");
                        return false;
                    }
                } else if (LineBuffer[1] == 'h') {
                    if (LineBuffer[4] == 's') {
                        // chars line
                        Int32 ElementsRead = sscanf(LineBuffer, "chars count=%u", &OutData->Font.GlyphCount);
                        VerifyLine("chars", LineNumber, 1, ElementsRead);
                    
                        // Allocate the glyphs array.
                        if (OutData->Font.GlyphCount > 0) {
                            if (!OutData->Font.Glyphs) {
                                OutData->Font.Glyphs = FMAllocate(sizeof(FontGlyph) * OutData->Font.GlyphCount, MEMORY_TAG_ARRAY);
                            }
                        } else {
                            FLERROR("Glyph count is 0, which should not be possible. Font file reading aborted.");
                            return false;
                        }
                    } else {
                        // Assume 'char' line
                        FontGlyph* Glyph = &OutData->Font.Glyphs[GlyphsRead];
                    
                        Int32 ElementsRead = sscanf(
                            LineBuffer,
                            "char id=%d x=%hu y=%hu width=%hu height=%hu xoffset=%hd yoffset=%hd xadvance=%hd page=%hhu chnl=%*u",
                            &Glyph->Codepoint,
                            &Glyph->X,
                            &Glyph->Y,
                            &Glyph->Width,
                            &Glyph->Height,
                            &Glyph->XOffset,
                            &Glyph->YOffset,
                            &Glyph->XAdvance,
                            &Glyph->PageID);
                        
                        VerifyLine("char", LineNumber, 9, ElementsRead);
                        
                        GlyphsRead++;
                    }
                } else {
                    // invalid, ignore
                }
                break;
            }
            case 'p': {
                // 'page' line
                BitmapFontPage* Page = &OutData->Pages[PagesRead];
                Int32 ElementsRead = sscanf(
                    LineBuffer,
                    "page id=%hhi file=\"%[^\"]\"",
                    &Page->ID,
                    Page->File);
                
                // Strip the extension.
                StringFilenameNoExtensionFromPath(Page->File, Page->File);
                
                VerifyLine("page", LineNumber, 2, ElementsRead);
                
                break;
            }
            case 'k': {
                // 'kernings' or 'kerning' line
                if (LineBuffer[7] == 's') {
                    // Kernings
                    Int32 ElementsRead = sscanf(LineBuffer, "kernings count=%u", &OutData->Font.KerningCount);
                
                    VerifyLine("kernings", LineNumber, 1, ElementsRead);
                
                    // Allocate kernings array
                    if (!OutData->Font.Kernings) {
                        OutData->Font.Kernings = FMAllocate(sizeof(FontKerning) * OutData->Font.KerningCount, MEMORY_TAG_ARRAY);
                    }
                } else if (LineBuffer[7] == ' ') {
                    // Kerning record
                    FontKerning* Kerning = &OutData->Font.Kernings[KerningsRead];
                    Int32 ElementsRead = sscanf(
                        LineBuffer,
                        "kerning first=%i  second=%i amount=%hi",
                        &Kerning->Codepoint0,
                        &Kerning->Codepoint1,
                        &Kerning->Amount);
                    
                    VerifyLine("kerning", LineNumber, 3, ElementsRead);
                }
                break;
            }
            default:
                // Skip the line.
                break;
        }
    }

    return WriteABFFile(OutABFFilename, OutData);
}

static Bool8 ReadABFFile(FileHandle* File, BitmapFontResourceData* Data) {
    FMZeroMemory(Data, sizeof(BitmapFontResourceData));

    UInt64 BytesRead = 0;
    UInt32 ReadSize = 0;

    // Read the resource header first.
    ResourceHeader Header;
    ReadSize = sizeof(ResourceHeader);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Header, &BytesRead), File);

    // Verify header contents.
    if (Header.MagicNumber != RESOURCE_MAGIC && Header.ResourceType == RESOURCE_TYPE_BITMAP_FONT) {
        FLERROR("ABF file header is invalid and cannot be read.");
        FilesystemClose(File);
        return false;
    }

    // TODO: read in/process file version.

    // Length of face string.
    UInt32 FaceLength;
    ReadSize = sizeof(UInt32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &FaceLength, &BytesRead), File);

    // Face string.
    ReadSize = sizeof(char) * FaceLength + 1;
    CloseIfFailed(FilesystemRead(File, ReadSize, Data->Font.Face, &BytesRead), File);
    // Ensure zero-termination
    Data->Font.Face[FaceLength] = 0;

    // Font size
    ReadSize = sizeof(UInt32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->Font.Size, &BytesRead), File);

    // Line height
    ReadSize = sizeof(Int32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->Font.LineHeight, &BytesRead), File);

    // Baseline
    ReadSize = sizeof(Int32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->Font.Baseline, &BytesRead), File);

    // scale x
    ReadSize = sizeof(Int32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->Font.AtlasSizeX, &BytesRead), File);

    // scale y
    ReadSize = sizeof(Int32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->Font.AtlasSizeY, &BytesRead), File);

    // page count
    ReadSize = sizeof(UInt32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->PageCount, &BytesRead), File);

    // Allocate pages array
    Data->Pages = FMAllocate(sizeof(BitmapFontPage) * Data->PageCount, MEMORY_TAG_ARRAY);

    // Read pages
    for (UInt32 i = 0; i < Data->PageCount; ++i) {
        // Page id
        ReadSize = sizeof(Int8);
        CloseIfFailed(FilesystemRead(File, ReadSize, &Data->Pages[i].ID, &BytesRead), File);

        // File name length
        UInt32 FilenameLength = StringLength(Data->Pages[i].File) + 1;
        ReadSize = sizeof(UInt32);
        CloseIfFailed(FilesystemRead(File, ReadSize, &FilenameLength, &BytesRead), File);

        // The file name
        ReadSize = sizeof(char) * FilenameLength + 1;
        CloseIfFailed(FilesystemRead(File, ReadSize, Data->Pages[i].File, &BytesRead), File);
        // Ensure zero-termination.
        Data->Pages[i].File[FilenameLength] = 0;
    }

    // Glyph count
    ReadSize = sizeof(UInt32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->Font.GlyphCount, &BytesRead), File);

    // Allocate glyphs array
    Data->Font.Glyphs = FMAllocate(sizeof(FontGlyph) * Data->Font.GlyphCount, MEMORY_TAG_ARRAY);

    // Read glyphs. These don't contain any strings, so can just read in the entire block.
    ReadSize = sizeof(FontGlyph) * Data->Font.GlyphCount;
    CloseIfFailed(FilesystemRead(File, ReadSize, Data->Font.Glyphs, &BytesRead), File);

    // Kerning Count
    ReadSize = sizeof(UInt32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->Font.KerningCount, &BytesRead), File);

    // It's possible to have a font with no kernings. If this is the
    // case, nothing can be read. This is also why this is done last.
    if (Data->Font.KerningCount > 0) {
        // Allocate kernings array
        Data->Font.Kernings = FMAllocate(sizeof(FontGlyph) * Data->Font.KerningCount, MEMORY_TAG_ARRAY);

        // No strings for kernings, so read the entire block.
        ReadSize = sizeof(FontKerning) * Data->Font.KerningCount;
        CloseIfFailed(FilesystemRead(File, ReadSize, Data->Font.Kernings, &BytesRead), File);
    }

    // Done, close the file.
    FilesystemClose(File);

    return true;
}

static Bool8 WriteABFFile(const char* Path, BitmapFontResourceData* Data) {
    // Header info first
    FileHandle File;
    if (!FilesystemOpen(Path, FILE_MODE_WRITE, true, &File)) {
        FLERROR("Failed to open file for writing: %s", Path);
        return false;
    }

    UInt64 BytesWritten = 0;
    UInt32 WriteSize = 0;

    // Write the resource header first.
    ResourceHeader Header;
    Header.MagicNumber = RESOURCE_MAGIC;
    Header.ResourceType = RESOURCE_TYPE_BITMAP_FONT;
    Header.Version = 0x01U;  // Version 1 for now.
    Header.Reserved = 0;
    WriteSize = sizeof(ResourceHeader);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Header, &BytesWritten), &File);

    // Length of face string.
    UInt32 FaceLength = StringLength(Data->Font.Face);
    WriteSize = sizeof(UInt32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &FaceLength, &BytesWritten), &File);

    // Face string.
    WriteSize = sizeof(char) * FaceLength + 1;
    CloseIfFailed(FilesystemWrite(&File, WriteSize, Data->Font.Face, &BytesWritten), &File);

    // Font size
    WriteSize = sizeof(UInt32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->Font.Size, &BytesWritten), &File);

    // Line height
    WriteSize = sizeof(Int32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->Font.LineHeight, &BytesWritten), &File);

    // Baseline
    WriteSize = sizeof(Int32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->Font.Baseline, &BytesWritten), &File);

    // scale x
    WriteSize = sizeof(Int32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->Font.AtlasSizeX, &BytesWritten), &File);

    // scale y
    WriteSize = sizeof(Int32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->Font.AtlasSizeY, &BytesWritten), &File);

    // page count
    WriteSize = sizeof(UInt32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->PageCount, &BytesWritten), &File);

    // Write pages
    for (UInt32 i = 0; i < Data->PageCount; ++i) {
        // Page id
        WriteSize = sizeof(Int8);
        CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->Pages[i].ID, &BytesWritten), &File);

        // File name length
        UInt32 FilenameLength = StringLength(Data->Pages[i].File) + 1;
        WriteSize = sizeof(UInt32);
        CloseIfFailed(FilesystemWrite(&File, WriteSize, &FilenameLength, &BytesWritten), &File);

        // The file name
        WriteSize = sizeof(char) * FilenameLength + 1;
        CloseIfFailed(FilesystemWrite(&File, WriteSize, Data->Pages[i].File, &BytesWritten), &File);
    }

    // Glyph count
    WriteSize = sizeof(UInt32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->Font.GlyphCount, &BytesWritten), &File);

    // Write glyphs. These don't contain any strings, so can just write out the entire block.
    WriteSize = sizeof(FontGlyph) * Data->Font.GlyphCount;
    CloseIfFailed(FilesystemWrite(&File, WriteSize, Data->Font.Glyphs, &BytesWritten), &File);

    // Kerning Count
    WriteSize = sizeof(UInt32);
    CloseIfFailed(FilesystemWrite(&File, WriteSize, &Data->Font.KerningCount, &BytesWritten), &File);

    // It's possible to have a font with no kernings. If this is the
    // case, nothing can be written. This is also why this is done last.
    if (Data->Font.KerningCount > 0) {
        // No strings for kernings, so write the entire block.
        WriteSize = sizeof(FontKerning) * Data->Font.KerningCount;
        CloseIfFailed(FilesystemWrite(&File, WriteSize, Data->Font.Kernings, &BytesWritten), &File);
    }

    // Done, close the file.
    FilesystemClose(&File);

    return true;
}

ResourceLoader BitmapFontResourceLoaderCreate() {
    ResourceLoader Loader;
    Loader.Type = RESOURCE_TYPE_BITMAP_FONT;
    Loader.CustomType = 0;
    Loader.Load = BitmapFontLoaderLoad;
    Loader.Unload = BitmapFontLoaderUnload;
    Loader.TypePath = "Fonts";

    return Loader;
}