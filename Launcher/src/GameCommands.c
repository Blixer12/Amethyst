#include "Game.h"
#include <Core/Console.h>

#include <Core/Event.h>

void GameCommandExit(ConsoleCommandContext Context) {
    FLDEBUG("Game exit called!");
    EventFire(EVENT_APPLICATION_QUIT, 0, (EventContext){0});
}

void GameSetupCommands(Application* Instance) {
    ConsoleRegisterCommand("Exit", 0, GameCommandExit);
    ConsoleRegisterCommand("Quit", 0, GameCommandExit);
}