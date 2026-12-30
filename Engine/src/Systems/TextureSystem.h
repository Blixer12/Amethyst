/**
 * @file TextureSystem.h
 * @author Blixer12
 * @brief This file contains the texture system, which handles the acquisition
 * and releasing of textures. It also reference monitors textures, and can
 * auto-release them when they no longer have any references, if configured to
 * 
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Renderer/CrystalDef.inl"

/** @brief The texture system configuration */
typedef struct TextureSystemConfig {
    /** @brief The maximum number of textures that can be loaded at once. */
    UInt32 MaxTextureCount;
} TextureSystemConfig;

/** @brief The default texture name. */
constexpr char DefaultTextureName[] = "Default";
/** @brief The default diffuse texture name. */
constexpr char DefaultDiffuseTextureName[] = "Default_DIFF";
/** @brief The default specular texture name. */
constexpr char DefaultSpecularTextureName[] = "Default_SPEC";
/** @brief The default normal texture name. */
constexpr char DefaultNormalTextureName[] = "Default_NORM";

/**
 * @brief Initializes the texture system.
 * Should be called twice; once to get the memory requirement (passing state=0), and a second
 * time passing an allocated block of memory to actually initialize the system.
 * 
 * @param MemoryRequirement A pointer to hold the memory requirement as it is calculated.
 * @param State A block of memory to hold the state or, if gathering the memory requirement, 0.
 * @param Config The configuration for this system.
 * @return True on success; otherwise false.
 */
Bool8 TextureSystemInitialize(UInt64* MemoryRequirement, void* State, TextureSystemConfig Config);

/**
 * @brief Shuts down the texture system.
 * 
 * @param State The state block of memory for this system.
 */
void TextureSystemShutdown(void* State);

/**
 * @brief Attempts to acquire a texture with the given name. If it has not yet been loaded,
 * this triggers it to load. If the texture is not found, a pointer to the default texture
 * is returned. If the texture _is_ found and loaded, its reference counter is incremented.
 * 
 * @param Name The name of the texture to find.
 * @param AutoRelease Indicates if the texture should auto-release when its reference count is 0.
 * Only takes effect the first time the texture is acquired.
 * @return A pointer to the loaded texture. Can be a pointer to the default texture if not found.
 */
Texture* TextureSystemAcquire(const char* Name, Bool8 AutoRelease);

/**
 * @brief Attempts to acquire a cubemap texture with the given name. If it has not yet been loaded,
 * this triggers it to load. If the texture is not found, a pointer to the default texture
 * is returned. If the texture _is_ found and loaded, its reference counter is incremented.
 * Requires textures with name as the base, one for each side of a cube, in the following order:
 * - Name_+X Front
 * - Name_-X Back
 * - Name_+Y Up
 * - Name_-Y Down
 * - Name_+Z Right
 * - Name_-Z Left
 *
 * For example, "skybox_+X.png", "skybox_-X.png", etc. where name is "skybox".
 *
 * @param Name The name of the texture to find. Used as a base string for actual texture names.
 * @param AutoRelease Indicates if the texture should auto-release when its reference count is 0.
 * Only takes effect the first time the texture is acquired.
 * @return A pointer to the loaded texture. Can be a pointer to the default texture if not found.
 */
Texture* TextureSystemAcquireCube(const char* Name, Bool8 AutoRelease);

/**
 * @brief Releases a texture with the given name. Ignores non-existant textures.
 * Decreases the reference counter by 1. If the reference counter reaches 0 and
 * AutoRelease was set to true, the texture is unloaded, releasing internal resources.
 * 
 * @param Name The name of the texture to unload.
 */
void TextureSystemRelease(const char* Name);

/**
 * @brief Attempts to acquire a writeable texture with the given name. This does not point to
 * nor attempt to load a texture file. Does also increment the reference counter.
 * NOTE: Writeable textures are not auto-released.
 *
 * @param Name The name of the texture to acquire.
 * @param Width The texture width in pixels.
 * @param Height The texture height in pixels.
 * @param ChannelCount The number of channels in the texture (typically 4 for RGBA)
 * @param HasTransparency Indicates if the texture will have transparency.
 * @return A pointer to the generated texture.
 */
Texture* TextureSystemAcquireWriteable(const char* Name, UInt32 Width, UInt32 Height, UInt8 ChannelCount, Bool8 HasTransparency);

/**
 * @brief Wraps the provided internal data in a texture structure using the parameters
 * provided. This is best used for when the renderer system creates internal resources
 * and they should be passed off to the texture system. Can be looked up by name via
 * the acquire methods.
 * NOTE: Wrapped textures are not auto-released.
 *
 * @param Name The name of the texture.
 * @param Width The texture width in pixels.
 * @param Height The texture height in pixels.
 * @param ChannelCount The number of channels in the texture (typically 4 for RGBA)
 * @param HasTransparency Indicates if the texture will have transparency.
 * @param IsWriteable Indicates if the texture is writeable.
 * @param InternalData A pointer to the internal data to be set on the texture.
 * @param RegisterTexture Indicates if the texture should be registered with the system.
 * @param OutTexture An optional pointer to hold the wrapped texture. If null, a new pointer is allocated and returned instead.
 */
void TextureSystemWrapInternal(const char* Name, UInt32 Width, UInt32 Height, UInt8 ChannelCount, Bool8 HasTransparency, Bool8 IsWriteable, Bool8 RegisterTexture, void* InternalData, Texture* OutTexture);

/**
 * @brief Sets the internal data of a texture. Useful for replacing internal data from within the
 * renderer for wrapped textures, for example.
 *
 * @param Texture A pointer to the texture to be updated.
 * @param InternalData A pointer to the internal data to be set.
 * @return True on success; otherwise false.
 */
Bool8 TextureSystemSetInternal(Texture* Texture, void* InternalData);

/**
 * @brief Resizes the given texture. May only be done on writeable textures.
 * Potentially regenerates internal data, if configured to do so.
 *
 * @param Texture A pointer to the texture to be resized.
 * @param Width The new width in pixels.
 * @param Height The new height in pixels.
 * @param RegenerateInternalData Indicates if the internal data should be regenerated.
 * @return True on success; otherwise false.
 */
Bool8 TextureSystemResize(Texture* Texture, UInt32 Width, UInt32 Height, Bool8 RegenerateInternalData);

/**
 * @brief Writes the given data to the provided texture. May only be used on
 * writeable textures.
 *
 * @param Texture A pointer to the texture to be written to.
 * @param Offset The offset in bytes from the beginning of the data to be written.
 * @param Size The number of bytes to be written.
 * @param Data A pointer to the data to be written.
 * @return True on success; otherwise false.
 */
Bool8 TextureSystemWriteData(Texture* Texture, UInt32 Offset, UInt32 Size, void* Data);


/**
 * @brief Gets a pointer to the default texture. No reference counting is 
 * done for default textures.
 */
Texture* TextureSystemGetDefault();

/**
 * @brief Gets a pointer to the default diffuse texture. No reference counting is 
 * done for default textures.
 */
Texture* TextureSystemGetDefaultDiffuse();

/**
 * @brief Gets a pointer to the default specular texture. No reference counting is 
 * done for default textures.
 */
Texture* TextureSystemGetDefaultSpecular();

/**
 * @brief Gets a pointer to the default normal texture. No reference counting is 
 * done for default textures.
 */
Texture* TextureSystemGetDefaultNormal();