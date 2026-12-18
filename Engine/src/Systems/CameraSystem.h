/**
 * @file CameraSystem.h
 * @author Blixer12 ()
 * @brief The camera system is responsible for managing cameras throughout the engine.
 * 
 * @version 1.0
 * @date 2026-12-14
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

 #pragma once

#include "Renderer/Camera.h"

/** @brief The camera system configuration. */
typedef struct CameraSystemConfig {
    /**
     * @brief NOTE: The maximum number of cameras that can be managed by
     * the system.
     */
    UInt16 MaxCameraCount;

} CameraSystemConfig;

/** @brief The name of the default camera. */
constexpr char DefaultCameraName[] = "Default";

/**
 * @brief Initializes the camera system.
 * Should be called twice; once to get the memory requirement (passing state=0), and a second
 * time passing an allocated block of memory to actually initialize the system.
 *
 * @param MemoryRequirement A pointer to hold the memory requirement as it is calculated.
 * @param State A block of memory to hold the state or, if gathering the memory requirement, 0.
 * @param Config The configuration for this system.
 * @return True on success; otherwise false.
 */
Bool8 CameraSystemInitialize(UInt64* MemoryRequirement, void* State, CameraSystemConfig Config);

/**
 * @brief Shuts down the geometry camera.
 *
 * @param State The state block of memory.
 */
void CameraSystemShutdown(void* State);

/**
 * @brief Acquires a pointer to a camera by name.
 * If one is not found, a new one is created and retuned.
 * Internal reference counter is incremented.
 * 
 * @param Name The name of the camera to acquire.
 * @return A pointer to a camera if successful; 0 if an error occurs.
 */
FAPI Camera* CameraSystemAcquire(const char* Name);

/**
 * @brief Releases a camera with the given name. Intenral reference
 * counter is decremented. If this reaches 0, the camera is reset,
 * and the reference is usable by a new camera.
 * 
 * @param Name The name of the camera to release.
 */
FAPI void CameraSystemRelease(const char* Name);

/**
 * @brief Gets a pointer to the default camera.
 * 
 * @return A pointer to the default camera.
 */
FAPI Camera* CameraSystemGetDefault();