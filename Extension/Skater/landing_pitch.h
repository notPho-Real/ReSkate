#pragma once
#include "Engine/Game/Abi/orientation_target.h"
#include "Engine/Game/World/surface_probe.h"

namespace dingosdk::landing_pitch {
using surface_probe::Vec;
using game::orientation_target::Matrix;
struct Face {
    Vec point{},normal{};
    surface_probe::Shape shape{};
    surface_probe::OwnerStamp owner{};
};
inline float horizontal(const Vec& v) noexcept {return std::hypot(v[0],v[2]);}
inline float along(const Vec& v,const Vec& n) noexcept {return v[0]*n[0]+v[2]*n[2];}
inline bool known(const Vec& v) noexcept {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
inline bool approaching(const Face& face,const Vec& p,const Vec& v,bool launching) noexcept {
    const auto& n=face.normal;
    if(!face.owner.value || !face.shape.world || face.shape.index==UINT32_MAX ||
       !known(p) || !known(v) ||
       !known(face.point) || !known(n) ||
       n[1]<.12f || n[1]>.86f || std::abs(along(n,n)+n[1]*n[1]-1)>.001f)return false;
    const Vec offset{face.point[0]-p[0],0,face.point[2]-p[2]};
    const float h=horizontal(n),speed=horizontal(v),height=p[1]-face.point[1];
    const float distance=along(offset,n)/h;
    const float across=std::abs(offset[0]*n[2]-offset[2]*n[0])/h;
    // A steep tangent has very little horizontal travel. Continue only
    // on descent close to the verified plane; retain the launch checks.
    const bool steep=n[1]<=.35f;
    const bool tangent=steep && !launching && v[1]<-2.5f && height<1.4f &&
        distance<0 && distance>-.55f && across<.25f;
    if(!(speed>(tangent?.20f:.5f) && along(v,n)>.88f*speed*h && across<.8f))return false;
    if(launching)return height>=.4f && height<12 && distance>.15f && distance<12;
    // Body zero is a wheel centre. Aiming through the first wheel's
    // arrival should not flatten the trailing truck one wheelbase early.
    return v[1]<-.2f && height>(steep?-.44f:-.1f) && height<4 &&
        distance>(steep?-.80f:-.55f) && distance<.7f+.65f*speed;
}
// Facing follows the observed board, including switch/fakie. Never request a
// half turn. The downhill tangent is perpendicular to the lip, not horizontal.
inline bool propose(const Face& face,const Vec& p,const Vec& v,const Matrix& actual,
        const Matrix& supplied,float seconds,float available,Matrix& out) noexcept {
    using namespace game::orientation_target;
    if(!approaching(face,p,v,false) || !basis_valid(actual) || !basis_valid(supplied) ||
       !(seconds>0 && seconds<=.1f && available>0 && available<3.142f) ||
       !(error(actual,supplied)<available))return false;
    const auto& n=face.normal;
    const float h=horizontal(n),x=n[0]/h,z=n[2]/h;
    const float heading=actual[8]*x+actual[10]*z;
    const float sign=heading<0?-1.f:1.f;
    for(const auto* matrix:{&actual,&supplied}) {
        const auto& m=*matrix;
        if(m[5]<.08f || std::abs(m[1])>.5f ||
           sign*(m[8]*x+m[10]*z)<.65f*std::hypot(m[8],m[10]))return false;
    }
    auto desired=supplied;
    desired[0]=sign*z;desired[1]=0;desired[2]=-sign*x;
    desired[4]=n[0];desired[5]=n[1];desired[6]=n[2];
    desired[8]=sign*x*n[1];desired[9]=-sign*h;desired[10]=sign*z*n[1];
    // Never brake a faster native transition. Advance from the drive when
    // it already leads toward the face, or from the measured reference when
    // the drive still requests a flat board. Preserve native position/W lanes.
    const auto remaining=[&](const Matrix& from) {
        const auto q=quaternion(compose_basis(inverse_basis(from),desired));
        return 2*std::acos(std::clamp(q[3],0.,1.));
    };
    const double physical=remaining(actual),native=remaining(supplied);
    if(!std::isfinite(physical) || !std::isfinite(native))return false;
    const auto& start=native<physical?supplied:actual;
    const double angle=std::min(physical,native);
    double advance=2.5*seconds;
    if(n[1]<=.35f) {
        // Reach the tangent before the front truck reaches the face.
        // Recompute the remaining fall from the physical wheel at each
        // step, leaving a wheelbase and 100 ms for the drive to settle.
        // Only the target turns; every step retains the native spin budget.
        const double drop=std::max(0.,double(p[1])-face.point[1]-.44);
        // Standard gravity estimates lead time only; the trajectory and
        // the native spin constraints remain independently measured.
        const double fall=2*drop/(std::sqrt(double(v[1])*v[1]+2*9.81*drop)-v[1]);
        const double rate=std::clamp(physical/std::max(double(seconds),fall-.10),2.5,7.0);
        // A leading native drive already supplied part of the step.
        advance=std::max(0.,rate*seconds-(physical-angle));
    }
    Matrix turned{};
    Result report{};
    return interpolate(start,desired,angle>0?std::min(1.,advance/angle):1.,turned) &&
        bound(actual,turned,available,out,report) && error(actual,out)<available;
}
}
