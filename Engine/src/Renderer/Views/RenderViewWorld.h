#pragma once

#include "Defines.h"
#include "Renderer/CrystalDef.inl"

Bool8 RenderViewWorldOnCreate(struct RenderView* Self);
void RenderViewWorldOnDestroy(struct RenderView* Self);
void RenderViewWorldOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height);
Bool8 RenderViewWorldOnBuildPacket(const struct RenderView* Self, void* Data, struct RenderViewPacket* Packet);
void RenderViewWorldOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet);
Bool8 RenderViewWorldOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex);