#pragma once
#include "arcade_stance_profile.h"

namespace dingosdk::arcade_mode {
// Join cached original physics to its independently captured local graph
// profile. No read, input request or action-success observation happens here.
inline StancePushRoutingObservation observe_stance_push_routing(
        const StanceTransactionFrame& frame,const StancePoseProfile& profile,
        const StanceTransactionOwner& source_owner,std::uint64_t source_step,
        std::uint64_t source_at,std::uint64_t now) noexcept {
    const auto& native=frame.native;
    if(!source_owner.valid() || source_owner!=frame.owner || !profile.valid() ||
       profile.view!=source_owner.animation || !source_step || source_step>native.physics_step ||
       source_at>native.sampled_at || (source_step==native.physics_step && source_at!=native.sampled_at) ||
       now<source_at || now-source_at>InputTiming::native_sample_lease_ms ||
       !native.required || !native.fresh(now) || native.generations.owner!=source_owner.generation ||
       !native.flip.valid || native.flip.state!=100 || native.flip.mode>1 || native.airborne || native.rail_family ||
       frame.competing_action || !frame.actions || frame.actions->classification_held() ||
       !frame.actions->provider || !frame.actions->model || !frame.actions->config ||
       frame.actions->view!=profile.view || !frame.physical.valid() ||
       frame.physical.physics_step!=native.physics_step || frame.physical.leading()!=profile.source.leading() ||
       !frame.publication || !frame.publication->packet ||
       !frame.publication->matches(profile.source_mirrored,profile.board_backwards,
           profile.source.preferred==PreferredRidingStance::goofy,false) ||
       !frame.push_frame)return {};
    const auto& travel=frame.physical.travel_velocity;
    const auto& push=*frame.push_frame;
    const auto axis2=StancePhysicalObservation::length_squared(push.push_axis);
    if(!StancePhysicalObservation::finite(push.push_axis) || axis2<=.5 || axis2>=1.5 ||
       StancePhysicalObservation::length_squared(travel)<.25)return {};
    const StanceVector opposite{-travel[0],-travel[1],-travel[2]};
    const auto direction=push.follows(travel)?StancePushDirection::forward:
        push.follows(opposite)?StancePushDirection::opposed:StancePushDirection::sideways;
    return {direction,source_owner,profile.source,native.physics_step,native.sampled_at,source_step,source_at,
        frame.actions->provider,frame.actions->model,frame.actions->config,frame.actions->view,
        profile.source_mirrored,profile.board_backwards,*frame.publication,push};
}
}
