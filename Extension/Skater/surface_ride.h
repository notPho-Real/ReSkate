#pragma once
#include "transfer_guide.h"

// Ride along a wall in the air. AIR201 still flies the rider's centre along its
// own arc, so the height and the travel along the wall stay native. This owns
// only the distance to the wall and the board's orientation: the rider leans
// out, the wheels face the wall and never quite touch it, because a contact
// would end the flight. It then hands both back to the game before the ground.
namespace dingosdk::surface_ride {
using landing_pitch::Face;
using landing_pitch::Matrix;
using landing_pitch::Ride;
using landing_pitch::Vec;
using transfer_guide::Step;
inline constexpr float quarter=1.5707963f;
inline constexpr float beside=.40f;       // Closest an upright rider's centre comes to the wall.
inline constexpr float closing=4.f;       // Greatest speed towards or away from the wall.
inline constexpr float stands=.10f;       // Board centre above the ground when the wheels are down.
inline constexpr float ready=.10f;        // Seconds to stand upright before a landing or the wall's end.
inline constexpr float longest_leave=.60f;
inline constexpr float greatest_start=1.60f; // Rider's centre from the wall at the start.
struct Wall {
    Vec out{},along{}; // Horizontal: away from the wall, and to the left of that.
    float across{};    // Rider's centre from the wall.
};
inline bool wall(const Face& face,const Vec& p,Wall& result) noexcept {
    const float h=landing_pitch::horizontal(face.normal);
    if(!face.ride.on || !face.ride.valid() || !landing_pitch::known(face.point) || !landing_pitch::known(face.normal) ||
       !landing_pitch::known(p) || !(h>.90f && h<1.01f) || !(face.gravity>=3 && face.gravity<=60))return false;
    result.out={face.normal[0]/h,0,face.normal[2]/h};
    result.along={result.out[2],0,-result.out[0]};
    // Measured level: a leaning wall is nearer or farther at another height.
    result.across=landing_pitch::along({p[0]-face.point[0],0,p[2]-face.point[2]},result.out)+
        (p[1]-face.point[1])*face.normal[1]/h;
    return true;
}
struct State {
    std::uint64_t sequence{},step{};
    Vec native{},target{},start{};
    float native_across{},across{},speed{},lever{},elapsed{},left{};
    float pace{},slow{1}; // Speed along the wall at the start; steps that one target has lasted lately.
    bool leaving{},flip{};
    Matrix reference{};
    bool owned{}; // The last step's reference was published and consumed.
    // A second motion on the same wall takes over from the pose of the first.
    void begin(std::uint64_t pressed,const Ride& ride) noexcept {
        sequence=pressed;elapsed=left=pace=0;slow=1;leaving=ride.leave;start={};owned=false;
    }
    void lose() noexcept {
        const auto pressed=sequence;const auto from=start;const float spent=elapsed,gone=left,began=pace,late=slow;const bool ends=leaving;
        *this={};sequence=pressed;start=from;elapsed=spent;left=gone;pace=began;slow=late;leaving=ends;
    }
};
// A start may be asked for from the side only: near the wall, on its open side.
// `p` is the measured root, a wheel. In a lean it is .13 from the wall.
inline bool startable(const Face& face,const Vec& p) noexcept {
    Wall now{};
    return wall(face,p,now) && now.across>.05f && now.across<greatest_start;
}
// How far out the rider's centre must be for every wheel to clear the wall at
// this lean. `nose` is the reach of a board that is not yet parallel to it.
inline constexpr float deep=.09f,half_width=.11f,half_length=.40f,spare=.05f;
// The board does not hang straight under the point we steer: in 31 recorded
// drops its centre sat .11 to .13 to one side and .10 to .12 along it. The side
// follows the stance, so allow for either.
inline constexpr float aside=.13f,fore=.12f;
inline float needed(float lean,float lever,float nose,float slope) noexcept {
    return (lever+deep)*std::sin(lean)+(half_width+aside)*std::abs(std::cos(lean))+nose+(lever+deep)*std::cos(lean)*std::max(slope,0.f)+spare;
}
inline float falling(float height,float rise,float gravity) noexcept {
    return height>0?(rise+std::sqrt(rise*rise+2*gravity*height))/gravity:0.f;
}
inline float measured(const Face& face,const State& state,const Matrix& actual) noexcept {
    const float held=state.lever>0?state.lever:face.ride.lever;
    if(!state.step)return held;
    float seen=0;
    for(unsigned k=0;k<3;++k)seen+=(state.target[k]-actual[12+k])*actual[4+k];
    if(!landing_pitch::known(state.target) || !std::isfinite(seen) || std::abs(seen-face.ride.lever)>.45f)return held;
    return held+.5f*(std::clamp(seen,face.ride.lever-.15f,face.ride.lever+.30f)-held);
}
// The last steps before the ground, upright on the way out of a ride. The game's
// animation may ask for a wipeout by itself there (transfer_guide.h).
// A ride lets go up to this long before the ground, and the shield outlives it by .3 s.
inline constexpr float level=.35f,soon=.25f;
inline bool braced(bool leaving,const Step& step,bool flipping,bool grabbing) noexcept {
    return leaving && std::abs(step.angle)<level && step.time<=soon && !flipping && !grabbing;
}
enum class Advance {refused,rides,done};
// One physics step. `stock` is the game's own reference for this step. Nothing
// here writes memory or decides whether it may be used. The caller keeps the new
// state, with this step's number in it, only once the target has been published.
inline Advance advance(const Face& face,State& state,const Vec& native,const Vec& velocity,const Matrix& actual,
        const Matrix& stock,float dt,unsigned steps,bool trick,bool flipping,Step& out) noexcept {
    using namespace game::orientation_target;
    Wall now{};
    if(!wall(face,native,now) || !landing_pitch::known(velocity) || !basis_valid(actual) || !(dt>=.005f && dt<=.04f) ||
       !steps || steps>transfer_guide::longest_gap)return Advance::refused;
    const bool first=!state.step;
    const float span=dt*static_cast<float>(first?1:steps);
    const float rise=first?velocity[1]:(native[1]-state.native[1])/span;
    if(!(std::abs(rise)<landing_pitch::greatest_fall))return Advance::refused;
    if(!state.elapsed)state.start=native;
    const Matrix& from=(state.owned || state.flip)?state.reference:actual;
    const float angle=transfer_guide::pitch(from,now.out);
    if(!(angle>-1.3f && angle<2.2f))return Advance::refused;
    const float lever=flipping?(state.lever>0?state.lever:face.ride.lever):measured(face,state,actual);
    const float pace=std::abs(landing_pitch::along(velocity,now.along));
    const Vec gone{native[0]-state.start[0],0,native[2]-state.start[2]};
    const float travelled=std::abs(landing_pitch::along(gone,now.along));
    // A target that is published every other step turns the board half as fast.
    const float slow=std::max(static_cast<float>(steps),state.slow+.2f*(static_cast<float>(steps)-state.slow));
    const float upright=(std::max(angle,0.f)/face.ride.rate+ready)*slow;
    const float began=state.pace>0?state.pace:pace;
    const bool stopped=pace<.4f*began; // Something the rays did not see.
    const float landing=falling(native[1]-face.ride.floor-lever-stands,rise,face.gravity);
    const float elapsed=state.elapsed+span;
    const bool leaving=state.leaving || trick || stopped || landing<=upright || elapsed*1000>=static_cast<float>(face.ride.ms) ||
        travelled+pace*upright>=face.ride.length;
    const float left=leaving?state.left+span:0;
    // Whichever end of the board leads keeps leading.
    const float side=landing_pitch::along({from[8],0,from[10]},now.along)<0?-1.f:1.f;
    const auto flat=transfer_guide::pose_spun(now.out,0,side*quarter);
    auto wanted=flat;
    const float slope=face.normal[1]/landing_pitch::horizontal(face.normal);
    const float nose=(half_length+fore)*std::abs(from[8]*now.out[0]+from[10]*now.out[2]);
    float across=now.across,speed=std::clamp(landing_pitch::along(velocity,now.out),-closing,closing);
    if(!first){across=state.across;speed=state.speed;}
    else {
        // After a lost step the rider is where the board is, not on the stock arc.
        Wall board{};
        if(!wall(face,{actual[12],actual[13],actual[14]},board))return Advance::refused;
        const float centre=board.across+lever*(std::sin(angle)+std::cos(angle)*slope);
        if(std::abs(centre-across)>.25f && std::abs(centre-across)<2.f)across=centre;
    }
    const float lean=std::clamp(face.ride.lean-std::asin(std::clamp(face.normal[1],-.5f,.5f)),0.f,quarter);
    if(!leaving) {
        // Lean only as far as the wheels have room for. The rider moves out meanwhile.
        float most=0;
        while(most<lean && needed(most+.05f,lever,nose,slope)<=across)most+=.05f;
        wanted=transfer_guide::pose_spun(now.out,std::min(most,lean),side*quarter);
    }
    // The game's own pose is level and turned for its landing. End on that one,
    // unless it only repeats the lean of our last target.
    else if(basis_valid(stock) && stock[5]>.975f && error(from,stock)<2.2)wanted=stock;
    const double gap=error(from,wanted),most=double(face.ride.rate)*dt;
    if(!std::isfinite(gap) || !interpolate(from,wanted,gap>most?most/gap:1.,out.reference))return Advance::refused;
    const float next=transfer_guide::pitch(out.reference,now.out);
    float goal=0;
    const float drift=first?speed:(now.across-state.native_across)/span;
    float aim=0;
    const float room=std::max(needed(std::max(next,0.f),lever,nose,slope),beside);
    if(leaving) {
        goal=std::max(now.across,room);
        aim=std::clamp(drift,-closing,2*closing)+std::clamp((goal-across-drift*span)/.12f,-3.f,3.f);
        if(across<=room)aim=std::max(aim,0.f);
    } else {
        goal=std::max({face.ride.gap+lever*std::sin(lean),needed(lean,lever,0,slope)+.02f,room});
        aim=std::clamp((goal-across)/.10f,-closing,closing);
    }
    speed+=std::clamp(aim-speed,-60*span,60*span);
    across+=speed*span;
    out.target=native;
    out.target[0]+=(across-now.across)*now.out[0];
    out.target[2]+=(across-now.across)*now.out[2];
    out.time=landing;out.angle=next;out.across=across;out.speed=speed;out.lever=lever;
    out.side=travelled;out.heading=side*quarter;
    if(leaving && ((from[5]>.97f && gap<.12 && std::abs(goal-across)<.04f) || left>longest_leave))return Advance::done;
    state.native=native;state.target=out.target;state.native_across=now.across;state.across=across;state.speed=speed;
    state.lever=lever;state.elapsed=elapsed;state.left=left;state.leaving=leaving;state.pace=began;state.slow=slow;
    return Advance::rides;
}
}
