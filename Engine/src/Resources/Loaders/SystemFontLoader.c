#include "SystemFontLoader.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/FString.h"
#include "Resources/ResourceDef.h"
#include "Systems/ResourceSystem.h"
#include "Math/FMath.h"
#include "LoaderUtils.h"
#include "Containers/Vector.h"

#include "Platform/Filesystem.h"

typedef enum SystemFontFileType {
    SYSTEM_FONT_FILE_TYPE_NOT_FOUND,
    SYSTEM_FONT_FILE_TYPE_ASF,
    SYSTEM_FONT_FILE_TYPE_FONTCONFIG
} SystemFontFileType;

typedef struct SupportedSystemFontFiletype {
    char* Extension;
    SystemFontFileType Type;
    Bool8 IsBinary;
} SupportedSystemFontFiletype;

Bool8 ImportFontconfigFile(FileHandle* File, const char* TypePath, const char* OutAsfFilename, SystemFontResourceData* OutResource);
Bool8 ReadAsfFile(FileHandle* File, SystemFontResourceData* Data);
Bool8 WriteAsfFile(const char* OutAsfFilename, SystemFontResourceData* Resource);

Bool8 SystemFontLoaderLoad(struct ResourceLoader* Self, const char* Name, void* Parameters, Resource* OutResource) {
    (void)Parameters;
    if (!Self || !Name || !OutResource) {
        return false;
    }

    char* FormatString = "%s/%s/%s%s";
    FileHandle File;
    // Supported extensions. Note that these are in order of priority when looked up.
    // This is to prioritize the loading of a binary version of the system font, followed by
    // importing various types of system fonts to binary types, which would be loaded on the
    // next run.
    // TODO: Might be good to be able to specify an override to always import (i.e. skip
    // binary versions) for debug purposes.
#define SUPPORTED_FILETYPE_COUNT 2
    SupportedSystemFontFiletype SupportedFiletypes[SUPPORTED_FILETYPE_COUNT];
    SupportedFiletypes[0] = (SupportedSystemFontFiletype){".asf", SYSTEM_FONT_FILE_TYPE_ASF, true};
    SupportedFiletypes[1] = (SupportedSystemFontFiletype){".fontcfg", SYSTEM_FONT_FILE_TYPE_FONTCONFIG, false};
    char FullFilePath[512];
    SystemFontFileType Type = SYSTEM_FONT_FILE_TYPE_NOT_FOUND;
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

    if (Type == SYSTEM_FONT_FILE_TYPE_NOT_FOUND) {
        FLERROR("Unable to find system font of supported type called '%s'.", Name);
        return false;
    }

    OutResource->FullPath = StringDuplicate(FullFilePath);

    SystemFontResourceData ResourceData;

    Bool8 Result = false;
    switch (Type) {
        case SYSTEM_FONT_FILE_TYPE_FONTCONFIG: {
            // Generate the ksf filename.
            char AsfFileName[512];
            StringFormat(AsfFileName, "%s/%s/%s%s", ResourceSystemBasePath(), Self->TypePath, Name, ".asf");
            Result = ImportFontconfigFile(&File, Self->TypePath, AsfFileName, &ResourceData);
            break;
        }
        case SYSTEM_FONT_FILE_TYPE_ASF:
            Result = ReadAsfFile(&File, &ResourceData);
            break;
        case SYSTEM_FONT_FILE_TYPE_NOT_FOUND:
            FLERROR("Unable to find system font of supported type called '%s'.", Name);
            Result = false;
            break;
    }

    FilesystemClose(&File);

    if (!Result) {
        FLERROR("Failed to process system font file '%s'.", FullFilePath);
        OutResource->Data = 0;
        OutResource->DataSize = 0;
        return false;
    }

    OutResource->Data = FMAllocate(sizeof(SystemFontResourceData), MEMORY_TAG_RESOURCE);
    FMCopyMemory(OutResource->Data, &ResourceData, sizeof(SystemFontResourceData));
    OutResource->DataSize = sizeof(SystemFontResourceData);

    return true;
}

