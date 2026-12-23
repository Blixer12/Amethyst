#include "App.h"
#include "GameInstance.h"

#include "Logger.h"

#include "Platform/Platform.h"

#include "Core/Memory.h"
#include "Core/Event.h"
#include "Core/Input.h"
#include "Core/Clock.h"
#include "Core/FString.h"

#include "Memory/LinearAllocator.h"

#include "Renderer/CrystalFrontend.h"

// Systems
#include "Resources/ResourceDef.h"
#include "Systems/TextureSystem.h"
#include "Systems/MaterialSystem.h"
#include "Systems/GeometrySystem.h"
#include "Systems/ResourceSystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/CameraSystem.h"
#include "Systems/RenderViewSystem.h"
#include "Systems/JobSystem.h"
#include "Systems/FontSystem.h"

#include "Math/FMath.h"
#include "Math/Transform.h"
#include "Math/GeometryUtils.h"
#include "Containers/Vector.h"
#include "Resources/Mesh.h"

#include "Resources/UIText.h"

/** @brief The Application state while running. */
typedef struct AppState {
    Game* Instance;
    Bool8 IsRunning;
    Bool8 IsSuspended;
    Int16 Width;
    Int16 Height;
    Clock Clock;
    Float64 PreviousTime;
    LinearAllocator SystemsAllocator;

    // Core
    UInt64 EventSystemMemoryRequirement;
    void* EventState;

    UInt64 LogSystemMemoryRequirement;
    void* LogState;

    UInt64 JobSystemMemoryRequirement;
    void* JobState;

    UInt64 InputSystemMemoryRequirement;
    void* InputState;

    UInt64 PlatformSystemMemoryRequirement;
    void* PlatformState;

    UInt64 ResourceSystemMemoryRequirement;
    void* ResourceState;

    // Renderer
    UInt64 CrystalSystemMemoryRequirement;
    void* CrystalState;

    UInt64 RendererViewSystemMemoryRequirement;
    void* RendererViewState;

    // Systems
    UInt64 TextureSystemMemoryRequirement;
    void* TextureState;

    UInt64 MaterialSystemMemoryRequirement;
    void* MaterialState;

    UInt64 GeometrySystemMemoryRequirement;
    void* GeometryState;

    UInt64 ShaderSystemMemoryRequirement;
    void* ShaderState;

    UInt64 CameraSystemMemoryRequirement;
    void* CameraState;

    UInt64 FontSystemMemoryRequirement;
    void* FontState;

    Skybox Skybox;

    Mesh Meshes[10];
    Mesh* CarMesh;
    Mesh* SponzaMesh;
    Bool8 ModelsLoaded;

    Mesh UIMeshes[10];
    UIText TestText;
    UIText TestSysText;
} AppState;

static AppState* State;

void AppGetWindowSize(UInt32* Width, UInt32* Height) 
{
    if (Width && Height) {
        *Width = State->Width;
        *Height = State->Height;
    }
}

Bool8 AppOnEvent(UInt16 Code, void* Sender, void* Reciever, EventContext Context);

Bool8 AppOnKeyEvent(UInt16 Code, void* Sender, void* Reciever, EventContext Context);
Bool8 AppOnMouseButtonEvent(UInt16 Code, void* Sender, void* Reciever, EventContext Context);

Bool8 AppOnWindowResize(UInt16 Code, void* Sender, void* Reciever, EventContext Context);

Bool8 EventOnDebugEvent(UInt16 Code, void* Sender, void* Reciever, EventContext Data)
{
    (void)Sender;
    (void)Reciever;
    (void)Data;

    if (Code == EVENT_DEBUG0) {
        const char* Names[5] = {
            "Cobblestone",
            "Paving",
            "Paving2",
            "WhiteStone",
            "OrangeLines512"};
        static Int8 Choice = 4;

        const char* OldName = Names[Choice];

        Choice++;
        Choice %= 5;

         // Just swap out the material on the first mesh if it exists.
        Geometry* GeometryPtr = State->Meshes[0].Geometries[0];
        if (GeometryPtr) {
            // Acquire the new material.
            GeometryPtr->Material = MaterialSystemAcquire(Names[Choice]);
            if (!GeometryPtr->Material) {
                FLWARN("EventOnDebugEvent no material found! Using default material.");
                GeometryPtr->Material = MaterialSystemGetDefault();
            }

            // Release the old Diffuse Material
            MaterialSystemRelease(OldName);
        }
    } else if (Code == EVENT_DEBUG1) {
        if (!State->ModelsLoaded) {
            FLDEBUG("Loading models...");
            State->ModelsLoaded = true;
            if (!MeshLoadFromResource("Falcon", State->CarMesh)) {
                FLERROR("Failed to load falcon mesh!");
            }
            if (!MeshLoadFromResource("Sponza", State->SponzaMesh)) {
                FLERROR("Failed to load sponza mesh!");
            }
        }
        return true;
    }

    return false;
}

