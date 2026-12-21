#include "CrystalFrontend.h"

#include "Camera.h"
#include "CrystalBackend.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Containers/Freelist.h"
#include "Core/Memory.h"
#include "Platform/Platform.h"

#include "Renderer/CrystalDef.inl"
#include "Resources/ResourceDef.h"

#include "Systems/ResourceSystem.h"
#include "Systems/TextureSystem.h"
#include "Systems/MaterialSystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/CameraSystem.h"
#include "Systems/RenderViewSystem.h"

#include "Core/FString.h"
#include "Core/Event.h"

typedef struct CrystalState {
    CrystalBackend Backend;
    UInt32 SkyboxShaderID;
    UInt32 MaterialShaderID;
    UInt32 UIShaderID;
    // The number of render targets. Typically lines up with the amount of swapchain images.
    UInt8 WindowRenderTargetCount;
    // The current window framebuffer width.
    UInt32 FramebufferWidth;
    // The current window framebuffer height.
    UInt32 FramebufferHeight;

    // A pointer to the skybox renderpass. TODO: Configurable via views.
    Renderpass* SkyboxRenderpass;
    // A pointer to the world renderpass. TODO: Configurable via views.
    Renderpass* WorldRenderpass;
    // A pointer to the UI renderpass. TODO: Configurable via views.
    Renderpass* UIRenderpass;
    // Indicates if the window is currently being resized.
    Bool8 Resizing;
    // The amout of time in ms since the resize operation started.
    Float64 ResizeElapsed;
    // The current number of frames since the last resize operation.'
    // Only set if resizing = true. Otherwise 0.
    UInt8 FramesSinceResize;
} CrystalState;

static CrystalState* StatePtr;

void RegenerateRenderTargets();

#define CriticalInitialization(Operation, Message) \
    if (!Operation) {                              \
        FLERROR(Message);                          \
        return false;                              \
    }

