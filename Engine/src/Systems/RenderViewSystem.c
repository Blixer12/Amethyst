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
    UInt64* BasePtr = (UInt64*)State;
    StatePtr->TableBlock = BasePtr + StructRequirement;

    // Array block is after hashtable.
    StatePtr->RegisteredViews = (RenderView*)((UInt8*)StatePtr->TableBlock + HashtableRequirement);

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
    View->Renderpasses = FMAllocate(sizeof(Renderpass*) * View->RenderpassCount, MEMORY_TAG_ARRAY);

    for (UInt32 i = 0; i < View->RenderpassCount; ++i) {
        View->Renderpasses[i] = CrystalRenderpassGet(Config->Renderpasses[i].Name);
        if (!View->Renderpasses[i]) {
            FLFATAL("RenderViewSystemCreate - renderpass not found: '%s'.", Config->Renderpasses[i].Name);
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
    } else if (Config->Type == RENDERER_VIEW_KNOWN_TYPE_UI) {
        View->OnBuildPacket = RenderViewUIOnBuildPacket;      // For building the packet
        View->OnDestroyPacket = RenderViewUIOnDestroyPacket;  // For destroying the packet
        View->OnRender = RenderViewUIOnRender;                // For rendering the packet
        View->OnCreate = RenderViewUIOnCreate;
        View->OnDestroy = RenderViewUIOnDestroy;
        View->OnResize = RenderViewUIOnResize;
    } else if (Config->Type == RENDERER_VIEW_KNOWN_TYPE_SKYBOX) {
        View->OnBuildPacket = RenderViewSkyboxOnBuildPacket;      // For building the packet
        View->OnDestroyPacket = RenderViewSkyboxOnDestroyPacket;  // For destroying the packet
        View->OnRender = RenderViewSkyboxOnRender;                // For rendering the packet
        View->OnCreate = RenderViewSkyboxOnCreate;
        View->OnDestroy = RenderViewSkyboxOnDestroy;
        View->OnResize = RenderViewSkyboxOnResize;
    }

    // Call the on create
    if (!View->OnCreate(View)) {
        FLERROR("Failed to create view.");
        FMFree(View->Renderpasses, sizeof(Renderpass*) * View->RenderpassCount, MEMORY_TAG_ARRAY);
        FMZeroMemory(&StatePtr->RegisteredViews[ID], sizeof(RenderView));
        StatePtr->RegisteredViews[ID].ID = InvalidIDUInt16;
        return false;
    }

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

Bool8 RenderViewSystemBuildPacket(const RenderView* View, void* Data, struct RenderViewPacket* Packet) {
    if (View && Packet) {
        return View->OnBuildPacket(View, Data, Packet);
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