Bool8 AppCreate(Game* Instance)
{
    if (Instance->AppState)
    {
        FLFATAL("AppCreate() function was called more than once");
        return false;
    }

    MemorySystemConfig Config = {0};
    Config.TotalAllocationSize = GIBIBYTES((UInt64)2);
    if (!MemorySystemInitialize(Config))
    {
        FLERROR("Failed to init memory, shutting down");
        return false;
    }

    Instance->State = FMAllocate(Instance->StateMemoryRequirement, MEMORY_TAG_GAME);

    Instance->AppState = FMAllocate(sizeof(AppState), MEMORY_TAG_APPLICATION);
    State = Instance->AppState;
    State->Instance = Instance;
    State->IsRunning = false;
    State->IsSuspended = false;

    // TODO: temp debug
    State->ModelsLoaded = false;
    // TODO: end temp debug

    UInt64 SystemAllocatorTotalSize = 64 * 1024 * 1024; // 64MB
    LinearAllocatorCreate(SystemAllocatorTotalSize, 0, &State->SystemsAllocator);
        
    

    // Initializes Subsystems

    // Events
    EventSystemInitialize(&State->EventSystemMemoryRequirement, 0);
    State->EventState = LinearAllocatorAllocate(&State->SystemsAllocator, State->EventSystemMemoryRequirement);
    EventSystemInitialize(&State->EventSystemMemoryRequirement, State->EventState);

    // Logging
    LogCreate(&State->LogSystemMemoryRequirement, 0);
    State->LogState = LinearAllocatorAllocate(&State->SystemsAllocator, State->LogSystemMemoryRequirement);

    if (!LogCreate(&State->LogSystemMemoryRequirement, State->LogState))
    {
        FLERROR("Failed to Create Log system: Shutting Down...");
        return false;
    }

    InputSystemInitialize(&State->InputSystemMemoryRequirement, 0);
    State->InputState = LinearAllocatorAllocate(&State->SystemsAllocator, State->InputSystemMemoryRequirement);
    InputSystemInitialize(&State->InputSystemMemoryRequirement, State->InputState);

    EventRegister(EVENT_APP_QUIT, 0, AppOnEvent);

    EventRegister(EVENT_KEY_DOWN, 0, AppOnKeyEvent);
    EventRegister(EVENT_KEY_UP, 0, AppOnKeyEvent);

    EventRegister(EVENT_MOUSE_DOWN, 0, AppOnMouseButtonEvent);
    EventRegister(EVENT_MOUSE_UP, 0, AppOnMouseButtonEvent);

    EventRegister(EVENT_RESIZED, 0, AppOnWindowResize);

    EventRegister(EVENT_DEBUG0, 0, EventOnDebugEvent);
    EventRegister(EVENT_DEBUG1, 0, EventOnDebugEvent);

    PlatformSystemStartup(&State->PlatformSystemMemoryRequirement, 0, 0, 0, 0, 0, 0);
    State->PlatformState = LinearAllocatorAllocate(&State->SystemsAllocator, State->PlatformSystemMemoryRequirement);
    if (!PlatformSystemStartup(
        &State->PlatformSystemMemoryRequirement,
        State->PlatformState, 
        Instance->Config.Name, 
        Instance->Config.StartX, 
        Instance->Config.StartY, 
        Instance->Config.StartWidth, 
        Instance->Config.StartHeight))
    {
        return false;
    }

    // Resource System
    ResourceSystemConfig ResourceSysConfig;
    ResourceSysConfig.AssetBasePath = "../Assets";
    ResourceSysConfig.MaxLoaderCount = 32;

    ResourceSystemInitialize(&State->ResourceSystemMemoryRequirement, 0, ResourceSysConfig);
    State->ResourceState = LinearAllocatorAllocate(&State->SystemsAllocator, State->ResourceSystemMemoryRequirement);

    if (!ResourceSystemInitialize(&State->ResourceSystemMemoryRequirement, State->ResourceState, ResourceSysConfig)) {
        FLFATAL("Failed to initialize Resource system. Application cannot continue.");
        return false;
    }

    // Shader system
    ShaderSystemConfig ShaderSysConfig;
    ShaderSysConfig.MaxShaderCount = 1024;
    ShaderSysConfig.MaxUniformCount = 128;
    ShaderSysConfig.MaxGlobalTextures = 31;
    ShaderSysConfig.MaxInstanceTextures = 31;
    ShaderSystemInitialize(&State->ShaderSystemMemoryRequirement, 0, ShaderSysConfig);
    State->ShaderState = LinearAllocatorAllocate(&State->SystemsAllocator, State->ShaderSystemMemoryRequirement);
    if (!ShaderSystemInitialize(&State->ShaderSystemMemoryRequirement, State->ShaderState, ShaderSysConfig)) {
        FLFATAL("Failed to initialize shader system. Aborting application.");
        return false;
    }
    
    // Crystal system
    CrystalInitialize(&State->CrystalSystemMemoryRequirement, 0, 0);
    State->CrystalState = LinearAllocatorAllocate(&State->SystemsAllocator, State->CrystalSystemMemoryRequirement);
    if (!CrystalInitialize(&State->CrystalSystemMemoryRequirement, State->CrystalState, Instance->Config.Name)) {
        FLFATAL("Failed to initialize crystal system. Aborting application.");
        return false;
    }

    Bool8 CrystalMultithreaded = CrystalIsMultithreaded();

    // This is really a core count. Subtract 1 to account for the main thread already being in use.
    Int32 ThreadCount = PlatformGetProcessorCount() - 1;
    if (ThreadCount < 1) {
        FLFATAL("Error: Platform reported processor count (minus one for main thread) as %i. Need at least one additional thread for the job system.", ThreadCount);
        return false;
    } else {
        FLTRACE("Available threads: %i", ThreadCount);
    }

    // Cap the thread count.
    const Int32 MaxThreadCount = 15;
    if (ThreadCount > MaxThreadCount) {
        FLTRACE("Available threads on the system is %i, but will be capped at %i.", ThreadCount, MaxThreadCount);
        ThreadCount = MaxThreadCount;
    }

    // Initialize the job system.
    // Requires knowledge of crystal's multithread support, so should be initialized here.
    UInt32 JobThreadTypes[15];
    for (UInt32 i = 0; i < 15; ++i) {
        JobThreadTypes[i] = JOB_TYPE_GENERAL;
    }

    if (MaxThreadCount == 1 || !CrystalMultithreaded) {
        // Everything on one job thread.
        JobThreadTypes[0] |= (JOB_TYPE_GPU_RESOURCE | JOB_TYPE_RESOURCE_LOAD);
    } else if (MaxThreadCount == 2) {
        // Split things between the 2 threads
        JobThreadTypes[0] |= JOB_TYPE_GPU_RESOURCE;
        JobThreadTypes[1] |= JOB_TYPE_RESOURCE_LOAD;
    } else {
        // Dedicate the first 2 threads to these things, pass off general tasks to other threads.
        JobThreadTypes[0] = JOB_TYPE_GPU_RESOURCE;
        JobThreadTypes[1] = JOB_TYPE_RESOURCE_LOAD;
    }

    JobSystemInitialize(&State->JobSystemMemoryRequirement, 0, 0, 0);
    State->JobState = LinearAllocatorAllocate(&State->SystemsAllocator, State->JobSystemMemoryRequirement);
    if (!JobSystemInitialize(&State->JobSystemMemoryRequirement, State->JobState, ThreadCount, JobThreadTypes)) {
        FLFATAL("Failed to initialize job system. Aborting application.");
        return false;
    }

    // Texture system.
    TextureSystemConfig TextureSysConfig;
    TextureSysConfig.MaxTextureCount = 65536;

    TextureSystemInitialize(&State->TextureSystemMemoryRequirement, 0, TextureSysConfig);
    State->TextureState = LinearAllocatorAllocate(&State->SystemsAllocator, State->TextureSystemMemoryRequirement);

    if (!TextureSystemInitialize(&State->TextureSystemMemoryRequirement, State->TextureState, TextureSysConfig)) {
        FLFATAL("Failed to initialize texture system. Application cannot continue.");
        return false;
    }

    // Material system
    MaterialSystemConfig MaterialSysConfig;
    MaterialSysConfig.MaxMaterialCount = 4096;

    MaterialSystemInitialize(&State->MaterialSystemMemoryRequirement, 0, MaterialSysConfig);
    State->MaterialState = LinearAllocatorAllocate(&State->SystemsAllocator, State->MaterialSystemMemoryRequirement);

    if (!MaterialSystemInitialize(&State->MaterialSystemMemoryRequirement, State->MaterialState, MaterialSysConfig)) {
        FLFATAL("Failed to initialize material system. Application cannot continue.");
        return false;
    }

    // Geometry system
    GeometrySystemConfig GeometrySysConfig;
    GeometrySysConfig.MaxGeometryCount = 4096;

    GeometrySystemInitialize(&State->GeometrySystemMemoryRequirement, 0, GeometrySysConfig);
    State->GeometryState = LinearAllocatorAllocate(&State->SystemsAllocator, State->GeometrySystemMemoryRequirement);

    if (!GeometrySystemInitialize(&State->GeometrySystemMemoryRequirement, State->GeometryState, GeometrySysConfig)) {
        FLFATAL("Failed to initialize geometry system. Application cannot continue.");
        return false;
    }

    // Font system.
    FontSystemConfig FontSysConfig;
    FontSysConfig.AutoRelease = false;
    FontSysConfig.DefaultBitmapFontCount = 1;

    BitmapFontConfig BmpFontConfig = {};
    // Inter48px NotoSans48px
    BmpFontConfig.Name = "Inter 48px";
    BmpFontConfig.ResourceName = "Inter48px";
    BmpFontConfig.Size = 21;
    FontSysConfig.BitmapFontConfigs = &BmpFontConfig;

    SystemFontConfig SysFontConfig;
    SysFontConfig.DefaultSize = 20;
    SysFontConfig.Name = "Noto Sans";
    SysFontConfig.ResourceName = "NotoSansCJK";

    FontSysConfig.DefaultSystemFontCount = 1;
    FontSysConfig.SystemFontConfigs = &SysFontConfig;

    FontSysConfig.MaxBitmapFontCount = 101;
    FontSysConfig.MaxSystemFontCount = 101;
    FontSystemInitialize(&State->FontSystemMemoryRequirement, 0, &FontSysConfig);
    State->FontState = LinearAllocatorAllocate(&State->SystemsAllocator, State->FontSystemMemoryRequirement);
    if (!FontSystemInitialize(&State->FontSystemMemoryRequirement, State->FontState, &FontSysConfig)) {
        FLFATAL("Failed to initialize font system. Application cannot continue.");
        return false;
    }

    // Camera
    CameraSystemConfig CameraSysConfig;
    CameraSysConfig.MaxCameraCount = 64;
    CameraSystemInitialize(&State->CameraSystemMemoryRequirement, 0, CameraSysConfig);
    State->CameraState = LinearAllocatorAllocate(&State->SystemsAllocator, State->CameraSystemMemoryRequirement);
    if (!CameraSystemInitialize(&State->CameraSystemMemoryRequirement, State->CameraState, CameraSysConfig)) {
        FLFATAL("Failed to initialize camera system. Application cannot continue.");
        return false;
    }

    RenderViewSystemConfig RenderViewSysConfig = {0};
    RenderViewSysConfig.MaxViewCount = 251;
    RenderViewSystemInitialize(&State->RendererViewSystemMemoryRequirement, 0, RenderViewSysConfig);
    State->RendererViewState = LinearAllocatorAllocate(&State->SystemsAllocator, State->RendererViewSystemMemoryRequirement);
    if (!RenderViewSystemInitialize(&State->RendererViewSystemMemoryRequirement, State->RendererViewState, RenderViewSysConfig)) {
        FLFATAL("Failed to initialize render view system. Aborting application.");
        return false;
    }

    // Load render views
    RenderViewConfig SkyboxConfig = {0};
    SkyboxConfig.Type = RENDERER_VIEW_KNOWN_TYPE_SKYBOX;
    SkyboxConfig.Width = 0;
    SkyboxConfig.Height = 0;
    SkyboxConfig.Name = "Skybox";
    SkyboxConfig.RenderpassCount = 1;
    RenderViewPassConfig SkyboxPasses[1];
    SkyboxPasses[0].Name = "Renderpass.Builtin.Skybox";
    SkyboxConfig.Renderpasses = SkyboxPasses;
    SkyboxConfig.ViewMatrixSource = RENDER_VIEW_VIEW_MATRIX_SOURCE_SCENE_CAMERA;
    if (!RenderViewSystemCreate(&SkyboxConfig)) {
        FLFATAL("Failed to create skybox view. Aborting application.");
        return false;
    }

    RenderViewConfig OpaqueWorldConfig = {0};
    OpaqueWorldConfig.Type = RENDERER_VIEW_KNOWN_TYPE_WORLD;
    OpaqueWorldConfig.Width = 0;
    OpaqueWorldConfig.Height = 0;
    OpaqueWorldConfig.Name = "WorldOpaque";
    OpaqueWorldConfig.RenderpassCount = 1;
    RenderViewPassConfig Passes[1];
    Passes[0].Name = "Renderpass.Builtin.World";
    OpaqueWorldConfig.Renderpasses = Passes;
    OpaqueWorldConfig.ViewMatrixSource = RENDER_VIEW_VIEW_MATRIX_SOURCE_SCENE_CAMERA;
    if (!RenderViewSystemCreate(&OpaqueWorldConfig)) {
        FLFATAL("Failed to create view. Aborting application.");
        return false;
    }

    RenderViewConfig UIViewConfig = {0};
    UIViewConfig.Type = RENDERER_VIEW_KNOWN_TYPE_UI;
    UIViewConfig.Width = 0;
    UIViewConfig.Height = 0;
    UIViewConfig.Name = "UI";
    UIViewConfig.RenderpassCount = 1;
    RenderViewPassConfig UIPasses[1];
    UIPasses[0].Name = "Renderpass.Builtin.UI";
    UIViewConfig.Renderpasses = UIPasses;
    UIViewConfig.ViewMatrixSource = RENDER_VIEW_VIEW_MATRIX_SOURCE_SCENE_CAMERA;
    if (!RenderViewSystemCreate(&UIViewConfig)) {
        FLFATAL("Failed to create view. Aborting application.");
        return false;
    }

    // TODO: temp

    // Create test ui text objects
    if (!UITextCreate(UI_TEXT_TYPE_BITMAP, "Inter 48px", 14, "Some test text 123,\n\tyo!", &State->TestText)) {
        FLERROR("Failed to load basic ui bitmap text.");
        return false;
    }
    UITextSetPosition(&State->TestText, Vec3Create(50, 100, 0));

    if(!UITextCreate(UI_TEXT_TYPE_SYSTEM, "Noto Sans CJK JP", 64, "Hello!\nこんにちは、", &State->TestSysText)) {
        FLERROR("Failed to load basic ui system text.");
        return false;
    }
    UITextSetPosition(&State->TestSysText, Vec3Create(50, 300, 0));

    // Skybox
    TextureMap* CubeMap = &State->Skybox.CubeMap;
    CubeMap->FilterMagnify = CubeMap->FilterMinify = TEXTURE_FILTER_MODE_LINEAR;
    CubeMap->RepeatU = CubeMap->RepeatV = CubeMap->RepeatW = TEXTURE_REPEAT_CLAMP_TO_EDGE;
    CubeMap->Use = TEXTURE_USE_MAP_CUBEMAP;
    if (!CrystalTextureMapAcquireResources(CubeMap)) {
        FLFATAL("Unable to acquire resources for cube map texture.");
        return false;
    }
    CubeMap->Texture = TextureSystemAcquireCube("BlueSky", true);
    GeometryConfig SkyboxCubeConfig = GeometrySystemGenerateCubeConfig(10.0f, 10.0f, 10.0f, 1.0f, 1.0f, "SkyboxCube", 0);
    // Clear out the material name.
    SkyboxCubeConfig.MaterialName[0] = 0;
    State->Skybox.Geometry = GeometrySystemAcquireFromConfig(SkyboxCubeConfig, true);
    State->Skybox.RenderFrameNumber = InvalidIDUInt64;
    Shader* SkyboxShader = ShaderSystemGet(BuiltinShaderNameSkybox);
    TextureMap* Maps[1] = {&State->Skybox.CubeMap};
    if (!CrystalShaderAcquireInstanceResources(SkyboxShader, Maps, &State->Skybox.InstanceID)) {
        FLFATAL("Unable to acquire shader resources for skybox texture.");
        return false;
    }

    // World Meshes
    // Invalidate all meshes.
    for (UInt32 i = 0; i < 10; ++i) {
        State->Meshes[i].Generation = InvalidIDUInt8;
        State->UIMeshes[i].Generation = InvalidIDUInt8;
    }

    UInt8 MeshCount = 0;

    // Load up a cube configuration, and load geometry from it.
    Mesh* CubeMesh = &State->Meshes[MeshCount];
    CubeMesh->GeometryCount = 1;
    CubeMesh->Geometries = FMAllocate(sizeof(Mesh*) * CubeMesh->GeometryCount, MEMORY_TAG_ARRAY);
    GeometryConfig GConfig = GeometrySystemGenerateCubeConfig(10.0f, 10.0f, 10.0f, 1.0f, 1.0f, "Test Cube", "DefaultMaterial");
    CubeMesh->Geometries[0] = GeometrySystemAcquireFromConfig(GConfig, true);
    CubeMesh->Transform = TransformCreate();
    MeshCount++;
    CubeMesh->Generation = 0;
    // Clean up the allocations for the geometry config.
    GeometrySystemConfigDispose(&GConfig);

    // A second cube
    Mesh* CubeMesh2 = &State->Meshes[MeshCount];
    CubeMesh2->GeometryCount = 1;
    CubeMesh2->Geometries = FMAllocate(sizeof(Mesh*) * CubeMesh2->GeometryCount, MEMORY_TAG_ARRAY);
    GConfig = GeometrySystemGenerateCubeConfig(5.0f, 5.0f, 5.0f, 1.0f, 1.0f, "Test Cube 2", "DefaultMaterial");
    CubeMesh2->Geometries[0] = GeometrySystemAcquireFromConfig(GConfig, true);
    CubeMesh2->Transform = TransformFromPosition((Vec3){.x = 10.0f, .y = 0.0f, .z = 1.0f});
    // Set the first cube as the parent to the second.
    TransformSetParent(&CubeMesh2->Transform, &CubeMesh->Transform);
    CubeMesh2->Generation = 0;
    MeshCount++;
    // Clean up the allocations for the geometry config.
    GeometrySystemConfigDispose(&GConfig);

    // A third cube!
    Mesh* CubeMesh3 = &State->Meshes[MeshCount];
    CubeMesh3->GeometryCount = 1;
    CubeMesh3->Geometries = FMAllocate(sizeof(Mesh*) * CubeMesh3->GeometryCount, MEMORY_TAG_ARRAY);
    GConfig = GeometrySystemGenerateCubeConfig(2.0f, 2.0f, 2.0f, 1.0f, 1.0f, "Test Cube 3", "DefaultMaterial");
    CubeMesh3->Geometries[0] = GeometrySystemAcquireFromConfig(GConfig, true);
    CubeMesh3->Transform = TransformFromPosition((Vec3){.x = 5.0f, .y = 0.0f, .z = 1.0f});
    // Set the first cube as the parent to the second.
    TransformSetParent(&CubeMesh3->Transform, &CubeMesh2->Transform);
    MeshCount++;
    CubeMesh3->Generation = 0;
    // Clean up the allocations for the geometry config.
    GeometrySystemConfigDispose(&GConfig);

    State->CarMesh = &State->Meshes[MeshCount];
    State->CarMesh->Transform = TransformFromPosition((Vec3){.x = 15.0f, .y = 0.0f, .z = 1.0f});
    MeshCount++;

    State->SponzaMesh = &State->Meshes[MeshCount];
    State->SponzaMesh->Transform = TransformFromPositionRotationScale((Vec3){.x = 15.0f, .y = 0.0f, .z = 1.0f}, QuaternionIdentity(), (Vec3){.x = 0.05f, .y = 0.05f, .z = 0.05f});
    MeshCount++;

    GeometryConfig UIConfig;
    UIConfig.VertexSize = sizeof(Vertex2D);
    UIConfig.VertexCount = 4;
    UIConfig.IndexSize = sizeof(UInt32);
    UIConfig.IndexCount = 6;
    StringNcopy(UIConfig.MaterialName, "TestUIMaterial", MaterialNameMaxLength);
    StringNcopy(UIConfig.Name, "TestUIGeometry", GeometryNameMaxLength);    


    Vertex2D Vertices2D[4];
    FMZeroMemory(Vertices2D, sizeof(Vertex2D) * 4);


    const Float32 XStarting = 0.0f;
    const Float32 YStarting = 0.0f;
    const Float32 Width = XStarting + 128.0f;
    const Float32 Height = YStarting + 32.0f;

    Vertices2D[0].Position.x = XStarting;
    Vertices2D[0].Position.y = YStarting;
    Vertices2D[0].TextureCoordinates.u = 0.0f;
    Vertices2D[0].TextureCoordinates.v = 0.0f;

    Vertices2D[1].Position.x = Width;
    Vertices2D[1].Position.y = Height;
    Vertices2D[1].TextureCoordinates.u = 1.0f;
    Vertices2D[1].TextureCoordinates.v = 1.0f;

    Vertices2D[2].Position.x = XStarting;
    Vertices2D[2].Position.y = Height;
    Vertices2D[2].TextureCoordinates.u = 0.0f;
    Vertices2D[2].TextureCoordinates.v = 1.0f;

    Vertices2D[3].Position.x = Width;
    Vertices2D[3].Position.y = YStarting;
    Vertices2D[3].TextureCoordinates.u = 1.0f;
    Vertices2D[3].TextureCoordinates.v = 0.0f;

    UInt32 Indices2D[6] = {2, 1, 0, 3, 0, 1};
    UIConfig.Indices = Indices2D;
    UIConfig.Vertices = Vertices2D;

    State->UIMeshes[0].GeometryCount = 1;
    State->UIMeshes[0].Geometries = FMAllocate(sizeof(Geometry*), MEMORY_TAG_ARRAY);
    State->UIMeshes[0].Geometries[0] = GeometrySystemAcquireFromConfig(UIConfig, true);
    State->UIMeshes[0].Transform = TransformCreate();
    State->UIMeshes[0].Generation = 0;

    // State->TestGeometry = GeometrySystemGetDefault();

    if (!State->Instance->Initialize(State->Instance))
    {
        FLFATAL("Game Failed to Initalize");
        return false;
    }

    // Call resize once to ensure the proper size has been set.
    CrystalOnResize(State->Width, State->Height);
    State->Instance->OnResize(State->Instance, State->Width, State->Height);

    return true;
}

