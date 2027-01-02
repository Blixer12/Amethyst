#include "Application.h"
#include "GameInstance.h"

#include "Platform/Platform.h"

#include "Version.h"

#include "Core/Memory.h"
#include "Core/Logger.h"
#include "Core/Event.h"
#include "Core/Input.h"
#include "Core/Clock.h"
#include "Core/FString.h"
#include "Core/UUID.h"
#include "Core/Metrics.h"

#include "Containers/Vector.h"

#include "Memory/LinearAllocator.h"

#include "Renderer/CrystalFrontend.h"

// Systems
#include "Core/Console.h"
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

/** @brief The Application state while running. */
typedef struct ApplicationState {
    Game* Instance;
    Bool8 IsRunning;
    Bool8 IsSuspended;
    Int16 Width;
    Int16 Height;
    Clock Clock;
    Float64 PreviousTime;
    LinearAllocator SystemsAllocator;

    // Core
    UInt64 ConsoleMemoryRequirement;
    void* ConsoleState;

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
} ApplicationState;

static ApplicationState* AppState;

void ApplicationGetWindowSize(UInt32* Width, UInt32* Height) 
{
    if (Width && Height) {
        *Width = AppState->Width;
        *Height = AppState->Height;
    }
}

Bool8 ApplicationOnEvent(UInt16 Code, void* Sender, void* Receiver, EventContext Context);
Bool8 ApplicationOnResize(UInt16 Code, void* Sender, void* Receiver, EventContext Context);

