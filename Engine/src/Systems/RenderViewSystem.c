#include "RenderViewSystem.h"

#include "Containers/Hashtable.h"
#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/FString.h"
#include "Renderer/CrystalFrontend.h"

// TODO: temporary - make factory and register instead.
#include "Renderer/Views/RenderViewWorld.h"
#include "Renderer/Views/RenderViewUI.h"
#include "Renderer/Views/RenderViewSkybox.h"
#include "Renderer/Views/RenderViewPick.h"

typedef struct RenderViewSystemState {
    Hashtable Lookup;
    void* TableBlock;
    UInt32 MaxViewCount;
    RenderView* RegisteredViews;
} RenderViewSystemState;

static RenderViewSystemState* StatePtr = 0;

Bool8 RenderViewSystemInitialize(UInt64* MemoryRequirement, void* State, RenderViewSystemConfig Config) {
    if (Config.MaxViewCount == 0) {
        FLFATAL("RenderViewSystemInitialize - Config.MaxViewCount must be > 0.");
        return false;
    }

    // Block of memory will contain state structure, then block for hashtable, then block for array.
    UInt64 StructRequirement = sizeof(RenderViewSystemState);
    UInt64 HashtableRequirement = sizeof(UInt16) * Config.MaxViewCount;
    UInt64 ArrayRequirement = sizeof(RenderView) * Config.MaxViewCount;
    *MemoryRequirement = StructRequirement + HashtableRequirement + ArrayRequirement;

    if (!State) {
        return true;
    }

    StatePtr = (RenderViewSystemState*)State;
    StatePtr->MaxViewCount = Config.MaxViewCount;

    // The hashtable block is after the state. Already allocated, so just set the pointer.
    UInt64 Address = (UInt64)State;
    StatePtr->TableBlock = (void*)((UInt64)Address + StructRequirement);

    // Array block is after hashtable.
    StatePtr->RegisteredViews = (void*)((UInt64)StatePtr->TableBlock + HashtableRequirement);

    // Create a hashtable for view lookups.
    HashtableCreate(sizeof(UInt16), StatePtr->MaxViewCount, StatePtr->TableBlock, false, &StatePtr->Lookup);
    // Fill the hashtable with invalid ids
    UInt16 InvalidID = InvalidIDUInt16;
    HashtableFill(&StatePtr->Lookup, &InvalidID);

    // Fill the array with invalid entries.
    for (UInt32 i = 0; i < StatePtr->MaxViewCount; ++i) {
        StatePtr->RegisteredViews[i].ID = InvalidIDUInt16;
    }

    return true;
}

void RenderViewSystemShutdown(void* State) {
    (void)State;
    // Destroy all views in the system.
    for (UInt32 i = 0; i < StatePtr->MaxViewCount; ++i) {
        RenderView* View = &StatePtr->RegisteredViews[i];
        if (View->ID != InvalidIDUInt16) {

            // Call its destroy routine first.
            View->OnDestroy(View);

            // Destroy its renderpasses.
            for (UInt32 p = 0; p < View->RenderpassCount; ++p) {
                CrystalRenderpassDestroy(&View->Renderpasses[p]);
            }

            View->ID = InvalidIDUInt16;
        }
    }

    StatePtr = 0;
}

