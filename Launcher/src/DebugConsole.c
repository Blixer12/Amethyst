#include "DebugConsole.h"

#include <Core/Console.h>
#include <Core/Memory.h>
#include <Core/FString.h>
#include <Containers/Vector.h>
#include <Resources/UIText.h>
#include <Core/Event.h>
#include <Core/Input.h>

// TODO: statically-defined state for now.
typedef struct DebugConsoleState {
    // Number of lines displayed at once.
    Int32 LineDisplayCount;
    // Number of lines offset from bottom of list.
    Int32 LineOffset;
    // Vector
    char** Lines;

    Bool8 Updated;
    Bool8 Visible;
    Bool8 Loaded;

    UIText TextControl;
    UIText EntryControl;

} DebugConsoleState;

static DebugConsoleState* StatePtr;

Bool8 DebugConsoleConsumerWrite(void* Instance, LogLevel Level, const char* Message) {
    if (StatePtr) {
        // Create a new copy of the string, and try splitting it
        // by newlines to make each one count as a new line.
        // NOTE: The lack of cleanup on the strings is intentional
        // here because the strings need to live on so that they can
        // be accessed by this debug console. Ordinarily a cleanup
        // via StringCleanupSplitArray would be warranted.
        char** SplitMessage = VectorCreate(char*);
        UInt32 Count = StringSplit(Message, '\n', &SplitMessage, true, false);
        // Push each to the array as a new line.
        for (UInt32 Index = 0; Index < Count; ++Index) {
            VectorAppend(StatePtr->Lines, SplitMessage[Index]);
        }

        // DO clean up the temporary array itself though (just
        // not its content in this case).
        VectorDestroy(SplitMessage);
        StatePtr->Updated = true;
    }
    return true;
}

static Bool8 DebugConsoleOnKey(UInt16 Code, void* Sender, void* Receiver, EventContext Context) {
    if (!StatePtr->Visible) {
        return false;
    }
    if (Code == EVENT_KEY_PRESSED) {
        UInt16 KeyCode = Context.Data.UInt16[0];
        Bool8 ShiftHeld = InputIsKeyDown(LShiftKey) || InputIsKeyDown(RShiftKey) || InputIsKeyDown(ShiftKey);

        if (KeyCode == EnterKey) {
            UInt32 Length = StringLength(StatePtr->EntryControl.Text);
            if (Length > 0) {
                // Execute the command and clear the text.
                if (!ConsoleExecuteCommand(StatePtr->EntryControl.Text)) {
                    // TODO: handle error?
                }
                // Clear the text.
                UITextSetText(&StatePtr->EntryControl, "");
            }
        } else if (KeyCode == BackspaceKey) {
            UInt32 Length = StringLength(StatePtr->EntryControl.Text);
            if (Length > 0) {
                char* String = StringDuplicate(StatePtr->EntryControl.Text);
                String[Length - 1] = 0;
                UITextSetText(&StatePtr->EntryControl, String);
                FMFree(String, Length + 1, MEMORY_TAG_STRING);
            }
        } else {
            // Use A-Z and 0-9 as-is.
            char CharCode = (char)KeyCode;
            if ((KeyCode >= AKey && KeyCode <= ZKey)) {
                // TODO: check caps lock.
                if (!ShiftHeld) {
                    CharCode = (char)(KeyCode + 32);
                }
            } else if ((KeyCode >= Num0Key && KeyCode <= Num9Key)) {
                if (ShiftHeld) {
                    // NOTE: this handles US standard keyboard layouts.
                    // Will need to handle other layouts as well.
                    switch (KeyCode) {
                        case Num0Key:
                            CharCode = ')';
                            break;
                        case Num1Key:
                            CharCode = '!';
                            break;
                        case Num2Key:
                            CharCode = '@';
                            break;
                        case Num3Key:
                            CharCode = '#';
                            break;
                        case Num4Key:
                            CharCode = '$';
                            break;
                        case Num5Key:
                            CharCode = '%';
                            break;
                        case Num6Key:
                            CharCode = '^';
                            break;
                        case Num7Key:
                            CharCode = '&';
                            break;
                        case Num8Key:
                            CharCode = '*';
                            break;
                        case Num9Key:
                            CharCode = '(';
                            break;
                    }
                }
            } else {
                switch (KeyCode) {
                    case SpaceKey:
                        CharCode = (char)KeyCode;
                        break;
                    case MinusKey:
                        CharCode = ShiftHeld ? '_' : '-';
                        break;
                    case EqualKey:
                        CharCode = ShiftHeld ? '+' : '=';
                        break;
                    default:
                        // Not valid for entry, use 0
                        CharCode = 0;
                        break;
                }
            }

            if (CharCode != 0) {
                UInt32 Length = StringLength(StatePtr->EntryControl.Text);
                char* NewText = FMAllocate(Length + 2, MEMORY_TAG_STRING);
                StringFormat(NewText, "%s%c", StatePtr->EntryControl.Text, CharCode);
                UITextSetText(&StatePtr->EntryControl, NewText);
                FMFree(NewText, Length + 2, MEMORY_TAG_STRING);
            }
        }

        // TODO: keep command history, up/down to navigate it.
    }

    return false;
}

