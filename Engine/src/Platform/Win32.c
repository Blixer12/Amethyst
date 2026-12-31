#include "Platform.h"

// Windows State
#if FPLATFORM_WINDOWS

    #include "Core/Logger.h"
    #include "Core/Input.h"
    #include "Core/Event.h"
    #include "Core/FThread.h"
    #include "Core/FMutex.h"

    #include "Containers/Vector.h"

    #define WIN32_LEAN_AND_MEAN
    
    #define NOMINMAX
    #define NOIME
    #define NOSERVICE

    #define NOGDI
    #define NOMENUS
    #define NOHELP
    #define NOPROFILER
    #define NODRAWTEXT

    #include <Windows.h>
    #include <Windowsx.h> 
    #include <stdlib.h>
    #include <stdio.h>

    #define VK_USE_PLATFORM_WIN32_KHR
    #include "Renderer/Vulkan/VulkanDef.inl"

typedef struct PlatformState{
    HINSTANCE AppInstance;
    HWND MainWindow;
    VkSurfaceKHR Surface;
} PlatformState;

// Clock
static Float64 ClockFrequency;
static UInt64 StartTime;

static PlatformState* StatePtr;

LRESULT CALLBACK Win32ProcessMessage(HWND HWindow, UInt32 Message, WPARAM WordParam, LPARAM LongParam);

Bool8 PlatformSystemStartup(UInt64* MemoryRequirement, void* State, const char* WindowName, Int32 X, Int32 Y, Int32 Width, Int32 Height)
{
    *MemoryRequirement = sizeof(PlatformState);
    if (State == 0) {
        return true;
    }

    StatePtr = State;
    StatePtr->AppInstance = GetModuleHandleA(0);

    HICON WindowIcon = LoadIcon(StatePtr->AppInstance, IDI_APPLICATION);
    WNDCLASSA WindowClass = {0};

    WindowClass.style = CS_DBLCLKS;  
    WindowClass.lpfnWndProc = Win32ProcessMessage;
    WindowClass.cbClsExtra = 0;
    WindowClass.cbWndExtra = 0;
    WindowClass.hInstance = StatePtr->AppInstance;
    WindowClass.hIcon = WindowIcon;
    WindowClass.hCursor = LoadCursor(NULL, IDC_ARROW);  
    WindowClass.hbrBackground = NULL;                  
    WindowClass.lpszClassName = "AmethystWindowClass";

    if (!RegisterClassA(&WindowClass))
    {
        MessageBoxA(0, "Window Failed to Register", "Error!", MB_ICONEXCLAMATION | MB_OK);
        return false;
    }

    UInt32 ClientX = X;
    UInt32 ClientY = Y;
    UInt32 ClientWidth = Width;
    UInt32 ClientHeight = Height;

    UInt32 WindowX = ClientX;
    UInt32 WindowY = ClientY;
    UInt32 WindowWidth = ClientWidth;
    UInt32 WindowHeight = ClientHeight;

    UInt32 WindowStyle = WS_OVERLAPPED | WS_SYSMENU | WS_CAPTION;
    UInt32 WindowExStyle = WS_EX_APPWINDOW;

    WindowStyle |= WS_MAXIMIZEBOX;
    WindowStyle |= WS_MINIMIZEBOX;
    WindowStyle |= WS_THICKFRAME;

    RECT Border = {0, 0, 0, 0};
    AdjustWindowRectEx(&Border, WindowStyle, false, WindowExStyle);

    WindowWidth += (Border.right - Border.left);
    WindowHeight += (Border.bottom - Border.top);

        HWND Handle = CreateWindowExA(
            WindowExStyle, "AmethystWindowClass", WindowName,
            WindowStyle, WindowX, WindowY, WindowWidth, WindowHeight,
            0, 0, StatePtr->AppInstance, 0);

    if (Handle == 0) {

        MessageBoxA(NULL, "Wndow Failed to Create", "Error!", MB_ICONEXCLAMATION | MB_OK);

        FLFATAL("Window creation failed!");
        return false;

    } else {

        StatePtr->MainWindow = Handle;

    }

    Bool8 ShouldActivate = true; // TODO: if the window should not accept input, this should be false.
    Int32 ShowWindowCommandFlags = ShouldActivate ? SW_SHOW : SW_SHOWNOACTIVATE;

    // If initially minimized, use SW_MINIMIZE : SW_SHOWMINNOACTIVE;
    // If initially maximized, use SW_SHOWMAXIMIZED : SW_MAXIMIZE
    ShowWindow(StatePtr->MainWindow, ShowWindowCommandFlags);

    LARGE_INTEGER Frequency;
    QueryPerformanceFrequency(&Frequency);
    ClockFrequency = 1.0 / (Float64)Frequency.QuadPart;

    LARGE_INTEGER Counter;
    QueryPerformanceCounter(&Counter);
    StartTime = (UInt64)Counter.QuadPart;

    return true;

}

