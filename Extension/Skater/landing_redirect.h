#pragma once
#include "landing_rollout.h"
#include "Engine/Game/Skater/rail_pop.h"

// A high transfer can leave the curved wall before either wheel loads.
// Dissipate excess speed from one shared budget while airborne over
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
    if(!(face.gravity>=3 && face.gravity<=60) || !face.owner.value || !face.shape.world || face.shape.index==UINT32_MAX ||
       !landing_pitch::known(face.point) || !unit(n) ||
       (face.lip?(n[1]<-.01f || n[1]>=landing_pitch::lean(face)):(n[1]<.12f || n[1]>.35f)))return {};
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
// The guide decides how far a wall may lean, so the request carries it before its
// corridor is judged. The other way round refused every leaning ramp (AC229).
template<class Request>
void receive(Request& request,const Face& wall,const decltype(Face::guide)& guide,
        const std::array<surface_probe::Segment,3>& tail) noexcept {
    request.face=wall;
    request.face.guide=guide;
    request.redirect_clear=corridor(request.face,tail);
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
// An ordinary pop and a stationary rail release need separate launch
// evidence. Neither may inherit the rising-wall authorization.
enum class Drop { none,static_deck,stationary };
template<class Rows>
Drop dropped(const Rows& rows,const skater_control::Frame& current,const skater_control::Frame& source,
        const AirMotionRequest& request,const Vec& position,const Vec& applied,bool initialized,
        bool* released=nullptr) noexcept {
    if(released)*released=false;
    const auto axis=direction(request.face);
    if(!axis || !request.face.lip || !request.redirect_clear || request.control!=17 ||
       !current.valid || !current.airborne || current.state!=201 || !current.airborne_episode ||
       !current.owner.valid() || !current.owner_generation || current.physics_step<source.physics_step ||
       current.physics_step-source.physics_step>1 || request.step!=source.physics_step ||
       !landing_pitch::approaching(request.face,position,applied,true) ||
       !aligned(applied,*axis,.965f) || !request.sequence || !(request.gravity>=3 && request.gravity<=60))return Drop::none;
    const bool guided=request.face.guide.on;
    const auto travel=subtract(request.face.point,position);
    if(!(travel[1]<-.4f && travel[1]>(guided?-landing_pitch::greatest_drop:-6.f) && along(travel,*axis)>(guided?-.65f:.15f) &&
         along(travel,*axis)<(guided?landing_pitch::greatest_travel:5.f) &&
         std::abs(lateral(travel,*axis))<.25f && std::abs(lateral(applied,*axis))<.25f))return Drop::none;
    const auto length=[](const Vec& v){return std::hypot(v[0],v[1],v[2]);};
    bool origin=false;
    Vec incoming{};
    std::uint64_t stamp=0,step=0,prior=0,surface=0;
    unsigned flat=0;
    const skater_control::Frame* unload=nullptr;
    for(std::size_t j=rows.size();j>0;--j) {
        const auto& row=rows[j-1];const auto& f=row.frame;
        if(!f.valid || f.owner!=current.owner || f.owner_generation!=current.owner_generation ||
           !f.physics_step || f.air_departure!=current.air_departure || f.sampled_at!=row.at ||
           row.at>current.sampled_at || current.sampled_at-row.at>(guided?std::uint64_t{4000}:std::uint64_t{900}) ||
           (!step && f!=current) || (step && (step-f.physics_step!=1 || stamp<row.at || stamp-row.at>100)))
            return Drop::none;
        stamp=row.at;step=f.physics_step;
        if(f.airborne) {
            if(flat || f.contacts || f.rail_family || f.airborne_episode!=current.airborne_episode ||
               (f.state!=200 && f.state!=201) || (row.contacts.known && row.contacts.count) ||
               (row.publication.support.known && row.publication.support.count))return Drop::none;
            if(step==source.physics_step) {
                if(f!=source || !row.motion.known || !row.motion.root_known || row.motion.root_position!=position ||
                   !landing_pitch::known(row.motion.velocity))return Drop::none;
                origin=true;incoming=row.motion.velocity;
            }
            continue;
        }
        if(!origin || f.airborne_episode!=current.airborne_episode-1)return Drop::none;
        if(f.rail_family) {
            if(flat || !initialized || !(length(applied)<=3.15f && applied[1]<=2 &&
               std::abs(along(travel,*axis))<.85f && length(subtract(applied,incoming))<=5.34f))return Drop::none;
            return landing_rollout::stall_pitch(rows,source,request.face)?Drop::stationary:Drop::none;
        }
        // An unguided drop may only lose energy. A guided one returns a weak
        // hop some of the height the games give it (AC197 and AC198 acid3),
        // inside the same rise and travel caps as its planner.
        const bool energy=applied[1]<=3.2f && (request.face.guide.on?
            applied[1]<=std::max(incoming[1],0.f)+2.801f && landing_pitch::horizontal(applied)<=landing_pitch::greatest_speed:
            length(applied)<=length(incoming) && length(subtract(applied,incoming))<=.65f*length(incoming) &&
                applied[1]<=incoming[1]+.001f);
        // A flat Ollie unloads the front truck before air. Keep the same
        // two authenticated wheel publications as an ordinary launch.
        // Bridge at most one contiguous 103 unload at the selector edge.
        const bool pop=f.state==103 && f.mode<=2 && f.flip_known && f.flip_id==1 &&
            (f.contacts==0xc000 || f.contacts==0x4000 || f.contacts==0x8000) &&
            !(f.stance_and_push&0x40u);
        // The guide drops any sideways speed, so a slanted exit counts up to 49
        // degrees, past the planner's 45. AC227 acid2 left at 15 and was turned
        // away at 36 for five steps while its Ollie was still finishing.
        if(initialized || !(landing_rollout::riding(f)||pop) || !row.motion.known || !row.motion.root_known ||
           !aligned(incoming,*axis,guided?.65f:.92f) || landing_pitch::horizontal(incoming)<1 ||
           !energy)return Drop::none;
        const auto* hit=landing_rollout::wheel(row,*axis,true,false,surface);
        if(!hit && !flat && !unload && pop && f.selection_generation &&
           row.motion.velocity[1]>0 && row.motion.board_up[1]>.55f &&
           !(row.contacts.known && row.contacts.count) &&
           !(row.publication.support.known && row.publication.support.count)) {
            unload=&f;
            continue;
        }
        if(!flat && unload && (!pop || f.mode!=unload->mode ||
           f.selection_generation!=unload->selection_generation ||
           unload->sampled_at-f.sampled_at>100))return Drop::none; // One late frame held this step for 72 ms.
        // A guided drop may leave a roof above its ramp. The travel checks above
        // bound the height (AC219: a roof 1.5 m over the lip was refused).
        const float above=hit?hit->point[1]-request.face.point[1]:0;
        if(!hit || hit->normal[1]<.98f || row.contacts.publication==prior ||
           !(above>-1.2f && above<(guided?landing_pitch::greatest_drop:1.2f)))return Drop::none;
        surface=hit->surface_revision;prior=row.contacts.publication;
        if(++flat==2) {
            if(released)*released=unload && pop && f.selection_generation==unload->selection_generation;
            return Drop::static_deck;
        }
    }
    return Drop::none;
}
// Predict a short tangent inside the checked final strip. Keep the existing
// down speed and lateral component. Limit change, normal impact and travel.
inline std::optional<Vec> change(const Face& face,const Vec& position,const Vec& velocity,const Vec& up,float spent=0) noexcept {
    const auto axis=direction(face);
    if(!(spent>=0 && spent<4) || (spent>0 && !face.lip) || !axis || !unit(up) || up[1]<-.02f || up[1]>.60f || along(up,*axis)<.78f ||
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
        const float seconds=2*height/(fall+std::sqrt(fall*fall+2*face.gravity*height));
        if(!(up[1]<=std::min(.38f,.09f+1.65f*seconds) &&
             std::abs(lateral(d,*axis))+seconds*sideSpeed<.25f))return {};
        // Estimate time to the measured upper wall; never prescribe
        // vertical speed. Bring the leading wheel tangent to its plane.
        // No correction if it would need a hard reversal, added speed
        // or more than the existing 4 m/s change in downhill velocity.
        const float target=(radius/h-across)/seconds;
        const float impact=ny*(fall+face.gravity*seconds)-h*target;
        if(!(target>=-.65f && target<0 && -target<speed && spent+speed-target<=4 &&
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
// A 30 Hz wheel can cross the entire return window between observations.
// Only slow outward motion when the next sample would overshoot. The
// outgoing velocity must still carry the wheel clear of coping even if
// the final correction is refused. Never pull a wheel across the plane.
inline std::optional<Vec> brake(const Face& face,const Vec& position,const Vec& velocity,
        const Vec& up,float dt) noexcept {
    const auto axis=direction(face);
    if(!face.lip || !axis || !(dt>=.005f && dt<=.04f) ||
       !landing_pitch::approaching(face,position,velocity,false))return {};
    const auto d=subtract(position,face.point);
    const float x=along(d,*axis),speed=along(velocity,*axis),fall=-velocity[1];
    if(!(x>=-.12f && x<.034f && speed>=1 && speed<4 && fall>=3 && fall<12 &&
         d[1]>=.55f && d[1]<=1.40f && aligned(velocity,*axis,.94f)))return {};
    const float nextHeight=d[1]-dt*(fall+.5f*face.gravity*dt),nextFall=fall+face.gravity*dt;
    if(!(nextHeight>=.35f && nextFall<=12))return {};
    const float time=2*nextHeight/(nextFall+std::sqrt(nextFall*nextFall+2*face.gravity*nextHeight));
    const float return_limit=.029f+time*std::min(.64f,3.995f-speed);
    if(!(return_limit>.035f && x+speed*dt>return_limit))return {};
    const float aim=(.034f+return_limit)*.5f;
    const float through=(aim-x)/dt;
    if(!(through>.75f && through<speed-.05f))return {};
    const float trim=through-speed;
    const Vec delta{trim*(*axis)[0],0,trim*(*axis)[2]};
    auto next=position,v=velocity;
    for(std::size_t i=0;i<3;++i) {
        v[i]+=delta[i];
        next[i]+=dt*v[i];
    }
    next[1]-=.5f*face.gravity*dt*dt;
    v[1]-=face.gravity*dt;
    // Reject even a planned brake if its result would lose the drive's
    // approach guard or could not return inside the single speed budget.
    if(!landing_pitch::approaching(face,next,v,false) ||
       !change(face,next,v,up,speed-through+.002f))return {};
    return delta;
}
struct Brake {
    std::uint64_t at{},step{},pitch{};
    Vec position{},velocity{};
    float seconds{},spent{};
    bool follows(const Vec& p,const Vec& v,float dt,float gravity=9.81f) const noexcept {
        if(!(std::abs(dt-seconds)<.00001f))return false;
        Vec expected=position,speed=velocity;
        for(std::size_t i=0;i<3;++i)expected[i]+=dt*speed[i];
        expected[1]-=.5f*gravity*dt*dt;
        speed[1]-=gravity*dt;
        const auto dp=subtract(p,expected),dv=subtract(v,speed);
        return std::hypot(dp[0],dp[2])<.035f && std::abs(dp[1])<.085f &&
               std::hypot(dv[0],dv[2])<.40f && std::abs(dv[1])<.85f;
    }
};
inline bool stage(const AirMotionExecution& execution,const Vec& position,const Vec& up,
        std::array<Vec,32>& velocities,std::size_t count) noexcept {
    const auto& f=execution.frame;
    if(!count || count>velocities.size() || !execution.redirect || !execution.request.redirect_clear ||
       execution.request.control!=17 || execution.source.step!=f.physics_step || !f.valid || !f.airborne ||
       f.state!=201 || f.contacts || f.rail_family || !f.flip_known ||
       (f.flip_id!=-1 && !(execution.request.face.lip && execution.request.face.stall &&
         skater_control::rail_pop_jump(f.flip_id))))return false;
    const float maxVelocity=execution.redirect_brake?.001f:execution.redirect_spent>0?.12f:.30f;
    const float maxPosition=execution.redirect_brake?.002f:execution.redirect_spent>0?.02f:.18f;
    for(std::size_t k=0;k<3;++k)
        if(!(std::abs(velocities[0][k]-execution.source.velocity[k])<maxVelocity &&
             std::abs(position[k]-execution.source.position[k])<maxPosition))return false;
    if(execution.redirect_brake && execution.redirect_spent!=0)return false;
    const auto delta=execution.redirect_brake?
        brake(execution.request.face,position,velocities[0],up,execution.source.seconds):
        change(execution.request.face,position,velocities[0],up,execution.redirect_spent);
    if(!delta)return false;
    for(std::size_t i=0;i<count;++i) {
        velocities[i][0]+=(*delta)[0];velocities[i][2]+=(*delta)[2];
        for(float v:velocities[i])if(!(std::abs(v)<1000))return false;
    }
    return true;
}
}
