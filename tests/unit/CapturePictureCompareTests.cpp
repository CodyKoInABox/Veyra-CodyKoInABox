#include "veyra/engine/CapturePictureCompare.h"

#include <iostream>

int main() {
    using namespace veyra::engine;
    int failures = 0;
    const auto check = [&](bool pass, const char* text) {
        std::cout << (pass ? "PASS " : "FAIL ") << text << '\n';
        failures += !pass;
    };

    {
        const auto off = capturePictureComparePolicy(false, false, false, false, false);
        check(!off.enabled && !off.retainFirstUnread,
              "default ContentRate keeps pictureCompare off");
    }
    {
        const auto dedup = capturePictureComparePolicy(true, false, false, false, false);
        check(dedup.enabled && !dedup.retainFirstUnread,
              "content dedup arms pictureCompare without retain");
    }
    {
        const auto repair = capturePictureComparePolicy(true, false, true, false, false);
        check(repair.enabled && repair.retainFirstUnread,
              "Auto cadence repair retains the first unread copy");
    }
    {
        const auto halfCompat = capturePictureComparePolicy(false, true, false, true, false);
        check(halfCompat.enabled && halfCompat.retainFirstUnread,
              "compatible 60->30 arms pictureCompare and retain");
    }
    {
        const auto halfOriginal = capturePictureComparePolicy(false, true, false, false, false);
        check(halfOriginal.enabled && !halfOriginal.retainFirstUnread,
              "original 60->30 arms pictureCompare without retain");
    }
    {
        const auto ultraDedup = capturePictureComparePolicy(true, false, true, false, true);
        check(!ultraDedup.enabled && !ultraDedup.retainFirstUnread,
              "UltraLow keeps pictureCompare off for content dedup");
    }
    {
        const auto ultraHalf = capturePictureComparePolicy(false, true, false, true, true);
        check(!ultraHalf.enabled && !ultraHalf.retainFirstUnread,
              "UltraLow keeps pictureCompare off for 60->30");
    }
    {
        const auto ultraIdle = capturePictureComparePolicy(false, false, false, false, true);
        check(!ultraIdle.enabled && !ultraIdle.retainFirstUnread,
              "UltraLow with Transport ContentRate stays off");
    }
    {
        const auto both = capturePictureComparePolicy(true, true, true, true, false);
        check(both.enabled && both.retainFirstUnread,
              "non-UltraLow with dedup and half-rate still arms compare");
    }
    {
        const auto ultraBoth = capturePictureComparePolicy(true, true, true, true, true);
        check(!ultraBoth.enabled && !ultraBoth.retainFirstUnread,
              "UltraLow wins over dedup and half-rate arming");
    }

    if (failures) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}
