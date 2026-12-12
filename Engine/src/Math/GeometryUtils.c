#include "GeometryUtils.h"

#include "FMath.h"

void GeometryGenerateNormals(UInt32 VertexCount, Vertex3D* Vertices, UInt32 IndexCount, UInt32* Indices) {
    (void)VertexCount;
    for (UInt32 i = 0; i < IndexCount; i += 3) {
        UInt32 Index0 = Indices[i + 0];
        UInt32 Index1 = Indices[i + 1];
        UInt32 Index2 = Indices[i + 2];

        Vec3 Edge1 = Vec3Sub(Vertices[Index1].Position, Vertices[Index0].Position);
        Vec3 Edge2 = Vec3Sub(Vertices[Index2].Position, Vertices[Index0].Position);

        Vec3 Normal = Vec3Normalized(Vec3Cross(Edge1, Edge2));

        // NOTE: This just generates a face normal. Smoothing out should be done in a separate pass if desired.
        Vertices[Index0].Normal = Normal;
        Vertices[Index1].Normal = Normal;
        Vertices[Index2].Normal = Normal;
    }
}

void GeometryGenerateTangents(UInt32 VertexCount, Vertex3D* Vertices, UInt32 IndexCount, UInt32* Indices) {
    (void)VertexCount;
    for (UInt32 i = 0; i < IndexCount; i += 3) {
        UInt32 Index0 = Indices[i + 0];
        UInt32 Index1 = Indices[i + 1];
        UInt32 Index2 = Indices[i + 2];

        Vec3 Edge1 = Vec3Sub(Vertices[Index1].Position, Vertices[Index0].Position);
        Vec3 Edge2 = Vec3Sub(Vertices[Index2].Position, Vertices[Index0].Position);

        Float32 DeltaU1 = Vertices[Index1].TextureCoordinates.x - Vertices[Index0].TextureCoordinates.x;
        Float32 DeltaV1 = Vertices[Index1].TextureCoordinates.y - Vertices[Index0].TextureCoordinates.y;

        Float32 DeltaU2 = Vertices[Index2].TextureCoordinates.x - Vertices[Index0].TextureCoordinates.x;
        Float32 DeltaV2 = Vertices[Index2].TextureCoordinates.y - Vertices[Index0].TextureCoordinates.y;

        Float32 Dividend = (DeltaU1 * DeltaV2 - DeltaU2 * DeltaV1);
        Float32 Factor = 1.0f / Dividend;

        Vec3 Tangent = (Vec3){
            .x = (Factor * (DeltaV2 * Edge1.x - DeltaV1 * Edge2.x)),
            .y = (Factor * (DeltaV2 * Edge1.y - DeltaV1 * Edge2.y)),
            .z = (Factor * (DeltaV2 * Edge1.z - DeltaV1 * Edge2.z))};

        Tangent = Vec3Normalized(Tangent);

        Float32 Sx = DeltaU1, Sy = DeltaU2;
        Float32 Tx = DeltaV1, Ty = DeltaV2;
        Float32 Handedness = ((Tx * Sy - Ty * Sx) < 0.0f) ? -1.0f : 1.0f;
        Vec4 T4 = Vec4FromVec3(Tangent, Handedness);
        Vertices[Index0].Tangent = T4;
        Vertices[Index1].Tangent = T4;
        Vertices[Index2].Tangent = T4;
    }
}