Bool8 RenderViewSystemCreate(const RenderViewConfig* Config) {
    if (!Config) {
        FLERROR("RenderViewSystemCreate requires a pointer to a valid config.");
        return false;
    }

    if (!Config->Name || StringLength(Config->Name) < 1) {
        FLERROR("RenderViewSystemCreate: name is required");
        return false;
    }

    if (Config->RenderpassCount < 1) {
        FLERROR("RenderViewSystemCreate - Config must have at least one renderpass.");
        return false;
    }

    UInt16 ID = InvalidIDUInt16;
    // Make sure there is not already an entry with this name already registered.
    HashtableGet(&StatePtr->Lookup, Config->Name, &ID);
    if (ID != InvalidIDUInt16) {
        FLERROR("RenderViewSystemCreate - A view named '%s' already exists. A new one will not be created.", Config->Name);
        return false;
    }

    // Find a new id.
    for (UInt32 i = 0; i < StatePtr->MaxViewCount; ++i) {
        if (StatePtr->RegisteredViews[i].ID == InvalidIDUInt16) {
            ID = i;
            break;
        }
    }

    // Make sure a valid entry was found.
    if (ID == InvalidIDUInt16) {
        FLERROR("RenderViewSystemCreate - No available space for a new view. Change system config to account for more.");
        return false;
    }

    RenderView* View = &StatePtr->RegisteredViews[ID];
    View->ID = ID;
    View->Type = Config->Type;
    // TODO: Leaking the name, create a destroy method and kill this.
    View->Name = StringDuplicate(Config->Name);
    View->Width = Config->Width;
    View->Height = Config->Height;
    View->CustomShaderName = Config->CustomShaderName;
    View->RenderpassCount = Config->RenderpassCount;
    View->Renderpasses = FMAllocate(sizeof(Renderpass) * View->RenderpassCount, MEMORY_TAG_ARRAY);

    for (UInt32 i = 0; i < View->RenderpassCount; ++i) {
        if (!CrystalRenderpassCreate(&Config->Renderpasses[i], &View->Renderpasses[i])) {
            FLERROR("RenderViewSystemCreate - Failed to create renderpass '%s'", Config->Renderpasses[i].Name);
            return false;
        }
    }

    // TODO: Assign these function pointers to known functions based on the view type.
    // TODO: Factory pattern (with register, etc. for each type)?
    if (Config->Type == RENDERER_VIEW_KNOWN_TYPE_WORLD) {
        View->OnBuildPacket = RenderViewWorldOnBuildPacket;      // For building the packet
        View->OnDestroyPacket = RenderViewWorldOnDestroyPacket;  // For destroying the packet
        View->OnRender = RenderViewWorldOnRender;                // For rendering the packet
        View->OnCreate = RenderViewWorldOnCreate;
        View->OnDestroy = RenderViewWorldOnDestroy;
        View->OnResize = RenderViewWorldOnResize;
        View->RegenerateAttachmentTarget = 0;
    } else if (Config->Type == RENDERER_VIEW_KNOWN_TYPE_UI) {
        View->OnBuildPacket = RenderViewUIOnBuildPacket;      // For building the packet
        View->OnDestroyPacket = RenderViewUIOnDestroyPacket;  // For destroying the packet
        View->OnRender = RenderViewUIOnRender;                // For rendering the packet
        View->OnCreate = RenderViewUIOnCreate;
        View->OnDestroy = RenderViewUIOnDestroy;
        View->OnResize = RenderViewUIOnResize;
        View->RegenerateAttachmentTarget = 0;
    } else if (Config->Type == RENDERER_VIEW_KNOWN_TYPE_SKYBOX) {
        View->OnBuildPacket = RenderViewSkyboxOnBuildPacket;      // For building the packet
        View->OnDestroyPacket = RenderViewSkyboxOnDestroyPacket;  // For destroying the packet
        View->OnRender = RenderViewSkyboxOnRender;                // For rendering the packet
        View->OnCreate = RenderViewSkyboxOnCreate;
        View->OnDestroy = RenderViewSkyboxOnDestroy;
        View->OnResize = RenderViewSkyboxOnResize;
        View->RegenerateAttachmentTarget = 0;
    } else if (Config->Type == RENDERER_VIEW_KNOWN_TYPE_PICK) {
        View->OnBuildPacket = RenderViewPickOnBuildPacket;      // For building the packet
        View->OnDestroyPacket = RenderViewPickOnDestroyPacket;  // For destroying the packet
        View->OnRender = RenderViewPickOnRender;                // For rendering the packet
        View->OnCreate = RenderViewPickOnCreate;
        View->OnDestroy = RenderViewPickOnDestroy;
        View->OnResize = RenderViewPickOnResize;
        View->RegenerateAttachmentTarget = RenderViewPickRegenerateAttachmentTarget;
    }

    // Call the on create
    if (!View->OnCreate(View)) {
        FLERROR("Failed to create view.");
        FMFree(View->Renderpasses, sizeof(Renderpass) * View->RenderpassCount, MEMORY_TAG_ARRAY);
        FMZeroMemory(&StatePtr->RegisteredViews[ID], sizeof(RenderView));
        StatePtr->RegisteredViews[ID].ID = InvalidIDUInt16;
        return false;
    }

    RenderViewSystemRegenerateRenderTargets(View);

    // Update the hashtable entry.
    HashtableSet(&StatePtr->Lookup, Config->Name, &ID);

    return true;
}

