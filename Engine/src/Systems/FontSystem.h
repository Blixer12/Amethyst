#pragma once

#include "Math/MathDef.h"
#include "Renderer/CrystalDef.inl"

typedef struct SystemFontConfig {
    char* Name;
    UInt16 DefaultSize;
    char* ResourceName;
} SystemFontConfig;

typedef struct BitmapFontConfig {
    char* Name;
    UInt16 Size;
    char* ResourceName;
} BitmapFontConfig;

typedef struct FontSystemConfig {
    UInt8 DefaultSystemFontCount;
    SystemFontConfig* SystemFontConfigs;
    UInt8 DefaultBitmapFontCount;
    BitmapFontConfig* BitmapFontConfigs;
    UInt8 MaxSystemFontCount;
    UInt8 MaxBitmapFontCount;
    Bool8 AutoRelease;
} FontSystemConfig;

struct UIText;

Bool8 FontSystemInitialize(UInt64* MemoryRequirement, void* Memory, FontSystemConfig* Config);
void FontSystemShutdown(void* Memory);

Bool8 FontSystemLoadSystemFont(SystemFontConfig* Config);
Bool8 FontSystemLoadBitmapFont(BitmapFontConfig* Config);

/**
 * @brief Attempts to acquire a font of the given name and assign it to the given UIText.
 *
 * @param FontName The name of the font to acquire. Must be an already loaded font.
 * @param FontSize The font size. Ignored for bitmap fonts.
 * @param Text A pointer to the text object for which to acquire the font.
 * @return True on success; otherwise false.
 */
Bool8 FontSystemAcquire(const char* FontName, UInt16 FontSize, struct UIText* Text);

/**
 * @brief Releases references to the font held by the provided UIText.
 *
 * @param Text A pointer to the text object to release the font from.
 * @return True on success; otherwise false.
 */
Bool8 FontSystemRelease(struct UIText* Text);

Bool8 FontSystemVerifyAtlas(FontData* Font, const char* Text);