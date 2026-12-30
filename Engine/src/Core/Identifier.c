#include "Identifier.h"

#include "Containers/Vector.h"
#include "Core/Logger.h"

static void** Owners = 0;

UInt32 IdentifierAcquireNewID(void* Owner) {
    if (!Owners) {
        Owners = VectorReserve(void*, 1024);
        // Push invalid ID to the first entry. This is to keep
        // index 0 from ever being used.
        VectorAppend(Owners, InvalidIDUInt64);
    }

    UInt64 Length = VectorSize(Owners);
    for (UInt64 i = 0; i < Length; ++i) {
        // Existing free spot. Take it.
        if (Owners[i] == 0) {
            Owners[i] = Owner;
            return (UInt32)i;
        }
    }

    // If here, no existing free slots. Need a new ID, so push one.
    // This means the ID will be Length - 1.
    VectorAppend(Owners, Owner);
    Length = VectorSize(Owners);
    return (UInt32)(Length - 1);
}

void IdentifierReleaseID(UInt32 ID) {
    if (!Owners) {
        FLERROR("IdentifierReleaseID called before initialization. IdentifierAcquireNewID should have been called first. Nothing was done.");
        return;
    }

    UInt64 Length = VectorSize(Owners);
    if (ID >= Length) {
        FLERROR("IdentifierReleaseID: ID '%u' out of range (max=%llu). Nothing was done.", ID, Length);
        return;
    }

    // Just zero out the entry, making it available for use.
    Owners[ID] = 0;
}