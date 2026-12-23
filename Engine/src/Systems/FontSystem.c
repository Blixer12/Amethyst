#include "FontSystem.h"

#include "Core/Memory.h"
#include "Core/Logger.h"
#include "Core/FString.h"
#include "Containers/Vector.h"
#include "Containers/Hashtable.h"

#include "Defines.h"
#include "Resources/ResourceDef.h"
#include "Resources/UIText.h"
#include "Renderer/CrystalFrontend.h"
#include "Systems/TextureSystem.h"
#include "Systems/ResourceSystem.h"

// for system fonts (ttf)
#define STB_TRUETYPE_IMPLEMENTATION
#include "Vendor/StbTruetype.h"

typedef struct BitmapFontInternalData {
    Resource LoadedResource;
    // Casted pointer to resource data for convenience.
    BitmapFontResourceData* ResourceData;
} BitmapFontInternalData;

typedef struct SystemFontVariantData {
    // Vector
    Int32* Codepoints;
    Float32 Scale;
} SystemFontVariantData;

typedef struct BitmapFontLookup {
    UInt16 ID;
    UInt16 ReferenceCount;
    BitmapFontInternalData Font;
} BitmapFontLookup;

typedef struct SystemFontLookup {
    UInt16 ID;
    UInt16 ReferenceCount;
    // Vector
    FontData* SizeVariants;
    // A copy of all this is kept for each for convenience.
    UInt64 BinarySize;
    char* Face;
    void* FontBinary;
    Int32 Offset;
    Int32 Index;
    stbtt_fontinfo Info;
} SystemFontLookup;

typedef struct FontSystemState {
    FontSystemConfig Config;
    Hashtable BitmapFontLookup;
    Hashtable SystemFontLookup;
    BitmapFontLookup* BitmapFonts;
    SystemFontLookup* SystemFonts;
    void* BitmapHashtableBlock;
    void* SystemHashtableBlock;
} FontSystemState;

Bool8 SetupFontData(FontData* Font);
void CleanupFontData(FontData* Font);
Bool8 CreateSystemFontVariant(SystemFontLookup* Lookup, UInt16 Size, const char* FontName, FontData* OutVariant);
Bool8 RebuildSystemFontVariantAtlas(SystemFontLookup* Lookup, FontData* Variant);
Bool8 VerifySystemFontSizeVariant(SystemFontLookup* Lookup, FontData* Variant, const char* Text);

static FontSystemState* StatePtr;

Bool8 FontSystemInitialize(UInt64* MemoryRequirement, void* Memory, FontSystemConfig* Config) {
    if (Config->MaxBitmapFontCount == 0 || Config->MaxSystemFontCount == 0) {
        FLFATAL("FontSystemInitialize - Config.MaxBitmapFontCount and Config.MaxSystemFontCount must be greater than 0.");
        return false;
    }

    // Block of memory will contain state structure, then blocks for arrays, then blocks for hashtables.
    UInt64 StructRequirement = sizeof(FontSystemState);
    UInt64 BmpArrayRequirement = sizeof(BitmapFontLookup) * Config->MaxBitmapFontCount;
    UInt64 SysArrayRequirement = sizeof(SystemFontLookup) * Config->MaxSystemFontCount;
    UInt64 BmpHashtableRequirement = sizeof(UInt16) * Config->MaxBitmapFontCount;
    UInt64 SysHashtableRequirement = sizeof(UInt16) * Config->MaxSystemFontCount;
    *MemoryRequirement = StructRequirement + BmpArrayRequirement + SysArrayRequirement + BmpHashtableRequirement + SysHashtableRequirement;

    if (!Memory) {
        return true;
    }

    StatePtr = (FontSystemState*)Memory;
    StatePtr->Config = *Config;

    // The array blocks are after the state. Already allocated, so just set the pointer.
    void* BmpArrayBlock = (void*)(((UInt8*)Memory) + StructRequirement);
    void* SysArrayBlock = (void*)(((UInt8*)BmpArrayBlock) + BmpArrayRequirement);

    StatePtr->BitmapFonts = BmpArrayBlock;
    StatePtr->SystemFonts = SysArrayBlock;

    // Hashtable blocks are after arrays.
    void* BmpHashtableBlock = (void*)(((UInt8*)SysArrayBlock) + SysArrayRequirement);
    void* SysHashtableBlock = (void*)(((UInt8*)BmpHashtableBlock) + BmpHashtableRequirement);

    // Create hashtables for font lookups.
    HashtableCreate(sizeof(UInt16), StatePtr->Config.MaxBitmapFontCount, BmpHashtableBlock, false, &StatePtr->BitmapFontLookup);
    HashtableCreate(sizeof(UInt16), StatePtr->Config.MaxSystemFontCount, SysHashtableBlock, false, &StatePtr->SystemFontLookup);

    // Fill both hashtables with invalid references to use as a default.
    UInt16 InvalidID = InvalidIDUInt16;
    HashtableFill(&StatePtr->BitmapFontLookup, &InvalidID);
    HashtableFill(&StatePtr->SystemFontLookup, &InvalidID);

    // Invalidate all entries in both arrays.
    UInt32 Count = StatePtr->Config.MaxBitmapFontCount;
    for (UInt32 i = 0; i < Count; ++i) {
        StatePtr->BitmapFonts[i].ID = InvalidIDUInt16;
        StatePtr->BitmapFonts[i].ReferenceCount = 0;
    }

    Count = StatePtr->Config.MaxSystemFontCount;
    for (UInt32 i = 0; i < Count; ++i) {
        StatePtr->SystemFonts[i].ID = InvalidIDUInt16;
        StatePtr->SystemFonts[i].ReferenceCount = 0;
    }

    // Load up any default fonts.
    // Bitmap fonts.
    for (UInt32 i = 0; i < StatePtr->Config.DefaultBitmapFontCount; ++i) {
        if (!FontSystemLoadBitmapFont(&StatePtr->Config.BitmapFontConfigs[i])) {
            FLERROR("Failed to load bitmap font: %s", StatePtr->Config.BitmapFontConfigs[i].Name);
        }
    }
    // System fonts.
    for (UInt32 i = 0; i < StatePtr->Config.DefaultSystemFontCount; ++i) {
        if (!FontSystemLoadSystemFont(&StatePtr->Config.SystemFontConfigs[i])) {
            FLERROR("Failed to load system font: %s", StatePtr->Config.SystemFontConfigs[i].Name);
        }
    }

    return true;
}

void FontSystemShutdown(void* Memory) {
    if (Memory) {
        // Cleanup bitmap fonts.
        for (UInt16 i = 0; i < StatePtr->Config.MaxBitmapFontCount; ++i) {
            if (StatePtr->BitmapFonts[i].ID != InvalidIDUInt16) {
                FontData* Data = &StatePtr->BitmapFonts[i].Font.ResourceData->Font;
                CleanupFontData(Data);
                StatePtr->BitmapFonts[i].ID = InvalidIDUInt16;
            }
        }

        // Cleanup system fonts.
        for (UInt16 i = 0; i < StatePtr->Config.MaxSystemFontCount; ++i) {
            if (StatePtr->SystemFonts[i].ID != InvalidIDUInt16) {
                // Cleanup each variant.
                UInt32 VariantCount = VectorSize(StatePtr->SystemFonts[i].SizeVariants);
                for (UInt32 j = 0; j < VariantCount; ++j) {
                    FontData* Data = &StatePtr->SystemFonts[i].SizeVariants[j];
                    CleanupFontData(Data);
                }
                StatePtr->BitmapFonts[i].ID = InvalidIDUInt16;

                VectorDestroy(StatePtr->SystemFonts[i].SizeVariants);
                StatePtr->SystemFonts[i].SizeVariants = 0;
            }
        }
    }
}