Bool8 CrystalInitialize(UInt64* MemoryRequirement, void* State, const char* AppName)
{
    *MemoryRequirement = sizeof(CrystalState);
    if (State == 0) {
        return true;
    }
    StatePtr = State;

    // Default framebuffer size. Overridden when window is created.
    StatePtr->FramebufferWidth = 1280;
    StatePtr->FramebufferHeight = 720;
    StatePtr->Resizing = false;
    StatePtr->ResizeElapsed = 0.0;
    StatePtr->FramesSinceResize = 0;

    //TODO: Make this Configurable
    CrystalBackendCreate(CRYSTAL_BACKEND_TYPE_VULKAN, &StatePtr->Backend);
    StatePtr->Backend.FrameNumber = 0;

    RendererBackendConfig RendererConfig = {0};
    RendererConfig.ApplicationName = AppName;
    RendererConfig.OnRenderTargetRefreshRequired = RegenerateRenderTargets;

    // Renderpasses. TODO: read config from file.
    RendererConfig.RenderpassCount = 3;
    const char* SkyboxRenderpassName = "Renderpass.Builtin.Skybox";
    const char* WorldRenderpassName = "Renderpass.Builtin.World";
    const char* UIRenderpassName = "Renderpass.Builtin.UI";
    RenderpassConfig RenderpassConfigs[3];
    RenderpassConfigs[0].Name = SkyboxRenderpassName;
    RenderpassConfigs[0].PreviousName = 0;
    RenderpassConfigs[0].NextName = WorldRenderpassName;
    RenderpassConfigs[0].RenderArea = (Vec4){.x = 0, .y = 0, .z = 1280, .w = 720};
    RenderpassConfigs[0].ClearColor = (Vec4){.x = 0.0f, .y = 0.0f, .z = 0.2f, .w = 1.0f};
    RenderpassConfigs[0].ClearFlags = RENDERPASS_CLEAR_COLOR_BUFFER_FLAG;

    RenderpassConfigs[1].Name = WorldRenderpassName;
    RenderpassConfigs[1].PreviousName = SkyboxRenderpassName;
    RenderpassConfigs[1].NextName = UIRenderpassName;
    RenderpassConfigs[1].RenderArea = (Vec4){.x = 0, .y = 0, .z = 1280, .w = 720};
    RenderpassConfigs[1].ClearColor = (Vec4){.x = 0.0f, .y = 0.0f, .z = 0.2f, .w = 1.0f};
    RenderpassConfigs[1].ClearFlags = RENDERPASS_CLEAR_DEPTH_BUFFER_FLAG | RENDERPASS_CLEAR_STENCIL_BUFFER_FLAG;

    RenderpassConfigs[2].Name = UIRenderpassName;
    RenderpassConfigs[2].PreviousName = WorldRenderpassName;
    RenderpassConfigs[2].NextName = 0;
    RenderpassConfigs[2].RenderArea = (Vec4){.x = 0, .y = 0, .z = 1280, .w = 720};
    RenderpassConfigs[2].ClearColor = (Vec4){.x = 0.0f, .y = 0.0f, .z = 0.2f, .w = 1.0f};
    RenderpassConfigs[2].ClearFlags = RENDERPASS_CLEAR_NONE_FLAG;

    RendererConfig.RenderpassConfigs = RenderpassConfigs;

    // Initialize the Backend
    CriticalInitialization(StatePtr->Backend.Initialize(&StatePtr->Backend, &RendererConfig, &StatePtr->WindowRenderTargetCount), "Crystal Backend failed to Initialize! Shutting down Application")

    // TODO: Will know how to get these when we define views.
    StatePtr->SkyboxRenderpass = StatePtr->Backend.RenderpassGet(SkyboxRenderpassName);
    StatePtr->SkyboxRenderpass->RenderTargetCount = StatePtr->WindowRenderTargetCount;
    StatePtr->SkyboxRenderpass->Targets = FMAllocate(sizeof(RenderTarget) * StatePtr->WindowRenderTargetCount, MEMORY_TAG_ARRAY);

    StatePtr->WorldRenderpass = StatePtr->Backend.RenderpassGet(WorldRenderpassName);
    StatePtr->WorldRenderpass->RenderTargetCount = StatePtr->WindowRenderTargetCount;
    StatePtr->WorldRenderpass->Targets = FMAllocate(sizeof(RenderTarget) * StatePtr->WindowRenderTargetCount, MEMORY_TAG_ARRAY);

    StatePtr->UIRenderpass = StatePtr->Backend.RenderpassGet(UIRenderpassName);
    StatePtr->UIRenderpass->RenderTargetCount = StatePtr->WindowRenderTargetCount;
    StatePtr->UIRenderpass->Targets = FMAllocate(sizeof(RenderTarget) * StatePtr->WindowRenderTargetCount, MEMORY_TAG_ARRAY);

    RegenerateRenderTargets();

    // Update the skybox renderpass dimensions.
    StatePtr->SkyboxRenderpass->RenderArea.y = 0;
    StatePtr->SkyboxRenderpass->RenderArea.x = 0;
    StatePtr->SkyboxRenderpass->RenderArea.z = StatePtr->FramebufferWidth;
    StatePtr->SkyboxRenderpass->RenderArea.w = StatePtr->FramebufferHeight;

    // Update the main/world renderpass dimensions.
    StatePtr->WorldRenderpass->RenderArea.x = 0;
    StatePtr->WorldRenderpass->RenderArea.y = 0;
    StatePtr->WorldRenderpass->RenderArea.z = StatePtr->FramebufferWidth;
    StatePtr->WorldRenderpass->RenderArea.w = StatePtr->FramebufferHeight;

    // Also update the UI renderpass dimensions.
    StatePtr->UIRenderpass->RenderArea.x = 0;
    StatePtr->UIRenderpass->RenderArea.y = 0;
    StatePtr->UIRenderpass->RenderArea.z = StatePtr->FramebufferWidth;
    StatePtr->UIRenderpass->RenderArea.w = StatePtr->FramebufferHeight;

    Resource ConfigResource;
    ShaderConfig* Config = 0;

    // Builtin skybox shader.
    CriticalInitialization(ResourceSystemLoad(BuiltinShaderNameSkybox, RESOURCE_TYPE_SHADER, nullptr, &ConfigResource), "Failed to load builtin skybox shader.");
    Config = (ShaderConfig*)ConfigResource.Data;
    CriticalInitialization(ShaderSystemCreate(Config), "Failed to load builtin skybox shader.");
    ResourceSystemUnload(&ConfigResource);
    StatePtr->SkyboxShaderID = ShaderSystemGetID(BuiltinShaderNameSkybox);

    // Builtin material shader.
    CriticalInitialization(ResourceSystemLoad(BuiltinShaderNameMaterial, RESOURCE_TYPE_SHADER, nullptr, &ConfigResource), "Failed to load builtin material shader.");
    Config = (ShaderConfig*)ConfigResource.Data;
    CriticalInitialization(ShaderSystemCreate(Config), "Failed to load builtin material shader.");
    ResourceSystemUnload(&ConfigResource);
    StatePtr->MaterialShaderID = ShaderSystemGetID(BuiltinShaderNameMaterial);

    // Builtin UI shader.
    CriticalInitialization(ResourceSystemLoad(BuiltinShaderNameUI, RESOURCE_TYPE_SHADER, nullptr, &ConfigResource), "Failed to load builtin UI shader.");
    Config = (ShaderConfig*)ConfigResource.Data;
    CriticalInitialization(ShaderSystemCreate(Config), "Failed to load builtin UI shader.");
    ResourceSystemUnload(&ConfigResource);
    StatePtr->UIShaderID = ShaderSystemGetID(BuiltinShaderNameUI);

    return true;
}

