#include "CameraSystem.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Containers/Hashtable.h"
#include "Defines.h"
#include "Renderer/Camera.h"

typedef struct CameraLookup {
    UInt16 ID;
    UInt16 ReferenceCount;
    Camera Camera;
} CameraLookup;

typedef struct CameraSystemState {
    CameraSystemConfig Config;
    Hashtable Lookup;
    void* HashtableBlock;
    CameraLookup* Cameras;

    // A default, non-registered camera that always exists as a fallback.
    Camera DefaultCamera;
} CameraSystemState;

static CameraSystemState* StatePtr;

Bool8 CameraSystemInitialize(UInt64* MemoryRequirement, void* State, CameraSystemConfig Config) {
    if (Config.MaxCameraCount == 0) {
        FLFATAL("CameraSystemInitialize - Config.MaxCameraCount must be > 0.");
        return false;
    }

    // Block of memory will contain state structure, then block for array, then block for hashtable.
    UInt64 StructRequirement = sizeof(CameraSystemState);
    UInt64 ArrayRequirement = sizeof(CameraLookup) * Config.MaxCameraCount;
    UInt64 HashtableRequirement = sizeof(UInt16) * Config.MaxCameraCount;
    *MemoryRequirement = StructRequirement + ArrayRequirement + HashtableRequirement;

    if (!State) {
        return true;
    }

    StatePtr = (CameraSystemState*)State;
    StatePtr->Config = Config;

    // The array block is after the state. Already allocated, so just set the pointer.
    void* ArrayBlock = State + StructRequirement;
    StatePtr->Cameras = ArrayBlock;

    // Hashtable block is after array.
    void* HashtableBlock = ArrayBlock + ArrayRequirement;

    // Create a hashtable for camera lookups.
    HashtableCreate(sizeof(UInt16), Config.MaxCameraCount, HashtableBlock, false, &StatePtr->Lookup);

    // Fill the hashtable with invalid references to use as a default.
    UInt16 InvalidIDs = InvalidIDUInt16;
    HashtableFill(&StatePtr->Lookup, &InvalidIDs);

    // Invalidate all cameras in the array.
    UInt32 Count = StatePtr->Config.MaxCameraCount;
    for (UInt32 i = 0; i < Count; ++i) {
        StatePtr->Cameras[i].ID = InvalidIDUInt16;
        StatePtr->Cameras[i].ReferenceCount = 0;
    }

    // Setup default camera.
    StatePtr->DefaultCamera = CameraCreate();

    return true;
}

void CameraSystemShutdown(void* State) {
    CameraSystemState* StatePtr = (CameraSystemState*)State;
    if (StatePtr) {
        // NOTE: If cameras need to be destroyed, do it here.
        // // Invalidate all cameras in the array.
        // UInt32 Count = StatePtr->Config.MaxCameraCount;
        // for (UInt32 i = 0; i < Count; ++i) {
        //     if (StatePtr->Cameras[i].ID != InvalidIDUInt16) {
        //      I guess a destroy function...
        //     }
        // }
    }

    StatePtr = 0;
}

Camera* CameraSystemAcquire(const char* Name) {
    if (StatePtr) {
        if (StringsEqualI(Name, DefaultCameraName)) {
            return &StatePtr->DefaultCamera;
        }
        UInt16 ID = InvalidIDUInt16;
        if (!HashtableGet(&StatePtr->Lookup, Name, &ID)) {
            FLERROR("CameraSystemAcquire failed lookup. Null returned.");
            return nullptr;
        }

        if (ID == InvalidIDUInt16) {
            // Find free slot
            for (UInt16 i = 0; i < StatePtr->Config.MaxCameraCount; ++i) {
                if (StatePtr->Cameras[i].ID == InvalidIDUInt16) {
                    ID = i;
                    break;
                }
            }
            if (ID == InvalidIDUInt16) {
                FLERROR("CameraSystemAcquire failed to acquire new slot. Adjust camera system config to allow more. Null returned.");
                return nullptr;
            }

            // Create/register the new camera.
            FLTRACE("Creating new camera named '%s'...", Name);
            StatePtr->Cameras[ID].Camera = CameraCreate();
            StatePtr->Cameras[ID].ID = ID;

            // Update the hashtable.
            HashtableSet(&StatePtr->Lookup, Name, &ID);
        }
        StatePtr->Cameras[ID].ReferenceCount++;
        return &StatePtr->Cameras[ID].Camera;
    }

    FLERROR("CameraSystemAcquire called before system initialization. Null returned.");
    return nullptr;
}

void CameraSystemRelease(const char* Name) {
    if (StatePtr) {
        if (StringsEqualI(Name, DefaultCameraName)) {
            FLWARN("Cannot release default camera. Nothing was done.");
            return;
        }
        UInt16 ID = InvalidIDUInt16;
        if (!HashtableGet(&StatePtr->Lookup, Name, &ID)) {
            FLWARN("CameraSystemRelease failed lookup. Nothing was done.");
        }

        if (ID != InvalidIDUInt16) {
            // Decrement the reference count, and reset the camera if the counter reaches 0.
            StatePtr->Cameras[ID].ReferenceCount--;
            if (StatePtr->Cameras[ID].ReferenceCount < 1) {
                CameraReset(&StatePtr->Cameras[ID].Camera);
                StatePtr->Cameras[ID].ID = InvalidIDUInt16;
                HashtableSet(&StatePtr->Lookup, Name, &StatePtr->Cameras[ID].ID);
            }
        }
    }
}

Camera* CameraSystemGetDefault() {
    if (StatePtr) {
        return &StatePtr->DefaultCamera;
    }

    FLERROR("CameraSystemGetDefault called before system was initialized. Returned null.");
    return nullptr;
}