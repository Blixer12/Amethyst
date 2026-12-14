#include "CrystalFrontend.h"

#include "CrystalBackend.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Core/Memory.h"
#include "Math/FMath.h"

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
} CrystalState;

static CrystalState* StatePtr;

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

    //TODO: Make this Configurable
    CrystalBackendCreate(CRYSTAL_BACKEND_TYPE_VULKAN, &StatePtr->Backend);
    StatePtr->Backend.FrameNumber = 0;
    StatePtr->RenderMode = RENDERER_VIEW_MODE_DEFAULT;

    EventRegister(EVENT_SET_RENDER_MODE, State, CrystalOnEvent);

    // Initialize the Backend
    CriticalInitialization(StatePtr->Backend.Initialize(&StatePtr->Backend, AppName), "Crystal Backend failed to Initialize! Shutting down Application")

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
        StatePtr->Projection = Mat4Perspective(DegreesToRadians(70.0f), Width/(Float32)Height, StatePtr->NearClip, StatePtr->FarClip);
        StatePtr->UIProjection = Mat4Orthographic(0, (Float32)Width, (Float32)Height, 0, -100.0f, 100.0f); // Intentionally flipped on y axis.
        StatePtr->Backend.Resized(&StatePtr->Backend, Width, Height);
    } else {
        FLERROR("The Crystal backend does not exist to accept resize: %i, %i", Width, Height);
    }
}

Bool8 CrystalDrawFrame(RenderPacket* Packet)
{
    StatePtr->Backend.FrameNumber++;
    if (StatePtr->Backend.BeginFrame(&StatePtr->Backend, Packet->DeltaTime))
    {
        if (!StatePtr->Backend.BeginRenderpass(&StatePtr->Backend, BUILTIN_RENDERPASS_WORLD))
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

        if (!StatePtr->Backend.EndRenderpass(&StatePtr->Backend, BUILTIN_RENDERPASS_WORLD))
        {
            FLERROR("Backend.BeginRenderpass -> BUILTIN_RENDERPASS_WORLD failed. app shutting down");
            return false;
        }


        
        if (!StatePtr->Backend.BeginRenderpass(&StatePtr->Backend, BUILTIN_RENDERPASS_UI))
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

        if (!StatePtr->Backend.EndRenderpass(&StatePtr->Backend, BUILTIN_RENDERPASS_UI))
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

Bool8 CrystalRenderpassID(const char* Name, UInt8* RenderpassID) {
    // TODO: HACK: Need dynamic renderpasses instead of hardcoding them.
    if (StringsEqualI("Renderpass.Builtin.World", Name)) {
        *RenderpassID = BUILTIN_RENDERPASS_WORLD;
        return true;
    } else if (StringsEqualI("Renderpass.Builtin.UI", Name)) {
        *RenderpassID = BUILTIN_RENDERPASS_UI;
        return true;
    }

    FLERROR("CrystalRenderpassID: No renderpass named '%s'.", Name);
    *RenderpassID = InvalidIDUInt8;
    return false;
}

Bool8 CrystalShaderCreate(Shader* Shader, UInt8 RenderpassID, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages)
{
    return StatePtr->Backend.ShaderCreate(Shader, RenderpassID, StageCount, StageFilenames, Stages);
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