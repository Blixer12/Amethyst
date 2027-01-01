#include "RenderViewSkybox.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/Event.h"
#include "Math/FMath.h"
#include "Math/Transform.h"
#include "Resources/Skybox.h"
#include "Containers/Vector.h"
#include "Systems/ResourceSystem.h"
#include "Systems/MaterialSystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/CameraSystem.h"
#include "Systems/RenderViewSystem.h"
#include "Renderer/CrystalFrontend.h"

typedef struct RenderViewSkyboxInternalData {
    Shader* Shader;
    Float32 FOV;
    Float32 NearClip;
    Float32 FarClip;
    Mat4 ProjectionMatrix;
    Camera* WorldCamera;

    // uniform locations
    UInt16 ProjectionLocation;
    UInt16 ViewLocation;
    UInt16 CubeMapLocation;
} RenderViewSkyboxInternalData;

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

Bool8 RenderViewSkyboxOnCreate(struct RenderView* Self) {
    if (Self) {
        Self->InternalData = FMAllocate(sizeof(RenderViewSkyboxInternalData), MEMORY_TAG_RENDERER);
        RenderViewSkyboxInternalData* Data = Self->InternalData;

        // Builtin skybox shader.
        const char* ShaderName = "Shader.Builtin.Skybox";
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

        // Get a pointer to the shader.
        Data->Shader = ShaderSystemGet(Self->CustomShaderName ? Self->CustomShaderName : ShaderName);
        Data->ProjectionLocation = ShaderSystemUniformIndex(Data->Shader, "Projection");
        Data->ViewLocation = ShaderSystemUniformIndex(Data->Shader, "View");
        Data->CubeMapLocation = ShaderSystemUniformIndex(Data->Shader, "CubeTexture");

        // TODO: Set from configuration.
        Data->NearClip = 0.001f;
        Data->FarClip = 1000.0f;
        Data->FOV = DegreesToRadians(70.0f);

        // Default
        Data->ProjectionMatrix = Mat4Perspective(Data->FOV, 1280 / 720.0f, Data->NearClip, Data->FarClip);
        Data->WorldCamera = CameraSystemGetDefault();

        if (!EventRegister(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, Self, RenderViewOnEvent)) {
            FLERROR("Unable to listen for refresh required event, creation failed.");
            return false;
        }

        return true;
    }
    FLERROR("RenderViewSkyboxOnCreate - Requires a valid pointer to a view.");
    return false;
}

void RenderViewSkyboxOnDestroy(struct RenderView* Self) {
    if (Self && Self->InternalData) {
        // Unregister from the event.
        EventUnregister(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, Self, RenderViewOnEvent);

        // NOTE: shader is automatically destroyed by that system on shutdown.

        FMFree(Self->InternalData, sizeof(RenderViewSkyboxInternalData), MEMORY_TAG_RENDERER);
        Self->InternalData = 0;
    }
}

void RenderViewSkyboxOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height) {
    if (Width != Self->Width || Height != Self->Height) {
        RenderViewSkyboxInternalData* Data = Self->InternalData;

        Self->Width = Width;
        Self->Height = Height;
        Float32 Aspect = (Float32)Self->Width / Self->Height;
        Data->ProjectionMatrix = Mat4Perspective(Data->FOV, Aspect, Data->NearClip, Data->FarClip);

        for (UInt32 I = 0; I < Self->RenderpassCount; ++I) {
            Self->Renderpasses[I].RenderArea.x = 0;
            Self->Renderpasses[I].RenderArea.y = 0;
            Self->Renderpasses[I].RenderArea.z = Width;
            Self->Renderpasses[I].RenderArea.w = Height;
        }
    }
}

Bool8 RenderViewSkyboxOnBuildPacket(const struct RenderView* Self, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* OutPacket) {
    (void)FrameAllocator;
    if (!Self || !Data || !OutPacket) {
        FLWARN("RenderViewSkyboxOnBuildPacket requires valid pointer to view, packet, and data.");
        return false;
    }

    SkyboxPacketData* SkyboxData = (SkyboxPacketData*)Data;
    RenderViewSkyboxInternalData* InternalData = (RenderViewSkyboxInternalData*)Self->InternalData;

    OutPacket->View = Self;

    // Set matrices, etc.
    OutPacket->ProjectionMatrix = InternalData->ProjectionMatrix;
    OutPacket->ViewMatrix = CameraViewGet(InternalData->WorldCamera);
    OutPacket->ViewPosition = CameraPositionGet(InternalData->WorldCamera);

    // Just set the extended data to the skybox data
    OutPacket->ExtendedData = SkyboxData;
    return true;
}

void RenderViewSkyboxOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet) {
    (void)Self;
    FMZeroMemory(Packet, sizeof(RenderViewPacket));
}

Bool8 RenderViewSkyboxOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex) {
    RenderViewSkyboxInternalData* Data = Self->InternalData;
    UInt32 ShaderID = Data->Shader->ID;

    SkyboxPacketData* SkyboxData = (SkyboxPacketData*)Packet->ExtendedData;

    for (UInt32 P = 0; P < Self->RenderpassCount; ++P) {
        Renderpass* RenderpassPtr = &Self->Renderpasses[P];
        if (!CrystalRenderpassBegin(RenderpassPtr, &RenderpassPtr->Targets[RenderTargetIndex])) {
            FLERROR("RenderViewSkyboxOnRender renderpass index %u failed to start.", P);
            return false;
        }

        if (!ShaderSystemUseByID(ShaderID)) {
            FLERROR("Failed to use skybox shader. Render frame failed.");
            return false;
        }

        // Get the view matrix, but zero out the position so the skybox stays put on screen.
        Mat4 ViewMatrix = CameraViewGet(Data->WorldCamera);
        ViewMatrix.Data[12] = 0.0f;
        ViewMatrix.Data[13] = 0.0f;
        ViewMatrix.Data[14] = 0.0f;

        // Apply globals
        // TODO: This is terrible. Need to bind by id.
        CrystalShaderBindGlobals(ShaderSystemGetByID(ShaderID));
        if (!ShaderSystemUniformSetByIndex(Data->ProjectionLocation, &Packet->ProjectionMatrix)) {
            FLERROR("Failed to apply skybox projection uniform.");
            return false;
        }
        if (!ShaderSystemUniformSetByIndex(Data->ViewLocation, &ViewMatrix)) {
            FLERROR("Failed to apply skybox view uniform.");
            return false;
        }
        ShaderSystemApplyGlobal();

        // Instance
        ShaderSystemBindInstance(SkyboxData->Skybox->InstanceID);
        if (!ShaderSystemUniformSetByIndex(Data->CubeMapLocation, &SkyboxData->Skybox->CubeMap)) {
            FLERROR("Failed to apply skybox cube map uniform.");
            return false;
        }
        Bool8 NeedsUpdate = SkyboxData->Skybox->RenderFrameNumber != FrameNumber;
        ShaderSystemApplyInstance(NeedsUpdate);

        // Sync the frame number.
        SkyboxData->Skybox->RenderFrameNumber = FrameNumber;

        // Draw it.
        GeometryRenderData RenderData = {0};
        RenderData.Geometry = SkyboxData->Skybox->Geometry;
        CrystalDrawGeometry(&RenderData);

        if (!CrystalRenderpassEnd(RenderpassPtr)) {
            FLERROR("RenderViewSkyboxOnRender renderpass index %u failed to end.", P);
            return false;
        }
    }

    return true;
}