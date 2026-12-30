/**
 * @file VulkanImage.h
 * @author Blixer12
 * @brief The implementation of the Vulkan image, which can be thought of as a texture.
 * 
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "VulkanDef.inl"

/**
 * @brief Creates a new Vulkan image.
 * 
 * @param Context A pointer to the Vulkan context.
 * @param Type The type of texture. Provides hints to creation.
 * @param Width The width of the image. For cubemaps, this is for each side of the cube.
 * @param Height The height of the image. For cubemaps, this is for each side of the cube.
 * @param Format The format of the image.
 * @param Tiling The image tiling mode.
 * @param Usage The image usage.
 * @param MemoryFlags Memory flags for the memory used by the image.
 * @param CreateView Indicates if a view should be created with the image.
 * @param ViewAspectFlags Aspect flags to be used when creating the view, if applicable.
 * @param Image A pointer to hold the newly-created image.
 */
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
    VulkanImage* Image);


/**
 * @brief Creates a view for the given image.
 * 
 * @param Context A pointer to the Vulkan context.
 * @param Type The type of texture. Provides hints to creation.
 * @param Format The image format.
 * @param Image A pointer to the image to associate the view with.
 * @param AspectFlags Aspect flags to be used when creating the view, if applicable.
 */
void VulkanImageViewCreate(
    VulkanContext* Context,
    TextureType Type,
    VkFormat Format,
    VulkanImage* Image,
    VkImageAspectFlags AspectFlags);

/**
 * @brief Transitions the provided image from OldLayout to NewLayout.
 * 
 * @param Context A pointer to the Vulkan context.
 * @param Type The type of texture. Provides hints to creation.
 * @param CommandBuffer A pointer to the command buffer to be used.
 * @param Image A pointer to the image whose layout will be transitioned.
 * @param Format The image format.
 * @param OldLayout The old layout.
 * @param NewLayout The new layout.
 */
void VulkanImageTransitionLayout(
    VulkanContext* Context,
    TextureType Type,
    VulkanCommandBuffer* CommandBuffer,
    VulkanImage* Image,
    VkFormat Format,
    VkImageLayout OldLayout,
    VkImageLayout NewLayout);

/**
 * Copies data in the buffer to the provided image
 * @param Context The Vulkan context
 * @param Type The type of texture. Provides hints to creation.
 * @param Image the image to copy the buffers data to
 * @param Buffer The buffer whose data will be copied
 * @param CommandBuffer A pointer to the command buffer to be used.
 */
void VulkanImageCopyFromBuffer(
    VulkanContext* Context,
    TextureType Type,
    VulkanImage* Image,
    VkBuffer Buffer,
    VulkanCommandBuffer* CommandBuffer);

/**
 * @brief Copies data in the provided image to the given buffer.
 *
 * @param Context The Vulkan context.
 * @param Type The type of texture. Provides hints to layer count.
 * @param Image The image to copy the image's data from.
 * @param Buffer The buffer to copy to.
 * @param CommandBuffer The command buffer to be used for the copy.
 */
void VulkanImageCopyToBuffer(
    VulkanContext* Context,
    TextureType Type,
    VulkanImage* Image,
    VkBuffer Buffer,
    VulkanCommandBuffer* CommandBuffer);

/**
 * @brief Copies a single pixel's data from the given image to the provided buffer.
 * 
 * @param Context The Vulkan context.
 * @param Type The type of texture. Provides hints to layer count.
 * @param Image The image to copy the image's data from.
 * @param Buffer The buffer to copy to.
 * @param x The x-coordinate of the pixel to copy.
 * @param y The y-coordinate of the pixel to copy.
 * @param CommandBuffer The command buffer to be used for the copy.
 */
void VulkanImageCopyPixelToBuffer(
    VulkanContext* Context,
    TextureType Type,
    VulkanImage* Image,
    VkBuffer Buffer,
    UInt32 x,
    UInt32 y,
    VulkanCommandBuffer* CommandBuffer);


/**
 * @brief Destroys the given image.
 * 
 * @param Context A pointer to the Vulkan context.
 * @param Image A pointer to the image to be destroyed.
 */
void VulkanImageDestroy(VulkanContext* Context, VulkanImage* Image);