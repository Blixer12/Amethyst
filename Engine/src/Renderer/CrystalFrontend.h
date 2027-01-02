/**
 * @file CrystalFrontend.h
 * @author Blixer12
 * @brief The Crystal frontend, which is the only thing the rest of the engine sees.
 * This is responsible for transferring any data to and from the Crystal backend in an
 * agnostic way.
 * 
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "CrystalDef.inl"
#include "Renderer/CrystalDef.inl"

struct Shader;
struct ShaderUniform;

/**
 * @brief Initializes Crystal's frontend/system. Should be called twice - once
 * to obtain the memory requirement (passing state=0), and a second time passing
 * allocated memory to state.
 * 
 * @param MemoryRequirement A pointer to hold the memory requirement for this system.
 * @param State A block of memory to hold state data, or 0 if obtaining memory requirement.
 * @param AppName The name of the application.
 * @return True on success; otherwise false.
 */
Bool8 CrystalInitialize(UInt64* MemoryRequirement, void* State, const char* AppName);

/**
 * @brief Shuts Crystal's system/frontend down.
 */
void CrystalShutdown(void* State);

/**
 * @brief Handles resize events.
 * 
 * @param Width The new window width.
 * @param Height The new window height.
 */
void CrystalOnResize(UInt16 Width, UInt16 Height);

/**
 * @brief Draws the next frame using the data provided in the render packet.
 * 
 * @param Packet A pointer to the render packet, which contains data on what should be rendered.
 * @return True on success; otherwise false.
 */
Bool8 CrystalDrawFrame(RenderPacket* Packet);

/**
 * @brief Sets the renderer viewport to the given rectangle. Must be done within a renderpass.
 *
 * @param Rectangle The viewport rectangle to be set.
 */
void CrystalViewportSet(Vec4 Rectangle);

/**
 * @brief Resets the viewport to the default, which matches the application window.
 * Must be done within a renderpass.
 */
void CrystalViewportReset();

/**
 * @brief Sets the renderer scissor to the given rectangle. Must be done within a renderpass.
 *
 * @param Rectangle The scissor rectangle to be set.
 */
void CrystalScissorSet(Vec4 Rectangle);

/**
 * @brief Resets the scissor to the default, which matches the application window.
 * Must be done within a renderpass.
 */
void CrystalScissorReset();

/**
 * @brief Creates a new texture.
 * 
 * @param Pixels The raw image data to be uploaded to the GPU.
 * @param Texture A pointer to the texture to be loaded.
 */
void CrystalTextureCreate(const UInt8* Pixels, struct Texture* Texture);

/**
 * @brief Destroys the given texture, releasing internal resources from the GPU.
 * 
 * @param Texture A pointer to the texture to be destroyed.
 */
void CrystalTextureDestroy(struct Texture* Texture);

/**
 * @brief Creates a new writeable texture with no data written to it.
 *
 * @param Texture A pointer to the texture to hold the resources.
 */
void CrystalTextureCreateWriteable(Texture* Texture);

/**
 * @brief Resizes a texture. There is no check at this level to see if the
 * texture is writeable. Internal resources are destroyed and re-created at
 * the new resolution. Data is lost and would need to be reloaded.
 *
 * @param Texture A pointer to the texture to be resized.
 * @param Width The new width in pixels.
 * @param Height The new height in pixels.
 */
void CrystalTextureResize(Texture* Texture, UInt32 Width, UInt32 Height);

/**
 * @brief Writes the given data to the provided texture.
 *
 * @param Texture A pointer to the texture to be written to. NOTE: Must be a writeable texture.
 * @param Offset The offset in bytes from the beginning of the data to be written.
 * @param Size The number of bytes to be written.
 * @param Pixels The raw image data to be written.
 */
void CrystalTextureWriteData(Texture* Texture, UInt32 Offset, UInt32 Size, const UInt8* Pixels);

