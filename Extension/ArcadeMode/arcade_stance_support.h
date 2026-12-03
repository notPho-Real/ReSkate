#pragma once
#include "arcade_stance_contacts.h"
#include "Engine/Game/Skater/native_riding_pose.h"

namespace dingosdk::arcade_mode {
// Coherent riding support combines a current board-surface contact with the
// authenticated native hips/foot/toe body and joint ownership. It does not assert sole
// collision or measured force. The transaction separately checks physical
// ankle lead, board-relative height, board orientation and world travel.
inline bool stance_riding_support(const NoBailSkater& owner,const InputNativeContext& native,
        const NativeRidingPose& pose,const std::optional<StanceBoardContactObservation>& contact,
        std::uint64_t now) noexcept {
    if(!native.required || !native.fresh(now) || !native.flip.valid || !native.flip.object ||
       native.flip.state!=100 || native.flip.mode>1 || native.airborne || native.rail_family ||
       !pose.board_physics || !pose.rig_physics || !pose.drives || pose.drives->core!=owner.core ||
       !contact || contact->owner!=owner || contact->observed_step!=native.physics_step ||
       !contact->surface_count || contact->sampled_at>native.sampled_at ||
       now<contact->sampled_at || now-contact->sampled_at>100)return false;
    const auto& drives=*pose.drives;
    if(!drives.world || drives.anchor.world!=drives.world)return false;
    // S30 observes all five anchor joints disabled in ordinary supported riding,
    // before admission as well as after native handback. Their enablement is
    // retained evidence, not a board-support switch. The reader still proves
    // allocation, generations, endpoints and the current local body owner.
    for(const auto& joint:drives.joints)
        if(joint.handle.world!=drives.world || joint.driven.world!=drives.world)return false;
    // The existing native contact reader supplies the actual normal. A side
    // collision cannot qualify as board support merely because state is riding.
    double dot{},up2{},normal2{};
    for(unsigned i=0;i<3;++i) {
        const double up=pose.board_reference[4+i],normal=contact->contact.normal[i];
        if(!std::isfinite(up) || !std::isfinite(normal))return false;
        dot+=up*normal;up2+=up*up;normal2+=normal*normal;
    }
    return up2>.5 && up2<1.5 && normal2>.5 && normal2<1.5 &&
        dot>.99*std::sqrt(up2*normal2);
}
}
