#include "RenderViewWorld.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/Event.h"
#include "Math/FMath.h"
#include "Math/Transform.h"
#include "Memory/LinearAllocator.h"
#include "Containers/Vector.h"
#include "Systems/ResourceSystem.h"
#include "Systems/MaterialSystem.h"
#include "Systems/RenderViewSystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/CameraSystem.h"
#include "Renderer/CrystalFrontend.h"

typedef struct RenderViewWorldInternalData {
    Shader* Shader;
    Float32 FOV;
    Float32 NearClip;
    Float32 FarClip;
    Mat4 ProjectionMatrix;
    Camera* WorldCamera;
    Vec4 AmbientColor;
    UInt32 RenderMode;
} RenderViewWorldInternalData;

/** @brief A private structure used to sort geometry by distance from the camera. */
typedef struct GeometryDistance {
    /** @brief The geometry render data. */
    GeometryRenderData GData;
    /** @brief The distance from the camera. */
    Float32 Distance;
} GeometryDistance;

/**
 * @brief A private, recursive, in-place sort function for geometry_distance structures.
 *
 * @param Array The array of geometry_distance structures to be sorted.
 * @param LowIndex The low index to start the sort from (typically 0)
 * @param HighIndex The high index to end with (typically the array length - 1)
 * @param Ascending True to sort in ascending order; otherwise descending.
 */
static void QuickSort(GeometryDistance Array[], Int32 LowIndex, Int32 HighIndex, Bool8 Ascending);

static Bool8 RenderViewOnEvent(UInt16 Code, void* Sender, void* ReceiverInst, EventContext Context) {
    (void)Sender;
    RenderView* Self = (RenderView*)ReceiverInst;
    if (!Self) {
        return false;
    }
    RenderViewWorldInternalData* Data = (RenderViewWorldInternalData*)Self->InternalData;
    if (!Data) {
        return false;
    }

    switch (Code) {
        case EVENT_SET_RENDER_MODE: {
            Int32 Mode = Context.Data.Int32[0];
            switch (Mode) {
                default:
                case RENDERER_VIEW_MODE_DEFAULT:
                    FLDEBUG("Renderer mode set to default.");
                    Data->RenderMode = RENDERER_VIEW_MODE_DEFAULT;
                    break;
                case RENDERER_VIEW_MODE_LIGHTING:
                    FLDEBUG("Renderer mode set to lighting.");
                    Data->RenderMode = RENDERER_VIEW_MODE_LIGHTING;
                    break;
                case RENDERER_VIEW_MODE_NORMALS:
                    FLDEBUG("Renderer mode set to normals.");
                    Data->RenderMode = RENDERER_VIEW_MODE_NORMALS;
                    break;
            }
            return true;
        }

        case EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED:
            RenderViewSystemRegenerateRenderTargets(Self);
            // This needs to be consumed by other views, so consider it _not_ handled.
            return false;
    }

    // Event purposely not handled to allow other listeners to get this.
    return false;
}

Bool8 RenderViewWorldOnCreate(struct RenderView* Self) {
    if (Self) {
        Self->InternalData = FMAllocate(sizeof(RenderViewWorldInternalData), MEMORY_TAG_RENDERER);
        RenderViewWorldInternalData* Data = (RenderViewWorldInternalData*)Self->InternalData;

        // TODO: move to material system and get a reference here instead.
        // Builtin material shader.
        const char* ShaderName = "Shader.Builtin.Material";
        Resource ConfigResource;
        if (!ResourceSystemLoad(ShaderName, RESOURCE_TYPE_SHADER, 0, &ConfigResource)) {
            FLERROR("Failed to load builtin material shader.");
            return false;
        }
        ShaderConfig* Config = (ShaderConfig*)ConfigResource.Data;
        // NOTE: Assuming the first pass since that's all this view has.
        if (!ShaderSystemCreate(&Self->Renderpasses[0], Config)) {
            FLERROR("Failed to load builtin material shader.");
            return false;
        }
        ResourceSystemUnload(&ConfigResource);

        // Get either the custom shader override or the defined default.
        Data->Shader = ShaderSystemGet(Self->CustomShaderName ? Self->CustomShaderName : ShaderName);

        // TODO: Set from configuration.
        Data->NearClip = 0.001f;
        Data->FarClip = 1000.0f;
        Data->FOV = DegreesToRadians(70.0f);

        // Default
        Data->ProjectionMatrix = Mat4Perspective(Data->FOV, 1280/720.0f, Data->NearClip, Data->FarClip);
        Data->WorldCamera = CameraSystemGetDefault();

        // TODO: Get from Scene
        Data->AmbientColor = (Vec4){.r = 0.4f, .g = 0.4f, .b = 0.4f, .a = 1.0f};

        // Listen for mode changes.
        if (!EventRegister(EVENT_SET_RENDER_MODE, Self, RenderViewOnEvent)) {
            FLERROR("Unable to listen for render mode set event, creation failed.");
            return false;
        }

        if (!EventRegister(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, Self, RenderViewOnEvent)) {
            FLERROR("Unable to listen for refresh required event, creation failed.");
            return false;
        }

        return true;
    }
    FLERROR("RenderViewWorldOnCreate - Requires a valid pointer to a view.");
    return false;
}

