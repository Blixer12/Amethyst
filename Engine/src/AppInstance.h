/**
 * @file AppInstance.h
 * @author Blixer12
 * @brief This file contains types to be consumed by the application library.
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Core/Engine.h"
#include "Memory/LinearAllocator.h"

struct RenderPacket;

typedef struct AppFrameData {
    // A vector of world geometries to be rendered this frame.
    GeometryRenderData* WorldGeometries;
} AppFrameData;

/**
 * @brief Represents the basic game state in a game.
 * Called for creation by the application.
 */
typedef struct Application {
    /** @brief The application configuration. */
    ApplicationConfig AppConfig;

    /**
     * @brief Function pointer to the game's boot sequence. This should 
     * fill out the application config with the game's specific requirements.
     * @param Instance A pointer to the game instance.
     * @returns True on success; otherwise false.
     */
    Bool8 (*Boot)(struct Application* Instance);

    /** 
     * @brief Function pointer to game's initialize function. 
     * @param Instance A pointer to the game instance.
     * @returns True on success; otherwise false.
     * */
    Bool8 (*Initialize)(struct Application* Instance);

    /** 
     * @brief Function pointer to game's update function. 
     * @param Instance A pointer to the game instance.
     * @param DeltaTime The time in seconds since the last frame.
     * @returns True on success; otherwise false.
     * */
    Bool8 (*Update)(struct Application* Instance, Float32 DeltaTime);

    /** 
     * @brief Function pointer to game's render function. 
     * @param Instance A pointer to the game instance.
     * @param Packet A pointer to the packet to be populated by the game.
     * @param DeltaTime The time in seconds since the last frame.
     * @returns True on success; otherwise false.
     * */
    Bool8 (*Render)(struct Application* Instance, struct RenderPacket* Packet, Float32 DeltaTime);

     /** 
     * @brief Function pointer to handle resizes, if applicable. 
     * @param Instance A pointer to the game instance.
     * @param Width The width of the window in pixels.
     * @param Height The height of the window in pixels.
     * */
    void (*OnResize)(struct Application* Instance, UInt32 Width, UInt32 Height);

    /**
     * @brief Shuts down the game, prompting release of resources.
     * @param Instance A pointer to the game instance.
     */
    void (*Shutdown)(struct Application* Instance);

    /** @brief Application-specific game state. Created and managed by the game. */
    void* State;

    /** @brief The required size for the game state */
    UInt64 StateMemoryRequirement;

    /** @brief A block of memory to hold the engine state. Created and managed by the engine. */
    void* EngineState;

    /** 
     * @brief An allocator used for allocations needing to be made every frame. Contents are wiped
     * at the beginning of the frame.
     */
    LinearAllocator FrameAllocator;

    /** @brief Data which is built up, used and discarded every frame. */
    AppFrameData FrameData;
} Application;