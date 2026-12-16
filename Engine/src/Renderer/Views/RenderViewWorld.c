#include "RenderViewWorld.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/Event.h"
#include "Math/FMath.h"
#include "Math/Transform.h"
#include "Containers/Vector.h"
#include "Renderer/CrystalDef.inl"
#include "Systems/MaterialSystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/CameraSystem.h"
#include "Renderer/CrystalFrontend.h"

typedef struct RenderViewWorldInternalData {
    UInt32 ShaderID;
    Float32 FOV;
    Float32 NearClip;
    Float32 FarClip;
    Mat4 ProjectionMatrix;
    Camera* WorldCamera;
    Vec4 AmbientColor;
    UInt32 RenderMode;
} RenderViewWorldInternalData;

Bool8 RenderViewOnEvent(UInt16 Code, void* Sender, void* ReceiverInst, EventContext Context) {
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
    }

    // Event purposely not handled to allow other listeners to get this.
    return false;
}

Bool8 RenderViewWorldOnCreate(struct RenderView* Self) {
    if (Self) {
        Self->InternalData = FMAllocate(sizeof(RenderViewWorldInternalData), MEMORY_TAG_RENDERER);
        RenderViewWorldInternalData* Data = (RenderViewWorldInternalData*)Self->InternalData;

        // Get either the custom shader override or the defined default.
        const char* ShaderName = Self->CustomShaderName ? Self->CustomShaderName : BuiltinShaderNameMaterial;
        Data->ShaderID = ShaderSystemGetID(ShaderName);

        // TODO: Set from configuration.
        Data->NearClip = 0.001f;
        Data->FarClip = 1000.0f;
        Data->FOV = DegreesToRadians(70.0f);

        // Default
        Data->ProjectionMatrix = Mat4Perspective(Data->FOV, 1280/720.0f, Data->NearClip, Data->FarClip);
        Data->WorldCamera = CameraSystemGetDefault();

        // TODO: Get from Scene
        Data->AmbientColor = (Vec4){.r = 0.2f, .g = 0.2f, .b = 0.2f, .a = 1.0f};

        // Listen for mode changes.
        if (!EventRegister(EVENT_SET_RENDER_MODE, Self, RenderViewOnEvent)) {
            FLERROR("Unable to listen for render mode set event, creation failed.");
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
            Self->Renderpasses[i]->RenderArea.x = 0;
            Self->Renderpasses[i]->RenderArea.y = 0;
            Self->Renderpasses[i]->RenderArea.z = Width;
            Self->Renderpasses[i]->RenderArea.w = Height;
        }
    }
}

Bool8 RenderViewWorldOnBuildPacket(const struct RenderView* Self, void* Data, struct RenderViewPacket* Packet) {
    if (!Self || !Data || !Packet) {
        FLWARN("RenderViewWorldOnBuildPacket requires valid pointer to view, packet, and data.");
        return false;
    }

    MeshPacketData* MeshData = (MeshPacketData*)Data;
    RenderViewWorldInternalData* InternalData = (RenderViewWorldInternalData*)Self->InternalData;

    Packet->Geometries = VectorCreate(GeometryRenderData);
    Packet->View = Self;

    // Set matrices, etc.
    Packet->ProjectionMatrix = InternalData->ProjectionMatrix;
    Packet->ViewMatrix = CameraViewGet(InternalData->WorldCamera);
    Packet->ViewPosition = CameraPositionGet(InternalData->WorldCamera);
    Packet->AmbientColor = InternalData->AmbientColor;

    // Obtain all geometries from the current scene.
    // Iterate all meshes and add them to the packet's geometries collection
    for (UInt32 i = 0; i < MeshData->MeshCount; ++i) {
        Mesh* MeshPtr = &MeshData->Meshes[i];
        for (UInt32 j = 0; j < MeshPtr->GeometryCount; ++j) {
            // Only add meshes with _no_ transparency.
            // TODO: Add something to material to check for transparency.
            if ((MeshPtr->Geometries[j]->Material->BaseColorMap.Texture->Flags & TEXTURE_FLAG_HAS_TRANSPARENCY) == 0) {
                GeometryRenderData RenderData;
                RenderData.Geometry = MeshPtr->Geometries[j];
                RenderData.Model = TransformGetWorld(&MeshPtr->Transform);
                VectorAppend(Packet->Geometries, RenderData);
                Packet->GeometryCount++;
            }
        }
    }

    return true;
}
Bool8 RenderViewWorldOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex) {
    RenderViewWorldInternalData* Data = (RenderViewWorldInternalData*)Self->InternalData;
    UInt32 ShaderID = Data->ShaderID;

    for (UInt32 p = 0; p < Self->RenderpassCount; ++p) {
        Renderpass* Pass = Self->Renderpasses[p];
        if (!CrystalRenderpassBegin(Pass, &Pass->Targets[RenderTargetIndex])) {
            FLERROR("RenderViewWorldOnRender pass index %u failed to start.", p);
            return false;
        }

        if (!ShaderSystemUseByID(ShaderID)) {
            FLERROR("Failed to use material shader. Render frame failed.");
            return false;
        }

        // Apply globals
        // TODO: Find a generic way to request data such as ambient color (which should be from a scene),
        // and mode (from the renderer)
        if (!MaterialSystemApplyGlobal(ShaderID, &Packet->ProjectionMatrix, &Packet->ViewMatrix, &Packet->AmbientColor, &Packet->ViewPosition, Data->RenderMode)) {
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

        if (!CrystalRenderpassEnd(Pass)) {
            FLERROR("RenderViewWorldOnRender pass index %u failed to end.", p);
            return false;
        }
    }

    return true;
}