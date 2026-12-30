#include "DynamicAllocator.h"

#include "Core/Asserts.h"
#include "Core/Memory.h"
#include "Core/Logger.h"
#include "Containers/Freelist.h"

typedef struct DynamicAllocatorState {
    UInt64 TotalSize;
    Freelist List;
    void* FreelistBlock;
    void* MemoryBlock;
} DynamicAllocatorState;

typedef struct AllocateHeader {
    void* Start;
    UInt16 Alignment;
} AllocateHeader;

// The storage size in bytes of a node's user memory block size
#define FSIZE_STORAGE sizeof(UInt32)

Bool8 DynamicAllocatorCreate(UInt64 TotalSize, UInt64* MemoryRequirement, void* Memory, DynamicAllocator* OutAllocator) {
    if (TotalSize < 1) {
        FLERROR("DynamicAllocatorCreate cannot have a TotalSize of 0. Create failed.");
        return false;
    }
    if (!MemoryRequirement) {
        FLERROR("DynamicAllocatorCreate requires MemoryRequirement to exist. Create failed.");
        return false;
    }
    UInt64 FreelistRequirement = 0;
    // Grab the memory requirement for the free list first.
    FreelistCreate(TotalSize, &FreelistRequirement, 0, 0);

    *MemoryRequirement = FreelistRequirement + sizeof(DynamicAllocatorState) + TotalSize;

    // If only obtaining requirement, boot out.
    if (!Memory) {
        return true;
    }

    // Memory layout:
    // state
    // freelist block
    // memory block
    OutAllocator->Memory = Memory;
    DynamicAllocatorState* State = OutAllocator->Memory;
    State->TotalSize = TotalSize;
    State->FreelistBlock = (void*)(OutAllocator->Memory + sizeof(DynamicAllocatorState));
    State->MemoryBlock = (void*)(State->FreelistBlock + FreelistRequirement);

    // Actually create the freelist
    FreelistCreate(TotalSize, &FreelistRequirement, State->FreelistBlock, &State->List);

    FMZeroMemory(State->MemoryBlock, TotalSize);
    return true;
}

Bool8 DynamicAllocatorDestroy(DynamicAllocator* Allocator) {
    if (Allocator) {
        DynamicAllocatorState* State = Allocator->Memory;
        FreelistDestroy(&State->List);
        FMZeroMemory(State->MemoryBlock, State->TotalSize);
        State->TotalSize = 0;
        Allocator->Memory = 0;
        return true;
    }

    FLWARN("DynamicAllocatorDestroy requires a pointer to an allocator. Destroy failed.");
    return false;
}

void* DynamicAllocatorAllocate(DynamicAllocator* Allocator, UInt64 Size) {
    return DynamicAllocatorAllocateAligned(Allocator, Size, 1);
}

