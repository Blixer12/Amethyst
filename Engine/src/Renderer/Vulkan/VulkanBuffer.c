#include "VulkanBuffer.h"

#include "VulkanDevice.h"
#include "VulkanCommandBuffer.h"
#include "VulkanUtils.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Containers/Freelist.h"

void CleanupFreelist(VulkanBuffer* Buffer) {
    if (Buffer->HasFreelist) {
        FreelistDestroy(&Buffer->BufferFreelist);
        FMFree(Buffer->FreelistBlock, Buffer->FreelistMemoryRequirement, MEMORY_TAG_RENDERER);
        Buffer->FreelistMemoryRequirement = 0;
        Buffer->FreelistBlock = 0;
    }
}

Bool8 VulkanBufferCreate(
    VulkanContext* Context,
    UInt64 Size,
    VkBufferUsageFlagBits Usage,
    UInt32 MemoryPropertyFlags,
    Bool8 BindOnCreate,
    Bool8 UseFreelist,
    VulkanBuffer* Buffer)
    {
        FMZeroMemory(Buffer, sizeof(VulkanBuffer));
        Buffer->TotalSize = Size;
        Buffer->Usage = Usage;
        Buffer->MemoryPropertyFlags = MemoryPropertyFlags;
        Buffer->HasFreelist = UseFreelist;

        if (UseFreelist) {
            // Create a new freelist
            Buffer->FreelistMemoryRequirement = 0;
            FreelistCreate(Size, &Buffer->FreelistMemoryRequirement, 0, 0);
            Buffer->FreelistBlock = FMAllocate(Buffer->FreelistMemoryRequirement, MEMORY_TAG_RENDERER);
            FreelistCreate(Size, &Buffer->FreelistMemoryRequirement, Buffer->FreelistBlock, &Buffer->BufferFreelist);
        }

        VkBufferCreateInfo BufferInfo = {0};
        BufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        BufferInfo.size = Size;
        BufferInfo.usage = Usage;
        BufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        VK_CHECK(vkCreateBuffer(Context->Device.LogicalDevice, &BufferInfo, Context->Allocator, &Buffer->Handle));

        // Gather memory Requirements.
        vkGetBufferMemoryRequirements(Context->Device.LogicalDevice, Buffer->Handle, &Buffer->MemoryRequirements);
        Buffer->MemoryIndex = Context->FindMemoryIndex(Buffer->MemoryRequirements.memoryTypeBits, Buffer->MemoryPropertyFlags);
        if (Buffer->MemoryIndex == -1) {
            FLERROR("Unable to create vulkan Buffer because the required memory type index was not found.");

            CleanupFreelist(Buffer);
            return false;
        }

        // Allocate memory info
        VkMemoryAllocateInfo AllocateInfo = {0};
        AllocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        AllocateInfo.allocationSize = Buffer->MemoryRequirements.size;
        AllocateInfo.memoryTypeIndex = (UInt32)Buffer->MemoryIndex;

        // Allocate the memory.
        VkResult Result = vkAllocateMemory(
            Context->Device.LogicalDevice,
            &AllocateInfo,
            Context->Allocator,
            &Buffer->Memory);

        // Determine if memory is on a device heap.
        Bool8 IsDeviceMemory = (Buffer->MemoryPropertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

        // Report memory as in-use.
        FMAllocateReport(Buffer->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);

        if (Result != VK_SUCCESS) {
            FLERROR("Unable to create vulkan Buffer because the required memory allocation failed. Error: %i", Result);

            CleanupFreelist(Buffer);
            return false;
        }

        if (BindOnCreate) {
            VulkanBufferBind(Context, Buffer, 0);
        }

        return true;
    }

void VulkanBufferDestroy(VulkanContext* Context, VulkanBuffer* Buffer)
{
    if (Buffer->FreelistBlock) {
        // Make sure to destroy the freelist.
        CleanupFreelist(Buffer);
    }

    if (Buffer->Memory) {
        vkFreeMemory(Context->Device.LogicalDevice, Buffer->Memory, Context->Allocator);
        Buffer->Memory = 0;
    }
    if (Buffer->Handle) {
        vkDestroyBuffer(Context->Device.LogicalDevice, Buffer->Handle, Context->Allocator);
        Buffer->Handle = 0;
    }

    // Report the free memory.
    Bool8 IsDeviceMemory = (Buffer->MemoryPropertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    FMFreeReport(Buffer->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);
    FMZeroMemory(&Buffer->MemoryRequirements, sizeof(VkMemoryRequirements));

    Buffer->TotalSize = 0;
    Buffer->Usage = 0;
    Buffer->IsLocked = false;
}

Bool8 VulkanBufferResize(
    VulkanContext* Context,
    UInt64 NewSize,
    VulkanBuffer* Buffer,
    VkQueue Queue,
    VkCommandPool Pool) {

        // Sanity check.
        if (NewSize < Buffer->TotalSize) {
            FLERROR("VulkanBufferResize requires that new size be larger than the old. Not doing this could lead to data loss.");
            return false;
        }

        if (Buffer->HasFreelist) {
            // Resize the freelist first.
            UInt64 NewMemoryRequirement = 0;
            FreelistResize(&Buffer->BufferFreelist, &NewMemoryRequirement, 0, 0, 0);
            void* NewBlock = FMAllocate(NewMemoryRequirement, MEMORY_TAG_RENDERER);
            void* OldBlock = 0;
            if (!FreelistResize(&Buffer->BufferFreelist, &NewMemoryRequirement, NewBlock, NewSize, &OldBlock)) {
                    FLERROR("VulkanBufferResize failed to resize internal free list.");
                    FMFree(NewBlock, NewMemoryRequirement, MEMORY_TAG_RENDERER);
                    return false;
            }
            // Clean up the old memory, then assign the new properties over.
            FMFree(OldBlock, Buffer->FreelistMemoryRequirement, MEMORY_TAG_RENDERER);
            Buffer->FreelistMemoryRequirement = NewMemoryRequirement;
            Buffer->FreelistBlock = NewBlock;
        }

        Buffer->TotalSize = NewSize;

        // Create new Buffer.
        VkBufferCreateInfo BufferInfo = {0};
        BufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        BufferInfo.size = NewSize;
        BufferInfo.usage = Buffer->Usage;
        BufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;  // NOTE: Only used in one queue.

        VkBuffer NewBuffer;
        VK_CHECK(vkCreateBuffer(Context->Device.LogicalDevice, &BufferInfo, Context->Allocator, &NewBuffer));

        // Gather memory Requirements.
        VkMemoryRequirements Requirements;
        vkGetBufferMemoryRequirements(Context->Device.LogicalDevice, NewBuffer, &Requirements);

        // Allocate memory info
        VkMemoryAllocateInfo AllocateInfo = {0};
        AllocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        AllocateInfo.allocationSize = Requirements.size;
        AllocateInfo.memoryTypeIndex = (UInt32)Buffer->MemoryIndex;

        // Allocate the memory.
        VkDeviceMemory NewMemory;
        VkResult Result = vkAllocateMemory(Context->Device.LogicalDevice, &AllocateInfo, Context->Allocator, &NewMemory);
        if (Result != VK_SUCCESS) {
            FLERROR("Unable to resize vulkan Buffer because the required memory allocation failed. Error: %i", Result);
            return false;
        }

        // Bind the new Buffer's memory
        VK_CHECK(vkBindBufferMemory(Context->Device.LogicalDevice, NewBuffer, NewMemory, 0));

        // Copy over the data
        VulkanBufferCopyTo(Context, Pool, 0, Queue, Buffer->Handle, 0, NewBuffer, 0, Buffer->TotalSize);

        // Make sure anything potentially using these is finished.
        vkDeviceWaitIdle(Context->Device.LogicalDevice);

        // Destroy the old
        if (Buffer->Memory) {
            vkFreeMemory(Context->Device.LogicalDevice, Buffer->Memory, Context->Allocator);
            Buffer->Memory = 0;
        }
        if (Buffer->Handle) {
            vkDestroyBuffer(Context->Device.LogicalDevice, Buffer->Handle, Context->Allocator);
            Buffer->Handle = 0;
        }

        // Report free of the old, allocate of the new.
        Bool8 IsDeviceMemory = (Buffer->MemoryPropertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

        FMFreeReport(Buffer->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);
        Buffer->MemoryRequirements = Requirements;
        FMAllocateReport(Buffer->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);

        // Set new properties
        Buffer->TotalSize = NewSize;
        Buffer->Memory = NewMemory;
        Buffer->Handle = NewBuffer;

        return true;
    }

void VulkanBufferBind(VulkanContext* Context, VulkanBuffer* Buffer, UInt64 Offset)
{
    VK_CHECK(vkBindBufferMemory(Context->Device.LogicalDevice, Buffer->Handle, Buffer->Memory, Offset));
}

void* VulkanBufferLockMemory(VulkanContext* Context, VulkanBuffer* Buffer, UInt64 Offset, UInt64 Size, UInt32 Flags)
{
    void* Data;
    VK_CHECK(vkMapMemory(Context->Device.LogicalDevice, Buffer->Memory, Offset, Size, Flags, &Data));
    return Data;
}
void VulkanBufferUnlockMemory(VulkanContext* Context, VulkanBuffer* Buffer)
{
    vkUnmapMemory(Context->Device.LogicalDevice, Buffer->Memory);
}

Bool8 VulkanBufferAllocate(VulkanBuffer* Buffer, UInt64 Size, UInt64* Offset) {
    if (!Buffer || !Size || !Offset) {
        FLERROR("VulkanBufferAllocate requires valid buffer, a nonzero size and valid pointer to hold offset.");
        return false;
    }

    if (!Buffer->HasFreelist) {
        FLWARN("VulkanBufferAllocate called on a buffer not using freelists. Offset will not be valid. Call VulkanBufferLoadData instead.");
        *Offset = 0;
        return true;
    }

    return FreelistAllocateBlock(&Buffer->BufferFreelist, Size, Offset);
}

Bool8 VulkanBufferFree(VulkanBuffer* Buffer, UInt64 Size, UInt64 Offset) {
    if (!Buffer || !Size) {
        FLERROR("VulkanBufferFree requires valid buffer and a nonzero size.");
        return false;
    }

    if (Size == 0) {
        return true; 
    }

    if (Offset >= Buffer->TotalSize) {
        FLERROR("VulkanBufferFree offset (%llu) exceeds buffer total size (%llu).", Offset, Buffer->TotalSize);
        return false;
    }

    if (!Buffer->HasFreelist) {
        FLWARN("VulkanBufferFree called on a buffer not using freelists. Nothing was done.");
        return true;
    }

    return FreelistFreeBlock(&Buffer->BufferFreelist, Size, Offset);
}

void VulkanBufferLoadData(VulkanContext* Context, VulkanBuffer* Buffer, UInt64 Offset, UInt64 Size, UInt32 Flags, const void* Data)
{
    void* DataPtr;
    VK_CHECK(vkMapMemory(Context->Device.LogicalDevice, Buffer->Memory, Offset, Size, Flags, &DataPtr));
    FMCopyMemory(DataPtr, Data, Size);
    vkUnmapMemory(Context->Device.LogicalDevice, Buffer->Memory);
}

void VulkanBufferCopyTo(
    VulkanContext* Context,
    VkCommandPool Pool,
    VkFence Fence,
    VkQueue Queue,
    VkBuffer Source,
    UInt64 SourceOffset,
    VkBuffer Dest,
    UInt64 DestOffset,
    UInt64 Size)
    {
        (void)Fence;
        
        vkQueueWaitIdle(Queue);
        // Create a one-time-use command buffer.
        VulkanCommandBuffer TemporaryCommandBuffer;
        VulkanCommandBufferAllocateAndBeginSingleUse(Context, Pool, &TemporaryCommandBuffer);

        // Prepare the copy command and add it to the command buffer.
        VkBufferCopy CopyRegion;
        CopyRegion.srcOffset = SourceOffset;
        CopyRegion.dstOffset = DestOffset;
        CopyRegion.size = Size;

        vkCmdCopyBuffer(TemporaryCommandBuffer.Handle, Source, Dest, 1, &CopyRegion);

        // Submit the buffer for execution and wait for it to complete.
        VulkanCommandBufferEndSingleUse(Context, Pool, &TemporaryCommandBuffer, Queue);
    }