#include "RingQueue.h"

#include "Core/Memory.h"
#include "Core/Logger.h"

Bool8 RingQueueCreate(UInt32 Stride, UInt32 Capacity, void* Memory, RingQueue* Queue) {
    if (!Queue) {
        FLERROR("RingQueueCreate requires a valid pointer to hold the queue.");
        return false;
    }

    if (Stride == 0 || Capacity == 0) {
        FLERROR("RingQueueCreate requires Stride and Capacity greater than zero.");
        return false;
    }

    Queue->Length = 0;
    Queue->Capacity = Capacity;
    Queue->Stride = Stride;
    Queue->Head = 0;
    Queue->Tail = -1;

    if (Memory) {
        Queue->OwnsMemory = false;
        Queue->Block = Memory;
    } else {
        Queue->OwnsMemory = true;
        Queue->Block = FMAllocate((UInt64)Capacity * Stride, MEMORY_TAG_RING_QUEUE);
        if (!Queue->Block) {
            FLERROR("RingQueueCreate failed to allocate memory block.");
            return false;
        }
    }

    return true;
}

void RingQueueDestroy(RingQueue* Queue) {
    if (Queue) {
        if (Queue->OwnsMemory && Queue->Block) {
            FMFree(Queue->Block, (UInt64)Queue->Capacity * Queue->Stride, MEMORY_TAG_RING_QUEUE);
        }
        FMZeroMemory(Queue, sizeof(RingQueue));
    }
}

Bool8 RingQueueEnqueue(RingQueue* Queue, void* Value) {
    if (Queue && Value) {
        if (Queue->Length == Queue->Capacity) {
            FLERROR("RingQueueEnqueue - Attempted to enqueue value in full ring queue: %p", (void*)Queue);
            return false;
        }

        Queue->Tail = (Queue->Tail + 1) % Queue->Capacity;

        FMCopyMemory(Queue->Block + (Queue->Tail * Queue->Stride), Value, Queue->Stride);
        Queue->Length++;
        return true;
    }

    FLERROR("RingQueueEnqueue requires valid pointers to queue and value.");
    return false;
}

Bool8 RingQueueDequeue(RingQueue* Queue, void* Value) {
    if (Queue && Value) {
        if (Queue->Length == 0) {
            FLERROR("RingQueueDequeue - Attempted to dequeue value in empty ring queue: %p", (void*)Queue);
            return false;
        }

        UInt8* Src = (UInt8*)Queue->Block + ((UInt64)Queue->Head * Queue->Stride);
        FMCopyMemory(Value, Src, Queue->Stride);
        Queue->Head = (Queue->Head + 1) % (Int32)Queue->Capacity;
        Queue->Length--;
        return true;
    }

    FLERROR("RingQueueDequeue requires valid pointers to queue and out_value.");
    return false;
}

Bool8 RingQueuePeek(const RingQueue* Queue, void* Value) {
    if (Queue && Value) {
        if (Queue->Length == 0) {
            FLERROR("RingQueuePeek - Attempted to peek value in empty ring queue: %p", (void*)Queue);
            return false;
        }

        const UInt8* Src = (const UInt8*)Queue->Block + ((UInt64)Queue->Head * Queue->Stride);
        FMCopyMemory(Value, Src, Queue->Stride);
        return true;
    }

    FLERROR("RingQueuePeek requires valid pointers to queue and out_value.");
    return false;
}