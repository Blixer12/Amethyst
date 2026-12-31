/**
 * @file MaterialSystem.h
 * @author Blixer12
 * @brief The material system is responsible for managing materials in the
 * engine, including reference counting and auto-unloading.
 * 
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Defines.h"

#include "Resources/ResourceDef.h"

/** @brief The configuration for the material system. */
typedef struct MaterialSystemConfig {
    /** @brief The maximum number of loaded materials. */
    UInt32 MaxMaterialCount;
} MaterialSystemConfig;

/** @brief The name of the default material. */
constexpr char DefaultMaterialName[] = "Default";

/**
 * @brief Initializes the material system.
 * Should be called twice; once to get the memory requirement (passing state=0), and a second
 * time passing an allocated block of memory to actually initialize the system.
 * 
 * @param MemoryRequirement A pointer to hold the memory requirement as it is calculated.
 * @param State A block of memory to hold the state or, if gathering the memory requirement, 0.
 * @param Config The configuration for this system.
 * @return True on success; otherwise false.
 */
Bool8 MaterialSystemInitialize(UInt64* MemoryRequirement, void* State, MaterialSystemConfig Config);

/**
 * @brief Shuts down the material system.
 * 
 * @param State The state block of memory.
 */
void MaterialSystemShutdown(void* State);

/**
 * @brief Attempts to acquire a material with the given name. If it has not yet been loaded,
 * this triggers it to load. If the material is not found, a pointer to the default material
 * is returned. If the material _is_ found and loaded, its reference counter is incremented.
 * 
 * @param Name The name of the material to find.
 * @return A pointer to the loaded material. Can be a pointer to the default material if not found.
 */
FAPI Material* MaterialSystemAcquire(const char* Name);

/**
 * @brief Attempts to acquire a material from the given configuration. If it has not yet been loaded,
 * this triggers it to load. If the material is not found, a pointer to the default material
 * is returned. If the material _is_ found and loaded, its reference counter is incremented.
 * 
 * @param Config The config of the material to load.
 * @return A pointer to the loaded material.
 */
FAPI Material* MaterialSystemAcquireFromConfig(MaterialConfig Config);

/**
 * @brief Releases a material with the given name. Ignores non-existant materials.
 * Decreases the reference counter by 1. If the reference counter reaches 0 and
 * AutoRelease was set to true, the material is unloaded, releasing internal resources.
 * 
 * @param Name The name of the material to unload.
 */
FAPI void MaterialSystemRelease(const char* Name);

/**
 * @brief Gets a pointer to the default material. Does not reference count.
 */
FAPI Material* MaterialSystemGetDefault();

/**
 * @brief Applies global-level data for the material shader id.
 * 
 * @param ShaderID The identifier of the shader to apply globals for.
 * @param RendererFrameNumber The renderer's current frame number.
 * @param Projection A constant pointer to a projection matrix.
 * @param View A constant pointer to a view matrix.
 * @param AmbientColor The ambient color of the scene
 * @param ViewPosition The view position
 * @return True on success; otherwise false.
 */
FAPI Bool8 MaterialSystemApplyGlobal(UInt32 ShaderID, UInt64 RendererFrameNumber, const Mat4* Projection, const Mat4* View, const Vec4* AmbientColor, const Vec3* ViewPosition, const UInt32 RenderMode);

/**
 * @brief Applies instance-level material data for the given material.
 *
 * @param MaterialPtr A pointer to the material to be applied.
 * @param NeedsUpdate Indicates if material internals require updating, or if they should just be bound.
 * @return True on success; otherwise false.
 */
FAPI Bool8 MaterialSystemApplyInstance(Material* MaterialPtr, Bool8 NeedsUpdate);

/**
 * @brief Applies local-level material data (typically just model matrix).
 *
 * @param MaterialPtr A pointer to the material to be applied.
 * @param Model A constant pointer to the model matrix to be applied.
 * @return True on success; otherwise false.
 */
FAPI Bool8 MaterialSystemApplyLocal(Material* MaterialPtr, const Mat4* Model);