Bool8 ApplicationCreate(Game* Instance)
{
    if (Instance->ApplicationState)
    {
        FLFATAL("ApplicationCreate() function was called more than once");
        return false;
    }

    MemorySystemConfig Config = {0};
    Config.TotalAllocationSize = GIBIBYTES((UInt64)2);
    if (!MemorySystemInitialize(Config))
    {
        FLERROR("Failed to init memory, shutting down");
        return false;
    }

    // Seed the uuid generator.
    // TODO: A better seed here.
    UUIDSeed(131071);

    // Metrics
    MetricsInitialize();

    // Allocate the game state.
    Instance->State = FMAllocate(Instance->StateMemoryRequirement, MEMORY_TAG_GAME);

    Instance->ApplicationState = FMAllocate(sizeof(ApplicationState), MEMORY_TAG_APPLICATION);
    AppState = Instance->ApplicationState;
    AppState->Instance = Instance;
    AppState->IsRunning = false;
    AppState->IsSuspended = false;

    UInt64 SystemAllocatorTotalSize = 64 * 1024 * 1024; // 64MB
    LinearAllocatorCreate(SystemAllocatorTotalSize, 0, &AppState->SystemsAllocator);
        
    

    // Initializes Subsystems

    // Console
    ConsoleInitialize(&AppState->ConsoleMemoryRequirement, 0);
    AppState->ConsoleState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->ConsoleMemoryRequirement);
    ConsoleInitialize(&AppState->ConsoleMemoryRequirement, AppState->ConsoleState);

    // Events
    EventSystemInitialize(&AppState->EventSystemMemoryRequirement, 0);
    AppState->EventState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->EventSystemMemoryRequirement);
    EventSystemInitialize(&AppState->EventSystemMemoryRequirement, AppState->EventState);

    // Logging
    LogCreate(&AppState->LogSystemMemoryRequirement, 0);
    AppState->LogState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->LogSystemMemoryRequirement);

    if (!LogCreate(&AppState->LogSystemMemoryRequirement, AppState->LogState))
    {
        FLERROR("Failed to Create Log system: Shutting Down...");
        return false;
    }

    InputSystemInitialize(&AppState->InputSystemMemoryRequirement, 0);
    AppState->InputState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->InputSystemMemoryRequirement);
    InputSystemInitialize(&AppState->InputSystemMemoryRequirement, AppState->InputState);

    EventRegister(EVENT_APPLICATION_QUIT, 0, ApplicationOnEvent);
    EventRegister(EVENT_RESIZED, 0, ApplicationOnResize);

    PlatformSystemStartup(&AppState->PlatformSystemMemoryRequirement, 0, 0, 0, 0, 0, 0);
    AppState->PlatformState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->PlatformSystemMemoryRequirement);
    if (!PlatformSystemStartup(
        &AppState->PlatformSystemMemoryRequirement,
        AppState->PlatformState, 
        Instance->AppConfig.Name, 
        Instance->AppConfig.StartX, 
        Instance->AppConfig.StartY, 
        Instance->AppConfig.StartWidth, 
        Instance->AppConfig.StartHeight))
    {
        return false;
    }

    // Resource System
    ResourceSystemConfig ResourceSysConfig;
    ResourceSysConfig.AssetBasePath = "../Assets";
    ResourceSysConfig.MaxLoaderCount = 32;

    ResourceSystemInitialize(&AppState->ResourceSystemMemoryRequirement, 0, ResourceSysConfig);
    AppState->ResourceState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->ResourceSystemMemoryRequirement);

    if (!ResourceSystemInitialize(&AppState->ResourceSystemMemoryRequirement, AppState->ResourceState, ResourceSysConfig)) {
        FLFATAL("Failed to initialize Resource system. Application cannot continue.");
        return false;
    }

    // Shader system
    ShaderSystemConfig ShaderSysConfig;
    ShaderSysConfig.MaxShaderCount = 1024;
    ShaderSysConfig.MaxUniformCount = 128;
    ShaderSysConfig.MaxGlobalTextures = 31;
    ShaderSysConfig.MaxInstanceTextures = 31;
    ShaderSystemInitialize(&AppState->ShaderSystemMemoryRequirement, 0, ShaderSysConfig);
    AppState->ShaderState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->ShaderSystemMemoryRequirement);
    if (!ShaderSystemInitialize(&AppState->ShaderSystemMemoryRequirement, AppState->ShaderState, ShaderSysConfig)) {
        FLFATAL("Failed to initialize shader system. Aborting application.");
        return false;
    }
    
    // Crystal system
    CrystalInitialize(&AppState->CrystalSystemMemoryRequirement, 0, 0);
    AppState->CrystalState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->CrystalSystemMemoryRequirement);
    if (!CrystalInitialize(&AppState->CrystalSystemMemoryRequirement, AppState->CrystalState, Instance->AppConfig.Name)) {
        FLFATAL("Failed to initialize crystal system. Aborting application.");
        return false;
    }

    Bool8 CrystalMultithreaded = CrystalIsMultithreaded();

    if (!Instance->Boot(Instance)) {
        FLFATAL("Game boot sequence failed, aborting application");
        return false;
    }
    
    // Report engine version TODO: Maybe after init?
    FLINFO("Amethyst Engine version: %s Date: %s", FVERSION, FBUILD_DATE);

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
    // Requires knowledge of Crystal's multithread support, so should be initialized here.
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

    JobSystemInitialize(&AppState->JobSystemMemoryRequirement, 0, 0, 0);
    AppState->JobState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->JobSystemMemoryRequirement);
    if (!JobSystemInitialize(&AppState->JobSystemMemoryRequirement, AppState->JobState, ThreadCount, JobThreadTypes)) {
        FLFATAL("Failed to initialize job system. Aborting application.");
        return false;
    }

    // Texture system.
    TextureSystemConfig TextureSysConfig;
    TextureSysConfig.MaxTextureCount = 65536;

    TextureSystemInitialize(&AppState->TextureSystemMemoryRequirement, 0, TextureSysConfig);
    AppState->TextureState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->TextureSystemMemoryRequirement);

    if (!TextureSystemInitialize(&AppState->TextureSystemMemoryRequirement, AppState->TextureState, TextureSysConfig)) {
        FLFATAL("Failed to initialize texture system. Application cannot continue.");
        return false;
    }

    // Font system.
    FontSystemInitialize(&AppState->FontSystemMemoryRequirement, 0, &Instance->AppConfig.FontConfig);
    AppState->FontState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->FontSystemMemoryRequirement);
    if (!FontSystemInitialize(&AppState->FontSystemMemoryRequirement, AppState->FontState, &Instance->AppConfig.FontConfig)) {
        FLFATAL("Failed to initialize font system. Application cannot continue.");
        return false;
    }

    // Camera
    CameraSystemConfig CameraSysConfig;
    CameraSysConfig.MaxCameraCount = 64;
    CameraSystemInitialize(&AppState->CameraSystemMemoryRequirement, 0, CameraSysConfig);
    AppState->CameraState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->CameraSystemMemoryRequirement);
    if (!CameraSystemInitialize(&AppState->CameraSystemMemoryRequirement, AppState->CameraState, CameraSysConfig)) {
        FLFATAL("Failed to initialize camera system. Application cannot continue.");
        return false;
    }

    RenderViewSystemConfig RenderViewSysConfig = {0};
    RenderViewSysConfig.MaxViewCount = 351;
    RenderViewSystemInitialize(&AppState->RendererViewSystemMemoryRequirement, 0, RenderViewSysConfig);
    AppState->RendererViewState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->RendererViewSystemMemoryRequirement);
    if (!RenderViewSystemInitialize(&AppState->RendererViewSystemMemoryRequirement, AppState->RendererViewState, RenderViewSysConfig)) {
        FLFATAL("Failed to initialize render view system. Aborting application.");
        return false;
    }
    
    // Load render views from app config.
    UInt32 ViewCount = VectorSize(Instance->AppConfig.RenderViews);
    for (UInt32 v = 0; v < ViewCount; ++v) {
        RenderViewConfig* View = &Instance->AppConfig.RenderViews[v];
        if (!RenderViewSystemCreate(View)) {
            FLFATAL("Failed to create view '%s'. Aborting application.", View->Name);
            return false;
        }
    }

    // Material system
    MaterialSystemConfig MaterialSysConfig;
    MaterialSysConfig.MaxMaterialCount = 4096;

    MaterialSystemInitialize(&AppState->MaterialSystemMemoryRequirement, 0, MaterialSysConfig);
    AppState->MaterialState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->MaterialSystemMemoryRequirement);

    if (!MaterialSystemInitialize(&AppState->MaterialSystemMemoryRequirement, AppState->MaterialState, MaterialSysConfig)) {
        FLFATAL("Failed to initialize material system. Application cannot continue.");
        return false;
    }

    // Geometry system
    GeometrySystemConfig GeometrySysConfig;
    GeometrySysConfig.MaxGeometryCount = 4096;

    GeometrySystemInitialize(&AppState->GeometrySystemMemoryRequirement, 0, GeometrySysConfig);
    AppState->GeometryState = LinearAllocatorAllocate(&AppState->SystemsAllocator, AppState->GeometrySystemMemoryRequirement);

    if (!GeometrySystemInitialize(&AppState->GeometrySystemMemoryRequirement, AppState->GeometryState, GeometrySysConfig)) {
        FLFATAL("Failed to initialize geometry system. Application cannot continue.");
        return false;
    }

    // Initialize the game
    if (!AppState->Instance->Initialize(AppState->Instance)) {
        FLFATAL("Game Failed to Initalize");
        return false;
    }

    // Call resize once to ensure the proper size has been set.
    CrystalOnResize(AppState->Width, AppState->Height);
    AppState->Instance->OnResize(AppState->Instance, AppState->Width, AppState->Height);

    return true;
}