void PlatformSystemShutdown(void* State)
{
    (void)State;
    if (StatePtr->MainWindow)
    {
        DestroyWindow(StatePtr->MainWindow);
        StatePtr->MainWindow = 0;
    }
}

Bool8 PlatformPollEvents()
{
    MSG Message;
    while (PeekMessageA(&Message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&Message);
        DispatchMessageA(&Message);
    }

    return true;
}

void* PlatformAllocate(UInt64 Size, Bool8 Aligned)
{
    (void)Aligned;
    return malloc(Size);
}

void PlatformFree(void* Block, Bool8 Aligned)
{
    (void)Aligned;
    free(Block);
}

void* PlatformZeroMemory(void* Block, UInt64 Size)
{
    return memset(Block, 0, Size);
}

void* PlatformCopyMemory(void* Dest, const void* Source, UInt64 Size)
{
    return memcpy (Dest, Source, Size);
}
void* PlatformSetMemory(void* Dest, Int32 Value, UInt64 Size)
{
    return memset(Dest, Value, Size);
}

void PlatformConsoleWrite(const char* Message, UInt8 Color)
{
    HANDLE ConsoleHandle = GetStdHandle(STD_OUTPUT_HANDLE);
    // FATAL,ERROR,WARN,INFO,DEBUG,TRACE
    static UInt8 Levels[6] = {12, 4, 6, 7, 10, 11};
    SetConsoleTextAttribute(ConsoleHandle, Levels[Color]);

    static const char* AnsiColors[6] = {
        "\033[91m",      // 12 -> Bright Red (Fatal)
        "\033[31m",      // ERROR: Direct Bright Red
        "\033[93m",      // WARN:  Direct Bright Yellow
        "\033[37m",      // INFO:  Standard White
        "\033[92m",      // DEBUG: Direct Bright Green
        "\033[96m"       // TRACE: Direct Bright Cyan
    };

    static constexpr UInt32 MessageLength = 32768;
    static char DebuggerMessage[MessageLength];

    const char* LineStart = Message;
    const char* LineEnd = 0;

    while (*LineStart != '\0') {
        LineEnd = strchr(LineStart, '\n');
        if (LineEnd) {
            // Found a newline, print up to the newline with the coloring sequence attached
            int ComponentLength = (int)(LineEnd - LineStart);
            snprintf(DebuggerMessage, sizeof(DebuggerMessage), "%s%.*s\033[0m\n", AnsiColors[Color], ComponentLength, LineStart);
            OutputDebugStringA(DebuggerMessage);
            LineStart = LineEnd + 1; // Slide forward past the newline character
        } else {
            // No more newlines left, print the tail end residue of the string
            snprintf(DebuggerMessage, sizeof(DebuggerMessage), "%s%s\033[0m", AnsiColors[Color], LineStart);
            OutputDebugStringA(DebuggerMessage);
            break;
        }
    }

    UInt64 Length = strlen(Message);
    DWORD BytesWritten = 0;
    WriteConsoleA(GetStdHandle(STD_OUTPUT_HANDLE), Message, (DWORD)Length, &BytesWritten, 0);
}

