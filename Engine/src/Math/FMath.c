#include "FMath.h"
#include "Platform/Platform.h"

#include <math.h>
#include <stdlib.h>

static Bool8 RandomSeed = false;

Float32 Fsin(Float32 x) {
    return sinf(x);
}

Float32 Fcos(Float32 x) {
    return cosf(x);
}

Float32 Ftan(Float32 x) {
    return tanf(x);
}

Float32 Facos(Float32 x) {
    return acosf(x);
}

Float32 Fsqrt(Float32 x) {
    return sqrtf(x);
}

Float32 Fabs(Float32 x) {
    return fabsf(x);
}

Int32 FRandom() {
    if (!RandomSeed) {
        srand((UInt32)PlatformGetAbsoluteTime());
        RandomSeed = true;
    }
    return rand();
}

Int32 FRandomInRange(Int32 min, Int32 max) {
    if (!RandomSeed) {
        srand((UInt32)PlatformGetAbsoluteTime());
        RandomSeed = true;
    }
    return (rand() % (max - min + 1)) + min;
}

Float32 FloatFRandom() {
    return (float)FRandom() / (Float32)RAND_MAX;
}

Float32 FloatFRandomInRange(Float32 min, Float32 max) {
    return min + ((float)FRandom() / ((Float32)RAND_MAX / (max - min)));
}

Float32 Fmod(Float32 Value, Float32 Mod) {
 return fmodf(Value, Mod);
}

Plane3D Plane3DCreate(Vec3 Origin, Vec3 Normal) {
    Plane3D Plane;
    Plane.Normal = Vec3Normalized(Normal);
    Plane.Distance = Vec3Dot(Plane.Normal, Origin);
    return Plane;
}

Frustum FrustumCreate(const Vec3* Position, const Vec3* Forward, const Vec3* Right, const Vec3* Up, Float32 Aspect, Float32 FOV, Float32 Near, Float32 Far) {
    Frustum FrustumOut;

    Float32 HalfV = Far * tanf(FOV * 0.5f);
    Float32 HalfH = HalfV * Aspect;
    Vec3 ForwardVec = *Forward;
    Vec3 ForwardFar = Vec3MulScalar(ForwardVec, Far);

    // Near, far, right, left, bottom, top
    FrustumOut.Sides[0] = Plane3DCreate(Vec3Add(Vec3MulScalar(ForwardVec, Near), *Position), ForwardVec);
    FrustumOut.Sides[1] = Plane3DCreate(Vec3Add(*Position, ForwardFar), Vec3MulScalar(ForwardVec, -1.0f));
    FrustumOut.Sides[2] = Plane3DCreate(*Position, Vec3Cross(*Up, Vec3Add(ForwardFar, Vec3MulScalar(*Right, HalfH))));
    FrustumOut.Sides[3] = Plane3DCreate(*Position, Vec3Cross(Vec3Sub(ForwardFar, Vec3MulScalar(*Right, HalfH)), *Up));
    FrustumOut.Sides[4] = Plane3DCreate(*Position, Vec3Cross(*Right, Vec3Sub(ForwardFar, Vec3MulScalar(*Up, HalfV))));
    FrustumOut.Sides[5] = Plane3DCreate(*Position, Vec3Cross(Vec3Add(ForwardFar, Vec3MulScalar(*Up, HalfV)), *Right));

    return FrustumOut;
}

Float32 PlaneSignedDistance(const Plane3D* Plane, const Vec3* Position) {
    return Vec3Dot(Plane->Normal, *Position) - Plane->Distance;
}

Bool8 PlaneIntersectsSphere(const Plane3D* Plane, const Vec3* Center, Float32 Radius) {
    return PlaneSignedDistance(Plane, Center) > -Radius;
}

Bool8 FrustumIntersectsSphere(const Frustum* FrustumPtr, const Vec3* Center, Float32 Radius) {
    for (UInt8 i = 0; i < 6; ++i) {
        if (!PlaneIntersectsSphere(&FrustumPtr->Sides[i], Center, Radius)) {
            return false;
        }
    }
    return true;
}

Bool8 PlaneIntersectsAABB(const Plane3D* Plane, const Vec3* Center, const Vec3* Extents) {
    Float32 RadiusProjection = Extents->x * Fabs(Plane->Normal.x) +
                             Extents->y * Fabs(Plane->Normal.y) +
                             Extents->z * Fabs(Plane->Normal.z);

    return -RadiusProjection <= PlaneSignedDistance(Plane, Center);
}

Bool8 FrustumIntersectsAABB(const Frustum* FrustumPtr, const Vec3* Center, const Vec3* Extents) {
    for (UInt8 i = 0; i < 6; ++i) {
        if (!PlaneIntersectsAABB(&FrustumPtr->Sides[i], Center, Extents)) {
            return false;
        }
    }
    return true;
}