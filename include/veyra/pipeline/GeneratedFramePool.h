#pragma once
#include "veyra/engine/EnhancementSettings.h"

#include <algorithm>
#include <cstdint>

namespace veyra::pipeline {

// Keep in sync with FrameBatch::Capacity (8): one generated texture per
// (parity, subframe) through seven subframes at 8X → 2*(Capacity-1).
// Defined here without FrameBatch.h so header-only tests stay free of d3d12.h.
inline constexpr unsigned kGeneratedPoolSlots = 14;
inline constexpr unsigned kOutputPoolSlots = 2u + kGeneratedPoolSlots;

// How many generated-pool GPU textures createResources should commit.
// FG off (and XeSS present-sink FG, which owns its own swapchain buffers)
// allocates nothing: enabling FG rebuilds the graph and grows the pool then.
// VFG / AMD VFG / RIFE own 2*(multiplier-1) outputs; FSR / AMF FRC own one
// pair; DLSS / ANR keep the historical ten full-size bindings for compatibility.
constexpr unsigned generatedPoolSlotsUsed(bool fgEnabled,
                                          engine::FrameGenerationBackend backend,
                                          unsigned fgMultiplier) {
    if (!fgEnabled || engine::presentSinkFrameGeneration(backend)) return 0;
    if (engine::twoXFrameGeneration(backend)) return 2;
    if (backend == engine::FrameGenerationBackend::Vfg ||
        backend == engine::FrameGenerationBackend::AmdVfg ||
        backend == engine::FrameGenerationBackend::Rife) {
        if (fgMultiplier < 2u) return 0;
        return std::min(kGeneratedPoolSlots, 2u * (fgMultiplier - 1u));
    }
    return std::min(kGeneratedPoolSlots, 10u);
}

}
