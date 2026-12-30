#pragma once

#include "Defines.h"

/**
 * @brief A universally unique identifier (UUID).
 */
typedef struct UUID {
    char Value[37];
} UUID;

/**
 * @brief Seeds the uuid generator with the given value.
 * 
 * @param Seed The seed value.
 */
void UUIDSeed(UInt64 Seed);

/**
 * @brief Generates a universally unique identifier (UUID).
 * 
 * @return a newly-generated UUID.
 */
UUID UUIDGenerate();