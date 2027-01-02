#include "Console.h"
#include "Memory.h"
#include "Asserts.h"

#include "Core/FString.h"
#include "Containers/Vector.h"

typedef struct ConsoleConsumer {
    PFN_ConsoleConsumerWrite Callback;
    void* Instance;
} ConsoleConsumer;

typedef struct ConsoleCommand {
    const char* Name;
    UInt8 ArgumentCount;
    PFN_ConsoleCommand Function;
} ConsoleCommand;

typedef struct ConsoleState {
    UInt8 ConsumerCount;
    ConsoleConsumer* Consumers;

    // vector of registered commands.
    ConsoleCommand* RegisteredCommands;
} ConsoleState;

const UInt32 MAX_CONSUMER_COUNT = 10;

static ConsoleState* StatePtr;

void ConsoleInitialize(UInt64* MemoryRequirement, void* Memory) {
    *MemoryRequirement = sizeof(ConsoleState) + (sizeof(ConsoleConsumer) * MAX_CONSUMER_COUNT);

    if (!Memory) {
        return;
    }

    FMZeroMemory(Memory, *MemoryRequirement);
    StatePtr = Memory;
    StatePtr->Consumers = (ConsoleConsumer*)((UInt64)Memory + sizeof(ConsoleState));

    StatePtr->RegisteredCommands = VectorCreate(ConsoleCommand);

}

void ConsoleShutdown(void* State) {
    if (StatePtr) {
        VectorDestroy(StatePtr->RegisteredCommands);

        FMZeroMemory(State, sizeof(ConsoleState) + (sizeof(ConsoleConsumer) * MAX_CONSUMER_COUNT));
    }

    StatePtr = 0;
}

void ConsoleRegisterConsumer(void* Instance, PFN_ConsoleConsumerWrite Callback) {
    if (StatePtr) {
        FASSERT_MSG(StatePtr->ConsumerCount + 1 < MAX_CONSUMER_COUNT, "Max console consumers reached.");

        ConsoleConsumer* Consumer = &StatePtr->Consumers[StatePtr->ConsumerCount];
        Consumer->Instance = Instance;
        Consumer->Callback = Callback;
        StatePtr->ConsumerCount++;
    }
}

void ConsoleWriteLine(LogLevel Level, const char* Message) {
   if (StatePtr) {
        // Notify each consumer that a line has been added.
        for (UInt8 i = 0; i < StatePtr->ConsumerCount; ++i) {
            ConsoleConsumer* Consumer = &StatePtr->Consumers[i];
            Consumer->Callback(Consumer->Instance, Level, Message);
        }
    } 
}

Bool8 ConsoleRegisterCommand(const char* Command, UInt8 ArgumentCount, PFN_ConsoleCommand Function) {
    FASSERT_MSG(StatePtr && Command, "ConsoleRegisterCommand requires state and valid command");

    // Make sure it doesn't already exist.
    UInt32 CommandCount = VectorSize(StatePtr->RegisteredCommands);
    for (UInt32 i = 0; i < CommandCount; ++i) {
        if (StringsEqualI(StatePtr->RegisteredCommands[i].Name, Command)) {
            FLERROR("Command already registered: %s", Command);
            return false;
        }
    }

    ConsoleCommand NewCommand = {0};
    NewCommand.ArgumentCount = ArgumentCount;
    NewCommand.Function = Function;
    NewCommand.Name = StringDuplicate(Command);
    VectorAppend(StatePtr->RegisteredCommands, NewCommand);

    return true;
}

Bool8 ConsoleExecuteCommand(const char* Command) {
    if (!Command) {
        return false;
    }

    char** Parts = VectorCreate(char*);
    // TODO: If strings are ever used as arguments, this will split improperly.
    UInt32 PartCount = StringSplit(Command, ' ', &Parts, true, false);
    if (PartCount < 1) {
        StringCleanupSplitArray(Parts);
        VectorDestroy(Parts);
        return false;
    }

    // Write the line back out to the console for reference.
    char Temporary[512] = {0};
    StringFormat(Temporary, "> %s", Command);
    ConsoleWriteLine(LOG_INFO, Temporary);

    // Yep, strings are slow. But it's a console. It doesn't need to be lightning fast...
    Bool8 HasError = false;
    Bool8 CommandFound = false;
    UInt32 CommandCount = VectorSize(StatePtr->RegisteredCommands);
    // Look through registered commands for a match.
    for (UInt32 i = 0; i < CommandCount; ++i) {
        ConsoleCommand* Cmd = &StatePtr->RegisteredCommands[i];
        if (StringsEqualI(Cmd->Name, Parts[0])) {
            CommandFound = true;
            UInt8 ArgumentCount = PartCount - 1;
            // Provided argument count must match expected number of arguments for the command.
            if (StatePtr->RegisteredCommands[i].ArgumentCount != ArgumentCount) {
                FLERROR("The console command '%s' requires %u arguments but %u were provided.", Cmd->Name, Cmd->ArgumentCount, ArgumentCount);
                HasError = true;
            } else {
                // Execute it, passing along arguments if needed.
                ConsoleCommandContext Context = {0};
                Context.ArgumentCount = Cmd->ArgumentCount;
                if (Context.ArgumentCount > 0) {
                    Context.Arguments = FMAllocate(sizeof(ConsoleCommandArgument) * Cmd->ArgumentCount, MEMORY_TAG_ARRAY);
                    for (UInt8 j = 0; j < Cmd->ArgumentCount; ++j) {
                        Context.Arguments[j].Value = Parts[j + 1];
                    }
                }

                Cmd->Function(Context);

                if (Context.Arguments) {
                    FMFree(Context.Arguments, sizeof(ConsoleCommandArgument) * Cmd->ArgumentCount, MEMORY_TAG_ARRAY);
                }
            }
            break;
        }
    }

    if (!CommandFound) {
        FLERROR("The command '%s' does not exist.", Parts[0]);
        HasError = true;
    }

    StringCleanupSplitArray(Parts);
    VectorDestroy(Parts);

    return !HasError;
}