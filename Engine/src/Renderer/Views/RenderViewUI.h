#pragma once

#include "Defines.h"
#include "Renderer/CrystalDef.inl"

Bool8 RenderViewUIOnCreate(struct RenderView* Self);
void RenderViewUIOnDestroy(struct RenderView* Self);
void RenderViewUIOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height);
Bool8 RenderViewUIOnBuildPacket(const struct RenderView* Self, void* Data, struct RenderViewPacket* Packet);
void RenderViewUIOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet);
Bool8 RenderViewUIOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex);