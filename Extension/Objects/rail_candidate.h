#pragma once
#include "Engine/Game/Build/20260929/placement_adapters.h"
#include "Extension/Skater/no_bail.h"
#include "Extension/Skater/rail_entry.h"
#include <cstddef>
#include "Engine/Game/Build/20260929/arcade_grind_transition.h"

namespace dingosdk::placement_adapters::candidate {
namespace contract = game::build::v20260929::placement_adapters;
using control_program::RailEntryDecision;
struct Observation {
    NoBailSkater owner{};
    control_program::RailEntrySnapshot policy{};
    std::uintptr_t cache{}, receiver{}, actor{}, actor_table{};
    std::uint64_t world{}, at{}, pair{};
    unsigned state{}, family{}, count{};
    bool disabled{};

    bool matches_owner() const noexcept {
        return owner.base && owner.core && owner.context && owner.entity && owner.rig &&
            cache && receiver && pair && policy.step && policy.session && policy.controller < 4 &&
            policy.owner_generation && policy.decision != RailEntryDecision::stock;
    }
};
inline bool approaching(unsigned state, unsigned family) noexcept {
    return (family == 100 && (state == 100 || state == 101 || state == 103)) ||
           (family == 200 && (state == 200 || state == 201));
}
inline bool published_approach(unsigned published, unsigned live_family) noexcept {
    // The owned observer can still be on the ground at the first airborne
    // callback. Never carry the opposite transition across a landing.
    return approaching(published, live_family) || (live_family == 200 && approaching(published, 100));
}
inline bool attached_or_unknown(const Observation& sample) noexcept {
    namespace grind = game::build::v20260929::arcade_grind_transition;
    if (!sample.actor || sample.actor_table <= sample.owner.base)
        return true;
    const auto offset = sample.actor_table - sample.owner.base;
    if (offset == grind::transition_vtable)
        return true;
    for (const auto table : grind::contact_vtables)
        if (offset == table)
            return true;
    return false;
}
inline bool same_approach(const Observation& gathered, const Observation& current) noexcept {
    if (!gathered.matches_owner() || !current.matches_owner() || gathered.owner != current.owner ||
        gathered.world != current.world || gathered.pair != current.pair ||
        gathered.cache != current.cache || gathered.receiver != current.receiver ||
        gathered.disabled || current.disabled || current.at < gathered.at || current.at - gathered.at > 16 ||
        gathered.count != current.count || current.count > 100)
        return false;
    const auto& first = gathered.policy;
    const auto& live = current.policy;
    if (first.session != live.session || first.controller != live.controller ||
        first.owner_generation != live.owner_generation || first.step != live.step ||
        !published_approach(first.state, gathered.family) || !published_approach(live.state, current.family) ||
        gathered.state != current.state || gathered.family != current.family)
        return false;
    // The native chooser checks new grind contact in these approach states.
    // No policy is applied while attached, switching, exiting or on foot.
    if (!approaching(current.state, current.family) || gathered.actor != current.actor ||
        gathered.actor_table != current.actor_table || attached_or_unknown(current))
        return false;
    return true;
}
inline bool matched_approach(const Observation& gathered, const Observation& current) noexcept {
    return current.count && same_approach(gathered, current);
}
// The board can be far outside the contact gather while the native
// landing projection already sees the edge. Never manufacture contact.
inline bool same_launch_input(const Observation& previous, const Observation& current) noexcept {
    const auto& first = previous.policy;
    const auto& poll = current.policy;
    return first.unassisted_launch && poll.unassisted_launch && first.unassisted_epoch &&
        first.unassisted_epoch == poll.unassisted_epoch && first.at && first.at <= previous.at &&
        first.at <= poll.at && poll.at <= current.at && first.state == poll.state &&
        first.decision == RailEntryDecision::deny && poll.decision == RailEntryDecision::deny &&
        !first.sequence && !poll.sequence;
}
inline bool unaided_takeoff(const Observation& gather, const Observation& live) noexcept {
    const auto& poll = live.policy;
    return !live.count && live.state == 103 && poll.state == 103 && same_approach(gather, live) &&
        same_launch_input(gather, live);
}
inline bool withhold(const Observation& gathered, const Observation& current) noexcept {
    if (!matched_approach(gathered, current)) return false;
    const auto& live = current.policy;
    // Allow a fresh press between the gather and its consumer. A stale poll
    // for the same configured owner cannot grant a new catch.
    return live.decision != RailEntryDecision::allow || !live.sequence || !live.at;
}

// The fingerprinted zero-count path reads exactly these fields. No native
// object, edge list, alignment or target is overwritten, even temporarily.
// Both views live for one synchronous call and are never cached.
struct alignas(16) EmptyList {
    std::uintptr_t context{}, reserved{};
    std::uint32_t count{};
    std::uint32_t padding[3]{};
};
struct alignas(16) EmptyReceiver {
    std::uintptr_t context{}, reserved{};
    const EmptyList* cache{};
    std::uintptr_t padding{};
};
static_assert(alignof(EmptyList) == 16 && sizeof(EmptyList) == 32);
static_assert(alignof(EmptyReceiver) == 16 && sizeof(EmptyReceiver) == 32);
static_assert(offsetof(EmptyList, count) == contract::edge_data);
static_assert(offsetof(EmptyReceiver, cache) == contract::receiver_cache);
template<class Original>
std::uintptr_t invoke(Original original, std::uintptr_t receiver, std::uintptr_t output,
                      std::uint8_t mode, std::uintptr_t context, bool empty) {
    if (!empty)
        return original(receiver, output, mode);
    const EmptyList list{context};
    const EmptyReceiver view{context, 0, &list};
    return original(reinterpret_cast<std::uintptr_t>(&view), output, mode);
}
}
