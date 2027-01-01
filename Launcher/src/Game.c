#include "Game.h"

#include <Core/Logger.h>
#include <Core/Memory.h>

#include <Core/FString.h>
#include <Core/Input.h>
#include <Core/Event.h>
#include <Core/Metrics.h>

#include <Containers/Vector.h>

#include <Math/FMath.h>
#include <Renderer/CrystalDef.inl>
#include <Renderer/CrystalFrontend.h>

// TODO: temp
#include <Core/Identifier.h>
#include <Math/Transform.h>
#include <Resources/Skybox.h>
#include <Resources/UIText.h>
#include <Resources/Mesh.h>
#include <Systems/GeometrySystem.h>
#include <Systems/MaterialSystem.h>
#include <Systems/RenderViewSystem.h>
// TODO: end temp

Bool8 ConfigureRenderViews(ApplicationConfig* Config);

Bool8 GameOnEvent(UInt16 Code, void* Sender, void* Receiver, EventContext Context) {
    (void)Sender;
    Game* Instance = (Game*)Receiver;
    GameState* State = (GameState*)Instance->State;

    switch (Code) {
        case EVENT_OBJECT_HOVER_ID_CHANGED: {
            State->HoveredObjectID = Context.Data.UInt32[0];
            return true;
        }
    }

    return false;
}

