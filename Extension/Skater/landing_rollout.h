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
inline bool lip(const Vector& normal) noexcept {return normal[1]<=.12f;}
// Either stance is valid, but a board sliding sideways down the face
// can have the same board-up vector as one rolling along its length.
inline bool down_face(const Vector& forward,const Vector& normal) noexcept {
    return unit(forward) && std::abs(forward[1])>.96f &&
        std::abs(forward[0]*normal[2]-forward[2]*normal[0])<.09f;
}
// A near-vertical catch has to ride the arc before it reaches flat.
// Admission remains within 200 ms of touchdown for both paths.
inline std::uint64_t duration(const Vector& normal) noexcept {return lip(normal)?850:200;}
inline const skater_control::ContactFact* wheel(const PhysicsStep& row,const Vector& axis,
        bool steep,bool first,std::uint64_t surface) noexcept {
    const auto& c=row.contacts;
    if(!c.known || !c.publication || c.state!=row.frame.state || c.state_after!=c.state ||
       c.count>c.contacts.size() || c.sampled_at>row.at || row.at-c.sampled_at>100 ||
       !(std::abs(c.seconds-row.seconds)<1e-6f))return nullptr;
    for(std::size_t i=0;i<c.count;++i) {
        const auto& hit=c.contacts[i];
        const auto& up=hit.normal;
        if(!hit.identity_valid || !hit.static_body || !hit.categories_known || !hit.world_group ||
           !hit.shape_group || hit.bone>=4 || hit.kind==4 || hit.kind==5 || hit.kind==8 || hit.kind==11 ||
           !unit(up))continue;
        if(steep) {
            if(!hit.owner_known || !hit.surface_revision || (surface && hit.surface_revision!=surface) ||
               up[1]<-.00001f || (first && up[1]>.12f) || (up[1]<.98f && !aligned(up,axis,.94f)))continue;
        } else if(up[1]<.10f || up[1]>.995f || !aligned(up,axis,.94f))continue;
        const auto& p=row.motion.root_position;
        if(std::hypot(hit.point[0]-p[0],hit.point[1]-p[1],hit.point[2]-p[2])<1.2f)return &hit;
    }
    return nullptr;
}
// At the tangent the horizontal vector approaches zero and even tiny
// residual motion can point across the wall or back toward the surface.
// Limit both components independently while descending the vertical part.
inline bool dropping(const Vector& v,const Vector& axis) noexcept {
    const float forward=along(v,axis);
    return v[1]<-1 && forward>=-.65f && forward<=.65f &&
        std::abs(v[0]*axis[2]-v[2]*axis[0])<.25f;
}
inline bool riding(const skater_control::Frame& frame) noexcept {
    return frame.valid && !frame.airborne && !frame.rail_family && frame.state==100 && frame.mode==1 &&
        !(frame.stance_and_push&0x40u) && (frame.contacts==0xc000 || frame.contacts==0x4000 || frame.contacts==0x8000);
}
inline bool same(const skater_control::Frame& a,const skater_control::Frame& b) noexcept {
    return a.owner==b.owner && a.owner_generation==b.owner_generation && a.airborne_episode==b.airborne_episode;
}
// A short impulse can be published before the rail state becomes AIR.
// Walk back through that impulse only for an initialized rail flip. The
// preceding quiet samples, never the rising wheel, supply the drop height.
template<class Rows>
std::optional<float> stall_release(const Rows& rows,std::size_t first_air,const Vector& axis) noexcept {
    if(first_air<3 || first_air>=rows.size())return {};
    const auto& air=rows[first_air].frame;
    const auto& launch=rows[first_air-1];
    if(!air.airborne || air.state!=200 || !air.valid || !air.airborne_episode ||
       !air.owner.valid() || !air.owner_generation || launch.frame.state<400 || launch.frame.state>405 ||
       !(launch.motion.velocity[1]>1.f && launch.motion.velocity[1]<=8.f))return {};
    unsigned quiet=0;bool compressed=false;
    for(std::size_t i=first_air;i && first_air-i<5;--i) {
        const auto& row=rows[i-1];const auto& f=row.frame;
        const auto& m=row.motion;const auto& v=m.velocity;
        const auto& a=launch.motion.root_position;const auto& b=m.root_position;
        if(!f.valid || !f.rail_family || f.airborne || f.state!=launch.frame.state ||
           f.owner!=air.owner || f.owner_generation!=air.owner_generation ||
           f.air_departure!=air.air_departure || f.airborne_episode!=air.airborne_episode-1 ||
           !f.physics_step || rows[i].frame.physics_step-f.physics_step!=1 ||
           row.at!=f.sampled_at || row.at>rows[i].at || rows[i].at-row.at>100 ||
           air.sampled_at-row.at>180 || !m.known || !m.root_known || !unit(m.board_up) ||
           !(row.seconds>=.005f && row.seconds<=.04f) ||
           !(std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])<=.35f))return {};
        if(!quiet && !compressed && first_air-i<=2 && f.mode==0) {
            if(first_air-i<2 && f.contacts==0 && horizontal(v)<=1.5f && v[1]>0 &&
               (i==first_air || v[1]<launch.motion.velocity[1]))continue;
            // Nose compression: one rearward pressure step under the front truck.
            if(i<first_air && f.state==404 && f.contacts==0x4000 && horizontal(v)<=1.25f &&
               v[1]>=-.25f && v[1]<=0 && along(v,axis)<-.7f &&
               std::abs(v[0]*axis[2]-v[2]*axis[0])<.3f) {
                compressed=true;
                continue;
            }
        }
        if(!(horizontal(v)<=.5f && std::abs(v[1])<=.5f))return {};
        if(++quiet==2)return b[1];
    }
    return {};
}
// Authorize early pitch only on a demonstrated stationary release, its
// own actor receipt and a near-vertical, already descending source sample.
template<class Rows>
bool stall_pitch(const Rows& rows,const skater_control::Frame& source,const landing_pitch::Face& face) noexcept {
    if(face.lip?!(face.normal[1]>=-.01f && face.normal[1]<.12f):
       !(face.normal[1]>.35f && face.normal[1]<=.86f))return false;
    const float h=horizontal(face.normal);
    if(!(h>.5f))return false;
    const Vector axis{face.normal[0]/h,0,face.normal[2]/h};
    bool flip=false,seen=false;
    for(std::size_t j=rows.size();j>0;--j) {
        const auto& row=rows[j-1];const auto& f=row.frame;
        if(f.physics_step>source.physics_step)continue;
        if(!f.valid || !same(f,source) || !f.airborne || f.rail_family ||
           f.air_departure!=source.air_departure || f.contacts || f.sampled_at!=row.at ||
           row.at>source.sampled_at || source.sampled_at-row.at>900)return false;
        if(f.physics_step==source.physics_step) {
            seen=true;
            if(f!=source || !row.motion.known || !row.motion.root_known ||
               !(horizontal(row.motion.velocity)<=.45f && row.motion.velocity[1]<=-1.5f))return false;
        } else if(!seen || j==rows.size() || rows[j].frame.physics_step-f.physics_step!=1 ||
           rows[j].at<row.at || rows[j].at-row.at>100)return false;
        if(f.state==200) {
            if(j>1 && rows[j-2].frame.state==200)continue;
            return flip && stall_release(rows,j-1,axis).has_value();
        }
        if(f.state!=201)return false;
        flip=flip || row.rail_flip>=0;
    }
    return false;
}
// Walk backward from the exact touchdown to the original submitted AIR
// frame and a sustained approach. A missing interval cannot be bridged.
template<class Rows>
std::optional<Rollout> plan(const Rows& rows,const skater_control::Frame& submitted,
        std::uint64_t landing,const Vector& normal,std::uint64_t now,bool require_slope=true) noexcept {
    if(!unit(normal) || normal[1]<-.00001f || normal[1]>.98f || !submitted.valid ||
       !submitted.airborne || !submitted.airborne_episode || !submitted.owner.valid() ||
       !submitted.owner_generation || landing<=submitted.physics_step || rows.empty())return {};
    const float length=horizontal(normal);
    const Vector axis{normal[0]/length,0,normal[2]/length};
    const bool steep=lip(normal);
    const auto window=require_slope?duration(normal):200;
    std::uint64_t surface=0,publication=0;
    bool curve=false;
    bool touched=false,witness=false,descent=false,source=false,rail_flip=false;
    float touchdown_height=0;unsigned intermediate=0;
    std::uint64_t preceding_step=0,stamp=0,takeoff=0;
    float previous_speed=0;
    std::uint64_t previous_episode=0,previous_input=0;
    int previous_direction=0;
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
               f.air_departure-submitted.air_departure!=1 || now-row.at>window)return {};
            touched=f.physics_step==landing;
            if(touched)touchdown_height=m.root_position[1];
            const auto* hit=wheel(row,axis,steep,touched,surface);
            if(steep) {
                // Only tolerate absent forward travel on the vertical portion.
                // Require the same authenticated surface, not per-sample group IDs.
                if(!hit || (publication && row.contacts.publication>=publication))return {};
                surface=hit->surface_revision;publication=row.contacts.publication;
                const float ny=hit->normal[1];
                if(touched && !(v[1]<-1 && std::abs(m.board_up[1])<.35f && aligned(m.board_up,axis,.94f) &&
                    down_face(m.board_forward,normal)))return {};
                if(!aligned(v,axis,.90f) && !(ny<=.12f && dropping(v,axis)))return {};
                if(require_slope) {
                    if(i==rows.size() && (ny<.98f || f.contacts!=0xc000 || m.board_up[1]<.98f ||
                        std::abs(v[1])>.55f))return {};
                    if(ny>.12f && ny<.95f && v[1]<-1)curve=true;
                    if(touched && (!curve || touchdown_height-rows.back().motion.root_position[1]<.5f))return {};
                }
            } else if(!aligned(v,axis,.90f))return {};
            if(hit)witness=true;
            continue;
        }
        if(!touched || (require_slope && !witness))return {};
        if(f.airborne) {
            if(f.rail_family)return {};
            if(!same(f,submitted) || f.air_departure!=submitted.air_departure ||
               (f.state!=200 && f.state!=201) || f.contacts || now-row.at>3000)return {};
            if(f.physics_step==submitted.physics_step)source=f==submitted;
            if(source && f.state==201 && row.rail_flip>=0)rail_flip=true;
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
        if(f.rail_family && rail_flip && previous_speed==0 && !intermediate && !steep &&
           normal[1]<.85f && v[1]>1.f) {
            const auto height=stall_release(rows,i,axis);
            if(!height)return {};
            const float drop=*height-touchdown_height;
            if(!(drop>=1.75f && drop<=8.f))return {};
            return Rollout{axis,std::min(7.f,.8f*std::sqrt(19.62f*drop))};
        }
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
        // Require two consecutive flat approach samples. A Manual has
        // only one truck, so both rows must have the same supported
        // balance episode, original press and physical truck.
        const auto& b=row.balance;
        const bool manual=steep && riding(f) && b.supported && b.episode && b.input_sequence &&
            !b.pending && !b.releasing && !b.airborne && !b.ended &&
            ((b.direction==-1 && f.contacts==0x4000) || (b.direction==1 && f.contacts==0x8000));
        const auto episode=manual?b.episode:0;
        const auto input_id=manual?b.input_sequence:0;
        const auto manual_truck_sign=manual?b.direction:0;
        const float speed=along(v,axis);
        if(f.state==100 && (f.contacts==0xc000 || manual) && std::abs(v[1])<1.5f &&
           speed>=2.5f && aligned(v,axis,.80f) && m.board_up[1]>.95f) {
            if(previous_speed>0 && previous_episode==episode && previous_input==input_id &&
               previous_direction==manual_truck_sign && std::abs(speed-previous_speed)<.8f) {
                const float approach=std::min(speed,previous_speed);
                return Rollout{axis,std::min(11.5f,approach+std::min(.65f,.07f*approach))};
            }
            previous_speed=speed;previous_episode=episode;
            previous_input=input_id;previous_direction=manual_truck_sign;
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
