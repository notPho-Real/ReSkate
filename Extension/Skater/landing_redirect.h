#pragma once
#include "landing_rollout.h"

// A high transfer can leave the curved wall before either wheel loads.
// Only dissipate excess speed across the lip, once, while airborne over
// the landing verified in the original RT sweep. Never add lift or speed.
namespace dingosdk::control_program::landing_redirect {
using Vec=std::array<float,3>;
using Face=landing_pitch::Face;
using landing_rollout::along;
using landing_rollout::unit;
using landing_rollout::aligned;
inline Vec subtract(const Vec& a,const Vec& b) noexcept {
    return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};
}
inline float lateral(const Vec& d,const Vec& axis) noexcept {
    return d[2]*axis[0]-d[0]*axis[2];
}
inline std::optional<Vec> direction(const Face& face) noexcept {
    const auto& n=face.normal;
    if(!face.owner.value || !face.shape.world || face.shape.index==UINT32_MAX ||
       !landing_pitch::known(face.point) || !unit(n) ||
       (face.lip?(n[1]<-.01f || n[1]>=.12f):(n[1]<.12f || n[1]>.35f)))return {};
    const float h=landing_pitch::horizontal(n);
    return Vec{n[0]/h,0,n[2]/h};
}
// Only segments copied from the completed, native-world-checked batch.
// A generic parabolic sweep never opts into a terminal correction.
inline bool corridor(const Face& face,const std::array<surface_probe::Segment,3>& tail) noexcept {
    const auto axis=direction(face);
    if(!axis)return false;
    constexpr std::array<float,3> lanes{0,.30f,-.30f};
    for(std::size_t i=0;i<tail.size();++i) {
        const auto a=subtract(tail[i].start,face.point);
        const auto b=subtract(tail[i].end,face.point);
        if(!(std::abs(along(a,*axis)-.12f)<.035f && std::abs(lateral(a,*axis)-lanes[i])<.045f &&
             std::abs(b[0]-a[0])<.005f && std::abs(b[2]-a[2])<.005f &&
             std::abs(a[1]-1.60f)<.065f && std::abs(b[1]-.12f)<.065f))return false;
    }
    return true;
}
// Walk back from the submitted flight into its immediate launch. Require
// two distinct static, rising wheel publications with changing incline
// and a steep lip facing the receiver. A free jump or stall is ineligible.
template<class Rows>
bool launched(const Rows& rows,const skater_control::Frame& current,const AirMotionRequest& request,
        const Vec& position,const Vec& applied) noexcept {
    const auto axis=direction(request.face);
    if(!axis || !request.redirect_clear || request.control!=17 || !current.airborne ||
       !current.valid || current.state!=201 || !current.airborne_episode ||
       !landing_pitch::approaching(request.face,position,applied,true) ||
       !aligned(applied,*axis,.965f) || !(applied[1]>.5f && applied[1]<7))return false;
    const auto travel=subtract(request.face.point,position);
    if(!(travel[1]<-.8f && travel[1]>-6.f && along(travel,*axis)>1 &&
         along(travel,*axis)<5 && std::abs(lateral(travel,*axis))<.40f))return false;
    bool grounded=false;
    std::uint64_t priorPhysicsStep=0,at=0,steep=0;
    float steep_y=0,steep_n=0;
    for(std::size_t j=rows.size();j>0;--j) {
        const auto& row=rows[j-1];
        const auto& f=row.frame;
        if(!f.valid || f.rail_family || f.owner!=current.owner || f.owner_generation!=current.owner_generation ||
           f.air_departure!=current.air_departure || !f.physics_step || f.sampled_at!=row.at ||
           row.at>current.sampled_at || current.sampled_at-row.at>800 ||
           (!priorPhysicsStep && f!=current) || (priorPhysicsStep && (priorPhysicsStep-f.physics_step!=1 || row.at>at || at-row.at>100)))
            return false;
        priorPhysicsStep=f.physics_step;at=row.at;
        if(f.airborne) {
            if(request.face.lip && ((row.contacts.known && row.contacts.count) ||
               (row.publication.support.known && row.publication.support.count)))return false;
            if(grounded || f.contacts || f.airborne_episode!=current.airborne_episode ||
               (f.state!=200 && f.state!=201))return false;
            continue;
        }
        grounded=true;
        const auto& m=row.motion;
        const auto& c=row.contacts;
        if(!landing_rollout::riding(f) || f.airborne_episode!=current.airborne_episode-1 ||
           !m.known || !m.root_known || !(m.velocity[1]>2 && m.velocity[1]<16))return false;
        if(!c.known || !c.publication || c.state!=100 || c.state_after!=100 || c.count>c.contacts.size() ||
           c.sampled_at>at || at-c.sampled_at>100 || !(std::abs(c.seconds-row.seconds)<1e-6f))continue;
        for(std::size_t i=0;i<c.count;++i) {
            const auto& hit=c.contacts[i];
            const auto& n=hit.normal;
            const auto d=subtract(hit.point,m.root_position);
            if(!hit.identity_valid || !hit.static_body || !hit.categories_known || !hit.world_group ||
               !hit.shape_group || hit.bone>=4 || hit.kind==4 || hit.kind==5 || hit.kind==8 || hit.kind==11 ||
               !unit(n) || !(n[1]>=-.01f && n[1]<.65f && along(n,*axis)<-.70f) ||
               !(std::hypot(d[0],d[1],d[2])<1.2f))continue;
            if(!steep && n[1]<.32f) {
                steep=c.publication;steep_y=hit.point[1];steep_n=n[1];
            } else if(steep && c.publication!=steep && n[1]>steep_n+.05f &&
                      steep_y>hit.point[1]+.08f)return true;
        }
    }
    return false;
}
// Predict a short tangent inside the checked final strip. Keep the existing
// down speed and lateral component. Limit change, normal impact and travel.
inline std::optional<Vec> change(const Face& face,const Vec& position,const Vec& velocity,const Vec& up) noexcept {
    const auto axis=direction(face);
    if(!axis || !unit(up) || up[1]<-.02f || up[1]>.60f || along(up,*axis)<.78f ||
       !aligned(velocity,*axis,.94f))return {};
    const auto d=subtract(position,face.point);
    const float across=along(d,*axis),speed=along(velocity,*axis),fall=-velocity[1];
    if(face.lip) {
        // A wheel cannot be pulled over coping. Its centre must already
        // be on the far side by more than the measured 29 mm radius.
        // The six tracks and three terminal rays were clear at submission.
        constexpr float radius=.029f;
        const float h=landing_pitch::horizontal(face.normal),ny=face.normal[1];
        const float height=d[1],sideSpeed=std::abs(lateral(velocity,*axis));
        if(!(height>=.30f && height<=1.40f && across>=radius+.005f && across<=.16f &&
             h*across+ny*height>=radius+.005f && speed>.5f && speed<=4 &&
             fall>=3 && fall<=12 && sideSpeed<.50f && along(up,*axis)>.90f))return {};
        // A shorter approach leaves less time to finish pitching. Use
        // the authenticated wheel height, not the trailing body centre.
        const float seconds=2*height/(fall+std::sqrt(fall*fall+19.62f*height));
        if(!(up[1]<=std::min(.38f,.09f+1.65f*seconds) &&
             std::abs(lateral(d,*axis))+seconds*sideSpeed<.25f))return {};
        // Estimate time to the measured upper wall; never prescribe
        // vertical speed. Bring the leading wheel tangent to its plane.
        // No correction if it would need a hard reversal, added speed
        // or more than the existing 4 m/s change in downhill velocity.
        const float target=(radius/h-across)/seconds;
        const float impact=ny*(fall+9.81f*seconds)-h*target;
        if(!(target>=-.65f && target<0 && -target<speed && speed-target<=4 &&
             impact>.01f && impact<2.5f))return {};
        const float trim=target-speed;
        return Vec{trim*(*axis)[0],0,trim*(*axis)[2]};
    }
    if(!(d[1]>=.55f && d[1]<=1.40f && across>=.015f && across<=.20f &&
         fall>=3 && fall<=12 && speed>.5f && speed<=5))return {};
    const float time=(d[1]-.12f)/fall;
    const float h=landing_pitch::horizontal(face.normal);
    const float tangent=(fall*face.normal[1]-.20f)/h;
    const float target=std::min(tangent,(.225f-across)/time);
    if(!(target>.2f && speed-target>=.10f && speed-target<=4 &&
         fall*face.normal[1]-target*h<=2.5f &&
         std::abs(lateral(d,*axis))+time*std::abs(lateral(velocity,*axis))<=.25f))return {};
    const float trim=target-speed;
    return Vec{trim*(*axis)[0],0,trim*(*axis)[2]};
}
inline bool stage(const AirMotionExecution& execution,const Vec& position,const Vec& up,
        std::array<Vec,32>& velocities,std::size_t count) noexcept {
    const auto& f=execution.frame;
    if(!count || count>velocities.size() || !execution.redirect || !execution.request.redirect_clear ||
       execution.request.control!=17 || execution.source.step!=f.physics_step || !f.valid || !f.airborne ||
       f.state!=201 || f.contacts || f.rail_family || !f.flip_known || f.flip_id!=-1)return false;
    for(std::size_t k=0;k<3;++k)
        if(!(std::abs(velocities[0][k]-execution.source.velocity[k])<.30f &&
             std::abs(position[k]-execution.source.position[k])<.18f))return false;
    const auto delta=change(execution.request.face,position,velocities[0],up);
    if(!delta)return false;
    for(std::size_t i=0;i<count;++i) {
        velocities[i][0]+=(*delta)[0];velocities[i][2]+=(*delta)[2];
        for(float v:velocities[i])if(!(std::abs(v)<1000))return false;
    }
    return true;
}
}
