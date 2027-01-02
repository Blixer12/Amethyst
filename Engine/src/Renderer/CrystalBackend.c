#include "CrystalBackend.h"

#include "Vulkan/VulkanRenderer.h"
#include "Core/Memory.h"

Bool8 CrystalBackendCreate(CrystalBackendType Type, CrystalBackend* Backend)
{
    if (Type == CRYSTAL_BACKEND_TYPE_VULKAN) {
        Backend->Initialize = VulkanRendererInitialize;
        Backend->Shutdown = VulkanRendererShutdown;

        Backend->BeginFrame = VulkanRendererBeginFrame;
        Backend->EndFrame = VulkanRendererEndFrame;

        Backend->Resized = VulkanRendererOnResized;

        Backend->ViewportSet = VulkanRendererViewportSet;
        Backend->ViewportReset = VulkanRendererViewportReset;
        Backend->ScissorSet = VulkanRendererScissorSet;
        Backend->ScissorReset = VulkanRendererScissorReset;
        
        Backend->DrawGeometry = VulkanRendererDrawGeometry;

        Backend->RenderpassBegin = VulkanRendererRenderpassBegin;
        Backend->RenderpassEnd = VulkanRendererRenderpassEnd;

        Backend->TextureCreate = VulkanRendererTextureCreate;
        Backend->TextureDestroy = VulkanRendererTextureDestroy;

        Backend->TextureCreateWriteable = VulkanRendererTextureCreateWriteable;
        Backend->TextureResize = VulkanRendererTextureResize;
        Backend->TextureWriteData = VulkanRendererTextureWriteData;
        Backend->TextureReadData = VulkanRendererTextureReadData;
        Backend->TextureReadPixel = VulkanRendererTextureReadPixel;

        Backend->CreateGeometry = VulkanRendererCreateGeometry;
        Backend->DestroyGeometry = VulkanRendererDestroyGeometry;

        Backend->ShaderCreate = VulkanRendererShaderCreate;
        Backend->ShaderDestroy = VulkanRendererShaderDestroy;

        Backend->ShaderInitialize = VulkanRendererShaderInitialize;
        Backend->ShaderUse = VulkanRendererShaderUse;

        Backend->ShaderSetUniform = VulkanRendererSetUniform;

        Backend->ShaderBindGlobals = VulkanRendererShaderBindGlobals;
        Backend->ShaderBindInstance = VulkanRendererShaderBindInstance;

        Backend->ShaderApplyGlobals = VulkanRendererShaderApplyGlobals;
        Backend->ShaderApplyInstance = VulkanRendererShaderApplyInstance;

        Backend->ShaderAcquireInstanceResources = VulkanRendererShaderAcquireInstanceResources;
        Backend->ShaderReleaseInstanceResources = VulkanRendererShaderReleaseInstanceResources;

        Backend->TextureMapAcquireResources = VulkanRendererTextureMapAcquireResources;
        Backend->TextureMapReleaseResources = VulkanRendererTextureMapReleaseResources;

        Backend->RenderTargetCreate = VulkanRendererRenderTargetCreate;
        Backend->RenderTargetDestroy = VulkanRendererRenderTargetDestroy;

        Backend->RenderpassCreate = VulkanRenderpassCreate;
        Backend->RenderpassDestroy = VulkanRenderpassDestroy;
        Backend->WindowAttachmentGet = VulkanRendererWindowAttachmentGet;
        Backend->DepthAttachmentGet = VulkanRendererDepthAttachmentGet;
        Backend->WindowAttachmentIndexGet = VulkanRendererWindowAttachmentIndexGet;
        Backend->WindowAttachmentCountGet = VulkanRendererWindowAttachmentCountGet;

        Backend->IsMultithreaded = VulkanRendererIsMultithreaded;

        Backend->FlagEnabled = VulkanRendererFlagEnabled;
        Backend->FlagSetEnabled = VulkanRendererFlagSetEnabled;

        Backend->RenderbufferCreateInternal = VulkanBufferCreateInternal;
        Backend->RenderbufferDestroyInternal = VulkanBufferDestroyInternal;

        Backend->RenderbufferBind = VulkanBufferBind;
        Backend->RenderbufferUnbind = VulkanBufferUnbind;

        Backend->RenderbufferMapMemory = VulkanBufferMapMemory;
        Backend->RenderbufferUnmapMemory = VulkanBufferUnmapMemory;

        Backend->RenderbufferFlush = VulkanBufferFlush;
        Backend->RenderbufferRead = VulkanBufferRead;

        Backend->RenderbufferResize = VulkanBufferResize;

        Backend->RenderbufferLoadRange = VulkanBufferLoadRange;
        Backend->RenderbufferCopyRange = VulkanBufferCopyRange;
        
        Backend->RenderbufferDraw = VulkanBufferDraw;

        return true;
     }

    return false;
}

void CrystalBackendDestroy(CrystalBackend* Backend)
{
    FMZeroMemory(Backend, sizeof(CrystalBackend));
}