#include "Core/Input.h"
#include "Core/Event.h"
#include "Core/Memory.h"
#include "Core/Logger.h"

typedef struct KeyboardState {
    Bool8 Keys[256];
} KeyboardState;

typedef struct MouseState {
    Int16 X;
    Int16 Y;
    Bool8 MouseButtons[ButtonCount];
} MouseState;

typedef struct InputState {
    KeyboardState KeyboardCurrent;
    KeyboardState KeyboardPrevious;
    MouseState MouseCurrent;
    MouseState MousePrevious;
} InputState;

static InputState* StatePtr;

void InputSystemInitialize(UInt64* MemoryRequirement, void* State) 
{
    *MemoryRequirement = (UInt64)sizeof(InputState);
    if (State == 0) 
    {
        return;
    }

    FMZeroMemory(State, sizeof(InputState));
    StatePtr = State;

    (void)MemoryRequirement;

    FLINFO("Input subsystem initialized.");
}

void InputSystemShutdown(void* State)
{
    //TODO: Shutdown Routines when needed
    (void)State;
    StatePtr = 0;
}

void InputUpdate(Float64 DeltaTime)
{
    (void)DeltaTime;
    if (!StatePtr)
    {
        return;
    }

    // Copies current state into Previous
    FMCopyMemory(&StatePtr->KeyboardPrevious, &StatePtr->KeyboardCurrent, sizeof(KeyboardState));
    FMCopyMemory(&StatePtr->MousePrevious, &StatePtr->MouseCurrent, sizeof(MouseState));
}

void InputProcessKey(Keys Key, Bool8 Pressed)
{
    // Only handle this if the state actually changed.
    if (StatePtr->KeyboardCurrent.Keys[Key] != Pressed)
    {
        // Update internal state.
        StatePtr->KeyboardCurrent.Keys[Key] = Pressed;

        // Fire off an event for immediate processing.
        EventContext Context;
        Context.Data.UInt16[0] = Key;
        EventFire(Pressed ? EVENT_KEY_PRESSED : EVENT_KEY_RELEASED, 0, Context);
    }
}

void InputProcessMouseButton(MouseButtons Button, Bool8 Pressed)
{
    if (StatePtr->MouseCurrent.MouseButtons[Button] != Pressed)
    {
        StatePtr->MouseCurrent.MouseButtons[Button] = Pressed;

        EventContext Context;
        Context.Data.UInt16[0] = Button;
        EventFire(Pressed ? EVENT_MOUSE_DOWN : EVENT_MOUSE_UP, 0, Context);
    }
}

void InputProcessMouseMove(Int16 X, Int16 Y)
{
    if (StatePtr->MouseCurrent.X != X || StatePtr->MouseCurrent.Y != Y)
    {
        //NOTE: Enable this if debugging mouse input.
        //FLTRACE("Mouse Position: (%i, %i)", X, Y);

        // Update internal state.
        StatePtr->MouseCurrent.X = X;
        StatePtr->MouseCurrent.Y = Y;

        // Fire the event.
        EventContext Context;
        Context.Data.Int16[0] = X;
        Context.Data.Int16[1] = Y;
        EventFire(EVENT_MOUSE_MOVED, 0, Context);
    }
}

void InputProcessMouseWheel(Int8 WheelDelta)
{
    EventContext Context;
    Context.Data.Int8[0] = WheelDelta;
    EventFire(EVENT_MOUSE_SCROLL, 0, Context);
}

// --- KEYBOARD INPUT ---
Bool8 InputIsKeyDown(Keys Key)
{
    if (!StatePtr)
    {
        return false;
    }
    return StatePtr->KeyboardCurrent.Keys[Key] == true;
}
Bool8 InputIsKeyUp(Keys Key)
{
    if (!StatePtr)
    {
        return true;
    }
    return StatePtr->KeyboardCurrent.Keys[Key] == false;
}
Bool8 InputWasKeyDown(Keys Key)
{
    if (!StatePtr)
    {
        return false;
    }
    return StatePtr->KeyboardPrevious.Keys[Key] == true;
}
Bool8 InputWasKeyUp(Keys Key)
{
    if (!StatePtr)
    {
        return true;
    }
    return StatePtr->KeyboardPrevious.Keys[Key] == false;
}

// --- MOUSE INPUT ---
Bool8 InputIsMouseButtonDown(MouseButtons Button)
{
    if (!StatePtr)
    {
        return false;
    }
    return StatePtr->MouseCurrent.MouseButtons[Button] == true;
}
Bool8 InputIsMouseButtonUp(MouseButtons Button)
{
    if (!StatePtr)
    {
        return true;
    }
    return StatePtr->MouseCurrent.MouseButtons[Button] == false;
}
Bool8 InputWasMouseButtonDown(MouseButtons Button)
{
    if (!StatePtr)
    {
        return false;
    }
    return StatePtr->MousePrevious.MouseButtons[Button] == true;
}
Bool8 InputWasMouseButtonUp(MouseButtons Button)
{
    if (!StatePtr)
    {
        return true;
    }
    return StatePtr->MousePrevious.MouseButtons[Button] == false;
}

// --- MOUSE MOVEMENT ---
void InputGetMousePosition(Int32 * X, Int32 * Y)
{
    if (!StatePtr)
    {
        *X = 0;
        *Y = 0;
        return;
    }
    *X = StatePtr->MouseCurrent.X;
    *Y = StatePtr->MouseCurrent.Y;
}
void InputGetPreviousMousePosition(Int32* X, Int32* Y)
{
 if (!StatePtr)
    {
        *X = 0;
        *Y = 0;
        return;
    }
    *X = StatePtr->MousePrevious.X;
    *Y = StatePtr->MousePrevious.Y;
}

