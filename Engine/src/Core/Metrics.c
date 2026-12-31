#include "Metrics.h"
#include "Core/Memory.h"

#define AVG_COUNT 30

typedef struct MetricsState {
    UInt8 FrameAvgCounter;
    Float64 MsTimes[AVG_COUNT];
    Float64 MsAvg;
    Int32 Frames;
    Float64 AccumulatedFrameMs;
    Float64 FPS;
} MetricsState;

static MetricsState* StatePtr = 0;

void MetricsInitialize() {
    if (!StatePtr) {
        StatePtr = FMAllocate(sizeof(MetricsState), MEMORY_TAG_APPLICATION);
    }
}

void MetricsUpdate(Float64 FrameElapsedTime) {
    if (!StatePtr) {
        return;
    }

    // Calculate frame ms average.
    Float64 FrameMs = (FrameElapsedTime * 1000.0);
    StatePtr->MsTimes[StatePtr->FrameAvgCounter] = FrameMs;
    if (StatePtr->FrameAvgCounter == AVG_COUNT - 1) {
        for (UInt8 i = 0; i < AVG_COUNT; ++i) {
            StatePtr->MsAvg += StatePtr->MsTimes[i];
        }

        StatePtr->MsAvg /= AVG_COUNT;
    }
    StatePtr->FrameAvgCounter++;
    StatePtr->FrameAvgCounter %= AVG_COUNT;

    // Calculate frames per second.
    StatePtr->AccumulatedFrameMs += FrameMs;
    if (StatePtr->AccumulatedFrameMs > 1000) {
        StatePtr->FPS = StatePtr->Frames;
        StatePtr->AccumulatedFrameMs -= 1000;
        StatePtr->Frames = 0;
    }

    // Count all frames.
    StatePtr->Frames++;
}

Float64 MetricsFPS() {
    if (!StatePtr) {
        return 0;
    }

    return StatePtr->FPS;
}

Float64 MetricsFrameTime() {
    if (!StatePtr) {
        return 0;
    }

    return StatePtr->MsAvg;
}

void MetricsFrame(Float64* OutFPS, Float64* OutFrameMs) {
    if (!StatePtr) {
        *OutFPS = 0;
        *OutFrameMs = 0;
        return;
    }

    *OutFPS = StatePtr->FPS;
    *OutFrameMs = StatePtr->MsAvg;
}