Bool8 ApplicationRun()
{
    AppState->IsRunning = true;
    ClockStart(&AppState->Clock);
    ClockUpdate(&AppState->Clock);
    AppState->PreviousTime = AppState->Clock.Elapsed;
    // Float64 RunningTime = 0;
    UInt8 FrameCount = 0;
    Float64 TargetFrameRate = 120.0;
    Float64 TargetFrameSeconds = 1.0 / TargetFrameRate;
    Float64 FrameElapsedTime = 0;

    FLDEBUG("%s", GetMemoryUsageString());

    while(AppState->IsRunning)
        {
            if (!PlatformPollEvents())
            {
                AppState->IsRunning = false;
            }

            if (!AppState->IsSuspended)
            {
                ClockUpdate(&AppState->Clock);
                Float64 CurrentTime = AppState->Clock.Elapsed;
                Float64 DeltaTime = (CurrentTime - AppState->PreviousTime);
                Float64 FrameStartTime = PlatformGetAbsoluteTime();

                // Update the job system.
                JobSystemUpdate();

                MetricsUpdate(FrameElapsedTime);

                if (!AppState->Instance->Update(AppState->Instance, (Float32)DeltaTime))
                {
                    FLFATAL("The Game's Update Function failed! shutting down application");
                    AppState->IsRunning = false;
                    break;
                }

                // TODO: refactor packet creation
                RenderPacket Packet = {0};
                Packet.DeltaTime = DeltaTime;
                
                // Call the game's render routine.
                if (!AppState->Instance->Render(AppState->Instance, &Packet, (Float32)DeltaTime)) {
                    FLFATAL("Game render failed, shutting down.");
                    AppState->IsRunning = false;
                    break;
                }

                CrystalDrawFrame(&Packet);

                // Cleanup the packet.
                for (UInt32 i = 0; i < Packet.ViewCount; ++i) {
                    Packet.Views[i].View->OnDestroyPacket(Packet.Views[i].View, &Packet.Views[i]);
                }


                Float64 FrameEndTime = PlatformGetAbsoluteTime();
                FrameElapsedTime = FrameEndTime - FrameStartTime;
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

                AppState->PreviousTime = CurrentTime;
            }
        }

    AppState->IsRunning = false;

    // Shut down the game.
    AppState->Instance->Shutdown(AppState->Instance);

    EventUnregister(EVENT_APPLICATION_QUIT, 0, ApplicationOnEvent);
    EventUnregister(EVENT_RESIZED, 0, ApplicationOnResize);

    InputSystemShutdown(AppState->InputState);

    FontSystemShutdown(AppState->FontState);

    RenderViewSystemShutdown(AppState->RendererViewState);

    GeometrySystemShutdown(AppState->GeometryState);

    MaterialSystemShutdown(AppState->MaterialState);

    TextureSystemShutdown(AppState->TextureState);

    ShaderSystemShutdown(AppState->ShaderState);

    CrystalShutdown(AppState->CrystalState);

    ResourceSystemShutdown(AppState->ResourceState);

    JobSystemShutdown(AppState->JobState);

    PlatformSystemShutdown(&AppState->PlatformState);

    EventSystemShutdown(AppState->EventState);

    ConsoleShutdown(AppState->ConsoleState);

    MemorySystemShutdown();

    return true;
}

