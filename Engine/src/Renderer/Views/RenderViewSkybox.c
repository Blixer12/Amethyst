#include "RenderViewUI.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/Event.h"
#include "Math/FMath.h"
#include "Math/Transform.h"
#include "Containers/Vector.h"
#include "Systems/MaterialSystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/CameraSystem.h"
#include "Renderer/CrystalFrontend.h"

typedef struct RenderViewSkyboxInternalData {
    UInt32 ShaderID;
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

Bool8 RenderViewSkyboxOnCreate(struct RenderView* Self) {
    if (Self) {
        Self->InternalData = FMAllocate(sizeof(RenderViewSkyboxInternalData), MEMORY_TAG_RENDERER);
        RenderViewSkyboxInternalData* Data = Self->InternalData;

        // Get either the custom shader override or the defined default.
        Shader* ShaderPtr = ShaderSystemGet(Self->CustomShaderName ? Self->CustomShaderName : BuiltinShaderNameSkybox);
        Data->ShaderID = ShaderPtr->ID;
        Data->ProjectionLocation = ShaderSystemUniformIndex(ShaderPtr, "Projection");
        Data->ViewLocation = ShaderSystemUniformIndex(ShaderPtr, "View");
        Data->CubeMapLocation = ShaderSystemUniformIndex(ShaderPtr, "CubeTexture");

        // TODO: Set from configuration.
        Data->NearClip = 0.1f;
        Data->FarClip = 1000.0f;
        Data->FOV = DegreesToRadians(70.0f);

        // Default
        Data->ProjectionMatrix = Mat4Perspective(Data->FOV, 1280 / 720.0f, Data->NearClip, Data->FarClip);
        Data->WorldCamera = CameraSystemGetDefault();
        return true;
    }
    FLERROR("RenderViewSkyboxOnCreate - Requires a valid pointer to a view.");
    return false;
}

void RenderViewSkyboxOnDestroy(struct RenderView* Self) {
    if (Self && Self->InternalData) {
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
            Self->Renderpasses[I]->RenderArea.x = 0;
            Self->Renderpasses[I]->RenderArea.y = 0;
            Self->Renderpasses[I]->RenderArea.z = Width;
            Self->Renderpasses[I]->RenderArea.w = Height;
        }
    }
}

Bool8 RenderViewSkyboxOnBuildPacket(const struct RenderView* Self, void* Data, struct RenderViewPacket* Packet) {
    if (!Self || !Data || !Packet) {
        FLWARN("RenderViewSkyboxOnBuildPacket requires valid pointer to view, packet, and data.");
        return false;
    }

    SkyboxPacketData* SkyboxData = (SkyboxPacketData*)Data;
    RenderViewSkyboxInternalData* InternalData = (RenderViewSkyboxInternalData*)Self->InternalData;

    Packet->View = Self;

    // Set matrices, etc.
    Packet->ProjectionMatrix = InternalData->ProjectionMatrix;
    Packet->ViewMatrix = CameraViewGet(InternalData->WorldCamera);
    Packet->ViewPosition = CameraPositionGet(InternalData->WorldCamera);

    // Just set the extended data to the skybox data
    Packet->ExtendedData = SkyboxData;
    return true;
}

void RenderViewSkyboxOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet) {
    (void)Self;
    FMZeroMemory(Packet, sizeof(RenderViewPacket));
}

Bool8 RenderViewSkyboxOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex) {
    RenderViewSkyboxInternalData* Data = Self->InternalData;
    UInt32 ShaderID = Data->ShaderID;

    SkyboxPacketData* SkyboxData = (SkyboxPacketData*)Packet->ExtendedData;

    for (UInt32 P = 0; P < Self->RenderpassCount; ++P) {
        Renderpass* Renderpass = Self->Renderpasses[P];
        if (!CrystalRenderpassBegin(Renderpass, &Renderpass->Targets[RenderTargetIndex])) {
            FLERROR("RenderViewSkyboxOnRender pass index %u failed to start.", P);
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

        if (!CrystalRenderpassEnd(Renderpass)) {
            FLERROR("RenderViewSkyboxOnRender pass index %u failed to end.", P);
            return false;
        }
    }

    return true;
}