void PlatformConsoleWriteError(const char* Message, UInt8 Color)
{
    HANDLE ConsoleHandle = GetStdHandle(STD_ERROR_HANDLE);
    // FATAL,ERROR,WARN,INFO,DEBUG,TRACE
    static UInt8 Levels[6] = {12, 4, 6, 7, 10, 11};
    SetConsoleTextAttribute(ConsoleHandle, Levels[Color]);

    static const char* AnsiColors[6] = {
        "\033[91m", // 12 -> Bright Red (Fatal)
        "\033[31m",      // ERROR: Direct Bright Red
        "\033[93m",      // WARN:  Direct Bright Yellow
        "\033[37m",      // INFO:  Standard White
        "\033[92m",      // DEBUG: Direct Bright Green
        "\033[96m"       // TRACE: Direct Bright Cyan
    };

    constexpr UInt32 MessageLength = 32768;
    static char DebuggerMessage[MessageLength];

    const char* LineStart = Message;
    const char* LineEnd = 0;

    while (*LineStart != '\0') {
        LineEnd = strchr(LineStart, '\n');
        if (LineEnd) {
            int ComponentLength = (int)(LineEnd - LineStart);
            snprintf(DebuggerMessage, sizeof(DebuggerMessage), "%s%.*s\033[0m\n", AnsiColors[Color], ComponentLength, LineStart);
            OutputDebugStringA(DebuggerMessage);
            LineStart = LineEnd + 1;
        } else {
            snprintf(DebuggerMessage, sizeof(DebuggerMessage), "%s%s\033[0m", AnsiColors[Color], LineStart);
            OutputDebugStringA(DebuggerMessage);
            break;
        }
    }

    UInt64 Length = strlen(Message);
    DWORD BytesWritten = 0;
    WriteConsoleA(GetStdHandle(STD_ERROR_HANDLE), Message, (DWORD)Length, &BytesWritten, 0);
}

Float64 PlatformGetAbsoluteTime()
{
    LARGE_INTEGER CurrentTime;
    QueryPerformanceCounter(&CurrentTime);
    return (Float64)CurrentTime.QuadPart* ClockFrequency;
}

void PlatformSleep(UInt64 Miliseconds)
{
    Sleep((DWORD)Miliseconds);
}

Int32 PlatformGetProcessorCount() {
    SYSTEM_INFO SysInfo;
    GetSystemInfo(&SysInfo);
    FLINFO("%i processor cores detected.", SysInfo.dwNumberOfProcessors);
    return (Int32)SysInfo.dwNumberOfProcessors;
}

// NOTE: Begin threads
Bool8 FThreadCreate(PFNThreadStart StartFunctionPtr, void* Params, Bool8 AutoDetach, FThread* OutThread) {
    if (!StartFunctionPtr || !OutThread) {
        return false;
    }

    OutThread->InternalData = CreateThread(
        0,
        0,                                           // Default stack size
        (LPTHREAD_START_ROUTINE)StartFunctionPtr,  // function ptr
        Params,                                      // param to pass to thread
        0,
        (DWORD*)&OutThread->ThreadId);
    FLDEBUG("Starting process on thread id: %#x", OutThread->ThreadId);
    if (!OutThread->InternalData) {
        return false;
    }
    if (AutoDetach) {
        CloseHandle(OutThread->InternalData);
        OutThread->InternalData = 0;
    }
    return true;
}

void FThreadDestroy(FThread* Thread) {
    if (Thread && Thread->InternalData) {
        DWORD ExitCode;
        GetExitCodeThread(Thread->InternalData, &ExitCode);
        // if (ExitCode == STILL_ACTIVE) {
        //     TerminateThread(Thread->InternalData, 0);  // 0 = failure
        // }
        CloseHandle((HANDLE)Thread->InternalData);
        Thread->InternalData = 0;
        Thread->ThreadId = 0;
    }
}

void FThreadDetach(FThread* Thread) {
    if (Thread && Thread->InternalData) {
        CloseHandle(Thread->InternalData);
        Thread->InternalData = 0;
    }
}

