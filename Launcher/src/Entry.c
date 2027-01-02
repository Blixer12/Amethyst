#include "Game.h"

#include <Entry.h>

// Function to Create the Game
Bool8 CreateApplication(Application* TargetApp)
{
    TargetApp->AppConfig.StartX = 400;
    TargetApp->AppConfig.StartY = 400;
    TargetApp->AppConfig.StartWidth = 1280;
    TargetApp->AppConfig.StartHeight = 720;
    TargetApp->AppConfig.Name = "Amethyst";
    TargetApp->Boot = GameBoot;
    TargetApp->Initialize = GameInitialize;
    TargetApp->Shutdown = GameShutdown;
    TargetApp->Update = GameUpdate;
    TargetApp->Render = GameRender;
    TargetApp->OnResize = GameOnResize;

    TargetApp->StateMemoryRequirement = sizeof(GameState);
    TargetApp->State = 0;
    TargetApp->EngineState = 0;

    return true;
}