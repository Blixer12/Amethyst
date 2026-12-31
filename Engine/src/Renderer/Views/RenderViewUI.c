#include "RenderViewUI.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/Event.h"
#include "Math/FMath.h"
#include "Math/Transform.h"
#include "Memory/LinearAllocator.h"
#include "Containers/Vector.h"
#include "Renderer/CrystalDef.inl"
#include "Systems/ResourceSystem.h"
#include "Systems/MaterialSystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/RenderViewSystem.h"
#include "Renderer/CrystalFrontend.h"
#include "Resources/UIText.h"

typedef struct RenderViewUIInternalData {
    Shader* Shader;
    Float32 NearClip;
    Float32 FarClip;
    Mat4 ProjectionMatrix;
    Mat4 ViewMatrix;
    UInt16 DiffuseMapLocation;
    UInt16 DiffuseColorLocation;
    UInt16 ModelLocation;
    // UInt32 RenderMode;
} RenderViewUIInternalData;

static Bool8 RenderViewOnEvent(UInt16 Code, void* Sender, void* ReceiverInst, EventContext Context) {
    (void)Sender;
    RenderView* Self = (RenderView*)ReceiverInst;
    if (!Self) {
        return false;
    }

    switch (Code) {
        case EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED:
            RenderViewSystemRegenerateRenderTargets(Self);
            // This needs to be consumed by other views, so consider it _not_ handled.
            return false;
    }

    // Event purposely not handled to allow other listeners to get this.
    return false;
}

Bool8 RenderViewUIOnCreate(struct RenderView* Self) {
    if (Self) {
        Self->InternalData = FMAllocate(sizeof(RenderViewUIInternalData), MEMORY_TAG_RENDERER);
        RenderViewUIInternalData* Data = (RenderViewUIInternalData*)Self->InternalData;

        // Get either the custom shader override or the defined default.
        const char* ShaderName = "Shader.Builtin.UI";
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

        Data->Shader = ShaderSystemGet(Self->CustomShaderName ? Self->CustomShaderName : ShaderName);
        Data->DiffuseMapLocation = ShaderSystemUniformIndex(Data->Shader, "DiffuseTexture");
        Data->DiffuseColorLocation = ShaderSystemUniformIndex(Data->Shader, "DiffuseColor");
        Data->ModelLocation = ShaderSystemUniformIndex(Data->Shader, "Model");

        // TODO: Set from configuration.
        Data->NearClip = -100.0f;
        Data->FarClip = 100.0f;

        // Default
        Data->ProjectionMatrix = Mat4Orthographic(0.0f, 1280.0f, 720.0f, 0.0f, Data->NearClip, Data->FarClip);
        Data->ViewMatrix = Mat4Identity();

        if (!EventRegister(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, Self, RenderViewOnEvent)) {
            FLERROR("Unable to listen for refresh required event, creation failed.");
            return false;
        }

        return true;
    }
    FLERROR("RenderViewUIOnCreate - Requires a valid pointer to a view.");
    return false;
}

void RenderViewUIOnDestroy(struct RenderView* Self) {
    if (Self && Self->InternalData) {
        // Unregister from the event.
        EventUnregister(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, Self, RenderViewOnEvent);

        FMFree(Self->InternalData, sizeof(RenderViewUIInternalData), MEMORY_TAG_RENDERER);
        Self->InternalData = 0;
    }
}

void RenderViewUIOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height) {
    // Check if different. If so, regenerate projection matrix.
    if (Width != Self->Width || Height != Self->Height) {
        RenderViewUIInternalData* Data = (RenderViewUIInternalData*)Self->InternalData;

        Self->Width = Width;
        Self->Height = Height;
        Data->ProjectionMatrix = Mat4Orthographic(0.0f, (Float32)Self->Width, (Float32)Self->Height, 0.0f, Data->NearClip, Data->FarClip);

        for (UInt32 i = 0; i < Self->RenderpassCount; ++i) {
            Self->Renderpasses[i].RenderArea.x = 0.0f;
            Self->Renderpasses[i].RenderArea.y = 0.0f;
            Self->Renderpasses[i].RenderArea.z = (Float32)Width;
            Self->Renderpasses[i].RenderArea.w = (Float32)Height;
        }
    }
}