Bool8 AppRun()
{
    ClockStart(&State->Clock);
    ClockUpdate(&State->Clock);
    State->PreviousTime = State->Clock.Elapsed;
    // Float64 RunningTime = 0;
    UInt8 FrameCount = 0;
    Float64 TargetFrameRate = 120.0;
    Float64 TargetFrameSeconds = 1.0 / TargetFrameRate;
    State->IsRunning = true;

    FLDEBUG("%s", GetMemoryUsageString());

    while(State->IsRunning)
        {
            if (!PlatformPollEvents())
            {
                State->IsRunning = false;
            }

            if (!State->IsSuspended)
            {
                ClockUpdate(&State->Clock);
                Float64 CurrentTime = State->Clock.Elapsed;
                Float64 DeltaTime = (CurrentTime - State->PreviousTime);
                Float64 FrameStartTime = PlatformGetAbsoluteTime();

                // Update the job system.
                JobSystemUpdate();

                if (!State->Instance->Update(State->Instance, (Float32)DeltaTime))
                {
                    FLFATAL("The Game's Update Function failed! shutting down application");
                    State->IsRunning = false;
                    break;
                }

                // Calls Render Routine
                if (!State->Instance->Render(State->Instance, (Float32)DeltaTime))
                {
                    FLFATAL("The Game's Render Function failed! shutting down application");
                    State->IsRunning = false;
                    break;
                }

                // Perform a small rotation on the first mesh.
                Quaternion Rotation = QuaternionFromAxisAngle((Vec3){.x = 0, .y = 1, .z = 0}, 0.5f * DeltaTime, false);
                TransformRotate(&State->Meshes[0].Transform, Rotation);

                // Perform a similar rotation on the second mesh, if it exists.
                TransformRotate(&State->Meshes[1].Transform, Rotation);
                    

                // Perform a similar rotation on the third mesh, if it exists.
                TransformRotate(&State->Meshes[2].Transform, Rotation);

                // TODO: refactor packet creation
                RenderPacket Packet = {0};
                Packet.DeltaTime = DeltaTime;
                
                // TODO: Read from frame config.
                Packet.ViewCount = 3;
                RenderViewPacket Views[3];
                FMZeroMemory(Views, sizeof(RenderViewPacket) * Packet.ViewCount);
                Packet.Views = Views;

                // Skybox
                SkyboxPacketData SkyboxData = {0};
                SkyboxData.Skybox = &State->Skybox;
                if (!RenderViewSystemBuildPacket(RenderViewSystemGet("Skybox"), &SkyboxData, &Packet.Views[0])) {
                    FLERROR("Failed to build packet for view 'skybox'.");
                    return false;
                }
                
                // World
                MeshPacketData WorldMeshData = {0};

                UInt32 MeshCount = 0;
                Mesh* Meshes[10];
                // TODO: flexible size array
                for (UInt32 i = 0; i < 10; ++i) {
                    if (State->Meshes[i].Generation != InvalidIDUInt8) {
                        Meshes[MeshCount] = &State->Meshes[i];
                        MeshCount++;
                    }
                }
                WorldMeshData.MeshCount = MeshCount;
                WorldMeshData.Meshes = Meshes;

                // TODO: performs a lookup on every frame.
                if (!RenderViewSystemBuildPacket(RenderViewSystemGet("WorldOpaque"), &WorldMeshData, &Packet.Views[1])) {
                    FLERROR("Failed to build packet for view 'WorldOpaque'.");
                    return false;
                }
            
                // UI
                // Update the bitmap text with camera position. NOTE: just using the default camera for now.
                Camera* WorldCamera = CameraSystemGetDefault();
                Vec3 Position = CameraPositionGet(WorldCamera);
                Vec3 EulerRotation = CameraRotationEulerGet(WorldCamera);

                char TextBuffer[256];
                StringFormat(
                    TextBuffer,
                    "Camera Position: [%.3f, %.3f, %.3f]\nCamera Rotation: [%.3f, %.3f, %.3f]",
                    Position.x, Position.y, Position.z,
                    RadiansToDegrees(EulerRotation.x), RadiansToDegrees(EulerRotation.y), RadiansToDegrees(EulerRotation.z));
                UITextSetText(&State->TestText, TextBuffer);

                UIPacketData UIPacket = {};
               
                UInt32 UIMeshCount = 0;
                Mesh* UIMeshes[10];

                // TODO: flexible size array
                for (UInt32 i = 0; i < 10; ++i) {
                    if (State->UIMeshes[i].Generation != InvalidIDUInt8) {
                        UIMeshes[UIMeshCount] = &State->UIMeshes[i];
                        UIMeshCount++;
                    }
                }

                UIPacket.MeshData.MeshCount = UIMeshCount;
                UIPacket.MeshData.Meshes = UIMeshes;
                UIPacket.TextCount = 2;
                UIText* Texts[2];
                Texts[0] = &State->TestText;
                Texts[1] = &State->TestSysText;
                UIPacket.Texts = Texts;
                if (!RenderViewSystemBuildPacket(RenderViewSystemGet("UI"), &UIPacket, &Packet.Views[2])) {
                    FLERROR("Failed to build packet for view 'UI'.");
                    return false;
                }

                // TODO: end temp
            
                CrystalDrawFrame(&Packet);
            
                // TODO: temp
                // Cleanup the packet.
                for (UInt32 i = 0; i < Packet.ViewCount; ++i) {
                    Packet.Views[i].View->OnDestroyPacket(Packet.Views[i].View, &Packet.Views[i]);
                }
                // TODO: end temp


                Float64 FrameEndTime = PlatformGetAbsoluteTime();
                Float64 FrameElapsedTime = FrameEndTime - FrameStartTime;
                // RunningTime += FrameElapsedTime;
                Float64 RemainingSeconds = TargetFrameSeconds - FrameElapsedTime;

                if (RemainingSeconds > 0)
                {
                    UInt64 RemainingMiliseconds = (UInt64)(RemainingSeconds * 1000);

                    Bool8 LimitFrames = false;
                    if (RemainingMiliseconds > 0 && LimitFrames)
                    {
                        PlatformSleep(RemainingMiliseconds - 1);
                    }
                }
                FrameCount++;

                (void)FrameCount;

            // NOTE: Input update/state copying should always be handled
            // after any input should be recorded; I.E. before this line.
            // As a safety, input is the last thing to be updated before
            // this frame ends.
            InputUpdate(DeltaTime);

                State->PreviousTime = CurrentTime;
            }
        }

    State->IsRunning = false;

    // TODO: Temp
    // TODO: implement skybox destroy.
    CrystalTextureMapReleaseResources(&State->Skybox.CubeMap);
    // Destroy ui texts
    UITextDestroy(&State->TestText);
    UITextDestroy(&State->TestSysText);
    // TODO: end temp

    EventUnregister(EVENT_APP_QUIT, 0, AppOnEvent);

    EventUnregister(EVENT_KEY_DOWN, 0, AppOnKeyEvent);
    EventUnregister(EVENT_KEY_UP, 0, AppOnKeyEvent);

    EventUnregister(EVENT_MOUSE_DOWN, 0, AppOnMouseButtonEvent);
    EventUnregister(EVENT_MOUSE_UP, 0, AppOnMouseButtonEvent);

    EventUnregister(EVENT_RESIZED, 0, AppOnWindowResize);

    EventUnregister(EVENT_DEBUG0, 0, EventOnDebugEvent);
    EventUnregister(EVENT_DEBUG1, 0, EventOnDebugEvent);

    InputSystemShutdown(State->InputState);

    FontSystemShutdown(State->FontState);

    GeometrySystemShutdown(State->GeometryState);

    MaterialSystemShutdown(State->MaterialState);

    TextureSystemShutdown(State->TextureState);

    ShaderSystemShutdown(State->ShaderState);

    RenderViewSystemShutdown(State->RendererViewState);

    CrystalShutdown(State->CrystalState);

    ResourceSystemShutdown(State->ResourceState);

    JobSystemShutdown(State->JobState);

    PlatformSystemShutdown(&State->PlatformState);

    EventSystemShutdown(State->EventState);

    MemorySystemShutdown();

    return true;
}

