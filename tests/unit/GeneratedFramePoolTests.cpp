#include "veyra/pipeline/GeneratedFramePool.h"

#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what);
    }
}
}

int main() {
    using veyra::engine::FrameGenerationBackend;
    using veyra::pipeline::generatedPoolSlotsUsed;
    using veyra::pipeline::kGeneratedPoolSlots;
    using veyra::pipeline::kOutputPoolSlots;

    // Keep in sync with FrameBatch::Capacity == 8 (FrameBatch.h pulls d3d12.h).
    check(kGeneratedPoolSlots == 14, "generated pool ceiling is 2*(Capacity-1)");
    check(kOutputPoolSlots == 16, "output pool is two reals plus the generated ceiling");

    // FG off: no GPU slots, regardless of backend or leftover multiplier.
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::Vfg, 2) == 0, "FG off VFG allocates nothing");
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::Vfg, 8) == 0, "FG off ignores an 8X multiplier");
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::Dlss, 6) == 0, "FG off DLSS allocates nothing");
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::Fsr, 2) == 0, "FG off FSR allocates nothing");
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::AmdFrc, 2) == 0, "FG off AMF FRC allocates nothing");
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::Rife, 3) == 0, "FG off RIFE allocates nothing");
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::AmdVfg, 4) == 0, "FG off AMD VFG allocates nothing");
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::Anr, 4) == 0, "FG off ANR allocates nothing");

    // XeSS owns present-sink buffers; the graph pool stays empty.
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::XeSS, 2) == 0, "XeSS present-sink uses no graph pool");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::XeSS, 4) == 0, "XeSS 4X still uses no graph pool");

    // VFG / AMD VFG / RIFE: 2 * (multiplier - 1), capped at the ceiling.
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Vfg, 2) == 2, "VFG 2X uses two slots");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Vfg, 3) == 4, "VFG 3X uses four slots");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Vfg, 4) == 6, "VFG 4X uses six slots");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Vfg, 8) == 14, "VFG 8X fills the ceiling");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::AmdVfg, 2) == 2, "AMD VFG 2X uses two slots");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::AmdVfg, 8) == 14, "AMD VFG 8X fills the ceiling");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Rife, 2) == 2, "RIFE 2X uses two slots");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Rife, 3) == 4, "RIFE 3X uses four slots");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Vfg, 1) == 0, "multiplier 1 with FG flag still commits nothing");

    // FSR / AMF FRC: one pair.
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Fsr, 2) == 2, "FSR uses one pair");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Fsr4, 2) == 2, "FSR4 uses one pair");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::AmdFrc, 2) == 2, "AMF FRC uses one pair");

    // DLSS / ANR: historical ten full-size bindings even at 2X.
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Dlss, 2) == 10, "DLSS 2X keeps ten compatibility slots");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Dlss, 6) == 10, "DLSS 6X still caps at ten");
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Anr, 2) == 10, "ANR keeps ten compatibility slots");

    // Higher multipliers need a larger pool; EngineController rebuilds the graph
    // on multiplier changes so createResources can grow or shrink cleanly.
    check(generatedPoolSlotsUsed(true, FrameGenerationBackend::Vfg, 2) <
              generatedPoolSlotsUsed(true, FrameGenerationBackend::Vfg, 8),
          "higher VFG multiplier needs a larger generated pool");
    check(generatedPoolSlotsUsed(false, FrameGenerationBackend::Vfg, 8) <
              generatedPoolSlotsUsed(true, FrameGenerationBackend::Vfg, 2),
          "turning FG on grows the pool from zero");

    if (failures) {
        std::printf("%d failed\n", failures);
        return 1;
    }
    std::printf("ok generated frame pool sizing\n");
    return 0;
}
