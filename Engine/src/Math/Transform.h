#include "MathDef.h"

/**
 * @brief Creates and returns a new Transform, using a zero
 * vector for position, identity quaternion for rotation, and
 * a one vector for scale. Also has a null parent. Marked dirty
 * by default.
 */
FAPI Transform TransformCreate();

/**
 * @brief Creates a Transform from the given position.
 * Uses a zero rotation and a one scale.
 *
 * @param Position The position to be used.
 * @return A new Transform.
 */
FAPI Transform TransformFromPosition(Vec3 Position);

/**
 * @brief Creates a Transform from the given rotation.
 * Uses a zero position and a one scale.
 *
 * @param Rotation The rotation to be used.
 * @return A new Transform.
 */
FAPI Transform TransformFromRotation(Quaternion Rotation);

/**
 * @brief Creates a Transform from the given position and rotation.
 * Uses a one scale.
 *
 * @param Position The position to be used.
 * @param Rotation The rotation to be used.
 * @return A new Transform.
 */
FAPI Transform TransformFromPositionRotation(Vec3 Position, Quaternion Rotation);

/**
 * @brief Creates a Transform from the given position, rotation and scale.
 *
 * @param Position The position to be used.
 * @param Rotation The rotation to be used.
 * @param Scale The scale to be used.
 * @return A new Transform.
 */
FAPI Transform TransformFromPositionRotationScale(Vec3 Position, Quaternion Rotation, Vec3 Scale);

/**
 * @brief Returns a pointer to the provided Transform's parent.
 *
 * @param TransformPtr A pointer to the Transform whose parent to retrieve.
 * @return A pointer to the parent Transform.
 */
FAPI Transform* TransformGetParent(Transform* TransformPtr);

/**
 * @brief Sets the parent of the provided Transform.
 *
 * @param TransformPtr A pointer to the Transform whose parent will be set.
 * @param Parent A pointer to the parent Transform.
 */
FAPI void TransformSetParent(Transform* TransformPtr, Transform* Parent);

/**
 * @brief Returns the position of the given Transform.
 *
 * @param TransformPtr A constant pointer whose position to get.
 * @return A copy of the position.
 */
FAPI Vec3 TransformGetPosition(const Transform* TransformPtr);

/**
 * @brief Sets the position of the given Transform.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Position The position to be set.
 */
FAPI void TransformSetPosition(Transform* TransformPtr, Vec3 Position);

/**
 * @brief Applies a translation to the given Transform. Not the
 * same as setting.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Translation The translation to be applied.
 */
FAPI void TransformTranslate(Transform* TransformPtr, Vec3 Translation);

/**
 * @brief Returns the rotation of the given Transform.
 *
 * @param TransformPtr A constant pointer whose rotation to get.
 * @return A copy of the rotation.
 */
FAPI Quaternion TransformGetRotation(const Transform* TransformPtr);

/**
 * @brief Sets the rotation of the given Transform.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Rotation The rotation to be set.
 */
FAPI void TransformSetRotation(Transform* TransformPtr, Quaternion Rotation);

/**
 * @brief Applies a rotation to the given Transform. Not the
 * same as setting.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Rotation The rotation to be applied.
 */
FAPI void TransformRotate(Transform* TransformPtr, Quaternion Rotation);

/**
 * @brief Returns the scale of the given Transform.
 *
 * @param TransformPtr A constant pointer whose scale to get.
 * @return A copy of the scale.
 */
FAPI Vec3 TransformGetScale(const Transform* TransformPtr);

/**
 * @brief Sets the scale of the given Transform.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Scale The scale to be set.
 */
FAPI void TransformSetScale(Transform* TransformPtr, Vec3 Scale);

/**
 * @brief Applies a scale to the given Transform. Not the
 * same as setting.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Scale The scale to be applied.
 */
FAPI void TransformScale(Transform* TransformPtr, Vec3 Scale);

/**
 * @brief Sets the position and rotation of the given Transform.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Position The position to be set.
 * @param Rotation The rotation to be set.
 */
FAPI void TransformSetPositionRotation(Transform* TransformPtr, Vec3 Position, Quaternion Rotation);

/**
 * @brief Sets the position, rotation and scale of the given Transform.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Position The position to be set.
 * @param Rotation The rotation to be set.
 * @param Scale The scale to be set.
 */
FAPI void TransformSetPositionRotationScale(Transform* TransformPtr, Vec3 Position, Quaternion Rotation, Vec3 Scale);

/**
 * @brief Applies translation and rotation to the given Transform.
 *
 * @param TransformPtr A pointer to the Transform to be updated.
 * @param Translation The translation to be applied.
 * @param Rotation The rotation to be applied.
 * @return FAPI
 */
FAPI void TransformTranslateRotate(Transform* TransformPtr, Vec3 Translation, Quaternion Rotation);

/**
 * @brief Retrieves the local transformation matrix from the provided Transform.
 * Automatically recalculates the matrix if it is dirty. Otherwise, the already
 * calculated one is returned.
 *
 * @param TransformPtr A pointer to the Transform whose matrix to retrieve.
 * @return A copy of the local transformation matrix.
 */
FAPI Mat4 TransformGetLocal(Transform* TransformPtr);

/**
 * @brief Obtains the world matrix of the given Transform
 * by examining its parent (if there is one) and multiplying it
 * against the local matrix.
 *
 * @param TransformPtr A pointer to the Transform whose world matrix to retrieve.
 * @return A copy of the world matrix.
 */
FAPI Mat4 TransformGetWorld(Transform* TransformPtr);