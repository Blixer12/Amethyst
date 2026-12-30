#include "UUID.h"
#include "Math/FMath.h"

// TODO: Temp
#ifndef UUID_QUICK_AND_DIRTY
#define UUID_QUICK_AND_DIRTY
#endif

#ifndef UUID_QUICK_AND_DIRTY
#error "Full implementation of UUID does not exist"
#endif
// TODO: End temp

void UUIDSeed(UInt64 Seed){
#ifdef UUID_QUICK_AND_DIRTY
// NOTE: does nothing, for now...
#endif
}

UUID UUIDGenerate() {
    UUID Buffer = {0};
#ifdef UUID_QUICK_AND_DIRTY
    // NOTE: this implementation does not guarantee any form of uniqueness as it just
    // uses random numbers. 
    // TODO: implement a real UUID generator, this ain't gonna cut it.
    static char Value[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};

    for (Int32 i = 0; i < 36; ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            // Put a dash
            Buffer.Value[i] = '-';
        } else {
            Int32 Offset = FRandom() % 16;
            Buffer.Value[i] = Value[Offset];
        }
    }
#endif

    // Make sure the string is terminated.
    Buffer.Value[36] = '\0';
    return Buffer;
}