/**
 * @brief Reads the given data from the provided texture.
 *
 * @param Texture A pointer to the texture to be read from.
 * @param Offset The offset in bytes from the beginning of the data to be read.
 * @param Size The number of bytes to be read.
 * @param OutMemory A pointer to a block of memory to write the read data to.
 */
void CrystalTextureReadData(Texture* Texture, UInt32 Offset, UInt32 Size, void** OutMemory);

/**
 * @brief Reads a pixel from the provided texture at the given x/y coordinate.
 * 
 * @param Texture A pointer to the texture to be read from.
 * @param x The pixel x-coordinate.
 * @param y The pixel y-coordinate.
 * @param OutRGBA A pointer to an array of u8s to hold the pixel data (should be sizeof(UInt8) * 4)
 */
void CrystalTextureReadPixel(Texture* Texture, UInt32 x, UInt32 y, UInt8** OutRGBA);

/**
 * @brief Acquiores GPU resources and uploads geometry data.
 * 
 * @param Geometry A pointer to the geometry to acquire resources for.
 * @param VertexSize The size of each vertex.
 * @param VertexCount The number of vertices.
 * @param Vertices The vertex array.
 * @param IndexSize The size of each index.
 * @param IndexCount The number of indices.
 * @param Indices The index array.
 * @return True on success; otherwise false.
 */
Bool8 CrystalCreateGeometry(struct Geometry* Geometry, UInt32 VertexSize, UInt32 VertexCount, const void* Vertices, UInt32 IndexSize, UInt32 IndexCount, const void* Indices);

/**
 * @brief Destroys the given geometry, releasing GPU resources.
 * 
 * @param Geometry A pointer to the geometry to be destroyed.
 */
void CrystalDestroyGeometry(struct Geometry* Geometry);

/**
 * @brief Draws the given geometry. Should only be called inside a renderpass, within a frame.
 *
 * @param Data The render data of the geometry to be drawn.
 */
void CrystalDrawGeometry(GeometryRenderData* Data);

/**
 * @brief Begins the given renderpass.
 *
 * @param Renderpass A pointer to the renderpass to begin.
 * @param Target A pointer to the render target to be used.
 * @return True on success; otherwise false.
 */
Bool8 CrystalRenderpassBegin(Renderpass* Renderpass, RenderTarget* Target);

/**
 * @brief Ends the given renderpass.
 *
 * @param Renderpass A pointer to the renderpass to end.
 * @return True on success; otherwise false.
 */
Bool8 CrystalRenderpassEnd(Renderpass* Renderpass);

/**
 * @brief Creates internal shader resources using the provided parameters.
 * 
 * @param Shader A pointer to the shader.
 * @param Renderpass A pointer to the renderpass to be associated with the shader.
 * @param StageCount The total number of stages.
 * @param StageFilenames An array of shader stage filenames to be loaded. Should align with stages array.
 * @param Stages A array of ShaderStages indicating what render stages (vertex, fragment, etc.) used in this shader.
 * @returns Bool8 True on success; otherwise false.
 */
Bool8 CrystalShaderCreate(struct Shader* Shader, const ShaderConfig* Config, Renderpass* Renderpass, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages);

/**
 * @brief Destroys the given shader and releases any resources held by it.
 * @param Shader A pointer to the shader to be destroyed.
 */
void CrystalShaderDestroy(struct Shader* Shader);

/**
 * @brief Initializes a configured shader. Will be automatically destroyed if this step fails.
 * Must be done after CrystalShaderCreate().
 *
 * @param Shader A pointer to the shader to be initialized.
 * @return True on success; otherwise false.
 */
Bool8 CrystalShaderInitialize(struct Shader* Shader);

/**
 * @brief Uses the given shader, activating it for updates to attributes, uniforms and such,
 * and for use in draw calls.
 *
 * @param Shader A pointer to the shader to be used.
 * @return True on success; otherwise false.
 */
Bool8 CrystalShaderUse(struct Shader* Shader);

/**
 * @brief Binds global resources for use and updating.
 *
 * @param Shader A pointer to the shader whose globals are to be bound.
 * @return True on success; otherwise false.
 */
