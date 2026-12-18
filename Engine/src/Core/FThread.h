#pragma once

#include "Defines.h"

/**
 * Represents a process thread in the system to be used for work.
 * Generally should not be created directly in user code.
 * This calls to the platform-specific thread implementation.
 */
typedef struct FThread {
    void* InternalData;
    UInt64 ThreadId;
} FThread;

// A function pointer to be invoked when the thread starts.
typedef UInt32 (*PFNThreadStart)(void*);

/**
 * Creates a new thread, immediately calling the function pointed to.
 * @param StartFunctionPtr The pointer to the function to be invoked immediately. Required.
 * @param Params A pointer to any data to be passed to the StartFunctionPtr. Optional. Pass 0/NULL if not used.
 * @param AutoDetach Indicates if the thread should immediately release its resources when the work is complete. If true, OutThread is not set.
 * @param OutThread A pointer to hold the created thread, if AutoDetach is false.
 * @returns True if successfully created; otherwise false.
 */
Bool8 FThreadCreate(PFNThreadStart StartFunctionPtr, void* Params, Bool8 AutoDetach, FThread* Thread);

/**
 * Destroys the given thread.
 */
void FThreadDestroy(FThread* Thread);

/**
 * Detaches the thread, automatically releasing resources when work is complete.
 */
void FThreadDetach(FThread* Thread);

/**
 * Cancels work on the thread, if possible, and releases resources when possible.
 */
void FThreadCancel(FThread* Thread);

/**
 * Indicates if the thread is currently active.
 * @returns True if active; otherwise false.
 */
Bool8 FThreadIsActive(FThread* Thread);

/**
 * Sleeps on the given thread for a given number of milliseconds. Should be called from the
 * thread requiring the sleep.
 */
void FThreadSleep(FThread* Thread, UInt64 Ms);

UInt64 GetThreadID();