Bool8 FontSystemLoadSystemFont(SystemFontConfig* Config) {
    // For system fonts, they can actually contain multiple fonts. For this reason,
    // a copy of the resource's data will be held in each resulting variant, and the
    // resource itself will be released.
    Resource LoadedResource;
    if (!ResourceSystemLoad(Config->ResourceName, RESOURCE_TYPE_SYSTEM_FONT, 0, &LoadedResource)) {
        FLERROR("Failed to load system font.");
        return false;
    }

    // Keep a casted pointer to the resource data for convenience.
    SystemFontResourceData* ResourceData = (SystemFontResourceData*)LoadedResource.Data;

    // Loop through the faces and create one lookup for each, as well as a default size
    // variant for each lookup.
    UInt32 FontFaceCount = VectorSize(ResourceData->Fonts);
    for (UInt32 i = 0; i < FontFaceCount; ++i) {
        SystemFontFace* Face = &ResourceData->Fonts[i];
        
        // Make sure a font with this name doesn't already exist.
        UInt16 ID = InvalidIDUInt16;
        if (!HashtableGet(&StatePtr->SystemFontLookup, Face->Name, &ID)) {
            FLERROR("Hashtable lookup failed. Font will not be loaded.");
            return false;
        }
        if (ID != InvalidIDUInt16) {
            FLWARN("A font named '%s' already exists and will not be loaded again.", Config->Name);
            // Not a hard error, return success since it already exists and can be used.
            return true;
        }

        // Get a new id
        for (UInt16 j = 0; j < StatePtr->Config.MaxSystemFontCount; ++j) {
            if (StatePtr->SystemFonts[j].ID == InvalidIDUInt16) {
                ID = j;
                break;
            }
        }
        if (ID == InvalidIDUInt16) {
            FLERROR("No space left to allocate a new font. Increase maximum number allowed in font system config.");
            return false;
        }

        // Obtain the lookup.
        SystemFontLookup* Lookup = &StatePtr->SystemFonts[ID];
        Lookup->BinarySize = ResourceData->BinarySize;
        Lookup->FontBinary = ResourceData->FontBinary;
        Lookup->Face = StringDuplicate(Face->Name);
        Lookup->Index = i;
        // To hold the size variants.
        Lookup->SizeVariants = VectorCreate(FontData);

        // The offset
        Lookup->Offset = stbtt_GetFontOffsetForIndex(Lookup->FontBinary, i);
        Int32 Result = stbtt_InitFont(&Lookup->Info, Lookup->FontBinary, Lookup->Offset);
        if (Result == 0) {
            // Zero indicates failure.
            FLERROR("Failed to init system font %s at index %i.", LoadedResource.FullPath, i);
            return false;
        }

        // Create a default size variant.
        FontData Variant;
        if (!CreateSystemFontVariant(Lookup, Config->DefaultSize, Face->Name, &Variant)) {
            FLERROR("Failed to create variant: %s, index %i", Face->Name, i);
            continue;
        }

        // Also perform setup for the variant
        if (!SetupFontData(&Variant)) {
            FLERROR("Failed to setup font data");
            continue;
        }

        // Add to the lookup's size variants.
        VectorAppend(Lookup->SizeVariants, Variant);

        // Set the entry id here last before updating the hashtable.
        Lookup->ID = ID;
        if (!HashtableSet(&StatePtr->SystemFontLookup, Face->Name, &ID)) {
            FLERROR("Hashtable set failed on font load.");
            return false;
        }
    }

    return true;
}

