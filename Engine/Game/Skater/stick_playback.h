#pragma once
// Shared native stick-delivery machinery extracted without timing changes from
// the existing GPL v3 gesture playback. Native actor admission belongs to the
// caller; playback output is never proof that a trick executed.
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace dingosdk::skater_actions {
struct StickStep {
    unsigned tick{};
    std::int16_t x{}, y{};
};
// Authored offsets use sixtieths of a simulation second, not client callbacks.
// At30Hz one callback advances two units; multiple input reads advance none.
// Keep the counter monotonic across rate changes without a catch-up impulse.
class StickTickClock {
public:
    std::uint64_t advance(unsigned rate) noexcept {
        if (rate < 10 || rate > 1000) { rate_ = remainder_ = 0; return tick_; }
        if (rate != rate_) { rate_ = rate; remainder_ = 0; }
        remainder_ += 60;
        tick_ += remainder_ / rate; remainder_ %= rate;
        return tick_;
    }
private:
    std::uint64_t tick_{};
    unsigned rate_{}, remainder_{};
};

enum class StickSchedule { delivery_relative, absolute_ticks };


// Input ownership provenance only. Airtime and trick outcomes still come from
// the independent native observer. Actual final RS outputs must stay zero across
// distinct game ticks for30ms before omitting the authored neutral reset.
class NeutralStickDelivery {
public:
    void observe(std::uint64_t now, std::uint64_t tick, bool active, short x, short y) noexcept {
        if (!active || (seen_ && (now < last_ || tick < last_tick_))) { *this = {}; return; }
        if (!seen_ || !neutral_ || x || y) { since_ = now; since_tick_ = tick; }
        neutral_ = !x && !y; seen_ = true; last_ = now; last_tick_ = tick;
    }
    bool ready(std::uint64_t now) const noexcept {
        return seen_ && neutral_ && now >= last_ && now - last_ <= 150 &&
            last_ >= since_ && last_ - since_ >= 30 && last_tick_ > since_tick_;
    }
private:
    std::uint64_t since_{}, since_tick_{}, last_{}, last_tick_{};
    bool seen_{}, neutral_{};
};

class StickPlayback {
public:
    struct Output { bool owns_stick{}; std::int16_t x{}, y{}; };
    void set_schedule(StickSchedule schedule) noexcept {
        if (schedule_ == schedule) return;
        cancel();
        schedule_ = schedule;
    }
    StickSchedule schedule() const noexcept { return schedule_; }
    bool start_endpoint_hold(std::span<const StickStep> steps, std::uint64_t tick,
                             bool mirror_x = false) noexcept {
        if (!start(steps, tick, false, mirror_x, true)) return false;
        if (first_non_neutral_ >= last_non_neutral_) { cancel(); return false; }
        endpoint_hold_ = true;
        return true;
    }
    bool start(std::span<const StickStep> steps, std::uint64_t tick, bool hold_setup,
               bool mirror_x = false, bool airborne = false) noexcept {
        cancel();
        if (airborne && hold_setup) return false;
        if (steps.empty() || steps.size() > steps_.size() || steps.front().tick != 0 ||
            steps.back().tick > 180 || steps.back().x || steps.back().y) return false;
        for (std::size_t i = 1; i < steps.size(); ++i)
            if (steps[i].tick <= steps[i - 1].tick) return false;
        std::copy(steps.begin(), steps.end(), steps_.begin());
        if (mirror_x) for (std::size_t i = 0; i < steps.size(); ++i)
            steps_[i].x = static_cast<std::int16_t>(std::clamp(-static_cast<int>(steps_[i].x), -32768, 32767));
        size_ = steps.size(); began_ = last_ = step_at_ = tick; holding_ = hold_setup;
        airborne_ = airborne; timed_ = false; first_non_neutral_ = size_;
        for (std::size_t i = 0; i < size_; ++i)
            if (steps_[i].x || steps_[i].y) {
                first_non_neutral_ = std::min(first_non_neutral_, i); last_non_neutral_ = i;
            }
        return true;
    }
    void release(std::uint64_t tick) noexcept {
        // Withdrawing held input lets the native EAT/StateFlow own catch and
        // cleanup. Do not replay the setup or write the native held state.
        if (endpoint_hold_) { cancel(); return; }
        if (!holding_ || !size_) return;
        if (tick < last_) { cancel(); return; }
        holding_ = false; released_ = true; began_ = last_ = step_at_ = tick; timed_ = false;
    }
    Output sample(std::uint64_t tick) noexcept { return sample(tick, tick * 1000 / 60); }
    Output sample(std::uint64_t tick, std::uint64_t now) noexcept {
        if (!size_) return {};
        if (tick < last_ || (timed_ && now < last_ms_)) { cancel(); return {}; }
        if (!timed_) { step_at_ms_ = now; timed_ = true; }
        last_ms_ = now;
        last_ = tick;
        if (holding_) return {true, steps_[0].x, steps_[0].y};
        const auto elapsed = tick - began_;
        if (elapsed >= 180) { cancel(); return {}; }
        if (schedule_ == StickSchedule::absolute_ticks) {
            // Match the reference script's absolute game-tick timeline. A late
            // poll observes the latest due step without delaying later arcs. cat pouch
            const auto script_tick = elapsed + (released_ ? 18u : 0u);
            while (index_ + 1 < size_ && steps_[index_ + 1].tick <= script_tick) ++index_;
            if (endpoint_hold_) index_ = std::min(index_, last_non_neutral_);
            if (index_ + 1 == size_) { cancel(); return {}; }
            return {true, steps_[index_].x, steps_[index_].y};
        }
        const auto since_step = tick - step_at_;
        if (endpoint_hold_ && index_ == last_non_neutral_)
            return {true, steps_[index_].x, steps_[index_].y};
        if (index_ >= last_non_neutral_ &&
            since_step >= steps_[size_ - 1].tick - steps_[index_].tick) {
            cancel(); return {};
        }
        if (index_ + 1 < size_) {
            const auto spacing = steps_[index_ + 1].tick - steps_[index_].tick;
            // The one point between setup and flick in the air takes a read, not a
            // step. Given its own step, the flick went out on the very step that was
            // to read it, and a game that read first met it a step late: with steps
            // of 40 ms that is 100 ms after the setup, and those flips were all lost
            // (AC365, AC375, AC379, AC392). Longer strokes keep their steps.
            const bool passing = airborne_ && index_ == first_non_neutral_ + 1 && index_ + 1 == last_non_neutral_;
            // Sent before its step, the flick still lasts for the two steps it always had.
            const auto early = passed_ && index_ == last_non_neutral_ ? 2u : 0u;
            const auto due = passing ? 0 : early ? spacing + early : released_ ? (spacing > 18 ? spacing - 18 : 0) : spacing;
            // Tick publication can occur just after this output is delivered.
            // Preserve the existing native35ms airborne load in elapsed time,
            // including starts between frames. Other authored stages are unchanged.
            const auto minimum_ms = !airborne_ ? 0u : index_ == first_non_neutral_ ? 35u :
                index_ < first_non_neutral_ ? 30u : 0u;
            // The game draws the stick a little after its step is seen here. With
            // steps of 40 ms the 35 above ran out at that very step: the setup was
            // gone before the game drew it, and the flip never started (AC375).
            // So the setup also outlasts the first step it meets.
            // A step right after the start can have read the stick just before the
            // setup was there. Counted, it left the setup to end with the 35 above,
            // right before the next step read it (AC365, AC375, AC401).
            const bool setup = airborne_ && index_ == first_non_neutral_;
            if (setup && tick != step_at_ && !met_step_ && now - step_at_ms_ < read_ms) step_at_ = tick;
            if (setup && !met_step_ && tick != step_at_) { met_step_ = true; met_at_ = tick; met_at_ms_ = now; }
            const bool drawn = !setup || (met_step_ && (tick != met_at_ || now - met_at_ms_ >= drawn_ms));
            if (since_step >= due && now - step_at_ms_ >= minimum_ms && drawn && (!passing || now > step_at_ms_)) {
                // A late input poll must deliver the next arc, never jump over it.
                // Schedule later arcs from this delivery; same-tick reads are stable.
                ++index_; step_at_ = tick; step_at_ms_ = now; released_ = met_step_ = false; passed_ = passing;
            }
        }
        if (index_ + 1 == size_) { cancel(); return {}; }
        return {true, steps_[index_].x, steps_[index_].y};
    }
    void cancel() noexcept {
        size_ = index_ = first_non_neutral_ = last_non_neutral_ = 0;
        holding_ = released_ = airborne_ = timed_ = endpoint_hold_ = met_step_ = passed_ = false;
    }
    bool busy() const noexcept { return size_ != 0; }
    bool can_handoff_delivered_pop(std::uint64_t tick, std::uint64_t now) const noexcept {
        // Only the session's independently observed native Ollie may use this.
        // Delivery-relative playback has emitted every arc, including its final
        // nonneutral endpoint, on a preceding simulation tick. The following
        // airborne recipe owns the neutral reset; an old end hold is not a pop.
        if (!size_ || holding_ || airborne_ || !timed_ ||
            schedule_ != StickSchedule::delivery_relative ||
            first_non_neutral_ >= last_non_neutral_ ||
            index_ < last_non_neutral_ || tick <= step_at_ || now <= step_at_ms_ ||
            tick < last_ || now < last_ms_) return false;
        return true;
    }
    bool handoff_delivered_pop(std::uint64_t tick, std::uint64_t now) noexcept {
        if (!can_handoff_delivered_pop(tick,now)) return false;
        cancel();
        return true;
    }
    bool finish_neutral_tail() noexcept {
        // A completed flick has already delivered neutral before a following
        // airborne action may take ownership. Never truncate an authored arc.
        if (!size_ || holding_ || index_ <= last_non_neutral_) return false;
        cancel();
        return true;
    }
private:
    // Long enough for a read just after the step, and short enough that the flick is
    // out before the next one: the shortest steps the Deck logged are about 25 ms.
    static constexpr std::uint64_t drawn_ms = 14;
    // How far from a step seen here the game can have read the stick.
    static constexpr std::uint64_t read_ms = 8;
    std::array<StickStep, 128> steps_{};
    std::size_t size_{}, index_{}, first_non_neutral_{}, last_non_neutral_{};
    std::uint64_t began_{}, last_{}, step_at_{}, step_at_ms_{}, last_ms_{}, met_at_{}, met_at_ms_{};
    bool holding_{}, released_{}, airborne_{}, timed_{}, endpoint_hold_{}, met_step_{}, passed_{};
    StickSchedule schedule_{StickSchedule::delivery_relative};
};
}