void* DynamicAllocatorAllocateAligned(DynamicAllocator* Allocator, UInt64 Size, UInt16 Alignment) {
    if (Allocator && Size && Alignment) {
        DynamicAllocatorState* State = Allocator->Memory;
        // The size required is based on the requested size, plus the alignment, header and a UInt32 to hold
        // the size for quick/easy lookups.
        UInt64 HeaderSize = sizeof(AllocateHeader);
        UInt64 StorageSize = FSIZE_STORAGE;
        UInt64 RequiredSize = Alignment + HeaderSize + StorageSize + Size;
        // NOTE: This cast will really only be an issue on allocations over ~4GiB, so... don't do that.
        FASSERT_MSG(RequiredSize < 4294967295U, "DynamicAllocatorAllocateAligned called with required size > 4 GiB. Don't do that, just dont.");

        UInt64 BaseOffset = 0;
        if (FreelistAllocateBlock(&State->List, RequiredSize, &BaseOffset)) {
            /*
            Memory layout:
            x bytes/void padding
            4 bytes/UInt32 user block size
            x bytes/void user memory block
            AllocateHeader

            */
            // Get the base pointer, or the unaligned memory block.
            void* Ptr = (void*)((UInt64)State->MemoryBlock + BaseOffset);
            // Start the alignment after enough space to hold a UInt32. This allows for the UInt32 to be stored
            // immediately before the user block, while maintaining alignment on said user block.
            UInt64 AlignedBlockOffset = GetAligned((UInt64)Ptr + FSIZE_STORAGE, Alignment);
            // Store the size just before the user data block
            UInt32* BlockSize = (UInt32*)(AlignedBlockOffset - FSIZE_STORAGE);
            *BlockSize = (UInt32)Size;
            // Store the header immediately after the user block.
            AllocateHeader* Header = (AllocateHeader*)(AlignedBlockOffset + Size);
            Header->Start = Ptr;
            Header->Alignment = Alignment;

            return (void*)AlignedBlockOffset;
        } else {
            FLERROR("DynamicAllocatorAllocateAligned no blocks of memory large enough to allocate from.");
            UInt64 Available = FreelistFreeSpace(&State->List);
            FLERROR("Requested size: %llu, total space available: %llu", Size, Available);
            // TODO: Report fragmentation?
            return nullptr;
        }

    }

    FLERROR("DynamicAllocatorAllocateAligned requires a valid allocator and size.");
    return nullptr;
}

Bool8 DynamicAllocatorFree(DynamicAllocator* Allocator, void* Block, UInt64 Size) {
   (void)Size;
   return DynamicAllocatorFreeAligned(Allocator, Block);
}

Bool8 DynamicAllocatorFreeAligned(DynamicAllocator* Allocator, void* Block) {
    if (!Allocator || !Block) {
        FLERROR("DynamicAllocatorFreeAligned requires both a valid allocator (0x%p) and a block (0x%p) to be freed.", Allocator, Block);
        return false;
    }

    DynamicAllocatorState* State = Allocator->Memory;
    if (Block < State->MemoryBlock || Block > State->MemoryBlock + State->TotalSize) {
        void* EndOfBlock = (void*)(State->MemoryBlock + State->TotalSize);
        FLERROR("DynamicAllocatorFreeAligned trying to release block (0x%p) outside of allocator range (0x%p)-(0x%p)", Block, State->MemoryBlock, EndOfBlock);
        return false;
    }

    UInt32* BlockSize = (UInt32*)((UInt64)Block - FSIZE_STORAGE);
    AllocateHeader* Header = (AllocateHeader*)((UInt64)Block + *BlockSize);
    UInt64 RequiredSize = Header->Alignment + sizeof(AllocateHeader) + FSIZE_STORAGE + *BlockSize;
    UInt64 Offset = (UInt64)Header->Start - (UInt64)State->MemoryBlock;
    if (!FreelistFreeBlock(&State->List, RequiredSize, Offset)) {
        FLERROR("DynamicAllocatorFreeAligned failed.");
        return false;
    }

    return true;
}

Bool8 DynamicAllocatorGetSizeAlignment(void* Block, UInt64* OutSize, UInt16* OutAlignment) {
    // Get the header.
    *OutSize = *(UInt32*)((UInt64)Block - FSIZE_STORAGE);
    AllocateHeader* Header = (AllocateHeader*)((UInt64)Block + *OutSize);
    *OutAlignment = Header->Alignment;
    return true;
}

UInt64 DynamicAllocatorFreeSpace(DynamicAllocator* Allocator) {
    DynamicAllocatorState* State = Allocator->Memory;
    return FreelistFreeSpace(&State->List);
}


UInt64 DynamicAllocatorTotalSpace(DynamicAllocator* Allocator) {
    DynamicAllocatorState* State = Allocator->Memory;
    return State->TotalSize;
}

UInt64 DynamicAllocatorHeaderSize() {
    // Enough space for a header and size storage.
    return sizeof(AllocateHeader) + FSIZE_STORAGE;
}