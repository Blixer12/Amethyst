#pragma once

#include "Defines.h"

/**
 * @brief Represents a ring queue of a particular size. Does not resize dynamically.
 * Naturally, this is a first in, first out structure.
 */
typedef struct RingQueue {
    /** @brief The current number of elements contained. */
    UInt32 Length;
    /** @brief The size of each element in bytes. */
    UInt32 Stride;
    /** @brief The total number of elements available. */
    UInt32 Capacity;
    /** @brief The block of memory to hold the data. */
    void* Block;
    /** @brief Indicates if the queue owns its memory block. */
    Bool8 OwnsMemory;
    /** @brief The index of the head of the list. */
    Int32 Head;
    /** @brief The index of the tail of the list. */
    Int32 Tail;
} RingQueue;

/**
 * @brief Creates a new ring queue of the given capacity and stride.
 *
 * @param Stride The size of each element in bytes.
 * @param Capacity The total number of elements to be available in the queue.
 * @param Memory The memory block used to hold the data. Should be the size of
 * Stride * Capacity. If 0 is passed, a block is automatically allocated and
 * freed upon creation/destruction.
 * @param Queue A pointer to hold the newly created queue.
 * @returns True on success; otherwise false.
 */
Bool8 RingQueueCreate(UInt32 Stride, UInt32 Capacity, void* Memory, RingQueue* Queue);

/**
 * @brief Destroys the given queue. If memory was not passed in during creation,
 * it is freed here.
 *
 * @param Queue A pointer to the queue to destroy.
 */
void RingQueueDestroy(RingQueue* Queue);

/**
 * @brief Adds value to queue, if space is available.
 *
 * @param Queue A pointer to the queue to add data to.
 * @param Value The value to be added.
 * @return True if success; otherwise false.
 */
Bool8 RingQueueEnqueue(RingQueue* Queue, void* Value);

/**
 * @brief Attempts to retrieve the next value from the provided queue.
 *
 * @param Queue A pointer to the queue to retrieve data from.
 * @param Value A pointer to hold the retrieved value.
 * @return True if success; otherwise false.
 */
Bool8 RingQueueDequeue(RingQueue* Queue, void* Value);

/**
 * @brief Attempts to retrieve, but not remove, the next value in the queue, if not empty.
 *
 * @param Queue A constant pointer to the queue to retrieve data from.
 * @param Value A pointer to hold the retrieved value.
 * @return True if success; otherwise false.
 */
Bool8 RingQueuePeek(const RingQueue* Queue, void* Value);