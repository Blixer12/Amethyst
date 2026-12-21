#include "Memory.h"

#include "Logger.h"
#include "FMutex.h"
#include "Platform/Platform.h"
#include "FString.h"
#include "Memory/DynamicAllocator.h"

#include <stdio.h>

struct MemoryStats {
    UInt64 TotalAllocated;
    UInt64 TaggedAllocations[MEMORY_TAG_MAX_TAGS];
};

static const char* MemoryTagStrings[MEMORY_TAG_MAX_TAGS] = {
    "UNKNOWN         ",
    "ARRAY           ",
    "VECTOR          ",
    "HASHTABLE       ",
    "DICT            ",
    "RING_QUEUE      ",
    "BST             ",
    "STRING          ",
    "APPLICATION     ",
    "JOB             ",
    "TEXTURE         ",
    "SHADER          ",
    "MATERIAL_INST   ",
    "RENDERER        ",
    "GAME            ",
    "TRANSFORM       ",
    "ENTITY          ",
    "ENTITY_NODE     ",
    "SCENE           ",
    "RESOURCE        ",
    "VULKAN          ",
    "VULKAN_EXT      ",
    "DIRECT3D        ",
    "OPENGL          ",
    "GPU_LOCAL       ",
    "BITMAP_FONT     ",
    "SYSTEM_FONT     ",
    "LINEAR_ALLOCATOR"};

typedef struct MemoryState {
    MemorySystemConfig Config;
    struct MemoryStats Stats;
    UInt64 AllocatorMemoryRequirements;
    DynamicAllocator Allocator;
    void* AllocatorBlock;
    UInt64 AllocationCount;

    // A mutex for allocations/frees
    FMutex AllocationMutex;
} MemoryState;

static MemoryState* StatePtr;

Bool8 MemorySystemInitialize(MemorySystemConfig Config)
{
    UInt64 StateMemoryRequirement = sizeof(MemoryState);

    UInt64 AllocationRequirement = 0;
    DynamicAllocatorCreate(Config.TotalAllocationSize, &AllocationRequirement, 0, 0);

    void* Block = PlatformAllocate(StateMemoryRequirement + AllocationRequirement, false);
    if (!Block)
    {
        FLFATAL("Memory system alloc failed!");
        return false;
    }

    StatePtr = (MemoryState*)Block;
    StatePtr->Config = Config;
    StatePtr->AllocationCount = 0;
    StatePtr->AllocatorMemoryRequirements = AllocationRequirement;

    PlatformZeroMemory(&StatePtr->Stats, sizeof(StatePtr->Stats));

    StatePtr->AllocatorBlock = ((void*)Block + StateMemoryRequirement);

    if (!DynamicAllocatorCreate(Config.TotalAllocationSize, &StatePtr->AllocatorMemoryRequirements, StatePtr->AllocatorBlock, &StatePtr->Allocator))
    {
        FLFATAL("Memory system is unable to set up internal allocator");
        return false;
    }

     // Create allocation mutex
    if (!FMutexCreate(&StatePtr->AllocationMutex)) {
        FLFATAL("Unable to create allocation mutex!");
        return false;
    }

    FLDEBUG("Memory system sucessfully allocated %llu bytes.", Config.TotalAllocationSize);
    return true;
}

void MemorySystemShutdown()
{
    if (StatePtr)
    {
        // Destroy allocation mutex
        FMutexDestroy(&StatePtr->AllocationMutex);
        DynamicAllocatorDestroy(&StatePtr->Allocator);
        PlatformFree(StatePtr, StatePtr->AllocatorMemoryRequirements + sizeof(MemoryState));
    }
    StatePtr = 0;
}

void* FMAllocate(UInt64 Size, MemoryTag Tag) {
    return FMAllocateAligned(Size, 1, Tag);
}

void* FMAllocateAligned(UInt64 Size, UInt16 Alignment, MemoryTag Tag) {
    if (Tag == MEMORY_TAG_UNKNOWN)
    {
        #if FRELEASE == 1
        FLFATAL("FMAllocateAligned called with an untracked tag (MEMORY_TAG_UNKNOWN). In a Release build, Untracked allocations are strictly forbidden.");
        #else
        FLWARN("FMAllocateAligned called with an untracked tag (MEMORY_TAG_UNKNOWN). We Recommend to Re-tag this allocation");
        #endif
    }

    void* Block = nullptr;
    if (StatePtr)
    {
        // Make sure multithreaded requests don't trample each other.
        if (!FMutexLock(&StatePtr->AllocationMutex)) {
            FLFATAL("Error obtaining mutex lock during allocation.");
            return 0;
        }

        StatePtr->Stats.TotalAllocated += Size;
        StatePtr->Stats.TaggedAllocations[Tag] += Size;
        StatePtr->AllocationCount++;

        Block = DynamicAllocatorAllocateAligned(&StatePtr->Allocator, Size, Alignment);
        FMutexUnlock(&StatePtr->AllocationMutex);
    } else {
        FLWARN("FMAllocateAligned called befire system init!");
        Block = PlatformAllocate(Size, false);
    }
    
    //TODO: Memory Allignment

    if (Block)
    {
        PlatformZeroMemory(Block, Size);
        return Block;
    }
    FLFATAL("FMAllocate Alignedfailed to allocate successfully!");
    return nullptr;
}

