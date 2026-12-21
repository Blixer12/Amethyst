#include "Game.h"

#include <Core/Logger.h>
#include <Core/Memory.h>

#include <Core/FString.h>
#include <Core/Input.h>
#include <Core/Event.h>

#include <Math/FMath.h>

#include <Renderer/CrystalDef.inl>

Bool8 GameInitialize(Game* Instance) 
{
    FLDEBUG("GameInitialized() called!");

    GameState* State = (GameState*)Instance->State;
    
    State->WorldCamera = CameraSystemGetDefault();
    CameraPositionSet(State->WorldCamera, (Vec3){.x = 10.5f, .y = 5.0f, .z = 9.5f});

    return true;
}

Bool8 GameUpdate(Game* Instance, Float32 DeltaTime) 
{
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
    if (InputIsKeyUp(TKey) && InputWasKeyDown(TKey))
    {
        FLDEBUG("Swapping texture!");
        EventContext Context = {0};
        EventFire(EVENT_DEBUG0, Instance, Context);
    }
    // NOTE: End temporary

    GameState* State = (GameState*)Instance->State;

    static const Float32 TemporaryMoveSpeed = 50.0f;

    if (InputIsKeyDown(WKey))
    {
        CameraMoveForward(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(AKey))
    {
        CameraMoveLeft(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(SKey))
    {
        CameraMoveBackward(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(DKey))
    {
        CameraMoveRight(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(SpaceKey))
    {
        CameraMoveUp(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(XKey))
    {
        CameraMoveDown(State->WorldCamera, TemporaryMoveSpeed * DeltaTime);
    }

    if (InputIsKeyDown(QKey) || InputIsKeyDown(LeftKey))
    {
        CameraYaw(State->WorldCamera, 2.0f * DeltaTime);
    }

    if (InputIsKeyDown(EKey) || InputIsKeyDown(RightKey))
    {
        CameraYaw(State->WorldCamera, -2.0f * DeltaTime);
    }

    if (InputIsKeyDown(UpKey))
    {
        CameraPitch(State->WorldCamera, 2.0f * DeltaTime);
    }

    if (InputIsKeyDown(DownKey))
    {
        CameraPitch(State->WorldCamera, -2.0f * DeltaTime);
    }

    if (InputIsKeyUp(PKey) && InputWasKeyDown(PKey))
    {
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

    return true;
}

Bool8 GameRender(Game* Instance, Float32 DeltaTime) 
{
    (void)Instance;
    (void)DeltaTime;

    return true;
}

void GameOnResize(Game* Instance, UInt32 Width, UInt32 Height) 
{
    (void)Instance;
    (void)Width;
    (void)Height;
}