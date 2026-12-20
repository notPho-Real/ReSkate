#pragma once
#include "rail_entry.h"
#include "no_bail.h"
namespace dingosdk::grind_target {
// Only the caller's own one-pass proposal. Physical contact, active target,
// alignment, player input and established grind state are never outputs.
struct AirProposal {
    NoBailSkater owner{};
    control_program::RailEntrySnapshot intent{};
    unsigned state{}, family{}, selected{}, output{};
    std::uintptr_t actor{};
    static unsigned approach(unsigned value) noexcept {
        if(value==100 || value==101 || value==103)return 100;
        if(value==200 || value==201)return 200;
        return 0;
    }
    bool matches_owner() const noexcept {
        return actor && owner.base && owner.entity && owner.core && owner.rig && owner.context &&
            family && approach(state)==family && !output && approach(intent.state) &&
            (approach(intent.state)==family || family==200) &&
            intent.session && intent.owner_generation && intent.controller<4 && intent.step &&
            intent.decision!=control_program::RailEntryDecision::stock;
    }
};
inline bool deny_new_air_proposal(const AirProposal& before,const AirProposal& after) noexcept {
    if(!before.matches_owner() || !after.matches_owner() || before.owner!=after.owner || before.actor!=after.actor ||
       before.state!=after.state || before.selected!=0 || after.selected!=1)return false;
    const auto& first=before.intent;
    const auto& live=after.intent;
    if(first.controller!=live.controller || first.session!=live.session ||
       first.owner_generation!=live.owner_generation || first.step!=live.step || first.state!=live.state)return false;
    // A press arriving during the selector still applies. No cached press
    // overrides a newer release or a stale poll for this same bound player.
    return live.decision!=control_program::RailEntryDecision::allow || !live.sequence || !live.at;
}
}
