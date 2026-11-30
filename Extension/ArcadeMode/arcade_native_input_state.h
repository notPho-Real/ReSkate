#pragma once
#include "Engine/Game/Skater/native_control_state.h"
#include "arcade_native_probe.h"
#include "arcade_native_trick.h"
#include "arcade_rail_pop.h"

namespace dingosdk::arcade_mode {
using NativeInputOwner = skater_control::Owner;
using NativeInputFrame = skater_control::Frame;
using NativeInputCorrelation = skater_control::Correlation;
// Cleanup-only physical continuity. This wrapper cannot be passed as input
// admission or an ordinary motion intent; OFF never revives command authority.
struct MotionCleanupProof {
    NativeInputFrame observed{};
    bool inspected{}; // False means lock contention, not a new observation.
    MotionCleanupProof() = default;
    explicit MotionCleanupProof(NativeInputFrame frame) noexcept : observed(frame), inspected(true) {}
};
// Retain the existing gameplay continuation policy around the shared observer.
// This adapter cannot publish a new native phase or renew its original evidence.
template<class Source>
class NativeInputSession : public Source {
public:
    // A client read can lead the original callback by one native phase. Keep
    // an already admitted session in that gap, without publishing this newer
    // phase or renewing any permission/clock. Hard withdrawal still wins.
    bool defer_client_phase(std::uint64_t now, NativeInputOwner observed_owner,
            NativeRequestSample sample, const NativeInputFrame& admitted, bool permitted,
            bool released_rail=false) const noexcept {
        const auto original = this->binding_owner_proof(now,observed_owner,sample);
        const auto ordinary=[](unsigned state,unsigned mode) {
            return (state==101 && mode<=1) ||
                (mode<=2 && (state==100 || state==103 || state==200 || state==201));
        };
        // Rail class changes also lead the callback during an admitted grind.
        // Keep only the original session proof until that callback observes
        // the new class. An unreleased setup still ends when contact is lost.
        const bool same_rail = rail_pop_physics_state(original.state) && original.mode<=2 &&
            rail_pop_physics_state(sample.state) && sample.crouch_mode<=2;
        // Only an existing released-pop lease can cross the native rail exit.
        // A held setup still ends at contact loss; this does not admit a pop.
        const bool rail_exit = released_rail && original.mode<=2 && sample.crouch_mode<=2 &&
            ((rail_pop_physics_state(original.state) &&
                (sample.state==701 || sample.state==200 || sample.state==201)) ||
             (original.state==701 && (sample.state==200 || sample.state==201)));
        return permitted && original.valid && admitted.valid && admitted.owner == original.owner &&
            ((ordinary(original.state,original.mode) && ordinary(sample.state,sample.crouch_mode)) || same_rail || rail_exit) &&
            admitted.owner_generation == original.owner_generation && now >= admitted.sampled_at &&
            now-admitted.sampled_at <= 150 && !this->correlate(now,observed_owner,sample).valid;
    }
};
using NativeInputState = NativeInputSession<skater_control::State>;
using NativeInputView = NativeInputSession<skater_control::View>;
}