Bool8 CrystalShaderBindGlobals(struct Shader* Shader);

/**
 * @brief Binds instance resources for use and updating.
 *
 * @param Shader A pointer to the shader whose instance resources are to be bound.
 * @param InstanceID The identifier of the instance to be bound.
 * @return True on success; otherwise false.
 */
Bool8 CrystalShaderBindInstance(struct Shader* Shader, UInt32 InstanceID);

/**
 * @brief Applies global data to the uniform buffer.
 *
 * @param Shader A pointer to the shader to apply the global data for.
 * @return True on success; otherwise false.
 */
Bool8 CrystalShaderApplyGlobals(struct Shader* Shader);

/**
 * @brief Applies data for the currently bound instance.
 *
 * @param Shader A pointer to the shader to apply the instance data for.
 * @param NeedsUpdate Indicates Indicates if the shader uniforms need to be updated or just bound.
 * @return True on success; otherwise false.
 */
Bool8 CrystalShaderApplyInstance(struct Shader* Shader, Bool8 NeedsUpdate);

/**
 * @brief Acquires internal instance-level resources and provides an instance id.
 *
 * @param Shader A pointer to the shader to acquire resources from.
 * @param InstanceID A pointer to hold the new instance identifier.
 * @return True on success; otherwise false.
 */
Bool8 CrystalShaderAcquireInstanceResources(struct Shader* Shader, TextureMap** Maps, UInt32* InstanceID);

/**
 * @brief Releases internal instance-level resources for the given instance id.
 *
 * @param Shader A pointer to the shader to release resources from.
 * @param InstanceID The instance identifier whose resources are to be released.
 * @return True on success; otherwise false.
 */
Bool8 CrystalShaderReleaseInstanceResources(struct Shader* Shader, UInt32 InstanceID);

/**
 * @brief Sets the uniform of the given shader to the provided value.
 * 
 * @param Shader A pointer to the shader.
 * @param Uniform A constant pointer to the uniform.
 * @param Value A pointer to the value to be set.
 * @return Bool8 True on success; otherwise false.
 */
Bool8 CrystalSetUniform(struct Shader* Shader, struct ShaderUniform* Uniform, const void* Value);

/**
 * @brief Acquires internal resources for the given texture map.
 *
 * @param Map A pointer to the texture map to obtain resources for.
 * @return True on success; otherwise false.
 */
Bool8 CrystalTextureMapAcquireResources(struct TextureMap* Map);

/**
 * @brief Releases internal resources for the given texture map.
 *
 * @param Map A pointer to the texture map to release resources from.
 */
void CrystalTextureMapReleaseResources(struct TextureMap* Map);

/**
 * @brief Creates a new render target using the provided data.
 *
 * @param AttachmentCount The number of attachments.
 * @param Attachments An array of attachments.
 * @param Renderpass A pointer to the renderpass the render target is associated with.
 * @param Width The width of the render target in pixels.
 * @param Height The height of the render target in pixels.
 * @param Target A pointer to hold the newly created render target.
 */
Bool8 CrystalRenderTargetCreate(UInt8 AttachmentCount, RenderTargetAttachment* Attachments, Renderpass* Renderpass, UInt32 Width, UInt32 Height, RenderTarget* Target);

/**
 * @brief Destroys the provided render target.
 *
 * @param Target A pointer to the render target to be destroyed.
 * @param FreeInternalMemory Indicates if internal memory should be freed.
 */
void CrystalRenderTargetDestroy(RenderTarget* Target, Bool8 FreeInternalMemory);

/**
 * @brief Attempts to get the window render target at the given index.
 *
 * @param Index The index of the attachment to get. Must be within the range of window render target count.
 * @return A pointer to a texture attachment if successful; otherwise 0.
 */
Texture* CrystalWindowAttachmentGet(UInt8 Index);

