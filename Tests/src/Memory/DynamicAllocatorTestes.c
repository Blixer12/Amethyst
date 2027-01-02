#include "DynamicAllocatorTests.h"
#include "../TestManager.h"
#include "../Expect.h"

#include <Defines.h>

#include <Core/Memory.h>
#include <Memory/DynamicAllocator.h>

UInt8 DynamicAllocatorShouldCreateAndDestroy() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;
    // Get the memory requirement
    Bool8 Result = DynamicAllocatorCreate(1024, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(1024, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(1024, FreeSpace);

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

UInt8 DynamicAllocatorSingleAllocationAllSpace() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;
    const UInt64 AllocatorSize = 1024;
    const UInt64 Alignment = 1;
    // Total size needed, including headers.
    const UInt64 TotalAllocatorSize = AllocatorSize + (DynamicAllocatorHeaderSize() + Alignment);
    // Get the memory requirement
    Bool8 Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Allocate the whole thing.
    void* Block = DynamicAllocatorAllocate(&Alloc, TotalAllocatorSize);
    ExpectShouldNotBe(0, Block);

    // Verify free space
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(0, FreeSpace);

    // Free the allocation
    DynamicAllocatorFree(&Alloc, Block, TotalAllocatorSize);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

UInt8 DynamicAllocatorMultiAllocationAllSpace() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;

    const UInt64 AllocatorSize = 1024;
    const UInt64 Alignment = 1;
    UInt64 HeaderSize = (DynamicAllocatorHeaderSize() + Alignment);
    // Total size needed, including headers.
    const UInt64 TotalAllocatorSize = AllocatorSize + (HeaderSize * 3);

    // Get the memory requirement
    Bool8 Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Allocate part of the block.
    void* Block = DynamicAllocatorAllocate(&Alloc, 256);
    ExpectShouldNotBe(0, Block);

    // Verify free space
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(768 + (HeaderSize * 2), FreeSpace);

    // Allocate another part of the block.
    void* Block2 = DynamicAllocatorAllocate(&Alloc, 512);
    ExpectShouldNotBe(0, Block2);

    // Verify free space
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(256 + (HeaderSize * 1), FreeSpace);

    // Allocate the last part of the block.
    void* Block3 = DynamicAllocatorAllocate(&Alloc, 256);
    ExpectShouldNotBe(0, Block3);

    // Verify free space
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(0, FreeSpace);

    // Free the allocations, out of order, and verify free space
    DynamicAllocatorFree(&Alloc, Block3, 256);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(256 + (HeaderSize * 1), FreeSpace);

    // Free the next allocation, out of order
    DynamicAllocatorFree(&Alloc, Block, 256);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(512 + (HeaderSize * 2), FreeSpace);

    // Free the final allocation, out of order
    DynamicAllocatorFree(&Alloc, Block2, 512);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

UInt8 DynamicAllocatorMultiAllocationOverAllocate() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;

    const UInt64 AllocatorSize = 1024;
    const UInt64 Alignment = 1;
    UInt64 HeaderSize = (DynamicAllocatorHeaderSize() + Alignment);
    // Total size needed, including headers.
    const UInt64 TotalAllocatorSize = AllocatorSize + (HeaderSize * 3);

    // Get the memory requirement.
    Bool8 Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Allocate part of the block.
    void* Block = DynamicAllocatorAllocate(&Alloc, 256);
    ExpectShouldNotBe(0, Block);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(768 + (HeaderSize * 2), FreeSpace);

    // Allocate another part of the block.
    void* Block2 = DynamicAllocatorAllocate(&Alloc, 512);
    ExpectShouldNotBe(0, Block2);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(256 + (HeaderSize * 1), FreeSpace);

    // Allocate the last part of the block.
    void* Block3 = DynamicAllocatorAllocate(&Alloc, 256);
    ExpectShouldNotBe(0, Block3);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(0, FreeSpace);

    // Attempt one more allocation, deliberately trying to overflow.
    FLDEBUG("Note: The following warning and errors are intentionally caused by this test.");
    void* FailBlock = DynamicAllocatorAllocate(&Alloc, 256);
    ExpectShouldBe(0, FailBlock);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(0, FreeSpace);

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

UInt8 DynamicAllocatorMultiAllocationMostSpaceRequestTooBig() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;

    const UInt64 AllocatorSize = 1024;
    const UInt64 Alignment = 1;
    UInt64 HeaderSize = (DynamicAllocatorHeaderSize() + Alignment);
    // Total size needed, including headers.
    const UInt64 TotalAllocatorSize = AllocatorSize + (HeaderSize * 3);

    // Get the memory requirement.
    Bool8 Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Allocate part of the block.
    void* Block = DynamicAllocatorAllocate(&Alloc, 256);
    ExpectShouldNotBe(0, Block);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(768 + (HeaderSize * 2), FreeSpace);

    // Allocate another part of the block.
    void* Block2 = DynamicAllocatorAllocate(&Alloc, 512);
    ExpectShouldNotBe(0, Block2);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(256 + (HeaderSize * 1), FreeSpace);

    // Allocate the last part of the block.
    void* Block3 = DynamicAllocatorAllocate(&Alloc, 128);
    ExpectShouldNotBe(0, Block3);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(128 + (HeaderSize * 0), FreeSpace);

    // Attempt one more allocation, deliberately trying to overflow.
    FLDEBUG("Note: The following warning and errors are intentionally caused by this test.");
    void* FailBlock = DynamicAllocatorAllocate(&Alloc, 256);
    ExpectShouldBe(0, FailBlock);

    // Verify free space. Should not have changed.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(128 + (HeaderSize * 0), FreeSpace);

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

UInt8 DynamicAllocatorSingleAllocAligned() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;
    const UInt64 AllocatorSize = 1024;
    const UInt64 Alignment = 16;
    // Total size needed, including headers.
    const UInt64 TotalAllocatorSize = AllocatorSize + (DynamicAllocatorHeaderSize() + Alignment);
    // Get the memory requirement.
    Bool8 Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Allocate the whole thing.
    void* Block = DynamicAllocatorAllocateAligned(&Alloc, 1024, Alignment);
    ExpectShouldNotBe(0, Block);

    // Verify size and alignment.
    UInt64 BlockSize;
    UInt16 BlockAlignment;
    Result = DynamicAllocatorGetSizeAlignment(Block, &BlockSize, &BlockAlignment);
    ExpectToBeTrue(Result);
    ExpectShouldBe(Alignment, BlockAlignment);
    ExpectShouldBe(1024, BlockSize);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(0, FreeSpace);

    // Free the allocation.
    DynamicAllocatorFreeAligned(&Alloc, Block);

    // Verify free space.
    FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

typedef struct AllocateData {
    void* Block;
    UInt16 Alignment;
    UInt64 Size;
} AllocateData;

UInt8 DynamicAllocatorMultipleAllocAlignedDifferentAlignments() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;
    UInt64 CurrentlyAllocated = 0;
    const UInt64 HeaderSize = DynamicAllocatorHeaderSize();

    const UInt32 AllocDataCount = 4;
    AllocateData AllocateDatas[4];
    AllocateDatas[0] = (AllocateData){0, 1, 31};   // 1-byte alignment.
    AllocateDatas[1] = (AllocateData){0, 16, 82};  // 16-byte alignment.
    AllocateDatas[2] = (AllocateData){0, 1, 59};   // 1-byte alignment.
    AllocateDatas[3] = (AllocateData){0, 8, 73};   // 8-byte alignment.

    // Total size needed, including headers.
    UInt64 TotalAllocatorSize = 0;
    for (UInt32 i = 0; i < AllocDataCount; ++i) {
        TotalAllocatorSize += AllocateDatas[i].Alignment + HeaderSize + AllocateDatas[i].Size;
    }

    // Get the memory requirement.
    Bool8 Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Allocate the first one.
    {
        UInt32 Idx = 0;
        AllocateDatas[Idx].Block = DynamicAllocatorAllocateAligned(&Alloc, AllocateDatas[Idx].Size, AllocateDatas[Idx].Alignment);
        ExpectShouldNotBe(0, AllocateDatas[Idx].Block);

        // Verify size and alignment.
        UInt64 BlockSize;
        UInt16 BlockAlignment;
        Result = DynamicAllocatorGetSizeAlignment(AllocateDatas[Idx].Block, &BlockSize, &BlockAlignment);
        ExpectToBeTrue(Result);
        ExpectShouldBe(AllocateDatas[Idx].Alignment, BlockAlignment);
        ExpectShouldBe(AllocateDatas[Idx].Size, BlockSize);

        // Track it.
        CurrentlyAllocated += (AllocateDatas[Idx].Size + HeaderSize + AllocateDatas[Idx].Alignment);

        // Verify free space.
        FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
        ExpectShouldBe(TotalAllocatorSize - CurrentlyAllocated, FreeSpace);
    }

    // Allocate the second one.
    {
        UInt32 Idx = 1;
        AllocateDatas[Idx].Block = DynamicAllocatorAllocateAligned(&Alloc, AllocateDatas[Idx].Size, AllocateDatas[Idx].Alignment);
        ExpectShouldNotBe(0, AllocateDatas[Idx].Block);

        // Verify size and alignment.
        UInt64 BlockSize;
        UInt16 BlockAlignment;
        Result = DynamicAllocatorGetSizeAlignment(AllocateDatas[Idx].Block, &BlockSize, &BlockAlignment);
        ExpectToBeTrue(Result);
        ExpectShouldBe(AllocateDatas[Idx].Alignment, BlockAlignment);
        ExpectShouldBe(AllocateDatas[Idx].Size, BlockSize);

        // Track it.
        CurrentlyAllocated += (AllocateDatas[Idx].Size + HeaderSize + AllocateDatas[Idx].Alignment);

        // Verify free space.
        FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
        ExpectShouldBe(TotalAllocatorSize - CurrentlyAllocated, FreeSpace);
    }

    // Allocate the third one.
    {
        UInt32 Idx = 2;
        AllocateDatas[Idx].Block = DynamicAllocatorAllocateAligned(&Alloc, AllocateDatas[Idx].Size, AllocateDatas[Idx].Alignment);
        ExpectShouldNotBe(0, AllocateDatas[Idx].Block);

        // Verify size and alignment.
        UInt64 BlockSize;
        UInt16 BlockAlignment;
        Result = DynamicAllocatorGetSizeAlignment(AllocateDatas[Idx].Block, &BlockSize, &BlockAlignment);
        ExpectToBeTrue(Result);
        ExpectShouldBe(AllocateDatas[Idx].Alignment, BlockAlignment);
        ExpectShouldBe(AllocateDatas[Idx].Size, BlockSize);

        // Track it.
        CurrentlyAllocated += (AllocateDatas[Idx].Size + HeaderSize + AllocateDatas[Idx].Alignment);

        // Verify free space.
        FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
        ExpectShouldBe(TotalAllocatorSize - CurrentlyAllocated, FreeSpace);
    }

    // Allocate the fourth one.
    {
        UInt32 Idx = 3;
        AllocateDatas[Idx].Block = DynamicAllocatorAllocateAligned(&Alloc, AllocateDatas[Idx].Size, AllocateDatas[Idx].Alignment);
        ExpectShouldNotBe(0, AllocateDatas[Idx].Block);

        // Verify size and alignment.
        UInt64 BlockSize;
        UInt16 BlockAlignment;
        Result = DynamicAllocatorGetSizeAlignment(AllocateDatas[Idx].Block, &BlockSize, &BlockAlignment);
        ExpectToBeTrue(Result);
        ExpectShouldBe(AllocateDatas[Idx].Alignment, BlockAlignment);
        ExpectShouldBe(AllocateDatas[Idx].Size, BlockSize);

        // Track it.
        CurrentlyAllocated += (AllocateDatas[Idx].Size + HeaderSize + AllocateDatas[Idx].Alignment);

        // Verify free space.
        FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
        ExpectShouldBe(TotalAllocatorSize - CurrentlyAllocated, FreeSpace);
    }

    // Free the allocations out of order.

    // Free the second allocation.
    {
        UInt32 Idx = 1;
        DynamicAllocatorFreeAligned(&Alloc, AllocateDatas[Idx].Block);
        AllocateDatas[Idx].Block = 0;
        CurrentlyAllocated -= (AllocateDatas[Idx].Size + HeaderSize + AllocateDatas[Idx].Alignment);

        // Verify free space.
        FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
        ExpectShouldBe(TotalAllocatorSize - CurrentlyAllocated, FreeSpace);
    }

    // Free the fourth allocation.
    {
        UInt32 Idx = 3;
        DynamicAllocatorFreeAligned(&Alloc, AllocateDatas[Idx].Block);
        AllocateDatas[Idx].Block = 0;
        CurrentlyAllocated -= (AllocateDatas[Idx].Size + HeaderSize + AllocateDatas[Idx].Alignment);

        // Verify free space.
        FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
        ExpectShouldBe(TotalAllocatorSize - CurrentlyAllocated, FreeSpace);
    }

    // Free the third allocation.
    {
        UInt32 Idx = 2;
        DynamicAllocatorFreeAligned(&Alloc, AllocateDatas[Idx].Block);
        AllocateDatas[Idx].Block = 0;
        CurrentlyAllocated -= (AllocateDatas[Idx].Size + HeaderSize + AllocateDatas[Idx].Alignment);

        // Verify free space.
        FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
        ExpectShouldBe(TotalAllocatorSize - CurrentlyAllocated, FreeSpace);
    }

    // Free the first allocation.
    {
        UInt32 Idx = 0;
        DynamicAllocatorFreeAligned(&Alloc, AllocateDatas[Idx].Block);
        AllocateDatas[Idx].Block = 0;
        CurrentlyAllocated -= (AllocateDatas[Idx].Size + HeaderSize + AllocateDatas[Idx].Alignment);

        // Verify free space.
        FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
        ExpectShouldBe(TotalAllocatorSize - CurrentlyAllocated, FreeSpace);
    }

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

UInt8 UtilAllocate(DynamicAllocator* Allocator, AllocateData* Data, UInt64* CurrentlyAllocated, UInt64 HeaderSize, UInt64 TotalAllocatorSize) {
    Data->Block = DynamicAllocatorAllocateAligned(Allocator, Data->Size, Data->Alignment);
    ExpectShouldNotBe(0, Data->Block);

    // Verify size and alignment.
    UInt64 BlockSize;
    UInt16 BlockAlignment;
    Bool8 Result = DynamicAllocatorGetSizeAlignment(Data->Block, &BlockSize, &BlockAlignment);
    ExpectToBeTrue(Result);
    ExpectShouldBe(Data->Alignment, BlockAlignment);
    ExpectShouldBe(Data->Size, BlockSize);

    // Track it.
    *CurrentlyAllocated += (Data->Size + HeaderSize + Data->Alignment);

    // Verify free space.
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(Allocator);
    ExpectShouldBe(TotalAllocatorSize - *CurrentlyAllocated, FreeSpace);

    return true;
}

UInt8 UtilFree(DynamicAllocator* Allocator, AllocateData* Data, UInt64* CurrentlyAllocated, UInt64 HeaderSize, UInt64 TotalAllocatorSize) {
    if (!DynamicAllocatorFreeAligned(Allocator, Data->Block)) {
        FLERROR("UtilFree, DynamicAllocatorFreeAligned failed");
        return false;
    }
    Data->Block = 0;
    *CurrentlyAllocated -= (Data->Size + HeaderSize + Data->Alignment);

    // Verify free space.
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(Allocator);
    ExpectShouldBe(TotalAllocatorSize - *CurrentlyAllocated, FreeSpace);

    return true;
}

UInt8 DynamicAllocatorMultipleAllocAlignedDifferentAlignmentsRandom() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;
    UInt64 CurrentlyAllocated = 0;
    const UInt64 HeaderSize = DynamicAllocatorHeaderSize();

    const UInt32 AllocDataCount = 65556;
    AllocateData AllocateDatas[65556] = {0};
    UInt16 Po2[8] = {1, 2, 4, 8, 16, 32, 64, 128};

    // Pick random sizes and alignments.
    for (UInt32 i = 0; i < AllocDataCount; ++i) {
        AllocateDatas[i].Alignment = Po2[FRandomInRange(0, 7)];
        AllocateDatas[i].Size = (UInt64)FRandomInRange(1, 65536);
    }

    // Total size needed, including headers.
    UInt64 TotalAllocatorSize = 0;
    for (UInt32 i = 0; i < AllocDataCount; ++i) {
        TotalAllocatorSize += AllocateDatas[i].Alignment + HeaderSize + AllocateDatas[i].Size;
    }

    // Get the memory requirement.
    Bool8 Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    // Allocate randomly until all have been allocated.
    UInt32 AllocationCount = 0;
    while (AllocationCount != AllocDataCount) {
        UInt32 Index = (UInt32)FRandomInRange(0, AllocDataCount - 1);
        if (AllocateDatas[Index].Block == 0) {
            if (!UtilAllocate(&Alloc, &AllocateDatas[Index], &CurrentlyAllocated, HeaderSize, TotalAllocatorSize)) {
                FLERROR("UtilAllocate failed on index: %u.", Index);
                return false;
            }
            AllocationCount++;
        }
    }

    FLTRACE("Randomly allocated %u times. Freeing randomly...", AllocationCount);

    // Should all be allocated at this point, free randomly.
    while (AllocationCount > 0) {
        UInt32 Index = (UInt32)FRandomInRange(0, AllocDataCount - 1);
        if (AllocateDatas[Index].Block != 0) {
            if (!UtilFree(&Alloc, &AllocateDatas[Index], &CurrentlyAllocated, HeaderSize, TotalAllocatorSize)) {
                FLERROR("UtilFree failed on index: %u.", Index);
                return false;
            }
            AllocationCount--;
        }
    }

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

UInt8 DynamicAllocatorMultipleAllocAndFreeAlignedDifferentAlignmentsRandom() {
    DynamicAllocator Alloc;
    UInt64 MemoryRequirement = 0;
    UInt64 CurrentlyAllocated = 0;
    const UInt64 HeaderSize = DynamicAllocatorHeaderSize();

    const UInt32 AllocDataCount = 65556;
    AllocateData AllocateDatas[65556] = {0};
    UInt16 Po2[8] = {1, 2, 4, 8, 16, 32, 64, 128};

    // Pick random sizes and alignments.
    for (UInt32 i = 0; i < AllocDataCount; ++i) {
        AllocateDatas[i].Alignment = Po2[FRandomInRange(0, 7)];
        AllocateDatas[i].Size = (UInt64)FRandomInRange(1, 65536);
    }

    // Total size needed, including headers.
    UInt64 TotalAllocatorSize = 0;
    for (UInt32 i = 0; i < AllocDataCount; ++i) {
        TotalAllocatorSize += AllocateDatas[i].Alignment + HeaderSize + AllocateDatas[i].Size;
    }

    // Get the memory requirement.
    Bool8 Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, 0, 0);
    ExpectToBeTrue(Result);

    // Actually create the allocator.
    void* Memory = FMAllocate(MemoryRequirement, MEMORY_TAG_APPLICATION);
    Result = DynamicAllocatorCreate(TotalAllocatorSize, &MemoryRequirement, Memory, &Alloc);
    ExpectToBeTrue(Result);
    ExpectShouldNotBe(0, Alloc.Memory);
    UInt64 FreeSpace = DynamicAllocatorFreeSpace(&Alloc);
    ExpectShouldBe(TotalAllocatorSize, FreeSpace);

    UInt32 OpCount = 0;
    const UInt32 MaxOpCount = 10000000;
    UInt32 AllocationCount = 0;
    while (OpCount < MaxOpCount) {
        // If there are no allocations, or we "roll" high, allocate. Otherwise deallocate.
        if (AllocationCount == 0 || FRandomInRange(0, 99) > 50) {
            while (true) {
                UInt32 Index = (UInt32)FRandomInRange(0, AllocDataCount - 1);
                if (AllocateDatas[Index].Block == 0) {
                    if (!UtilAllocate(&Alloc, &AllocateDatas[Index], &CurrentlyAllocated, HeaderSize, TotalAllocatorSize)) {
                        FLERROR("UtilAllocate failed on index: %u.", Index);
                        return false;
                    }
                    AllocationCount++;
                    break;
                }
            }
            OpCount++;
        } else {
            while (true) {
                UInt32 Index = (UInt32)FRandomInRange(0, AllocDataCount - 1);
                if (AllocateDatas[Index].Block != 0) {
                    if (!UtilFree(&Alloc, &AllocateDatas[Index], &CurrentlyAllocated, HeaderSize, TotalAllocatorSize)) {
                        FLERROR("UtilFree failed on index: %u.", Index);
                        return false;
                    }
                    AllocationCount--;
                    break;
                }
            }
            OpCount++;
        }
    }

    FLTRACE("Max op count of %u reached. Freeing remaining allocations.", MaxOpCount);
    for (UInt32 i = 0; i < AllocDataCount; ++i) {
        if (AllocateDatas[i].Block != 0) {
            if (!UtilFree(&Alloc, &AllocateDatas[i], &CurrentlyAllocated, HeaderSize, TotalAllocatorSize)) {
                FLERROR("UtilFree failed on index: %u.", i);
                return false;
            }
        }
    }

    // Destroy the allocator.
    DynamicAllocatorDestroy(&Alloc);
    ExpectShouldBe(0, Alloc.Memory);
    FMFree(Memory, MemoryRequirement, MEMORY_TAG_APPLICATION);
    return true;
}

void DynamicAllocatorRegisterTests() {
    TestManagerRegisterTest(DynamicAllocatorShouldCreateAndDestroy, "Dynamic allocator should create and destroy");
    TestManagerRegisterTest(DynamicAllocatorSingleAllocationAllSpace, "Dynamic allocator single alloc for all space");
    TestManagerRegisterTest(DynamicAllocatorMultiAllocationAllSpace, "Dynamic allocator multi alloc for all space");
    TestManagerRegisterTest(DynamicAllocatorMultiAllocationOverAllocate, "Dynamic allocator try over allocate");
    TestManagerRegisterTest(DynamicAllocatorMultiAllocationMostSpaceRequestTooBig, "Dynamic allocator should try to over allocate with not enough space, but not 0 space remaining.");
    TestManagerRegisterTest(DynamicAllocatorSingleAllocAligned, "Dynamic allocator single aligned allocation");
    TestManagerRegisterTest(DynamicAllocatorMultipleAllocAlignedDifferentAlignments, "Dynamic allocator multiple aligned allocations with different alignments");
    TestManagerRegisterTest(DynamicAllocatorMultipleAllocAlignedDifferentAlignmentsRandom, "Dynamic allocator multiple aligned allocations with different alignments in random order.");
    TestManagerRegisterTest(DynamicAllocatorMultipleAllocAndFreeAlignedDifferentAlignmentsRandom, "Dynamic allocator randomization test.");
}