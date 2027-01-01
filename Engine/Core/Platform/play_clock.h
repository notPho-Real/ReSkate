#pragma once
#include <atomic>
#include <cstdint>

// The millisecond clock of everything that waits on the game.
//
// The game can stand still for a moment: AC352 on the Deck, no physics step for a
// quarter of a second in the middle of a Manual. Nothing was lost in the game, but
// the system's clock had gone on, and every limit that asks "was this less than
// 150 ms ago?" had run out at once: the rider, the last controller read, the
// balance, the grab. There are far too many of those to teach each about a freeze.
//
// So this clock waits with the game. Between two physics steps it runs with the
// system's clock for `grace` ms, then 64 times slower, and after the next step at
// full speed again from there. It never goes back. A game silent for longer than
// `longest` is not frozen but paused, loading or gone: the clock then catches up,
// and every limit runs out as before.
//
// Two readings can only be compared when both are this clock's.
namespace dingosdk {
class PlayClock {
public:
    static constexpr std::uint64_t grace=48, slower=64, longest=1000, worth_telling=150;
    // What the system's clock reading `real` is on this one. Any thread.
    std::uint64_t at(std::uint64_t real) const noexcept {
        const auto now=unpack(packed_.load(std::memory_order_acquire));
        return now.step?read(now,real):real;
    }
    // A physics step of the local skater ran at `real`.
    void step(std::uint64_t real) noexcept {
        auto seen=packed_.load(std::memory_order_acquire);
        for(;;) {
            auto next=unpack(seen);
            if(next.step && real<=next.step)return;
            const auto silent=next.step?real-next.step:0;
            if(next.step)next.behind=real-read(next,real);
            next.step=real;
            // Too long for either field, after years: stay with what is there.
            if(next.step>step_mask || next.behind>behind_mask)return;
            if(!packed_.compare_exchange_weak(seen,(next.behind<<step_bits)|next.step,std::memory_order_acq_rel))continue;
            if(silent>worth_telling && silent<=longest)
                freeze_.store((((freeze_.load(std::memory_order_relaxed)>>16)+1)<<16)|silent,std::memory_order_release);
            return;
        }
    }
    // The last freeze a step has ended, for the log: how many so far, and its length.
    struct Freeze { std::uint64_t count{}, ms{}; };
    Freeze last_freeze() const noexcept {
        const auto word=freeze_.load(std::memory_order_acquire);
        return {word>>16,word&0xffffu};
    }
private:
    // Both in one word, so no reader sees one without the other.
    static constexpr unsigned step_bits=40;
    static constexpr std::uint64_t step_mask=(std::uint64_t{1}<<step_bits)-1, behind_mask=(std::uint64_t{1}<<(64-step_bits))-1;
    struct Reading { std::uint64_t step{}, behind{}; };
    static constexpr Reading unpack(std::uint64_t word) noexcept { return {word&step_mask,word>>step_bits}; }
    static constexpr std::uint64_t read(const Reading& now,std::uint64_t real) noexcept {
        // A reading taken just before a step that another thread has recorded since.
        if(real<now.step)real=now.step;
        const auto silent=real-now.step;
        return now.step-now.behind+(silent<=grace || silent>longest?silent:grace+(silent-grace)/slower);
    }
    std::atomic<std::uint64_t> packed_{}, freeze_{};
};
inline PlayClock& play_clock() noexcept { static PlayClock clock; return clock; }

// Every feature here reads the time with GetTickCount64 and compares the readings
// with each other, so they have to change to this clock together or not at all. The
// runtime does that in one place, its own import of GetTickCount64 (runtime_init.cpp).
// The system's function is kept here. Until then all of this is the system's clock.
using SystemMilliseconds=std::uint64_t(*)();
inline std::atomic<SystemMilliseconds>& system_milliseconds() noexcept {
    static std::atomic<SystemMilliseconds> read{};
    return read;
}
// Only for a runtime that has kept the system's function.
inline std::uint64_t play_milliseconds() noexcept {
    return play_clock().at(system_milliseconds().load(std::memory_order_acquire)());
}
inline void play_clock_step() noexcept {
    if(const auto read=system_milliseconds().load(std::memory_order_acquire))play_clock().step(read());
}
// How far the system's clock is ahead, for a reading of another steady clock that
// is compared with this one's. It moves in the system clock's own coarse ticks.
inline double play_clock_behind() noexcept {
    const auto read=system_milliseconds().load(std::memory_order_acquire);
    if(!read)return 0;
    const auto real=read();
    return static_cast<double>(real-play_clock().at(real));
}
}
