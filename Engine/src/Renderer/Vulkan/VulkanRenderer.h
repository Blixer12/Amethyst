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
#include "Renderer/CrystalDef.inl"
#include "Resources/ResourceDef.h"

struct Shader;
struct ShaderUniform;

Bool8 VulkanRendererInitialize(CrystalBackend* Backend, const CrystalBackendConfig* Config, UInt8* WindowRenderTargetCount);
void VulkanRendererShutdown(CrystalBackend* Backend);

void VulkanRendererOnResized(CrystalBackend* Backend, UInt16 Width, UInt16 Height);

Bool8 VulkanRendererBeginFrame(CrystalBackend* Backend, Float32 DeltaTime);
Bool8 VulkanRendererEndFrame(CrystalBackend* Backend, Float32 DeltaTime);

void VulkanRendererViewportSet(Vec4 Rectangle);
void VulkanRendererViewportReset();
void VulkanRendererScissorSet(Vec4 Rectangle);
void VulkanRendererScissorReset();

Bool8 VulkanRenderpassCreate(const RenderpassConfig* Config, Renderpass* OutRenderpass);
void VulkanRenderpassDestroy(Renderpass* Renderpass);

Bool8 VulkanRendererRenderpassBegin(Renderpass* Renderpass, RenderTarget* Target);
Bool8 VulkanRendererRenderpassEnd(Renderpass* Renderpass);

void VulkanRendererDrawGeometry(GeometryRenderData* Data);

void VulkanRendererTextureCreate(const UInt8* Pixels, Texture* Texture);
void VulkanRendererTextureDestroy(Texture* Texture);
void VulkanRendererTextureCreateWriteable(Texture* Texture);

void VulkanRendererTextureResize(Texture* Texture, UInt32 Width, UInt32 Height);

void VulkanRendererTextureWriteData(Texture* Texture, UInt32 Offset, UInt32 Size, const UInt8* Pixels);
void VulkanRendererTextureReadData(Texture* Texture, UInt32 Offset, UInt32 Size, void** OutMemory);

void VulkanRendererTextureReadPixel(Texture* Texture, UInt32 X, UInt32 Y, UInt8** OutRGBA);

Bool8 VulkanRendererCreateGeometry(struct Geometry* Geometry, UInt32 VertexSize, UInt32 VertexCount, const void* Vertices, UInt32 IndexSize, UInt32 IndexCount, const void* Indices);
void VulkanRendererDestroyGeometry(struct Geometry* Geometry);

Bool8 VulkanRendererShaderCreate(struct Shader* Shader, const ShaderConfig* Config, Renderpass* Renderpass, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages);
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

Bool8 VulkanRendererRenderTargetCreate(UInt8 AttachmentCount, RenderTargetAttachment* Attachments, Renderpass* Renderpass, UInt32 Width, UInt32 Height, RenderTarget* Target);
void VulkanRendererRenderTargetDestroy(RenderTarget* Target, Bool8 FreeInternalMemory);

Texture* VulkanRendererWindowAttachmentGet(UInt8 Index);
Texture* VulkanRendererDepthAttachmentGet(UInt8 Index);
UInt8 VulkanRendererWindowAttachmentIndexGet();
UInt8 VulkanRendererWindowAttachmentCountGet();

Bool8 VulkanRendererIsMultithreaded();

Bool8 VulkanRendererFlagEnabled(CrystalConfigFlags Flag);
void VulkanRendererFlagSetEnabled(CrystalConfigFlags Flag, Bool8 Enabled);

Bool8 VulkanBufferCreateInternal(Renderbuffer* Buffer);
void VulkanBufferDestroyInternal(Renderbuffer* Buffer);
Bool8 VulkanBufferResize(Renderbuffer* Buffer, UInt64 NewSize);
Bool8 VulkanBufferBind(Renderbuffer* Buffer, UInt64 Offset);
Bool8 VulkanBufferUnbind(Renderbuffer* Buffer);
void* VulkanBufferMapMemory(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);
void VulkanBufferUnmapMemory(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);
Bool8 VulkanBufferFlush(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);
Bool8 VulkanBufferRead(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, void** OutMemory);
Bool8 VulkanBufferLoadRange(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, const void* Data);
Bool8 VulkanBufferCopyRange(Renderbuffer* Source, UInt64 SourceOffset, Renderbuffer* Dest, UInt64 DestOffset, UInt64 Size);
Bool8 VulkanBufferDraw(Renderbuffer* Buffer, UInt64 Offset, UInt32 ElementCount, Bool8 BindOnly);