Bool8 FontSystemLoadBitmapFont(BitmapFontConfig* Config) {
    // Make sure a font with this name doesn't already exist.
    UInt16 ID = InvalidIDUInt16;
    if (!HashtableGet(&StatePtr->BitmapFontLookup, Config->Name, &ID)) {
        FLERROR("Hashtable lookup failed. Font will not be loaded.");
        return false;
    }
    if (ID != InvalidIDUInt16) {
        FLWARN("A font named '%s' already exists and will not be loaded again.", Config->Name);
        // Not a hard error, return success since it already exists and can be used.
        return true;
    }

    // Get a new id
    for (UInt16 i = 0; i < StatePtr->Config.MaxBitmapFontCount; ++i) {
        if (StatePtr->BitmapFonts[i].ID == InvalidIDUInt16) {
            ID = i;
            break;
        }
    }
    if (ID == InvalidIDUInt16) {
        FLERROR("No space left to allocate a new bitmap font. Increase maximum number allowed in font system config.");
        return false;
    }

    // Obtain the lookup.
    BitmapFontLookup* Lookup = &StatePtr->BitmapFonts[ID];

    if (!ResourceSystemLoad(Config->ResourceName, RESOURCE_TYPE_BITMAP_FONT, 0, &Lookup->Font.LoadedResource)) {
        FLERROR("Failed to load bitmap font.");
        return false;
    }

    // Keep a casted pointer to the resource data for convenience.
    Lookup->Font.ResourceData = (BitmapFontResourceData*)Lookup->Font.LoadedResource.Data;

    // Acquire the texture.
    // TODO: only accounts for one page at the moment.
    Lookup->Font.ResourceData->Font.Atlas.Texture = TextureSystemAcquire(Lookup->Font.ResourceData->Pages[0].File, true);

    Bool8 Result = SetupFontData(&Lookup->Font.ResourceData->Font);

    // Set the entry id here last before updating the hashtable.
    if (!HashtableSet(&StatePtr->BitmapFontLookup, Config->Name, &ID)) {
        FLERROR("Hashtable set failed on font load.");
        return false;
    }

    Lookup->ID = ID;

    return Result;
}

Bool8 FontSystemAcquire(const char* FontName, UInt16 FontSize, struct UIText* Text) {
    (void)FontSize;
    if (Text->Type == UI_TEXT_TYPE_BITMAP) {
        UInt16 ID = InvalidIDUInt16;
        if (!HashtableGet(&StatePtr->BitmapFontLookup, FontName, &ID)) {
            FLERROR("Bitmap font lookup failed on acquire.");
            return false;
        }

        if (ID == InvalidIDUInt16) {
            FLERROR("A bitmap font named '%s' was not found. Font acquisition failed.", FontName);
            return false;
        }

        // Get the lookup.
        BitmapFontLookup* Lookup = &StatePtr->BitmapFonts[ID];

        // Assign the data, increment the reference.
        Text->Font = &Lookup->Font.ResourceData->Font;
        Lookup->ReferenceCount++;

        return true;
    } else if (Text->Type == UI_TEXT_TYPE_SYSTEM) {
        UInt16 ID = InvalidIDUInt16;
        if (!HashtableGet(&StatePtr->SystemFontLookup, FontName, &ID)) {
            FLERROR("System font lookup failed on acquire.");
            return false;
        }

        if (ID == InvalidIDUInt16) {
            FLERROR("A system font named '%s' was not found. Font acquisition failed.", FontName);
            return false;
        }

        // Get the lookup.
        SystemFontLookup* Lookup = &StatePtr->SystemFonts[ID];

        // Search the size variants for the correct size.
        UInt32 Count = VectorSize(Lookup->SizeVariants);
        for (UInt32 i = 0; i < Count; ++i) {
            if (Lookup->SizeVariants[i].Size == FontSize) {
                // Assign the data, increment the reference.
                Text->Font = &Lookup->SizeVariants[i];
                Lookup->ReferenceCount++;
                return true;
            }
        }

        // If we reach this point, the size variant doesn't exist. Create it.
        FontData Variant;
        if (!CreateSystemFontVariant(Lookup, FontSize, FontName, &Variant)) {
            FLERROR("Failed to create variant: %s, index %i, size %i", Lookup->Face, Lookup->Index, FontSize);
            return false;
        }

        // Also perform setup for the variant
        if (!SetupFontData(&Variant)) {
            FLERROR("Failed to setup font data");
        }

        // Add to the lookup's size variants.
        VectorAppend(Lookup->SizeVariants, Variant);
        UInt32 Length = VectorSize(Lookup->SizeVariants);
        // Assign the data, increment the reference.
        Text->Font = &Lookup->SizeVariants[Length - 1];
        Lookup->ReferenceCount++;
        return true;
    }

    FLERROR("Unrecognized font type: %d", Text->Type);
    return false;
}

