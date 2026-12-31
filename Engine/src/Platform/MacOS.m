#include "Platform/Platform.h"

#if FPLATFORM_APPLE

#include "Core/Logger.h"
#include "Core/Event.h"
#include "Core/Input.h"
#include "Core/FThread.h"
#include "Core/FMutex.h"

#include "Containers/Vector.h"

#include <mach/mach_time.h>
#include <crt_externs.h>

#import <Foundation/Foundation.h>
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>

#include <pthread.h>
#include <errno.h>        // For error reporting

// For surface creation
#define VK_USE_PLATFORM_METAL_EXT
#include <vulkan/vulkan.h>
#include "Renderer/Vulkan/VulkanDef.inl"

@class ApplicationDelegate;
@class WindowDelegate;
@class ContentView;

typedef struct PlatformState {
    ApplicationDelegate* AppDelegate;
    WindowDelegate* WndDelegate;
    NSWindow* Window;
    ContentView* View;
    CAMetalLayer* Layer;
    VkSurfaceKHR Surface;
    Bool8 QuitFlagged;
    UInt8 ModifierKeyStates;
} PlatformState;

enum MacOSModifierKeys {
    MACOS_MODIFIER_KEY_LSHIFT = 0x01,
    MACOS_MODIFIER_KEY_RSHIFT = 0x02,
    MACOS_MODIFIER_KEY_LCTRL = 0x04,
    MACOS_MODIFIER_KEY_RCTRL = 0x08,
    MACOS_MODIFIER_KEY_LOPTION = 0x10,
    MACOS_MODIFIER_KEY_ROPTION = 0x20,
    MACOS_MODIFIER_KEY_LCOMMAND = 0x40,
    MACOS_MODIFIER_KEY_RCOMMAND = 0x80
} MacOSModifierKeys;

static PlatformState* StatePtr;

// Key translation
Keys TranslateKeycode(UInt32 NSKeycode);
// Modifier key handling
void HandleModifierKeys(UInt32 NSKeycode, UInt32 ModifierFlags);

@interface WindowDelegate : NSObject <NSWindowDelegate> {
    PlatformState* State;
}

- (instancetype)initWithState:(PlatformState*)InitState;

@end // WindowDelegate

@interface ContentView : NSView <NSTextInputClient> {
    NSWindow* Window;
    NSTrackingArea* TrackingArea;
    NSMutableAttributedString* MarkedText;
}

- (instancetype)initWithWindow:(NSWindow*)InitWindow;

@end // ContentView

@implementation ContentView

- (instancetype)initWithWindow:(NSWindow*)InitWindow {
    self = [super init];
    if (self != nil) {
        Window = InitWindow;
    }

    return self;
}

- (BOOL)canBecomeKeyView {
    return YES;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (BOOL)wantsUpdateLayer {
    return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)Event {
    return YES;
}

- (void)mouseDown:(NSEvent*)Event {
    InputProcessMouseButton(MouseButtonLeft, true);
}

- (void)mouseDragged:(NSEvent*)Event {
    // Equivalent to moving the mouse for now
    [self mouseMoved:Event];
}

- (void)mouseUp:(NSEvent*)Event {
    InputProcessMouseButton(MouseButtonLeft, false);
}

- (void)mouseMoved:(NSEvent*)Event {
    const NSPoint Position = [Event locationInWindow];

    // Need to invert Y on macOS, since origin is bottom-left.
    // Also need to scale the mouse position by the device pixel ratio so screen lookups are correct.
    NSSize WindowSize = StatePtr->Layer.drawableSize;
    Int16 x = Position.x * StatePtr->Layer.contentsScale;
    Int16 y = WindowSize.height - (Position.y * StatePtr->Layer.contentsScale);

    InputProcessMouseMove(x, y);
}

- (void)rightMouseDown:(NSEvent*)Event {
    InputProcessMouseButton(MouseButtonRight, true);
}

- (void)rightMouseDragged:(NSEvent*)Event {
    // Equivalent to moving the mouse for now
    [self mouseMoved:Event];
}

- (void)rightMouseUp:(NSEvent*)Event {
    InputProcessMouseButton(MouseButtonRight, false);
}

- (void)otherMouseDown:(NSEvent*)Event {
    // Interpreted as middle click
    InputProcessMouseButton(MouseButtonMiddle, true);
}

- (void)otherMouseDragged:(NSEvent*)Event {
    // Equivalent to moving the mouse for now
    [self mouseMoved:Event];
}

- (void)otherMouseUp:(NSEvent*)Event {
    // Interpreted as middle click
    InputProcessMouseButton(MouseButtonMiddle, false);
}

// Handle modifier keys since they are only registered via modifier flags being set/unset.
- (void)flagsChanged:(NSEvent*)Event {
    HandleModifierKeys([Event keyCode], [Event modifierFlags]);
}

- (void)keyDown:(NSEvent*)Event {
    Keys Key = TranslateKeycode((UInt32)[Event keyCode]);

    InputProcessKey(Key, true);

    // [self interpretKeyEvents:@[Event]];
}

- (void)keyUp:(NSEvent*)Event {
    Keys Key = TranslateKeycode((UInt32)[Event keyCode]);

    InputProcessKey(Key, false);
}

- (void)scrollWheel:(NSEvent*)Event {
    InputProcessMouseWheel((Int8)[Event scrollingDeltaY]);
}

- (void)insertText:(id)String replacementRange:(NSRange)ReplacementRange {}

- (void)setMarkedText:(id)String selectedRange:(NSRange)SelectedRange replacementRange:(NSRange)ReplacementRange {}

- (void)unmarkText {}

// Defines a constant for empty ranges in NSTextInputClient
static const NSRange FEmptyRange = { NSNotFound, 0 };

- (NSRange)selectedRange { return FEmptyRange; }

- (NSRange)markedRange { return FEmptyRange; }

- (BOOL)hasMarkedText { return false; }

- (nullable NSAttributedString*)attributedSubstringForProposedRange:(NSRange)Range actualRange:(nullable NSRangePointer)ActualRange { return nil; }

- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText { return [NSArray array]; }

- (NSRect)firstRectForCharacterRange:(NSRange)Range actualRange:(nullable NSRangePointer)ActualRange { return NSMakeRect(0, 0, 0, 0); }

- (NSUInteger)characterIndexForPoint:(NSPoint)Point { return 0; }

@end // ContentView

@interface ApplicationDelegate : NSObject <NSApplicationDelegate> {}

@end // ApplicationDelegate

@implementation ApplicationDelegate

- (void)applicationDidFinishLaunching:(NSNotification*)Notification {
    // Posting an empty event at start
    @autoreleasepool {

    NSEvent* Event = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                        location:NSMakePoint(0, 0)
                                   modifierFlags:0
                                       timestamp:0
                                    windowNumber:0
                                         context:nil
                                         subtype:0
                                           data1:0
                                           data2:0];
    [NSApp postEvent:Event atStart:YES];

    } // autoreleasepool

    [NSApp stop:nil];
}

@end // ApplicationDelegate

/**
 * WindowDelegate implementation
 */
@implementation WindowDelegate

- (instancetype)initWithState:(PlatformState*)InitState {
    self = [super init];

    if (self != nil) {
        State = InitState;
        StatePtr->QuitFlagged = false;
    }

    return self;
}

- (BOOL)windowShouldClose:(id)Sender {
    StatePtr->QuitFlagged = true;

    EventContext Data = {0};
    EventFire(EVENT_APPLICATION_QUIT, 0, Data);

    return YES;
}

- (void)windowDidResize:(NSNotification*)Notification {
    EventContext Context = {0};
    CGSize ViewSize = StatePtr->View.bounds.size;
    NSSize NewDrawableSize = [StatePtr->View convertSizeToBacking:ViewSize];
    StatePtr->Layer.drawableSize = NewDrawableSize;
    StatePtr->Layer.contentsScale = StatePtr->View.window.backingScaleFactor;

    Context.Data.UInt16[0] = (UInt16)NewDrawableSize.width;
    Context.Data.UInt16[1] = (UInt16)NewDrawableSize.height;
    EventFire(EVENT_RESIZED, 0, Context);
}

- (void)windowDidMiniaturize:(NSNotification*)Notification {
    // Send a size of 0, which tells the application it was minimized.
    EventContext Context = {0};
    Context.Data.UInt16[0] = 0;
    Context.Data.UInt16[1] = 0;
    EventFire(EVENT_RESIZED, 0, Context);

    [StatePtr->Window miniaturize:nil];
}

