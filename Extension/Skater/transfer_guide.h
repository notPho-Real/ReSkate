#pragma once
#include "landing_pitch.h"
#include <atomic>
#include <chrono>
#include <cstddef>
#include <span>
#include <string_view>
#include <thread>

// Spine Transfer and Acid Drop. AIR201 flies the rider's centre along its own
// arc and hangs the board one lever below it, along the board's up axis. To
// ride down a wall that centre must finish a lever outside the wall with the
// board turned to face it. Keep the native height, but for a small shift at the
// end of a fast drop. Own the travel across the lip and the pitch about it, one
// step at a time, until a wheel touches.
namespace dingosdk::transfer_guide {
using landing_pitch::Face;
using landing_pitch::Guide;
using landing_pitch::Matrix;
using landing_pitch::Targets;
using landing_pitch::Vec;
inline constexpr float rim=.10f;     // The verified wall point is this far below the lip.
inline constexpr float arrival=.35f; // Rider height above the lip when the pose must be ready.
inline constexpr unsigned longest_gap=6; // Steps a lost publication may last.
inline constexpr float ease=1.3f;    // Leave faster than average, arrive with little drift.
inline constexpr float early=.15f;   // Finish the travel this many seconds before arrival.
inline constexpr float below=0;      // Board centre this far under the lip: its tail is nearly past, so close on the wall.
inline constexpr float press=2.f;   // Closing speed. Late contact meets the curve with the nose still straight down.
// The rider spins the board about its own up axis with a shoulder button or the
// left stick, as in an ordinary flight. AC33 measured the native spin at 5.2 to
// 5.6 radians per second. That is too slow here: at 6.4 a full turn asked for a
// third of a second into a spine ended at 263 degrees (AC209). Close to the wall
// the angle counts: nearly straight, forwards or backwards, is straightened
// out. Anything else is a wipeout.
inline constexpr float spin_rate=8.f,spin_up=60.f,spin_down=60.f;
inline constexpr float spin_dead=.35f;               // Left stick, of full travel.
inline constexpr std::uint64_t spin_hold_ms=100;     // A shorter push only picks a trick.
inline constexpr float straight=.70f;                // Forty degrees.
inline constexpr float commit=.035f;                 // Seconds before arrival.
// The wheels meet the wall about .17 s after that. A rider still holding the spin
// keeps turning until then: AC247 stopped two full turns 47 and 77 degrees short
// and called them falls, with the time left to finish them.
inline constexpr float finish=.09f;                  // Seconds of that turn to count on.
inline constexpr float catch_up=.60f;                // Radians in the first step after a flip.
struct Section {
    Vec axis{};     // Horizontal, away from the receiving wall.
    float across{}; // Rider's centre past the wall.
    float side{};   // Rider's centre along the wall, from the verified point.
    float height{}; // Rider's centre above the lip.
};
inline bool section(const Face& face,const Vec& p,Section& out) noexcept {
    const float h=landing_pitch::horizontal(face.normal);
    if(!face.guide.on || !face.guide.valid() || !face.lip || !landing_pitch::known(face.point) ||
       !landing_pitch::known(face.normal) || !landing_pitch::known(p) || !(h>.90f && h<1.01f) ||
       !(face.gravity>=3 && face.gravity<=60))return false;
    out.axis={face.normal[0]/h,0,face.normal[2]/h};
    out.across=(p[0]-face.point[0])*out.axis[0]+(p[2]-face.point[2])*out.axis[2];
    out.side=(p[2]-face.point[2])*out.axis[0]-(p[0]-face.point[0])*out.axis[2];
    out.height=p[1]-face.point[1]-rim;
    return true;
}
inline float remaining(const Face& face,float height,float rise) noexcept {
    const float drop=height-arrival;
    if(drop<=0)return 0;
    return (rise+std::sqrt(rise*rise+2*face.gravity*drop))/face.gravity;
}
// Zero is upright. Minus a quarter turn hangs from the launch wall, plus a
// quarter turn rides down the receiver.
inline float pitch(const Matrix& m,const Vec& axis) noexcept {
    return std::atan2(m[4]*axis[0]+m[6]*axis[2],m[5]);
}
inline Matrix pose(const Vec& n,float angle,float stance) noexcept {
    const float s=std::sin(angle),c=std::cos(angle);
    Matrix m{};
    m[0]=stance*n[2];m[2]=-stance*n[0];
    m[4]=n[0]*s;m[5]=c;m[6]=n[2]*s;
    m[8]=stance*n[0]*c;m[9]=-stance*s;m[10]=stance*n[2]*c;
    m[15]=1;
    return m;
}
// The same pose with the board turned about its own up axis. Zero rides down
// the wall forwards, half a turn backwards. Left is positive.
inline Matrix pose_spun(const Vec& n,float angle,float heading) noexcept {
    auto m=pose(n,angle,1);
    const float s=std::sin(heading),c=std::cos(heading);
    for(unsigned k=0;k<3;++k) {
        const float side=m[k],along=m[8+k];
        m[k]=side*c-along*s;m[8+k]=along*c+side*s;
    }
    return m;
}
inline float heading(const Matrix& m,const Vec& n,float angle) noexcept {
    const auto flat=pose(n,angle,1);
    float side=0,along=0;
    for(unsigned k=0;k<3;++k){side+=m[8+k]*flat[k];along+=m[8+k]*flat[8+k];}
    return std::atan2(side,along);
}
// How far a heading is from the nearest one that rides away.
inline float crooked(float heading) noexcept {
    return std::remainder(heading,3.14159265f);
}
// At takeoff the game plans where this flight ends, and its animation leans the
// rider to that plan. For both moves it finds the deck: level ground, .13 to .23
// seconds early. The rider stayed upright, the body met the ramp first, and the
// animation gave up or bounced it off. With the ramp's lean and time in the plan
// all 23 drops and spines corrected in AC215-AC217 rode away, also with the time
// .15 late or .10 early, and with a slope from .03 to .74.
inline constexpr float lean_up=.74f,lean_out=.6726f;
inline constexpr float touch=1.2f;      // The wheels are loaded with the rider this far below the lip.
inline constexpr float spare=.03f;      // The lean stops when the planned time runs out.
struct Landing {
    Vec normal{};
    float duration{}; // Of the whole flight, on the game's own clock.
};
inline bool landing(const Face& face,float height,float rise,float elapsed,Landing& out) noexcept {
    const float h=landing_pitch::horizontal(face.normal);
    if(!(h>.5f && h<1.01f) || !std::isfinite(height) || !std::isfinite(rise) || !(std::abs(rise)<landing_pitch::greatest_fall) ||
       !(elapsed>=0 && elapsed<12) || !(face.gravity>=3 && face.gravity<=60))return false;
    const float drop=height+touch;
    const float left=drop>0?(rise+std::sqrt(rise*rise+2*face.gravity*drop))/face.gravity:0;
    if(!(left<8))return false;
    out={{lean_out*face.normal[0]/h,lean_up,lean_out*face.normal[2]/h},elapsed+left+spare};
    return true;
}
// The game follows its own flight path under the guide, and judges the landing by it.
// In 101 recorded roof drops its "trajectory targets vert" was false for every path
// that crossed the lip .24 to .29 m past it, true for .76 to .84, and false again for
// 1.3. The requested speed has a floor, so a start close to a high ramp overshoots.
// A guide can ask for its path to cross no further out than that (Guide::path).
// Only the path's speed out from the wall changes. The guide still owns the travel.
inline constexpr float path_gravity=9.8f; // The game's own, whatever the start measured.
inline Vec game_path(const Face& face,const Vec& p,const Vec& v) noexcept {
    const float h=landing_pitch::horizontal(face.normal);
    if(!face.guide.on || face.guide.path==0 || !face.lip || !(h>.5f && h<1.01f) ||
       !landing_pitch::known(face.point) || !landing_pitch::known(p) || !landing_pitch::known(v))return v;
    const float drop=p[1]-face.point[1]-rim;
    if(!(drop>0))return v;
    const float x=face.normal[0]/h,z=face.normal[2]/h;
    const float seconds=(v[1]+std::sqrt(v[1]*v[1]+2*path_gravity*drop))/path_gravity;
    const float left=(face.point[0]-p[0])*x+(face.point[2]-p[2])*z+face.guide.path;
    if(!(seconds>.05f))return v;
    // Never back towards the launch: a start already further out falls straight down.
    // Nor further out than requested: most low ramps are met before this already.
    const float change=std::min(std::max(left/seconds,0.f)-(v[0]*x+v[2]*z),0.f);
    return {v[0]+change*x,v[1],v[2]+change*z};
}
struct State {
    std::uint64_t sequence{},step{};
    Vec native{};      // Last untouched native target.
    Vec target{};      // Last commanded target.
    float across{},speed{},lever{};
    float side{},slide{};
    Matrix reference{};
    bool owned{};      // The last step's reference was published and consumed.
    float turn{};      // Spin speed, radians per second.
    bool spun{};       // The rider has turned the board in this flight.
    int verdict{};     // Close to the wall: 1 straight enough, -1 not.
    bool flip{};       // A flip played on the last step: `reference` is the target under it.
    // A trick or a long gap starts the path again, but the rider still spun.
    void restart(std::uint64_t pressed) noexcept {
        const bool kept=spun && sequence==pressed;
        *this={};sequence=pressed;spun=kept;
    }
};
struct Step {
    Vec target{};
    Matrix reference{};
    float time{},angle{},speed{},across{},lever{},side{},slide{};
    float heading{},turn{};
    bool spun{},bad{}; // `bad`: a touchdown now is a wipeout.
    int verdict{};
};
// The rider crouches and extends, so the lever is measured in flight. On a short
// hop the legs reach for the deck and hold the board .25 further away, just as
// it has to clear the lip. Follow that within two steps. Bound it around the
// caller's value: a trick pose must not move the goal.
inline float measured(const Face& face,const State& state,const Matrix& actual) noexcept {
    const float held=state.lever>0?state.lever:face.guide.lever;
    if(!state.step)return held;
    float seen=0;
    for(unsigned k=0;k<3;++k)seen+=(state.target[k]-actual[12+k])*actual[4+k];
    if(!landing_pitch::known(state.target) || !std::isfinite(seen) || std::abs(seen-face.guide.lever)>.45f)return held;
    return held+.5f*(std::clamp(seen,face.guide.lever-.15f,face.guide.lever+.30f)-held);
}
// A drop from a roof falls .8 in one step. On a low ramp, 2.1 tall, the wheels meet
// the slope about .4 to .55 under the lip (these heights are the native target's). A
// step that ends just short of that ends the next one 1.1 to 1.4 under, too little
// ramp is left to turn the fall, and the board loses half its speed on the flat. Five
// of 28 logged drops did (AC324, AC342, AC350) and at least four fell. The others
// touched .43 to .98 under and kept their speed. Which one it is depends only on when
// the steps fall, so shift the height a little over the last half second, until a step
// ends in that band. The 3 m ramp has room: 19 of 19 rode away from down to 1.77.
// A low ramp is an arc cut short of upright, so its lip already leans: .147 there and
// .13 on the medium one, against .035.
inline constexpr float low_ramp=.09f;
inline constexpr float touch_high=.56f,touch_low=.99f;
inline constexpr float touch_near=.66f,touch_far=.90f; // Where a shifted step ends.
inline constexpr float long_step=.50f;                 // Shorter steps cannot miss the band by much.
inline constexpr unsigned shift_steps=15;
inline constexpr float most_shift=.05f;                // In one step.
inline float step_shift(const Face& face,float height,float rise,float dt,float shift) noexcept {
    if(!(face.normal[1]>low_ramp))return shift;
    float end=height,fall=-rise*dt;
    unsigned left=0;
    while(end>-touch_high && left<=shift_steps) {fall+=face.gravity*dt*dt;end-=fall;++left;}
    if(!left || left>shift_steps || !(fall>long_step))return shift;
    float goal=0;
    if(end<-touch_low) {
        // Higher on that step, or low enough on the one before it, which may be this one.
        goal=-touch_far-end;
        const float sooner=-touch_near-(end+fall);
        const bool reached=shift-sooner<=most_shift*static_cast<float>(left)+.001f;
        if(reached && (shift<0 || (!(shift>0) && -sooner<goal)))goal=sooner;
    }
    return shift+std::clamp((goal-shift)/static_cast<float>(left),-most_shift,most_shift);
}
// Advance one physics step. `launch` is only used before two native targets
// have been seen. Nothing here writes memory or decides whether it may be used.
inline bool advance(const Face& face,const State& state,const Vec& native,const Vec& launch,
        const Matrix& actual,float dt,Step& out,unsigned steps=1,float spin=0,bool flipping=false) noexcept {
    using namespace game::orientation_target;
    Section now{};
    if(!std::isfinite(spin) || std::abs(spin)>1 || !section(face,native,now) || !(dt>=.005f && dt<=.04f) || !basis_valid(actual) ||
       !landing_pitch::known(launch) || !steps || steps>longest_gap)return false;
    const bool first=!state.step;
    const auto& n=now.axis;
    const float rise=first?launch[1]:(native[1]-state.native[1])/(dt*static_cast<float>(steps));
    if(!(std::abs(rise)<landing_pitch::greatest_fall))return false;
    const float time=remaining(face,now.height,rise);
    const float along=launch[0]*n[0]+launch[2]*n[2];
    // A flip turns the board under the rider, so its up axis shows no lever.
    const float lever=flipping?(state.lever>0?state.lever:face.guide.lever):measured(face,state,actual);
    const Matrix& from=state.owned?state.reference:actual;
    const float angle=pitch(state.flip?state.reference:from,n);
    const float end=std::acos(std::max(face.normal[1],.0348995f));
    // Sideways speed from an angled launch would carry on to the ramp's end.
    // Only the verified point is known to have a wall below it.
    float across=now.across,speed=along,side=now.side,slide=launch[2]*n[0]-launch[0]*n[2];
    float shift=0;
    if(!first) {
        // The last target still carries the shift, so nothing else has to keep it.
        shift=step_shift(face,now.height,rise,dt,state.target[1]-state.native[1]);
        const float span=dt*static_cast<float>(steps);
        const bool landing=time<=0 && angle>end-.136f && now.height+shift-lever*std::cos(angle)<-below;
        const float wanted=landing?std::clamp((lever-state.across)/.10f,-press,0.f):
            std::clamp(ease*(face.guide.gap+lever-state.across)/std::max(time-early,2*dt),-.5f,landing_pitch::greatest_speed);
        speed=state.speed+std::clamp(wanted-state.speed,-40*dt,25*dt);
        across=state.across+speed*span;
        const float line=std::clamp(-ease*state.side/std::max(time,.15f),-2.f,2.f);
        slide=state.slide+std::clamp(line-state.slide,-12*dt,12*dt);
        side=state.side+slide*span;
    }
    out.target=native;
    out.target[0]+=(across-now.across)*n[0]-(side-now.side)*n[2];
    out.target[1]+=shift;
    out.target[2]+=(across-now.across)*n[2]+(side-now.side)*n[0];
    // A board that has rolled past the launch wall has no safe way round.
    if(!(angle>-2.36f && angle<2.36f))return false;
    const float s=std::sin(angle),c=std::cos(angle);
    const float facing=(from[8]*n[0]+from[10]*n[2])*c-from[9]*s;
    const float stance=facing<0?-1.f:1.f;
    const float turn=(end-angle)/std::max(time-face.guide.settle,2*dt);
    const float next=angle+std::clamp(turn,-face.guide.rate,face.guide.rate)*dt;
    out.heading=heading(from,n,angle);
    out.turn=0;out.verdict=state.verdict;out.spun=state.spun || spin!=0;
    if(out.spun) {
        const float left=crooked(out.heading);
        if(!out.verdict && time<=commit) {
            // Towards straight only. A turn that has gone past it is not turned back.
            const bool closing=spin!=0 && spin*state.turn>0 && left*state.turn<0;
            const float at_wheels=std::abs(left)-(closing?std::min(std::abs(state.turn),spin_rate)*finish:0);
            out.verdict=at_wheels<=straight?1:-1;
        }
        if(!out.verdict) {
            const float goal=spin*spin_rate,change=(spin!=0?spin_up:spin_down)*dt;
            out.turn=state.turn+std::clamp(goal-state.turn,-change,change);
        } else if(out.verdict>0) {
            const float most=std::max(face.guide.rate,std::min(std::abs(state.turn),spin_rate));
            out.turn=std::clamp(-left/dt,-most,most);
        }
        out.heading+=out.turn*dt;
        out.bad=std::abs(crooked(out.heading))>straight;
    } else out.bad=false;
    const auto wanted=out.spun?pose_spun(n,next,out.heading):pose(n,next,stance);
    const float gap=error(from,wanted),most=state.flip && !flipping?catch_up:(face.guide.rate+std::abs(out.turn))*dt;
    if(!std::isfinite(gap) || !interpolate(from,wanted,gap>most?most/gap:1.,out.reference))return false;
    out.time=time;out.angle=next;out.speed=speed;out.across=across;out.lever=lever;out.side=side;out.slide=slide;
    return true;
}
// Same native publication as the pitch-only landing, with an owned position.
template<class Validate>
bool prepare(const Step& step,const Matrix& root,const Matrix& actual,const Targets& supplied,
        float limit,float available,const Matrix* previous,Validate valid,
        Targets& replacement,landing_pitch::Publication& publication) noexcept {
    using namespace game::orientation_target;
    Matrix world{},target=step.reference;
    std::copy_n(supplied.begin()+16,16,world.begin());
    if(!basis_valid(root) || !basis_valid(world) || !valid(root) || !valid(world))return false;
    for(unsigned k=0;k<3;++k)target[12+k]=step.target[k];
    target[15]=world[15];
    auto pair=supplied;
    std::copy(world.begin(),world.end(),pair.begin());
    Result report{};
    Targets result{};
    if(!bound_articulated_reference(pair,{},root,actual,limit,target,report,available,previous,valid) ||
       !basis_valid(target))return false;
    const auto rigid=rotation(quaternion(target));
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)target[4*i+j]=rigid[4*i+j];
    if(!rebase_articulated_targets(pair,{},target,result,valid))return false;
    std::copy_n(supplied.begin(),16,result.begin());
    const auto published=compose_basis(root,target);
    if(!basis_valid(published) || !(error(actual,published)<available))return false;
    replacement=result;
    publication={target,published};
    return true;
}
// A flip lives in the board's place under the rider (`root`), and the game keeps
// turning it on top of whatever this target says. Leaving the target alone for
// its fourteen steps dropped the rider onto the lip (AC208, eight runs), so own
// the travel and the pitch under the flip. The game's own limit on one step
// still counts for both together: hold the last pitch if they pass it.
template<class Validate>
bool prepare_flip(const Step& step,const Matrix& held,const Matrix& root,const Matrix& actual,
        const Targets& supplied,float limit,Validate valid,
        Targets& replacement,landing_pitch::Publication& publication) noexcept {
    using namespace game::orientation_target;
    Matrix world{};
    std::copy_n(supplied.begin()+16,16,world.begin());
    if(!basis_valid(root) || !basis_valid(world) || !basis_valid(actual) || !valid(root) || !valid(world))return false;
    for(const auto* pose:{&step.reference,&held}) {
        if(!basis_valid(*pose))continue;
        auto target=*pose;
        for(unsigned k=0;k<3;++k)target[12+k]=step.target[k];
        target[3]=target[7]=target[11]=0;target[15]=world[15];
        const auto published=compose_basis(root,target);
        if(!basis_valid(published) || !(error(actual,published)<limit))continue;
        Targets result{};
        if(!rebase_articulated_targets(supplied,{},target,result,valid))return false;
        std::copy_n(supplied.begin(),16,result.begin());
        replacement=result;
        publication={target,published};
        return true;
    }
    return false;
}
// While riding, the rider's heading copies the board reference of the step
// before. In the air it does not, so after riding down a wall it is still level
// at touchdown. The first ground target is built from it, stands the board up,
// and fails the native angle check. Keep the reference that the board already
// has until the heading has followed it, then leave the ground target alone.
// Another reader can hold the motion lock as a guided step arrives, and a
// guided step should not be lost to it. Wait a moment, never openly.
inline constexpr std::chrono::milliseconds longest_wait{3};
template<class Attempt>
bool take_turn(Attempt attempt,std::chrono::milliseconds longest=longest_wait) noexcept {
    if(attempt())return true;
    const auto until=std::chrono::steady_clock::now()+longest;
    do {
        std::this_thread::yield();
        if(attempt())return true;
    } while(std::chrono::steady_clock::now()<until);
    return false;
}
inline constexpr unsigned longest_settle=8;          // Ground steps.
inline constexpr std::uint64_t longest_settle_ms=350;
inline constexpr std::uint64_t settle_gap_ms=150;    // Between two of our targets, as State::observe allows between steps.
inline constexpr float native_ready=.45f;            // Ordinary riding stays under .2 radians.
// The game's animation can ask for a wipeout by itself. In AC198-AC201 it did
// so in 6 of 25 guided drops, one or two steps after touchdowns that matched the
// good ones in speed, place and angle, with no bail cause on record. Keeping
// the ramp contact from it did not help (AC201). Name the landing that No Bail's
// filters protect: one skater, from its first ground step, for a bounded time.
inline constexpr std::uint64_t shield_gap_ms=300;    // After our last target.
inline constexpr std::uint64_t longest_shield_ms=750;
// A Revert swings the rider's arms and legs close to the ramp and to each other for
// about 0.6 s, after the shield has lapsed. In AC246 spinefull1 the right arm brushed a
// shin half a second after touchdown and the game called it a fall, with the wheels
// down and the turn two thirds done. A brushed limb ends no Revert in the games this
// mechanic comes from. A hit to the pelvis, spine or head still does, and so does
// every other cause.
inline constexpr std::uint64_t longest_limb_ms=1300; // From touchdown: a late press and its turn.
inline bool limb_brush(std::span<const std::uint8_t> causes,std::size_t body_impact,
        std::span<const float> impacts,std::size_t trunk) noexcept {
    if(body_impact>=causes.size() || causes[body_impact]!=1 || trunk>=impacts.size())return false;
    for(std::size_t i=0;i<causes.size();++i)if(i!=body_impact && causes[i])return false;
    bool limb=false;
    for(std::size_t i=0;i<impacts.size();++i) {
        if(!std::isfinite(impacts[i]) || impacts[i]<0 || (i<trunk && impacts[i]>0))return false;
        limb=limb || impacts[i]>0;
    }
    return limb;
}
// A hard touchdown asks for its wipeout on the last step in the air, before the
// first ground step can raise the shield (AC220 and AC221: 15.5 and 23.8 m/s).
// A drop from a building onto a ramp is no fall, so cover the last steps too.
// Neither a crooked board, an unfinished flip nor a held grab gets this.
inline constexpr float brace=.10f;                   // Seconds before arrival.
inline bool braced(const Step& step,bool flipping,bool grabbing=false) noexcept {
    return step.time<=brace && !step.bad && step.verdict>=0 && !flipping && !grabbing;
}
class LandingShield {
public:
    void raise(std::uintptr_t core,std::uint64_t sequence,std::uint64_t now) noexcept {
        if(!core || !sequence)return;
        if(sequence!=sequence_.load(std::memory_order_relaxed) || core!=core_.load(std::memory_order_relaxed)) {
            core_.store(0,std::memory_order_release);
            last_.store(now+longest_shield_ms,std::memory_order_relaxed);
            limbs_.store(now+longest_limb_ms,std::memory_order_relaxed);
            sequence_.store(sequence,std::memory_order_relaxed);
        }
        until_.store(std::min(now+shield_gap_ms,last_.load(std::memory_order_relaxed)),std::memory_order_relaxed);
        core_.store(core,std::memory_order_release);
    }
    // The guided landing's sequence, or zero when this skater has none.
    std::uint64_t covers(std::uintptr_t core,std::uint64_t now) const noexcept {
        if(!core || core_.load(std::memory_order_acquire)!=core || now>=until_.load(std::memory_order_relaxed))return 0;
        return sequence_.load(std::memory_order_relaxed);
    }
    // The same landing, for as long as its Revert may take: only limb_brush counts here.
    std::uint64_t covers_limbs(std::uintptr_t core,std::uint64_t now) const noexcept {
        if(!core || core_.load(std::memory_order_acquire)!=core || now>=limbs_.load(std::memory_order_relaxed))return 0;
        return sequence_.load(std::memory_order_relaxed);
    }
    // Whether any landing is that recent: a cheap look before the owner is checked.
    bool limbs_open(std::uint64_t now) const noexcept {
        return core_.load(std::memory_order_acquire) && now<limbs_.load(std::memory_order_relaxed);
    }
    // The animation's wipeout comes with a request to step off the board, and the
    // game's state choice reads that one first (AC202 acidlink2: the wipeout was
    // cancelled, the rider left the board all the same). Refuse it as well, from
    // the first step that carries both. A step off by itself stays the player's.
    bool refuses_dismount(std::uint64_t sequence,bool wipeout,bool dismount) noexcept {
        if(!sequence)return false;
        if(wipeout && dismount)fall_.store(sequence,std::memory_order_relaxed);
        return dismount && fall_.load(std::memory_order_relaxed)==sequence;
    }
    void drop() noexcept {until_.store(0,std::memory_order_relaxed);limbs_.store(0,std::memory_order_relaxed);core_.store(0,std::memory_order_release);}
private:
    std::atomic<std::uintptr_t> core_{};
    std::atomic<std::uint64_t> sequence_{},until_{},last_{},limbs_{},fall_{};
};
inline LandingShield& landing_shield() noexcept {static LandingShield value;return value;}
// A transfer may be asked for at any point in the air. One slow frame must
// not spend the press: a guided start may use a later step of the same flight.
inline constexpr std::uint64_t press_window_ms=400;
// A press at the edge of a roof finds the ramp below, but the way down still
// meets that edge. It may wait this long for the rider to be clear of it.
inline constexpr std::uint64_t blocked_press_ms=1500;
// The longest crossing the guide stays with. A fall of greatest_drop after a high
// jump takes 4 s. AC255 fell 26 m in 2.44 s, and the guide, which then stopped at
// 2.4, let go one step before the wheels met the ramp.
inline constexpr std::uint64_t longest_flight_ms=4500;
// Players press on the way up the ramp as well. Such a press keeps its place
// until the wheels leave, inside the same window.
inline constexpr std::uint64_t early_press_ms=250;
// A rider who jumps off a roof on foot presses while the board is still in their
// hands. Catching it takes about 0.3 s, and the flight begins with that catch.
inline constexpr std::uint64_t foot_press_ms=500;
inline constexpr unsigned longest_tries=3;
// Refusals that were decided before anything was written to the skater.
inline bool retryable(std::string_view reason) noexcept {
    return reason=="deadline" || reason=="velocity_changed" || reason=="position_changed" ||
        reason=="cadence_changed" || reason=="source_age";
}
enum class Settle {native,hold,refused};
inline Settle settle(const Matrix& actual,const Matrix& native,const Matrix& preceding,
        float limit,Matrix& out) noexcept {
    using namespace game::orientation_target;
    if(!basis_valid(actual) || !basis_valid(native) || !basis_valid(preceding) ||
       !std::isfinite(limit) || !(limit>0) || !(error(actual,preceding)<limit))return Settle::refused;
    if(error(actual,native)<std::min(native_ready,.6f*limit))return Settle::native;
    // The wheels turn the board through the curve, so follow it.
    return interpolate(preceding,actual,.5,out)?Settle::hold:Settle::refused;
}
}
