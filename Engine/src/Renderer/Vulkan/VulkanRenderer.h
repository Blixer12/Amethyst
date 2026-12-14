/**
 * @file VulkanRenderer.h
 * @author Blixer12
 * @brief This file contains the Vulkan implementation of the Crystal renderer backend.
 * All Vulkan calls are made behind this facade to keep the rest of the engine
 * unaware about the inner workings of Vulkan.
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Renderer/CrystalBackend.h"
#include "Resources/ResourceDef.h"

struct Shader;
struct ShaderUniform;

/**
 * @brief Initializes the Vulkan backend.
 * 
 * @param Backend A pointer to the generic backend interface.
 * @param AppName The name of the application.
 * @return True if initialized successfully; otherwise false.
 */
Bool8 VulkanRendererInitialize(CrystalBackend* Backend, const char* AppName);

/**
 * @brief Shuts the Vulkan renderer backend down.
 * 
 * @param Backend A pointer to the generic backend interface.
 */
void VulkanRendererShutdown(CrystalBackend* Backend);

/**
 * @brief Handles window resizes.
 * 
 * @param Backend A pointer to the generic backend interface.
 * @param Width The new window width.
 * @param Height The new window height.
 */
void VulkanRendererOnResized(CrystalBackend* Backend, UInt16 Width, UInt16 Height);

/**
 * @brief Performs setup routines required at the start of a frame.
 * @note A false result does not necessarily indicate failure. It can also specify that
 * the backend is simply not in a state capable of drawing a frame at the moment, and 
 * that it should be attempted again on the next loop. End frame does not need to (and
 * should not) be called if this is the case.
 * @param Backend A pointer to the generic backend interface.
 * @param DeltaTime The time in seconds since the last frame.
 * @return True if successful; otherwise false. 
 */
Bool8 VulkanRendererBeginFrame(CrystalBackend* Backend, Float32 DeltaTime);


/**
 * @brief Performs routines required to draw a frame, such as presentation. Should only be called
 * after a successful return of begin_frame.
 * 
 * @param Backend A pointer to the generic backend interface.
 * @param DeltaTime The time in seconds since the last frame.
 * @return True on success; otherwise false.
 */
Bool8 VulkanRendererEndFrame(CrystalBackend* Backend, Float32 DeltaTime);

/**
 * @brief Begins a renderpass with the given id.
 * 
 * @param Backend A pointer to the generic backend interface.
 * @param RenderpassID The identifier of the renderpass to begin.
 * @return True on success; otherwise false.
 */
Bool8 VulkanRendererBeginRenderpass(struct CrystalBackend* Backend, UInt8 RenderpassID);

/**
 * @brief Ends a renderpass with the given id.
 * 
 * @param Backend A pointer to the generic backend interface.
 * @param RenderpassID The identifier of the renderpass to end.
 * @return True on success; otherwise false.
 */
Bool8 VulkanRendererEndRenderpass(struct CrystalBackend* Backend, UInt8 RenderpassID);

/**
 * @brief Draws the given geometry. Should only be called inside a renderpass, within a frame.
 * 
 * @param Data The render data of the geometry to be drawn.
 */
void VulkanRendererDrawGeometry(GeometryRenderData Data);

/**
 * @brief Creates a Vulkan-specific texture, acquiring internal resources as needed.
 * 
 * @param Pixels The raw image data used for the texture.
 * @param Texture A pointer to the texture to hold the resources.
 */
void VulkanRendererTextureCreate(const UInt8* Pixels, Texture* Texture);

/**
 * @brief Destroys the given texture, releasing internal resources.
 * 
 * @param Texture A pointer to the texture to be destroyed.
 */
void VulkanRendererTextureDestroy(Texture* Texture);

/**
 * @brief Creates a new writeable texture with no data written to it.
 * 
 * @param Texture A pointer to the texture to hold the resources.
 */
void VulkanRendererTextureCreateWriteable(Texture* Texture);

/**
 * @brief Resizes a texture. There is no check at this level to see if the
 * texture is writeable. Internal resources are destroyed and re-created at
 * the new resolution. Data is lost and would need to be reloaded.
 * 
 * @param Texture A pointer to the texture to be resized.
 * @param Width The new width in pixels.
 * @param Height The new height in pixels.
 */
void VulkanRendererTextureResize(Texture* Texture, UInt32 Width, UInt32 Height);

/**
 * @brief Writes the given data to the provided texture.
 * NOTE: At this level, this can either be a writeable or non-writeable texture because
 * this also handles the initial texture load. The texture system itself should be
 * responsible for blocking write requests to non-writeable textures.
 * 
 * @param Texture A pointer to the texture to be written to. 
 * @param Offset The offset in bytes from the beginning of the data to be written.
 * @param Size The number of bytes to be written.
 * @param Pixels The raw image data to be written.
 */
void VulkanRendererTextureWriteData(Texture* Texture, UInt32 Offset, UInt32 Size, const UInt8* Pixels);

/**
 * @brief Creates Vulkan-specific internal resources for the given geometry using
 * the data provided.
 * 
 * @param Geometry A pointer to the geometry to be created.
 * @param VertexSize The size of a single vertex.
 * @param VertexCount The total number of vertices.
 * @param Vertices An array of vertices.
 * @param IndexSize The size of an individual index.
 * @param IndexCount The total number of indices.
 * @param Indices An array of indices.
 * @return True on success; otherwise false.
 */
Bool8 VulkanRendererCreateGeometry(struct Geometry* Geometry, UInt32 VertexSize, UInt32 VertexCount, const void* Vertices, UInt32 IndexSize, UInt32 IndexCount, const void* Indices);

/**
 * @brief Destroys the given geometry, releasing internal resources.
 * 
 * @param Geometry A pointer to the geometry to be destroyed.
 */
void VulkanRendererDestroyGeometry(struct Geometry* Geometry);

Bool8 VulkanRendererShaderCreate(struct Shader* Shader, UInt8 RenderpassID, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages);
void VulkanRendererShaderDestroy(struct Shader* Shader);

Bool8 VulkanRendererShaderInitialize(struct Shader* Shader);
Bool8 VulkanRendererShaderUse(struct Shader* Shader);
Bool8 VulkanRendererShaderBindGlobals(struct Shader* Shader);
Bool8 VulkanRendererShaderBindInstance(struct Shader* Shader, UInt32 InstanceID);
Bool8 VulkanRendererShaderApplyGlobals(struct Shader* Shader);
Bool8 VulkanRendererShaderApplyInstance(struct Shader* Shader, Bool8 NeedsUpdate);
Bool8 VulkanRendererShaderAcquireInstanceResources(struct Shader* Shader, TextureMap** Maps, UInt32* InstanceID);
Bool8 VulkanRendererShaderReleaseInstanceResources(struct Shader* Shader, UInt32 InstanceID);
Bool8 VulkanRendererSetUniform(struct Shader* Shader, struct ShaderUniform* Uniform, const void* Value);
Bool8 VulkanRendererShaderSetSampler(struct Shader* Shader, UInt32 Location, Texture* Texture);

Bool8 VulkanRendererTextureMapAcquireResources(TextureMap* Map);
void VulkanRendererTextureMapReleaseResources(TextureMap* Map);