- (void)windowDidDeminiaturize:(NSNotification*)Notification {
    EventContext Context = {0};
    CGSize ViewSize = StatePtr->View.bounds.size;
    NSSize NewDrawableSize = [StatePtr->View convertSizeToBacking:ViewSize];
    StatePtr->Layer.drawableSize = NewDrawableSize;
    StatePtr->Layer.contentsScale = StatePtr->View.window.backingScaleFactor;

    Context.Data.UInt16[0] = (UInt16)NewDrawableSize.width;
    Context.Data.UInt16[1] = (UInt16)NewDrawableSize.height;
    EventFire(EVENT_RESIZED, 0, Context);

    [StatePtr->Window deminiaturize:nil];
}

@end // WindowDelegate

Bool8 PlatformSystemStartup(
    UInt64* MemoryRequirement,
    void* State,
    const char* ApplicationName,
    Int32 X,
    Int32 Y,
    Int32 Width,
    Int32 Height) {
    *MemoryRequirement = sizeof(PlatformState);
    if (State == 0) {
        return true;
    }

    StatePtr = State;

    @autoreleasepool {

    [NSApplication sharedApplication];

    // App delegate creation
    StatePtr->AppDelegate = [[ApplicationDelegate alloc] init];
    if (!StatePtr->AppDelegate) {
        FLERROR("Failed to create application delegate");
        return false;
    }
    [NSApp setDelegate:StatePtr->AppDelegate];

    // Window delegate creation
    StatePtr->WndDelegate = [[WindowDelegate alloc] initWithState:State];
    if (!StatePtr->WndDelegate) {
        FLERROR("Failed to create window delegate");
        return false;
    }

    // Window creation
    StatePtr->Window = [[NSWindow alloc]
        initWithContentRect:NSMakeRect(X, Y, Width, Height)
        styleMask:NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered
        defer:NO];
    if (!StatePtr->Window) {
        FLERROR("Failed to create window");
        return false;
    }

    // View creation
    StatePtr->View = [[ContentView alloc] initWithWindow:StatePtr->Window];
    [StatePtr->View setWantsLayer:YES];

    // Layer creation
    StatePtr->Layer = [CAMetalLayer layer];
    if (!StatePtr->Layer) {
        FLERROR("Failed to create layer for view");
    }

    // Setting window properties
    [StatePtr->Window setLevel:NSNormalWindowLevel];
    [StatePtr->Window setContentView:StatePtr->View];
    [StatePtr->Window makeFirstResponder:StatePtr->View];
    [StatePtr->Window setTitle:@(ApplicationName)];
    [StatePtr->Window setDelegate:StatePtr->WndDelegate];
    [StatePtr->Window setAcceptsMouseMovedEvents:YES];
    [StatePtr->Window setRestorable:NO];

    if (![[NSRunningApplication currentApplication] isFinishedLaunching])
        [NSApp run];

    // Making the app a proper UI app since we're unbundled
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

    // Putting window in front on launch
    [NSApp activateIgnoringOtherApps:YES];
    [StatePtr->Window makeKeyAndOrderFront:nil];

    // Handle content scaling for various fidelity displays (i.e. Retina)
    StatePtr->Layer.bounds = StatePtr->View.bounds;
    // It's important to set the drawableSize to the actual backing pixels. When rendering
    // full-screen, we can skip the macOS compositor if the size matches the display size.
    StatePtr->Layer.drawableSize = [StatePtr->View convertSizeToBacking:StatePtr->View.bounds.size];

    // In its implementation of vkGetPhysicalDeviceSurfaceCapabilitiesKHR, MoltenVK takes into
    // consideration both the size (in points) of the bounds, and the contentsScale of the
    // CAMetalLayer from which the Vulkan surface was created.
    // See also https://github.com/KhronosGroup/MoltenVK/issues/428
    StatePtr->Layer.contentsScale = StatePtr->View.window.backingScaleFactor;
    FLDEBUG("contentScale: %f", StatePtr->Layer.contentsScale);

    [StatePtr->View setLayer:StatePtr->Layer];

    // This is set to NO by default, but is also important to ensure we can bypass the compositor
    // in full-screen mode
    // See "Direct to Display" http://metalkit.org/2017/06/30/introducing-metal-2.html.
    StatePtr->Layer.opaque = YES;

    // Fire off a resize event to make sure the framebuffer is the right size.
    // Again, this should be the actual backing framebuffer size (taking into account pixel density).
    EventContext Context = {0};
    Context.Data.UInt16[0] = (UInt16)StatePtr->Layer.drawableSize.width;
    Context.Data.UInt16[1] = (UInt16)StatePtr->Layer.drawableSize.height;
    EventFire(EVENT_RESIZED, 0, Context);

    return true;

    } // autoreleasepool
}