void FThreadCancel(FThread* Thread) {
    if (Thread && Thread->InternalData) {
        TerminateThread(Thread->InternalData, 0);
        CloseHandle((HANDLE)Thread->InternalData);
        Thread->InternalData = 0;
        Thread->ThreadId = 0;
    }
}

Bool8 FThreadIsActive(FThread* Thread) {
    if (Thread && Thread->InternalData) {
        DWORD ExitCode = WaitForSingleObject(Thread->InternalData, 0);
        if (ExitCode == WAIT_TIMEOUT) {
            return true;
        }
    }
    return false;
}

void FThreadSleep(FThread* Thread, UInt64 Ms) {
    (void)Thread;
    PlatformSleep(Ms);
}

UInt64 GetThreadID() {
    return (UInt64)GetCurrentThreadId();
}

// NOTE: End threads.

// NOTE: Begin mutexes
Bool8 FMutexCreate(FMutex* OutMutex) {
    if (!OutMutex) {
        return false;
    }

    OutMutex->InternalData = CreateMutex(0, 0, 0);
    if (!OutMutex->InternalData) {
        FLERROR("Unable to create mutex.");
        return false;
    }
    // FLTRACE("Created mutex.");
    return true;
}

void FMutexDestroy(FMutex* Mutex) {
    if (Mutex && Mutex->InternalData) {
        CloseHandle(Mutex->InternalData);
        // FLTRACE("Destroyed mutex.");
        Mutex->InternalData = 0;
    }
}

Bool8 FMutexLock(FMutex* Mutex) {
    if (!Mutex || !Mutex->InternalData) {
        return false;
    }

    DWORD Result = WaitForSingleObject(Mutex->InternalData, INFINITE);
    switch (Result) {
        // The thread got ownership of the mutex
        case WAIT_OBJECT_0:
            // FLTRACE("Mutex locked.");
            return true;

        // The thread got ownership of an abandoned mutex.
        case WAIT_ABANDONED:
            FLERROR("Mutex lock failed.");
            return false;

        default:
            FLERROR("Mutex wait failed with error code: %lu", Result);
            return false;
    }
}

Bool8 FMutexUnlock(FMutex* Mutex) {
    if (!Mutex || !Mutex->InternalData) {
        return false;
    }
    Int32 Result = ReleaseMutex(Mutex->InternalData);
    // FLTRACE("Mutex unlocked.");
    return Result != 0;  // 0 is a failure
}

// NOTE: End mutexes.

void PlatformGetRequiredExtensions(const char*** ExtensionsVector)
{
    VectorAppend(*ExtensionsVector, &"VK_KHR_win32_surface");
}

// Surface creation for Vulkan
Bool8 PlatformCreateVulkanSurface(VulkanContext *Context) {

    if (!StatePtr) {
        return false;
    }

    VkWin32SurfaceCreateInfoKHR CreateInfo = {0};
    CreateInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    CreateInfo.pNext = 0;
    CreateInfo.hinstance = StatePtr->AppInstance;
    CreateInfo.hwnd = StatePtr->MainWindow;

    VkResult Result = vkCreateWin32SurfaceKHR(Context->Instance, &CreateInfo, Context->Allocator, &StatePtr->Surface);
    if (Result != VK_SUCCESS) {
        FLFATAL("Vulkan surface creation failed.");
        return false;
    }

    Context->Surface = StatePtr->Surface;
    return true;
}

