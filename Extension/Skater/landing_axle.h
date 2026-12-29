#pragma once
#include "landing_redirect.h"

// The root wheel can be trailing. Work in the signed receiving section,
// then apply a single bounded common change, never a wheel or pose write.
namespace dingosdk::control_program::landing_axle {
namespace rd=landing_redirect;
using rd::Vec;
struct Sample {
    Vec center{},forward{},spin{};
    std::array<Vec,4> wheels{};
};
struct Section {
    double x,y;
};
inline Section rotate(Section p,double a) noexcept {
    const auto c=std::cos(a),s=std::sin(a);
    return {c*p.x+s*p.y,c*p.y-s*p.x};
}
inline std::optional<Vec> solve(const AirMotionExecution& e,const Vec& up,const Sample& board,
        const std::array<Vec,32>& velocities,std::size_t index) noexcept {
    const auto& face=e.request.face;
    const auto n=rd::direction(face);
    const double g=e.request.gravity;
    if(!n || !face.lip || !rd::unit(up) || !rd::unit(board.forward) || index<4 || index>=velocities.size() ||
       !landing_pitch::known(board.center) || !landing_pitch::known(board.spin) ||
       !landing_pitch::known(velocities[index]) || !(g>=3 && g<=60))return {};
    const auto point=[&](const Vec& v)->Section{return {rd::along(v,*n),v[1]};};
    const auto cross=[&](const Vec& v){return rd::lateral(v,*n);};
    const auto u=point(up),f=point(board.forward);
    const double rate=board.spin[0]*(*n)[2]-board.spin[2]*(*n)[0];
    const double tilt=std::atan2(u.x,u.y);
    const double ny=face.normal[1],nx=landing_pitch::horizontal(face.normal);
    const double angle=std::acos(std::max(.0348995,ny))-tilt;
    // An imperfect arrival can still be captured by the free solver.
    // Never force a reversal against a rising, spinning or sideways board.
    if(!(u.x>.90 && std::abs(f.y)>.90 && std::abs(cross(up))<.09 &&
         std::abs(cross(board.forward))<.09 && std::abs(u.x*f.x+u.y*f.y)<.01 &&
         std::hypot(rd::along(board.spin,*n),board.spin[1])<.6 &&
         rate>=-.08 && rate<=7.05 && angle>=-.02 && angle<.46))return {};
    constexpr double radius=.029;
    const auto center=rd::subtract(board.center,face.point);
    const auto c=point(center),v=point(velocities[index]);
    if(!(v.x>0 && v.y<=-2.5 && std::abs(cross(velocities[index]))<.5))return {};
    std::array<Section,4> offsets{};
    double t=10,goal=0;
    unsigned quadrants=0;
    for(unsigned i=0;i<4;++i) {
        if(!landing_pitch::known(board.wheels[i]) || !landing_pitch::known(velocities[i]))return {};
        const auto r=rd::subtract(board.wheels[i],board.center);
        const auto q=point(r),local=rotate(q,-tilt);
        const auto measured=point(velocities[i]);
        if(!(std::abs(local.x)>.12 && std::abs(local.x)<.32 && local.y<-.02 && local.y>-.12 &&
             std::abs(cross(r))>.045 && std::abs(cross(r))<.16 &&
             std::hypot(measured.x-v.x-rate*q.y,measured.y-v.y+rate*q.x)<.25))return {};
        quadrants|=1u<<((local.x>0?2:0)+(cross(r)>0?1:0));
        offsets[i]=q;
        if(local.x<0)continue;
        const auto end=rotate(q,angle);
        const double height=c.y+end.y-ny*radius;
        if(!(height>.10))return {};
        const double tau=2*height/(std::sqrt(v.y*v.y+2*g*height)-v.y);
        if(tau<t){t=tau;goal=radius*nx-c.x-end.x;}
    }
    if(quadrants!=15 || !(t>0 && t<.5) ||
       (angle>.02 && !(rate>0 && 2*angle<=rate*t)))return {};
    const double delta=goal/t-v.x;
    const double root=rd::along(velocities[0],*n);
    const double impact=ny*(g*t-v.y)-nx*(v.x+delta);
    if(!(delta<0 && e.redirect_spent-delta<=4 && root+delta>=-.65 && root+delta<0 &&
         std::abs(root+delta)<root && std::abs(v.x+delta)<v.x && v.x+delta>=-.65 &&
         impact>.01 && impact<2.5 &&
         std::abs(cross(center))+t*std::abs(cross(velocities[index]))<.25))return {};
    // Test the two observed rate limits. A constant rate reaches the
    // tangent earliest. A linear deceleration takes twice as long.
    for(int i=0;i<=32;++i){
        const double elapsed=t*i/32;
        const double a=angle>.02?std::min(angle,rate*elapsed):angle*elapsed/t;
        const double b=angle>.02?std::min(1.,rate*elapsed/(2*angle)):elapsed/t;
        for(double theta:{a,angle*b*(2-b)})for(auto q:offsets){
            const auto r=rotate(q,theta);
            const double x=c.x+(v.x+delta)*elapsed+r.x;
            const double y=c.y+v.y*elapsed-.5*g*elapsed*elapsed+r.y;
            const double gap=y>.10?std::hypot(std::max(0.,x+.10*ny/nx),y-.10):nx*x+ny*y;
            if(!(gap>=radius-.001))return {};
        }
    }
    return Vec{float(delta*(*n)[0]),0,float(delta*(*n)[2])};
}
// Keep the pre-existing native grant, speed limits and revalidation.
// Never publish the original point-mass fallback after an axle refusal.
inline bool stage(const AirMotionExecution& e,const Vec& position,const Vec& up,
        const Sample& sample,std::array<Vec,32>& velocities,std::size_t count,std::size_t index) noexcept {
    auto checked=velocities;
    if(!rd::stage(e,position,up,checked,count))return false;
    if(!e.request.face.lip || e.redirect_brake){velocities=checked;return true;}
    if(index>=count || sample.wheels[0]!=position)return false;
    const auto delta=solve(e,up,sample,velocities,index);
    if(!delta)return false;
    for(std::size_t i=0;i<count;++i){
        checked[i]=velocities[i];
        for(unsigned j:{0u,2u}){
            checked[i][j]+=(*delta)[j];
            if(!(std::abs(checked[i][j])<1000))return false;
        }
    }
    velocities=checked;
    return true;
}
// A verified Ollie can unload its truck during the single interval
// between a checked plan and its writer. The first segment used incoming
// speed. The other six use the planned velocity less gravity since launch.
// Recover that exact derivative only when it costs neither lift nor speed.
// Post-handoff position error is constant over the remaining ballistic arc.
inline bool released(const AirMotionExecution& e,const Vec& current,const Vec& live,Vec& out) noexcept {
    const auto& r=e.request;
    const auto& s=e.source;
    const float dt=s.seconds;
    const float loss=1.5f*r.gravity*dt;
    if(!e.released_ollie || !r.face.lip || !r.redirect_clear || e.redirect || r.control!=17 ||
       !s.step || e.frame.physics_step<=s.step || e.frame.physics_step-s.step!=1 ||
       !(dt>=.005f && dt<=.04f && loss>.30f && loss<=.60f &&
         r.limits.elapsed<=dt+.000002f && r.limits.velocity<=loss+.000001f && r.limits.position<=.05f &&
         s.velocity[1]>loss && r.velocity[1]<=s.velocity[1]-loss+.000001f))return false;
    const Vec v{r.velocity[0],r.velocity[1]-r.gravity*dt,r.velocity[2]};
    const auto length=[](const Vec& p){return std::hypot(p[0],p[1],p[2]);};
    if(!(v[1]<=live[1] && length(v)<=length(live) &&
         length(rd::subtract(v,live))<=.65f*length(live) &&
         std::hypot(live[0]-s.velocity[0],live[2]-s.velocity[2])<=.15f &&
         landing_pitch::approaching(r.face,current,v,true)))return false;
    out=v;
    return true;
}
// A direct clearance starts at the published pose. A stock update can
// reconstruct the wheel velocity there without advancing the publication.
// Only replace that rate with the exact swept derivative. Bound the change
// again against the live wheel, independently of the source checks.
inline bool direct_release(const AirMotionExecution& e,const Vec& current,const Vec& live,Vec& out) noexcept {
    const auto& r=e.request;
    const auto& s=e.source;
    const float dt=s.seconds;
    if(!(dt>=.005f && dt<=.04f && r.gravity>=3 && r.gravity<=60))return false;
    // The extra drop in a directly swept path is not velocity tolerance.
    const float loss=1.5f*r.gravity*dt;
    const float reserve=std::min(.05f/dt,.5f*s.velocity[1]);
    const auto length=[](const Vec& v){return std::hypot(v[0],v[1],v[2]);};
    if(!e.released_ollie || !r.face.lip || !r.redirect_clear || e.redirect || r.control!=17 ||
       !s.step || e.frame.physics_step!=s.step || r.step!=s.step || r.limits.elapsed!=0 ||
       !(loss>.30f && loss<=.60f && reserve>=loss && r.limits.position<=.005f &&
         r.limits.velocity>.30f && r.limits.velocity<=.60f && r.limits.velocity<=loss+.000001f &&
         length(rd::subtract(current,s.position))<=r.limits.position &&
         length(rd::subtract(live,s.velocity))<=r.limits.velocity &&
         std::hypot(live[0]-s.velocity[0],live[2]-s.velocity[2])*dt<=.025f &&
         r.velocity[1]<=s.velocity[1]-reserve+.000001f && r.velocity[1]<=live[1] &&
         length(r.velocity)<=length(live) &&
         length(rd::subtract(r.velocity,live))<=.65f*length(live) &&
         landing_pitch::approaching(r.face,current,r.velocity,true)))return false;
    out=r.velocity;
    return true;
}
// The approach was approved with one step available to the caller.
// If a same-step writer runs instead, do not spend that interval at
// crossing speed as well. Trim only excess outbound displacement over
// the remaining approach. Do not add lift, side speed, or energy.
inline Vec early(const AirMotionExecution& e,const Vec& position,const Vec& applied) noexcept {
    const auto& r=e.request;
    const auto n=rd::direction(r.face);
    if(!n || !r.face.lip || !r.redirect_clear || e.redirect || r.control!=17 ||
       e.source.step!=e.frame.physics_step || !e.source.step ||
       !(e.source.seconds>=.005f && e.source.seconds<=.04f && r.gravity>=3 && r.gravity<=60) ||
       !landing_pitch::approaching(r.face,position,applied,true) ||
       !landing_pitch::known(e.source.velocity))return applied;
    const float speed=rd::along(applied,*n);
    const float extra=(speed-rd::along(e.source.velocity,*n))*e.source.seconds;
    const float drop=std::max(0.f,position[1]-r.face.point[1]-.80f);
    const float time=(applied[1]+std::sqrt(applied[1]*applied[1]+2*r.gravity*drop))/r.gravity;
    if(!(time>.22f && extra>0 && extra<.30f && speed-extra/time>.50f))return applied;
    const float trim=std::min({.30f,r.limits.velocity,extra/time});
    if(!(trim>0))return applied;
    const Vec v{applied[0]-trim*(*n)[0],applied[1],applied[2]-trim*(*n)[2]};
    return landing_pitch::approaching(r.face,position,v,true)?v:applied;
}
// Rebuild the actual displacement relative to the original sweep. The
// far end of a linear drift is extremal. Vertical gravity cancels here.
inline bool covers(const AirMotionExecution& e,const Vec& current,const Vec& applied) noexcept {
    const auto& r=e.request;
    const auto n=rd::direction(r.face);
    if(!n || !r.face.lip || !(r.gravity>=3 && r.gravity<=60))return false;
    const float h=current[1]-r.face.point[1];
    if(!(h>0 && applied[1]>=(r.face.guide.on?-landing_pitch::greatest_fall:-4.f)))return false;
    const float t=(applied[1]+std::sqrt(applied[1]*applied[1]+2*r.gravity*h))/r.gravity;
    const float start=rd::lateral(rd::subtract(current,e.source.position),*n);
    const float slope=rd::lateral(rd::subtract(applied,r.velocity),*n);
    return std::abs(start)<.30f && std::abs(start+slope*t)<.30f;
}
}