void PlatformSystemShutdown(void* PlatformStateParam) {
    if (StatePtr) {
    @autoreleasepool {

        [StatePtr->Window orderOut:nil];

        [StatePtr->Window setDelegate:nil];
        [StatePtr->WndDelegate release];

        [StatePtr->View release];
        StatePtr->View = nil;

        [StatePtr->Window close];
        StatePtr->Window = nil;

        [NSApp setDelegate:nil];
        [StatePtr->AppDelegate release];
        StatePtr->AppDelegate = nil;

        } // autoreleasepool
    }
    StatePtr = 0;
}

Bool8 PlatformPollEvents() {
    if (StatePtr) {
        @autoreleasepool {

        NSEvent* Event;

        for (;;) {
            Event = [NSApp
                nextEventMatchingMask:NSEventMaskAny
                untilDate:[NSDate distantPast]
                inMode:NSDefaultRunLoopMode
                dequeue:YES];

            if (!Event)
                break;

            [NSApp sendEvent:Event];
        }

        } // autoreleasepool

        return !StatePtr->QuitFlagged;
    }
    return true;
}

void* PlatformAllocate(UInt64 Size, Bool8 Aligned) {
    return malloc(Size);
}

void PlatformFree(void* Block, Bool8 Aligned) {
    free(Block);
}

void* PlatformZeroMemory(void* Block, UInt64 Size) {
    return memset(Block, 0, Size);
}

void* PlatformCopyMemory(void* Dest, const void* Source, UInt64 Size) {
    return memcpy(Dest, Source, Size);
}

void* PlatformSetMemory(void* Dest, Int32 Value, UInt64 Size) {
    return memset(Dest, Value, Size);
}

void PlatformConsoleWrite(const char* Message, UInt8 Color) {
    // FATAL,ERROR,WARN,INFO,DEBUG,TRACE
    const char* ColorStrings[] = {"91", "31", "93", "37", "92", "96"};
    printf("\033[%sm%s\033[0m", ColorStrings[Color], Message);
}

void PlatformConsoleWriteError(const char* Message, UInt8 Color) {
    // FATAL,ERROR,WARN,INFO,DEBUG,TRACE
    const char* ColorStrings[] = {"91", "31", "93", "37", "92", "96"};
    fprintf(stderr, "\033[%sm%s\033[0m", ColorStrings[Color], Message);
}

Float64 PlatformGetAbsoluteTime() {
    mach_timebase_info_data_t ClockTimebase;
    mach_timebase_info(&ClockTimebase);

    UInt64 MachAbsolute = mach_absolute_time();

    UInt64 Nanos = (Float64)(MachAbsolute * (UInt64)ClockTimebase.numer) / (Float64)ClockTimebase.denom;
    return Nanos / 1.0e9; // Convert to seconds
}

void PlatformSleep(UInt64 Ms) {
#if _POSIX_C_SOURCE >= 199309L
    struct timespec Ts;
    Ts.tv_sec = Ms / 1000;
    Ts.tv_nsec = (Ms % 1000) * 1000 * 1000;
    nanosleep(&Ts, 0);
#else
    if (Ms >= 1000) {
        sleep(Ms / 1000);
    }
    usleep((Ms % 1000) * 1000);
#endif
}

Int32 PlatformGetProcessorCount() {
    return [[NSProcessInfo processInfo] processorCount];
}

// NOTE: Begin threads.

