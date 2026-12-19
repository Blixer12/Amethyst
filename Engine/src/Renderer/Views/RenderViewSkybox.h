#pragma once

#include "Defines.h"
#include "Renderer/CrystalDef.inl"

Bool8 RenderViewSkyboxOnCreate(struct RenderView* Self);
void RenderViewSkyboxOnDestroy(struct RenderView* Self);
void RenderViewSkyboxOnResize(struct RenderView* Self, UInt32 Width, UInt32 Height);
Bool8 RenderViewSkyboxOnBuildPacket(const struct RenderView* Self, void* Data, struct RenderViewPacket* Packet);
void RenderViewSkyboxOnDestroyPacket(const struct RenderView* Self, struct RenderViewPacket* Packet);
Bool8 RenderViewSkyboxOnRender(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex);