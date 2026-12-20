#pragma once
#include "landing_redirect.h"

// Neutral, authenticated takeoff only. One dissipative correction before
// the last metre of approach. No drive through the receiver is generated.
namespace dingosdk::control_program::landing_lane {
namespace rd=landing_redirect;
using rd::Vec;
inline bool neutral(const Capture& input,std::uint64_t now) noexcept {
    return input.known && now>=input.at && now-input.at<input::PadOutputs::lifetime_ms &&
        std::abs(int(input.pad.left_x))<=4096 && std::abs(int(input.pad.right_x))<=4096 &&
        !input.pad.buttons && !input.pad.left_trigger;
}
inline bool clear(const PhysicsStep& row,const skater_control::Frame& start) noexcept {
    const auto& f=row.frame;
    return f.valid && start.valid && f.owner.valid() && f.owner==start.owner && f.owner_generation &&
        f.owner_generation==start.owner_generation && f.airborne_episode && f.airborne_episode==start.airborne_episode &&
        f.air_departure==start.air_departure && f.airborne && f.state==201 && !f.contacts && !f.rail_family &&
        f.flip_known && f.flip_id==-1 && !row.air_grab && !row.contacts.count && !row.publication.support.count &&
        row.motion.known && row.motion.root_known && landing_pitch::known(row.motion.root_position) &&
        landing_pitch::known(row.motion.board_position) && landing_pitch::known(row.motion.velocity) &&
        row.at==f.sampled_at && neutral(row.input,row.at);
}
// Return the signed lateral impulse for two consecutive original steps.
// Require agreement between wheel velocity and independent deck displacement.
inline float trim(const AirMotionRequest& r,const AirMotionReceipt& launch,
                  const PhysicsStep& a,const PhysicsStep& b) noexcept {
    const auto axis=rd::direction(r.face);
    if(!axis || !r.face.lip || r.face.stall || r.control!=17 || !r.redirect_clear ||
       launch.state!=AirMotionReceipt::State::submitted || !r.sequence || r.sequence!=launch.sequence ||
       !(std::abs(rd::lateral(r.velocity,*axis))<.04f && std::abs(rd::lateral(launch.velocity,*axis))<.15f) ||
       !clear(a,launch.frame) || !clear(b,launch.frame) || a.frame.physics_step<=launch.frame.physics_step ||
       b.frame.physics_step<=a.frame.physics_step || b.frame.physics_step-a.frame.physics_step!=1 ||
       a.at<launch.at || b.at<a.at || b.at-a.at>70 || b.at-launch.at>350 ||
       !(b.seconds>=.005f && b.seconds<=.04f && std::abs(a.seconds-b.seconds)<.00001f))return 0;
    const auto& m=b.motion;
    const auto d=rd::subtract(m.root_position,r.face.point);
    const auto old=rd::lateral(a.motion.velocity,*axis),current=rd::lateral(m.velocity,*axis);
    const auto drift=rd::lateral(rd::subtract(m.board_position,a.motion.board_position),*axis)/b.seconds;
    const auto side=rd::lateral(d,*axis);
    const auto offset=rd::lateral(rd::subtract(m.board_position,r.face.point),*axis);
    if(!(d[1]>1.5f && d[1]<4 && rd::along(d,*axis)<-1 && rd::along(d,*axis)>-5 &&
         std::abs(side)<.20f && std::abs(offset)<.20f && std::abs(current)>.50f &&
         std::abs(current)<1.75f && std::abs(old-current)<.50f && std::abs(drift-current)<.40f &&
         std::abs(old)>.50f && std::abs(drift)>.50f && offset*current>0 &&
         rd::along(m.velocity,*axis)>1.5f && rd::along(m.velocity,*axis)<5 &&
         std::abs(m.velocity[1])<6 && std::abs(side+.35f*current)>.25f))return 0;
    const float amount=std::min({.90f,std::abs(current)*.9f,std::abs(old)*.9f,std::abs(drift)*.9f});
    return -std::copysign(amount,current);
}
inline bool stage(const AirMotionExecution& e,const Vec& p,const Vec& center,
            std::array<Vec,32>& v,std::size_t count,std::size_t board,float amount) noexcept {
    const auto axis=rd::direction(e.request.face);
    const auto& f=e.frame;
    if(!axis || !e.redirect || e.redirect_brake || e.redirect_spent!=0 || !e.request.redirect_clear ||
       e.request.control!=17 || !e.request.face.lip || e.request.face.stall || !(std::abs(amount)>.1f && std::abs(amount)<=.90f) ||
       !f.valid || !f.airborne || f.state!=201 || f.contacts || f.rail_family || !f.flip_known || f.flip_id!=-1 ||
       f.physics_step!=e.source.step || !f.physics_step || count>v.size() || board>=count || board<4 ||
       !landing_pitch::known(center))return false;
    for(std::size_t k=0;k<3;++k)
        if(!(std::abs(v[0][k]-e.source.velocity[k])<.002f && std::abs(p[k]-e.source.position[k])<.002f))return false;
    const auto d=rd::subtract(p,e.request.face.point);
    if(!(d[1]>1.5f && d[1]<4 && rd::along(d,*axis)<-1 && rd::along(d,*axis)>-5 &&
         std::abs(rd::lateral(d,*axis))<.20f &&
         std::abs(rd::lateral(rd::subtract(center,e.request.face.point),*axis))<.20f))return false;
    auto next=v;
    for(std::size_t i=0;i<count;++i){
        const auto side=rd::lateral(v[i],*axis);
        if((i<4 || i==board) && !(side*amount<0 && std::abs(side)>std::abs(amount) &&
            std::abs(side-rd::lateral(v[0],*axis))<.25f))return false;
        next[i][0]-=amount*(*axis)[2];
        next[i][2]+=amount*(*axis)[0];
        for(float c:next[i])if(!(std::abs(c)<1000))return false;
    }
    v=next;
    return true;
}
}