LRESULT CALLBACK Win32ProcessMessage(HWND HWindow, UInt32 Message, WPARAM WordParam, LPARAM LongParam)
{
    switch(Message)
    {
            case WM_ERASEBKGND:
            // Notify the OS that erasing will be handled by the application to prevent flicker.
            return 1; 

            case WM_CLOSE:
                EventContext Data = {0};
                EventFire(EVENT_APPLICATION_QUIT, 0, Data);
                return true;

            case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

            case WM_SIZE: // Also runs on window creation since you "resize" a window from 0, 0 to something like 1280/730
            {
                RECT ClientRect;
                GetClientRect(HWindow, &ClientRect);
                UInt32 Width = (UInt32)(ClientRect.right - ClientRect.left);
                UInt32 Height = (UInt32)(ClientRect.bottom - ClientRect.top);

                EventContext Context;
                Context.Data.UInt16[0] = (UInt16)Width;
                Context.Data.UInt16[1] = (UInt16)Height;
                EventFire(EVENT_RESIZED, 0, Context);

            } break;

            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_KEYUP:
            case WM_SYSKEYUP:
            {
                // Key Pressed/Released
                Bool8 Pressed = (Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN);
                Keys Key = (Keys)WordParam;

                Bool8 IsExtended = (HIWORD(LongParam) & KF_EXTENDED) == KF_EXTENDED;
                UInt32 ScanCode = (HIWORD(LongParam) & 0xFF);

                switch (WordParam)
                {
                    case VK_MENU:
                    {
                        Key = IsExtended ? RAltKey : LAltKey;
                        break;
                    }
                
                    case VK_CONTROL:
                    {
                        Key = IsExtended ? RControlKey : LControlKey;
                        break;
                    }
                
                    case VK_SHIFT:
                    {
                        UInt32 MapResult = MapVirtualKey(ScanCode, MAPVK_VSC_TO_VK_EX);
                        Key = (MapResult == VK_RSHIFT) ? RShiftKey : LShiftKey;
                        break;
                    }
                }
            
            InputProcessKey(Key, Pressed);

            } break;

            case WM_MOUSEMOVE:
            {
                // Mouse move
                Int32 XPosition = GET_X_LPARAM(LongParam);
                Int32 YPosition = GET_Y_LPARAM(LongParam);

                InputProcessMouseMove((Int16)XPosition, (Int16)YPosition);

            } break;

            case WM_MOUSEWHEEL:
            {
                Int32 WheelDelta = GET_WHEEL_DELTA_WPARAM(WordParam);
                if (WheelDelta != 0) 
                {
                    // Flatten the input to an OS-independent (-1, 1)
                    WheelDelta = (WheelDelta < 0) ? -1 : 1;
                    InputProcessMouseWheel((Int8)WheelDelta);
                }

            } break;

            case WM_LBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_XBUTTONDOWN:
            case WM_LBUTTONUP:
            case WM_MBUTTONUP:
            case WM_RBUTTONUP:
            case WM_XBUTTONUP:
            {
                Bool8 Pressed = (Message == WM_LBUTTONDOWN || Message == WM_MBUTTONDOWN || Message == WM_RBUTTONDOWN || Message == WM_XBUTTONDOWN);
                MouseButtons MouseButton = ButtonCount;

                switch (Message)
                {
                    case WM_LBUTTONDOWN:
                    case WM_LBUTTONUP:
                        MouseButton = MouseButtonLeft;
                        break;

                    case WM_MBUTTONDOWN:
                    case WM_MBUTTONUP:
                        MouseButton = MouseButtonMiddle;
                        break;

                    case WM_RBUTTONDOWN:
                    case WM_RBUTTONUP:
                        MouseButton = MouseButtonRight;
                        break;
                    case WM_XBUTTONDOWN:
                    case WM_XBUTTONUP:
                    {
                        // XBUTTON1 is usually "Back", XBUTTON2 is usually "Forward"
                        UInt16 WindowsXButton = GET_XBUTTON_WPARAM(WordParam);
                        if (WindowsXButton == XBUTTON1) {
                            MouseButton = MouseButtonBackwards;
                        } else if (WindowsXButton == XBUTTON2) {
                            MouseButton = MouseButtonForward;
                        }
                        break;
                    }
                }

                if (MouseButton != ButtonCount)
                {
                    InputProcessMouseButton(MouseButton, Pressed);
                }

            } break;
    }

    return DefWindowProcA(HWindow, Message, WordParam, LongParam);
}

#endif //FPLATFORM_WINDOWS