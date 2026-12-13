#include "Transform.h"

#include "FMath.h"

Transform TransformCreate(void) {
    Transform TransformPtr = {0};
    TransformSetPositionRotationScale(&TransformPtr, Vec3Zero(), QuaternionIdentity(), Vec3One());
    TransformPtr.Local = Mat4Identity();
    TransformPtr.Parent = nullptr;
    return TransformPtr;
}

Transform TransformFromPosition(Vec3 Position) {
    Transform TransformPtr = {0};
    TransformSetPositionRotationScale(&TransformPtr, Position, QuaternionIdentity(), Vec3One());
    TransformPtr.Local = Mat4Identity();
    TransformPtr.Parent = nullptr;
    return TransformPtr;
}

Transform TransformFromRotation(Quaternion Rotation) {
    Transform TransformPtr = {0};
    TransformSetPositionRotationScale(&TransformPtr, Vec3Zero(), Rotation, Vec3One());
    TransformPtr.Local = Mat4Identity();
    TransformPtr.Parent = nullptr;
    return TransformPtr;
}

Transform TransformFromPositionRotation(Vec3 Position, Quaternion Rotation) {
    Transform TransformPtr = {0};
    TransformSetPositionRotationScale(&TransformPtr, Position, Rotation, Vec3One());
    TransformPtr.Local = Mat4Identity();
    TransformPtr.Parent = nullptr;
    return TransformPtr;
}

Transform TransformFromPositionRotationScale(Vec3 Position, Quaternion Rotation, Vec3 Scale) {
    Transform TransformPtr = {0};
    TransformSetPositionRotationScale(&TransformPtr, Position, Rotation, Scale);
    TransformPtr.Local = Mat4Identity();
    TransformPtr.Parent = nullptr;
    return TransformPtr;
}

Transform* TransformGetParent(Transform* TransformPtr) {
    if (!TransformPtr) {
        return nullptr;
    }
    return TransformPtr->Parent;
}

void TransformSetParent(Transform* TransformPtr, Transform* Parent) {
    if (TransformPtr) {
        TransformPtr->Parent = Parent;
    }
}

Vec3 TransformGetPosition(const Transform* TransformPtr) {
    return TransformPtr->Position;
}

void TransformSetPosition(Transform* TransformPtr, Vec3 Position) {
    TransformPtr->Position = Position;
    TransformPtr->Updated = true;
}

void TransformTranslate(Transform* TransformPtr, Vec3 Translation) {
    TransformPtr->Position = Vec3Add(TransformPtr->Position, Translation);
    TransformPtr->Updated = true;
}

Quaternion TransformGetRotation(const Transform* TransformPtr) {
    return TransformPtr->Rotation;
}

void TransformSetRotation(Transform* TransformPtr, Quaternion Rotation) {
    TransformPtr->Rotation = Rotation;
    TransformPtr->Updated = true;
}

void TransformRotate(Transform* TransformPtr, Quaternion Rotation) {
    TransformPtr->Rotation = QuaternionMul(TransformPtr->Rotation, Rotation);
    TransformPtr->Updated = true;
}

Vec3 TransformGetScale(const Transform* TransformPtr) {
    return TransformPtr->Scale;
}

void TransformSetScale(Transform* TransformPtr, Vec3 Scale) {
    TransformPtr->Scale = Scale;
    TransformPtr->Updated = true;
}

void TransformScale(Transform* TransformPtr, Vec3 Scale) {
    TransformPtr->Scale = Vec3Mul(TransformPtr->Scale, Scale);
    TransformPtr->Updated = true;
}

void TransformSetPositionRotation(Transform* TransformPtr, Vec3 Position, Quaternion Rotation) {
    TransformPtr->Position = Position;
    TransformPtr->Rotation = Rotation;
    TransformPtr->Updated = true;
}

void TransformSetPositionRotationScale(Transform* TransformPtr, Vec3 Position, Quaternion Rotation, Vec3 Scale) {
    TransformPtr->Position = Position;
    TransformPtr->Rotation = Rotation;
    TransformPtr->Scale = Scale;
    TransformPtr->Updated = true;
}

void TransformTranslateRotate(Transform* TransformPtr, Vec3 Translation, Quaternion Rotation) {
    TransformPtr->Position = Vec3Add(TransformPtr->Position, Translation);
    TransformPtr->Rotation = QuaternionMul(TransformPtr->Rotation, Rotation);
    TransformPtr->Updated = true;
}

Mat4 TransformGetLocal(Transform* TransformPtr) {
    if (TransformPtr) {
        if (TransformPtr->Updated) {
            Mat4 Tr = Mat4Mul(QuaternionToMat4(TransformPtr->Rotation), Mat4Translation(TransformPtr->Position));
            Tr = Mat4Mul(Mat4Scale(TransformPtr->Scale), Tr);
            TransformPtr->Local = Tr;
            TransformPtr->Updated = false;
        }

        return TransformPtr->Local;
    }
    return Mat4Identity();
}

Mat4 TransformGetWorld(Transform* TransformPtr) {
    if (TransformPtr) {
        Mat4 Local = TransformGetLocal(TransformPtr);
        if (TransformPtr->Parent) {
            Mat4 ParentWorld = TransformGetWorld(TransformPtr->Parent);
            return Mat4Mul(Local, ParentWorld);
        }
        return Local;
    }
    return Mat4Identity();
}