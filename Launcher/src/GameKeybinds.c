#include "GameKeybinds.h"

#include <Core/Event.h>
#include <Core/Logger.h>
#include <Core/Memory.h>
#include <Core/FString.h>
#include <Renderer/CrystalFrontend.h>
#include "DebugConsole.h"

void GameOnEscapeCallback(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    FLDEBUG("GameOnEscapeCallback");
    EventFire(EVENT_APPLICATION_QUIT, 0, (EventContext){0});
}

void GameOnYaw(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;

    Float32 TurnRate = 2.0f;
    Float32 Factor = 0.0f;
    if (Key == QKey || Key == LeftKey) {
        Factor = TurnRate;
    } else if (Key == EKey || Key == RightKey) {
        Factor = -TurnRate;
    }
    CameraYaw(State->WorldCamera, Factor * State->DeltaTime);
}

void GameOnPitch(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;

    Float32 TurnRate = 2.0f;
    Float32 Factor = 0.0f;
    if (Key == UpKey) {
        Factor = TurnRate;
    } else if (Key == DownKey) {
        Factor = -TurnRate;
    }
    CameraPitch(State->WorldCamera, Factor * State->DeltaTime);
}

void GameOnMoveForward(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;
    static const Float32 TemporaryMoveSpeed = 50.0f;
    CameraMoveForward(State->WorldCamera, TemporaryMoveSpeed * State->DeltaTime);
}

void GameOnMoveBackward(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;
    static const Float32 TemporaryMoveSpeed = 50.0f;
    CameraMoveBackward(State->WorldCamera, TemporaryMoveSpeed * State->DeltaTime);
}

void GameOnMoveLeft(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;
    static const Float32 TemporaryMoveSpeed = 50.0f;
    CameraMoveLeft(State->WorldCamera, TemporaryMoveSpeed * State->DeltaTime);
}

void GameOnMoveRight(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;
    static const Float32 TemporaryMoveSpeed = 50.0f;
    CameraMoveRight(State->WorldCamera, TemporaryMoveSpeed * State->DeltaTime);
}

void GameOnMoveUp(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;
    static const Float32 TemporaryMoveSpeed = 50.0f;
    CameraMoveUp(State->WorldCamera, TemporaryMoveSpeed * State->DeltaTime);
}

void GameOnMoveDown(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;
    static const Float32 TemporaryMoveSpeed = 50.0f;
    CameraMoveDown(State->WorldCamera, TemporaryMoveSpeed * State->DeltaTime);
}

void GameOnConsoleChangeVisibility(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;

    Bool8 ConsoleVisible = DebugConsoleVisible();
    ConsoleVisible = !ConsoleVisible;

    DebugConsoleVisibleSet(ConsoleVisible);
    if (ConsoleVisible) {
        InputKeymapAppend(&State->ConsoleKeymap);
    } else {
        InputKeymapRemove();
    }
}

void GameOnSetRenderModeDefault(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    EventContext Data = {0};
    Data.Data.Int32[0] = RENDERER_VIEW_MODE_DEFAULT;
    EventFire(EVENT_SET_RENDER_MODE, (Application*)UserData, Data);
}

void GameOnSetRenderModeLighting(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    EventContext Data = {0};
    Data.Data.Int32[0] = RENDERER_VIEW_MODE_LIGHTING;
    EventFire(EVENT_SET_RENDER_MODE, (Application*)UserData, Data);
}

void GameOnSetRenderModeNormals(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    EventContext Data = {0};
    Data.Data.Int32[0] = RENDERER_VIEW_MODE_NORMALS;
    EventFire(EVENT_SET_RENDER_MODE, (Application*)UserData, Data);
}

void GameOnLoadScene(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    EventContext Data = {0};
    EventFire(EVENT_DEBUG1, (Application*)UserData, Data);
}

void GameOnConsoleScroll(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    if (Key == UpKey) {
        DebugConsoleMoveUp();
    } else if (Key == DownKey) {
        DebugConsoleMoveDown();
    }
}

void GameOnConsoleScrollHold(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;

    static Float32 AccumulatedTime = 0.0f;
    AccumulatedTime += State->DeltaTime;
    if (AccumulatedTime >= 0.1f) {
        if (Key == UpKey) {
            DebugConsoleMoveUp();
        } else if (Key == DownKey) {
            DebugConsoleMoveDown();
        }
        AccumulatedTime = 0.0f;
    }
}

