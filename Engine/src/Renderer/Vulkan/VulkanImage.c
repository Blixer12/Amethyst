#include "VulkanImage.h"

#include "Core/Memory.h"
#include "Core/Logger.h"

void VulkanImageCreate(
    VulkanContext* Context,
    TextureType Type,
    UInt32 Width,
    UInt32 Height,
    VkFormat Format,
    VkImageTiling Tiling,
    VkImageUsageFlags Usage,
    VkMemoryPropertyFlags MemoryFlags,
    Bool32 CreateView,
    VkImageAspectFlags ViewAspectFlags,
    VulkanImage* Image)
    {
        // Copy the width and height into the image structure for later use.
        Image->Width = Width;
        Image->Height = Height;
        Image->MemoryFlags = MemoryFlags;

        // Creation info.
        VkImageCreateInfo ImageCreateInfo = {0};
        ImageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            switch (Type) {
            default:
            case TEXTURE_TYPE_2D:
            case TEXTURE_TYPE_CUBE:  // Intentional, there is no cube image type.
                ImageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
                break;
        }
        ImageCreateInfo.extent.width = Width;
        ImageCreateInfo.extent.height = Height;
        ImageCreateInfo.extent.depth = 1;                                  // TODO: Support configurable depth.
        ImageCreateInfo.mipLevels = 4;                                     // TODO: Support mip mapping
        ImageCreateInfo.arrayLayers = Type == TEXTURE_TYPE_CUBE ? 6 : 1;   // TODO: Support number of layers in the image.
        ImageCreateInfo.format = Format;
        ImageCreateInfo.tiling = Tiling;
        ImageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        ImageCreateInfo.usage = Usage;
        ImageCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;          // TODO: Configurable sample count.
        ImageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;  // TODO: Configurable sharing mode.
            if (Type == TEXTURE_TYPE_CUBE) {
            ImageCreateInfo.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
        }

        VK_CHECK(vkCreateImage(Context->Device.LogicalDevice, &ImageCreateInfo, Context->Allocator, &Image->Handle));

        vkGetImageMemoryRequirements(Context->Device.LogicalDevice, Image->Handle, &Image->MemoryRequirements);

        Int32 MemoryType = Context->FindMemoryIndex(Image->MemoryRequirements.memoryTypeBits, MemoryFlags);
        if (MemoryType == -1)
        {
            FLERROR("Required Memory Types not found, Image is not Valid.");
        }

        VkMemoryAllocateInfo MemoryAllocateInfo = {0};
        MemoryAllocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        MemoryAllocateInfo.allocationSize = Image->MemoryRequirements.size;
        MemoryAllocateInfo.memoryTypeIndex = MemoryType;
        VK_CHECK(vkAllocateMemory(Context->Device.LogicalDevice, &MemoryAllocateInfo, Context->Allocator, &Image->Memory));

        VK_CHECK(vkBindImageMemory(Context->Device.LogicalDevice, Image->Handle, Image->Memory, 0)); // TODO: Configurable memory offset

        // Report the memory as in-use.
        Bool8 IsDeviceMemory = (Image->MemoryFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        FMAllocateReport(Image->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);

        if (CreateView)
        {
            Image->View = 0;
            VulkanImageViewCreate(Context, Type, Format, Image, ViewAspectFlags);
        }
    }

void VulkanImageViewCreate(
    VulkanContext* Context,
    TextureType Type,
    VkFormat Format,
    VulkanImage* Image,
    VkImageAspectFlags AspectFlags)
    {
        VkImageViewCreateInfo ViewCreateInfo = {0};
        ViewCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ViewCreateInfo.image = Image->Handle;
        switch (Type) {
            case TEXTURE_TYPE_CUBE:
                ViewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_CUBE;
                break;
            default:
            case TEXTURE_TYPE_2D:
                ViewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
                break;
        }
        ViewCreateInfo.format = Format;
        ViewCreateInfo.subresourceRange.aspectMask = AspectFlags;

        // TODO: Make configurable
        ViewCreateInfo.subresourceRange.baseMipLevel = 0;
        ViewCreateInfo.subresourceRange.levelCount = 1;
        ViewCreateInfo.subresourceRange.baseArrayLayer = 0;
        ViewCreateInfo.subresourceRange.layerCount = Type == TEXTURE_TYPE_CUBE ? 6 : 1;

        VK_CHECK(vkCreateImageView(Context->Device.LogicalDevice, &ViewCreateInfo, Context->Allocator, &Image->View));
    }

void VulkanImageTransitionLayout(
    VulkanContext* Context,
    TextureType Type,
    VulkanCommandBuffer* CommandBuffer,
    VulkanImage* Image,
    VkFormat Format,
    VkImageLayout OldLayout,
    VkImageLayout NewLayout) {

        (void)Format;

        VkImageMemoryBarrier Barrier = {0};
        Barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        Barrier.oldLayout = OldLayout;
        Barrier.newLayout = NewLayout;
        Barrier.srcQueueFamilyIndex = Context->Device.GraphicsQueueIndex;
        Barrier.dstQueueFamilyIndex = Context->Device.GraphicsQueueIndex;
        Barrier.image = Image->Handle;
        Barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        Barrier.subresourceRange.baseMipLevel = 0;
        Barrier.subresourceRange.levelCount = 1;
        Barrier.subresourceRange.baseArrayLayer = 0;
        Barrier.subresourceRange.layerCount = Type == TEXTURE_TYPE_CUBE ? 6 : 1;

        VkPipelineStageFlags SourceStage;
        VkPipelineStageFlags DestinationStage;

        // we dont care about the old layout - transition to optimal layout
        if (OldLayout == VK_IMAGE_LAYOUT_UNDEFINED && NewLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        {
            Barrier.srcAccessMask = 0;
            Barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

            // we dont care what stage it is in
            SourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

            // for Copying
            DestinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        } else if (OldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && NewLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
        {
            Barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            Barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

            SourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;

            DestinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        } else if (OldLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL && NewLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
            // Transitioning from a transfer source layout to a shader-readonly layout.
            Barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
            Barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

            // From a copying stage to...
            SourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;

            // The fragment stage.
            DestinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        } else if (OldLayout == VK_IMAGE_LAYOUT_UNDEFINED && NewLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
            Barrier.srcAccessMask = 0;
            Barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

            // Don't care what stage the pipeline is in at the start.
            SourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

            // Used for copying
            DestinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        } else {
            FLERROR("Unsupported Image Layout Transition");
            return;
        }

        vkCmdPipelineBarrier(
            CommandBuffer->Handle,
            SourceStage, DestinationStage,
            0,
            0, 0,
            0, 0,
            1, &Barrier);

    }

void VulkanImageCopyFromBuffer(
    VulkanContext* Context,
    TextureType Type,
    VulkanImage* Image,
    VkBuffer Buffer,
    VulkanCommandBuffer* CommandBuffer) {

        (void)Context;

        VkBufferImageCopy Region;
        FMZeroMemory(&Region, sizeof(Region));
        Region.bufferOffset = 0;
        Region.bufferRowLength = 0;
        Region.bufferImageHeight = 0;

        
        Region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        Region.imageSubresource.mipLevel = 0;
        Region.imageSubresource.baseArrayLayer = 0;
        Region.imageSubresource.layerCount = Type == TEXTURE_TYPE_CUBE ? 6 : 1;

        Region.imageExtent.width = Image->Width;
        Region.imageExtent.height = Image->Height;
        Region.imageExtent.depth = 1;

        vkCmdCopyBufferToImage(
            CommandBuffer->Handle,
            Buffer,
            Image->Handle,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1,
            &Region);

    }

void VulkanImageCopyToBuffer(
    VulkanContext* Context,
    TextureType Type,
    VulkanImage* Image,
    VkBuffer Buffer,
    VulkanCommandBuffer* CommandBuffer) {
    VkBufferImageCopy Region = {};
    Region.bufferOffset = 0;
    Region.bufferRowLength = 0;
    Region.bufferImageHeight = 0;

    Region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    Region.imageSubresource.mipLevel = 0;
    Region.imageSubresource.baseArrayLayer = 0;
    Region.imageSubresource.layerCount = Type == TEXTURE_TYPE_CUBE ? 6 : 1;

    Region.imageExtent.width = Image->Width;
    Region.imageExtent.height = Image->Height;
    Region.imageExtent.depth = 1;

    vkCmdCopyImageToBuffer(
        CommandBuffer->Handle,
        Image->Handle,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        Buffer,
        1,
        &Region);
}

void VulkanImageCopyPixelToBuffer(
    VulkanContext* Context,
    TextureType Type,
    VulkanImage* Image,
    VkBuffer Buffer,
    UInt32 x,
    UInt32 y,
    VulkanCommandBuffer* CommandBuffer) {
    VkBufferImageCopy Region = {};
    Region.bufferOffset = 0;
    Region.bufferRowLength = 0;
    Region.bufferImageHeight = 0;

    Region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    Region.imageSubresource.mipLevel = 0;
    Region.imageSubresource.baseArrayLayer = 0;
    Region.imageSubresource.layerCount = Type == TEXTURE_TYPE_CUBE ? 6 : 1;

    Region.imageOffset.x = x;
    Region.imageOffset.y = y;
    Region.imageExtent.width = 1;
    Region.imageExtent.height = 1;
    Region.imageExtent.depth = 1;

    vkCmdCopyImageToBuffer(
        CommandBuffer->Handle,
        Image->Handle,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        Buffer,
        1,
        &Region);
}

void VulkanImageDestroy(VulkanContext* Context, VulkanImage* Image)
{
    if (Image->View) {
        vkDestroyImageView(Context->Device.LogicalDevice, Image->View, Context->Allocator);
        Image->View = 0;
    }
    if (Image->Memory) {
        vkFreeMemory(Context->Device.LogicalDevice, Image->Memory, Context->Allocator);
        Image->Memory = 0;
    }
    if (Image->Handle) {
        vkDestroyImage(Context->Device.LogicalDevice, Image->Handle, Context->Allocator);
        Image->Handle = 0;
    }

    // Report the memory as no longer in-use.
    Bool8 IsDeviceMemory = (Image->MemoryFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    FMFreeReport(Image->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);
    FMZeroMemory(&Image->MemoryRequirements, sizeof(VkMemoryRequirements));
}