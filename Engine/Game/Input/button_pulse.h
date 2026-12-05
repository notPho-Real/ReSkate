#pragma once
#include <cstdint>

namespace dingosdk::input {
// A caller-owned button output interval. Recognition and original edge claims
// remain with the input journal; sampling cannot start or extend an interval.
class ButtonPulse {
public:
    void reset() noexcept { active_=false; }
    void start(std::uint64_t now,std::uint64_t milliseconds) noexcept {
        began_=now;duration_=milliseconds;active_=milliseconds!=0;
    }
    bool sample(std::uint64_t now,bool permitted) noexcept {
        if(!permitted || now<began_ || now-began_>=duration_)active_=false;
        return active_;
    }
private:
    std::uint64_t began_{},duration_{};
    bool active_{};
};
}