Bool8 GameOnDebugEvent(UInt16 Code, void* Sender, void* Receiver, EventContext Data) {
    (void)Sender;
    Game* Instance = (Game*)Receiver;
    GameState* State = (GameState*)Instance->State;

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
        return true;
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

Bool8 GameOnKey(UInt16 Code, void* Sender, void* Receiver, EventContext Context) {
    (void)Receiver;
    if (Code == EVENT_KEY_PRESSED) {
        UInt16 KeyCode = Context.Data.UInt16[0];
        if (KeyCode == EscapeKey) {
            // NOTE: Technically firing an event to itself, but there may be other listeners.
            EventContext Data = {0};
            EventFire(EVENT_APPLICATION_QUIT, 0, Data);

            // Block anything else from processing this.
            return true;
        } else if (KeyCode == AKey) {
            // Example on checking for a key
            // FLDEBUG("Explicit - A key pressed!");
        } else {
            // FLDEBUG("'%s' key pressed in window.", InputKeycodeString(KeyCode));
        }
    } else if (Code == EVENT_KEY_RELEASED) {
        UInt16 KeyCode = Context.Data.UInt16[0];
        if (KeyCode == BKey) {
            // Example on checking for a key
            // FLDEBUG("Explicit - B key released!");
        } else {
            // FLDEBUG("'%s' key released in window.", InputKeycodeString(KeyCode));
        }
    }
    return false;
}

Bool8 GameBoot(struct Game *Instance) {
    FLINFO("Booting Launcher");

    // Setup the frame allocator.
    LinearAllocatorCreate(MEBIBYTES(64), 0, &Instance->FrameAllocator);

    ApplicationConfig* Config = &Instance->AppConfig;

    // Configure fonts.
    Config->FontConfig.AutoRelease = false;
    Config->FontConfig.DefaultBitmapFontCount = 1;

    BitmapFontConfig BmpFontConfig = {0};
    // Inter48px NotoSans48px
    BmpFontConfig.Name = "Inter 48px";
    BmpFontConfig.ResourceName = "Inter48px";
    BmpFontConfig.Size = 8;
    Config->FontConfig.BitmapFontConfigs = FMAllocate(sizeof(BitmapFontConfig) * 1, MEMORY_TAG_ARRAY);
    Config->FontConfig.BitmapFontConfigs[0] = BmpFontConfig;

    SystemFontConfig SysFontConfig = {0};
    SysFontConfig.DefaultSize = 16;
    SysFontConfig.Name = "Noto Sans";
    SysFontConfig.ResourceName = "NotoSansCJK";

    Config->FontConfig.DefaultSystemFontCount = 1;
    Config->FontConfig.SystemFontConfigs = FMAllocate(sizeof(SystemFontConfig) * 1, MEMORY_TAG_ARRAY);
    Config->FontConfig.SystemFontConfigs[0] = SysFontConfig;

    Config->FontConfig.MaxBitmapFontCount = 101;
    Config->FontConfig.MaxSystemFontCount = 101;

    // Configure render views. TODO: read from file?
    if (!ConfigureRenderViews(Config)) {
        FLERROR("Failed to configure renderer views. Aborting application.");
        return false;
    }

    return true;
}

Bool8 GameInitialize(Game* Instance) {
    FLDEBUG("GameInitialized() called!");

    GameState* State = (GameState*)Instance->State;

    // TODO: temp load/prepare stuff

    State->ModelsLoaded = false;

    // Create test ui text objects
    if (!UITextCreate(UI_TEXT_TYPE_BITMAP, "Inter 48px", 8, "Some test text 123,\n\tyo!", &State->TestText)) {
        FLERROR("Failed to load basic UI bitmap text.");
        return false;
    }
    // Move debug text to bottom of screen
    UITextSetPosition(&State->TestText, Vec3Create(20, State->Height - 164, 0));

    if (!UITextCreate(UI_TEXT_TYPE_SYSTEM, "Noto Sans CJK JP", 64, "Hello!\nこんにちは、", &State->TestSysText)) {
        FLERROR("Failed to load basic UI system text.");
        return false;
    }
    UITextSetPosition(&State->TestSysText, Vec3Create(20, 84, 0));

    // Skybox
    if (!SkyboxCreate("BlueSky", &State->Skybox)) {
        FLERROR("Failed to create skybox, aborting game.");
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
    CubeMesh->UniqueID = IdentifierAcquireNewID(CubeMesh);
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
    CubeMesh2->UniqueID = IdentifierAcquireNewID(CubeMesh2);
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
    CubeMesh3->UniqueID = IdentifierAcquireNewID(CubeMesh3);
    // Clean up the allocations for the geometry config.
    GeometrySystemConfigDispose(&GConfig);

    State->CarMesh = &State->Meshes[MeshCount];
    State->CarMesh->UniqueID = IdentifierAcquireNewID(State->CarMesh);
    State->CarMesh->Transform = TransformFromPosition((Vec3){.x = 15.0f, .y = 0.0f, .z = 1.0f});
    MeshCount++;

    State->SponzaMesh = &State->Meshes[MeshCount];
    State->SponzaMesh->UniqueID = IdentifierAcquireNewID(State->SponzaMesh);
    State->SponzaMesh->Transform = TransformFromPositionRotationScale((Vec3){.x = 15.0f, .y = 0.0f, .z = 1.0f}, QuaternionIdentity(), (Vec3){.x = 0.05f, .y = 0.05f, .z = 0.05f});
    MeshCount++;

    GeometryConfig UIConfig = {0};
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

    // Get UI Geometry from config
    State->UIMeshes[0].UniqueID = IdentifierAcquireNewID(&State->UIMeshes[0]);
    State->UIMeshes[0].GeometryCount = 1;
    State->UIMeshes[0].Geometries = FMAllocate(sizeof(Geometry*), MEMORY_TAG_ARRAY);
    State->UIMeshes[0].Geometries[0] = GeometrySystemAcquireFromConfig(UIConfig, true);
    State->UIMeshes[0].Transform = TransformCreate();
    State->UIMeshes[0].Generation = 0;

    // State->TestGeometry = GeometrySystemGetDefault();
    // TODO: end temp

    State->WorldCamera = CameraSystemGetDefault();
    CameraPositionSet(State->WorldCamera, (Vec3){.x = 10.5f, .y = 5.0f, .z = 9.5f});

    // TODO: temp
    EventRegister(EVENT_DEBUG0, Instance, GameOnDebugEvent);
    EventRegister(EVENT_DEBUG1, Instance, GameOnDebugEvent);
    EventRegister(EVENT_OBJECT_HOVER_ID_CHANGED, Instance, GameOnEvent);
    // TODO: end temp

    EventRegister(EVENT_KEY_PRESSED, Instance, GameOnKey);
    EventRegister(EVENT_KEY_RELEASED, Instance, GameOnKey);

    FMZeroMemory(&Instance->FrameData, sizeof(GameFrameData));

    return true;
}

void GameShutdown(Game* Instance) {
    GameState* State = (GameState*)Instance->State;

    // TODO: Temp
    SkyboxDestroy(&State->Skybox);

    // Destroy ui texts
    UITextDestroy(&State->TestText);
    UITextDestroy(&State->TestSysText);

    EventUnregister(EVENT_DEBUG0, Instance, GameOnDebugEvent);
    EventUnregister(EVENT_DEBUG1, Instance, GameOnDebugEvent);
    EventUnregister(EVENT_OBJECT_HOVER_ID_CHANGED, Instance, GameOnEvent);
    // TODO: end temp

    EventUnregister(EVENT_KEY_PRESSED, Instance, GameOnKey);
    EventUnregister(EVENT_KEY_RELEASED, Instance, GameOnKey);
}

static Float32 WrapDegrees180(Float32 Degrees) {
    Float32 Wrapped = Fmod(Degrees + 180.0f, 360.0f);
    if (Wrapped < 0.0f) {
        Wrapped += 360.0f;
    }
    return Wrapped - 180.0f;
}

Bool8 GameUpdate(Game* Instance, Float32 DeltaTime) {
    // Ensure this is cleaned up to avoid leaking memory.
    // TODO: Need a version of this that uses the frame allocator.
    if (Instance->FrameData.WorldGeometries) {
        VectorDestroy(Instance->FrameData.WorldGeometries);
        Instance->FrameData.WorldGeometries = 0;
    }

    // Reset the frame allocator
    LinearAllocatorFreeAll(&Instance->FrameAllocator);

    // Clear frame data
    FMZeroMemory(&Instance->FrameData, sizeof(GameFrameData));

    static UInt64 AllocationCount = 0;
    UInt64 PreviousAllocationCount = AllocationCount;
    AllocationCount = GetMemoryAllocationCount();
    if (InputIsKeyUp('M') && InputWasKeyDown('M')) {
        char* Usage = GetMemoryUsageString();
        FLDEBUG(Usage);
        StringFree(Usage);
        FLDEBUG("Allocations: %llu (%llu this frame)", AllocationCount, AllocationCount - PreviousAllocationCount);
    }

    // NOTE: Temporary
    if (InputIsKeyUp(TKey) && InputWasKeyDown(TKey)) {
        FLDEBUG("Swapping texture!");
        EventContext Context = {0};
        EventFire(EVENT_DEBUG0, Instance, Context);
    }
    // NOTE: End temporary

    GameState* State = (GameState*)Instance->State;

    static const Float32 TemporaryMoveSpeed = 50.0f;

    if (InputIsKeyDown(WKey)) {
        CameraMoveForward(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(AKey)) {
        CameraMoveLeft(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(SKey)) {
        CameraMoveBackward(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(DKey)) {
        CameraMoveRight(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(SpaceKey)) {
        CameraMoveUp(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(XKey)) {
        CameraMoveDown(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(QKey) || InputIsKeyDown(LeftKey)) {
        CameraYaw(State->WorldCamera, 2.0f * DeltaTime);
    }

    if (InputIsKeyDown(EKey) || InputIsKeyDown(RightKey)) {
        CameraYaw(State->WorldCamera, -2.0f * DeltaTime);
    }

    if (InputIsKeyDown(UpKey)) {
        CameraPitch(State->WorldCamera, 2.0f * DeltaTime);
    }

    if (InputIsKeyDown(DownKey)) {
        CameraPitch(State->WorldCamera, -2.0f * DeltaTime);
    }

    if (InputIsKeyUp(PKey) && InputWasKeyDown(PKey)) {
        FLDEBUG(
            "Position:[%.2f, %.2f, %.2f]",
            State->WorldCamera->Position.x,
            State->WorldCamera->Position.y,
            State->WorldCamera->Position.z);
    }

    // RENDERER DEBUG FUNCTIONS
    if (InputIsKeyUp('1') && InputWasKeyDown('1')) {
        EventContext Data = {0};
        Data.Data.Int32[0] = RENDERER_VIEW_MODE_LIGHTING;
        EventFire(EVENT_SET_RENDER_MODE, Instance, Data);
    }

    if (InputIsKeyUp('2') && InputWasKeyDown('2')) {
        EventContext Data = {0};
        Data.Data.Int32[0] = RENDERER_VIEW_MODE_NORMALS;
        EventFire(EVENT_SET_RENDER_MODE, Instance, Data);
    }

    if (InputIsKeyUp('0') && InputWasKeyDown('0')) {
        EventContext Data = {0};
        Data.Data.Int32[0] = RENDERER_VIEW_MODE_DEFAULT;
        EventFire(EVENT_SET_RENDER_MODE, Instance, Data);
    }

    // TODO: temp
    // Bind a key to load up some data.
    if (InputIsKeyUp('L') && InputWasKeyDown('L')) {
        EventContext Data = {0};
        EventFire(EVENT_DEBUG1, Instance, Data);
    }
    // TODO: end temp

    // Perform a small rotation on the first mesh.
    Quaternion Rotation = QuaternionFromAxisAngle((Vec3){.x = 0, .y = 1, .z = 0}, 0.5f * DeltaTime, false);
    TransformRotate(&State->Meshes[0].Transform, Rotation);

    // Perform a similar rotation on the second mesh, if it exists.
    TransformRotate(&State->Meshes[1].Transform, Rotation);

    // Perform a similar rotation on the third mesh, if it exists.
    TransformRotate(&State->Meshes[2].Transform, Rotation);

    // Update the bitmap text with camera position. NOTE: just using the default camera for now.
    Camera* WorldCamera = CameraSystemGetDefault();
    Vec3 Position = CameraPositionGet(WorldCamera);
    Vec3 EulerRotation = CameraRotationEulerGet(WorldCamera);

    // Also tack on current mouse state.
    Bool8 LeftDown = InputIsMouseButtonDown(MouseButtonLeft);
    Bool8 RightDown = InputIsMouseButtonDown(MouseButtonRight);
    Int32 MouseX, MouseY;
    InputGetMousePosition(&MouseX, &MouseY);

    // Convert to NDC
    Float32 MouseXNDC = RangeConvertF32((Float32)MouseX, 0.0f, (Float32)State->Width, -1.0f, 1.0f);
    Float32 MouseYNDC = RangeConvertF32((Float32)MouseY, 0.0f, (Float32)State->Height, -1.0f, 1.0f);

    Float64 FPS, FrameTime;
    MetricsFrame(&FPS, &FrameTime);

    // Update the frustum
    Vec3 Forward = CameraForward(State->WorldCamera);
    Vec3 Right = CameraRight(State->WorldCamera);
    Vec3 Up = CameraUp(State->WorldCamera);
    // TODO: get camera fov, aspect, etc.
    State->CameraFrustum = FrustumCreate(&State->WorldCamera->Position, &Forward, &Right, &Up, (Float32)State->Width / State->Height, DegreesToRadians(70.0f), 0.001f, 1000.0f);

    // NOTE: starting at a reasonable default to avoid too many reallocs.
    Instance->FrameData.WorldGeometries = VectorReserve(GeometryRenderData, 512);
    UInt32 DrawCount = 0;
    for (UInt32 i = 0; i < 10; i++) {
        Mesh* MeshPtr = &State->Meshes[i];
        if (MeshPtr->Generation != InvalidIDUInt8) {
            Mat4 Model = TransformGetWorld(&MeshPtr->Transform);

            for (UInt32 j = 0; j < MeshPtr->GeometryCount; ++j) {
                Geometry* GeometryPtr = MeshPtr->Geometries[j];

                // // Bounding sphere calculation.
                // {
                //     // Translate/scale the extents.
                //     Vec3 ExtentsMin = Vec3MulMat4(GeometryPtr->Extents.Min, Model);
                //     Vec3 ExtentsMax = Vec3MulMat4(GeometryPtr->Extents.Max, Model);

                //     Float32 Min = FMIN(FMIN(ExtentsMin.x, ExtentsMin.y), ExtentsMin.z);
                //     Float32 Max = FMAX(FMAX(ExtentsMax.x, ExtentsMax.y), ExtentsMax.z);
                //     Float32 Difference = Fabs(Max - Min);
                //     Float32 Radius = Difference * 0.5f;

                //     // Translate/scale the center.
                //     Vec3 Center = Vec3MulMat4(GeometryPtr->Center, Model);

                //     if (FrustumIntersectsSphere(&State->CameraFrustum, &Center, Radius)) {
                //         // Add it to the list to be rendered.
                //         GeometryRenderData Data = {0};
                //         Data.Model = Model;
                //         Data.Geometry = GeometryPtr;
                //         Data.UniqueID = MeshPtr->UniqueID;
                //         VectorAppend(Instance->FrameData.WorldGeometries, Data);

                //         DrawCount++;
                //     }
                // }

                // AABB calculation
                {
                    // Translate/scale the extents.
                    // vec3 extents_min = vec3_mul_mat4(g->extents.min, model);
                    Vec3 ExtentsMax = Vec3MulMat4(GeometryPtr->Extents.Max, Model);

                    // Translate/scale the center.
                    Vec3 Center = Vec3MulMat4(GeometryPtr->Center, Model);
                    Vec3 HalfExtents = {
                        .x = Fabs(ExtentsMax.x - Center.x),
                        .y = Fabs(ExtentsMax.y - Center.y),
                        .z = Fabs(ExtentsMax.z - Center.z),
                    };

                    if (FrustumIntersectsAABB(&State->CameraFrustum, &Center, &HalfExtents)) {
                        // Add it to the list to be rendered.
                        GeometryRenderData Data = {0};
                        Data.Model = Model;
                        Data.Geometry = GeometryPtr;
                        Data.UniqueID = MeshPtr->UniqueID;
                        VectorAppend(Instance->FrameData.WorldGeometries, Data);

                        DrawCount++;
                    }
                }
            }
        }
    }

    char TextBuffer[256];
    StringFormat(
        TextBuffer,
        "\
FPS: %5.1f(%4.1fms) Position: [%7.3f %7.3f %7.3f] Rotation: [%7.3f, %7.3f, %7.3f]\n\
Mouse: (%-5d, %-5d) L=%s R=%s NDC: (%.6f, %.6f)\n\
Drawn: %-5u Hovered: %s%u",
        FPS,
        FrameTime,
        Position.x, Position.y, Position.z,
        WrapDegrees180(RadiansToDegrees(EulerRotation.x)), WrapDegrees180(RadiansToDegrees(EulerRotation.y)), WrapDegrees180(RadiansToDegrees(EulerRotation.z)),
        MouseX, MouseY,
        LeftDown ? "Y" : "N",
        RightDown ? "Y" : "N",
        MouseXNDC,
        MouseYNDC,
        DrawCount,
        State->HoveredObjectID == InvalidID ? "None" : "",
        State->HoveredObjectID == InvalidID ? 0 : State->HoveredObjectID);
    UITextSetText(&State->TestText, TextBuffer);

    return true;
}

Bool8 GameRender(Game* Instance, struct RenderPacket* Packet, Float32 DeltaTime) {
    (void)DeltaTime;
    GameState* State = (GameState*)Instance->State;

    // TODO: temp

    // TODO: Read from frame config.
    Packet->ViewCount = 4;
    Packet->Views = LinearAllocatorAllocate(&Instance->FrameAllocator, sizeof(RenderViewPacket) * Packet->ViewCount);
    FMZeroMemory(Packet->Views, sizeof(RenderViewPacket) * Packet->ViewCount);
    
    // Skybox
    SkyboxPacketData* SkyboxData = LinearAllocatorAllocate(&Instance->FrameAllocator, sizeof(SkyboxPacketData));
    FMZeroMemory(SkyboxData, sizeof(SkyboxPacketData));
    SkyboxData->Skybox = &State->Skybox;
    if (!RenderViewSystemBuildPacket(RenderViewSystemGet("Skybox"), &Instance->FrameAllocator, SkyboxData, &Packet->Views[0])) {
        FLERROR("Failed to build packet for view 'Skybox'.");
        return false;
    }
    
    // World
    // TODO: performs a lookup on every frame.
    if (!RenderViewSystemBuildPacket(RenderViewSystemGet("World"), &Instance->FrameAllocator, Instance->FrameData.WorldGeometries, &Packet->Views[1])) {
        FLERROR("Failed to build packet for view 'World'.");
        return false;
    }
    
    // UI
    UIPacketData* UIPacket = LinearAllocatorAllocate(&Instance->FrameAllocator, sizeof(UIPacketData));
    FMZeroMemory(UIPacket, sizeof(UIPacketData));
    
    UInt32 UIMeshCount = 0;
    const UInt32 MaxUIMeshes = 10;
    Mesh** UIMeshes = LinearAllocatorAllocate(&Instance->FrameAllocator, sizeof(Mesh*) * MaxUIMeshes);
    
    // TODO: flexible size array
    for (UInt32 i = 0; i < MaxUIMeshes; ++i) {
        if (State->UIMeshes[i].Generation != InvalidIDUInt8) {
            UIMeshes[UIMeshCount] = &State->UIMeshes[i];
            UIMeshCount++;
        }
    }
    
    UIPacket->MeshData.MeshCount = UIMeshCount;
    UIPacket->MeshData.Meshes = UIMeshes;
    UIPacket->TextCount = 2;
    UIText** Texts = LinearAllocatorAllocate(&Instance->FrameAllocator, sizeof(UIText*) * UIPacket->TextCount);
    Texts[0] = &State->TestText;
    Texts[1] = &State->TestSysText;
    UIPacket->Texts = Texts;
    if (!RenderViewSystemBuildPacket(RenderViewSystemGet("UI"), &Instance->FrameAllocator, UIPacket, &Packet->Views[2])) {
        FLERROR("Failed to build packet for view 'UI'.");
        return false;
    }
    
    // Pick uses both world and ui packet data.
    PickPacketData* PickPacket = LinearAllocatorAllocate(&Instance->FrameAllocator, sizeof(PickPacketData));
    FMZeroMemory(PickPacket, sizeof(PickPacketData));
    PickPacket->UIMeshData = UIPacket->MeshData;
    PickPacket->WorldGeometryData = Instance->FrameData.WorldGeometries;
    PickPacket->Texts = UIPacket->Texts;
    PickPacket->TextCount = UIPacket->TextCount;
    
    if (!RenderViewSystemBuildPacket(RenderViewSystemGet("Pick"), &Instance->FrameAllocator, PickPacket, &Packet->Views[3])) {
        FLERROR("Failed to build packet for view 'Pick'.");
        return false;
    }

    // TODO: end temp/Move

    return true;
}

void GameOnResize(Game* Instance, UInt32 Width, UInt32 Height) {
    GameState* State = (GameState*)Instance->State;

    State->Width = Width;
    State->Height = Height;

    // TODO: temp
    // Move debug text to new bottom of screen.
    UITextSetPosition(&State->TestText, Vec3Create(20, State->Height - 164, 0));
    // TODO: end temp
}

Bool8 ConfigureRenderViews(ApplicationConfig* Config) {
    Config->RenderViews = VectorCreate(RenderViewConfig);

    UInt32 WindowAttachmentCount = CrystalWindowAttachmentCountGet();

    // Skybox view
    RenderViewConfig SkyboxViewConfig = {0};
    SkyboxViewConfig.Type = RENDERER_VIEW_KNOWN_TYPE_SKYBOX;
    SkyboxViewConfig.Width = 0;
    SkyboxViewConfig.Height = 0;
    SkyboxViewConfig.Name = "Skybox";
    SkyboxViewConfig.ViewMatrixSource = RENDER_VIEW_VIEW_MATRIX_SOURCE_SCENE_CAMERA;

    // Renderpass config.
    SkyboxViewConfig.Renderpasses = VectorCreate(RenderpassConfig);
    RenderpassConfig SkyboxRenderpass = {0};
    SkyboxRenderpass.Name = "Renderpass.Builtin.Skybox";
    SkyboxRenderpass.RenderArea = (Vec4){.x = 0, .y = 0, .z = (Float32)Config->StartWidth, .w = (Float32)Config->StartHeight};
    SkyboxRenderpass.ClearColor = (Vec4){.r = 0.0f, .g = 0.0f, .b = 0.2f, .a = 1.0f};
    SkyboxRenderpass.ClearFlags = RENDERPASS_CLEAR_COLOR_BUFFER_FLAG;
    SkyboxRenderpass.Depth = 1.0f;
    SkyboxRenderpass.Stencil = 0;
    SkyboxRenderpass.Target.Attachments = VectorCreate(RenderTargetAttachmentConfig);

    // Color attachment.
    RenderTargetAttachmentConfig SkyboxTargetColor = {0};
    SkyboxTargetColor.Type = RENDER_TARGET_ATTACHMENT_TYPE_COLOR;
    SkyboxTargetColor.Source = RENDER_TARGET_ATTACHMENT_SOURCE_DEFAULT;
    SkyboxTargetColor.LoadOperation = RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_DONT_CARE;
    SkyboxTargetColor.StoreOperation = RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE;
    SkyboxTargetColor.PresentAfter = false;
    VectorAppend(SkyboxRenderpass.Target.Attachments, SkyboxTargetColor);

    SkyboxRenderpass.Target.AttachmentCount = VectorSize(SkyboxRenderpass.Target.Attachments);
    SkyboxRenderpass.RenderTargetCount = WindowAttachmentCount;

    VectorAppend(SkyboxViewConfig.Renderpasses, SkyboxRenderpass);
    SkyboxViewConfig.RenderpassCount = VectorSize(SkyboxViewConfig.Renderpasses);

    VectorAppend(Config->RenderViews, SkyboxViewConfig);

    // World view
    RenderViewConfig WorldViewConfig = {0};
    WorldViewConfig.Type = RENDERER_VIEW_KNOWN_TYPE_WORLD;
    WorldViewConfig.Width = 0;
    WorldViewConfig.Height = 0;
    WorldViewConfig.Name = "World";
    WorldViewConfig.ViewMatrixSource = RENDER_VIEW_VIEW_MATRIX_SOURCE_SCENE_CAMERA;

    // Renderpass config.
    WorldViewConfig.Renderpasses = VectorCreate(RenderpassConfig);
    RenderpassConfig WorldRenderpass = {0};
    WorldRenderpass.Name = "Renderpass.Builtin.World";
    WorldRenderpass.RenderArea = (Vec4){.x = 0, .y = 0, .z = (Float32)Config->StartWidth, .w = (Float32)Config->StartHeight};
    WorldRenderpass.ClearColor = (Vec4){.r = 0.0f, .g = 0.0f, .b = 0.2f, .a = 1.0f};
    WorldRenderpass.ClearFlags = RENDERPASS_CLEAR_DEPTH_BUFFER_FLAG | RENDERPASS_CLEAR_STENCIL_BUFFER_FLAG;
    WorldRenderpass.Depth = 1.0f;
    WorldRenderpass.Stencil = 0;
    WorldRenderpass.Target.Attachments = VectorCreate(RenderTargetAttachmentConfig);

    // Color attachment.
    RenderTargetAttachmentConfig WorldTargetColor = {0};
    WorldTargetColor.Type = RENDER_TARGET_ATTACHMENT_TYPE_COLOR;
    WorldTargetColor.Source = RENDER_TARGET_ATTACHMENT_SOURCE_DEFAULT;
    WorldTargetColor.LoadOperation = RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_LOAD;
    WorldTargetColor.StoreOperation = RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE;
    WorldTargetColor.PresentAfter = false;
    VectorAppend(WorldRenderpass.Target.Attachments, WorldTargetColor);

    // Depth attachment.
    RenderTargetAttachmentConfig WorldTargetDepth = {0};
    WorldTargetDepth.Type = RENDER_TARGET_ATTACHMENT_TYPE_DEPTH;
    WorldTargetDepth.Source = RENDER_TARGET_ATTACHMENT_SOURCE_DEFAULT;
    WorldTargetDepth.LoadOperation = RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_DONT_CARE;
    WorldTargetDepth.StoreOperation = RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE;
    WorldTargetDepth.PresentAfter = false;
    VectorAppend(WorldRenderpass.Target.Attachments, WorldTargetDepth);

    WorldRenderpass.Target.AttachmentCount = VectorSize(WorldRenderpass.Target.Attachments);
    WorldRenderpass.RenderTargetCount = WindowAttachmentCount;

    VectorAppend(WorldViewConfig.Renderpasses, WorldRenderpass);
    WorldViewConfig.RenderpassCount = VectorSize(WorldViewConfig.Renderpasses);

    VectorAppend(Config->RenderViews, WorldViewConfig);

    // UI view
    RenderViewConfig UIViewConfig = {0};
    UIViewConfig.Type = RENDERER_VIEW_KNOWN_TYPE_UI;
    UIViewConfig.Width = 0;
    UIViewConfig.Height = 0;
    UIViewConfig.Name = "UI";
    UIViewConfig.ViewMatrixSource = RENDER_VIEW_VIEW_MATRIX_SOURCE_SCENE_CAMERA;

    // Renderpass config.
    UIViewConfig.Renderpasses = VectorCreate(RenderpassConfig);
    RenderpassConfig UIRenderpass = {0};
    UIRenderpass.Name = "Renderpass.Builtin.UI";
    UIRenderpass.RenderArea = (Vec4){.x = 0, .y = 0, .z = (Float32)Config->StartWidth, .w = (Float32)Config->StartHeight};
    UIRenderpass.ClearColor = (Vec4){.r = 0.0f, .g = 0.0f, .b = 0.2f, .a = 1.0f};
    UIRenderpass.ClearFlags = RENDERPASS_CLEAR_NONE_FLAG;
    UIRenderpass.Depth = 1.0f;
    UIRenderpass.Stencil = 0;
    UIRenderpass.Target.Attachments = VectorCreate(RenderTargetAttachmentConfig);

    // Color attachment.
    RenderTargetAttachmentConfig UITargetColor = {0};
    UITargetColor.Type = RENDER_TARGET_ATTACHMENT_TYPE_COLOR;
    UITargetColor.Source = RENDER_TARGET_ATTACHMENT_SOURCE_DEFAULT;
    UITargetColor.LoadOperation = RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_LOAD;
    UITargetColor.StoreOperation = RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE;
    UITargetColor.PresentAfter = true;
    VectorAppend(UIRenderpass.Target.Attachments, UITargetColor);

    UIRenderpass.Target.AttachmentCount = VectorSize(UIRenderpass.Target.Attachments);
    UIRenderpass.RenderTargetCount = WindowAttachmentCount;

    VectorAppend(UIViewConfig.Renderpasses, UIRenderpass);
    UIViewConfig.RenderpassCount = VectorSize(UIViewConfig.Renderpasses);

    VectorAppend(Config->RenderViews, UIViewConfig);

    // Pick view
    RenderViewConfig PickViewConfig = {0};
    PickViewConfig.Type = RENDERER_VIEW_KNOWN_TYPE_PICK;
    PickViewConfig.Width = 0;
    PickViewConfig.Height = 0;
    PickViewConfig.Name = "Pick";
    PickViewConfig.ViewMatrixSource = RENDER_VIEW_VIEW_MATRIX_SOURCE_SCENE_CAMERA;

    // Renderpass config.
    PickViewConfig.Renderpasses = VectorCreate(RenderpassConfig);

    // World pick pass.
    RenderpassConfig WorldPickPass = {0};
    WorldPickPass.Name = "Renderpass.Builtin.WorldPick";
    WorldPickPass.RenderArea = (Vec4){.x = 0, .y = 0, .z = (Float32)Config->StartWidth, .w = (Float32)Config->StartHeight};
    WorldPickPass.ClearColor = (Vec4){.r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f}; // HACK: clearing to white for better visibility
    // TODO: Clear to black, as 0 is invalid id.
    WorldPickPass.ClearFlags = RENDERPASS_CLEAR_COLOR_BUFFER_FLAG | RENDERPASS_CLEAR_DEPTH_BUFFER_FLAG;
    WorldPickPass.Depth = 1.0f;
    WorldPickPass.Stencil = 0;
    WorldPickPass.Target.Attachments = VectorCreate(RenderTargetAttachmentConfig);

    // Color attachment.
    RenderTargetAttachmentConfig WorldPickColor = {0};
    WorldPickColor.Type = RENDER_TARGET_ATTACHMENT_TYPE_COLOR;
    WorldPickColor.Source = RENDER_TARGET_ATTACHMENT_SOURCE_VIEW; // Obtain the attachment from the view.
    WorldPickColor.LoadOperation = RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_DONT_CARE;
    WorldPickColor.StoreOperation = RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE;
    WorldPickColor.PresentAfter = false;
    VectorAppend(WorldPickPass.Target.Attachments, WorldPickColor);

    // Depth attachment.
    RenderTargetAttachmentConfig WorldPickDepth = {0};
    WorldPickDepth.Type = RENDER_TARGET_ATTACHMENT_TYPE_DEPTH;
    WorldPickDepth.Source = RENDER_TARGET_ATTACHMENT_SOURCE_VIEW; // Obtain the attachment from the view.
    WorldPickDepth.LoadOperation = RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_DONT_CARE;
    WorldPickDepth.StoreOperation = RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE;
    WorldPickDepth.PresentAfter = false;
    VectorAppend(WorldPickPass.Target.Attachments, WorldPickDepth);

    WorldPickPass.Target.AttachmentCount = VectorSize(WorldPickPass.Target.Attachments);
    WorldPickPass.RenderTargetCount = 1; // Not triple-buffering this.
    VectorAppend(PickViewConfig.Renderpasses, WorldPickPass);

    // UI pick pass.
    RenderpassConfig UIPickPass = {0};
    UIPickPass.Name = "Renderpass.Builtin.UIPick";
    UIPickPass.RenderArea = (Vec4){.x = 0, .y = 0, .z = (Float32)Config->StartWidth, .w = (Float32)Config->StartHeight};
    UIPickPass.ClearColor = (Vec4){.r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f};
    UIPickPass.ClearFlags = RENDERPASS_CLEAR_NONE_FLAG;
    UIPickPass.Depth = 1.0f;
    UIPickPass.Stencil = 0;
    UIPickPass.Target.Attachments = VectorCreate(RenderTargetAttachmentConfig);

    // Color attachment.
    RenderTargetAttachmentConfig UIPickColor = {0};
    UIPickColor.Type = RENDER_TARGET_ATTACHMENT_TYPE_COLOR;
    // Obtain the attachment from the view.
    UIPickColor.Source = RENDER_TARGET_ATTACHMENT_SOURCE_VIEW;
    UIPickColor.LoadOperation = RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_LOAD;
    // Need to store it so it can be sampled afterward.
    UIPickColor.StoreOperation = RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE;
    UIPickColor.PresentAfter = false;
    VectorAppend(UIPickPass.Target.Attachments, UIPickColor);

    UIPickPass.Target.AttachmentCount = VectorSize(UIPickPass.Target.Attachments);
    UIPickPass.RenderTargetCount = 1; // Not triple-buffering this.
    VectorAppend(PickViewConfig.Renderpasses, UIPickPass);

    PickViewConfig.RenderpassCount = VectorSize(PickViewConfig.Renderpasses);

    VectorAppend(Config->RenderViews, PickViewConfig);

    return true;
}