void RenderViewWorldOnDestroy(struct RenderView* Self) {
    if (Self && Self->InternalData) {
        EventUnregister(EVENT_SET_RENDER_MODE, Self, RenderViewOnEvent);

        // Unregister from the event
        EventUnregister(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, Self, RenderViewOnEvent);

        FMFree(Self->InternalData, sizeof(RenderViewWorldInternalData), MEMORY_TAG_RENDERER);
        Self->InternalData = 0;
    }
}

void RenderViewWorldOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height) {
    // Check if different. If so, regenerate projection matrix.
    if (Width != Self->Width || Height != Self->Height) {
        RenderViewWorldInternalData* Data = Self->InternalData;

        Self->Width = Width;
        Self->Height = Height;
        Float32 Aspect = (Float32)Self->Width / Self->Height;
        Data->ProjectionMatrix = Mat4Perspective(Data->FOV, Aspect, Data->NearClip, Data->FarClip);

        for (UInt32 i = 0; i < Self->RenderpassCount; ++i) {
            Self->Renderpasses[i].RenderArea.x = 0;
            Self->Renderpasses[i].RenderArea.y = 0;
            Self->Renderpasses[i].RenderArea.z = Width;
            Self->Renderpasses[i].RenderArea.w = Height;
        }
    }
}

Bool8 RenderViewWorldOnBuildPacket(const struct RenderView* Self, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* OutPacket) {
    (void)FrameAllocator;
    if (!Self || !Data || !OutPacket) {
        FLWARN("RenderViewWorldOnBuildPacket requires valid pointer to view, packet, and data.");
        return false;
    }

    MeshPacketData* MeshData = (MeshPacketData*)Data;
    RenderViewWorldInternalData* InternalData = (RenderViewWorldInternalData*)Self->InternalData;

    OutPacket->Geometries = VectorCreate(GeometryRenderData);
    OutPacket->View = Self;

    // Set matrices, etc.
    OutPacket->ProjectionMatrix = InternalData->ProjectionMatrix;
    OutPacket->ViewMatrix = CameraViewGet(InternalData->WorldCamera);
    OutPacket->ViewPosition = CameraPositionGet(InternalData->WorldCamera);
    OutPacket->AmbientColor = InternalData->AmbientColor;

    // Obtain all geometries from the current scene.
    
    GeometryDistance* GeometryDistances = VectorCreate(GeometryDistance);
    
    for (UInt32 i = 0; i < MeshData->MeshCount; ++i) {
        Mesh* MeshPtr = MeshData->Meshes[i];
        Mat4 Model = TransformGetWorld(&MeshPtr->Transform);
        for (UInt32 j = 0; j < MeshPtr->GeometryCount; ++j) {
            GeometryRenderData RenderData;
            RenderData.Geometry = MeshPtr->Geometries[j];
            RenderData.Model = Model;
            // TODO: Add something to material to check for transparency.
            if ((MeshPtr->Geometries[j]->Material->BaseColorMap.Texture->Flags & TEXTURE_FLAG_HAS_TRANSPARENCY) == 0) {
                // Only add meshes with _no_ transparency.
                VectorAppend(OutPacket->Geometries, RenderData);
                OutPacket->GeometryCount++;
            } else {
                // For meshes _with_ transparency, add them to a separate list to be sorted by distance later.
                // Get the center, extract the global position from the model matrix and add it to the center,
                // then calculate the distance between it and the camera, and finally save it to a list to be sorted.
                // NOTE: This isn't perfect for translucent meshes that intersect, but is enough for our purposes now.
                Vec3 Center = Vec3Transform(RenderData.Geometry->Center, Model);
                Float32 Distance = Vec3Distance(Center, InternalData->WorldCamera->Position);

                GeometryDistance GDist;
                GDist.Distance = Fabs(Distance);
                GDist.GData = RenderData;

                VectorAppend(GeometryDistances, GDist);
            }
        }
    }

    // Sort the distances
    UInt32 GeometryCount = VectorSize(GeometryDistances);
    if (GeometryCount > 1) {
        QuickSort(GeometryDistances, 0, (Int32)GeometryCount - 1, false);
    }
    
    // Add them to the packet geometry.
    for (UInt32 i = 0; i < GeometryCount; ++i) {
        VectorAppend(OutPacket->Geometries, GeometryDistances[i].GData);
        OutPacket->GeometryCount++;
    }

    VectorDestroy(GeometryDistances);

    return true;
}

void RenderViewWorldOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet) {
    (void)Self;
    VectorDestroy(Packet->Geometries);
    FMZeroMemory(Packet, sizeof(RenderViewPacket));
}

Bool8 RenderViewWorldOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex) {
    RenderViewWorldInternalData* Data = (RenderViewWorldInternalData*)Self->InternalData;
    UInt32 ShaderID = Data->Shader->ID;

    for (UInt32 p = 0; p < Self->RenderpassCount; ++p) {
        Renderpass* RenderpassPtr = &Self->Renderpasses[p];
        if (!CrystalRenderpassBegin(RenderpassPtr, &RenderpassPtr->Targets[RenderTargetIndex])) {
            FLERROR("RenderViewWorldOnRender renderpass index %u failed to start.", p);
            return false;
        }

        if (!ShaderSystemUseByID(ShaderID)) {
            FLERROR("Failed to use material shader. Render frame failed.");
            return false;
        }

        // Apply globals
        // TODO: Find a generic way to request data such as ambient color (which should be from a scene),
        // and mode (from the renderer)
        if (!MaterialSystemApplyGlobal(ShaderID, FrameNumber, &Packet->ProjectionMatrix, &Packet->ViewMatrix, &Packet->AmbientColor, &Packet->ViewPosition, Data->RenderMode)) {
            FLERROR("Failed to apply globals for material shader. Render frame failed.");
            return false;
        }

        // Draw geometries.
        UInt32 Count = Packet->GeometryCount;
        for (UInt32 i = 0; i < Count; ++i) {
            Material* MaterialPtr = 0;
            if (Packet->Geometries[i].Geometry->Material) {
                MaterialPtr = Packet->Geometries[i].Geometry->Material;
            } else {
                MaterialPtr = MaterialSystemGetDefault();
            }

            // Update the material if it hasn't already been this frame. This keeps the
            // same material from being updated multiple times. It still needs to be bound
            // either way, so this check result gets passed to the backend which either
            // updates the internal shader bindings and binds them, or only binds them.
            Bool8 NeedsUpdate = MaterialPtr->RenderFrameNumber != FrameNumber;
            if (!MaterialSystemApplyInstance(MaterialPtr, NeedsUpdate)) {
                FLWARN("Failed to apply material '%s'. Skipping draw.", MaterialPtr->Name);
                continue;
            } else {
                // Sync the frame number.
                MaterialPtr->RenderFrameNumber = FrameNumber;
            }

            // Apply the locals
            MaterialSystemApplyLocal(MaterialPtr, &Packet->Geometries[i].Model);

            // Draw it.
            CrystalDrawGeometry(&Packet->Geometries[i]);
        }

        if (!CrystalRenderpassEnd(RenderpassPtr)) {
            FLERROR("RenderViewWorldOnRender renderpass index %u failed to end.", p);
            return false;
        }
    }

    return true;
}

// Guarded Quicksort for GeometryDistance (InsertionSort + DepthLimit -> HeapSort)

static void Swap(GeometryDistance* A, GeometryDistance* B) {
    GeometryDistance Temp = *A;
    *A = *B;
    *B = Temp;
}

static Bool8 ShouldComeBefore(const GeometryDistance* Left, const GeometryDistance* Right, Bool8 Ascending) {
    if (Ascending) {
        return Left->Distance < Right->Distance;
    }
    return Left->Distance > Right->Distance;
}