Bool8 ApplicationOnEvent(UInt16 Code, void* Sender, void* Receiver, EventContext Context)
{
    (void)Receiver;
    (void)Sender;
    (void)Context;

    switch (Code)
    {
        case EVENT_APPLICATION_QUIT:
        {
            FLDEBUG("Event Code APP_QUIT Recieved, Shutting Down.");
            AppState->IsRunning = false;
            return true;
        }
    }
    return false;
}

Bool8 ApplicationOnResize(UInt16 Code, void* Sender, void* Receiver, EventContext Context)
{
    (void)Receiver;
    (void)Sender;
    if (Code == EVENT_RESIZED)
    {
        UInt16 Width = Context.Data.UInt16[0];
        UInt16 Height = Context.Data.UInt16[1];

        if (Width != AppState->Width || Height != AppState->Height)
        {
            AppState->Width = Width;
            AppState->Height = Height;

            // FLTRACE("Window Resize: %i, %i", Width, Height);

             if (Width == 0 || Height == 0) {
                FLINFO("Window minimized, suspending application.");
                AppState->IsSuspended = true;
                return true;
            } else {
                if (AppState->IsSuspended) {
                    FLINFO("Window restored, resuming application.");
                    AppState->IsSuspended = false;
                }
                AppState->Instance->OnResize(AppState->Instance, Width, Height);
                CrystalOnResize(Width, Height);
            }
        }
    }

    // Event purposely not handled to allow other listeners to get this.
    return false;
}