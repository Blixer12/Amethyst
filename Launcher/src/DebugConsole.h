#pragma once

#include "Defines.h"

struct UIText;

void DebugConsoleCreate();
void DebugConsoleDestroy();

Bool8 DebugConsoleLoad();
void DebugConsoleUnload();

void DebugConsoleUpdate();

struct UIText* DebugConsoleGetText();
struct UIText* DebugConsoleGetEntryText();

Bool8 DebugConsoleVisible();
void DebugConsoleVisibleSet(Bool8 Visible);

void DebugConsoleMoveUp();
void DebugConsoleMoveDown();
void DebugConsoleMoveToTop();
void DebugConsoleMoveToBottom();