Bool8 AppOnEvent(UInt16 Code, void* Sender, void* Reciever, EventContext Context)
{
    (void)Reciever;
    (void)Sender;
    (void)Context;

    switch (Code)
    {
        case EVENT_APP_QUIT:
        {
            FLDEBUG("Event Code APP_QUIT Recieved, Shutting Down.");
            State->IsRunning = false;
            return true;
        }
    }
    return false;
}

Bool8 AppOnKeyEvent(UInt16 Code, void* Sender, void* Reciever, EventContext Context)
{
    (void)Reciever;
    (void)Sender;
    if (Code == EVENT_KEY_DOWN) {
        UInt16 KeyCode = Context.Data.UInt16[0];
        if (KeyCode == EscapeKey) {
            // NOTE: Technically firing an event to itself, but there may be other listeners.
            EventContext Data = {0};
            EventFire(EVENT_APP_QUIT, 0, Data);

            // Block anything else from processing this.
            return true;
        
        } else if (KeyCode == AKey) {
            // Example on checking for a key
            // FLDEBUG("Explicit - A key pressed!");
        } else {
            // FLTRACE("'%c' key pressed in window.", KeyCode);
        }
    } else if (Code == EVENT_KEY_UP) {
        UInt16 KeyCode = Context.Data.UInt16[0];
        if (KeyCode == BKey) {
            // Example on checking for a key
            // FLDEBUG("Explicit - B key released!");
        } else {
            // FLTRACE("'%c' key released in window.", KeyCode);
        }
    }
    return false;
}

