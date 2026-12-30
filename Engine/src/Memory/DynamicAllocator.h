/**
 * @file DynamicAllocator.h
 * @author Blixer12
 * @brief Contains the dynamic allocator implementation.
 * @details A dynamic allocator allocates memory from its internal block 
 * in an unordered fashion, searching for the first available free node or a block that fits.
 * 
 * Unlike linear allocators, which are typically used for the entire lifetime of the 
 * application and only advance a pointer, dynamic allocators allow individual blocks 
 * of any size to be freed independently. This provides greater flexibility at the cost 
 * of speed, making dynamic allocators ideal for memory regions that are freed frequently.
 * 
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Defines.h"

/**
 * @brief A dynamic memory allocator structure.
 */
typedef struct DynamicAllocator {
    void* Memory;
} DynamicAllocator;

/**
 * @brief Creates a new dynamic allocator or obtains its memory requirement.
 * 
 * @param TotalSize The total size in bytes for the allocator.
 * @param MemoryRequirement Pointer to hold the memory requirement.
 * @param Memory Pre-allocated memory block or 0 to query requirement.
 * @param OutAllocator Pointer to hold the created dynamic allocator.
 * @return Bool8 True if successful; otherwise false.
 */
FAPI Bool8 DynamicAllocatorCreate(UInt64 TotalSize, UInt64* MemoryRequirement, void* Memory, DynamicAllocator* OutAllocator);

/**
 * @brief Destroys the provided dynamic allocator.
 * 
 * @param Allocator Pointer to the allocator to destroy.
 * @return Bool8 True if successful; otherwise false.
 */
FAPI Bool8 DynamicAllocatorDestroy(DynamicAllocator* Allocator);

/**
 * @brief Allocates a block of memory of the given size from the dynamic allocator.
 * 
 * @param Allocator Pointer to the allocator.
 * @param Size The size in bytes to allocate.
 * @return void* Pointer to the allocated memory block, or 0 on failure.
 */
FAPI void* DynamicAllocatorAllocate(DynamicAllocator* Allocator, UInt64 Size);
/**
 * @brief Allocates the given amount of aligned memory from the provided allocator.
 *
 * @param Allocator A pointer to the allocator to allocate from.
 * @param Size The amount in bytes to be allocated.
 * @param Alignment The alignment in bytes.
 * @return The aligned, allocated block of memory unless this operation fails, then 0.
 */
FAPI void* DynamicAllocatorAllocateAligned(DynamicAllocator* Allocator, UInt64 Size, UInt16 Alignment);

/**
 * @brief Frees a previously allocated block of memory.
 * 
 * @param Allocator Pointer to the allocator.
 * @param Block Pointer to the memory block to free.
 * @param Size The size of the block in bytes.
 */
FAPI Bool8 DynamicAllocatorFree(DynamicAllocator* Allocator, void* Block, UInt64 Size);

/**
 * @brief Frees the given block of aligned memory. Technically the same as calling
 * dynamic_allocator_free, but here for API consistency. No size is required.
 *
 * @param Allocator A pointer to the allocator to free from.
 * @param Block The block to be freed. Must have been allocated by the provided allocator.
 * @return True on success; otherwise false.
 */
FAPI Bool8 DynamicAllocatorFreeAligned(DynamicAllocator* Allocator, void* Block);

/**
 * @brief Obtains the size and alignment of the given block of memory. Can fail if
 * invalid data is passed.
 *
 * @param Block The block of memory.
 * @param OutSize A pointer to hold the size.
 * @param OutAlignment A pointer to hold the alignment.
 * @return True on success; otherwise false.
 */
FAPI Bool8 DynamicAllocatorGetSizeAlignment(void* Block, UInt64* OutSize, UInt16* OutAlignment);

/**
 * @brief Returns the amount of free space remaining in the allocator.
 * 
 * @param Allocator Pointer to the allocator.
 * @return UInt64 The amount of free space in bytes.
 */
FAPI UInt64 DynamicAllocatorFreeSpace(DynamicAllocator* Allocator);

/**
 * @brief Obtains the amount of total space originally available in the provided allocator.
 *
 * @param Allocator A pointer to the allocator to be examined.
 * @return The total amount of space originally available in bytes.
 */
FAPI UInt64 DynamicAllocatorTotalSpace(DynamicAllocator* Allocator);

/** @brief Obtains the size of the internal allocation header. This is really only used for unit testing purposes. */
FAPI UInt64 DynamicAllocatorHeaderSize();