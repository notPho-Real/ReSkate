#pragma once
#include "arcade_combo_session.h"
#include "arcade_input_policy.h"
#include "Engine/Game/Skater/balance_input.h"
#include "Engine/Game/Skater/support_turn_preparation.h"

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
// Keep the accepted landing handoff's exact policy while sharing its native
// phase/owner lifetime with other callers. This alone grants no actuator.
class LandingManualPreparation : public skater_control::SupportTurnPreparation<InputNativeContext> {
public:
    LandingManualPreparation() noexcept : SupportTurnPreparation(1500,InputTiming::native_sample_lease_ms) {}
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