Bool8 FontSystemRelease(struct UIText* Text) {
    // TODO: Lookup font by name in appropriate hashtable.
    (void)Text;
    return true;
}

Bool8 FontSystemVerifyAtlas(FontData* Font, const char* Text) {
    (void)Text;
    if (Font->Type == FONT_TYPE_BITMAP) {
        // Bitmaps don't need verification since they are already generated.
        return true;
    } else if (Font->Type == FONT_TYPE_SYSTEM) {
        UInt16 ID = InvalidIDUInt16;
        if (!HashtableGet(&StatePtr->SystemFontLookup, Font->Face, &ID)) {
            FLERROR("System font lookup failed on acquire.");
            return false;
        }

        if (ID == InvalidIDUInt16) {
            FLERROR("A system font named '%s' was not found. Font atlas verification failed.", Font->Face);
            return false;
        }

        // Get the lookup.
        SystemFontLookup* Lookup = &StatePtr->SystemFonts[ID];

        return VerifySystemFontSizeVariant(Lookup, Font, Text);
    }

    FLERROR("FontSystemVerifyAtlas failed: Unknown font type.");
    return false;
}

Bool8 SetupFontData(FontData* Font) {
    // Create map resources
    Font->Atlas.FilterMagnify = Font->Atlas.FilterMinify = TEXTURE_FILTER_MODE_LINEAR;
    Font->Atlas.RepeatU = Font->Atlas.RepeatV = Font->Atlas.RepeatW = TEXTURE_REPEAT_CLAMP_TO_EDGE;
    Font->Atlas.Use = TEXTURE_USE_MAP_DIFFUSE;
    if (!CrystalTextureMapAcquireResources(&Font->Atlas)) {
        FLERROR("Unable to acquire resources for font atlas texture map.");
        return false;
    }

    // Check for a tab glyph, as there may not always be one exported. If there is, store its
    // XAdvance and just use that. If there is not, then create one based off Spacebar x 4
    if (!Font->TabXAdvance) {
        for (UInt32 i = 0; i < Font->GlyphCount; ++i) {
            if (Font->Glyphs[i].Codepoint == '\t') {
                Font->TabXAdvance = Font->Glyphs[i].XAdvance;
                break;
            }
        }
        // If still not found, use space x 4.
        if (!Font->TabXAdvance) {
            for (UInt32 i = 0; i < Font->GlyphCount; ++i) {
                // Search for space
                if (Font->Glyphs[i].Codepoint == ' ') {
                    Font->TabXAdvance = Font->Glyphs[i].XAdvance * 4;
                    break;
                }
            }
            if (!Font->TabXAdvance) {
                // If _still_ not there, then a space wasn't present either, so just
                // hardcode something, in this case font size * 4.
                Font->TabXAdvance = Font->Size * 4;
            }
        }
    }

    return true;
}

void CleanupFontData(FontData* Font) {
    // Release the texture map resources.
    CrystalTextureMapReleaseResources(&Font->Atlas);

    // If a bitmap font, release the reference to the texture.
    if (Font->Type == FONT_TYPE_BITMAP && Font->Atlas.Texture) {
        TextureSystemRelease(Font->Atlas.Texture->Name);
    }
    Font->Atlas.Texture = 0;
}

