// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace veyra::engine {
// Early present blit (prepareAhead) records PresentCapture::record() before the
// flip. The virtual camera and the live recorder stamp the frame at that call,
// so a real/generated pair prepared a few milliseconds apart looks like one
// camera tick and the other frame is dropped (#526).
//
// needsFrame is a one-shot (screenshot) or the camera's first frame.
// liveConsumer stays true for the whole time a virtual camera, recording, or
// instant replay is armed. With neither, prepare-ahead keeps its old behavior.
inline bool blocksPrepareAhead(bool hasCapture, bool needsFrame, bool liveConsumer) noexcept {
    return hasCapture && (needsFrame || liveConsumer);
}
}