void CrystalShutdown(void* State)
{
    (void)State;
    if (StatePtr)
    {
        // Destroy render targets.
        for (UInt8 i = 0; i < StatePtr->WindowRenderTargetCount; ++i) {
            StatePtr->Backend.RenderTargetDestroy(&StatePtr->SkyboxRenderpass->Targets[i], true);
            StatePtr->Backend.RenderTargetDestroy(&StatePtr->WorldRenderpass->Targets[i], true);
            StatePtr->Backend.RenderTargetDestroy(&StatePtr->UIRenderpass->Targets[i], true);
        }
        StatePtr->Backend.Shutdown(&StatePtr->Backend);
    }
    

    StatePtr = 0;
}

void CrystalOnResize(UInt16 Width, UInt16 Height)
{
    if (Width == 0 || Height == 0) {
        return;
    }

    if (StatePtr) {
        // Flag as resizing and store the change, but wait to regenerate.
        StatePtr->Resizing = true;
        StatePtr->FramebufferWidth = Width;
        StatePtr->FramebufferHeight = Height;
        // Also reset the frame count since the last  resize operation.
        StatePtr->FramesSinceResize = 0;
        StatePtr->ResizeElapsed = 0.0;
    } else {
        FLWARN("The Crystal backend does not exist to accept resize: %i, %i", Width, Height);
    }
}

