// SPDX-License-Identifier: GPL-3.0-only
// #526: an early present blit stamps a VFG 2X pair 2-3 ms apart. CameraGrid
// then keeps one frame of the pair. Stamps taken at the flip (one present
// interval apart) keep both. The gate is what skips that blit while a live
// consumer is armed; with no consumer, prepare-ahead stays on.
#include "veyra/engine/CameraGrid.h"
#include "veyra/engine/PrepareAheadGate.h"

#include <cstdio>
#include <cstdint>

namespace {
int passed = 0, failed = 0;

void require(bool condition, const char* name) {
    std::printf("%s %s\n", condition ? "PASS" : "FAIL", name);
    if (condition) ++passed;
    else ++failed;
}

int taken(veyra::engine::CameraGrid& grid, int64_t now, int64_t interval) {
    return grid.take(now, interval) >= 0 ? 1 : 0;
}

// Even present stamps into a camera of the same rate. The header contract is
// that an integer ratio keeps every n-th frame; 60 into 60 keeps all of them.
int evenTakes(int frames, int64_t presentInterval, int64_t cameraInterval) {
    veyra::engine::CameraGrid grid;
    int keeps = 0;
    for (int i = 0; i < frames; ++i) keeps += taken(grid, i * presentInterval, cameraInterval);
    return keeps;
}

// The failing capture log: each real frame and its generated partner are
// stamped ~2.5 ms apart, then the next real frame ~33.3 ms after the real one.
int clusteredPairTakes(int pairs, int64_t sourceInterval, int64_t pairGap, int64_t cameraInterval) {
    veyra::engine::CameraGrid grid;
    int keeps = 0;
    for (int i = 0; i < pairs; ++i) {
        const int64_t real = i * sourceInterval;
        keeps += taken(grid, real, cameraInterval);
        keeps += taken(grid, real + pairGap, cameraInterval);
    }
    return keeps;
}
}

int main() {
    using veyra::engine::blocksPrepareAhead;
    require(!blocksPrepareAhead(false, true, true), "no capture leaves prepare-ahead alone");
    require(!blocksPrepareAhead(true, false, false), "idle capture still prepares ahead");
    require(blocksPrepareAhead(true, true, false), "a capture that still needs a frame blocks");
    require(blocksPrepareAhead(true, false, true), "an armed live consumer blocks after the first frame");

    constexpr int64_t k60 = 10000000 / 60;          // 166666 x 100 ns
    constexpr int64_t k30 = 10000000 / 30;          // 333333 x 100 ns
    constexpr int64_t kPair = 25000;                // 2.5 ms, the reported pair gap
    constexpr int seconds = 10;
    const int even60 = evenTakes(60 * seconds, k60, k60);
    require(even60 == 60 * seconds, "60 fps flip stamps into a 60 fps camera keep every frame");
    const int even120 = evenTakes(120 * seconds, k60 / 2, k60);
    require(even120 == 60 * seconds, "120 fps flip stamps into a 60 fps camera keep every second frame");

    const int clustered = clusteredPairTakes(30 * seconds, k30, kPair, k60);
    require(clustered == 30 * seconds, "2.5 ms VFG pairs into a 60 fps camera keep one frame of each pair");
    require(clusteredPairTakes(30 * seconds, k30, 20000, k60) == 30 * seconds, "2 ms VFG pairs keep one frame of each pair");
    require(clusteredPairTakes(30 * seconds, k30, 30000, k60) == 30 * seconds, "3 ms VFG pairs keep one frame of each pair");
    // The same pictures, stamped at the flip instead of at prepare-ahead.
    const int flipped = evenTakes(60 * seconds, k60, k60);
    require(flipped == 2 * clustered, "flip stamps keep both frames the early blit collapsed");

    std::printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
