#pragma once

#include "Defines.h"

Bool8 FVarInitialize(UInt64* MemoryRequirement, void* Memory);
void FVarShutdown(void* State);

FAPI Bool8 FVarCreateInt(const char* Name, Int32 Value);
FAPI Bool8 FVarGetInt(const char* Name, Int32* OutValue);
FAPI Bool8 FVarSetInt(const char* Name, Int32 Value);