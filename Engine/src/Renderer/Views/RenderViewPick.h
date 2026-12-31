#pragma once

#include "Defines.h"
#include "Renderer/CrystalDef.inl"

struct LinearAllocator;

Bool8 RenderViewPickOnCreate(struct RenderView* Self);
void RenderViewPickOnDestroy(struct RenderView* Self);
void RenderViewPickOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height);
Bool8 RenderViewPickOnBuildPacket(const struct RenderView* Self, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* OutPacket);
void RenderViewPickOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet);
Bool8 RenderViewPickOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex);

void RenderViewPickGetMatrices(const struct RenderView* Self, Mat4* OutView, Mat4* OutProjection);
Bool8 RenderViewPickRegenerateAttachmentTarget(struct RenderView* Self, UInt32 RenderpassIndex, struct RenderTargetAttachment* Attachment);