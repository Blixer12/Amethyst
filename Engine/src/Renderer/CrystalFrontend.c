#include "CrystalFrontend.h"

#include "CrystalBackend.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Core/Memory.h"
#include "Defines.h"
#include "Math/FMath.h"

#include "Renderer/CrystalDef.inl"
#include "Resources/ResourceDef.h"

#include "Systems/ResourceSystem.h"
#include "Systems/TextureSystem.h"
#include "Systems/MaterialSystem.h"
#include "Systems/ShaderSystem.h"

#include "Core/FString.h"
#include "Core/Event.h"

typedef struct CrystalState {
    CrystalBackend Backend;
    Mat4 Projection;
    Mat4 View;
    Vec4 AmbientColor;
    Vec3 ViewPosition;
    Mat4 UIProjection;
    Mat4 UIView;
    Float32 NearClip;
    Float32 FarClip;
    UInt32 MaterialShaderID;
    UInt32 UIShaderID;
    UInt32 RenderMode;
    // The number of render targets. Typically lines up with the amount of swapchain images.
    UInt8 WindowRenderTargetCount;
    // The current window framebuffer width.
    UInt32 FramebufferWidth;
    // The current window framebuffer height.
    UInt32 FramebufferHeight;

    // A pointer to the world renderpass. TODO: Configurable via views.
    Renderpass* WorldRenderpass;
    // A pointer to the UI renderpass. TODO: Configurable via views.
    Renderpass* UIRenderpass;
    // Indicates if the window is currently being resized.
    Bool8 Resizing;
    // The current number of frames since the last resize operation.'
    // Only set if resizing = true. Otherwise 0.
    UInt8 FramesSinceResize;
} CrystalState;

static CrystalState* StatePtr;

void RegenerateRenderTargets();

Bool8 CrystalOnEvent(UInt16 Code, void* Sender, void* ReceiverInst, EventContext Context) {
    (void)Sender;
    switch (Code) {
        case EVENT_SET_RENDER_MODE: {
            CrystalState* State = (CrystalState*)ReceiverInst;
            Int32 Mode = Context.Data.Int32[0];
            switch (Mode) {
                default:
                case RENDERER_VIEW_MODE_DEFAULT:
                    FLDEBUG("Renderer mode set to default.");
                    State->RenderMode = RENDERER_VIEW_MODE_DEFAULT;
                    break;
                case RENDERER_VIEW_MODE_LIGHTING:
                    FLDEBUG("Renderer mode set to lighting.");
                    State->RenderMode = RENDERER_VIEW_MODE_LIGHTING;
                    break;
                case RENDERER_VIEW_MODE_NORMALS:
                    FLDEBUG("Renderer mode set to normals.");
                    State->RenderMode = RENDERER_VIEW_MODE_NORMALS;
                    break;
            }
            return true;
        }
    }

    return false;
}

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
    StatePtr->FramesSinceResize = 0;

    //TODO: Make this Configurable
    CrystalBackendCreate(CRYSTAL_BACKEND_TYPE_VULKAN, &StatePtr->Backend);
    StatePtr->Backend.FrameNumber = 0;
    StatePtr->RenderMode = RENDERER_VIEW_MODE_DEFAULT;

    EventRegister(EVENT_SET_RENDER_MODE, State, CrystalOnEvent);

    RendererBackendConfig RendererConfig = {};
    RendererConfig.ApplicationName = AppName;
    RendererConfig.OnRenderTargetRefreshRequired = RegenerateRenderTargets;

    // Renderpasses. TODO: read config from file.
    RendererConfig.RenderpassCount = 2;
    const char* WorldRenderpassName = "Renderpass.Builtin.World";
    const char* UIRenderpassName = "Renderpass.Builtin.UI";
    RenderpassConfig RenderpassConfigs[2];
    RenderpassConfigs[0].Name = WorldRenderpassName;
    RenderpassConfigs[0].PreviousName = 0;
    RenderpassConfigs[0].NextName = UIRenderpassName;
    RenderpassConfigs[0].RenderArea = (Vec4){.x = 0, .y = 0, .z = 1280, .w = 720};
    RenderpassConfigs[0].ClearColor = (Vec4){.x = 0.0f, .y = 0.0f, .z = 0.2f, .w = 1.0f};
    RenderpassConfigs[0].ClearFlags = RENDERPASS_CLEAR_COLOR_BUFFER_FLAG | RENDERPASS_CLEAR_DEPTH_BUFFER_FLAG | RENDERPASS_CLEAR_STENCIL_BUFFER_FLAG;

    RenderpassConfigs[1].Name = UIRenderpassName;
    RenderpassConfigs[1].PreviousName = WorldRenderpassName;
    RenderpassConfigs[1].NextName = 0;
    RenderpassConfigs[1].RenderArea = (Vec4){.x = 0, .y = 0, .z = 1280, .w = 720};
    RenderpassConfigs[1].ClearColor = (Vec4){.x = 0.0f, .y = 0.0f, .z = 0.2f, .w = 1.0f};
    RenderpassConfigs[1].ClearFlags = RENDERPASS_CLEAR_NONE_FLAG;

    RendererConfig.RenderpassConfigs = RenderpassConfigs;

    // Initialize the Backend
    CriticalInitialization(StatePtr->Backend.Initialize(&StatePtr->Backend, &RendererConfig, &StatePtr->WindowRenderTargetCount), "Crystal Backend failed to Initialize! Shutting down Application")

    // TODO: Will know how to get these when we define views.
    StatePtr->WorldRenderpass = StatePtr->Backend.RenderpassGet(WorldRenderpassName);
    StatePtr->WorldRenderpass->RenderTargetCount = StatePtr->WindowRenderTargetCount;
    StatePtr->WorldRenderpass->Targets = FMAllocate(sizeof(RenderTarget) * StatePtr->WindowRenderTargetCount, MEMORY_TAG_ARRAY);

    StatePtr->UIRenderpass = StatePtr->Backend.RenderpassGet(UIRenderpassName);
    StatePtr->UIRenderpass->RenderTargetCount = StatePtr->WindowRenderTargetCount;
    StatePtr->UIRenderpass->Targets = FMAllocate(sizeof(RenderTarget) * StatePtr->WindowRenderTargetCount, MEMORY_TAG_ARRAY);

    RegenerateRenderTargets();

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

    // Builtin material shader.
    CriticalInitialization(ResourceSystemLoad(BuiltinShaderNameMaterial, RESOURCE_TYPE_SHADER, &ConfigResource), "Failed to load builtin material shader.");
    Config = (ShaderConfig*)ConfigResource.Data;
    CriticalInitialization(ShaderSystemCreate(Config), "Failed to load builtin material shader.");
    ResourceSystemUnload(&ConfigResource);
    StatePtr->MaterialShaderID = ShaderSystemGetID(BuiltinShaderNameMaterial);

    // Builtin UI shader.
    CriticalInitialization(ResourceSystemLoad(BuiltinShaderNameUI, RESOURCE_TYPE_SHADER, &ConfigResource), "Failed to load builtin UI shader.");
    Config = (ShaderConfig*)ConfigResource.Data;
    CriticalInitialization(ShaderSystemCreate(Config), "Failed to load builtin UI shader.");
    ResourceSystemUnload(&ConfigResource);
    StatePtr->UIShaderID = ShaderSystemGetID(BuiltinShaderNameUI);


    // World projection/view
    StatePtr->NearClip = 0.001f;
    StatePtr->FarClip = 1000.0f;
    StatePtr->Projection = Mat4Perspective(DegreesToRadians(70.0f), 1280/720.0f, StatePtr->NearClip, StatePtr->FarClip);

    // TODO: configurable camera starting position maybe, in general, a scene
    Vec3 Position = {.x = 0.0f, .y =0.0f, .z = 30.0f}; // 30.0f
    StatePtr->View = Mat4Translation(Position);
    StatePtr->View = Mat4Inverse(StatePtr->View);
    // TODO: Get from Scene
    StatePtr->AmbientColor = (Vec4){.r = 0.2f, .g = 0.2f, .b = 0.2f, .a = 1.0f};

    // UI Projection
    StatePtr->UIProjection = Mat4Orthographic(0, 1280.0f, 720.0f, 0, -100.0f, 100.0f);
    StatePtr->UIView = Mat4Inverse(Mat4Identity());

    return true;
}
void CrystalShutdown()
{
    if (StatePtr)
    {
        // Destroy render targets.
        for (UInt8 i = 0; i < StatePtr->WindowRenderTargetCount; ++i) {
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
    } else {
        FLERROR("The Crystal backend does not exist to accept resize: %i, %i", Width, Height);
    }
}

Bool8 CrystalDrawFrame(RenderPacket* Packet)
{
    StatePtr->Backend.FrameNumber++;

    // Make sure the window is not currently being resized by waiting a designated
    // number of frames after the last resize operation before performing the backend updates.
    if (StatePtr->Resizing) {
        StatePtr->FramesSinceResize++;

        // If the required number of frames have passed since the resize, go ahead and perform the actual updates.
        if (StatePtr->FramesSinceResize >= 30) {
            Float32 Width = StatePtr->FramebufferWidth;
            Float32 Height = StatePtr->FramebufferHeight;
            StatePtr->Projection = Mat4Perspective(DegreesToRadians(70.0f), Width/(Float32)Height, StatePtr->NearClip, StatePtr->FarClip);
            StatePtr->UIProjection = Mat4Orthographic(0, (Float32)Width, (Float32)Height, 0, -100.f, 100.0f);  // Intentionally flipped on y axis.
            StatePtr->Backend.Resized(&StatePtr->Backend, Width, Height);

            StatePtr->FramesSinceResize = 0;
            StatePtr->Resizing = false;
        } else {
            // Skip rendering the frame and try again next time.
            return true;
        }
    }

    // TODO: views
    // Update the main/world renderpass dimensions.
    StatePtr->WorldRenderpass->RenderArea.z = StatePtr->FramebufferWidth;
    StatePtr->WorldRenderpass->RenderArea.w = StatePtr->FramebufferHeight;

    // Also update the UI renderpass dimensions.
    StatePtr->UIRenderpass->RenderArea.z = StatePtr->FramebufferWidth;
    StatePtr->UIRenderpass->RenderArea.w = StatePtr->FramebufferHeight;

    if (StatePtr->Backend.BeginFrame(&StatePtr->Backend, Packet->DeltaTime))
    {
        UInt8 AttachmentIndex = StatePtr->Backend.WindowAttachmentIndexGet();
        if (!StatePtr->Backend.BeginRenderpass(&StatePtr->Backend, StatePtr->WorldRenderpass, &StatePtr->WorldRenderpass->Targets[AttachmentIndex]))
        {
            FLERROR("Backend.BeginRenderpass -> BUILTIN_RENDERPASS_WORLD failed. app shutting down");
            return false;
        }

        if (!ShaderSystemUseByID(StatePtr->MaterialShaderID)) {
            FLERROR("Failed to use material shader. Render frame failed.");
            return false;
        }

        if (!MaterialSystemApplyGlobal(StatePtr->MaterialShaderID, &StatePtr->Projection, &StatePtr->View, &StatePtr->AmbientColor, &StatePtr->ViewPosition, StatePtr->RenderMode)) {
            FLERROR("Failed to use apply globals for material shader. Render frame failed.");
            return false;
        }

        UInt32 Count = Packet->GeometryCount;
        for (UInt32 i = 0; i < Count; ++i)
        {
            Material* MaterialPtr = 0;
            if (Packet->Geometries[i].Geometry->Material) {
                MaterialPtr = Packet->Geometries[i].Geometry->Material;
            } else {
                MaterialPtr = MaterialSystemGetDefault();
            }

            // Apply the material if it hasn't already been this frame. This keeps the
            // same material from being updated multiple times.
            Bool8 NeedsUpdate = MaterialPtr->RenderFrameNumber != StatePtr->Backend.FrameNumber;
            if (!MaterialSystemApplyInstance(MaterialPtr, NeedsUpdate)) {
                FLWARN("Failed to apply material '%s'. Skipping draw.", MaterialPtr->Name);
                continue;
            } else {
                // Sync the frame number.
                MaterialPtr->RenderFrameNumber = StatePtr->Backend.FrameNumber;
            }

            // Apply the locals
            MaterialSystemApplyLocal(MaterialPtr, &Packet->Geometries[i].Model);

            StatePtr->Backend.DrawGeometry(Packet->Geometries[i]);
        }

        if (!StatePtr->Backend.EndRenderpass(&StatePtr->Backend, StatePtr->WorldRenderpass))
        {
            FLERROR("Backend.BeginRenderpass -> BUILTIN_RENDERPASS_WORLD failed. app shutting down");
            return false;
        }


        
        if (!StatePtr->Backend.BeginRenderpass(&StatePtr->Backend, StatePtr->UIRenderpass, &StatePtr->UIRenderpass->Targets[AttachmentIndex]))
        {
            FLERROR("Backend.BeginRenderpass -> BUILTIN_RENDERPASS_UI failed. app shutting down");
            return false;
        }

        if (!ShaderSystemUseByID(StatePtr->UIShaderID)) {
            FLERROR("Failed to use UI shader. Render frame failed.");
            return false;
        }

        // Apply globals
        if (!MaterialSystemApplyGlobal(StatePtr->UIShaderID, &StatePtr->UIProjection, &StatePtr->UIView, nullptr, nullptr, 0)) {
            FLERROR("Failed to use apply globals for UI shader. Render frame failed.");
            return false;
        }

        Count = Packet->UIGeometryCount;
        for (UInt32 i = 0; i < Count; ++i)
        {
            Material* MaterialPtr = 0;
            if (Packet->UIGeometries[i].Geometry->Material) {
                MaterialPtr = Packet->UIGeometries[i].Geometry->Material;
            } else {
                MaterialPtr = MaterialSystemGetDefault();
            }

            // Apply the material
            Bool8 NeedsUpdate = MaterialPtr->RenderFrameNumber != StatePtr->Backend.FrameNumber;
            if (!MaterialSystemApplyInstance(MaterialPtr, NeedsUpdate)) {
                FLWARN("Failed to apply UI material '%s'. Skipping draw.", MaterialPtr->Name);
                continue;
            } else {
                // Sync the frame number.
                MaterialPtr->RenderFrameNumber = StatePtr->Backend.FrameNumber;
            }

            // Apply the locals
            MaterialSystemApplyLocal(MaterialPtr, &Packet->UIGeometries[i].Model);

            StatePtr->Backend.DrawGeometry(Packet->UIGeometries[i]);
        }

        if (!StatePtr->Backend.EndRenderpass(&StatePtr->Backend, StatePtr->UIRenderpass))
        {
            FLERROR("Backend.BeginRenderpass -> BUILTIN_RENDERPASS_UI failed. app shutting down");
            return false;
        }

        Bool8 Result = StatePtr->Backend.EndFrame(&StatePtr->Backend, Packet->DeltaTime);

        if (!Result)
        {
            FLERROR("CrystalEndFrame Failed! Shutting down Application");
        }
    }

    return true;
}

void CrystalSetView(Mat4 View, Vec3 ViewPosition)
{
    StatePtr->View = View;
    StatePtr->ViewPosition = ViewPosition;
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

Renderpass* CrystalRenderpassGet(const char* Name) {
    return StatePtr->Backend.RenderpassGet(Name);
}

Bool8 CrystalShaderCreate(struct Shader* Shader, Renderpass* Renderpass, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages)
{
    return StatePtr->Backend.ShaderCreate(Shader, Renderpass, StageCount, StageFilenames, Stages);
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

void RegenerateRenderTargets() {
    // Create render targets for each. TODO: Should be configurable.
    for (UInt8 i = 0; i < StatePtr->WindowRenderTargetCount; ++i) {
        // Destroy the old first if they exist.
        StatePtr->Backend.RenderTargetDestroy(&StatePtr->WorldRenderpass->Targets[i], false);
        StatePtr->Backend.RenderTargetDestroy(&StatePtr->UIRenderpass->Targets[i], false);

        Texture* WindowTargetTexture = StatePtr->Backend.WindowAttachmentGet(i);
        Texture* DepthTargetTexture = StatePtr->Backend.DepthAttachmentGet();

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