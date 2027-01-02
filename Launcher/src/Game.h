#pragma once

#include <Defines.h>
#include <GameInstance.h>
#include <Math/MathDef.h>
#include <Systems/CameraSystem.h>

// TODO: temp
#include <Resources/Skybox.h>
#include <Resources/UIText.h>
#include <Core/Clock.h>
#include <Core/Keymap.h>

typedef struct GameState {
    Float32 DeltaTime;

    Camera* WorldCamera;
    Frustum CameraFrustum;

    Clock UpdateClock;
    Clock RenderClock;
    Float64 LastUpdateElapsed;

    UInt16 Width, Height;

    // TODO: temp
    Skybox Skybox;

    Mesh Meshes[10];
    Mesh* CarMesh;
    Mesh* SponzaMesh;
    Bool8 ModelsLoaded;

    Mesh UIMeshes[10];
    UIText TestText;
    UIText TestSysText;

    // The unique identifier of the currently hovered-over object.
    UInt32 HoveredObjectID;

    Keymap ConsoleKeymap;

    UInt64 AllocationCount;
    UInt64 PreviousAllocationCount;
    // TODO: end temp
} GameState;

struct RenderPacket;

Bool8 GameBoot(struct Game* Instance);

Bool8 GameInitialize(Game* Instance);

Bool8 GameUpdate(Game* Instance, Float32 DeltaTime);

Bool8 GameRender(Game* Instance, struct RenderPacket* Packet, Float32 DeltaTime);

void GameOnResize(Game* Instance, UInt32 Width, UInt32 Height);

void GameShutdown(Game* Instance);