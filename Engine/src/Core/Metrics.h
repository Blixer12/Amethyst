#pragma once

#include "Defines.h"

/**
 * @brief Initializes the metrics system.
 */
FAPI void MetricsInitialize();

/**
 * @brief Updates metrics; should be called once per frame.
 *
 * @param FrameElapsedTime The amount of time elapsed on the previous frame.
 */
FAPI void MetricsUpdate(Float64 FrameElapsedTime);

/**
 * @brief Returns the running average frames per second (FPS).
 */
FAPI Float64 MetricsFPS();

/**
 * @brief Returns the running average frametime in milliseconds.
 */
FAPI Float64 MetricsFrameTime();

/**
 * @brief Gets both the running average frames per second (FPS) and frametime in milliseconds.
 *
 * @param OutFPS A pointer to hold the running average frames per second (FPS).
 * @param OutFrameMs A pointer to hold the running average frametime in milliseconds.
 */
FAPI void MetricsFrame(Float64* OutFPS, Float64* OutFrameMs);