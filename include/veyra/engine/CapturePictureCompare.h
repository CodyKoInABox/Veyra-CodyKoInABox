#pragma once
namespace veyra::engine {
// Arms CaptureCardSource::setPictureCompare for SampleCB whole-picture
// compares used by content dedup and 60->30. Picture compare is off by
// default; dedup or half-rate turns it on so the capture callback can stamp
// picture ids before upload.
//
// UltraLow keeps the capture-path compare off even when ContentRate would
// otherwise arm it: that work adds per-frame overhead on the delivery
// thread. Non-UltraLow keeps the existing dedup / half-rate arming, including
// retain-first-unread for Auto cadence repair and compatible 60->30 (#401).
// Engine-side compare still covers non-direct CPU frames when callback ids
// are absent.
struct CapturePictureComparePolicy {
    bool enabled = false;
    bool retainFirstUnread = false;
};

constexpr CapturePictureComparePolicy capturePictureComparePolicy(
    bool dedupActive,
    bool halfRate,
    bool captureCadenceRepair,
    bool skipHalfRateRepeats,
    bool ultraLow) {
    const bool enabled = (dedupActive || halfRate) && !ultraLow;
    return CapturePictureComparePolicy{
        enabled,
        enabled && (captureCadenceRepair || (halfRate && skipHalfRateRepeats)),
    };
}
} // namespace veyra::engine
