#include "RenderViewPick.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/Event.h"
#include "Core/FString.h"
#include "Core/UUID.h"
#include "Math/FMath.h"
#include "Math/Transform.h"
#include "Memory/LinearAllocator.h"
#include "Containers/Vector.h"
#include "Systems/ResourceSystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/CameraSystem.h"
#include "Systems/RenderViewSystem.h"
#include "Renderer/CrystalFrontend.h"
#include "Resources/UIText.h"

typedef struct RenderViewPickShaderInfo {
    Shader* Shader;
    Renderpass* Renderpass;
    UInt16 IDColorLocation;
    UInt16 ModelLocation;
    UInt16 ProjectionLocation;
    UInt16 ViewLocation;
    Mat4 Projection;
    Mat4 View;
    Float32 NearClip;
    Float32 FarClip;
    Float32 FOV;
} RenderViewPickShaderInfo;

typedef struct RenderViewPickInternalData {
    RenderViewPickShaderInfo UIShaderInfo;
    RenderViewPickShaderInfo WorldShaderInfo;

    // Used as the color attachment for both renderpasses.
    Texture ColorTargetAttachmentTexture;
    // The depth attachment.
    Texture DepthTargetAttachmentTexture;

    Int32 InstanceCount;
    Bool8* InstanceUpdated;

    Int16 MouseX, MouseY;
    // UInt32 RenderMode;
} RenderViewPickInternalData;

Bool8 OnMouseMoved(UInt16 Code, void* Sender, void* ReceiverInst, EventContext EventData) {
    if (Code == EVENT_MOUSE_MOVED) {
        RenderView* Self = (RenderView*)ReceiverInst;
        RenderViewPickInternalData* Data = (RenderViewPickInternalData*)Self->InternalData;

        // Update position and regenerate the projection matrix.
        Int16 y = EventData.Data.Int16[1];
        Int16 x = EventData.Data.Int16[0];

        Data->MouseX = x;
        Data->MouseY = y;

        return true;
    }
    return false;
}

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

void AcquireShaderInstances(const struct RenderView* Self) {
    RenderViewPickInternalData* Data = Self->InternalData;

    // Not saving the instance id because it doesn't matter.
    UInt32 Instance;
    // UI shader
    if (!CrystalShaderAcquireInstanceResources(Data->UIShaderInfo.Shader, 0, &Instance)) {
        FLFATAL("RenderViewPick failed to acquire shader resources.");
        return;
    }
    // World shader
    if (!CrystalShaderAcquireInstanceResources(Data->WorldShaderInfo.Shader, 0, &Instance)) {
        FLFATAL("RenderViewPick failed to acquire shader resources.");
        return;
    }
    Data->InstanceCount++;
    VectorAppend(Data->InstanceUpdated, false);
}

void ReleaseShaderInstances(const struct RenderView* Self) {
    RenderViewPickInternalData* Data = Self->InternalData;

    for (UInt32 i = 0; i < Data->InstanceCount; ++i) {
        // UI shader
        if (!CrystalShaderReleaseInstanceResources(Data->UIShaderInfo.Shader, i)) {
            FLWARN("Failed to release shader resources.");
        }

        // World shader
        if (!CrystalShaderReleaseInstanceResources(Data->WorldShaderInfo.Shader, i)) {
            FLWARN("Failed to release shader resources.");
        }
    }
    VectorDestroy(Data->InstanceUpdated);
}

