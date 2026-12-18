#pragma once

#include "ResourceDef.h"

Bool8 MeshLoadFromResource(const char* ResourceName, Mesh* MeshPtr);

void MeshUnload(Mesh* MeshPtr);