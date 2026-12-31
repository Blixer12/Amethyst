#pragma once

#include "ResourceDef.h"

FAPI Bool8 MeshLoadFromResource(const char* ResourceName, Mesh* MeshPtr);

FAPI void MeshUnload(Mesh* MeshPtr);