/**
 * @file Camera.h
 * @author Blixer12 ()
 * @brief 
 * 
 * @version 1.0
 * @date 2026-12-14
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

 #pragma once

#include "Math/MathDef.h"

/**
 * @brief Represents a camera that can be used for
 * a variety of things, especially rendering. Ideally,
 * these are created and managed by the camera system.
 */
typedef struct Camera {
    /**
     * @brief The position of this camera.
     * NOTE: Do not set this directly, use CameraPositionSet() instead
     * so the view matrix is recalculated when needed.
     */
    Vec3 Position;

    /**
     * @brief The rotation of this camera using Euler angles (pitch, yaw, roll).
     * NOTE: Do not set this directly, use CameraRotationEulerSet() instead
     * NOTE: Probably should be a Quanternion
     * so the view matrix is recalculated when needed.
     */
    Vec3 EulerRotation;

    /** @brief Internal flag used to determine when the view matrix needs to be rebuilt. */
    Bool8 Updated;

    /**
     * @brief The view matrix of this camera.
     * NOTE: IMPORTANT: Do not get this directly, use CameraViewGet() instead
     * so the view matrix is recalculated when needed.
     */
    Mat4 ViewMatrix;
} Camera;

/**
 * @brief Creates a new camera with default zero position
 * and rotation, and view identity matrix. Ideally, the
 * camera system should be used to create this instead
 * of doing so directly.
 *
 * @return A copy of a newly-created camera.
 */
FAPI Camera CameraCreate();

/**
 * @brief Defaults the provided camera to default zero
 * rotation and position, and view matrix to identity.
 *
 * @param CameraPtr A pointer to the camera to be reset.
 */
FAPI void CameraReset(Camera* CameraPtr);

/**
 * @brief Gets a copy of the camera's position.
 *
 * @param CameraPtr A constant pointer to a camera.
 * @return A copy of the camera's position.
 */
FAPI Vec3 CameraPositionGet(const Camera* CameraPtr);

/**
 * @brief Sets the provided camera's position.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Position The position to be set.
 */
FAPI void CameraPositionSet(Camera* CameraPtr, Vec3 Position);

/**
 * @brief Gets a copy of the camera's rotation in Euler angles.
 *
 * @param CameraPtr A constant pointer to a camera.
 * @return A copy of the camera's rotation in Euler angles.
 */
FAPI Vec3 CameraRotationEulerGet(const Camera* CameraPtr);

/**
 * @brief Sets the provided camera's rotation in Euler angles.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Rotation The rotation in Euler angles to be set.
 */
FAPI void CameraRotationEulerSet(Camera* CameraPtr, Vec3 Rotation);

/**
 * @brief Obtains a copy of the camera's view matrix. If camera is
 * dirty, a new one is created, set and returned.
 *
 * @param CameraPtr A pointer to a camera.
 * @return A copy of the up-to-date view matrix.
 */
FAPI Mat4 CameraViewGet(Camera* CameraPtr);

/**
 * @brief Returns a copy of the camera's forward vector.
 *
 * @param CameraPtr A pointer to a camera.
 * @return A copy of the camera's forward vector.
 */
FAPI Vec3 CameraForward(Camera* CameraPtr);

/**
 * @brief Returns a copy of the camera's backward vector.
 *
 * @param CameraPtr A pointer to a camera.
 * @return A copy of the camera's backward vector.
 */
FAPI Vec3 CameraBackward(Camera* CameraPtr);

/**
 * @brief Returns a copy of the camera's left vector.
 *
 * @param CameraPtr A pointer to a camera.
 * @return A copy of the camera's left vector.
 */
FAPI Vec3 CameraLeft(Camera* CameraPtr);

/**
 * @brief Returns a copy of the camera's right vector.
 *
 * @param CameraPtr A pointer to a camera.
 * @return A copy of the camera's right vector.
 */
FAPI Vec3 CameraRight(Camera* CameraPtr);

/**
 * @brief Returns a copy of the camera's up vector.
 *
 * @param CameraPtr A pointer to a camera.
 * @return A copy of the camera's up vector.
 */
FAPI Vec3 CameraUp(Camera* CameraPtr);

/**
 * @brief Returns a copy of the camera's down vector.
 *
 * @param CameraPtr A pointer to a camera.
 * @return A copy of the camera's down vector.
 */
FAPI Vec3 CameraDown(Camera* CameraPtr);

/**
 * @brief Moves the camera forward by the given amount.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Amount The amount to move.
 */
FAPI void CameraMoveForward(Camera* CameraPtr, Float32 Amount);

/**
 * @brief Moves the camera backward by the given amount.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Amount The amount to move.
 */
FAPI void CameraMoveBackward(Camera* CameraPtr, Float32 Amount);

/**
 * @brief Moves the camera left by the given amount.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Amount The amount to move.
 */
FAPI void CameraMoveLeft(Camera* CameraPtr, Float32 Amount);

/**
 * @brief Moves the camera right by the given amount.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Amount The amount to move.
 */
FAPI void CameraMoveRight(Camera* CameraPtr, Float32 Amount);

/**
 * @brief Moves the camera up (straight along the y-axis) by the given amount.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Amount The amount to move.
 */
FAPI void CameraMoveUp(Camera* CameraPtr, Float32 Amount);

/**
 * @brief Moves the camera down (straight along the y-axis) by the given amount.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Amount The amount to move.
 */
FAPI void CameraMoveDown(Camera* CameraPtr, Float32 Amount);

/**
 * @brief Adjusts the camera's yaw by the given amount.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Amount The amount to adjust by.
 */
FAPI void CameraYaw(Camera* CameraPtr, Float32 Amount);

/**
 * @brief Adjusts the camera's pitch by the given amount.
 *
 * @param CameraPtr A pointer to a camera.
 * @param Amount The amount to adjust by.
 */
FAPI void CameraPitch(Camera* CameraPtr, Float32 Amount);