Bool8 RenderViewPickOnCreate(struct RenderView* Self) {
    if (Self) {
        Self->InternalData = FMAllocate(sizeof(RenderViewPickInternalData), MEMORY_TAG_RENDERER);
        RenderViewPickInternalData* Data = Self->InternalData;

        Data->InstanceUpdated = VectorCreate(Bool8);

        // NOTE: In this heavily-customized view, the exact number of passes is known, so
        // these index assumptions are fine.
        Data->WorldShaderInfo.Renderpass = &Self->Renderpasses[0];
        Data->UIShaderInfo.Renderpass = &Self->Renderpasses[1];

        // Builtin UI Pick shader.
        const char* UIShaderName = "Shader.Builtin.UIPick";
        Resource ConfigResource;
        if (!ResourceSystemLoad(UIShaderName, RESOURCE_TYPE_SHADER, 0, &ConfigResource)) {
            FLERROR("Failed to load builtin UI Pick shader.");
            return false;
        }
        ShaderConfig* Config = (ShaderConfig*)ConfigResource.Data;
        if (!ShaderSystemCreate(Data->UIShaderInfo.Renderpass, Config)) {
            FLERROR("Failed to load builtin UI Pick shader.");
            return false;
        }
        ResourceSystemUnload(&ConfigResource);
        Data->UIShaderInfo.Shader = ShaderSystemGet(UIShaderName);

        // Extract uniform locations
        Data->UIShaderInfo.IDColorLocation = ShaderSystemUniformIndex(Data->UIShaderInfo.Shader, "IDColor");
        Data->UIShaderInfo.ModelLocation = ShaderSystemUniformIndex(Data->UIShaderInfo.Shader, "Model");
        Data->UIShaderInfo.ProjectionLocation = ShaderSystemUniformIndex(Data->UIShaderInfo.Shader, "Projection");
        Data->UIShaderInfo.ViewLocation = ShaderSystemUniformIndex(Data->UIShaderInfo.Shader, "View");

        // Default UI properties
        Data->UIShaderInfo.NearClip = -100.0f;
        Data->UIShaderInfo.FarClip = 100.0f;
        Data->UIShaderInfo.FOV = 0;
        Data->UIShaderInfo.Projection = Mat4Orthographic(0.0f, 1280.0f, 720.0f, 0.0f, Data->UIShaderInfo.NearClip, Data->UIShaderInfo.FarClip);
        Data->UIShaderInfo.View = Mat4Identity();

        // Builtin World Pick shader.
        const char* WorldShaderName = "Shader.Builtin.WorldPick";
        if (!ResourceSystemLoad(WorldShaderName, RESOURCE_TYPE_SHADER, 0, &ConfigResource)) {
            FLERROR("Failed to load builtin World Pick shader.");
            return false;
        }
        Config = (ShaderConfig*)ConfigResource.Data;
        if (!ShaderSystemCreate(Data->WorldShaderInfo.Renderpass, Config)) {
            FLERROR("Failed to load builtin World Pick shader.");
            return false;
        }
        ResourceSystemUnload(&ConfigResource);
        Data->WorldShaderInfo.Shader = ShaderSystemGet(WorldShaderName);

        // Extract uniform locations.
        Data->WorldShaderInfo.IDColorLocation = ShaderSystemUniformIndex(Data->WorldShaderInfo.Shader, "IDColor");
        Data->WorldShaderInfo.ModelLocation = ShaderSystemUniformIndex(Data->WorldShaderInfo.Shader, "Model");
        Data->WorldShaderInfo.ProjectionLocation = ShaderSystemUniformIndex(Data->WorldShaderInfo.Shader, "Projection");
        Data->WorldShaderInfo.ViewLocation = ShaderSystemUniformIndex(Data->WorldShaderInfo.Shader, "View");

        // Default World properties
        Data->WorldShaderInfo.NearClip = 0.1f;
        Data->WorldShaderInfo.FarClip = 1000.0f;
        Data->WorldShaderInfo.FOV = DegreesToRadians(45.0f);
        Data->WorldShaderInfo.Projection = Mat4Perspective(Data->WorldShaderInfo.FOV, 1280 / 720.0f, Data->WorldShaderInfo.NearClip, Data->WorldShaderInfo.FarClip);
        Data->WorldShaderInfo.View = Mat4Identity();

        Data->InstanceCount = 0;

        FMZeroMemory(&Data->ColorTargetAttachmentTexture, sizeof(Texture));
        FMZeroMemory(&Data->DepthTargetAttachmentTexture, sizeof(Texture));

        // Register for mouse move event.
        if (!EventRegister(EVENT_MOUSE_MOVED, Self, OnMouseMoved)) {
            FLERROR("Unable to listen for mouse move event, creation failed.");
            return false;
        }

        if (!EventRegister(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, Self, RenderViewOnEvent)) {
            FLERROR("Unable to listen for refresh required event, creation failed.");
            return false;
        }

        return true;
    }
    FLERROR("RenderViewPickOnCreate - Requires a valid pointer to a view.");
    return false;
}

