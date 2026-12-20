#pragma once
#include <cstring>
#include "Engine/Game/Skater/native_control_state.h"
#include "Engine/Game/Abi/orientation_target.h"
#include "Engine/Game/World/surface_probe.h"

namespace dingosdk::landing_pitch {
using surface_probe::Vec;
using game::orientation_target::Matrix;
struct Face {
    Vec point{},normal{};
    surface_probe::Shape shape{};
    surface_probe::OwnerStamp owner{};
    bool lip{}; // Native horizontal witness and checked upper corridor.
    bool stall{}; // Derived from the native rail flip and its release history.
    bool operator==(const Face&) const = default;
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
       (face.lip?(n[1]<-.01f || n[1]>=.12f):(n[1]<.12f || n[1]>.86f)) ||
       std::abs(along(n,n)+n[1]*n[1]-1)>.001f)return false;
    const Vec offset{face.point[0]-p[0],0,face.point[2]-p[2]};
    const float h=horizontal(n),speed=horizontal(v),height=p[1]-face.point[1];
    const float distance=along(offset,n)/h;
    const float across=std::abs(offset[0]*n[2]-offset[2]*n[0])/h;
    // After the verified crossing, the front wheel can travel nearly
    // vertically or tuck slightly back towards the wall. This narrow strip
    // cannot authorize launch or a second approach from behind the wall.
    if(face.lip && !launching && v[1]<-2.5f && height>-.44f && height<1.4f &&
       distance<=-.005f && distance>=-.22f && across<.25f && speed<=.85f) {
        const float lane=(offset[0]*n[2]-offset[2]*n[0])/h;
        const float drift=(v[0]*n[2]-v[2]*n[0])/h;
        const float seconds=std::max(0.f,height-.10f)/-v[1];
        return along(v,n)>=-.65f*h && std::abs(drift)<.50f &&
            std::abs(lane-drift*seconds)<.25f;
    }
    // A steep tangent has very little horizontal travel. Continue only
    // on descent close to the verified plane; retain the launch checks.
    const bool steep=n[1]<=.35f;
    const bool tangent=steep && !launching && v[1]<-2.5f && height<1.4f &&
        distance<0 && distance>-.55f && across<.25f;
    if(!(speed>(tangent?.20f:.5f) && along(v,n)>.88f*speed*h && across<.8f))return false;
    if(launching)return height>=.4f && height<12 && distance>.15f && distance<12;
    // Start the transition on approach to the apex. A late, short crossing
    // leaves too little drive time to turn the front truck before coping.
    if(face.lip)return height>-.44f && height<4 && across<.40f &&
        distance>-.28f && distance<.7f+.65f*speed &&
        (v[1]<-.2f || (v[1]<=2.5f && height>.50f && distance>.15f));
    // A short stall drop can be recaught by the rail before the usual
    // descent-only handoff. During the bounded lift, start the existing
    // 2.5 rad/s drive on that same static receiver. Keep both stances.
    if(face.stall && n[1]>.35f && v[1]>=-.2f && v[1]<=2.f)
        return height>1.5f && height<4.f && distance>.15f && distance<1.65f &&
            across<.25f && speed>=1.5f && speed<3.5f && along(v,n)>.96f*speed*h;
    // Body zero is a wheel centre. Aiming through the first wheel's
    // arrival should not flatten the trailing truck one wheelbase early.
    return v[1]<-.2f && height>(steep?-.44f:-.1f) && height<4 &&
        distance>(steep?-.80f:-.55f) && distance<.7f+.65f*speed;
}
// The wheel can move back as the board pitches, even while the rider
// continues across the coping. Only use an independent, measured hip
// velocity for this short interval. Both measurements are watched and
// the original launch, braking and touchdown still require the wheel.
inline bool swinging(const Face& face,const Vec& p,const Vec& v,const Vec& hips,
        const Vec& spin) noexcept {
    if(!face.lip || !known(v) || !known(hips) || !known(spin) ||
       !approaching(face,p,hips,false))return false;
    const float rate=std::hypot(spin[0],spin[1],spin[2]);
    const float relative=std::hypot(v[0]-hips[0],v[1]-hips[1],v[2]-hips[2]);
    const float h=horizontal(face.normal);
    // Spin around the wall normal or a yaw input cannot explain
    // pitch-induced loss of forward wheel speed.
    const float pitch_rate=std::abs(spin[0]*face.normal[2]-spin[2]*face.normal[0])/h;
    return rate>.5f && rate<12 && pitch_rate>.9f*rate && relative<.95f*pitch_rate &&
        std::abs(v[0]*face.normal[2]-v[2]*face.normal[0])<.50f*h &&
        along(v,face.normal)>=-.65f*h && horizontal(v)<6.f &&
        v[1]>=-12 && v[1]<=2.5f && horizontal(hips)<=4 && hips[1]>=-12 &&
        std::abs((p[0]-face.point[0])*face.normal[2]-(p[2]-face.point[2])*face.normal[0])<.25f*h;
}
// As in the AIR wallplant, native preparation may restore its stock
// orientation. A completed drive on exactly the preceding physics step
// proves continuity only if its published rig basis is still ours and
// the physical board followed it. Never carry this across a grab or gap.
struct PreviousDrive {
    skater_control::Frame frame{};
    std::uint64_t sequence{};
    Face face{};
    Matrix reference{};
    bool follows(const skater_control::Frame& current,std::uint64_t input,
            const Face& destination,const Matrix& published,const Matrix& measured) const noexcept {
        using namespace game::orientation_target;
        return input && sequence==input && face.lip && destination==face &&
            frame.valid && frame.owner.valid() && current.valid && current.owner==frame.owner &&
            frame.owner_generation && current.owner_generation==frame.owner_generation &&
            frame.state==201 && current.state==201 && frame.airborne && current.airborne &&
            !frame.contacts && !current.contacts && !frame.rail_family && !current.rail_family &&
            frame.airborne_episode && current.airborne_episode==frame.airborne_episode &&
            current.air_departure==frame.air_departure && frame.physics_step &&
            current.physics_step>frame.physics_step && current.physics_step-frame.physics_step==1 &&
            current.sampled_at>=frame.sampled_at && current.sampled_at-frame.sampled_at<=100 &&
            same_basis(reference,published) && basis_valid(measured) && error(measured,reference)<.08f;
    }
};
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
        if(m[5]<(face.lip?.005f:.08f) || std::abs(m[1])>.5f ||
           sign*(m[8]*x+m[10]*z)<.65f*std::hypot(m[8],m[10]))return false;
    }
    auto desired=supplied;
    desired[0]=sign*z;desired[1]=0;desired[2]=-sign*x;
    // Stop two degrees short of vertical, preserving the observed facing
    // and a well-defined horizontal component throughout the handoff.
    const float up=face.lip?std::max(n[1],.0348995f):n[1];
    const float down=face.lip?std::sqrt(1-up*up):h;
    desired[4]=face.lip?x*down:n[0];desired[5]=up;desired[6]=face.lip?z*down:n[2];
    desired[8]=sign*x*up;desired[9]=-sign*down;desired[10]=sign*z*up;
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
        // step. A lip needs the pose before the 1.4 m braking window
        // closes. Leave 100 ms for the drive to settle.
        // Only the target turns; every step retains the native spin budget.
        const double drop=std::max(0.,double(p[1])-face.point[1]-(face.lip?1.22:.44));
        // Standard gravity estimates lead time only; the trajectory and
        // the native spin constraints remain independently measured.
        const double fall=(std::sqrt(double(v[1])*v[1]+2*9.81*drop)+v[1])/9.81;
        const double rate=std::clamp(physical/std::max(double(seconds),fall-.10),2.5,7.0);
        // A leading native drive already supplied part of the step.
        advance=std::max(0.,rate*seconds-(physical-angle));
    }
    Matrix turned{};
    Result report{};
    return interpolate(start,desired,angle>0?std::min(1.,advance/angle):1.,turned) &&
        bound(actual,turned,available,out,report) && error(actual,out)<available;
}