Bool8 ImportFontconfigFile(FileHandle* File, const char* TypePath, const char* OutAsfFilename, SystemFontResourceData* OutResource) {
    OutResource->Fonts = VectorCreate(SystemFontFace);
    OutResource->BinarySize = 0;
    OutResource->FontBinary = 0;

    // Read each line of the file.
    char LineBuffer[512] = "";
    char* Ptr = &LineBuffer[0];
    UInt64 LineLength = 0;
    UInt32 LineNumber = 1;
    while (FilesystemReadLine(File, 511, &Ptr, &LineLength)) {
        // Trim the string.
        char* Trimmed = StringTrim(LineBuffer);

        // Get the trimmed length.
        LineLength = StringLength(Trimmed);

        // Skip blank lines and comments.
        if (LineLength < 1 || Trimmed[0] == '#') {
            LineNumber++;
            continue;
        }

        // Split into var/value
        Int32 EqualIndex = StringIndexOf(Trimmed, '=');
        if (EqualIndex == -1) {
            FLWARN("Potential formatting issue found in file: '=' token not found. Skipping line %u.", LineNumber);
            LineNumber++;
            continue;
        }

        // Assume a max of 64 characters for the variable name.
        char RawVariableName[64];
        FMZeroMemory(RawVariableName, sizeof(char) * 64);
        StringMid(RawVariableName, Trimmed, 0, EqualIndex);
        char* TrimmedVariableName = StringTrim(RawVariableName);

        // Assume a max of 511-65 (446) for the max length of the value to account for the variable name and the '='.
        char RawValue[446];
        FMZeroMemory(RawValue, sizeof(char) * 446);
        StringMid(RawValue, Trimmed, EqualIndex + 1, -1);  // Read the rest of the line
        char* TrimmedValue = StringTrim(RawValue);

        // Process the variable.
        if (StringsEqualI(TrimmedVariableName, "version")) {
            // TODO: version
        } else if (StringsEqualI(TrimmedVariableName, "file")) {

            char* FormatString = "%s/%s/%s";
            char FullFilePath[512];
            StringFormat(FullFilePath, FormatString, ResourceSystemBasePath(), TypePath, TrimmedValue);

            // Open and read the font file as binary, and save into an allocated
            // buffer on the resource itself.
            FileHandle FontBinaryHandle;
            if (!FilesystemOpen(FullFilePath, FILE_MODE_READ, true, &FontBinaryHandle)) {
                FLERROR("Unable to open binary font file. Load process failed.");
                return false;
            }
            UInt64 FileSize;
            if (!FilesystemSize(&FontBinaryHandle, &FileSize)) {
                FLERROR("Unable to get file size of binary font file. Load process failed.");
                return false;
            }
            OutResource->FontBinary = FMAllocate(FileSize, MEMORY_TAG_RESOURCE);
            if (!FilesystemReadAllBytes(&FontBinaryHandle, OutResource->FontBinary, &OutResource->BinarySize)) {
                FLERROR("Unable to perform binary read on font file. Load process failed.");
                return false;
            }

            // Might still work anyway, so continue.
            if (OutResource->BinarySize != FileSize) {
                FLWARN("Mismatch between filesize and bytes read in font file. File may be corrupt.");
            }

            FilesystemClose(&FontBinaryHandle);
        } else if (StringsEqualI(TrimmedVariableName, "face")) {
            // Read in the font face and store it for later.
            SystemFontFace NewFace;
            StringNcopy(NewFace.Name, TrimmedValue, 255);
            VectorAppend(OutResource->Fonts, NewFace);
        }

        // Clear the line buffer.
        FMZeroMemory(LineBuffer, sizeof(char) * 512);
        LineNumber++;
    }

    FilesystemClose(File);

    // Check here to make sure a binary was loaded, and at least one font face was found.
    if (!OutResource->FontBinary || VectorSize(OutResource->Fonts) < 1) {
        FLERROR("Font configuration did not provide a binary and at least one font face. Load process failed.");
        return false;
    }

    return WriteAsfFile(OutAsfFilename, OutResource);
}


Bool8 ReadAsfFile(FileHandle* File, SystemFontResourceData* Data) {
    FMZeroMemory(Data, sizeof(SystemFontResourceData));

    UInt64 BytesRead = 0;
    UInt32 ReadSize = 0;

    // Read the resource header first.
    ResourceHeader Header;
    ReadSize = sizeof(ResourceHeader);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Header, &BytesRead), File);

    // Verify header contents.
    if (Header.MagicNumber != RESOURCE_MAGIC && Header.ResourceType == RESOURCE_TYPE_SYSTEM_FONT) {
        FLERROR("ASF file header is invalid and cannot be read.");
        FilesystemClose(File);
        return false;
    }

    // TODO: read in/process file version.

    // Size of font binary.
    ReadSize = sizeof(UInt64);
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->BinarySize, &BytesRead), File);

    // The font binary itself
    ReadSize = Data->BinarySize;
    CloseIfFailed(FilesystemRead(File, ReadSize, &Data->FontBinary, &BytesRead), File);

    // The number of fonts
    UInt32 FontCount = VectorSize(Data->Fonts);
    ReadSize = sizeof(UInt32);
    CloseIfFailed(FilesystemRead(File, ReadSize, &FontCount, &BytesRead), File);

    // Iterate faces metadata and read that as well.
    for (UInt32 i = 0; i < FontCount; ++i) {
        // Length of face name string.
        UInt32 FaceLength = StringLength(Data->Fonts[i].Name);
        ReadSize = sizeof(UInt32);
        CloseIfFailed(FilesystemRead(File, ReadSize, &FaceLength, &BytesRead), File);

        // Face string.
        ReadSize = sizeof(char) * FaceLength + 1;
        CloseIfFailed(FilesystemRead(File, ReadSize, Data->Fonts[i].Name, &BytesRead), File);
    }

    return true;
}

Bool8 WriteAsfFile(const char* OutAsfFilename, SystemFontResourceData* Resource) {
    // TODO: Implement binary system font.
    (void)OutAsfFilename;
    (void)Resource;
    return true;
}


void SystemFontLoaderUnload(struct ResourceLoader* Self, Resource* Resource) {
    if (Self && Resource) {
        SystemFontResourceData* Data = (SystemFontResourceData*)Resource->Data;
        if (Data->Fonts) {
            VectorDestroy(Data->Fonts);
            Data->Fonts = 0;
        }

        if (Data->FontBinary) {
            FMFree(Data->FontBinary, Data->BinarySize, MEMORY_TAG_RESOURCE);
            Data->FontBinary = 0;
            Data->BinarySize = 0;
        }
    }
}

ResourceLoader SystemFontResourceLoaderCreate() {
    ResourceLoader Loader;
    Loader.Type = RESOURCE_TYPE_SYSTEM_FONT;
    Loader.CustomType = 0;
    Loader.Load = SystemFontLoaderLoad;
    Loader.Unload = SystemFontLoaderUnload;
    Loader.TypePath = "Fonts";

    return Loader;
}