void RenderViewPickOnDestroy(struct RenderView* Self) {
    if (Self && Self->InternalData) {
        RenderViewPickInternalData* Data = Self->InternalData;

        // Unregister from the events.
        EventUnregister(EVENT_MOUSE_MOVED, Self, OnMouseMoved);
        EventUnregister(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, Self, RenderViewOnEvent);

        ReleaseShaderInstances(Self);

        CrystalTextureDestroy(&Data->ColorTargetAttachmentTexture);
        CrystalTextureDestroy(&Data->DepthTargetAttachmentTexture);

        FMFree(Self->InternalData, sizeof(RenderViewPickInternalData), MEMORY_TAG_RENDERER);
        Self->InternalData = 0;
    }
}

void RenderViewPickOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height) {
    RenderViewPickInternalData* Data = Self->InternalData;

    Self->Width = Width;
    Self->Height = Height;

    // UI
    Data->UIShaderInfo.Projection = Mat4Orthographic(0.0f, (Float32)Width, (Float32)Height, 0.0f, Data->UIShaderInfo.NearClip, Data->UIShaderInfo.FarClip);

    // World
    Float32 Aspect = (Float32)Self->Width / Self->Height;
    Data->WorldShaderInfo.Projection = Mat4Perspective(Data->WorldShaderInfo.FOV, Aspect, Data->WorldShaderInfo.NearClip, Data->WorldShaderInfo.FarClip);

    for (UInt32 i = 0; i < Self->RenderpassCount; ++i) {
        Self->Renderpasses[i].RenderArea.x = 0;
        Self->Renderpasses[i].RenderArea.y = 0;
        Self->Renderpasses[i].RenderArea.z = Width;
        Self->Renderpasses[i].RenderArea.w = Height;
    }
}

Bool8 RenderViewPickOnBuildPacket(const struct RenderView* Self, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* OutPacket) {
    if (!Self || !Data || !OutPacket) {
        FLWARN("RenderViewPickOnBuildPacket requires valid pointer to view, packet, and data.");
        return false;
    }

    PickPacketData* PacketData = (PickPacketData*)Data;
    RenderViewPickInternalData* InternalData = (RenderViewPickInternalData*)Self->InternalData;

    OutPacket->Geometries = VectorCreate(GeometryRenderData);
    OutPacket->View = Self;

    // TODO: Get active camera.
    Camera* WorldCamera = CameraSystemGetDefault();
    InternalData->WorldShaderInfo.View = CameraViewGet(WorldCamera);

    // Set the pick packet data to extended data.
    PacketData->WorldGeometryCount = 0;
    PacketData->UIGeometryCount = 0;
    OutPacket->ExtendedData = LinearAllocatorAllocate(FrameAllocator, sizeof(PickPacketData));

    Int32 HighestInstanceID = 0;
    // Iterate all meshes in world data.
    for (UInt32 i = 0; i < PacketData->WorldMeshData.MeshCount; ++i) {
        Mesh* MeshPtr = PacketData->WorldMeshData.Meshes[i];
        for (UInt32 j = 0; j < MeshPtr->GeometryCount; ++j) {
            GeometryRenderData RenderData;
            RenderData.Geometry = MeshPtr->Geometries[j];
            RenderData.Model = TransformGetWorld(&MeshPtr->Transform);
            RenderData.UniqueID = MeshPtr->UniqueID;
            VectorAppend(OutPacket->Geometries, RenderData);
            OutPacket->GeometryCount++;
            PacketData->WorldGeometryCount++;
        }
        // Count all geometries as a single id.
        if (MeshPtr->UniqueID > HighestInstanceID) {
            HighestInstanceID = MeshPtr->UniqueID;
        }
    }

    // Iterate all meshes in UI data.
    for (UInt32 i = 0; i < PacketData->UIMeshData.MeshCount; ++i) {
        Mesh* m = PacketData->UIMeshData.Meshes[i];
        for (UInt32 j = 0; j < m->GeometryCount; ++j) {
            GeometryRenderData RenderData;
            RenderData.Geometry = m->Geometries[j];
            RenderData.Model = TransformGetWorld(&m->Transform);
            RenderData.UniqueID = m->UniqueID;
            VectorAppend(OutPacket->Geometries, RenderData);
            OutPacket->GeometryCount++;
            PacketData->UIGeometryCount++;
        }
        // Count all geometries as a single id.
        if (m->UniqueID > HighestInstanceID) {
            HighestInstanceID = m->UniqueID;
        }
    }

    // Count texts as well.
    for (UInt32 i = 0; i < PacketData->TextCount; ++i) {
        if (PacketData->Texts[i]->UniqueID > HighestInstanceID) {
            HighestInstanceID = PacketData->Texts[i]->UniqueID;
        }
    }

    UInt32 RequiredInstanceCount = HighestInstanceID + 1;

    // TODO: this needs to take into account the highest id, not the count, because they can and do skip ids.
    // Verify instance resources exist.
    if (RequiredInstanceCount > InternalData->InstanceCount) {
        UInt32 Diff = RequiredInstanceCount - InternalData->InstanceCount;
        for (UInt32 i = 0; i < Diff; ++i) {
            AcquireShaderInstances(Self);
        }
    }

    // Copy over the packet data.
    FMCopyMemory(OutPacket->ExtendedData, PacketData, sizeof(PickPacketData));

    return true;
}

void RenderViewPickOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet) {
    VectorDestroy(Packet->Geometries);
    FMZeroMemory(Packet, sizeof(RenderViewPacket));
}

Bool8 RenderViewPickOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex) {
    RenderViewPickInternalData* Data = Self->InternalData;

    UInt32 p = 0;
    Renderpass* RenderpassPtr = &Self->Renderpasses[p];  // First pass

    if (RenderTargetIndex == 0) {
        // Reset.
        UInt64 Count = VectorSize(Data->InstanceUpdated);
        for (UInt64 i = 0; i < Count; ++i) {
            Data->InstanceUpdated[i] = false;
        }

        if (!CrystalRenderpassBegin(RenderpassPtr, &RenderpassPtr->Targets[RenderTargetIndex])) {
            FLERROR("RenderViewUIOnRender renderpass index %u failed to start.", p);
            return false;
        }

        PickPacketData* PacketData = (PickPacketData*)Packet->ExtendedData;

        Int32 CurrentInstanceID = 0;

        // World
        if (!ShaderSystemUseByID(Data->WorldShaderInfo.Shader->ID)) {
            FLERROR("Failed to use world pick shader. Render frame failed.");
            return false;
        }

        // Apply globals
        if (!ShaderSystemUniformSetByIndex(Data->WorldShaderInfo.ProjectionLocation, &Data->WorldShaderInfo.Projection)) {
            FLERROR("Failed to apply projection matrix");
        }
        if (!ShaderSystemUniformSetByIndex(Data->WorldShaderInfo.ViewLocation, &Data->WorldShaderInfo.View)) {
            FLERROR("Failed to apply view matrix");
        }
        ShaderSystemApplyGlobal();

        // Draw geometries. Start from 0 since world geometries are added first, and stop at the world geometry count.
        for (UInt32 i = 0; i < PacketData->WorldGeometryCount; ++i) {
            GeometryRenderData* GeometryData = &Packet->Geometries[i];
            CurrentInstanceID = GeometryData->UniqueID;

            ShaderSystemBindInstance(CurrentInstanceID);

            // Get color based on id
            Vec3 IDColor;
            UInt32 r, g, b;
            UInt32ToRGB(GeometryData->UniqueID, &r, &g, &b);
            RGBUInt32ToVec3(r, g, b, &IDColor);
            if (!ShaderSystemUniformSetByIndex(Data->WorldShaderInfo.IDColorLocation, &IDColor)) {
                FLERROR("Failed to apply id color uniform.");
                return false;
            }

            Bool8 NeedsUpdate = !Data->InstanceUpdated[CurrentInstanceID];
            ShaderSystemApplyInstance(NeedsUpdate);
            Data->InstanceUpdated[CurrentInstanceID] = true;

            // Apply the locals
            if (!ShaderSystemUniformSetByIndex(Data->WorldShaderInfo.ModelLocation, &GeometryData->Model)) {
                FLERROR("Failed to apply model matrix for world geometry.");
            }

            // Draw it.
            CrystalDrawGeometry(&Packet->Geometries[i]);
        }

        if (!CrystalRenderpassEnd(RenderpassPtr)) {
            FLERROR("RenderViewUIOnRender renderpass index %u failed to end.", p);
            return false;
        }

        p++;
        RenderpassPtr = &Self->Renderpasses[p];  // Second pass

        if (!CrystalRenderpassBegin(RenderpassPtr, &RenderpassPtr->Targets[RenderTargetIndex])) {
            FLERROR("RenderViewUIOnRender renderpass index %u failed to start.", p);
            return false;
        }

        // UI
        if (!ShaderSystemUseByID(Data->UIShaderInfo.Shader->ID)) {
            FLERROR("Failed to use material shader. Render frame failed.");
            return false;
        }

        // Apply globals
        if (!ShaderSystemUniformSetByIndex(Data->UIShaderInfo.ProjectionLocation, &Data->UIShaderInfo.Projection)) {
            FLERROR("Failed to apply projection matrix");
        }
        if (!ShaderSystemUniformSetByIndex(Data->UIShaderInfo.ViewLocation, &Data->UIShaderInfo.View)) {
            FLERROR("Failed to apply view matrix");
        }
        ShaderSystemApplyGlobal();

        // Draw geometries. Start off where world geometries left off.
        for (UInt32 i = PacketData->WorldGeometryCount; i < Packet->GeometryCount; ++i) {
            GeometryRenderData* GeometryData = &Packet->Geometries[i];
            CurrentInstanceID = GeometryData->UniqueID;

            ShaderSystemBindInstance(CurrentInstanceID);

            // Get color based on id
            Vec3 IDColor;
            UInt32 R, G, B;
            UInt32ToRGB(GeometryData->UniqueID, &R, &G, &B);
            RGBUInt32ToVec3(R, G, B, &IDColor);
            if (!ShaderSystemUniformSetByIndex(Data->UIShaderInfo.IDColorLocation, &IDColor)) {
                FLERROR("Failed to apply id color uniform.");
                return false;
            }

            Bool8 NeedsUpdate = !Data->InstanceUpdated[CurrentInstanceID];
            ShaderSystemApplyInstance(NeedsUpdate);
            Data->InstanceUpdated[CurrentInstanceID] = true;

            // Apply the locals
            if (!ShaderSystemUniformSetByIndex(Data->UIShaderInfo.ModelLocation, &GeometryData->Model)) {
                FLERROR("Failed to apply model matrix for text");
            }

            // Draw it.
            CrystalDrawGeometry(&Packet->Geometries[i]);
        }

        // Draw bitmap text
        for (UInt32 i = 0; i < PacketData->TextCount; ++i) {
            UIText* Text = PacketData->Texts[i];
            CurrentInstanceID = Text->UniqueID;
            ShaderSystemBindInstance(CurrentInstanceID);

            // Get color based on id
            Vec3 IDColor;
            UInt32 R, G, B;
            UInt32ToRGB(Text->UniqueID, &R, &G, &B);
            RGBUInt32ToVec3(R, G, B, &IDColor);
            if (!ShaderSystemUniformSetByIndex(Data->UIShaderInfo.IDColorLocation, &IDColor)) {
                FLERROR("Failed to apply id color uniform.");
                return false;
            }

            ShaderSystemApplyInstance(true);

            // Apply the locals
            Mat4 Model = TransformGetWorld(&Text->Transform);
            if (!ShaderSystemUniformSetByIndex(Data->UIShaderInfo.ModelLocation, &Model)) {
                FLERROR("Failed to apply model matrix for text");
            }

            UITextDraw(Text);
        }

        if (!CrystalRenderpassEnd(RenderpassPtr)) {
            FLERROR("RenderViewUIOnRender renderpass index %u failed to end.", p);
            return false;
        }
    }

    // Read pixel data.
    Texture* t = &Data->ColorTargetAttachmentTexture;

    // Read the pixel at the mouse coordinate.
    UInt8 PixelRGBA[4] = {0};
    UInt8* Pixel = &PixelRGBA[0];

    // Clamp to image size
    UInt16 XCoord = FCLAMP(Data->MouseX, 0, Self->Width - 1);
    UInt16 YCoord = FCLAMP(Data->MouseY, 0, Self->Height - 1);
    CrystalTextureReadPixel(t, XCoord, YCoord, &Pixel);

    // Extract the id from the sampled color.
    UInt32 ID = InvalidID;
    RGBUToUInt32(Pixel[0], Pixel[1], Pixel[2], &ID);
    if (ID == 0x00FFFFFF) {
        // This is pure white.
        ID = InvalidID;
    }

    EventContext Context;
    Context.Data.UInt32[0] = ID;
    EventFire(EVENT_OBJECT_HOVER_ID_CHANGED, 0, Context);

    return true;
}

