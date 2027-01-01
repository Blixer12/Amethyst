#include "Renderer/Camera.h"

#include "Math/FMath.h"

Camera CameraCreate() {
    Camera Camera;
    CameraReset(&Camera);
    return Camera;
}

void CameraReset(Camera* CameraPtr) {
    if (CameraPtr) {
        CameraPtr->EulerRotation = Vec3Zero();
        CameraPtr->Position = Vec3Zero();
        CameraPtr->Updated = false;
        CameraPtr->ViewMatrix = Mat4Identity();
    }
}

Vec3 CameraPositionGet(const Camera* CameraPtr) {
    if (CameraPtr) {
        return CameraPtr->Position;
    }
    return Vec3Zero();
}

void CameraPositionSet(Camera* CameraPtr, Vec3 Position) {
    if (CameraPtr) {
        CameraPtr->Position = Position;
        CameraPtr->Updated = true;
    }
}

Vec3 CameraRotationEulerGet(const Camera* CameraPtr) {
    if (CameraPtr) {
        return CameraPtr->EulerRotation;
    }
    return Vec3Zero();
}

void CameraRotationEulerSet(Camera* CameraPtr, Vec3 Rotation) {
    if (CameraPtr) {
        CameraPtr->EulerRotation = Rotation;
        CameraPtr->Updated = true;
    }
}

Mat4 CameraViewGet(Camera* CameraPtr) {
    if (CameraPtr) {
        if (CameraPtr->Updated) {
            Mat4 Rotation = Mat4EulerXYZ(CameraPtr->EulerRotation.x, CameraPtr->EulerRotation.y, CameraPtr->EulerRotation.z);
            Mat4 Translation = Mat4Translation(CameraPtr->Position);

            CameraPtr->ViewMatrix = Mat4Mul(Rotation, Translation);
            CameraPtr->ViewMatrix = Mat4Inverse(CameraPtr->ViewMatrix);

            CameraPtr->Updated = false;
        }
        return CameraPtr->ViewMatrix;
    }
    return Mat4Identity();
}

Vec3 CameraForward(Camera* CameraPtr) {
    if (CameraPtr) {
        Mat4 View = CameraViewGet(CameraPtr);
        return Mat4Forward(View);
    }
    return Vec3Zero();
}

Vec3 CameraBackward(Camera* CameraPtr) {
    if (CameraPtr) {
        Mat4 View = CameraViewGet(CameraPtr);
        return Mat4Backward(View);
    }
    return Vec3Zero();
}

Vec3 CameraLeft(Camera* CameraPtr) {
    if (CameraPtr) {
        Mat4 View = CameraViewGet(CameraPtr);
        return Mat4Left(View);
    }
    return Vec3Zero();
}

Vec3 CameraRight(Camera* CameraPtr) {
    if (CameraPtr) {
        Mat4 View = CameraViewGet(CameraPtr);
        return Mat4Right(View);
    }
    return Vec3Zero();
}

Vec3 CameraUp(Camera* CameraPtr) {
    if (CameraPtr) {
        Mat4 View = CameraViewGet(CameraPtr);
        return Mat4Up(View);
    }
    return Vec3Zero();
}

Vec3 CameraDown(Camera* CameraPtr) {
    if (CameraPtr) {
        Mat4 View = CameraViewGet(CameraPtr);
        return Mat4Down(View);
    }
    return Vec3Zero();
}

void CameraMoveForward(Camera* CameraPtr, Float32 Amount) {
    if (CameraPtr) {
        Vec3 Direction = CameraForward(CameraPtr);
        Direction = Vec3MulScalar(Direction, Amount);
        CameraPtr->Position = Vec3Add(CameraPtr->Position, Direction);
        CameraPtr->Updated = true;
    }
}

void CameraMoveBackward(Camera* CameraPtr, Float32 Amount) {
    if (CameraPtr) {
        Vec3 Direction = CameraBackward(CameraPtr);
        Direction = Vec3MulScalar(Direction, Amount);
        CameraPtr->Position = Vec3Add(CameraPtr->Position, Direction);
        CameraPtr->Updated = true;
    }
}

void CameraMoveLeft(Camera* CameraPtr, Float32 Amount) {
    if (CameraPtr) {
        Vec3 Direction = CameraLeft(CameraPtr);
        Direction = Vec3MulScalar(Direction, Amount);
        CameraPtr->Position = Vec3Add(CameraPtr->Position, Direction);
        CameraPtr->Updated = true;
    }
}

void CameraMoveRight(Camera* CameraPtr, Float32 Amount) {
    if (CameraPtr) {
        Vec3 Direction = CameraRight(CameraPtr);
        Direction = Vec3MulScalar(Direction, Amount);
        CameraPtr->Position = Vec3Add(CameraPtr->Position, Direction);
        CameraPtr->Updated = true;
    }
}

void CameraMoveUp(Camera* CameraPtr, Float32 Amount) {
    if (CameraPtr) {
        Vec3 Direction = Vec3Up();
        Direction = Vec3MulScalar(Direction, Amount);
        CameraPtr->Position = Vec3Add(CameraPtr->Position, Direction);
        CameraPtr->Updated = true;
    }
}

void CameraMoveDown(Camera* CameraPtr, Float32 Amount) {
    if (CameraPtr) {
        Vec3 Direction = Vec3Down();
        Direction = Vec3MulScalar(Direction, Amount);
        CameraPtr->Position = Vec3Add(CameraPtr->Position, Direction);
        CameraPtr->Updated = true;
    }
}

void CameraYaw(Camera* CameraPtr, Float32 Amount) {
    if (CameraPtr) {
        CameraPtr->EulerRotation.y += Amount;
        CameraPtr->Updated = true;
    }
}

void CameraPitch(Camera* CameraPtr, Float32 Amount) {
    if (CameraPtr) {
        CameraPtr->EulerRotation.x += Amount;

        // Clamp to avoid Gimball lock.
        static const Float32 Limit = 1.55334306f;  // 89 degrees, or equivalent to DegreesToRadians(89.0f);
        CameraPtr->EulerRotation.x = FCLAMP(CameraPtr->EulerRotation.x, -Limit, Limit);

        CameraPtr->Updated = true;
    }
}