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
// An original physics observer can join the same contact receipt while the
// input program is OFF. This carries its actual clock; it creates no input frame.
struct StanceContactPhysicsSource {
    NoBailSkater owner{};
    std::uint64_t step{},sampled_at{};
    std::uint32_t state{},thread{};
    float seconds{};
};
inline std::optional<StanceBoardContactObservation> observe_stance_board_contact(
        const native_contacts::Snapshot& snapshot,const StanceContactPhysicsSource& source) noexcept {
    const auto& owner=source.owner;
    if(!owner.base || !owner.entity || !owner.core || !owner.context || !owner.rig ||
       !source.step || source.state!=100 || !source.thread ||
       !snapshot.valid || !snapshot.after_valid || snapshot.owner!=owner ||
       snapshot.source!=native_contacts::Source::board || !snapshot.serial || !snapshot.source_serial ||
       snapshot.physics_thread!=source.thread ||
       snapshot.state!=source.state || snapshot.state_after!=snapshot.state ||
       snapshot.sampled_at>source.sampled_at ||
       source.sampled_at-snapshot.sampled_at>InputTiming::native_sample_lease_ms ||
       !std::isfinite(source.seconds) || source.seconds<.001f || source.seconds>.1f || snapshot.seconds!=source.seconds ||
       !snapshot.count || snapshot.count>snapshot.contacts.size())return std::nullopt;
    StanceBoardContactObservation result;result.owner=owner;
    result.contact_serial=snapshot.serial;result.source_serial=snapshot.source_serial;
    result.sampled_at=snapshot.sampled_at;result.observed_step=source.step;
    result.physics_thread=source.thread;result.seconds=source.seconds;result.native_count=snapshot.count;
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
inline std::optional<StanceBoardContactObservation> observe_stance_board_contact(
        const native_contacts::Snapshot& snapshot,const NoBailSkater& owner,
        const InputNativeContext& native,float seconds,std::uint32_t physics_thread) noexcept {
    if(!native.required || !native.fresh(native.sampled_at) || !native.flip.valid ||
       !native.flip.object || native.flip.mode>1 || native.airborne || native.rail_family)return std::nullopt;
    return observe_stance_board_contact(snapshot,{owner,native.physics_step,native.sampled_at,
                                                  native.flip.state,physics_thread,seconds});
}

}
