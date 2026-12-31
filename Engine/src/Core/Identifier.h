/**
 * @file Identifier.h
 * @author Blixer12
 * @brief Contains a system for creating numeric identifiers.
 * 
 * @version 1.0
 * @date 2026-12-29
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

// Idk if this needs to be in place but whateves, dk what i am going to use it for since
// systems like the texture and shaders already get their own ID... probably saving for later
#pragma once

#include "Defines.h"

/**
 * @brief Acquires a new identifier for the given owner.
 *
 * @param Owner The owner of the identifier.
 * @return The new identifier.
 */
FAPI UInt32 IdentifierAcquireNewID(void* Owner);

/**
 * @brief Releases the given identifier, which can then be used
 * again.
 *
 * @param ID The identifier to be released.
 */
FAPI void IdentifierReleaseID(UInt32 ID);