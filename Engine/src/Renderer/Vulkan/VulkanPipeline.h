/**
 * @file VulkanPipeline.h
 * @author Blixer12
 * @brief This file contains a Vulkan pipeline, which is responsible for combining
 * items such as the shader modules, attributes, uniforms/descriptors, viewport/scissor,
 * 
 * @version 1.1
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "VulkanDef.inl"


/**
 * @brief Creates a new Vulkan pipeline.
 * 
 * @param Context A pointer to the Vulkan context.
 * @param Config A constant pointer too the configuration to be used in creating this pipeline
 * @param Pipeline A pointer to hold the newly-created pipeline.
 * @return True on success; otherwise false.
 */
Bool8 VulkanGraphicsPipelineCreate(VulkanContext* Context, const VulkanPipelineConfig* Config, VulkanPipeline* Pipeline);


/**
 * @brief Destroys the given pipeline.
 * 
 * @param Context A pointer to the Vulkan context.
 * @param Pipeline A pointer to the pipeline to be destroyed.
 */
void VulkanPipelineDestroy(VulkanContext* Context, VulkanPipeline* Pipeline);


/**
 * @brief Binds the given pipeline for use. This must be done within a renderpass.
 * 
 * @param CommandBuffer The command buffer to assign the bind command to.
 * @param BindPoint The pipeline bind point (typically bind_point_graphics)
 * @param Pipeline A pointer to the pipeline to be bound.
 */
void VulkanPipelineBind(VulkanCommandBuffer* CommandBuffer, VkPipelineBindPoint BindPoint, VulkanPipeline* Pipeline);