Bool8 CreateSystemFontVariant(SystemFontLookup* Lookup, UInt16 Size, const char* FontName, FontData* OutVariant) {
    FMZeroMemory(OutVariant, sizeof(FontData));
    OutVariant->AtlasSizeX = 1024;  // TODO: configurable size
    OutVariant->AtlasSizeY = 1024;
    OutVariant->Size = Size;
    OutVariant->Type = FONT_TYPE_SYSTEM;
    StringNcopy(OutVariant->Face, FontName, 255);
    OutVariant->InternalDataSize = sizeof(SystemFontVariantData);
    OutVariant->InternalData = FMAllocate(OutVariant->InternalDataSize, MEMORY_TAG_SYSTEM_FONT);

    SystemFontVariantData* InternalData = (SystemFontVariantData*)OutVariant->InternalData;

    // Push default codepoints (ascii 32-127) always, plus a -1 for unknown.
    InternalData->Codepoints = VectorReserve(Int32, 96);
    VectorAppend(InternalData->Codepoints, -1);  // push invalid char
    for (Int32 i = 0; i < 95; ++i) {
        InternalData->Codepoints[i + 1] = i + 32;
    }
    VectorSizeSet(InternalData->Codepoints, 96);

    // Create texture.
    char FontTextureName[255];
    StringFormat(FontTextureName, "__SystemTextAtlas%s_Index%i_Size%i__", FontName, Lookup->Index, Size);
    OutVariant->Atlas.Texture = TextureSystemAcquireWriteable(FontTextureName, OutVariant->AtlasSizeX, OutVariant->AtlasSizeY, 4, true);

    // Obtain some metrics
    InternalData->Scale = stbtt_ScaleForPixelHeight(&Lookup->Info, (Float32)Size);
    Int32 Ascent, Descent, LineGap;
    stbtt_GetFontVMetrics(&Lookup->Info, &Ascent, &Descent, &LineGap);
    OutVariant->LineHeight = (Ascent - Descent + LineGap) * InternalData->Scale;

    return RebuildSystemFontVariantAtlas(Lookup, OutVariant);
}

Bool8 RebuildSystemFontVariantAtlas(SystemFontLookup* Lookup, FontData* Variant) {
    SystemFontVariantData* InternalData = (SystemFontVariantData*)Variant->InternalData;

    UInt32 PackImageSize = Variant->AtlasSizeX * Variant->AtlasSizeY * sizeof(UInt8);
    UInt8* Pixels = FMAllocate(PackImageSize, MEMORY_TAG_ARRAY);
    UInt32 CodepointCount = VectorSize(InternalData->Codepoints);
    stbtt_packedchar* PackedChars = FMAllocate(sizeof(stbtt_packedchar) * CodepointCount, MEMORY_TAG_ARRAY);

    // Begin packing all known characters into the atlas. This
    // creates a single-channel image with rendered glyphs at the
    // given size.
    stbtt_pack_context Context;
    if (!stbtt_PackBegin(&Context, Pixels, Variant->AtlasSizeX, Variant->AtlasSizeY, 0, 1, 0)) {
        FLERROR("stbtt_PackBegin failed");
        return false;
    }

    // Fit all codepoints into a single range for packing.
    stbtt_pack_range Range;
    Range.first_unicode_codepoint_in_range = 0;
    Range.font_size = Variant->Size;
    Range.num_chars = CodepointCount;
    Range.chardata_for_range = PackedChars;
    Range.array_of_unicode_codepoints = InternalData->Codepoints;
    if (!stbtt_PackFontRanges(&Context, Lookup->FontBinary, Lookup->Index, &Range, 1)) {
        FLERROR("stbtt_PackFontRanges failed");
        return false;
    }

    stbtt_PackEnd(&Context);
    // Packing complete.

    // Convert from single-channel to RGBA, or pack_image_size * 4.
    UInt8* RGBAPixels = FMAllocate(PackImageSize * 4, MEMORY_TAG_ARRAY);
    for (Int32 j = 0; j < (Int32)PackImageSize; ++j) {
        RGBAPixels[(j * 4) + 0] = Pixels[j];
        RGBAPixels[(j * 4) + 1] = Pixels[j];
        RGBAPixels[(j * 4) + 2] = Pixels[j];
        RGBAPixels[(j * 4) + 3] = Pixels[j];
    }

    // Write texture data to atlas.
    TextureSystemWriteData(Variant->Atlas.Texture, 0, PackImageSize * 4, RGBAPixels);

    // Free pixel/rgba_pixel data.
    FMFree(Pixels, PackImageSize, MEMORY_TAG_ARRAY);
    FMFree(RGBAPixels, PackImageSize * 4, MEMORY_TAG_ARRAY);

    // Regenerate glyphs
    if (Variant->Glyphs && Variant->GlyphCount) {
        FMFree(Variant->Glyphs, sizeof(FontGlyph) * Variant->GlyphCount, MEMORY_TAG_ARRAY);
    }
    Variant->GlyphCount = CodepointCount;
    Variant->Glyphs = FMAllocate(sizeof(FontGlyph) * CodepointCount, MEMORY_TAG_ARRAY);
    for (UInt16 i = 0; i < Variant->GlyphCount; ++i) {
        stbtt_packedchar* PackedChar = &PackedChars[i];
        FontGlyph* Glyph = &Variant->Glyphs[i];
        Glyph->Codepoint = InternalData->Codepoints[i];
        Glyph->PageID = 0;
        Glyph->XOffset = PackedChar->xoff;
        Glyph->YOffset = PackedChar->yoff;
        Glyph->X = PackedChar->x0;  // xmin;
        Glyph->Y = PackedChar->y0;
        Glyph->Width = PackedChar->x1 - PackedChar->x0;
        Glyph->Height = PackedChar->y1 - PackedChar->y0;
        Glyph->XAdvance = PackedChar->xadvance;
    }

    // Regenerate kernings
    if (Variant->Kernings && Variant->KerningCount) {
        FMFree(Variant->Kernings, sizeof(FontKerning) * Variant->KerningCount, MEMORY_TAG_ARRAY);
    }
    Variant->KerningCount = stbtt_GetKerningTableLength(&Lookup->Info);
    if (Variant->KerningCount) {
        Variant->Kernings = FMAllocate(sizeof(FontKerning) * Variant->KerningCount, MEMORY_TAG_ARRAY);
        // Get the kerning table for the current font.
        stbtt_kerningentry* KerningTable = FMAllocate(sizeof(stbtt_kerningentry) * Variant->KerningCount, MEMORY_TAG_ARRAY);
        Int32 EntryCount = stbtt_GetKerningTable(&Lookup->Info, KerningTable, Variant->KerningCount);
        if (EntryCount != (Int32)Variant->KerningCount) {
            FLERROR("Kerning entry count mismatch: %i->%i", EntryCount, Variant->KerningCount);
            return false;
        }

        for (UInt32 i = 0; i < Variant->KerningCount; ++i) {
            FontKerning* Kerning = &Variant->Kernings[i];
            Kerning->Codepoint0 = KerningTable[i].glyph1;
            Kerning->Codepoint1 = KerningTable[i].glyph2;
            Kerning->Amount = KerningTable[i].advance;
        }
    } else {
        Variant->Kernings = 0;
    }

    return true;
}

