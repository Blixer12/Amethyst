#include "Stack.h"
#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Defines.h"

static void StackEnsureAllocated(Stack* StackPtr, UInt32 Count) {
    if (StackPtr->Allocated < StackPtr->ElementSize * Count) {
        void* Temporary = FMAllocate(Count * StackPtr->ElementSize, MEMORY_TAG_ARRAY);
        if (StackPtr->Memory) {
            FMCopyMemory(Temporary, StackPtr->Memory, StackPtr->Allocated);
            FMFree(StackPtr->Memory, StackPtr->Allocated, MEMORY_TAG_ARRAY);
        }
        StackPtr->Memory = Temporary;
        StackPtr->Allocated = Count * StackPtr->ElementSize;
    }
}

Bool8 StackCreate(Stack* OutStack, UInt32 ElementSize) {
    if (!OutStack) {
        FLERROR("StackCreate requires a pointer to a valid stack.");
        return false;
    }

    if (ElementSize == 0) {
        FLERROR("StackCreate requires ElementSize greater than 0.");
        return false;
    }

    FMZeroMemory(OutStack, sizeof(Stack));
    OutStack->ElementSize = ElementSize;
    OutStack->ElementCount = 0;
    StackEnsureAllocated(OutStack, 1);
    return true;
}

void StackDestroy(Stack* StackPtr) {
    if (StackPtr) {
        if (StackPtr->Memory) {
            FMFree(StackPtr->Memory, StackPtr->Allocated, MEMORY_TAG_ARRAY);
        }
        FMZeroMemory(StackPtr, sizeof(Stack));
    }
}

Bool8 StackAppend(Stack* StackPtr, void* ElementData) {
    if (!StackPtr || !ElementData) {
        FLERROR("StackAppend requires a valid stack pointer and element data.");
        return false;
    }

    StackEnsureAllocated(StackPtr, StackPtr->ElementCount + 1);
    if (!StackPtr->Memory || StackPtr->Allocated < (StackPtr->ElementCount + 1) * StackPtr->ElementSize) {
        return false;
    }

    void* Destination = (void*)((UInt64)StackPtr->Memory + (StackPtr->ElementCount * StackPtr->ElementSize));
    FMCopyMemory(Destination, ElementData, StackPtr->ElementSize);
    StackPtr->ElementCount++;
    return true;
}

Bool8 StackRemove(Stack* StackPtr, void* OutElementData) {
    if (!StackPtr || !OutElementData) {
        FLERROR("StackRemove requires a valid stack pointer and output buffer.");
        return false;
    }

    if (StackPtr->ElementCount < 1) {
        FLWARN("Cannot remove from an empty stack.");
        return false;
    }

    const void* Source = (const void*)((UInt64)StackPtr->Memory + ((StackPtr->ElementCount - 1) * StackPtr->ElementSize));
    FMCopyMemory(OutElementData, Source, StackPtr->ElementSize);
    StackPtr->ElementCount--;

    return true;
}