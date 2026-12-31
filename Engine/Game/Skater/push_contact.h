#pragma once
#include <cstdint>

namespace dingosdk::skater_control {
// The supported native push code consumes request_words[0] bit0x40 (also read
// by trainer_push_speed). A native push lifts one wheel; that is permission to
// continue pushing while its independent request is present. The policy below
// separately bounds the measured wheel-recovery interval. Established
// balance, missing contact and every non-riding state remain exclusions.
constexpr bool native_push_allowed(bool valid, unsigned state, unsigned mode,
        unsigned contacts, bool native_pushing, bool balancing) noexcept {
    return valid && state == 100 && mode == 1 && !balancing &&
        (contacts == 0xc000u || (native_pushing && (contacts == 0x4000u || contacts == 0x8000u)));
}
// Native525–725ms push evidence is followed by about100ms of one-wheel
// recovery. Releasing X there turns a held push back into a tap. Only a fresh
// native push may bridge that contact; context/balance/owner resets revoke it.
class NativePushContact {
public:
    static constexpr std::uint64_t recovery_ms = 200;
    // The wheel came back after more than 200 ms in 23 of 173 recorded pushes,
    // and after 274 ms at the latest. Room for one physics step that comes late
    // on top. For a push that is kept until it ends.
    static constexpr std::uint64_t longest_recovery_ms = 360;
    void reset() noexcept { *this = {}; }
    bool poll(std::uint64_t now, bool valid, unsigned state, unsigned mode,
              unsigned contacts, bool pushing, bool balancing,
              std::uint64_t recovery = recovery_ms) noexcept {
        if (!valid || state != 100 || mode != 1 || balancing ||
            (clocked_ && now < last_) ||
            (contacts != 0xc000u && contacts != 0x4000u && contacts != 0x8000u)) {
            reset(); return false;
        }
        clocked_ = true; last_ = now;
        if (pushing) { seen_ = true; pushed_at_ = now; }
        return native_push_allowed(valid, state, mode, contacts,
            pushing || (seen_ && now - pushed_at_ <= recovery), balancing);
    }
private:
    std::uint64_t last_{}, pushed_at_{};
    bool clocked_{}, seen_{};
};
}
