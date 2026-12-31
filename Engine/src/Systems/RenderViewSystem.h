/**
 * @file RenderViewSystem.h
 * @author Blixer12 ()
 * @brief A system for managing views.
 * 
 * @version 1.0
 * @date 2026-12-15
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

 #pragma once

#include "Math/MathDef.h"
#include "Renderer/CrystalDef.inl"

/** @brief The configuration for the render view system. */
typedef struct RenderViewSystemConfig {
    /** @brief The maximum number of views that can be registered with the system. */
    UInt16 MaxViewCount;
} RenderViewSystemConfig;

/**
 * @brief Initializes the render view system. Call twice; once to obtain memory
 * requirement (where State=0) and a second time with allocated memory passed to State.
 *
 * @param MemoryRequirement A pointer to hold the memory requirement in bytes.
 * @param State A block of memory to be used for the state.
 * @param Config Configuration for the system.
 * @return True on success; otherwise false.
 */
Bool8 RenderViewSystemInitialize(UInt64* MemoryRequirement, void* State, RenderViewSystemConfig Config);

/**
 * @brief Shuts the render view system down.
 *
 * @param State The block of state memory.
 */
void RenderViewSystemShutdown(void* State);

/**
 * @brief Creates a new view using the provided config. The new
 * view may then be obtained via a call to RenderViewSystemGet.
 *
 * @param Config A constant pointer to the view configuration.
 * @return True on success; otherwise false.
 */
FAPI Bool8 RenderViewSystemCreate(const RenderViewConfig* Config);

/**
 * @brief Called when the owner of this view (i.e. the window) is resized.
 *
 * @param Width The new width in pixels.
 * @param Height The new height in pixels.
 */
FAPI void RenderViewSystemOnWindowResize(UInt32 Width, UInt32 Height);

/**
 * @brief Obtains a pointer to a view with the given name.
 *
 * @param Name The name of the view.
 * @return A pointer to a view if found; otherwise 0.
 */
FAPI RenderView* RenderViewSystemGet(const char* Name);

/**
 * @brief Builds a render view packet using the provided view and meshes.
 *
 * @param View A pointer to the view to use.
 * @param FrameAllocator An allocator used this frame to build a packet.
 * @param Data Freeform data used to build the packet.
 * @param Packet A pointer to hold the generated packet.
 * @return True on success; otherwise false.
 */
FAPI Bool8 RenderViewSystemBuildPacket(const RenderView* View, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* Packet);

/**
 * @brief Uses the given view and packet to render the contents therein.
 *
 * @param View A pointer to the view to use.
 * @param Packet A pointer to the packet whose data is to be rendered.
 * @param FrameNumber The current renderer frame number, typically used for data synchronization.
 * @param RenderTargetIndex The current render target index for renderers that use multiple render targets at once (i.e. Vulkan).
 * @return True on success; otherwise false.
 */
FAPI Bool8 RenderViewSystemOnRender(const RenderView* View, const RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex);

FAPI void RenderViewSystemRegenerateRenderTargets(RenderView* View);