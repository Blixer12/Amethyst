/**
 * @file MeshLoader.h
 * @author Blixer12 ()
 * @brief The loader for meshes (like OBJ files)
 * 
 * @version 1.0
 * @date 2026-12-13
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Systems/ResourceSystem.h"

/**
 * @brief Creates and returns a mesh resource loader.
 * 
 * @return The newly created resource loader.
 */
ResourceLoader MeshResourceLoaderCreate();