void FMAllocateReport(UInt64 Size, MemoryTag Tag) {
    // Make sure multithreaded requests don't trample each other.
    if (!FMutexLock(&StatePtr->AllocationMutex)) {
        FLFATAL("Error obtaining mutex lock during allocation reporting.");
        return;
    }
    StatePtr->Stats.TotalAllocated += Size;
    StatePtr->Stats.TaggedAllocations[Tag] += Size;
    StatePtr->AllocationCount++;
    FMutexUnlock(&StatePtr->AllocationMutex);
}

void FMFree(void* Block, UInt64 Size, MemoryTag Tag) {
    FMFreeAligned(Block, Size, 1, Tag);
}

void FMFreeAligned(void* Block, UInt64 Size, UInt16 Alignment, MemoryTag Tag)
{
    (void)Alignment;
    if (Tag == MEMORY_TAG_UNKNOWN)
    {
        #if FRELEASE == 1
        FLFATAL("FMFreeAligned called with an untracked tag (MEMORY_TAG_UNKNOWN). In a Release build, Untracked allocations are strictly forbidden.");
        #else
        FLWARN("FMFreeAligned called with an untracked tag (MEMORY_TAG_UNKNOWN). We Recommend to Re-tag this allocation");
        #endif
    }

    //TODO: Memory Allignment
    if (StatePtr)
    {
        // Make sure multithreaded requests don't trample each other.
        if (!FMutexLock(&StatePtr->AllocationMutex)) {
            FLFATAL("Unable to obtain mutex lock for free operation. Heap corruption is likely.");
            return;
        }

        StatePtr->Stats.TotalAllocated -= Size;
        StatePtr->Stats.TaggedAllocations[Tag] -= Size;
        StatePtr->AllocationCount--;
        Bool8 Result = DynamicAllocatorFreeAligned(&StatePtr->Allocator, Block);

         FMutexUnlock(&StatePtr->AllocationMutex);

        if (!Result)
        {
            PlatformFree(Block, false);
        } 
    } else {
        PlatformFree(Block, false);
    }

}

void FMFreeReport(UInt64 Size, MemoryTag Tag) {
    // Make sure multithreaded requests don't trample each other.
    if (!FMutexLock(&StatePtr->AllocationMutex)) {
        FLFATAL("Error obtaining mutex lock during allocation reporting.");
        return;
    }
    StatePtr->Stats.TotalAllocated -= Size;
    StatePtr->Stats.TaggedAllocations[Tag] -= Size;
    StatePtr->AllocationCount--;
    FMutexUnlock(&StatePtr->AllocationMutex);
}

Bool8 FMGetMemorySizeAlignment(void* Block, UInt64* OutSize, UInt16* OutAlignment) {
    return DynamicAllocatorGetSizeAlignment(Block, OutSize, OutAlignment);
}

void* FMZeroMemory(void* Block, UInt64 Size) 
{
    return PlatformZeroMemory(Block, Size);
}

void* FMCopyMemory(void* Dest, const void* Source, UInt64 Size) 
{
    return PlatformCopyMemory(Dest, Source, Size);
}

void* FMSetMemory(void* Dest, Int32 Value, UInt64 Size) 
{
    return PlatformSetMemory(Dest, Value, Size);
}


const char* GetUnitForSize(UInt64 SizeBytes, Float32* OutAmount) {
    if (SizeBytes >= GIBIBYTES(1)) {
        *OutAmount = (Float64)SizeBytes / GIBIBYTES(1);
        return "GiB";
    } else if (SizeBytes >= MEBIBYTES(1)) {
        *OutAmount = (Float64)SizeBytes / MEBIBYTES(1);
        return "MiB";
    } else if (SizeBytes >= KIBIBYTES(1)) {
        *OutAmount = (Float64)SizeBytes / KIBIBYTES(1);
        return "KiB";
    } else {
        *OutAmount = (Float32)SizeBytes;
        return "Bytes";
    }
}
char* GetMemoryUsageString()
{

    char Buffer[32768] = "System memory use (Tagged):\n";
    UInt64 Offset = StringLength(Buffer);
    for(UInt32 i = 0; i < MEMORY_TAG_MAX_TAGS; ++i) {
        Float32 Amount = 1.0f;
        const char* Unit = GetUnitForSize(StatePtr->Stats.TaggedAllocations[i], &Amount);

        Int32 Length = snprintf(Buffer + Offset, 32768, "  %s: %.2f %s\n",MemoryTagStrings[i], Amount, Unit);
        Offset += Length;
    }
    {
        // Compute total usage.
        UInt64 TotalSpace = DynamicAllocatorTotalSpace(&StatePtr->Allocator);
        UInt64 FreeSpace = DynamicAllocatorFreeSpace(&StatePtr->Allocator);
        UInt64 UsedSpace = TotalSpace - FreeSpace;

        Float32 UsedAmount = 1.0f;
        const char* UsedUnit = GetUnitForSize(UsedSpace, &UsedAmount);

        Float32 TotalAmount = 1.0f;
        const char* TotalUnit = GetUnitForSize(TotalSpace, &TotalAmount);

        Float64 PercentUsed = (Float64)(UsedSpace) / TotalSpace;

        Int32 Length = snprintf(Buffer + Offset, 8000, "Total memory usage: %.2f%s of %.2f%s (%.2f%%)\n", UsedAmount, UsedUnit, TotalAmount, TotalUnit, PercentUsed);
        Offset += Length;
    }

    char* FinalString = StringDuplicate(Buffer);    
    return FinalString;
}

UInt64 GetMemoryAllocationCount()
{
    if (StatePtr)
    {
        return StatePtr->AllocationCount;
    }
    return 0;
}