void DebugConsoleCreate() {
    if (!StatePtr) {
        StatePtr = FMAllocate(sizeof(DebugConsoleState), MEMORY_TAG_GAME);
        StatePtr->LineDisplayCount = 10;
        StatePtr->LineOffset = 0;
        StatePtr->Lines = VectorCreate(char*);
        StatePtr->Visible = false;
        StatePtr->Loaded = false;

        // NOTE: update the text based on number of lines to display and
        // the number of lines offset from the bottom. A UI Text object is 
        // used for display for now. Can worry about colour in a separate pass.
        // Not going to consider word wrap.
        // NOTE: also should consider clipping rectangles and newlines.

        // Register as a console consumer.
        ConsoleRegisterConsumer(0, DebugConsoleConsumerWrite);
    }
}

Bool8 DebugConsoleLoad() {
    if (!StatePtr) {
        FLFATAL("DebugConsoleLoad() called before console was initialized!");
        return false;
    }

    // Create a UI text control for rendering.
    if (!UITextCreate(UI_TEXT_TYPE_SYSTEM, "Noto Sans CJK JP", 48, "", &StatePtr->TextControl)) {
        FLFATAL("Unable to create text control for debug console.");
        return false;
    }

    UITextSetPosition(&StatePtr->TextControl, (Vec3){.x = 3.0f, .y = 30.0f, .z = 0.0f});

    // Create another ui text control for rendering typed text.
    if (!UITextCreate(UI_TEXT_TYPE_SYSTEM, "Noto Sans CJK JP", 48, "", &StatePtr->EntryControl)) {
        FLFATAL("Unable to create entry text control for debug console.");
        UITextDestroy(&StatePtr->TextControl);
        return false;
    }

    UITextSetPosition(&StatePtr->EntryControl, (Vec3){.x = 3.0f, .y = 30.0f + (48.0f * StatePtr->LineDisplayCount), .z = 0.0f});

    EventRegister(EVENT_KEY_PRESSED, 0, DebugConsoleOnKey);
    EventRegister(EVENT_KEY_RELEASED, 0, DebugConsoleOnKey);

    StatePtr->Loaded = true;

    return true;
}

void DebugConsoleUnload() {
    if (StatePtr) {
        // Unregister event receivers
        EventUnregister(EVENT_KEY_PRESSED, 0, DebugConsoleOnKey);
        EventUnregister(EVENT_KEY_RELEASED, 0, DebugConsoleOnKey);

        // Destroy UI text controls (frees renderbuffers and shader instance resources).
        UITextDestroy(&StatePtr->TextControl);
        UITextDestroy(&StatePtr->EntryControl);

        StatePtr->Loaded = false;
    }
}

void DebugConsoleDestroy() {
    if (StatePtr) {
        if (StatePtr->Loaded) {
            DebugConsoleUnload();
        }
        // Free individual line strings and destroy the Lines vector.
        if (StatePtr->Lines) {
            UInt32 LineCount = VectorSize(StatePtr->Lines);
            for (UInt32 i = 0; i < LineCount; ++i) {
                if (StatePtr->Lines[i]) {
                    UInt32 LineLength = StringLength(StatePtr->Lines[i]);
                    FMFree(StatePtr->Lines[i], sizeof(char) * (LineLength + 1), MEMORY_TAG_STRING);
                }
            }
            VectorDestroy(StatePtr->Lines);
            StatePtr->Lines = 0;
        }

        // Free console state itself and reset pointer.
        FMFree(StatePtr, sizeof(DebugConsoleState), MEMORY_TAG_GAME);
        StatePtr = 0;
    }
}

void DebugConsoleUpdate() {
    if (StatePtr && StatePtr->Updated) {
        UInt32 LineCount = VectorSize(StatePtr->Lines);
        UInt32 MaxLines = FMIN(StatePtr->LineDisplayCount, FMAX(LineCount, StatePtr->LineDisplayCount));

        // Calculate the min line first, taking into account the line offset as well.
        UInt32 MinLine = FMAX(LineCount - MaxLines - StatePtr->LineOffset, 0);
        UInt32 MaxLine = MinLine + MaxLines - 1;

        // Hopefully big enough to handle most things.
        char Buffer[16384];
        FMZeroMemory(Buffer, sizeof(char) * 16384);
        UInt32 BufferPosition = 0;
        for (UInt32 i = MinLine; i <= MaxLine; ++i) {
            // TODO: insert colour codes for the message type.

            const char* Line = StatePtr->Lines[i];
            UInt32 LineLength = StringLength(Line);
            for (UInt32 c = 0; c < LineLength; c++, BufferPosition++) {
                Buffer[BufferPosition] = Line[c];
            }
            // Append a newline
            Buffer[BufferPosition] = '\n';
            BufferPosition++;
        }

        // Make sure the string is null-terminated
        Buffer[BufferPosition] = '\0';

        // Once the string is built, set the text.
        UITextSetText(&StatePtr->TextControl, Buffer);

        StatePtr->Updated = false;
    }
}

UIText* DebugConsoleGetText() {
    if (StatePtr) {
        return &StatePtr->TextControl;
    }
    return 0;
}

UIText* DebugConsoleGetEntryText() {
    if (StatePtr) {
        return &StatePtr->EntryControl;
    }
    return 0;
}

Bool8 DebugConsoleVisible() {
    if (!StatePtr) {
        return false;
    }

    return StatePtr->Visible;
}

void DebugConsoleVisibleSet(Bool8 Visible) {
    if (StatePtr) {
        StatePtr->Visible = Visible;
    }
}

void DebugConsoleMoveUp() {
    if (StatePtr) {
        StatePtr->Updated = true;
        UInt32 LineCount = VectorSize(StatePtr->Lines);
        // Don't bother with trying an offset, just reset and boot out.
        if (LineCount <= StatePtr->LineDisplayCount) {
            StatePtr->LineOffset = 0;
            return;
        }

        StatePtr->LineOffset++;
        StatePtr->LineOffset = FMIN(StatePtr->LineOffset, LineCount - StatePtr->LineDisplayCount);
    }
}

void DebugConsoleMoveDown() {
    if (StatePtr) {
        StatePtr->Updated = true;
        UInt32 LineCount = VectorSize(StatePtr->Lines);
        // Don't bother with trying an offset, just reset and boot out.
        if (LineCount <= StatePtr->LineDisplayCount) {
            StatePtr->LineOffset = 0;
            return;
        }

        StatePtr->LineOffset--;
        StatePtr->LineOffset = FMAX(StatePtr->LineOffset, 0);
    }
}

void DebugConsoleMoveToTop() {
    if (StatePtr) {
        StatePtr->Updated = true;
        UInt32 LineCount = VectorSize(StatePtr->Lines);
        // Don't bother with trying an offset, just reset and boot out.
        if (LineCount <= StatePtr->LineDisplayCount) {
            StatePtr->LineOffset = 0;
            return;
        }

        StatePtr->LineOffset = LineCount - StatePtr->LineDisplayCount;
    }
}

void DebugConsoleMoveToBottom() {
    if (StatePtr) {
        StatePtr->Updated = true;
        StatePtr->LineOffset = 0;
    }
}