const char* InputKeycodeString(Keys Key) {
    switch (Key) {
        case BackspaceKey:
            return "Backspace";
        case EnterKey:
            return "Enter";
        case TabKey:
            return "Tab";
        case ShiftKey:
            return "Shift";
        case ControlKey:
            return "Ctrl";
        case PauseKey:
            return "Pause";
        case CapitalKey:
            return "CapsLock";
        case EscapeKey:
            return "Wsc";

        case ConvertKey:
            return "IMEConvert";
        case NonConvertKey:
            return "IMENoconvert";
        case AcceptKey:
            return "IMEAccept";
        case ModeChangeKey:
            return "IMEModechange";

        case SpaceKey:
            return "Space";
        case PageUpKey:
            return "PageUp";
        case PageDownKey:
            return "PageDown";
        case EndKey:
            return "End";
        case HomeKey:
            return "Home";
        case LeftKey:
            return "Left";
        case UpKey:
            return "Up";
        case RightKey:
            return "Right";
        case DownKey:
            return "Down";
        case SelectKey:
            return "Select";
        case PrintKey:
            return "Print";
        case ExecuteKey:
            return "Execute";
        case PrintScreenKey:
            return "PrintScreen";
        case InsertKey:
            return "Insert";
        case DeleteKey:
            return "Delete";
        case HelpKey:
            return "Help";

        case Num0Key:
            return "0";
        case Num1Key:
            return "1";
        case Num2Key:
            return "2";
        case Num3Key:
            return "3";
        case Num4Key:
            return "4";
        case Num5Key:
            return "5";
        case Num6Key:
            return "6";
        case Num7Key:
            return "7";
        case Num8Key:
            return "8";
        case Num9Key:
            return "9";

        case AKey:
            return "A";
        case BKey:
            return "B";
        case CKey:
            return "C";
        case DKey:
            return "D";
        case EKey:
            return "E";
        case FKey:
            return "F";
        case GKey:
            return "G";
        case HKey:
            return "H";
        case IKey:
            return "I";
        case JKey:
            return "J";
        case KKey:
            return "K";
        case LKey:
            return "L";
        case MKey:
            return "M";
        case NKey:
            return "N";
        case OKey:
            return "O";
        case PKey:
            return "P";
        case QKey:
            return "Q";
        case RKey:
            return "R";
        case SKey:
            return "S";
        case TKey:
            return "T";
        case UKey:
            return "U";
        case VKey:
            return "V";
        case WKey:
            return "W";
        case XKey:
            return "X";
        case YKey:
            return "Y";
        case ZKey:
            return "Z";

        case LSuperKey:
            return "LSuper";
        case RSuperKey:
            return "RSuper";
        case AppsKey:
            return "Apps";

        case SleepKey:
            return "Sleep";

        // Numberpad keys
        case Numpad0Key:
            return "Numpad0";
        case Numpad1Key:
            return "Numpad1";
        case Numpad2Key:
            return "Numpad2";
        case Numpad3Key:
            return "Numpad3";
        case Numpad4Key:
            return "Numpad4";
        case Numpad5Key:
            return "Numpad5";
        case Numpad6Key:
            return "Numpad6";
        case Numpad7Key:
            return "Numpad7";
        case Numpad8Key:
            return "Numpad8";
        case Numpad9Key:
            return "Numpad9";
        case MultiplyKey:
            return "NumpadMult";
        case AddKey:
            return "NumpadAdd";
        case SeparatorKey:
            return "NumpadSep";
        case SubtractKey:
            return "NumpadSub";
        case DecimalKey:
            return "NumpadDecimal";
        case DivideKey:
            return "NumpadDiv";

        case F1Key:
            return "F1";
        case F2Key:
            return "F2";
        case F3Key:
            return "F3";
        case F4Key:
            return "F4";
        case F5Key:
            return "F5";
        case F6Key:
            return "F6";
        case F7Key:
            return "F7";
        case F8Key:
            return "F8";
        case F9Key:
            return "F9";
        case F10Key:
            return "F10";
        case F11Key:
            return "F11";
        case F12Key:
            return "F12";
        case F13Key:
            return "F13";
        case F14Key:
            return "F14";
        case F15Key:
            return "F15";
        case F16Key:
            return "F16";
        case F17Key:
            return "F17";
        case F18Key:
            return "F18";
        case F19Key:
            return "F19";
        case F20Key:
            return "F20";
        case F21Key:
            return "F21";
        case F22Key:
            return "F22";
        case F23Key:
            return "F23";
        case F24Key:
            return "F24";

        case NumLockKey:
            return "NumLock";
        case ScrollKey:
            return "ScrollLock";
        case NumpadEqualKey:
            return "NumpadEqual";

        case LShiftKey:
            return "LShift";
        case RShiftKey:
            return "RShift";
        case LControlKey:
            return "LCtrl";
        case RControlKey:
            return "RCtrl";
        case LAltKey:
            return "LAlt";
        case RAltKey:
            return "RAlt";

        case SemicolonKey:
            return ";";

        case ApostropheKey:
            return "'";
        case EqualKey:
            return "=";
        case CommaKey:
            return ",";
        case MinusKey:
            return "-";
        case PeriodKey:
            return ".";
        case SlashKey:
            return "/";

        case GraveKey:
            return "`";

        case LBracketKey:
            return "[";
        case PipeKey:
            return "\\";
        case RBracketKey:
            return "]";

        default:
            return "undefined";
    }
}