Bool8 CrystalDrawFrame(RenderPacket* Packet)
{
    StatePtr->Backend.FrameNumber++;

    // Make sure the window is not currently being resized by waiting a designated
    // number of frames after the last resize operation before performing the backend updates.
    if (StatePtr->Resizing) {
        StatePtr->ResizeElapsed += Packet->DeltaTime;
        StatePtr->FramesSinceResize++;

        // If the required number of frames have passed since the resize, go ahead and perform the actual updates.
        if (StatePtr->ResizeElapsed >= 0.15) {
            Float32 Width = StatePtr->FramebufferWidth;
            Float32 Height = StatePtr->FramebufferHeight;
            RenderViewSystemOnWindowResize(Width, Height);
            StatePtr->Backend.Resized(&StatePtr->Backend, Width, Height);

            StatePtr->ResizeElapsed = 0.0;
            StatePtr->FramesSinceResize = 0;
            StatePtr->Resizing = false;
        } else {
            // Skip rendering the frame and try again next time.
            // NOTE: Simulates a frame being drawn so that the counter for frame number stays corerct and for proper timing
            UInt64 FrameSleepMs = (Packet->DeltaTime > 0.0)
                ? (UInt64)(Packet->DeltaTime * 1000.0)
                : 1;
            if (FrameSleepMs == 0) {
                FrameSleepMs = 1;
            }
            PlatformSleep(FrameSleepMs);
            return true;
        }
    }

    // If the begin frame returned successfully, mid-frame operations may continue.
    if (StatePtr->Backend.BeginFrame(&StatePtr->Backend, Packet->DeltaTime)) {
        UInt8 AttachmentIndex = StatePtr->Backend.WindowAttachmentIndexGet();
        
        // Render each view.
        for (UInt32 i = 0; i < Packet->ViewCount; ++i) {
            if (!RenderViewSystemOnRender(Packet->Views[i].View, &Packet->Views[i], StatePtr->Backend.FrameNumber, AttachmentIndex)) {
                FLERROR("Error rendering view index %i.", i);
                return false;
            }
        }

        // End the frame. If this fails, it is likely unrecoverable.
        Bool8 Result = StatePtr->Backend.EndFrame(&StatePtr->Backend, Packet->DeltaTime);

        if (!Result) {
            FLERROR("RendererEndFrame failed. Application shutting down...");
            return false;
        }
    }

    return true;
}

void CrystalTextureCreate(const UInt8* Pixels, Texture* Texture)
{
    StatePtr->Backend.TextureCreate(Pixels, Texture);
}
        
void CrystalTextureDestroy(struct Texture* Texture)
{
    StatePtr->Backend.TextureDestroy(Texture);
}

void CrystalTextureCreateWriteable(Texture* Texture) {
    StatePtr->Backend.TextureCreateWriteable(Texture);
}

void CrystalTextureCreateWriteData(Texture* Texture, UInt32 Offset, UInt32 Size, const UInt8* Pixels) {
    StatePtr->Backend.TextureWriteData(Texture, Offset, Size, Pixels);
}

void CrystalTextureResize(Texture* Texture, UInt32 Width, UInt32 Height) {
    StatePtr->Backend.TextureResize(Texture, Width, Height);
}

Bool8 CrystalCreateGeometry(struct Geometry* Geometry, UInt32 VertexSize, UInt32 VertexCount, const void* Vertices, UInt32 IndexSize, UInt32 IndexCount, const void* Indices) 
{
    return StatePtr->Backend.CreateGeometry(Geometry, VertexSize, VertexCount, Vertices, IndexSize, IndexCount, Indices);
}

void CrystalDestroyGeometry(struct Geometry* Geometry) 
{
    StatePtr->Backend.DestroyGeometry(Geometry);
}

void CrystalDrawGeometry(GeometryRenderData* Data) {
    StatePtr->Backend.DrawGeometry(Data);
}

Bool8 CrystalRenderpassBegin(Renderpass* Renderpass, RenderTarget* Target) {
    return StatePtr->Backend.RenderpassBegin(Renderpass, Target);
}

Bool8 CrystalRenderpassEnd(Renderpass* Renderpass) {
    return StatePtr->Backend.RenderpassEnd(Renderpass);
}

Renderpass* CrystalRenderpassGet(const char* Name) {
    return StatePtr->Backend.RenderpassGet(Name);
}

Bool8 CrystalShaderCreate(struct Shader* Shader, const ShaderConfig* Config, Renderpass* Renderpass, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages)
{
    return StatePtr->Backend.ShaderCreate(Shader, Config, Renderpass, StageCount, StageFilenames, Stages);
}