Bool8 RenderViewPickRegenerateAttachmentTarget(struct RenderView* Self, UInt32 RenderpassIndex, struct RenderTargetAttachment* Attachment) {
    RenderViewPickInternalData* Data = Self->InternalData;

    if (Attachment->Type == RENDER_TARGET_ATTACHMENT_TYPE_COLOR) {
        Attachment->Texture = &Data->ColorTargetAttachmentTexture;
    } else if (Attachment->Type == RENDER_TARGET_ATTACHMENT_TYPE_DEPTH) {
        Attachment->Texture = &Data->DepthTargetAttachmentTexture;
    } else {
        FLERROR("Unsupported attachment type 0x%x.", Attachment->Type);
        return false;
    }

    if (RenderpassIndex == 1) {
        // Do not need to regenerate for both passes since they both use the same attachment.
        // Just attach it and move on.
        return true;
    }

    // Destroy current attachment if it exists.
    if (Attachment->Texture->InternalData) {
        CrystalTextureDestroy(Attachment->Texture);
        FMZeroMemory(Attachment->Texture, sizeof(Texture));
    }

    // Setup a new texture.
    // Generate a UUID to act as the texture name.
    UUID TextureNameUUID = UUIDGenerate();

    UInt32 Width = Self->Renderpasses[RenderpassIndex].RenderArea.z;
    UInt32 Height = Self->Renderpasses[RenderpassIndex].RenderArea.w;
    Bool8 HasTransparency = false;  // TODO: configurable

    Attachment->Texture->ID = InvalidID;
    Attachment->Texture->Type = TEXTURE_TYPE_2D;
    StringNcopy(Attachment->Texture->Name, TextureNameUUID.Value, TextureNameMaxLength);
    Attachment->Texture->Width = Width;
    Attachment->Texture->Height = Height;
    Attachment->Texture->ChannelCount = 4;  // TODO: configurable
    Attachment->Texture->Generation = InvalidID;
    Attachment->Texture->Flags |= HasTransparency ? TEXTURE_FLAG_HAS_TRANSPARENCY : 0;
    Attachment->Texture->Flags |= TEXTURE_FLAG_IS_WRITEABLE;
    if (Attachment->Type == RENDER_TARGET_ATTACHMENT_TYPE_DEPTH) {
        Attachment->Texture->Flags |= TEXTURE_FLAG_DEPTH;
    }
    Attachment->Texture->InternalData = 0;

    CrystalTextureCreateWriteable(Attachment->Texture);

    return true;
}