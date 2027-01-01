#pragma once
#include "grab_catalog.h"
#include <cmath>
#include <cstdint>
#include <optional>

namespace dingosdk::skater_actions::grabs {
// These are Enum.DetailedGrabType values emitted by the original loop actors,
// not Enum.GrabType values and not requested animation IDs.
struct IdentityObservation {
    std::int32_t detail{},one_footer{};
    bool valid{};
};
struct FooterObservation {
    bool air_known{},air{},exit_known{},exit{};
    // The exit field may not have a state-page slot until the first exit.
    // Either independently readable active tag proves native ownership; an
    // unreadable inactive sibling cannot disprove that positive observation.
    bool active() const noexcept {return (air_known && air) || (exit_known && exit);}
    bool known() const noexcept {return active() || (air_known && exit_known);}
};
template<class Read>
FooterObservation sample_footer_state(Read&& read) noexcept {
    FooterObservation out{};
    out.air_known=read(15u,out.air);
    out.exit_known=read(16u,out.exit);
    return out;
}
template<class ReadIdentity>
IdentityObservation observe_identity(const Profile& profile,ReadIdentity&& read_identity) noexcept {
    IdentityObservation out{};
    const bool footer=profile.one_footer!=0;
    // OneFooterType is independent of DetailedGrabType. A first one-footer
    // can initialize before the ordinary detailed-grab field is allocated.
    out.valid=read_identity(footer,footer?out.one_footer:out.detail);
    return out;
}
// Original native grab signals, read together from the qualified local state
// block. BS here is EnumGS.GrabType=2, not DetailedGrabType=2 (Method).
struct RetargetObservation {
    bool valid{},grabbing{},can_grab{},left{},right{};
    std::int32_t family{};
    bool selector_ready{}; // Original input producer has observed this lease's family selector.
    bool eligible(const Profile* selected=nullptr) const noexcept {
        const auto hands=selected?selected->hands:2u;
        return valid && grabbing && can_grab && left==((hands&1u)!=0) &&
            right==((hands&2u)!=0) && family==(selected?selected->family:2);
    }
    // The game holds the board in another grab than the one asked for. A grab
    // let go less than a step before the landing keeps its family on the
    // ground. The next one then ignores the selector and comes out as a plain
    // Indy or BS (AC342: every wrong grab in 33 followed such a landing).
    bool mistaken(const Profile& asked) const noexcept {
        return valid && grabbing && family!=0 && family!=asked.family;
    }
    // What a leftover family turns a grab with a selector into: a plain one
    // for the same hands. Grabs without a selector cannot go wrong this way.
    bool fell_back(const Profile& asked) const noexcept {
        return mistaken(asked) && asked.control().selector() && (family==1 || family==2 || family==9);
    }
};

// The gamepad producer applies two user preferences to X/A. A foot lease
// temporarily requests their unambiguous physical-foot configuration, then
// waits until the existing settings getter has actually returned it. Both-feet
// uses the native slide/B input, never simultaneous X+A (the hippy-jump input).
constexpr std::uint16_t foot_button(unsigned foot) noexcept {
    return foot==1?0x4000:foot==2?0x1000:foot==3?0x2000:0;
}

// A physical request remains pending through a brief release until independent
// native actor advancement AND the native dominant-pose tag agree. The deadline
// is a failure bound, never a required input pulse or animation setup duration.
class Lease {
public:
    static constexpr std::uint64_t initialization_limit_ms=1500, heartbeat_ms=150,
        wrong_hand_ms=50, wrong_pair_ms=200, wrong_end_ms=500, leftover_ms=150;
    // The foot takes 0.46 s to come back and the hand leaves after that. He
    // needs the rest to stretch his legs again before he lands.
    static constexpr float catch_seconds=.9f;
    static bool lands_soon(std::optional<float> seconds) noexcept {
        return seconds && std::isfinite(*seconds) && *seconds>0 && *seconds<catch_seconds;
    }
    // The hand going does not end the grab: the game first plays the foot's way
    // back, and lands him with one foot if that is still on. It starts about
    // 80 ms after the release and has the foot back at tick 27, 0.45 s. Near a
    // landing that part of the clip runs faster, to leave him 0.2 s with both
    // feet down. Only the Nose Judo does: eight of nine rode away with it, and
    // nine of nine Benihanas fell (AC417). The others were never tried.
    static constexpr float fastest_foot=4,foot_back_tick=28;
    static constexpr std::int32_t nose_judo_footer=11;
    static float foot_rate(std::optional<float> seconds,std::int32_t footer) noexcept {
        if(footer!=nose_judo_footer || !lands_soon(seconds))return 1;
        const float time=*seconds-.08f-.2f;
        if(time*fastest_foot<=.45f)return fastest_foot;
        return (time>=.45f)?1.f:.45f/time;
    }
    static float foot_ticks(float at,float ticks,float rate) noexcept {
        return rate>1 && at<foot_back_tick?ticks*rate:ticks;
    }
    bool request(const Profile* p,std::uint64_t now,bool held,bool full_exit=false) noexcept {
        if (!p) return false;
        // A new family cannot reuse an entry chooser already owned by the
        // previous family. Withdraw its foot, allow its native catch, then
        // release its hand and wait for the original grab state to clear.
        // Same-family tweaks keep their existing immediate retargeting.
        // Rocket too: a second hand added to a Nosegrab stayed a Nosegrab in
        // each of eight Deck tries. Both hands have to arrive together.
        // Verified fingerflip returns have already established their native
        // destination; they must not exit it again as if this were a B request.
        if (!retiring_ && selected_ && !transition_ && selected_->family!=p->family) {
            retiring_=selected_;
            retiring_footer_active_=footer_retained_;
        }
        selected_=p; requested_=refreshed_=now; released_=!held; full_exit_=full_exit;exit_decided_=false; acknowledged_=false; feet_started_=false; transition_=false;
        footer_retained_=false;footer_observed_at_=0;corrected_=false;wrong_since_=leftover_since_=0;
        return true;
    }
    void refresh(std::uint64_t now,bool held,bool same_air_owner) noexcept {
        if (!selected_) return;
        if (!same_air_owner || now<refreshed_ || now-refreshed_>heartbeat_ms) { cancel();return; }
        refreshed_=now;
        // A subsequent physical hold cannot resurrect this physical occurrence.
        released_=released_ || !held;
        if (!acknowledged_ && !transition_ && now-requested_>initialization_limit_ms) cancel();
    }
    bool acknowledge(std::int32_t detail,float delta,float before,float after,
                     bool initialized,bool exact_actor,bool native_grabbing,std::int32_t one_footer=0) noexcept {
        if (!selected_ || retiring_ || (selected_->one_footer ? !feet_started_ || one_footer!=selected_->one_footer : detail!=selected_->detail) ||
            !initialized || !exact_actor || !native_grabbing ||
            !std::isfinite(delta) || delta<=0 || !std::isfinite(before) || !std::isfinite(after) || after<=before) return false;
        acknowledged_=true;correcting_=false;return true;
    }
    bool intent(std::uint64_t now) const noexcept {
        return selected_ && now>=refreshed_ && now-refreshed_<=heartbeat_ms &&
            (acknowledged_ || transition_ || (now>=requested_ && now-requested_<=initialization_limit_ms)) &&
            (!(released_ && (acknowledged_ || transition_)) ||
             (footer_retained_ && now>=footer_observed_at_ && now-footer_observed_at_<=heartbeat_ms));
    }
    // The native OneFoot exit branches immediately to Grab.Loop.Exit when
    // CanGrab is lost. Withdraw the foot first and keep the original hand
    // through that native state, rather than truncating its catch animation.
    // Except when he lands before all of that is over: a hand that stays keeps
    // him folded onto the board, and he falls 0.35 s after the landing though B
    // was up in time. Then the hand goes at once and the game takes that branch.
    void observe_footer(std::uint64_t now,bool valid,bool one_foot_air,bool one_foot_exit,
                        std::optional<float> seconds_to_land={}) noexcept {
        retiring_footer_active_=retiring_ && retiring_->one_footer && valid && (one_foot_air || one_foot_exit);
        footer_retained_=selected_ && selected_->one_footer && acknowledged_ && !transition_ &&
            valid && (one_foot_air || one_foot_exit);
        // The first known countdown after the release decides. With time for the
        // whole way out, that is not cut off later on the same flight.
        if(awaits_footer() && seconds_to_land && *seconds_to_land>0) {
            exit_decided_=true;
            if(lands_soon(seconds_to_land))footer_retained_=false;
        }
        footer_observed_at_=now;
        if(selected_ && selected_->one_footer && released_ && acknowledged_ && !transition_ && !footer_retained_)
            cancel();
    }
    // B is up and the foot is still on its way: the only time the landing matters.
    bool awaits_footer() const noexcept {
        return released_ && acknowledged_ && !transition_ && !full_exit_ && !exit_decided_ && selected_ && selected_->one_footer;
    }
    bool releasing_footer() const noexcept {return released_ && acknowledged_ && footer_retained_;}
    bool changing_family() const noexcept {return retiring_!=nullptr;}
    bool observes_footer() const noexcept {
        return (selected_ && selected_->one_footer) || (retiring_ && retiring_->one_footer);
    }
    // A new press while the game holds the wrong grab, or while that one is
    // on its way out. Let go of it first, as when changing to another family.
    bool corrects(const RetargetObservation& native,std::uint64_t now) const noexcept {
        return selected_ && !acknowledged_ && !transition_ && intent(now) &&
            (correcting_ || (!retiring_ && native.mistaken(*selected_)));
    }
    void correct(const RetargetObservation& native) noexcept {
        // The new press may ask for the very grab the game holds.
        if(native.eligible(selected_))retiring_=nullptr;
        else if(!retiring_ && native.grabbing)retiring_=selected_;
        retiring_footer_active_=false;correcting_=retiring_!=nullptr;
    }
    bool physical_hold(std::uint64_t now) const noexcept {return !released_ && intent(now);}
    // A family with no grab behind it, before the first hand of this press. The
    // game gives a family up at the end of a grab in the air, and a landing
    // skips that. A foot needs half a second to come back to the board, so on
    // a small jump nearly every one-foot grab leaves its family, and the next
    // grab then comes out as another one.
    bool left_over(const RetargetObservation& native,bool foot_out) const noexcept {
        return selected_ && !acknowledged_ && !transition_ && !retiring_ && !foot_out &&
            native.valid && native.family!=0 && !native.grabbing && !native.can_grab &&
            !native.left && !native.right;
    }
    // A separately verified native transition has its own admission deadline.
    // Keep only its physical hold, without falsely acknowledging the old pose.
    void begin_transition() noexcept {transition_=true;footer_retained_=false;}
    bool acknowledged() const noexcept {return acknowledged_;}
    bool awaiting_retirement(std::uint64_t now) const noexcept {
        return selected_ && released_ && acknowledged_ && !transition_ && !retiring_ &&
            !footer_retained_ && now>=refreshed_ && now-refreshed_<=heartbeat_ms;
    }
    Control controls(const RetargetObservation& native,bool settings_applied) noexcept {
        if (!selected_) return {};
        if (retiring_) {
            if (!native.valid) return {};
            if (retiring_footer_active_) return retiring_->control();
            // Family alone may linger after landing or during an exit blend.
            // Require the native owner and eligibility to clear as well; no
            // elapsed pulse, enum reset or forced animation admits this change.
            if (native.grabbing || native.can_grab) {leftover_since_=0;return {};}
            // Only a grab can clear a family left over from the last landing.
            // With no hand on the board and none to come, take it as it is:
            // the wrong grab that follows is let go below.
            if (native.family!=0) {
                if(!leftover_since_)leftover_since_=refreshed_;
                if(refreshed_-leftover_since_<leftover_ms)return {};
            }
            retiring_=nullptr;leftover_since_=0;
            // This is the new native admission, after the old owner's exit.
            // The physical event's original timestamp remains in the request.
            requested_=refreshed_;
        }
        auto out=selected_->control();
        if(releasing_footer())return out;
        // Letting go in the air is what clears a leftover family. Do it once
        // and ask again. A grab that stays wrong opens the hand once the
        // button is up, so this flight leaves nothing for the next.
        if(acknowledged_ || transition_ || !native.mistaken(*selected_))wrong_since_=0;
        else {
            if(!wrong_since_)wrong_since_=refreshed_;
            const auto wrong=refreshed_-wrong_since_;
            // The family can trail the hand by a step. Two hands may take longer.
            if(!corrected_ && native.fell_back(*selected_) &&
               wrong>=(selected_->hands==3u?wrong_pair_ms:wrong_hand_ms)) {
                corrected_=correcting_=true;retiring_=selected_;retiring_footer_active_=false;
                wrong_since_=0;return {};
            }
            if(released_ && wrong>=wrong_end_ms) {cancel();return {};}
        }
        // The native hand producer can run before its RS selector producer.
        // Wait for the actual selector, not an elapsed controller-frame delay.
        // An established matching family already proves selection.
        if (out.selector() && !native.selector_ready &&
            !(native.valid && native.grabbing && native.family==selected_->family)) {
            out.hands=0;return out;
        }
        if (selected_->one_footer && settings_applied) {
            // CanOneFoot is owned by the original foot producer and may depend
            // on this input. Require the established grab, not that result.
            if (native.eligible(selected_)) feet_started_=true;
            if (feet_started_) out.feet=foot_button(selected_->foot);
        }
        return out;
    }
    const Profile* selected() const noexcept {return selected_;}
    void cancel() noexcept {*this={};}
private:
    const Profile* selected_{};
    const Profile* retiring_{};
    std::uint64_t requested_{},refreshed_{},footer_observed_at_{},wrong_since_{},leftover_since_{};
    bool released_{},acknowledged_{},feet_started_{},transition_{},footer_retained_{},retiring_footer_active_{};
    bool corrected_{},correcting_{},full_exit_{},exit_decided_{};
};
}
