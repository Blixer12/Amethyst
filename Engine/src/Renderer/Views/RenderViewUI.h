#pragma once

#include "Renderer/CrystalDef.inl"

struct LinearAllocator;

Bool8 RenderViewUIOnCreate(struct RenderView* Self);
void RenderViewUIOnDestroy(struct RenderView* Self);
void RenderViewUIOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height);
Bool8 RenderViewUIOnBuildPacket(const struct RenderView* Self, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* OutPacket);
void RenderViewUIOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet);
Bool8 RenderViewUIOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex);