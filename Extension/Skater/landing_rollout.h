#pragma once
#include "control_program.h"
#include <algorithm>
#include <cmath>

namespace dingosdk::control_program::landing_rollout {
using Vector=std::array<float,3>;
inline float along(const Vector& v,const Vector& axis) noexcept {
    return v[0]*axis[0]+v[2]*axis[2];
}
inline float horizontal(const Vector& v) noexcept {return std::hypot(v[0],v[2]);}
inline bool aligned(const Vector& v,const Vector& axis,float cosine) noexcept {
    return horizontal(v)>.05f && along(v,axis)>=cosine*horizontal(v);
}
inline bool unit(const Vector& v) noexcept {
    return std::abs(along(v,v)+v[1]*v[1]-1)<.02f;
}
// Credit neither a label nor a board tilted over flat ground. Require a
// same-step wheel publication on a static face pointing down the chosen slope.
inline bool slope(const PhysicsStep& row,const Vector& axis) noexcept {
    const auto& c=row.contacts;
    if(!c.known || !c.publication || c.state!=row.frame.state || c.state_after!=c.state ||
       c.count>c.contacts.size() || c.sampled_at>row.at || row.at-c.sampled_at>100 ||
       !(std::abs(c.seconds-row.seconds)<1e-6f))return false;
    for(std::size_t i=0;i<c.count;++i) {
        const auto& hit=c.contacts[i];
        const auto& up=hit.normal;
        if(!hit.identity_valid || !hit.static_body || !hit.categories_known || !hit.world_group ||
           !hit.shape_group || hit.bone>=4 || hit.kind==4 || hit.kind==5 || hit.kind==8 || hit.kind==11 ||
           !unit(up) || up[1]<.10f || up[1]>.995f || !aligned(up,axis,.94f))continue;
        const auto& p=row.motion.root_position;
        if(std::hypot(hit.point[0]-p[0],hit.point[1]-p[1],hit.point[2]-p[2])<1.2f)return true;
    }
    return false;
}
inline bool riding(const skater_control::Frame& frame) noexcept {
    return frame.valid && !frame.airborne && !frame.rail_family && frame.state==100 && frame.mode==1 &&
        !(frame.stance_and_push&0x40u) && (frame.contacts==0xc000 || frame.contacts==0x4000 || frame.contacts==0x8000);
}
inline bool same(const skater_control::Frame& a,const skater_control::Frame& b) noexcept {
    return a.owner==b.owner && a.owner_generation==b.owner_generation && a.airborne_episode==b.airborne_episode;
}
// Walk backward from the exact touchdown to the original submitted AIR
// frame and a sustained approach. A missing interval cannot be bridged.
template<class Rows>
std::optional<Rollout> plan(const Rows& rows,const skater_control::Frame& submitted,
        std::uint64_t landing,const Vector& normal,std::uint64_t now,bool require_slope=true) noexcept {
    if(!unit(normal) || normal[1]<.05f || normal[1]>.98f || !submitted.valid ||
       !submitted.airborne || !submitted.airborne_episode || !submitted.owner.valid() ||
       !submitted.owner_generation || landing<=submitted.physics_step || rows.empty())return {};
    const float length=horizontal(normal);
    const Vector axis{normal[0]/length,0,normal[2]/length};
    bool touched=false,witness=false,descent=false,source=false;
    float touchdown_height=0;unsigned intermediate=0;
    std::uint64_t preceding_step=0,stamp=0,takeoff=0;
    float previous_speed=0;
    Vector next_position{};
    for(std::size_t i=rows.size();i>0;--i) {
        const auto& row=rows[i-1];
        const auto& f=row.frame;
        const auto& m=row.motion;
        const auto& v=m.velocity;
        if(!f.valid || f.owner!=submitted.owner || f.owner_generation!=submitted.owner_generation ||
           !f.physics_step || row.at!=f.sampled_at || row.at>now ||
           !m.known || !m.root_known || !unit(m.board_up) || !std::isfinite(v[1]) ||
           !(horizontal(v)<40) || !(row.seconds>=.005f && row.seconds<=.04f) ||
           (preceding_step && (preceding_step<=f.physics_step || preceding_step-f.physics_step!=1 ||
                         stamp<row.at || stamp-row.at>100)))return {};
        if(preceding_step && !(std::hypot(next_position[0]-m.root_position[0],
            next_position[1]-m.root_position[1],next_position[2]-m.root_position[2])<1.5f))return {};
        next_position=m.root_position;
        preceding_step=f.physics_step;stamp=row.at;
        if(f.physics_step>=landing) {
            if(!riding(f) || !same(f,submitted) || f.air_departure<=submitted.air_departure ||
               f.air_departure-submitted.air_departure!=1 || now-row.at>200 || !aligned(v,axis,.90f))return {};
            touched=f.physics_step==landing;
            if(touched)touchdown_height=m.root_position[1];
            if(slope(row,axis))witness=true;
            continue;
        }
        if(!touched || (require_slope && !witness))return {};
        if(f.airborne) {
            if(f.rail_family)return {};
            if(!same(f,submitted) || f.air_departure!=submitted.air_departure ||
               (f.state!=200 && f.state!=201) || f.contacts || now-row.at>3000)return {};
            if(f.physics_step==submitted.physics_step)source=f==submitted;
            if(!source && v[1]<-1 && along(v,axis)>.5f)descent=true;
            takeoff=row.at;
            continue;
        }
        if(!takeoff || !source || !descent || takeoff-row.at>1400 ||
           f.air_departure!=submitted.air_departure ||
           f.airborne_episode>=submitted.airborne_episode ||
           submitted.airborne_episode-f.airborne_episode!=1)return {};
        // A stationary launch off coping has no approach. Require an
        // immediately preceding supported stall and a real vertical drop.
        // Only a fraction of the gravitational speed budget is recoverable.
        if(f.state==701 && previous_speed==0 && intermediate<2) {++intermediate;continue;}
        if(f.rail_family && f.state>=400 && f.state<=405 && takeoff-row.at<=180 &&
           horizontal(v)<1.2f && std::abs(v[1])<.6f && normal[1]<.85f) {
            const float drop=m.root_position[1]-touchdown_height;
            if(!(drop>=1.75f && drop<=8.f) || previous_speed>0)return {};
            if(previous_speed<0)return Rollout{axis,std::min(7.f,.8f*std::sqrt(19.62f*drop))};
            previous_speed=-1;
            continue;
        }
        if(intermediate || previous_speed<0 || f.rail_family || (f.state!=100 && f.state!=103))return {};
        // The last flat, two-truck approach is the energy budget. Exclude
        // one-frame spikes and the vertical climb immediately before takeoff.
        const float speed=along(v,axis);
        if(f.state==100 && f.contacts==0xc000 && std::abs(v[1])<1.5f &&
           speed>=2.5f && aligned(v,axis,.80f) && m.board_up[1]>.95f) {
            if(previous_speed>0 && std::abs(speed-previous_speed)<.8f) {
                const float approach=std::min(speed,previous_speed);
                return Rollout{axis,std::min(11.5f,approach+std::min(.65f,.07f*approach))};
            }
            previous_speed=speed;
        } else previous_speed=0;
    }
    return {};
}
// Add only the missing downhill component. Lateral and vertical motion,
// spins and relative body velocities stay under the original simulation.
inline std::optional<Vector> delta(const Rollout& plan,const Vector& velocity) noexcept {
    const auto& axis=plan.axis;
    const float speed=along(velocity,axis);
    if(!unit(axis) || axis[1]!=0 || !(plan.target>0 && plan.target<=11.5f) ||
       !(std::abs(velocity[1])<=.55f) || !aligned(velocity,axis,.94f) ||
       !(speed>=2 && speed+.05f<plan.target))return {};
    const float add=std::min({plan.target-speed,5.f,.9f*speed});
    return Vector{axis[0]*add,0,axis[2]*add};
}
// Stage every body before publishing any. A changed root velocity means
// another writer, a collision or stale state has already taken precedence.
inline bool stage(const AirMotionExecution& execution,const Vector& position,
        std::array<Vector,32>& velocities,std::size_t count) noexcept {
    if(!count || count>velocities.size() || !riding(execution.frame) || execution.frame.contacts!=0xc000 ||
       execution.source.step!=execution.frame.physics_step)return false;
    for(std::size_t k=0;k<3;++k)
        if(!(std::abs(velocities[0][k]-execution.source.velocity[k])<.20f) ||
           !(std::abs(position[k]-execution.source.position[k])<.18f))return false;
    const auto change=delta(execution.rollout,velocities[0]);
    if(!change)return false;
    for(std::size_t i=0;i<count;++i) {
        velocities[i][0]+=(*change)[0];
        velocities[i][2]+=(*change)[2];
        for(float v:velocities[i])if(!(std::abs(v)<1000))return false;
    }
    return true;
}
}
