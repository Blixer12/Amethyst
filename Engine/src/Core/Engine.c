#include "Engine.h"
#include "AppInstance.h"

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
#include "Core/FVar.h"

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
typedef struct EngineState {
    Application* Instance;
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

    UInt64 FVarMemoryRequirement;
    void* FVarState;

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
} EngineState;

static EngineState* EngineStatePtr;

Bool8 EngineOnEvent(UInt16 Code, void* Sender, void* Receiver, EventContext Context);
Bool8 EngineOnResize(UInt16 Code, void* Sender, void* Receiver, EventContext Context);

Bool8 EngineCreate(Application* Instance)
{
    if (Instance->EngineState)
    {
        FLFATAL("EngineCreate() function was called more than once");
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

    Instance->EngineState = FMAllocate(sizeof(EngineState), MEMORY_TAG_ENGINE);
    EngineStatePtr = Instance->EngineState;
    EngineStatePtr->Instance = Instance;
    EngineStatePtr->IsRunning = false;
    EngineStatePtr->IsSuspended = false;

    UInt64 SystemAllocatorTotalSize = 64 * 1024 * 1024; // 64MB
    LinearAllocatorCreate(SystemAllocatorTotalSize, 0, &EngineStatePtr->SystemsAllocator);
        
    

    // Initializes Subsystems

    // Console
    ConsoleInitialize(&EngineStatePtr->ConsoleMemoryRequirement, 0);
    EngineStatePtr->ConsoleState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->ConsoleMemoryRequirement);
    ConsoleInitialize(&EngineStatePtr->ConsoleMemoryRequirement, EngineStatePtr->ConsoleState);

    // Events
    EventSystemInitialize(&EngineStatePtr->EventSystemMemoryRequirement, 0);
    EngineStatePtr->EventState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->EventSystemMemoryRequirement);
    EventSystemInitialize(&EngineStatePtr->EventSystemMemoryRequirement, EngineStatePtr->EventState);

    // KVars
    FVarInitialize(&EngineStatePtr->FVarMemoryRequirement, 0);
    EngineStatePtr->FVarState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->FVarMemoryRequirement);
    FVarInitialize(&EngineStatePtr->FVarMemoryRequirement, EngineStatePtr->FVarState);

    // Logging
    LogCreate(&EngineStatePtr->LogSystemMemoryRequirement, 0);
    EngineStatePtr->LogState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->LogSystemMemoryRequirement);

    if (!LogCreate(&EngineStatePtr->LogSystemMemoryRequirement, EngineStatePtr->LogState))
    {
        FLERROR("Failed to Create Log system: Shutting Down...");
        return false;
    }

    InputSystemInitialize(&EngineStatePtr->InputSystemMemoryRequirement, 0);
    EngineStatePtr->InputState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->InputSystemMemoryRequirement);
    InputSystemInitialize(&EngineStatePtr->InputSystemMemoryRequirement, EngineStatePtr->InputState);

    EventRegister(EVENT_APPLICATION_QUIT, 0, EngineOnEvent);
    EventRegister(EVENT_RESIZED, 0, EngineOnResize);

    PlatformSystemStartup(&EngineStatePtr->PlatformSystemMemoryRequirement, 0, 0, 0, 0, 0, 0);
    EngineStatePtr->PlatformState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->PlatformSystemMemoryRequirement);
    if (!PlatformSystemStartup(
        &EngineStatePtr->PlatformSystemMemoryRequirement,
        EngineStatePtr->PlatformState, 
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

    ResourceSystemInitialize(&EngineStatePtr->ResourceSystemMemoryRequirement, 0, ResourceSysConfig);
    EngineStatePtr->ResourceState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->ResourceSystemMemoryRequirement);

    if (!ResourceSystemInitialize(&EngineStatePtr->ResourceSystemMemoryRequirement, EngineStatePtr->ResourceState, ResourceSysConfig)) {
        FLFATAL("Failed to initialize Resource system. Application cannot continue.");
        return false;
    }

    // Shader system
    ShaderSystemConfig ShaderSysConfig;
    ShaderSysConfig.MaxShaderCount = 1024;
    ShaderSysConfig.MaxUniformCount = 128;
    ShaderSysConfig.MaxGlobalTextures = 31;
    ShaderSysConfig.MaxInstanceTextures = 31;
    ShaderSystemInitialize(&EngineStatePtr->ShaderSystemMemoryRequirement, 0, ShaderSysConfig);
    EngineStatePtr->ShaderState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->ShaderSystemMemoryRequirement);
    if (!ShaderSystemInitialize(&EngineStatePtr->ShaderSystemMemoryRequirement, EngineStatePtr->ShaderState, ShaderSysConfig)) {
        FLFATAL("Failed to initialize shader system. Aborting application.");
        return false;
    }
    
    // Crystal system
    CrystalInitialize(&EngineStatePtr->CrystalSystemMemoryRequirement, 0, 0);
    EngineStatePtr->CrystalState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->CrystalSystemMemoryRequirement);
    if (!CrystalInitialize(&EngineStatePtr->CrystalSystemMemoryRequirement, EngineStatePtr->CrystalState, Instance->AppConfig.Name)) {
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

    JobSystemInitialize(&EngineStatePtr->JobSystemMemoryRequirement, 0, 0, 0);
    EngineStatePtr->JobState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->JobSystemMemoryRequirement);
    if (!JobSystemInitialize(&EngineStatePtr->JobSystemMemoryRequirement, EngineStatePtr->JobState, ThreadCount, JobThreadTypes)) {
        FLFATAL("Failed to initialize job system. Aborting application.");
        return false;
    }

    // Texture system.
    TextureSystemConfig TextureSysConfig;
    TextureSysConfig.MaxTextureCount = 65536;

    TextureSystemInitialize(&EngineStatePtr->TextureSystemMemoryRequirement, 0, TextureSysConfig);
    EngineStatePtr->TextureState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->TextureSystemMemoryRequirement);

    if (!TextureSystemInitialize(&EngineStatePtr->TextureSystemMemoryRequirement, EngineStatePtr->TextureState, TextureSysConfig)) {
        FLFATAL("Failed to initialize texture system. Application cannot continue.");
        return false;
    }

    // Font system.
    FontSystemInitialize(&EngineStatePtr->FontSystemMemoryRequirement, 0, &Instance->AppConfig.FontConfig);
    EngineStatePtr->FontState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->FontSystemMemoryRequirement);
    if (!FontSystemInitialize(&EngineStatePtr->FontSystemMemoryRequirement, EngineStatePtr->FontState, &Instance->AppConfig.FontConfig)) {
        FLFATAL("Failed to initialize font system. Application cannot continue.");
        return false;
    }

    // Camera
    CameraSystemConfig CameraSysConfig;
    CameraSysConfig.MaxCameraCount = 64;
    CameraSystemInitialize(&EngineStatePtr->CameraSystemMemoryRequirement, 0, CameraSysConfig);
    EngineStatePtr->CameraState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->CameraSystemMemoryRequirement);
    if (!CameraSystemInitialize(&EngineStatePtr->CameraSystemMemoryRequirement, EngineStatePtr->CameraState, CameraSysConfig)) {
        FLFATAL("Failed to initialize camera system. Application cannot continue.");
        return false;
    }

    RenderViewSystemConfig RenderViewSysConfig = {0};
    RenderViewSysConfig.MaxViewCount = 351;
    RenderViewSystemInitialize(&EngineStatePtr->RendererViewSystemMemoryRequirement, 0, RenderViewSysConfig);
    EngineStatePtr->RendererViewState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->RendererViewSystemMemoryRequirement);
    if (!RenderViewSystemInitialize(&EngineStatePtr->RendererViewSystemMemoryRequirement, EngineStatePtr->RendererViewState, RenderViewSysConfig)) {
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

    MaterialSystemInitialize(&EngineStatePtr->MaterialSystemMemoryRequirement, 0, MaterialSysConfig);
    EngineStatePtr->MaterialState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->MaterialSystemMemoryRequirement);

    if (!MaterialSystemInitialize(&EngineStatePtr->MaterialSystemMemoryRequirement, EngineStatePtr->MaterialState, MaterialSysConfig)) {
        FLFATAL("Failed to initialize material system. Application cannot continue.");
        return false;
    }

    // Geometry system
    GeometrySystemConfig GeometrySysConfig;
    GeometrySysConfig.MaxGeometryCount = 4096;

    GeometrySystemInitialize(&EngineStatePtr->GeometrySystemMemoryRequirement, 0, GeometrySysConfig);
    EngineStatePtr->GeometryState = LinearAllocatorAllocate(&EngineStatePtr->SystemsAllocator, EngineStatePtr->GeometrySystemMemoryRequirement);

    if (!GeometrySystemInitialize(&EngineStatePtr->GeometrySystemMemoryRequirement, EngineStatePtr->GeometryState, GeometrySysConfig)) {
        FLFATAL("Failed to initialize geometry system. Application cannot continue.");
        return false;
    }

    // Initialize the game
    if (!EngineStatePtr->Instance->Initialize(EngineStatePtr->Instance)) {
        FLFATAL("Game Failed to Initalize");
        return false;
    }

    // Call resize once to ensure the proper size has been set.
    CrystalOnResize(EngineStatePtr->Width, EngineStatePtr->Height);
    EngineStatePtr->Instance->OnResize(EngineStatePtr->Instance, EngineStatePtr->Width, EngineStatePtr->Height);

    return true;
}