// AIR201 composes the board reference from the local root and world
// motion target. The native solver then consumes a separate board target.
using Targets=std::array<float,48>;
struct Publication {
    Matrix world{},reference{};
};
template<class Validate>
bool prepare(const Face& face,const Vec& p,const Vec& v,const Matrix& root,const Matrix& actual,
        const Targets& supplied,float seconds,float limit,float available,Validate valid,
        Targets& replacement,Publication& publication,const Matrix* previous=nullptr) noexcept {
    using namespace game::orientation_target;
    Matrix world{},target{};
    std::copy_n(supplied.begin()+16,16,world.begin());
    if(!basis_valid(root) || !valid(root) || !valid(world))return false;
    auto reference=compose_basis(root,world);
    for(unsigned k=0;k<3;++k)reference[12+k]=world[12+k];
    if(!basis_valid(reference))return false;
    if(previous && (!face.lip || !basis_valid(*previous) || !(error(actual,*previous)<.08f)))return false;
    // Keep faster valid native motion. A stale stock target can exceed
    // the residual budget even though body 8 consumed the prior command.
    if(!propose(face,p,v,actual,reference,seconds,available,target) &&
       !(previous && propose(face,p,v,actual,*previous,seconds,available,target)))return false;
    auto pair=supplied;
    std::copy(world.begin(),world.end(),pair.begin());
    Result report{};
    Targets result{};
    if(!bound_articulated_reference(pair,{},root,actual,limit,target,report,available,previous,valid) ||
       !rebase_articulated_targets(pair,{},target,result,valid))return false;
    std::copy_n(supplied.begin(),16,result.begin());
    const auto published=compose_basis(root,target);
    if(!basis_valid(published) || !(error(actual,published)<available))return false;
    for(unsigned k=0;k<3;++k)if(target[12+k]!=world[12+k])return false;
    replacement=result;
    publication={target,published};
    return true;
}
// Compare the exact memory we are about to replace, including opaque SIMD
// lanes. Arithmetic equality loses signed-zero changes and rejects any NaN
// payload even when unchanged. The independent basis checks remain in force.
template<std::size_t N>
bool identical_target(const std::array<float,N>& a,const std::array<float,N>& b) noexcept {
    return std::memcmp(a.data(),b.data(),N*sizeof(float))==0;
}
template<class Validate>
bool board(const Publication& expected,const Matrix& root,const Matrix& world,
        const Matrix& actual,const Matrix& prepared,const Matrix& reference,
        const Matrix& published,const Matrix& supplied,float available,Validate valid,
        Matrix& target) noexcept {
    using namespace game::orientation_target;
    Matrix result{};
    if(!identical_target(world,expected.world) || !same_basis(expected.reference,published) ||
       !same_basis(reference,published) || !(error(actual,reference)<available) ||
       !prepared_articulated_drive(root,world,{},actual,prepared,reference,supplied,
            available,result,valid))return false;
    // Preserve the board getter's own native translation and SIMD lanes.
    for(unsigned k=0;k<3;++k)result[12+k]=supplied[12+k];
    target=result;
    return true;
}
enum class Write { changed,applied,restored,restore_failed };
template<class Value,class Read,class Store>
Write replace(const Value& before,const Value& after,Read read,Store store) noexcept {
    Value check{};
    if(!read(check) || !identical_target(check,before))return Write::changed;
    if(store(after) && read(check) && identical_target(check,after))return Write::applied;
    return store(before) && read(check) && identical_target(check,before)?Write::restored:Write::restore_failed;
}
}