Bool8 FThreadCreate(PFNThreadStart StartFunctionPtr, void* Params, Bool8 AutoDetach, FThread* OutThread) {
    if (!StartFunctionPtr) {
        return false;
    }

    // pthread_create uses a function pointer that returns void*, so cold-cast to this type.
    Int32 Result = pthread_create((pthread_t*)&OutThread->ThreadId, 0, (void* (*)(void*))StartFunctionPtr, Params);
    if (Result != 0) {
        switch (Result) {
            case EAGAIN:
                FLERROR("Failed to create thread: insufficient resources to create another thread.");
                return false;
            case EINVAL:
                FLERROR("Failed to create thread: invalid settings were passed in attributes.");
                return false;
            default:
                FLERROR("Failed to create thread: an unhandled error has occurred. errno=%i", Result);
                return false;
        }
    }
    FLDEBUG("Starting process on thread id: %#x", OutThread->ThreadId);

    // Only save off the handle if not auto-detaching.
    if (!AutoDetach) {
        OutThread->InternalData = PlatformAllocate(sizeof(UInt64), false);
        *(UInt64*)OutThread->InternalData = OutThread->ThreadId;
    } else {
        // If immediately detaching, make sure the operation is a success.
        Result = pthread_detach((pthread_t)OutThread->ThreadId);
        if (Result != 0) {
            switch (Result) {
                case EINVAL:
                    FLERROR("Failed to detach newly-created thread: thread is not a joinable thread.");
                    return false;
                case ESRCH:
                    FLERROR("Failed to detach newly-created thread: no thread with the id %#x could be found.", OutThread->ThreadId);
                    return false;
                default:
                    FLERROR("Failed to detach newly-created thread: an unknown error has occurred. errno=%i", Result);
                    return false;
            }
        }
    }

    return true;
}

void FThreadDestroy(FThread* Thread) {
    FThreadCancel(Thread);
}

void FThreadDetach(FThread* Thread) {
    if (Thread->InternalData) {
        Int32 Result = pthread_detach(*(pthread_t*)Thread->InternalData);
        if (Result != 0) {
            switch (Result) {
                case EINVAL:
                    FLERROR("Failed to detach thread: thread is not a joinable thread.");
                    break;
                case ESRCH:
                    FLERROR("Failed to detach thread: no thread with the id %#x could be found.", Thread->ThreadId);
                    break;
                default:
                    FLERROR("Failed to detach thread: an unknown error has occurred. errno=%i", Result);
                    break;
            }
        }
        PlatformFree(Thread->InternalData, false);
        Thread->InternalData = 0;
    }
}

void FThreadCancel(FThread* Thread) {
    if (Thread->InternalData) {
        Int32 Result = pthread_cancel(*(pthread_t*)Thread->InternalData);
        if (Result != 0) {
            switch (Result) {
                case ESRCH:
                    FLERROR("Failed to cancel thread: no thread with the id %#x could be found.", Thread->ThreadId);
                    break;
                default:
                    FLERROR("Failed to cancel thread: an unknown error has occurred. errno=%i", Result);
                    break;
            }
        }
        PlatformFree(Thread->InternalData, false);
        Thread->InternalData = 0;
        Thread->ThreadId = 0;
    }
}

Bool8 FThreadIsActive(FThread* Thread) {
    // TODO: Find a better way to verify this.
    return Thread->InternalData != 0;
}

void FThreadSleep(FThread* Thread, UInt64 Ms) {
    (void)Thread;
    PlatformSleep(Ms);
}

UInt64 GetThreadID() {
    return (UInt64)pthread_self();
}
// NOTE: End threads.


// NOTE: Begin mutexes
Bool8 FMutexCreate(FMutex* OutMutex) {
    if (!OutMutex) {
        return false;
    }

    // Initialize
    pthread_mutex_t Mutex;
    Int32 Result = pthread_mutex_init(&Mutex, 0);
    if (Result != 0) {
        FLERROR("Mutex creation failure!");
        return false;
    }

    // Save off the mutex handle.
    OutMutex->InternalData = PlatformAllocate(sizeof(pthread_mutex_t), false);
    *(pthread_mutex_t*)OutMutex->InternalData = Mutex;

    return true;
}