Bool8 EngineRun()
{
    EngineStatePtr->IsRunning = true;
    ClockStart(&EngineStatePtr->Clock);
    ClockUpdate(&EngineStatePtr->Clock);
    EngineStatePtr->PreviousTime = EngineStatePtr->Clock.Elapsed;
    // Float64 RunningTime = 0;
    UInt8 FrameCount = 0;
    Float64 TargetFrameRate = 120.0;
    Float64 TargetFrameSeconds = 1.0 / TargetFrameRate;
    Float64 FrameElapsedTime = 0;

    FLDEBUG("%s", GetMemoryUsageString());

    while(EngineStatePtr->IsRunning)
        {
            if (!PlatformPollEvents())
            {
                EngineStatePtr->IsRunning = false;
            }

            if (!EngineStatePtr->IsSuspended)
            {
                ClockUpdate(&EngineStatePtr->Clock);
                Float64 CurrentTime = EngineStatePtr->Clock.Elapsed;
                Float64 DeltaTime = (CurrentTime - EngineStatePtr->PreviousTime);
                Float64 FrameStartTime = PlatformGetAbsoluteTime();

                // Update the job system.
                JobSystemUpdate();

                MetricsUpdate(FrameElapsedTime);

                if (!EngineStatePtr->Instance->Update(EngineStatePtr->Instance, (Float32)DeltaTime))
                {
                    FLFATAL("The Game's Update Function failed! shutting down application");
                    EngineStatePtr->IsRunning = false;
                    break;
                }

                // TODO: refactor packet creation
                RenderPacket Packet = {0};
                Packet.DeltaTime = DeltaTime;
                
                // Call the game's render routine.
                if (!EngineStatePtr->Instance->Render(EngineStatePtr->Instance, &Packet, (Float32)DeltaTime)) {
                    FLFATAL("Game render failed, shutting down.");
                    EngineStatePtr->IsRunning = false;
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

                EngineStatePtr->PreviousTime = CurrentTime;
            }
        }

    EngineStatePtr->IsRunning = false;

    // Shut down the game.
    EngineStatePtr->Instance->Shutdown(EngineStatePtr->Instance);

    EventUnregister(EVENT_APPLICATION_QUIT, 0, EngineOnEvent);
    EventUnregister(EVENT_RESIZED, 0, EngineOnResize);

    InputSystemShutdown(EngineStatePtr->InputState);

    FontSystemShutdown(EngineStatePtr->FontState);

    RenderViewSystemShutdown(EngineStatePtr->RendererViewState);

    GeometrySystemShutdown(EngineStatePtr->GeometryState);

    MaterialSystemShutdown(EngineStatePtr->MaterialState);

    TextureSystemShutdown(EngineStatePtr->TextureState);

    ShaderSystemShutdown(EngineStatePtr->ShaderState);

    CrystalShutdown(EngineStatePtr->CrystalState);

    ResourceSystemShutdown(EngineStatePtr->ResourceState);

    JobSystemShutdown(EngineStatePtr->JobState);

    PlatformSystemShutdown(&EngineStatePtr->PlatformState);

    EventSystemShutdown(EngineStatePtr->EventState);

    ConsoleShutdown(EngineStatePtr->ConsoleState);

    MemorySystemShutdown();

    return true;
}

Bool8 EngineOnEvent(UInt16 Code, void* Sender, void* Receiver, EventContext Context)
{
    (void)Receiver;
    (void)Sender;
    (void)Context;

    switch (Code)
    {
        case EVENT_APPLICATION_QUIT:
        {
            FLDEBUG("Event Code APP_QUIT Recieved, Shutting Down.");
            EngineStatePtr->IsRunning = false;
            return true;
        }
    }
    return false;
}

Bool8 EngineOnResize(UInt16 Code, void* Sender, void* Receiver, EventContext Context)
{
    (void)Receiver;
    (void)Sender;
    if (Code == EVENT_RESIZED)
    {
        UInt16 Width = Context.Data.UInt16[0];
        UInt16 Height = Context.Data.UInt16[1];

        if (Width != EngineStatePtr->Width || Height != EngineStatePtr->Height)
        {
            EngineStatePtr->Width = Width;
            EngineStatePtr->Height = Height;

            // FLTRACE("Window Resize: %i, %i", Width, Height);

             if (Width == 0 || Height == 0) {
                FLINFO("Window minimized, suspending application.");
                EngineStatePtr->IsSuspended = true;
                return true;
            } else {
                if (EngineStatePtr->IsSuspended) {
                    FLINFO("Window restored, resuming application.");
                    EngineStatePtr->IsSuspended = false;
                }
                EngineStatePtr->Instance->OnResize(EngineStatePtr->Instance, Width, Height);
                CrystalOnResize(Width, Height);
            }
        }
    }

    // Event purposely not handled to allow other listeners to get this.
    return false;
}