/**
 * @brief Returns a pointer to the main depth texture target.
 * 
 * @param Index The index of the attachment to get. Must be within the range of window render target count.
 * @return A pointer to a texture attachment if successful; otherwise 0.
 */
Texture* CrystalDepthAttachmentGet(UInt8 Index);

/**
 * @brief Returns the current window attachment index.
 */
FAPI UInt8 CrystalWindowAttachmentIndexGet();

/**
 * @brief Returns the number of attachments required for window-based render targets.
 */
FAPI UInt8 CrystalWindowAttachmentCountGet();


/**
 * @brief Creates a new renderpass.
 *
 * @param Config A constant pointer to the configuration to be used when creating the renderpass.
 * @param Renderpass A pointer to the generic renderpass.
 */
Bool8 CrystalRenderpassCreate(const RenderpassConfig* Config, Renderpass* Renderpass);

/**
 * @brief Destroys the given renderpass.
 *
 * @param Renderpass A pointer to the renderpass to be destroyed.
 */
void CrystalRenderpassDestroy(Renderpass* Renderpass);

/**
 * @brief Indicates if Crystal is capable of multi-threading.
 */
Bool8 CrystalIsMultithreaded();

/**
 * @brief Indicates if the provided flag is enabled. If multiple
 * flags are passed, all must be set for this to return true.
 *
 * @param Flag The flag to be checked.
 * @return True if the flag(s) set; otherwise false.
 */
FAPI Bool8 CrystalFlagEnabled(CrystalConfigFlags Flag);

/**
 * @brief Sets whether the included flag(s) are enabled or not. If multiple flags
 * are passed, multiple are set at once.
 *
 * @param Flag The flag to be checked.
 * @param Enabled Indicates whether or not to enable the flag(s).
 */
FAPI void CrystalFlagSetEnabled(CrystalConfigFlags Flag, Bool8 Enabled);

/**
 * @brief Creates a new renderbuffer to hold data for a given purpose/use. Backed by a
 * renderer-backend-specific buffer resource.
 *
 * @param Type The type of buffer, indicating it's use (i.e. vertex/index data, uniforms, etc.)
 * @param TotalSize The total size in bytes of the buffer.
 * @param UseFreelist Indicates if the buffer should use a freelist to track allocations.
 * @param OutBuffer A pointer to hold the newly created buffer.
 * @return True on success; otherwise false.
 */
Bool8 CrystalRenderbufferCreate(RenderbufferType Type, UInt64 TotalSize, Bool8 UseFreelist, Renderbuffer* OutBuffer);

/**
 * @brief Destroys the given renderbuffer.
 *
 * @param Buffer A pointer to the buffer to be destroyed.
 */
void CrystalRenderbufferDestroy(Renderbuffer* Buffer);

/**
 * @brief Binds the given buffer at the provided offset.
 *
 * @param Buffer A pointer to the buffer to bind.
 * @param Offset The offset in bytes from the beginning of the buffer.
 * @returns True on success; otherwise false.
 */
Bool8 CrystalRenderbufferBind(Renderbuffer* Buffer, UInt64 Offset);

/**
 * @brief Unbinds the given buffer.
 *
 * @param Buffer A pointer to the buffer to be unbound.
 * @returns True on success; otherwise false.
 */
Bool8 CrystalRenderbufferUnbind(Renderbuffer* Buffer);

/**
 * @brief Maps memory from the given buffer in the provided range to a block of memory and returns it.
 * This memory should be considered invalid once unmapped.
 * @param Buffer A pointer to the buffer to map.
 * @param Offset The number of bytes from the beginning of the buffer to map.
 * @param Size The amount of memory in the buffer to map.
 * @returns A mapped block of memory. Freed and invalid once unmapped.
 */
void* CrystalRenderbufferMapMemory(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);

/**
 * @brief Unmaps memory from the given buffer in the provided range to a block of memory.
 * This memory should be considered invalid once unmapped.
 * @param Buffer A pointer to the buffer to unmap.
 * @param Offset The number of bytes from the beginning of the buffer to unmap.
 * @param Size The amount of memory in the buffer to unmap.
 */
