#pragma once
#include "arcade_input_policy.h"
#include "Extension/Skater/native_contacts.h"
#include <cmath>
#include <optional>

namespace dingosdk::arcade_mode {
// Native board-surface evidence observed during an original local physics callback.
// Its native contact clock remains distinct from the input physics clock.
// This neither proves foot-to-deck support nor grants stance authority.
struct StanceBoardContactObservation {
    native_contacts::Contact contact{};
    NoBailSkater owner{};
    std::uint64_t contact_serial{},source_serial{},sampled_at{},observed_step{};
    std::uint32_t physics_thread{};
    float seconds{};
    std::size_t native_count{},surface_count{};
    bool operator==(const StanceBoardContactObservation&) const=default;
};
inline std::optional<StanceBoardContactObservation> observe_stance_board_contact(
        const native_contacts::Snapshot& snapshot,const NoBailSkater& owner,
        const InputNativeContext& native,float seconds,std::uint32_t physics_thread) noexcept {
    if(!native.required || !native.fresh(native.sampled_at) || !native.flip.valid ||
       !native.flip.object || native.flip.state!=100 || native.flip.mode>1 || native.airborne || native.rail_family ||
       !snapshot.valid || !snapshot.after_valid || snapshot.owner!=owner ||
       snapshot.source!=native_contacts::Source::board || !snapshot.serial || !snapshot.source_serial ||
       !physics_thread || snapshot.physics_thread!=physics_thread ||
       snapshot.state!=native.flip.state || snapshot.state_after!=snapshot.state ||
       snapshot.sampled_at>native.sampled_at ||
       native.sampled_at-snapshot.sampled_at>InputTiming::native_sample_lease_ms ||
       !std::isfinite(seconds) || seconds<.001f || seconds>.1f || snapshot.seconds!=seconds ||
       !snapshot.count || snapshot.count>snapshot.contacts.size())return std::nullopt;
    StanceBoardContactObservation result;result.owner=owner;
    result.contact_serial=snapshot.serial;result.source_serial=snapshot.source_serial;
    result.sampled_at=snapshot.sampled_at;result.observed_step=native.physics_step;
    result.physics_thread=physics_thread;result.seconds=seconds;result.native_count=snapshot.count;
    for(std::size_t i=0;i<snapshot.count;++i) {
        const auto& contact=snapshot.contacts[i];
        // Match the existing riding-surface exclusions. A static wheel contact
        // is still not evidence that either physical foot is supported.
        if(contact.bone>=4 || !contact.identity_valid || !contact.static_body || !contact.categories_known ||
           contact.kind==4 || contact.kind==5 || contact.kind==8 || contact.kind==11)continue;
        if(!result.surface_count)result.contact=contact;
        ++result.surface_count;
    }
    return result.surface_count?std::optional{result}:std::nullopt;
}
}
