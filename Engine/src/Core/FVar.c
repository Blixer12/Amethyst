#include "FVar.h"

#include "Core/Memory.h"
#include "Core/Logger.h"
#include "Core/FString.h"

#include "Core/Console.h"

typedef struct FVarIntEntry {
    const char* Name;
    Int32 Value;
} FVarIntEntry;

#define FVAR_INT_MAX_COUNT 200

typedef struct FVarSystemState {
    // Integer FVars.
    FVarIntEntry Ints[FVAR_INT_MAX_COUNT];
} FVarSystemState;

static FVarSystemState* StatePtr;

void FVarRegisterConsoleCommands();

Bool8 FVarInitialize(UInt64* MemoryRequirement, void* Memory) {
    *MemoryRequirement = sizeof(FVarSystemState);

    if (!Memory) {
        return true;
    }

    StatePtr = Memory;

    FMZeroMemory(StatePtr, sizeof(FVarSystemState));

    FVarRegisterConsoleCommands();

    (void)MemoryRequirement;

    return true;
}

void FVarShutdown(void* State) {
    if (StatePtr) {
        FMZeroMemory(StatePtr, sizeof(FVarSystemState));
    }
}

Bool8 FVarCreateInt(const char* Name, Int32 Value) {
    if (!StatePtr || !Name) {
        return false;
    }

    for (UInt32 i = 0; i < FVAR_INT_MAX_COUNT; ++i) {
        FVarIntEntry* Entry = &StatePtr->Ints[i];
        if (!Entry->Name) {
            Entry->Name = StringDuplicate(Name);
            Entry->Value = Value;
            return true;
        }
    }

    FLERROR("FVarCreateInt could not find a free slot to store an entry in.");
    return false;
}

Bool8 FVarGetInt(const char* Name, Int32* OutValue) {
    if (!StatePtr || !Name) {
        return false;
    }

    for (UInt32 i = 0; i < FVAR_INT_MAX_COUNT; ++i) {
        FVarIntEntry* Entry = &StatePtr->Ints[i];
        if (Entry->Name && StringsEqualI(Name, Entry->Name)) {
            *OutValue = Entry->Value;
            return true;
        }
    }

    FLERROR("FVarGetInt could not find a FVar named '%s'.", Name);
    return false;
}

Bool8 FVarSetInt(const char* Name, Int32 Value) {
    if (!StatePtr || !Name) {
        return false;
    }

    for (UInt32 i = 0; i < FVAR_INT_MAX_COUNT; ++i) {
        FVarIntEntry* Entry = &StatePtr->Ints[i];
        if (Entry->Name && StringsEqualI(Name, Entry->Name)) {
            Entry->Value = Value;
            return true;
        }
    }

    FLERROR("FVarSetInt could not find a FVar named '%s'.", Name);
    return false;
}

void FVarConsoleCommandCreateInt(ConsoleCommandContext Context) {
    if (Context.ArgumentCount != 2) {
        FLERROR("FVarConsoleCommandCreateInt requires a context arg count of 2.");
        return;
    }

    const char* Name = Context.Arguments[0].Value;
    const char* ValueString = Context.Arguments[1].Value;
    Int32 Value = 0;
    if (!StringToInt32(ValueString, &Value)) {
        FLERROR("Failed to convert argument 1 to Int32: '%s'.", ValueString);
        return;
    }

    if (!FVarCreateInt(Name, Value)) {
        FLERROR("Failed to create int FVar.");
    }
}

void FVarConsoleCommandPrintInt(ConsoleCommandContext Context) {
    if (Context.ArgumentCount != 1) {
        FLERROR("FVarConsoleCommandPrintInt requires a context arg count of 1.");
        return;
    }

    const char* Name = Context.Arguments[0].Value;
    Int32 Value = 0;
    if (!FVarGetInt(Name, &Value)) {
        FLERROR("Failed to find FVar called '%s'.", Name);
        return;
    }

    char ValueString[50] = {0};
    StringFormat(ValueString, "%i", Value);

    ConsoleWriteLine(LOG_INFO, ValueString);
}

void FVarConsoleCommandSetInt(ConsoleCommandContext Context) {
    if (Context.ArgumentCount != 2) {
        FLERROR("FVarConsoleCommandSetInt requires a context arg count of 2.");
        return;
    }

    const char* Name = Context.Arguments[0].Value;
    const char* ValueString = Context.Arguments[1].Value;
    Int32 Value = 0;
    if (!StringToInt32(ValueString, &Value)) {
        FLERROR("Failed to convert argument 1 to Int32: '%s'.", ValueString);
        return;
    }

    if (!FVarSetInt(Name, Value)) {
        FLERROR("Failed to set int FVar called '%s' because it doesn't exist.", Name);
        return;
    }

    char OutString[500] = {0};
    StringFormat(OutString, "%s = %i", Name, Value);
    ConsoleWriteLine(LOG_INFO, OutString);
}

void FVarConsoleCommandPrintAll(ConsoleCommandContext Context) {
    // Int kvars
    for (UInt32 i = 0; i < FVAR_INT_MAX_COUNT; ++i) {
        FVarIntEntry* Entry = &StatePtr->Ints[i];
        if (Entry->Name) {
            char ValueString[500] = {0};
            StringFormat(ValueString, "%s = %i", Entry->Name, Entry->Value);
            ConsoleWriteLine(LOG_INFO, ValueString);
        }
    }

    // TODO: Other variable types.
}

void FVarRegisterConsoleCommands() {
    ConsoleRegisterCommand("FVarCreateInt", 2, FVarConsoleCommandCreateInt);
    ConsoleRegisterCommand("FVarPrintInt", 1, FVarConsoleCommandPrintInt);
    ConsoleRegisterCommand("FVarSetInt", 2, FVarConsoleCommandSetInt);
    ConsoleRegisterCommand("FVarPrintAll", 0, FVarConsoleCommandPrintAll);
}