void RenderViewSystemOnWindowResize(UInt32 Width, UInt32 Height) {
    // Send to all views
    for (UInt32 i = 0; i < StatePtr->MaxViewCount; ++i) {
        if (StatePtr->RegisteredViews[i].ID != InvalidIDUInt16) {
            StatePtr->RegisteredViews[i].OnResize(&StatePtr->RegisteredViews[i], Width, Height);
        }
    }
}

RenderView* RenderViewSystemGet(const char* Name) {
    if (StatePtr) {
        UInt16 ID = InvalidIDUInt16;
        HashtableGet(&StatePtr->Lookup, Name, &ID);
        if (ID != InvalidIDUInt16) {
            return &StatePtr->RegisteredViews[ID];
        }
    }
    return nullptr;
}

Bool8 RenderViewSystemBuildPacket(const RenderView* View, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* Packet) {
    if (View && Packet) {
        return View->OnBuildPacket(View, FrameAllocator, Data, Packet);
    }

    FLERROR("RenderViewSystemBuildPacket requires valid pointers to a view and a packet.");
    return false;
}

Bool8 RenderViewSystemOnRender(const RenderView* View, const RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex) {
    if (View && Packet) {
        return View->OnRender(View, Packet, FrameNumber, RenderTargetIndex);
    }

    FLERROR("RenderViewSystemOnRender requires a valid pointer to the data.");
    return false;
}

void RenderViewSystemRegenerateRenderTargets(RenderView* View) {
    // Create render targets for each. TODO: Should be configurable.

    for (UInt64 r = 0; r < View->RenderpassCount; ++r) {
        Renderpass* Renderpass = &View->Renderpasses[r];

         for (UInt8 i = 0; i < Renderpass->RenderTargetCount; ++i) {
            RenderTarget* Target = &Renderpass->Targets[i];
            // Destroy the old first if it exists.
            // TODO: check if a resize is actually needed for this target.
            CrystalRenderTargetDestroy(Target, false);

             for (UInt32 a = 0; a < Target->AttachmentCount; ++a) {
                RenderTargetAttachment* Attachment = &Target->Attachments[a];
                if (Attachment->Source == RENDER_TARGET_ATTACHMENT_SOURCE_DEFAULT) {
                    if (Attachment->Type == RENDER_TARGET_ATTACHMENT_TYPE_COLOR) {
                        Attachment->Texture = CrystalWindowAttachmentGet(i);
                    } else if (Attachment->Type == RENDER_TARGET_ATTACHMENT_TYPE_DEPTH) {
                        Attachment->Texture = CrystalDepthAttachmentGet(i);
                    } else {
                        FLFATAL("Unsupported attachment type: 0x%x", Attachment->Type);
                        continue;
                    }
                } else if (Attachment->Source == RENDER_TARGET_ATTACHMENT_SOURCE_VIEW) {
                    if (!View->RegenerateAttachmentTarget) {
                        FLFATAL("RENDER_TARGET_ATTACHMENT_SOURCE_VIEW configured for an attachment whose view does not support this operation.");
                        continue;
                    } else {
                        if (!View->RegenerateAttachmentTarget(View, r, Attachment)) {
                            FLERROR("View failed to regenerate attachment target for attachment type: 0x%x", Attachment->Type);
                        }
                    }
                }
            }

            // Create the render target.
            CrystalRenderTargetCreate(
                Target->AttachmentCount,
                Target->Attachments,
                Renderpass,
                // NOTE: just going off the first attachment size here, but should be enough for most cases.
                Target->Attachments[0].Texture->Width,
                Target->Attachments[0].Texture->Height,
                &Renderpass->Targets[i]);
        }
    }
}