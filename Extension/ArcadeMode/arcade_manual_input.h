#pragma once
#include "arcade_combo_session.h"
#include "arcade_input_policy.h"
#include "Engine/Game/Skater/balance_input.h"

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
class ManualActuation : public skater_control::BalanceInput {
    using Base=skater_control::BalanceInput;
public:
    static constexpr auto ground_pair_ms=InputTiming::ground_pair_ms,ground_sample_slack_ms=InputTiming::ground_sample_slack_ms;
    static constexpr auto air_pair_ms=InputTiming::air_pair_ms,air_request_ms=InputTiming::air_request_ms;
    static constexpr std::uint64_t acquisition_ms=1200;
    ManualActuation() noexcept : Base(acquisition_ms,air_request_ms) {}
    void resume(const ManualInputDiagnostic& d) noexcept {
        Base::resume({d.owns,d.request,d.request_at,d.recognized_at,d.recognition_id,d.from_air});
    }
    Output sample(std::uint64_t now,bool gameplay,bool safe,SkatePose observed,
                  bool conflicting,std::uint16_t buttons,bool balance_admitted=false,
                  bool trigger_only_conflict=false,bool contact_only=false,bool held_air=false,
                  bool flight_continues=false,bool native_revert_pending=false) noexcept {
        const auto wanted=requested()<0?SkatePose::manual:SkatePose::nose_manual;
        const bool vertical_balance=balance_admitted && requested() && confirmed() && observed==wanted;
        const bool retained_trigger_hold=trigger_only_conflict && established_balance() && observed==wanted;
        const bool opposed_vertical=(buttons&3u)==3u && !vertical_balance;
        const bool terminate=!gameplay || !safe ||
            (conflicting && !(vertical_balance && trigger_only_conflict) && !retained_trigger_hold) ||
            (buttons&0xf030u) || (buttons&0x0300u)==0x0300u || opposed_vertical || (buttons&12u)==12u;
        const bool hard=!gameplay || (buttons&0x0030u) || opposed_vertical || (buttons&12u)==12u;
        const auto support=observed==SkatePose::manual?Support::rear_truck:
            observed==SkatePose::nose_manual?Support::front_truck:
            observed==SkatePose::riding?Support::riding:observed==SkatePose::air?Support::air:
            observed==SkatePose::bail?Support::bail:observed==SkatePose::grind?Support::rail:Support::unknown;
        return Base::sample(now,support,terminate,hard,balance_admitted,contact_only,
            held_air,flight_continues,native_revert_pending);
    }
};}
