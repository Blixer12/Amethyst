#pragma once

#include "Defines.h"

typedef struct Stack {
    UInt32 ElementSize;
    UInt32 ElementCount;
    UInt32 Allocated;
    void* Memory;
} Stack;

FAPI Bool8 StackCreate(Stack* OutStack, UInt32 ElementSize);
FAPI void StackDestroy(Stack* StackPtr);

FAPI Bool8 StackAppend(Stack* StackPtr, void* ElementData);
FAPI Bool8 StackRemove(Stack* StackPtr, void* OutElementData);