void CrystalShaderDestroy(Shader* Shader)
{
    StatePtr->Backend.ShaderDestroy(Shader);
}

Bool8 CrystalShaderInitialize(Shader* Shader)
{
    return StatePtr->Backend.ShaderInitialize(Shader);
}

Bool8 CrystalShaderUse(Shader* Shader)
{
    return StatePtr->Backend.ShaderUse(Shader);
}

Bool8 CrystalShaderBindGlobals(Shader* Shader)
{
    return StatePtr->Backend.ShaderBindGlobals(Shader);
}

Bool8 CrystalShaderBindInstance(Shader* Shader, UInt32 InstanceID)
{
    return StatePtr->Backend.ShaderBindInstance(Shader, InstanceID);
}

Bool8 CrystalShaderApplyGlobals(Shader* Shader)
{
    return StatePtr->Backend.ShaderApplyGlobals(Shader);
}

Bool8 CrystalShaderApplyInstance(Shader* Shader, Bool8 NeedsUpdate)
{
    return StatePtr->Backend.ShaderApplyInstance(Shader, NeedsUpdate);
}

Bool8 CrystalShaderAcquireInstanceResources(Shader* Shader, TextureMap** Maps, UInt32* InstanceID)
{
    return StatePtr->Backend.ShaderAcquireInstanceResources(Shader, Maps, InstanceID);
}

Bool8 CrystalShaderReleaseInstanceResources(Shader* Shader, UInt32 InstanceID)
{
    return StatePtr->Backend.ShaderReleaseInstanceResources(Shader, InstanceID);
}

Bool8 CrystalSetUniform(Shader* Shader, ShaderUniform* Uniform, const void* Value)
{
    return StatePtr->Backend.ShaderSetUniform(Shader, Uniform, Value);
}

Bool8 CrystalTextureMapAcquireResources(struct TextureMap* Map) {
    return StatePtr->Backend.TextureMapAcquireResources(Map);
}

void CrystalTextureMapReleaseResources(struct TextureMap* Map) {
    StatePtr->Backend.TextureMapReleaseResources(Map);
}
void RendererRenderTargetCreate(UInt8 AttachmentCount, Texture** Attachments, Renderpass* Renderpass, UInt32 Width, UInt32 Height, RenderTarget* Target) {
    StatePtr->Backend.RenderTargetCreate(AttachmentCount, Attachments, Renderpass, Width, Height, Target);
}

void RendererRenderTargetDestroy(RenderTarget* Target, Bool8 FreeInternalMemory) {
    StatePtr->Backend.RenderTargetDestroy(Target, FreeInternalMemory);
}

void RendererRenderpassCreate(Renderpass* Renderpass, Float32 Depth, UInt32 Stencil, Bool8 HasPreviousPass, Bool8 HasNextPass) {
    StatePtr->Backend.RenderpassCreate(Renderpass, Depth, Stencil, HasPreviousPass, HasNextPass);
}

void RendererRenderpassDestroy(Renderpass* Renderpass) {
    StatePtr->Backend.RenderpassDestroy(Renderpass);
}

Bool8 CrystalIsMultithreaded() {
    return StatePtr->Backend.IsMultithreaded();
}

