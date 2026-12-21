#include "FontSystem.h"

#include "Core/Memory.h"
#include "Core/Logger.h"
#include "Core/FString.h"
#include "Containers/Vector.h"
#include "Containers/Hashtable.h"

#include "Resources/ResourceDef.h"
#include "Resources/UIText.h"
#include "Renderer/CrystalFrontend.h"
#include "Systems/TextureSystem.h"
#include "Systems/ResourceSystem.h"

typedef struct BitmapFontInternalData {
    Resource LoadedResource;
    // Casted pointer to resource data for convenience.
    BitmapFontResourceData* ResourceData;
} BitmapFontInternalData;

typedef struct BitmapFontLookup {
    UInt16 ID;
    UInt16 ReferenceCount;
    BitmapFontInternalData Font;
} BitmapFontLookup;

typedef struct FontSystemState {
    FontSystemConfig Config;
    Hashtable BitmapFontLookup;
    BitmapFontLookup* BitmapFonts;
    void* BitmapHashtableBlock;
} FontSystemState;

Bool8 SetupFontData(FontData* Font);
void CleanupFontData(FontData* Font);

static FontSystemState* StatePtr;

Bool8 FontSystemInitialize(UInt64* MemoryRequirement, void* Memory, FontSystemConfig* Config) {
    if (Config->MaxBitmapFontCount == 0 || Config->MaxSystemFontCount == 0) {
        FLFATAL("FontSystemInitialize - Config.MaxBitmapFontCount and Config.MaxSystemFontCount must be greater than 0.");
        return false;
    }

    // Block of memory will contain state structure, then blocks for arrays, then blocks for hashtables.
    UInt64 StructRequirement = sizeof(FontSystemState);
    UInt64 BmpArrayRequirement = sizeof(BitmapFontLookup) * Config->MaxBitmapFontCount;
    UInt64 BmpHashtableRequirement = sizeof(UInt16) * Config->MaxBitmapFontCount;
    *MemoryRequirement = StructRequirement + BmpArrayRequirement + BmpHashtableRequirement;

    if (!Memory) {
        return true;
    }

    StatePtr = (FontSystemState*)Memory;
    StatePtr->Config = *Config;

    // The array blocks are after the state. Already allocated, so just set the pointer.
    void* BmpArrayBlock = (void*)(((UInt8*)Memory) + StructRequirement);

    StatePtr->BitmapFonts = BmpArrayBlock;

    // Hashtable blocks are after arrays.
    void* BmpHashtableBlock = (void*)(((UInt8*)BmpArrayBlock));

    // Create hashtables for font lookups.
    HashtableCreate(sizeof(UInt16), StatePtr->Config.MaxBitmapFontCount, BmpHashtableBlock, false, &StatePtr->BitmapFontLookup);

    // Fill both hashtables with invalid references to use as a default.
    UInt16 InvalidID = InvalidIDUInt16;
    HashtableFill(&StatePtr->BitmapFontLookup, &InvalidID);

    // Invalidate all entries in both arrays.
    UInt32 Count = StatePtr->Config.MaxBitmapFontCount;
    for (UInt32 i = 0; i < Count; ++i) {
        StatePtr->BitmapFonts[i].ID = InvalidIDUInt16;
        StatePtr->BitmapFonts[i].ReferenceCount = 0;
    }

    // Load up any default fonts.
    // Bitmap fonts.
    for (UInt32 i = 0; i < StatePtr->Config.DefaultBitmapFontCount; ++i) {
        if (!FontSystemLoadBitmapFont(&StatePtr->Config.BitmapFontConfigs[i])) {
            FLERROR("Failed to load bitmap font: %s", StatePtr->Config.BitmapFontConfigs[i].Name);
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
    }
}

Bool8 FontSystemLoadSystemFont(SystemFontConfig* Config) {
    (void)Config;
    FLINFO("System fonts not yet supported.");
    return false;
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
        FLINFO("System fonts not yet supported");
        return false;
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