Bool8 VerifySystemFontSizeVariant(SystemFontLookup* Lookup, FontData* Variant, const char* Text) {
    SystemFontVariantData* InternalData = (SystemFontVariantData*)Variant->InternalData;

    UInt32 CharLength = StringLength(Text);
    UInt32 AddedCodepointCount = 0;
    for (UInt32 i = 0; i < CharLength;) {
        Int32 Codepoint;
        UInt8 Advance;
        if (!BytesToCodepoint(Text, i, &Codepoint, &Advance)) {
            FLERROR("BytesToCodepoint failed to get codepoint.");
            ++i;
            continue;
        } else {
            // Check if the codepoint is already contained. Note that ascii
            // codepoints are always included, so checking those may be skipped.
            i += Advance;
            if (Codepoint < 128) {
                continue;
            }
            UInt32 CodepointCount = VectorSize(InternalData->Codepoints);
            Bool8 Found = false;
            for (UInt32 j = 95; j < CodepointCount; ++j) {
                if (InternalData->Codepoints[j] == Codepoint) {
                    Found = true;
                    break;
                }
            }
            if (!Found) {
                VectorAppend(InternalData->Codepoints, Codepoint);
                AddedCodepointCount++;
            }
        }
    }

    // If codepoints were added, rebuild the atlas.
    if (AddedCodepointCount > 0) {
        return RebuildSystemFontVariantAtlas(Lookup, Variant);
    }

    // Otherwise, proceed as normal.
    return true;
}