void RegenerateRenderTargets() {
    // Create render targets for each. TODO: Should be configurable.
    for (UInt8 i = 0; i < StatePtr->WindowRenderTargetCount; ++i) {
        // Destroy the old first if they exist.
        StatePtr->Backend.RenderTargetDestroy(&StatePtr->SkyboxRenderpass->Targets[i], false);
        StatePtr->Backend.RenderTargetDestroy(&StatePtr->WorldRenderpass->Targets[i], false);
        StatePtr->Backend.RenderTargetDestroy(&StatePtr->UIRenderpass->Targets[i], false);

        Texture* WindowTargetTexture = StatePtr->Backend.WindowAttachmentGet(i);
        Texture* DepthTargetTexture = StatePtr->Backend.DepthAttachmentGet();

        // Skybox render targets
        Texture* SkyboxAttachments[1] = {WindowTargetTexture};
        StatePtr->Backend.RenderTargetCreate(
            1,
            SkyboxAttachments,
            StatePtr->SkyboxRenderpass,
            StatePtr->FramebufferWidth,
            StatePtr->FramebufferHeight,
            &StatePtr->SkyboxRenderpass->Targets[i]);

        // World render targets.
        Texture* Attachments[2] = {WindowTargetTexture, DepthTargetTexture};
        StatePtr->Backend.RenderTargetCreate(
            2,
            Attachments,
            StatePtr->WorldRenderpass,
            StatePtr->FramebufferWidth,
            StatePtr->FramebufferHeight,
            &StatePtr->WorldRenderpass->Targets[i]);

        // UI render targets
        Texture* UiAttachments[1] = {WindowTargetTexture};
        StatePtr->Backend.RenderTargetCreate(
            1,
            UiAttachments,
            StatePtr->UIRenderpass,
            StatePtr->FramebufferWidth,
            StatePtr->FramebufferHeight,
            &StatePtr->UIRenderpass->Targets[i]);
    }
}

Bool8 CrystalRenderbufferCreate(RenderbufferType Type, UInt64 TotalSize, Bool8 UseFreelist, Renderbuffer* OutBuffer) {
    if (!OutBuffer) {
        FLERROR("CrystalRenderbufferCreate requires a valid pointer to hold the created buffer.");
        return false;
    }

    FMZeroMemory(OutBuffer, sizeof(Renderbuffer));

    OutBuffer->Type = Type;
    OutBuffer->TotalSize = TotalSize;

    // Create the freelist, if needed.
    if (UseFreelist) {
        FreelistCreate(TotalSize, &OutBuffer->FreelistMemoryRequirement, 0, 0);
        OutBuffer->FreelistBlock = FMAllocate(OutBuffer->FreelistMemoryRequirement, MEMORY_TAG_RENDERER);
        FreelistCreate(TotalSize, &OutBuffer->FreelistMemoryRequirement, OutBuffer->FreelistBlock, &OutBuffer->BufferFreelist);
    }

    // Create the internal buffer from the backend.
    if (!StatePtr->Backend.RenderbufferCreateInternal(OutBuffer)) {
        FLFATAL("Unable to create backing buffer for renderbuffer. Application cannot continue.");
        return false;
    }

    return true;
}

void CrystalRenderbufferDestroy(Renderbuffer* Buffer) {
    if (Buffer) {
        if (Buffer->FreelistMemoryRequirement > 0) {
            FreelistDestroy(&Buffer->BufferFreelist);
            FMFree(Buffer->FreelistBlock, Buffer->FreelistMemoryRequirement, MEMORY_TAG_RENDERER);
            Buffer->FreelistMemoryRequirement = 0;
        }

        // Free up the backend resources.
        StatePtr->Backend.RenderbufferDestroyInternal(Buffer);
        Buffer->InternalData = 0;
    }
}

Bool8 CrystalRenderbufferBind(Renderbuffer* Buffer, UInt64 Offset) {
    if (!Buffer) {
        FLERROR("CrystalRenderbufferBind requires a valid pointer to a buffer.");
        return false;
    }

    return StatePtr->Backend.RenderbufferBind(Buffer, Offset);
}

Bool8 CrystalRenderbufferUnbind(Renderbuffer* Buffer) {
    return StatePtr->Backend.RenderbufferUnbind(Buffer);
}

void* CrystalRenderbufferMapMemory(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size) {
    return StatePtr->Backend.RenderbufferMapMemory(Buffer, Offset, Size);
}

void CrystalRenderbufferUnmapMemory(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size) {
    StatePtr->Backend.RenderbufferUnmapMemory(Buffer, Offset, Size);
}

Bool8 CrystalRenderbufferFlush(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size) {
    return StatePtr->Backend.RenderbufferFlush(Buffer, Offset, Size);
}

