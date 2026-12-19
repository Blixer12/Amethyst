#include "GeometryUtils.h"

#include "FMath.h"
#include "Core/Logger.h"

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
        
        Vec3 T3 = Vec3MulScalar(Tangent, Handedness);
        Vertices[Index0].Tangent = T3;
        Vertices[Index1].Tangent = T3;
        Vertices[Index2].Tangent = T3;
    }
}

Bool8 Vertex3DEqual(Vertex3D Vert0, Vertex3D Vert1) {
    return Vec3Compare(Vert0.Position, Vert1.Position, F_FLOAT_EPSILON) &&
           Vec3Compare(Vert0.Normal, Vert1.Normal, F_FLOAT_EPSILON) &&
           Vec2Compare(Vert0.TextureCoordinates, Vert1.TextureCoordinates, F_FLOAT_EPSILON) &&
           Vec4Compare(Vert0.Color, Vert1.Color, F_FLOAT_EPSILON) &&
           Vec3Compare(Vert0.Tangent, Vert1.Tangent, F_FLOAT_EPSILON);
}

void ReassignIndex(UInt32 IndexCount, UInt32* Indices, UInt32 From, UInt32 To) {
    for (UInt32 i = 0; i < IndexCount; ++i) {
        if (Indices[i] == From) {
            Indices[i] = To;
        } else if (Indices[i] > From) {
            // Pull in all indices higher than 'From' by 1.
            Indices[i]--;
        }
    }
}

void GeometryDeduplicateVertices(UInt32 VertexCount, Vertex3D* Vertices, UInt32 IndexCount, UInt32* Indices, UInt32* OutVertexCount, Vertex3D** OutVertices) {
    // Create new arrays for the collection to sit in.
    Vertex3D* UniqueVerts = FMAllocate(sizeof(Vertex3D) * VertexCount, MEMORY_TAG_ARRAY);
    *OutVertexCount = 0;

    UInt32 FoundCount = 0;
    for (UInt32 v = 0; v < VertexCount; ++v) {
        Bool8 Found = false;
        for (UInt32 u = 0; u < *OutVertexCount; ++u) {
            if (Vertex3DEqual(Vertices[v], UniqueVerts[u])) {
                // Reassign indices, do _not_ copy
                ReassignIndex(IndexCount, Indices, v - FoundCount, u);
                Found = true;
                FoundCount++;
                break;
            }
        }

        if (!Found) {
            // Copy over to unique.
            UniqueVerts[*OutVertexCount] = Vertices[v];
            (*OutVertexCount)++;
        }
    }

    // Allocate new vertices array
    *OutVertices = FMAllocate(sizeof(Vertex3D) * (*OutVertexCount), MEMORY_TAG_ARRAY);
    // Copy over unique
    FMCopyMemory(*OutVertices, UniqueVerts, sizeof(Vertex3D) * (*OutVertexCount));
    // Destroy temp array
    FMFree(UniqueVerts, sizeof(Vertex3D) * VertexCount, MEMORY_TAG_ARRAY);

    UInt32 RemovedCount = VertexCount - *OutVertexCount;
    FLDEBUG("GeometryDeduplicateVertices: removed %d vertices, Original/Now %d/%d.", RemovedCount, VertexCount, *OutVertexCount);
}