static void InsertionSortRange(GeometryDistance Array[], Int32 LowIndex, Int32 HighIndex, Bool8 Ascending) {
    for (Int32 i = LowIndex + 1; i <= HighIndex; ++i) {
        GeometryDistance Key = Array[i];
        Int32 j = i - 1;

        while (j >= LowIndex && ShouldComeBefore(&Key, &Array[j], Ascending)) {
            Array[j + 1] = Array[j];
            --j;
        }
        Array[j + 1] = Key;
    }
}

static void SiftDown(GeometryDistance Array[], Int32 RootOffset, Int32 HeapSize, Int32 BaseIndex, Bool8 Ascending) {
    while (true) {
        Int32 LeftChild = RootOffset * 2 + 1;
        if (LeftChild >= HeapSize) {
            break;
        }

        Int32 LargestOffset = RootOffset;
        if (ShouldComeBefore(&Array[BaseIndex + LargestOffset], &Array[BaseIndex + LeftChild], Ascending)) {
            LargestOffset = LeftChild;
        }

        Int32 RightChild = LeftChild + 1;
        if (RightChild < HeapSize && ShouldComeBefore(&Array[BaseIndex + LargestOffset], &Array[BaseIndex + RightChild], Ascending)) {
            LargestOffset = RightChild;
        }

        if (LargestOffset == RootOffset) {
            break;
        }

        Swap(&Array[BaseIndex + RootOffset], &Array[BaseIndex + LargestOffset]);
        RootOffset = LargestOffset;
    }
}

static void HeapSortRange(GeometryDistance Array[], Int32 LowIndex, Int32 HighIndex, Bool8 Ascending) {
    Int32 Count = HighIndex - LowIndex + 1;
    if (Count <= 1) {
        return;
    }

    for (Int32 Start = (Count - 2) / 2; Start >= 0; --Start) {
        SiftDown(Array, Start, Count, LowIndex, Ascending);
    }

    for (Int32 End = Count - 1; End > 0; --End) {
        Swap(&Array[LowIndex], &Array[LowIndex + End]);
        SiftDown(Array, 0, End, LowIndex, Ascending);
    }
}

static Int32 Partition(GeometryDistance Array[], Int32 LowIndex, Int32 HighIndex, Bool8 Ascending) {
    GeometryDistance Pivot = Array[HighIndex];
    Int32 i = LowIndex - 1;

    for (Int32 j = LowIndex; j <= HighIndex - 1; ++j) {
        if (ShouldComeBefore(&Array[j], &Pivot, Ascending)) {
            ++i;
            Swap(&Array[i], &Array[j]);
        }
    }
    Swap(&Array[i + 1], &Array[HighIndex]);
    return i + 1;
}

static Int32 ComputeMaxDepth(Int32 Count) {
    Int32 Depth = 0;
    Int32 Value = Count;
    while (Value > 1) {
        Value >>= 1;
        ++Depth;
    }
    return Depth * 2;
}

static void QuickSortGuardedInternal(GeometryDistance Array[], Int32 LowIndex, Int32 HighIndex, Bool8 Ascending, Int32 DepthLimit) {
    const Int32 InsertionThreshold = 16;

    while (LowIndex < HighIndex) {
        if ((HighIndex - LowIndex) <= InsertionThreshold) {
            InsertionSortRange(Array, LowIndex, HighIndex, Ascending);
            break;
        }

        if (DepthLimit <= 0) {
            HeapSortRange(Array, LowIndex, HighIndex, Ascending);
            break;
        }

        --DepthLimit;
        Int32 PartitionIndex = Partition(Array, LowIndex, HighIndex, Ascending);

        // Recurse on the smaller side first to keep call-stack depth bounded.
        if ((PartitionIndex - LowIndex) < (HighIndex - PartitionIndex)) {
            QuickSortGuardedInternal(Array, LowIndex, PartitionIndex - 1, Ascending, DepthLimit);
            LowIndex = PartitionIndex + 1;
        } else {
            QuickSortGuardedInternal(Array, PartitionIndex + 1, HighIndex, Ascending, DepthLimit);
            HighIndex = PartitionIndex - 1;
        }
    }
}

static void QuickSort(GeometryDistance Array[], Int32 LowIndex, Int32 HighIndex, Bool8 Ascending) {
    if (!Array || LowIndex >= HighIndex) {
        return;
    }
    Int32 Count = HighIndex - LowIndex + 1;
    Int32 MaxDepth = ComputeMaxDepth(Count);
    QuickSortGuardedInternal(Array, LowIndex, HighIndex, Ascending, MaxDepth);
}