Bool8 RenderViewUIOnBuildPacket(const struct RenderView* Self, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* OutPacket) {
    if (!Self || !Data || !OutPacket) {
        FLWARN("RenderViewUIOnBuildPacket requires valid pointer to view, packet, and data.");
        return false;
    }

    UIPacketData* PacketData = (UIPacketData*)Data;
    RenderViewUIInternalData* InternalData = (RenderViewUIInternalData*)Self->InternalData;

    // TODO: This needs to stop, prob should get somewhere else
    OutPacket->Geometries = VectorCreate(GeometryRenderData);
    OutPacket->View = Self;

    // Set matrices, etc.
    OutPacket->ProjectionMatrix = InternalData->ProjectionMatrix;
    OutPacket->ViewMatrix = InternalData->ViewMatrix;

    // TODO: temp set extended data to the test text objects for now.
    OutPacket->ExtendedData = LinearAllocatorAllocate(FrameAllocator, sizeof(UIPacketData));
    FMCopyMemory(OutPacket->ExtendedData, PacketData, sizeof(UIPacketData));

    // Obtain all geometries from the current scene.
    // Iterate all meshes and add them to the packet's geometries collection
    for (UInt32 i = 0; i < PacketData->MeshData.MeshCount; ++i) {
        Mesh* MeshPtr = PacketData->MeshData.Meshes[i];
        for (UInt32 j = 0; j < MeshPtr->GeometryCount; ++j) {
            GeometryRenderData RenderData;
            RenderData.Geometry = MeshPtr->Geometries[j];
            RenderData.Model = TransformGetWorld(&MeshPtr->Transform);
            VectorAppend(OutPacket->Geometries, RenderData);
            OutPacket->GeometryCount++;
        }
    }

    return true;
}

void RenderViewUIOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet) {
    (void)Self;
    VectorDestroy(Packet->Geometries);
    FMZeroMemory(Packet, sizeof(RenderViewPacket));
}

Bool8 RenderViewUIOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex) {
    RenderViewUIInternalData* Data = (RenderViewUIInternalData*)Self->InternalData;
    UInt32 ShaderID = Data->Shader->ID;

    for (UInt32 p = 0; p < Self->RenderpassCount; ++p) {
        Renderpass* RenderpassPtr = &Self->Renderpasses[p];
        if (!CrystalRenderpassBegin(RenderpassPtr, &RenderpassPtr->Targets[RenderTargetIndex])) {
            FLERROR("RenderViewUIOnRender renderpass index %u failed to start.", p);
            return false;
        }

        if (!ShaderSystemUseByID(ShaderID)) {
            FLERROR("Failed to use UI shader. Render frame failed.");
            return false;
        }

        // Apply globals
        if (!MaterialSystemApplyGlobal(ShaderID, FrameNumber, &Packet->ProjectionMatrix, &Packet->ViewMatrix, 0, 0, 0)) {
            FLERROR("Failed to apply globals for UI shader. Render frame failed.");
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

        // Draw bitmap text
        UIPacketData* PacketData = (UIPacketData*)Packet->ExtendedData;  // array of texts
        for (UInt32 i = 0; i < PacketData->TextCount; ++i) {
            UIText* Text = PacketData->Texts[i];
            ShaderSystemBindInstance(Text->InstanceID);

            if (!ShaderSystemUniformSetByIndex(Data->DiffuseMapLocation, &Text->Font->Atlas)) {
                FLERROR("Failed to apply bitmap font diffuse map uniform.");
                return false;
            }

            // TODO: font color.
            static Vec4 WhiteColor = (Vec4){.r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f};  // white
            if (!ShaderSystemUniformSetByIndex(Data->DiffuseColorLocation, &WhiteColor)) {
                FLERROR("Failed to apply bitmap font diffuse color uniform.");
                return false;
            }
            Bool8 NeedsUpdate = Text->RenderFrameNumber != FrameNumber;
            ShaderSystemApplyInstance(NeedsUpdate);

            // Sync the frame number.
            Text->RenderFrameNumber = FrameNumber;

            // Apply the locals
            Mat4 Model = TransformGetWorld(&Text->Transform);
            if(!ShaderSystemUniformSetByIndex(Data->ModelLocation, &Model)) {
                FLERROR("Failed to apply model matrix for text");
            }

            UITextDraw(Text);
        }

        if (!CrystalRenderpassEnd(RenderpassPtr)) {
            FLERROR("RenderViewUIOnRender Renderpass index %u failed to end.", p);
            return false;
        }
    }

    return true;
}