void GameOnDebugTextureSwap(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    FLDEBUG("Swapping texture!");
    EventContext Context = {0};
    EventFire(EVENT_DEBUG0, UserData, Context);
}

void GameOnDebugCamPosition(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;

    FLDEBUG(
        "Position:[%.2f, %.2f, %.2f]",
        State->WorldCamera->Position.x,
        State->WorldCamera->Position.y,
        State->WorldCamera->Position.z);
}

void GameOnDebugVsyncToggle(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Bool8 VsyncEnabled = CrystalFlagEnabled(CRYSTAL_CONFIG_FLAG_VSYNC_ENABLED_BIT);
    VsyncEnabled = !VsyncEnabled;
    CrystalFlagSetEnabled(CRYSTAL_CONFIG_FLAG_VSYNC_ENABLED_BIT, VsyncEnabled);
}

void GamePrintMemoryMetrics(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData) {
    Application* Instance = (Application*)UserData;
    GameState* State = (GameState*)Instance->State;

    char* Usage = GetMemoryUsageString();
    FLDEBUG(Usage);
    StringFree(Usage);
    FLDEBUG("Allocations: %llu (%llu this frame)", State->AllocationCount, State->AllocationCount - State->PreviousAllocationCount);
}

void GameSetupKeymaps(Application* Instance) {
    // Global keymap.
    Keymap GlobalKeymap = KeymapCreate();
    KeymapBindingAdd(&GlobalKeymap, EscapeKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnEscapeCallback);

    InputKeymapAppend(&GlobalKeymap);

    // Testbed keymap.
    Keymap LauncherKeymap = KeymapCreate();
    KeymapBindingAdd(&LauncherKeymap, QKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnYaw);
    KeymapBindingAdd(&LauncherKeymap, LeftKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnYaw);

    KeymapBindingAdd(&LauncherKeymap, EKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnYaw);
    KeymapBindingAdd(&LauncherKeymap, RightKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnYaw);

    KeymapBindingAdd(&LauncherKeymap, UpKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnPitch);
    KeymapBindingAdd(&LauncherKeymap, DownKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnPitch);

    KeymapBindingAdd(&LauncherKeymap, GraveKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnConsoleChangeVisibility);

    KeymapBindingAdd(&LauncherKeymap, WKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnMoveForward);
    KeymapBindingAdd(&LauncherKeymap, SKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnMoveBackward);
    KeymapBindingAdd(&LauncherKeymap, AKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnMoveLeft);
    KeymapBindingAdd(&LauncherKeymap, DKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnMoveRight);
    KeymapBindingAdd(&LauncherKeymap, SpaceKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnMoveUp);
    KeymapBindingAdd(&LauncherKeymap, XKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnMoveDown);

    KeymapBindingAdd(&LauncherKeymap, Num0Key, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnSetRenderModeDefault);
    KeymapBindingAdd(&LauncherKeymap, Num1Key, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnSetRenderModeLighting);
    KeymapBindingAdd(&LauncherKeymap, Num2Key, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnSetRenderModeNormals);

    KeymapBindingAdd(&LauncherKeymap, LKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnLoadScene);

    KeymapBindingAdd(&LauncherKeymap, TKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnDebugTextureSwap);
    KeymapBindingAdd(&LauncherKeymap, PKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnDebugCamPosition);
    KeymapBindingAdd(&LauncherKeymap, VKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnDebugVsyncToggle);
    KeymapBindingAdd(&LauncherKeymap, MKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GamePrintMemoryMetrics);

    InputKeymapAppend(&LauncherKeymap);

    // A console-specific keymap. Is not pushed by default.
    GameState* State = (GameState*)Instance->State;
    State->ConsoleKeymap = KeymapCreate();
    State->ConsoleKeymap.OverridesAll = true;
    KeymapBindingAdd(&State->ConsoleKeymap, GraveKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnConsoleChangeVisibility);
    KeymapBindingAdd(&State->ConsoleKeymap, EscapeKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnConsoleChangeVisibility);

    KeymapBindingAdd(&State->ConsoleKeymap, UpKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnConsoleScroll);
    KeymapBindingAdd(&State->ConsoleKeymap, DownKey, KEYMAP_BIND_TYPE_PRESS, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnConsoleScroll);
    KeymapBindingAdd(&State->ConsoleKeymap, UpKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnConsoleScrollHold);
    KeymapBindingAdd(&State->ConsoleKeymap, DownKey, KEYMAP_BIND_TYPE_HOLD, KEYMAP_MODIFIER_NONE_BIT, Instance, GameOnConsoleScrollHold);
}