void CrystalRenderbufferUnmapMemory(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);

/**
 * @brief Flushes buffer memory at the given range. Should be done after a write.
 * @param Buffer A pointer to the buffer to flush.
 * @param Offset The number of bytes from the beginning of the buffer to flush.
 * @param Size The amount of memory in the buffer to flush.
 * @returns True on success; otherwise false.
 */
Bool8 CrystalRenderbufferFlush(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);

/**
 * @brief Reads memory from the provided buffer at the given range to the output variable.
 * @param Buffer A pointer to the buffer to read from.
 * @param Offset The number of bytes from the beginning of the buffer to read.
 * @param Size The amount of memory in the buffer to read.
 * @param OutMemory A pointer to a block of memory to read to. Must be of appropriate size.
 * @returns True on success; otherwise false.
 */
Bool8 CrystalRenderbufferRead(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, void** OutMemory);

/**
 * @brief Resizes the given buffer to NewTotalSize. NewTotalSize must be
 * greater than the current buffer size. Data from the old internal buffer is copied
 * over.
 *
 * @param Buffer A pointer to the buffer to be resized.
 * @param NewTotalSize The new size in bytes. Must be larger than the current size.
 * @returns True on success; otherwise false.
 */
Bool8 CrystalRenderbufferResize(Renderbuffer* Buffer, UInt64 NewTotalSize);

/**
 * @brief Attempts to allocate memory from the given buffer. Should only be used on
 * buffers that were created with UseFreelist = true.
 *
 * @param Buffer A pointer to the buffer to be allocated from.
 * @param Size The size in bytes to allocate.
 * @param OutOffset A pointer to hold the offset in bytes of the allocation from the beginning of the buffer.
 * @return True on success; otherwise false.
 */
Bool8 CrystalRenderbufferAllocate(Renderbuffer* Buffer, UInt64 Size, UInt64* OutOffset);

/**
 * @brief Frees memory from the given buffer.
 *
 * @param Buffer A pointer to the buffer to be freed from.
 * @param Size The size in bytes to free.
 * @param Offset The offset in bytes from the beginning of the buffer to free.
 * @return True on success; otherwise false.
 */
Bool8 CrystalRenderbufferFree(Renderbuffer* Buffer, UInt64 Size, UInt64 Offset);

/**
 * @brief Loads provided data into the specified rage of the given buffer.
 *
 * @param Buffer A pointer to the buffer to load data into.
 * @param Offset The offset in bytes from the beginning of the buffer.
 * @param Size The size of the data in bytes to be loaded.
 * @param Data The data to be loaded.
 * @returns True on success; otherwise false.
 */
Bool8 CrystalRenderbufferLoadRange(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, const void* Data);

/**
 * @brief Copies data in the specified rage fron the source to the destination buffer.
 *
 * @param Source A pointer to the source buffer to copy data from.
 * @param SourceOffset The offset in bytes from the beginning of the source buffer.
 * @param Dest A pointer to the destination buffer to copy data to.
 * @param DestOffset The offset in bytes from the beginning of the destination buffer.
 * @param Size The size of the data in bytes to be copied.
 * @returns True on success; otherwise false.
 */
Bool8 CrystalRenderbufferCopyRange(Renderbuffer* Source, UInt64 SourceOffset, Renderbuffer* Dest, UInt64 DestOffset, UInt64 Size);

/**
 * @brief Attempts to draw the contents of the provided buffer at the given offset
 * and element count. Only meant to be used with vertex and index buffers.
 * 
 * @param Buffer A pointer to the buffer to be drawn.
 * @param Offset The offset in bytes from the beginning of the buffer.
 * @param ElementCount The number of elements to be drawn.
 * @param BindOnly Only bind the buffer, but don't draw.
 * @return True on success; otherwise false.
 */
Bool8 CrystalRenderbufferDraw(Renderbuffer* Buffer, UInt64 Offset, UInt32 ElementCount, Bool8 BindOnly);