#pragma once
#include "arcade_combo_session.h"
#include "arcade_input_policy.h"

namespace dingosdk::arcade_mode {
inline SkatePose manual_input_pose(SkatePose candidate, bool native_pushing, bool established_balance,
        SkatePose physical = SkatePose::unknown) noexcept {
    // Presentation freshness must not erase valid physical input context.
    // The caller uses the existing owner-checked native wheel-contact reader;
    // combo/HUD identity admission remains independent and unchanged.
    if (candidate == SkatePose::unknown) candidate = physical;
    // A native push also lifts one wheel. Until independent balance is
    // established, its kick must not consume or cancel a fresh manual command.
    return native_pushing && !established_balance &&
        (candidate == SkatePose::manual || candidate == SkatePose::nose_manual) ? SkatePose::riding : candidate;
}
// Generic preparation is recognition only; state101 alone grants no RS owner.
inline bool manual_revert_preparation(bool valid, bool bail, unsigned state,
        unsigned mode, bool revert_pending) noexcept {
    return valid && !bail && state == 101 && mode == 1 && revert_pending;
}
// Input reservation for the existing, qualified landing Revert only. A queued
// Manual can prepare partial RS pressure in its original native101 episode.
// This is not balance admission, a Pivot successor, or physical Revert proof.
class LandingManualPreparation {
public:
    void cancel() noexcept { active_=entered_=returned_=false; origin_=last_={};return_at_=0; }
    void start(const InputNativeContext& native,std::uint64_t now) noexcept {
        cancel();
        if(!native.required || !native.fresh(now) || !native.flip.valid || !native.flip.object ||
           native.flip.id!=-1 || native.flip.state!=100 || native.flip.mode>1 ||
           native.airborne || native.rail_family || (native.flip.stance&0x40u))return;
        origin_=last_=native;started_=last_poll_=now;active_=true;
    }
    bool observe(const InputNativeContext& native,std::uint64_t now) noexcept {
        if(!active_)return false;
        if(!native.required || !native.fresh(now) || !native.follows(last_) ||
           now<last_poll_ || now-last_poll_>InputTiming::native_sample_lease_ms ||
           native.generations.owner!=origin_.generations.owner || !native.flip.valid ||
           native.flip.object!=origin_.flip.object || native.flip.id!=origin_.flip.id ||
           native.airborne || native.rail_family || native.air_episode()!=origin_.air_episode() ||
           native.flip.mode>1 || (native.flip.stance&0x40u) ||
           (native.flip.stance&~0x20u)!=(origin_.flip.stance&~0x20u)) {
            cancel();return false;
        }
        if(native.flip.state==100) {
            if(entered_) {
                // A client admission snapshot may trail this native return.
                // Retain only existing partial input through its publication
                // lease. The original return time cannot be renewed.
                const bool same_return=(returned_ || (native.physics_step>last_.physics_step &&
                    native.sampled_at>last_.sampled_at)) && native.generations.action>origin_.generations.action &&
                    native.generations.action-origin_.generations.action==2 && native.flip.mode==1;
                if(!same_return) {cancel();return false;}
                if(!returned_)return_at_=native.sampled_at;
                if(now<return_at_ || now-return_at_>InputTiming::native_sample_lease_ms) {cancel();return false;}
                returned_=true;
            } else if(native.generations.action!=origin_.generations.action ||
               now<started_ || now-started_>1500) { cancel();return false; }
        } else if(!returned_ && native.flip.state==101 && native.physics_step>origin_.physics_step &&
                  native.sampled_at>origin_.sampled_at &&
                  native.generations.action>origin_.generations.action &&
                  native.generations.action-origin_.generations.action==1) {
            entered_=true;
        } else { cancel();return false; }
        last_=native;last_poll_=now;
        return entered_ && native.flip.mode==1 && native.contacts_known && (native.contacts&0xc000u);
    }
    std::uint64_t started_at() const noexcept { return active_?started_:0; }
    bool returned() const noexcept { return returned_; }
private:
    InputNativeContext origin_{},last_{};
    std::uint64_t started_{},last_poll_{},return_at_{};
    bool active_{},entered_{},returned_{};
};
// Internal physical handoff proof: verified original balance, native101 followed
// by100/1 under the same owner. ack_at timestamps that native
// transition, not a score-label event or an award. Matching contact must still
// corroborate successor delivery; this cannot adopt generic one-wheel contact.
struct ManualRevertContact {
    std::uint64_t owner{},step{},contact{},ack_at{};
    std::uint32_t previous_stance{}; // Origin diagnostic only; leading foot need not change in a180.
    bool operator==(const ManualRevertContact&) const = default;
};
struct ManualInputDiagnostic {
        int stick{}, pad{}, stick_first{}, pad_first{}, request{};
        std::uint64_t stick_at{}, pad_at{}, request_at{};
        unsigned rejected{};
        bool safe{}, preparation{}, owns{}, confirmed{};
        std::uint64_t recognized_at{};
        bool from_air{};
        std::uint64_t recognition_id{}; // Diagnostic lineage only; no actuation decision.
        bool held_air{}; // Continuously held final direction, owned by this actor.
        ManualRevertContact revert{};
        bool release_requested{}; // Explicit physical cancellation, never an observation timeout.
        bool air_episode_owned{}; // Admitted preparation still belongs to its verified native flight.
        bool operator==(const ManualInputDiagnostic&) const = default;
    };
// Native actuation only. Recognition and physical continuity belong to the
// controller session's shared journal. Contact/history still prove the result.
class ManualActuation {
public:
    struct Output { bool owns_stick{}, confirmed{}; std::int16_t y{}; bool suppress_reverse{}; };
    static constexpr auto ground_pair_ms = InputTiming::ground_pair_ms, ground_sample_slack_ms = InputTiming::ground_sample_slack_ms;
    static constexpr auto air_pair_ms = InputTiming::air_pair_ms, air_request_ms = InputTiming::air_request_ms;
    static constexpr std::uint64_t acquisition_ms = 1200;
    void cancel() noexcept { confirmed_ = established_ = balance_established_ = air_prepared_ = landed_ = wrong_contact_ = clocked_ = held_air_ = flight_bound_ = false; requested_ = 0; recognition_id_=0; hard_reset_ = true; }
    // Resume one retained, independently revalidated episode after suspension.
    // No recognition/controller edge and no new acquisition clock is created.
    void resume(const ManualInputDiagnostic& d) noexcept {
        if(busy() || !d.owns || (d.request!=-1 && d.request!=1))return;
        requested_=d.request;requested_at_=d.request_at;recognized_at_=d.recognized_at;recognition_id_=d.recognition_id;
        confirmed_=established_=balance_established_=landed_=true;air_prepared_=d.from_air;
        hard_reset_=clocked_=wrong_contact_=held_air_=flight_bound_=false;
    }
    bool hard_reset() const noexcept { return hard_reset_; }
    bool busy() const noexcept { return requested_ != 0; }
    bool established_balance() const noexcept { return requested_ && confirmed_ && balance_established_; }
    bool initial_ground_acquisition(std::uint64_t now) const noexcept {
        return requested_ && !air_prepared_ && !established_ && now >= requested_at_ &&
            now-requested_at_ < acquisition_ms;
    }
    int requested() const noexcept { return requested_; }
    std::uint64_t recognized_at() const noexcept { return requested_ ? recognized_at_ : 0; }
    std::uint64_t recognition_id() const noexcept { return requested_ ? recognition_id_ : 0; }
    bool from_air() const noexcept { return requested_ && air_prepared_; }
    bool held_air() const noexcept { return requested_ && air_prepared_ && !landed_ && held_air_; }
    bool air_episode_owned() const noexcept { return requested_ && air_prepared_ && !landed_ && flight_bound_; }
    std::uint64_t requested_at() const noexcept { return requested_ ? requested_at_ : 0; }
    bool request(std::uint64_t now, int direction, bool airborne, bool safe,
                 bool prepared_air, std::uint64_t recognized_at,std::uint64_t recognition_id=0, bool held_air=false,
                 bool flight_bound=false) noexcept {
        if (!safe || requested_ || (direction != -1 && direction != 1)) return false;
        if (prepared_air && (now < recognized_at || now - recognized_at > air_request_ms)) return false;
        hard_reset_ = false; requested_ = direction;
        // Keep recognition immutable. A verified flight owns admitted preparation;
        // first ground execution begins the separate landing-settling clock.
        requested_at_ = prepared_air && airborne ? recognized_at : now;
        recognized_at_ = recognized_at;recognition_id_=recognition_id;
        air_prepared_ = prepared_air; landed_ = !airborne;
        held_air_ = prepared_air && airborne && held_air;
        flight_bound_ = prepared_air && airborne && flight_bound;
        confirmed_ = established_ = balance_established_ = wrong_contact_ = false;
        return true;
    }
    Output sample(std::uint64_t now, bool gameplay, bool safe, SkatePose observed,
                  bool conflicting, std::uint16_t buttons, bool balance_admitted = false,
                  bool trigger_only_conflict = false, bool contact_only = false, bool held_air=false,
                  bool flight_continues=false, bool native_revert_pending=false) noexcept {
        // Typed, independently admitted balance owns these configured vertical
        // held controls. Opposed command recognition remains a separate guard;
        // it must not drop the established native RS balance hold.
        const auto wanted=requested_<0 ? SkatePose::manual : SkatePose::nose_manual;
        const bool vertical_balance=balance_admitted && requested_ && confirmed_ && observed==wanted;
        // A newer native contact generation can precede the client balance
        // publication. Retain an already-established RS hold for trigger-only
        // input while the queued revert waits for current admission. Cancelling
        // here would turn the same RT edge into an unrelated ground revert.
        // This grants no revert admission, contact evidence or balance control.
        const bool retained_trigger_hold=trigger_only_conflict && requested_ && confirmed_ &&
            balance_established_ && observed==wanted;
        const bool opposed_vertical=(buttons&3u)==3u && !vertical_balance;
        if (!gameplay || !safe || (conflicting && !(vertical_balance && trigger_only_conflict) && !retained_trigger_hold) || (buttons & 0xf030u) || (buttons & 0x0300u) == 0x0300u ||
            opposed_vertical || (buttons & 12u) == 12u || observed == SkatePose::bail ||
            observed == SkatePose::grind || (clocked_ && now < last_)) {
            const bool hard = !gameplay || (buttons & 0x0030u) || opposed_vertical || (buttons & 12u) == 12u ||
                observed == SkatePose::bail || observed == SkatePose::grind || (clocked_ && now < last_);
            cancel(); hard_reset_ = hard; return {};
        }
        clocked_ = true; last_ = now;
        if (requested_) {
            // Unadmitted requests expire; admitted preparations follow native
            // flight identity. Landing settling has its own bounded clock.
            if (air_prepared_ && !landed_ && !confirmed_) {
                // A continuously held final direction is live input, not a
                // renewed released request. Once lost, it cannot rearm itself.
                held_air_ = held_air_ && held_air;
                // The admission deadline bounds an unverified request, not an
                // already-delivered preparation in the same native flight.
                // Neutral stick input does not withdraw that landing selection.
                // A brief landing/rebound between input polls still has the
                // original bounded preparation window. It cannot inherit the
                // old flight's extended authority or renew that deadline.
                if (flight_bound_ && !flight_continues) flight_bound_ = false;
                if (!flight_bound_ && now - requested_at_ > air_request_ms && !held_air_) { cancel(); return {}; }
                // Missing observation is neither ground nor wheel contact. It
                // cannot turn the recognition deadline into a fresh lease.
                if (observed == SkatePose::riding || observed == SkatePose::manual ||
                    observed == SkatePose::nose_manual) { landed_ = true; requested_at_ = now; }
            }
            const auto opposite = requested_ < 0 ? SkatePose::nose_manual : SkatePose::manual;
            // A prepared landing can briefly touch one wheel then rebound. The
            // fixture measured17ms contact followed by150ms air. Retain only
            // that bounded initial landing request; intentional trick commands
            // still cancel above, and established manual takeoffs release.
            const bool settling_air = confirmed_ && air_prepared_ && observed == SkatePose::air &&
                now - first_confirmed_at_ < 250;
            // The Nose Manual fixture first touched the opposite wheel17ms,
            // rebounded200ms, then reached the requested pose. Keep only that
            // initial unconfirmed preparation; never call the wrong pose a match.
            if (observed == opposite && air_prepared_ && !confirmed_ && !wrong_contact_) {
                wrong_contact_ = true; wrong_contact_at_ = now;
            }
            const bool brief_wrong_contact = air_prepared_ && !confirmed_ && wrong_contact_ &&
                now - wrong_contact_at_ < 50;
            if ((observed == opposite && !brief_wrong_contact) ||
                (wrong_contact_ && !confirmed_ && now - wrong_contact_at_ >= 250) ||
                (confirmed_ && observed == SkatePose::air && !settling_air)) {
                cancel(); return {};
            }
            if (observed == wanted) {
                if (!confirmed_) first_confirmed_at_ = now;
                confirmed_ = true; confirmed_at_ = now;
                balance_established_ = balance_established_ || balance_admitted;
                // Physical confirmation remains available to existing balance
                // controls. Independent history ends only the initial ground
                // acquisition exception; model feedback alone cannot do so.
                if (!contact_only || air_prepared_) established_ = true;
            }
            // Brief observer gaps must not drop a held native manual. A failed
            // request or an observed exit always has a bounded release path.
            // Acquisition ends once matching contact and independent balance are admitted.
            // A one-poll balance-publication gap must use the continuation
            // lease below, not re-enter an already expired acquisition timer.
            // A verified manual's native RT transition owns a separate bounded
            // lease. Its temporary wheel-contact loss must not expire this RS
            // actuator after150ms. Do not renew contact or admit a new balance;
            // the session still requires original successor observations.
            if (((!air_prepared_ || landed_) && (!confirmed_ || !balance_established_) && now - requested_at_ >= acquisition_ms) ||
                (confirmed_ && !native_revert_pending && !initial_ground_acquisition(now) &&
                 now - confirmed_at_ >= (settling_air ? 200u : 150u))) {
                cancel(); return {};
            }
            return {true, confirmed_, static_cast<std::int16_t>(requested_ * 20000)};
        }
        return {};
    }
private:
    bool hard_reset_{}, clocked_{}, confirmed_{}, established_{}, balance_established_{}, air_prepared_{}, landed_{}, wrong_contact_{}, held_air_{}, flight_bound_{};
    int requested_{};
    std::uint64_t last_{}, requested_at_{}, recognized_at_{}, recognition_id_{}, confirmed_at_{}, first_confirmed_at_{}, wrong_contact_at_{};
};
}
