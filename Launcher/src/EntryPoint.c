#include "Game.h"

#include <EntryPoint.h>

// Function to Create the Game
Bool8 CreateGame(Game* TargetGame)
{
    TargetGame->AppConfig.StartX = 400;
    TargetGame->AppConfig.StartY = 400;
    TargetGame->AppConfig.StartWidth = 1280;
    TargetGame->AppConfig.StartHeight = 720;
    TargetGame->AppConfig.Name = "Amethyst";
    TargetGame->Boot = GameBoot;
    TargetGame->Initialize = GameInitialize;
    TargetGame->Shutdown = GameShutdown;
    TargetGame->Update = GameUpdate;
    TargetGame->Render = GameRender;
    TargetGame->OnResize = GameOnResize;

    TargetGame->StateMemoryRequirement = sizeof(GameState);
    TargetGame->State = 0;
    TargetGame->ApplicationState = 0;

    return true;
}