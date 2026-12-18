#pragma once
#include "native_control_state.h"

namespace dingosdk::skater_control {
// Original native ground-turn admission history. This is a bounded successor
// lease, never physical rotation, supported balance completion or score credit.
struct BalanceTurnLink {
    struct Observation {
        bool valid{};
        std::uint64_t owner{},contact{},action{},step{},at{};
        bool airborne{},rail{};
        std::uint32_t state{},mode{},stance{};
        NativeOrientation orientation{};
        bool fresh(std::uint64_t now) const noexcept {
            return valid && owner && contact && action && step && now>=at && now-at<=150;
        }
        static Observation from_frame(const Frame& f) noexcept {
            return {f.valid,f.owner_generation,f.contact_generation,f.action_generation,
                f.physics_step,f.sampled_at,f.airborne,f.rail_family,f.state,f.mode,
                f.stance_and_push,f.orientation};
        }
    };
    int direction{};
    std::uint64_t started{},confirmed_at{},owner{};
    std::uint32_t stance{};
    std::uint64_t recognition{},step{},contact{};
    bool issued{};
    std::uint64_t transition_step{},observed_step{},observed_at{};
    bool native_started{};
    NativeOrientation orientation{};
    std::uint64_t returned_at{};
    bool limit_native_duration{};

    bool expired(std::uint64_t now) const noexcept {
        if(now<started)return true;
        if(confirmed_at)return now<confirmed_at || now-confirmed_at>1100;
        if(returned_at)return now<returned_at || now-returned_at>1100;
        // A native transition retires the entry deadline for observers.
        // A program driving the stick can also bound its own output lifetime.
        return (!native_started || limit_native_duration) && now-started>1500;
    }
    void observe(const Observation& frame) noexcept {
        if(!direction || confirmed_at)return;
        if(!frame.valid || frame.owner!=owner || expired(frame.at) ||
           frame.airborne || frame.rail || frame.mode!=1 || (frame.stance&0x40u) ||
           (frame.state!=100 && frame.state!=101)) {
            transition_step=0;return;
        }
        if(frame.step<=step || frame.step<=observed_step)return;
        if(observed_step && (frame.step!=observed_step+1 ||
           frame.at<observed_at || frame.at-observed_at>150))transition_step=0;
        observed_step=frame.step;observed_at=frame.at;
        if(frame.state==101){native_started=true;transition_step=frame.step;return;}
        if(transition_step && frame.step>transition_step) {
            if(!returned_at)returned_at=frame.at;
            if(orientation.valid && frame.orientation.valid &&
               orientation.fakie!=frame.orientation.fakie)confirmed_at=frame.at;
        } else if(native_started) {
            *this={}; // A return across an observation gap cannot acknowledge.
        }
    }
    std::uint64_t pending(std::uint64_t now,const Observation& frame) const noexcept {
        const bool current=direction && frame.fresh(now) && frame.owner==owner &&
            !expired(now) && !frame.airborne && !frame.rail &&
            (frame.state==100 || frame.state==101) && frame.mode<=1 && !(frame.stance&0x40u);
        return current?started:0;
    }
};
}
