#pragma once
#include <atomic>
#include <cstdint>
// A rider who is held in the air (a plugin's freeze) has no landing to come to.
// The game does not know that. At takeoff it plans how long the flight lasts, and
// some time after that plan has run out its animation gives up: it asks for a
// wipeout and for a step off the board. AC326 held two riders still above a post.
// The plan ran out .92 and .94 s after takeoff, and both bailed .47 and .50 later.
namespace dingosdk::held_flight {
// What is left of the plan while the hold lasts, in seconds. A rider who is let
// go with a jump has about this long until the wheels are down.
inline constexpr float left=.9f;
inline bool keep_open(float elapsed,float duration,float& next) noexcept {
    if(!(elapsed>=0 && elapsed<600) || !(duration>=0 && duration<600) || duration>=elapsed+left)return false;
    next=elapsed+left;
    return true;
}
// The game's state choice reads the step off before the wipeout, so refusing the
// wipeout alone still puts a held rider on foot. Named by the hold's own physics
// steps, and it ends by itself when those stop.
class StepOff {
public:
    static constexpr std::uint64_t gap_ms=200;
    void hold(std::uintptr_t core,std::uint64_t now) noexcept {
        if(!core)return;
        core_.store(0,std::memory_order_release);
        until_.store(now+gap_ms,std::memory_order_relaxed);
        core_.store(core,std::memory_order_release);
    }
    bool refuses(std::uintptr_t core,std::uint64_t now) const noexcept {
        return core && core_.load(std::memory_order_acquire)==core && now<until_.load(std::memory_order_relaxed);
    }
private:
    std::atomic<std::uintptr_t> core_{};
    std::atomic<std::uint64_t> until_{};
};
inline StepOff& step_off() noexcept {static StepOff value;return value;}
}
