#pragma once
#include "Engine/Game/Skater/push_contact.h"
#include <cmath>
#include <cstdint>

namespace dingosdk::arcade_mode {
using skater_control::native_push_allowed;
using skater_control::NativePushContact;
// Native held-button acceleration supplies its own push cadence. Short taps
// merely ask for the current speed clamped to a native minimum; repeating them
// does not reliably advance the held-push steps. Never write a speed target.
class AutomaticPush {
public:
    void reset() noexcept { *this = {}; }
    bool movement_intent() const noexcept { return armed_ && movement_; }
    bool poll(std::uint64_t now, std::int16_t lx, std::int16_t ly, float speed,
              bool gameplay, bool permitted) noexcept {
        if (!gameplay || (sampled_ && now < previous_time_)) { reset(); return false; }
        previous_time_ = now;
        sampled_ = true;
        const bool neutral = std::abs(static_cast<int>(lx)) < 9000 && std::abs(static_cast<int>(ly)) < 9000;
        // Release movement after a menu/toggle boundary before starting again.
        if (neutral) { armed_ = true; movement_ = false; return false; }
        movement_ = ly >= 13000 || (std::abs(static_cast<int>(lx)) >= 13000 && ly > -9000);
        if (!armed_ || !movement_) {
            return false;
        }
        // Release ownership during exclusions. Native held pushing owns its
        // acceleration steps and top speed; a lower software cruise cap cut
        // off the later steps and left forward input coasting for too long.
        if (!permitted || !std::isfinite(speed) || speed < 0) {
            return false;
        }
        return true;
    }
private:
    bool armed_{}, sampled_{}, movement_{};
    std::uint64_t previous_time_{};
};
}
