#pragma once

#include "Math/MathDef.h"
#include "Resources/ResourceDef.h"
#include "Renderer/CrystalDef.inl"

typedef struct Skybox {
    TextureMap CubeMap;
    Geometry* Geometry;
    UInt32 InstanceID;
    /** @brief Synced to the renderer's current frame number when the material has been applied that frame. */
    UInt64 RenderFrameNumber;
} Skybox;

/**
 * @brief Attempts to create a skybox using the specified parameters.
 * 
 * @param CubemapName The name of the cubemap to be used for the skybox.
 * @param OutSkybox A pointer to hold the newly-created skybox.
 * @return True on success; otherwise false.
 */
FAPI Bool8 SkyboxCreate(const char* CubemapName, Skybox* OutSkybox);

/**
 * @brief Destroys the provided skybox.
 * 
 * @param SkyboxPtr A pointer to the skybox to be destroyed.
 */
FAPI void SkyboxDestroy(Skybox* SkyboxPtr);