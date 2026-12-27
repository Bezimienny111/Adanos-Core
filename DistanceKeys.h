// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <cstdint>

namespace locator {

struct Toggle {
    bool active = false;
    bool held = false;

    bool poll(bool down, bool playing) {
        const bool changed = playing && down && !held;
        held = down;
        if (changed)
            active = !active;
        return changed;
    }
};

inline constexpr int minDistance = 100;
inline constexpr int maxDistance = 10000;

struct DistanceKeys {
    bool blocked = true;
    int direction = 0;
    std::uint64_t nextRepeat = 0;

    bool poll(unsigned& distance, bool shift, bool minus, bool equals, std::uint64_t now) {
        if (!shift || minus == equals) {
            blocked = minus || equals;
            direction = 0;
            return false;
        }
        const int step = minus ? -100 : 100;
        if (blocked || (step == direction && now < nextRepeat))
            return false;
        nextRepeat = now + (step == direction ? 80 : 350);
        direction = step;
        const unsigned previous = distance;
        distance = std::clamp(static_cast<int>(distance) + step, minDistance, maxDistance);
        return distance != previous;
    }
};

} // namespace locator
