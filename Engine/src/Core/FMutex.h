#pragma once

#include "Defines.h"

/**
 * A mutex to be used for synchronization purposes. A mutex (or
 * mutual exclusion) is used to limit access to a resource when
 * there are multiple threads of execution around that resource.
 */
typedef struct FMutex {
    void *InternalData;
} FMutex;

/**
 * Creates a mutex.
 * @param Mutex A pointer to hold the created mutex.
 * @returns True if created successfully; otherwise false.
 */
Bool8 FMutexCreate(FMutex* Mutex);

/**
 * @brief Destroys the provided mutex.
 * 
 * @param Mutex A pointer to the mutex to be destroyed.
 */
void FMutexDestroy(FMutex* Mutex);

/**
 * Creates a mutex lock.
 * @param Mutex A pointer to the mutex.
 * @returns True if locked successfully; otherwise false.
 */
Bool8 FMutexLock(FMutex *Mutex);

/**
 * Unlocks the given mutex.
 * @param Mutex The mutex to unlock.
 * @returns True if unlocked successfully; otherwise false.
 */
Bool8 FMutexUnlock(FMutex *Mutex);