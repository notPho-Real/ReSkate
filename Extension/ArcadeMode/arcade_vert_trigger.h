#pragma once
#include "arcade_vert_air.h"
#include "arcade_trigger_input.h"
namespace dingosdk::arcade_mode {
inline TriggerDecision qualify_vert_trigger(const VertAirController& controller,const TriggerPress& input,
        const InputNativeContext& current,std::uint64_t now) noexcept {
    if(!input || input.channel()>1 || input.press.token.source!=InputSource::triggers ||
       input.press.token.edge!=InputEdge::press || !input.native.fresh(input.press.at) || !current.fresh(now) ||
       (input.context!=InputContext::air && input.context!=InputContext::ground) ||
       (input.owner!=TriggerOwner::none && input.owner!=TriggerOwner::landing_revert && input.owner!=TriggerOwner::transfer))return {};
    const auto& frame=controller.observation().native;
    if(!frame.valid || current.generations.owner!=frame.owner_generation ||
       input.native.generations.owner!=frame.owner_generation || now<input.press.at ||
       current.physics_step<input.native.physics_step || current.sampled_at<input.native.sampled_at)return {};
    const auto& landing=controller.landing();
    const auto& takeoff=landing.takeoff();
    if(input.owner!=TriggerOwner::transfer) {
        const auto deadline=landing.deadline(input.native,input.press.at,frame,now);
        if(deadline && current.airborne_episode==frame.airborne_episode &&
           current.air_departure==frame.air_departure && current.airborne==frame.airborne)
            return {TriggerOwner::landing_revert,deadline,landing.ready(frame,now) &&
                !current.airborne && current.flip.state==100 && current.flip.mode<=1};
        // The native producer can publish ground before the physical bridge
        // observes its wheel contacts. Retain that edge across this short gap;
        // it still cannot execute until the independent contact arrives.
        if(landing.contact_publication_pending(current,now) && input.press.at>=takeoff.sampled_at &&
           now-input.press.at<=VertLandingWindow::before_ms &&
           input.native.airborne_episode==takeoff.airborne_episode &&
           input.native.air_departure==takeoff.air_departure+(input.native.airborne?0u:1u))
            return {TriggerOwner::landing_revert,input.press.at+VertLandingWindow::before_ms+VertLandingWindow::after_ms,false};
        // A claimed ground edge already proved this flight's first contact
        // publication. The next original ground step can precede the physical
        // bridge and exceed its two-step AIR reservation. Retain only that
        // immutable edge, anchored to its original ground timestamp; neither
        // polling nor further wheel-mask changes renew the100ms handoff.
        // This grants no actuation: independent curved support above must
        // still establish the normal landing deadline and execution readiness.
        const auto& origin=input.native;
        if(input.owner==TriggerOwner::landing_revert && !landing.contact().valid && takeoff.valid &&
           !origin.airborne && !current.airborne && !origin.rail_family && !current.rail_family &&
           origin.contacts_known && current.contacts_known &&
           vert_riding_contact_mask(origin.flip.state,origin.contacts) &&
           vert_riding_contact_mask(current.flip.state,current.contacts) &&
           current.flip.state==origin.flip.state && current.flip.mode==origin.flip.mode && current.flip.mode<=1 &&
           origin.flip.valid && current.flip.valid && origin.flip.id==-1 && current.flip.id==-1 &&
           origin.flip.object && origin.flip.object==frame.selection_object && current.flip.object==origin.flip.object &&
           current.flip.stance==origin.flip.stance && current.flip.mode_generation==origin.flip.mode_generation &&
           current.generations.action==origin.generations.action &&
           current.generations.contact>=origin.generations.contact &&
           current.generations.contact-origin.generations.contact<=current.physics_step-origin.physics_step &&
           origin.airborne_episode==takeoff.airborne_episode && origin.air_departure==takeoff.air_departure+1 &&
           current.airborne_episode==origin.airborne_episode && current.air_departure==origin.air_departure &&
           now>=origin.sampled_at && now-origin.sampled_at<=100 && now<=input.deadline &&
           std::isfinite(frame.physics_seconds) && frame.physics_seconds>=.001f && frame.physics_seconds<=.1f &&
           static_cast<double>(current.physics_step-origin.physics_step)*frame.physics_seconds<=.100001)
            return {TriggerOwner::landing_revert,std::min(input.deadline,origin.sampled_at+100),false};
    }
    if(input.owner==TriggerOwner::landing_revert)return {};
    if(input.context!=InputContext::air || !input.native.airborne || !current.airborne ||
       !controller.eligible(frame,now) || current.air_episode()!=input.native.air_episode() ||
       current.air_episode()!=InputNativeContext::from_frame(frame).air_episode() ||
       input.native.physics_step<takeoff.physics_step || input.press.at<takeoff.sampled_at ||
       now-input.press.at>150)return {};
    return {TriggerOwner::transfer,input.press.at+150,true};
}
}
