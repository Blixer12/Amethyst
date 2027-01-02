/**
 * @file Engine.h
 * @author Blixer12
 * @brief This file contains structures and logic pertaining to the
 * overall engine itself. 
 * The engine is responsible for managing both the platform layers
 * as well as all systems within the engine.
 * 
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Defines.h"
#include "Systems/FontSystem.h"
#include "Renderer/CrystalDef.inl"

struct Application;

/** 
 * @brief Represents configuration for the application. The application config
 * is fed to the engine on creation, so it knows how to configure itself internally.
 */
typedef struct ApplicationConfig 
{
    /** @brief Window starting position on the X axis, if applicable. */
    Int16 StartX;

    /** @brief Window starting position on the Y axis, if applicable. */
    Int16 StartY;

    /** @brief Window starting width if applicable. */
    Int16 StartWidth;

    /** @brief Window starting height if applicable. */
    Int16 StartHeight;

    /** @brief The application name used in windowing, if applicable. */
    char* Name;

    /** @brief Configuration for the font system. */
    FontSystemConfig FontConfig;

    /** @brief A Vector of render view configurations. */
    RenderViewConfig* RenderViews;
} ApplicationConfig;

/**
 * @brief Creates the engine, standing up the platform layer and all
 * underlying subsystems.
 * @param Instance A pointer to the Application instance associated with the engine
 * @returns True on success; otherwise false.
 */
FAPI Bool8 EngineCreate(struct Application* Instance);

/**
 * @brief Starts the main engine loop.
 * @returns True on success; otherwise false.
 */
FAPI Bool8 EngineRun();