void FMutexDestroy(FMutex* Mutex) {
    if (Mutex && Mutex->InternalData) {
        Int32 Result = pthread_mutex_destroy((pthread_mutex_t*)Mutex->InternalData);
        switch (Result) {
            case 0:
                // FLTRACE("Mutex destroyed.");
                break;
            case EBUSY:
                FLERROR("Unable to destroy mutex: mutex is locked or referenced.");
                break;
            case EINVAL:
                FLERROR("Unable to destroy mutex: the value specified by mutex is invalid.");
                break;
            default:
                FLERROR("An unhandled error has occurred while destroying a mutex: errno=%i", Result);
                break;
        }

        PlatformFree(Mutex->InternalData, false);
        Mutex->InternalData = 0;
    }
}

Bool8 FMutexLock(FMutex* Mutex) {
    if (!Mutex || !Mutex->InternalData) {
        return false;
    }
    // Lock
    Int32 Result = pthread_mutex_lock((pthread_mutex_t*)Mutex->InternalData);
    switch (Result) {
        case 0:
            // Success, everything else is a failure.
            // FLTRACE("Obtained mutex lock.");
            return true;
        case EOWNERDEAD:
            FLERROR("Owning thread terminated while mutex still active.");
            return false;
        case EAGAIN:
            FLERROR("Unable to obtain mutex lock: the maximum number of recursive mutex locks has been reached.");
            return false;
        case EBUSY:
            FLERROR("Unable to obtain mutex lock: a mutex lock already exists.");
            return false;
        case EDEADLK:
            FLERROR("Unable to obtain mutex lock: a mutex deadlock was detected.");
            return false;
        default:
            FLERROR("An unhandled error has occurred while obtaining a mutex lock: errno=%i", Result);
            return false;
    }
}

Bool8 FMutexUnlock(FMutex* Mutex) {
    if (!Mutex) {
        return false;
    }
    if (Mutex->InternalData) {
        Int32 Result = pthread_mutex_unlock((pthread_mutex_t*)Mutex->InternalData);
        switch (Result) {
            case 0:
                // FLTRACE("Freed mutex lock.");
                return true;
            case EOWNERDEAD:
                FLERROR("Unable to unlock mutex: owning thread terminated while mutex still active.");
                return false;
            case EPERM:
                FLERROR("Unable to unlock mutex: mutex not owned by current thread.");
                return false;
            default:
                FLERROR("An unhandled error has occurred while unlocking a mutex lock: errno=%i", Result);
                return false;
        }
    }

    return false;
}
// NOTE: End mutexes

