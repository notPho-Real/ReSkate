#pragma once
#include <cstring>
#include "Engine/Game/Skater/native_control_state.h"
#include "Engine/Game/Abi/orientation_target.h"
#include "Engine/Game/World/surface_probe.h"

namespace dingosdk::landing_pitch {
using surface_probe::Vec;
using game::orientation_target::Matrix;
// A guided transfer owns the rider's path and the board's pitch until contact.
// The caller tunes it within these bounds; it grants no geometry or ownership.
// An arcade drop: from the top of a building to a ramp down the street. These
// only keep the numbers sane. The planner decides what can be reached.
inline constexpr float greatest_drop=60.f,greatest_travel=30.f,greatest_fall=45.f,greatest_speed=15.f;
struct Guide {
    bool on{};
    float lever{.70f};  // Board centre to native flight target, along board up.
    float gap{.12f};    // Board centre to the receiving wall at arrival.
    float settle{.12f}; // Seconds the finished pose is held before arrival.
    float rate{6.5f};   // Radians per second.
    float path{};       // Furthest the game's own flight path may cross past the lip, in metres. 0: as requested.
    bool brushes{true}; // A clean landing leaves out the ground's touch on his body (landing_brush.h).
    bool valid() const noexcept {
        return lever>=.3f && lever<=1.2f && gap>=.04f && gap<=.5f && settle>=0 && settle<=.4f && rate>=2 && rate<=7 &&
            (path==0 || (path>=.1f && path<=1.f));
    }
    bool operator==(const Guide&) const = default;
};
// A ride along a wall while airborne: how the rider hangs beside it, and the
// limits at which the game gets the rider back. It grants no geometry either.
struct Ride {
    bool on{};
    float lever{.70f};  // As in Guide.
    float gap{.16f};    // Board centre to the wall while riding.
    float lean{1.40f};  // Radians from upright.
    float rate{6.5f};   // Radians per second.
    float length{};     // Metres of measured wall ahead of the start.
    float floor{};      // Height of the ground below the ride.
    unsigned ms{};      // Longest ride.
    bool leave{};       // Go straight back to the game's own pose: a jump off the wall.
    bool free{};        // Only the start is ours; the game steers the board itself.
    bool valid() const noexcept {
        return lever>=.3f && lever<=1.2f && gap>=.08f && gap<=.5f && lean>=.05f && lean<=1.5708f && rate>=2 && rate<=9 &&
            length>=0 && length<=40 && std::isfinite(floor) && std::abs(floor)<=100000 && ms>=50 && ms<=3000;
    }
    bool operator==(const Ride&) const = default;
};
struct Face {
    Vec point{},normal{};
    surface_probe::Shape shape{};
    surface_probe::OwnerStamp owner{};
    bool lip{}; // Native horizontal witness and checked upper corridor.
    bool stall{}; // Derived from the native rail flip and its release history.
    float gravity{9.81f}; // Bound once from the submitted arc on the native side.
    Guide guide{};
    Ride ride{};
    bool steered() const noexcept {return guide.on || ride.on;}
    bool operator==(const Face&) const = default;
};
inline float horizontal(const Vec& v) noexcept {return std::hypot(v[0],v[2]);}
inline float along(const Vec& v,const Vec& n) noexcept {return v[0]*n[0]+v[2]*n[2];}
inline bool known(const Vec& v) noexcept {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
// The most a lip may lean back, as the height of its normal. The game's medium
// quarterpipe has .1305 just under its lip and was refused (AC224), and other
// maps bring their own. Only a guide turns to the wall's real slope: 65 degrees.
// A flatter lip is a bank, which has no transition to come down on.
inline constexpr float greatest_lean=.43f;
// A guide also owns the travel along the wall. A drop past a ramp's end lands
// further in, so the wall reaches past both wheels (AC274 acidend2 needed .82).
inline constexpr float greatest_shift=1.3f;
inline float lean(const Face& face) noexcept {return face.guide.on?greatest_lean:.12f;}
inline bool approaching(const Face& face,const Vec& p,const Vec& v,bool launching) noexcept {
    const auto& n=face.normal;
    if(!(face.gravity>=3 && face.gravity<=60) || !face.owner.value || !face.shape.world || face.shape.index==UINT32_MAX ||
       !known(p) || !known(v) ||
       !known(face.point) || !known(n) ||
       (face.lip?(n[1]<-.01f || n[1]>=lean(face)):(n[1]<.12f || n[1]>.86f)) ||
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
    if(!(speed>(tangent?.20f:.5f) && along(v,n)>.88f*speed*h && across<(launching && face.guide.on?greatest_shift:.8f)))return false;
    // A guide owns the travel, so the press may come at the lip or just past it.
    // Six Cavemans in AC210 were refused within .1 of it, a metre up.
    if(launching)return height>=.4f && height<(face.guide.on?greatest_drop:12) &&
        distance>(face.guide.on?-.65f:.15f) && distance<(face.guide.on?greatest_travel:12);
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
        return input && sequence==input && (face.lip || face.ride.on) && destination==face &&
            frame.valid && frame.owner.valid() && current.valid && current.owner==frame.owner &&
            frame.owner_generation && current.owner_generation==frame.owner_generation &&
            frame.state==201 && current.state==201 && frame.airborne && current.airborne &&
            !frame.contacts && !current.contacts && !frame.rail_family && !current.rail_family &&
            frame.airborne_episode && current.airborne_episode==frame.airborne_episode &&
            current.air_departure==frame.air_departure && frame.physics_step &&
            current.physics_step>frame.physics_step && current.physics_step-frame.physics_step==1 &&
            current.sampled_at>=frame.sampled_at && current.sampled_at-frame.sampled_at<=150 &&
            same_basis(reference,published) && basis_valid(measured) && error(measured,reference)<.08f;
    }
};
// AIR201 may change a wheel's velocity as soon as the reference is
// published, before consuming the separate board target. Prove this
// is the same sweep, not a second opportunity to acquire a receiver.
// This evidence applies only to pitch. The launch, lane, brake, axle
// and contact checks always use the raw observed positions/velocities.
struct PitchSweep {
    Vec start{},velocity{};
    Matrix measured{},commanded{};

    bool bounds(const Face& face,const Vec& p,const Vec& v,const Vec& carrier,
            const Matrix& end,float dt) const noexcept {
        using namespace game::orientation_target;
        if(!face.lip || face.stall || !known(start) || !known(v) || !known(velocity) ||
           !(dt>=.005f && dt<=.04f) || !basis_valid(measured) || !basis_valid(end) ||
           !approaching(face,start,velocity,false) || !approaching(face,p,carrier,false))return false;
        const auto& n=face.normal;
        const float h=horizontal(n);
        const auto lateral=[&](const Vec& d){return (d[0]*n[2]-d[2]*n[0])/h;};
        const auto pitch=[&](const Matrix& m){return std::atan2((m[4]*n[0]+m[6]*n[2])/h,m[5]);};
        const float angle=pitch(end)-pitch(measured);
        const float rate=angle/dt;
        const Vec to{face.point[0]-p[0],0,face.point[2]-p[2]};
        const Vec dv{v[0]-carrier[0],v[1]-carrier[1],v[2]-carrier[2]};
        // Bound swing by the same 95 cm lever used for the hip check.
        // Require forward pitch, not a roll, yaw or reversed trajectory.
        return rate>1 && rate<7.1f && angle>.90f*error(measured,end) &&
            p[1]-face.point[1]>.45f && along(to,n)>0 && std::abs(lateral(to))<.25f &&
            along(v,n)>-1.5f*h && std::abs(lateral(v))<.90f && std::abs(lateral(dv))<.40f &&
            std::hypot(dv[0],dv[1],dv[2])<.95f*rate && horizontal(v)<7 &&
            v[1]>=-12 && v[1]<=2.5f;
    }
    bool paired(const Face& face,const Vec& p,const Vec& v,const Matrix& actual,float dt) const noexcept {
        return p==start && game::orientation_target::same_basis(measured,actual) &&
            bounds(face,p,v,velocity,commanded,dt);
    }
    // Caller additionally requires PreviousDrive::follows. Check both
    // the wheel displacement and velocity against this single measured
    // pitch step. A gap, stalled response or lateral escape revokes it.
    bool next(const Face& face,const Vec& p,const Vec& v,const Matrix& actual,
              float dt,Vec& result) const noexcept {
        if(!game::orientation_target::basis_valid(commanded) ||
           !(game::orientation_target::error(actual,commanded)<.08f))return false;
        const Vec carrier{velocity[0],velocity[1]-face.gravity*dt,velocity[2]};
        if(!bounds(face,p,v,carrier,actual,dt))return false;
        const Vec delta{p[0]-start[0]-v[0]*dt,p[1]-start[1]-v[1]*dt,p[2]-start[2]-v[2]*dt};
        if(!(std::hypot(delta[0],delta[1],delta[2])<.5f*dt))return false;
        result=carrier;
        return true;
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
    // A board passing through vertical has no reliable horizontal nose
    // projection. On the near wall only, use its unchanged axle to keep
    // the stance. This cannot authorize a late roll or an upside-down deck.
    const auto rising=[&](const Matrix& m){
        return face.lip && p[1]-face.point[1]>.8f &&
            (face.point[0]-p[0])*x+(face.point[2]-p[2])*z>.15f &&
            m[5]>=-.06976f && m[5]<.13f && m[4]*x+m[6]*z<-.92f &&
            std::abs(m[9])>.97f && std::abs(m[1])<.15f && std::abs(m[0]*z-m[2]*x)>.92f;
    };
    const float heading=rising(actual)?actual[0]*z-actual[2]*x:actual[8]*x+actual[10]*z;
    const float sign=heading<0?-1.f:1.f;
    for(const auto* matrix:{&actual,&supplied}) {
        const auto& m=*matrix;
        if(rising(m)) {
            if(sign*(m[0]*z-m[2]*x)<.92f)return false;
        } else if(m[5]<(face.lip?.005f:.08f) || std::abs(m[1])>.5f ||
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
        // The submitted acceleration estimates lead time only. The trajectory and
        // the native spin constraints remain independently measured.
        const double fall=(std::sqrt(double(v[1])*v[1]+2.*face.gravity*drop)+v[1])/face.gravity;
        double remaining_time=fall-.10;
        if(face.lip && !face.stall) {
            // A fast crossing reaches the receiving plane before it falls
            // into the vertical brake window. Finish the pitch before the
            // earlier event. Leave one step for the paired command to be
            // consumed and one to observe the settled board. No extra spin.
            const double forward=double(v[0])*x+double(v[2])*z;
            const double distance=(double(face.point[0])-p[0])*x+(double(face.point[2])-p[2])*z;
            if(forward>.5 && distance>0)remaining_time=std::min(remaining_time,distance/forward-.10);
            remaining_time-=2.*seconds;
        }
        const double rate=std::clamp(physical/std::max(double(seconds),remaining_time),2.5,7.0);
        // A leading native drive already supplied part of the step.
        advance=std::max(0.,rate*seconds-(physical-angle));
    }
    // Crossing from just over 90 degrees uphill to 88 downhill can
    // make the shortest quaternion arc go through inversion. Aim through
    // the upright midpoint until the physical axle has unwound.
    auto next=desired;
    double remaining_step=angle;
    if(rising(start)){
        next[4]=0;next[5]=1;next[6]=0;
        next[8]=sign*x;next[9]=0;next[10]=sign*z;
        remaining_step=2*std::acos(std::clamp(quaternion(compose_basis(inverse_basis(start),next))[3],0.,1.));
    }
    Matrix turned{};
    Result report{};
    return interpolate(start,next,remaining_step>0?std::min(1.,advance/remaining_step):1.,turned) &&
        bound(actual,turned,available,out,report) && error(actual,out)<available;
}

// AIR201 composes the board reference from the local root and world
// motion target. The native solver then consumes a separate board target.
using Targets=std::array<float,48>;
// Diagnose rejection at the orientation boundary. Values are rotation
// residuals only. They never authorize an otherwise invalid transform.
struct ReferenceCheck {
    const char* stage{"read"};
    float input{},candidate{};
};
inline float basis_residual(const Matrix& m) noexcept {
    double worst=0;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<=i;++j){
        double value=0;
        for(unsigned k=0;k<3;++k)value+=double(m[4*i+k])*m[4*j+k];
        worst=std::max(worst,std::abs(value-(i==j?1.:0.)));
    }
    return static_cast<float>(worst);
}
struct Publication {
    Matrix world{},reference{};
};
template<class Validate>
bool prepare(const Face& face,const Vec& p,const Vec& v,const Matrix& root,const Matrix& actual,
        const Targets& supplied,float seconds,float limit,float available,Validate valid,
        Targets& replacement,Publication& publication,const Matrix* previous=nullptr,
        ReferenceCheck* check=nullptr) noexcept {
    using namespace game::orientation_target;
    Matrix world{},target{};
    std::copy_n(supplied.begin()+16,16,world.begin());
    if(check){check->stage="source";check->input=basis_residual(world);}
    if(!basis_valid(root) || !basis_valid(world) || !valid(root) || !valid(world))return false;
    auto reference=compose_basis(root,world);
    for(unsigned k=0;k<3;++k)reference[12+k]=world[12+k];
    if(check)check->stage="composed";
    if(!basis_valid(reference))return false;
    if(previous && (!face.lip || !basis_valid(*previous) || !(error(actual,*previous)<.08f)))return false;
    // Keep faster valid native motion. A stale stock target can exceed
    // the residual budget even though body 8 consumed the prior command.
    if(check)check->stage="proposal";
    if(!propose(face,p,v,actual,reference,seconds,available,target) &&
       !(previous && propose(face,p,v,actual,*previous,seconds,available,target)))return false;
    auto pair=supplied;
    std::copy(world.begin(),world.end(),pair.begin());
    Result report{};
    Targets result{};
    if(check)check->stage="bound";
    if(!bound_articulated_reference(pair,{},root,actual,limit,target,report,available,previous,valid))return false;
    if(check){check->candidate=basis_residual(target);check->stage="rotation";}
    if(face.lip && !face.stall) {
        // AIR201 may feed the last published world target into preparation.
        // The articulated correction includes W * transpose(W). Publishing
        // its float residual again compounds scale and shear on every step.
        // Project only a valid computed rotation back onto SO(3). Keep
        // translation, SIMD lanes and every source and inverse check intact.
        if(!basis_valid(target))return false;
        const auto rigid=rotation(quaternion(target));
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)target[4*i+j]=rigid[4*i+j];
    }
    if(check)check->stage="inverse";
    if(!rebase_articulated_targets(pair,{},target,result,valid))return false;
    std::copy_n(supplied.begin(),16,result.begin());
    if(check)check->stage="publication";
    const auto published=compose_basis(root,target);
    if(!basis_valid(published) || !(error(actual,published)<available))return false;
    for(unsigned k=0;k<3;++k)if(target[12+k]!=world[12+k])return false;
    replacement=result;
    publication={target,published};
    if(check)check->stage="accepted";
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
