#pragma once

#include "Defines.h"
#include "Core/Logger.h"

typedef Bool8 (*PFN_ConsoleConsumerWrite)(void* Instance, LogLevel Level, const char* Message);

typedef struct ConsoleCommandArgument {
    const char* Value;
} ConsoleCommandArgument;

typedef struct ConsoleCommandContext {
    UInt8 ArgumentCount;
    ConsoleCommandArgument* Arguments;
} ConsoleCommandContext;

typedef void (*PFN_ConsoleCommand)(ConsoleCommandContext Context);

void ConsoleInitialize(UInt64* MemoryRequirement, void* Memory);
void ConsoleShutdown(void* State);

FAPI void ConsoleRegisterConsumer(void* Instance, PFN_ConsoleConsumerWrite Callback);

void ConsoleWriteLine(LogLevel Level, const char* Message);

FAPI Bool8 ConsoleRegisterCommand(const char* Command, UInt8 ArgumentCount, PFN_ConsoleCommand Function);

FAPI Bool8 ConsoleExecuteCommand(const char* Command);