void PlatformGetRequiredExtensions(const char*** ExtensionsVector) {
    VectorAppend(*ExtensionsVector, &"VK_EXT_metal_surface");
    // Required for macos
    VectorAppend(*ExtensionsVector, &VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
}

Bool8 PlatformCreateVulkanSurface(VulkanContext* Context) {
    if (!StatePtr) {
        return false;
    }

    VkMetalSurfaceCreateInfoEXT CreateInfo = {};
    CreateInfo.sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT;
    CreateInfo.pLayer = StatePtr->Layer;

    VkResult Result = vkCreateMetalSurfaceEXT(
        Context->Instance,
        &CreateInfo,
        Context->Allocator,
        &StatePtr->Surface);
    if (Result != VK_SUCCESS) {
        FLFATAL("Vulkan surface creation failed.");
        return false;
    }

    Context->Surface = StatePtr->Surface;
    return true;
}

Keys TranslateKeycode(UInt32 NSKeycode) {
    // https://boredzo.org/blog/wp-content/uploads/2007/05/IMTx-virtual-keycodes.pdf
    // https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes
    switch (NSKeycode) {
        case 0x52:
            return Numpad0Key;
        case 0x53:
            return Numpad1Key;
        case 0x54:
            return Numpad2Key;
        case 0x55:
            return Numpad3Key;
        case 0x56:
            return Numpad4Key;
        case 0x57:
            return Numpad5Key;
        case 0x58:
            return Numpad6Key;
        case 0x59:
            return Numpad7Key;
        case 0x5B:
            return Numpad8Key;
        case 0x5C:
            return Numpad9Key;

        case 0x12:
            return Num1Key;
        case 0x13:
            return Num2Key;
        case 0x14:
            return Num3Key;
        case 0x15:
            return Num4Key;
        case 0x17:
            return Num5Key;
        case 0x16:
            return Num6Key;
        case 0x1A:
            return Num7Key;
        case 0x1C:
            return Num8Key;
        case 0x19:
            return Num9Key;
        case 0x1D:
            return Num0Key;

        case 0x00:
            return AKey;
        case 0x0B:
            return BKey;
        case 0x08:
            return CKey;
        case 0x02:
            return DKey;
        case 0x0E:
            return EKey;
        case 0x03:
            return FKey;
        case 0x05:
            return GKey;
        case 0x04:
            return HKey;
        case 0x22:
            return IKey;
        case 0x26:
            return JKey;
        case 0x28:
            return KKey;
        case 0x25:
            return LKey;
        case 0x2E:
            return MKey;
        case 0x2D:
            return NKey;
        case 0x1F:
            return OKey;
        case 0x23:
            return PKey;
        case 0x0C:
            return QKey;
        case 0x0F:
            return RKey;
        case 0x01:
            return SKey;
        case 0x11:
            return TKey;
        case 0x20:
            return UKey;
        case 0x09:
            return VKey;
        case 0x0D:
            return WKey;
        case 0x07:
            return XKey;
        case 0x10:
            return YKey;
        case 0x06:
            return ZKey;

        case 0x27:
            return ApostropheKey;
        case 0x2A:
            return BackslashKey;
        case 0x2B:
            return CommaKey;
        case 0x18:
            return EqualKey; // Equal/Plus
        case 0x32:
            return GraveKey;
        case 0x21:
            return LBracketKey;
        case 0x1B:
            return MinusKey;
        case 0x2F:
            return PeriodKey;
        case 0x1E:
            return RBracketKey;
        case 0x29:
            return SemicolonKey;
        case 0x2C:
            return SlashKey;
        case 0x0A:
            return KeysCount; // ?

        case 0x33:
            return BackspaceKey;
        case 0x39:
            return CapitalKey;
        case 0x75:
            return DeleteKey;
        case 0x7D:
            return DownKey;
        case 0x77:
            return EndKey;
        case 0x24:
            return EnterKey;
        case 0x35:
            return EscapeKey;
        case 0x7A:
            return F1Key;
        case 0x78:
            return F2Key;
        case 0x63:
            return F3Key;
        case 0x76:
            return F4Key;
        case 0x60:
            return F5Key;
        case 0x61:
            return F6Key;
        case 0x62:
            return F7Key;
        case 0x64:
            return F8Key;
        case 0x65:
            return F9Key;
        case 0x6D:
            return F10Key;
        case 0x67:
            return F11Key;
        case 0x6F:
            return F12Key;
        case 0x69:
            return PrintKey;
        case 0x6B:
            return F14Key;
        case 0x71:
            return F15Key;
        case 0x6A:
            return F16Key;
        case 0x40:
            return F17Key;
        case 0x4F:
            return F18Key;
        case 0x50:
            return F19Key;
        case 0x5A:
            return F20Key;
        case 0x73:
            return HomeKey;
        case 0x72:
            return InsertKey;
        case 0x7B:
            return LeftKey;
        case 0x3A:
            return LAltKey;
        case 0x3B:
            return LControlKey;
        case 0x38:
            return LShiftKey;
        case 0x37:
            return LSuperKey;
        case 0x6E:
            return KeysCount; // Menu
        case 0x47:
            return NumLockKey;
        case 0x79:
            return KeysCount; // Page down
        case 0x74:
            return KeysCount; // Page up
        case 0x7C:
            return RightKey;
        case 0x3D:
            return RAltKey;
        case 0x3E:
            return RControlKey;
        case 0x3C:
            return RShiftKey;
        case 0x36:
            return RSuperKey;
        case 0x31:
            return SpaceKey;
        case 0x30:
            return TabKey;
        case 0x7E:
            return UpKey;

        case 0x45:
            return AddKey;
        case 0x41:
            return DecimalKey;
        case 0x4B:
            return DivideKey;
        case 0x4C:
            return EnterKey;
        case 0x51:
            return NumpadEqualKey;
        case 0x43:
            return MultiplyKey;
        case 0x4E:
            return SubtractKey;

        default:
            return KeysCount;
    }
}

// Bit masks for left and right versions of these keys.
#define MACOS_LSHIFT_MASK (1 << 1)
#define MACOS_RSHIFT_MASK (1 << 2)
#define MACOS_LCTRL_MASK (1 << 0)
#define MACOS_RCTRL_MASK (1 << 13)
#define MACOS_LCOMMAND_MASK (1 << 3)
#define MACOS_RCOMMAND_MASK (1 << 4)
#define MACOS_LALT_MASK (1 << 5)
#define MACOS_RALT_MASK (1 << 6)

void HandleModifierKey(
    UInt32 NSKeycode,
    UInt32 NSKeyMask,
    UInt32 NSLKeycode,
    UInt32 NSRKeycode,
    UInt32 KLKeycode,
    UInt32 KRKeycode,
    UInt32 ModifierFlags,
    UInt32 LMod,
    UInt32 RMod,
    UInt32 LMask,
    UInt32 RMask) {
    if (ModifierFlags & NSKeyMask) {
        // Check left variant
        if (ModifierFlags & LMask) {
            if (!(StatePtr->ModifierKeyStates & LMod)) {
                StatePtr->ModifierKeyStates |= LMod;
                // Report the keypress
                InputProcessKey(KLKeycode, true);
            }
        }

        // Check right variant
        if (ModifierFlags & RMask) {
            if (!(StatePtr->ModifierKeyStates & RMod)) {
                StatePtr->ModifierKeyStates |= RMod;
                // Report the keypress
                InputProcessKey(KRKeycode, true);
            }
        }
    } else {
        if (NSKeycode == NSLKeycode) {
            if (StatePtr->ModifierKeyStates & LMod) {
                StatePtr->ModifierKeyStates &= ~(LMod);
                // Report the release.
                InputProcessKey(KLKeycode, false);
            }
        }

        if (NSKeycode == NSRKeycode) {
            if (StatePtr->ModifierKeyStates & RMod) {
                StatePtr->ModifierKeyStates &= ~(RMod);
                // Report the release.
                InputProcessKey(KRKeycode, false);
            }
        }
    }
}

void HandleModifierKeys(UInt32 NSKeycode, UInt32 ModifierFlags) {
    // Shift
    HandleModifierKey(
        NSKeycode,
        NSEventModifierFlagShift,
        0x38,
        0x3C,
        LShiftKey,
        RShiftKey,
        ModifierFlags,
        MACOS_MODIFIER_KEY_LSHIFT,
        MACOS_MODIFIER_KEY_RSHIFT,
        MACOS_LSHIFT_MASK,
        MACOS_RSHIFT_MASK);

    FLTRACE("modifier flags keycode: %u", NSKeycode);

    // Ctrl
    HandleModifierKey(
        NSKeycode,
        NSEventModifierFlagControl,
        0x3B,
        0x3E,
        LControlKey,
        RControlKey,
        ModifierFlags,
        MACOS_MODIFIER_KEY_LCTRL,
        MACOS_MODIFIER_KEY_RCTRL,
        MACOS_LCTRL_MASK,
        MACOS_RCTRL_MASK);

    // Alt/Option
    HandleModifierKey(
        NSKeycode,
        NSEventModifierFlagOption,
        0x3A,
        0x3D,
        LAltKey,
        RAltKey,
        ModifierFlags,
        MACOS_MODIFIER_KEY_LOPTION,
        MACOS_MODIFIER_KEY_ROPTION,
        MACOS_LALT_MASK,
        MACOS_RALT_MASK);

    // Command/Super
    HandleModifierKey(
        NSKeycode,
        NSEventModifierFlagCommand,
        0x37,
        0x36,
        LSuperKey,
        RSuperKey,
        ModifierFlags,
        MACOS_MODIFIER_KEY_LCOMMAND,
        MACOS_MODIFIER_KEY_RCOMMAND,
        MACOS_LCOMMAND_MASK,
        MACOS_RCOMMAND_MASK);

    // Caps lock - handled a bit differently than other keys.
    if (NSKeycode == 0x39) {
        if (ModifierFlags & NSEventModifierFlagCapsLock) {
            // Report as a keypress. This notifies the system
            // that caps lock has been turned on.
            InputProcessKey(CapitalKey, true);
        } else {
            // Report as a release. This notifies the system
            // that caps lock has been turned off.
            InputProcessKey(CapitalKey, false);
        }
    }
}

#endif // FPLATFORM_APPLE