Bool8 AppOnMouseButtonEvent(UInt16 Code, void* Sender, void* Reciever, EventContext Context)
{
    (void)Reciever;
    (void)Sender;
    if (Code == EVENT_MOUSE_DOWN)
    {
        UInt16 ButtonCode = Context.Data.UInt16[0];
        
        if (ButtonCode == MouseButtonRight)
        {
            // FLDEBUG("Explicit - Right mouse button pressed!");
        } else {
            // FLTRACE("Mouse button %d pressed in window.", ButtonCode);
        }
        
    } else if (Code == EVENT_MOUSE_UP)
    {
        UInt16 ButtonCode = Context.Data.UInt16[0];
        
        if (ButtonCode == MouseButtonLeft) {
            // FLDEBUG("Explicit - Left mouse button released!");
        } else {
            // FLTRACE("Mouse button %d released in window.", ButtonCode);
        }
    }
    return false;
}

Bool8 AppOnWindowResize(UInt16 Code, void* Sender, void* Reciever, EventContext Context)
{
    (void)Reciever;
    (void)Sender;
    if (Code == EVENT_RESIZED)
    {
        UInt16 Width = Context.Data.UInt16[0];
        UInt16 Height = Context.Data.UInt16[1];

        if (Width != State->Width || Height != State->Height)
        {
            State->Width = Width;
            State->Height = Height;

            // FLTRACE("Window Resize: %i, %i", Width, Height);

             if (Width == 0 || Height == 0) {
                FLINFO("Window minimized, suspending application.");
                State->IsSuspended = true;
                return true;
            } else {
                if (State->IsSuspended) {
                    FLINFO("Window restored, resuming application.");
                    State->IsSuspended = false;
                }
                State->Instance->OnResize(State->Instance, Width, Height);
                CrystalOnResize(Width, Height);
            }
        }
    }

    return false;
}