Bool8 CrystalRenderbufferRead(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, void** OutMemory) {
    return StatePtr->Backend.RenderbufferRead(Buffer, Offset, Size, OutMemory);
}

Bool8 CrystalRenderbufferResize(Renderbuffer* Buffer, UInt64 NewTotalSize) {
    // Sanity check.
    if (NewTotalSize <= Buffer->TotalSize) {
        FLERROR("CrystalRenderbufferResize requires that new size be larger than the old. Not doing this could lead to data loss.");
        return false;
    }

    if (Buffer->FreelistMemoryRequirement > 0) {
        // Resize the freelist first, if used.
        UInt64 NewMemoryRequirement = 0;
        FreelistResize(&Buffer->BufferFreelist, &NewMemoryRequirement, 0, 0, 0);
        void* NewBlock = FMAllocate(NewMemoryRequirement, MEMORY_TAG_RENDERER);
        void* OldBlock = 0;
        if (!FreelistResize(&Buffer->BufferFreelist, &NewMemoryRequirement, NewBlock, NewTotalSize, &OldBlock)) {
            FLERROR("CrystalRenderbufferResize failed to resize internal free list.");
            FMFree(NewBlock, NewMemoryRequirement, MEMORY_TAG_RENDERER);
            return false;
        }

        // Clean up the old memory, then assign the new properties over.
        FMFree(OldBlock, Buffer->FreelistMemoryRequirement, MEMORY_TAG_RENDERER);
        Buffer->FreelistMemoryRequirement = NewMemoryRequirement;
        Buffer->FreelistBlock = NewBlock;
    }

    Bool8 Result = StatePtr->Backend.RenderbufferResize(Buffer, NewTotalSize);
    if (Result) {
        Buffer->TotalSize = NewTotalSize;
    } else {
        FLERROR("Failed to resize internal renderbuffer resources.");
    }
    return Result;
}

Bool8 CrystalRenderbufferAllocate(Renderbuffer* Buffer, UInt64 Size, UInt64* OutOffset) {
    if (!Buffer || !Size || !OutOffset) {
        FLERROR("CrystalRenderbufferAllocate requires valid buffer, a nonzero size and valid pointer to hold offset.");
        return false;
    }

    if (Buffer->FreelistMemoryRequirement == 0) {
        FLWARN("CrystalRenderbufferAllocate called on a buffer not using freelists. Offset will not be valid. Call CrystalRenderbufferLoadRange instead.");
        *OutOffset = 0;
        return true;
    }
    return FreelistAllocateBlock(&Buffer->BufferFreelist, Size, OutOffset);
}

Bool8 CrystalRenderbufferFree(Renderbuffer* Buffer, UInt64 Size, UInt64 Offset) {
    if (!Buffer || !Size) {
        FLERROR("CrystalRenderbufferFree requires valid buffer and a nonzero size.");
        return false;
    }

    if (Buffer->FreelistMemoryRequirement == 0) {
        FLWARN("CrystalRenderbufferFree called on a buffer not using freelists. Nothing was done.");
        return true;
    }
    return FreelistFreeBlock(&Buffer->BufferFreelist, Size, Offset);
}

Bool8 CrystalRenderbufferLoadRange(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, const void* Data) {
    return StatePtr->Backend.RenderbufferLoadRange(Buffer, Offset, Size, Data);
}

Bool8 CrystalRenderbufferCopyRange(Renderbuffer* Source, UInt64 SourceOffset, Renderbuffer* Dest, UInt64 DestOffset, UInt64 Size) {
    return StatePtr->Backend.RenderbufferCopyRange(Source, SourceOffset, Dest, DestOffset, Size);
}

Bool8 CrystalRenderbufferDraw(Renderbuffer* Buffer, UInt64 Offset, UInt32 ElementCount, Bool8 BindOnly) {
    return StatePtr->Backend.RenderbufferDraw(Buffer, Offset, ElementCount, BindOnly);
}