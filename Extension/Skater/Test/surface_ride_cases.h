#pragma once
// Built into control_program_tests, as transfer_guide_cases.h is.
#include "Extension/Skater/surface_ride.h"
#include <cstdio>
namespace surface_ride_cases {
using namespace dingosdk;
namespace r=surface_ride;
namespace g=transfer_guide;
static int failed;
static void check(bool ok,const char* what){if(!ok){++failed;std::printf("FAIL ride: %s\n",what);}}
// A wall along x, its open side towards +z, `slope` as the height of its normal.
static landing_pitch::Face wall(float slope=0){
    landing_pitch::Face f;f.point={10,2,-5};f.normal={0,slope,std::sqrt(1-slope*slope)};f.gravity=9.81f;
    f.ride={true,.70f,.16f,1.40f,6.5f,12,0,1500,false};return f;
}
struct Start {
    float beside{.9f},height{1.15f},along{6},up{4},out{},yaw{.45f},lever{.70f},dt{1.f/60};
    float slope{},floor{},length{12};unsigned ms{1500};bool backwards{},leave{},level_stock{true};
    int trick{-1},lost{-1},skip{1},blocked{-1};
    float aside{},fore{},lean{1.40f};
};
struct Ride {
    float wheels{9},body{9},lean{},rate{},seconds{},travelled{},height{},end_up{},end_offset{},vertical{},jump{};
    bool done{},landed{},refused{};
};
// Every wheel, a hand under the deck and to its sides, against the wall plane.
static float nearest(const landing_pitch::Face& f,const landing_pitch::Matrix& m,float down){
    float best=9;
    for(float side:{-.11f,.11f})for(float end:{-.40f,.40f}){
        float d=0;
        for(unsigned k=0;k<3;++k)d+=f.normal[k]*(m[12+k]+side*m[k]-down*m[4+k]+end*m[8+k]-f.point[k]);
        best=std::min(best,d);
    }
    return best;
}
static Ride fly(const Start& s){
    auto face=wall(s.slope);face.ride.floor=s.floor;face.ride.length=s.length;face.ride.ms=s.ms;face.ride.leave=s.leave;face.ride.lean=s.lean;
    g::Vec p{10,s.height,-5+s.beside},v{s.along,s.up,s.out};
    const g::Vec n{0,0,1};
    const float facing=(s.along<0?-1.f:1.f)*(s.backwards?-1.f:1.f);
    auto actual=g::pose_spun(n,0,facing*(1.5708f+s.yaw));
    const auto stock_level=g::pose_spun(n,0,facing*1.45f);
    const auto place=[&s](landing_pitch::Matrix& m,const g::Vec& at){
        for(unsigned k=0;k<3;++k)m[12+k]=at[k]-s.lever*m[4+k]-s.aside*m[k]-s.fore*m[8+k];
    };
    place(actual,p);
    r::State state{};state.begin(1,face.ride);
    Ride out{};g::Vec last=p;
    for(int i=0;i<400;++i){
        for(unsigned k=0;k<3;++k)p[k]+=v[k]*s.dt;
        v[1]-=9.81f*s.dt;
        if(i==s.blocked)v[0]=0;
        // Nothing of ours is published in the steps between: the board stays as it was.
        if(s.skip>1 && i%s.skip){for(unsigned k=0;k<3;++k)actual[12+k]+=v[k]*s.dt;out.seconds+=s.dt;continue;}
        if(i==s.lost){state.lose();}
        auto next=state;g::Step step{};
        const auto& stock=s.level_stock?stock_level:actual;
        const auto result=r::advance(face,next,p,v,actual,stock,s.dt,static_cast<unsigned>(s.skip),s.trick>=0 && i>=s.trick,false,step);
        out.seconds+=s.dt;out.height=p[1];
        if(result==r::Advance::refused){out.refused=true;return out;}
        if(result==r::Advance::done){
            out.done=true;out.end_up=actual[5];out.end_offset=std::abs(actual[14]+s.lever*actual[6]-p[2]);return out;
        }
        out.rate=std::max(out.rate,float(game::orientation_target::error(actual,step.reference))/(s.dt*float(s.skip)));
        out.jump=std::max(out.jump,std::hypot(step.target[0]-last[0]-v[0]*s.dt,step.target[2]-last[2]-v[2]*s.dt));last=step.target;
        actual=step.reference;place(actual,step.target);
        out.wheels=std::min(out.wheels,nearest(face,actual,.09f));
        out.body=std::min(out.body,step.across);
        out.lean=std::max(out.lean,step.angle);out.travelled=step.side;
        out.vertical=std::max(out.vertical,std::abs(step.target[1]-p[1])+std::abs(step.target[0]-p[0]));
        next.step=std::uint64_t(i+1);next.reference=step.reference;next.owned=true;state=next;
        if(actual[13]-.09f<=s.floor){out.landed=true;out.end_up=actual[5];return out;}
    }
    return out;
}
static bool safe(const Ride& x){return (x.done || x.landed) && !x.refused && x.wheels>.015f && x.body>.34f && x.rate<9.05f && x.end_up>.96f;}
static void shapes(){
    for(float along:{-9.f,-4.f,4.f,9.f})for(bool back:{false,true})for(float beside:{.5f,.75f,1.f,1.4f})
        for(float dt:{1.f/60,1.f/30})for(float lever:{.60f,.70f,.80f}){
        Start s;s.along=along;s.backwards=back;s.beside=beside;s.dt=dt;s.lever=lever;
        const auto x=fly(s);
        const bool good=safe(x) && x.lean>1.3f && x.vertical<.0001f;
        if(!good)std::printf("ride along %.0f back %d beside %.2f dt %.3f lever %.2f: wheels %.3f body %.2f lean %.2f rate %.1f up %.2f t %.2f h %.2f done %d\n",
            along,back,beside,dt,lever,x.wheels,x.body,x.lean,x.rate,x.end_up,x.seconds,x.height,x.done);
        check(good,"leans out, never touches the wall and stands up before the ground");
    }
    const auto x=fly({});
    std::printf("ride: %.2f s, %.1f m, lean %.0f degrees, wheels %.3f from the wall\n",x.seconds,x.travelled,x.lean*57.3f,x.wheels);
}
static void ends(){
    Start s;s.length=2;
    auto x=fly(s);check(safe(x) && x.travelled<2.6f,"ends with the wall");
    s={};s.ms=300;x=fly(s);check(safe(x) && x.seconds<.75f,"ends with its time");
    s={};s.trick=15;x=fly(s);check(safe(x) && x.seconds<.70f,"a trick ends it");
    s={};s.up=-6;s.height=1.6f;x=fly(s);check(x.lean<.9f && x.wheels>.015f,"a late press near the ground hardly leans");
    s={};s.leave=true;s.out=2.5f;x=fly(s);check(safe(x) && x.lean<.2f && x.seconds<.4f,"a jump from upright flies free at once");
    s={};s.level_stock=false;x=fly(s);check(safe(x),"a stock pose that copies our lean does not keep the board tilted");
    for(int lost:{3,12,30}){s={};s.lost=lost;x=fly(s);check(safe(x) && x.jump<.5f,"a lost step goes on from the board");}
    for(float slope:{.12f,.30f}){s={};s.slope=slope;x=fly(s);check(safe(x) && x.lean>1.f,"a wall that leans back");}
}
// AC320 to AC324, 31 steered drops, 1,461 steps: past 45 degrees the board's
// centre sat .59 to .68 under the point it hangs from, .11 to .13 to one side of it
// and .10 to .12 along it, the same in every drop. The side depends on the stance.
static void recorded_board() {
    for(float lever:{.59f,.68f})for(float aside:{-.13f,.13f})for(float fore:{-.12f,.12f})
        for(float along:{-6.f,6.f})for(bool back:{false,true})for(float beside:{.5f,.75f,1.f,1.4f}) {
        Start s;s.lever=lever;s.aside=aside;s.fore=fore;s.along=along;s.backwards=back;s.beside=beside;s.dt=1.f/30;
        const auto x=fly(s);
        if(!safe(x) || !(x.lean>1.3f))std::printf("recorded lever %.2f aside %.2f fore %.2f along %.0f back %d beside %.2f: wheels %.3f lean %.2f up %.2f done %d\n",
            lever,aside,fore,along,back,beside,x.wheels,x.lean,x.end_up,x.done);
        check(safe(x) && x.lean>1.3f,"the board as recorded, beside the rider, never touches the wall");
    }
}
static void troubles() {
    // A slow computer: the ride misses every other step, or two of three.
    for(int skip:{2,3})for(float dt:{1.f/60,1.f/30}) {
        Start s;s.skip=skip;s.dt=dt;s.aside=.12f;
        const auto x=fly(s);
        if(!safe(x))std::printf("skip %d dt %.3f: wheels %.3f rate %.1f lean %.2f up %.2f done %d\n",skip,dt,x.wheels,x.rate,x.lean,x.end_up,x.done);
        check(safe(x),"a stuttering ride stays off the wall and stands up in time");
    }
    // The rider meets something the rays did not: a post, a car, the corner of a wall.
    Start s;s.height=3;s.blocked=20;
    auto x=fly(s);check(safe(x) && x.seconds<1.f,"a ride that is stopped stands up and lets go at once");
    // Every steepness of the way in that the caller may ask for.
    for(float yaw:{-1.f,-.5f,.5f,1.f,1.5f}){s={};s.yaw=yaw;s.aside=.12f;x=fly(s);
        if(!safe(x))std::printf("yaw %.1f: wheels %.3f rate %.1f up %.2f\n",yaw,x.wheels,x.rate,x.end_up);
        check(safe(x),"a board that comes in turned swings parallel without a touch");}
    // The careful ride: hardly any lean.
    for(float lean:{.1f,.35f}){s={};s.lean=lean;s.aside=.12f;x=fly(s);check(safe(x) && x.lean<lean+.02f,"a low lean stays low");}
}
static void shield() {
    g::Step step{};step.time=.2f;step.angle=.1f;
    check(!r::braced(false,step,false,false),"a ride that goes on is not protected");
    check(r::braced(true,step,false,false),"the last steps before the ground are, as in a transfer");
    check(!r::braced(true,step,true,false) && !r::braced(true,step,false,true),"not with a flip or a grab");
    step.time=.6f;check(!r::braced(true,step,false,false),"not high above the ground");
    step.time=.05f;step.angle=.7f;check(!r::braced(true,step,false,false),"and not at a wrong angle");
}
// The jump takes over the pose of the ride, on the wall.
static void jump(){
    auto face=wall();g::Vec p{10,1.8f,-4.15f},v{6,1,0};const g::Vec n{0,0,1};
    auto actual=g::pose_spun(n,1.4f,1.5708f);const auto stock=g::pose_spun(n,0,1.5708f);
    for(unsigned k=0;k<3;++k)actual[12+k]=p[k]-.7f*actual[4+k];
    r::State state{};state.begin(1,face.ride);
    for(int i=0;i<90;++i){
        if(i==5){face.ride.leave=true;state.begin(2,face.ride);v={6,4.5f,2.5f};}
        for(unsigned k=0;k<3;++k)p[k]+=v[k]/60;
        v[1]-=9.81f/60;
        auto next=state;g::Step step{};
        const auto result=r::advance(face,next,p,v,actual,stock,1.f/60,1,false,false,step);
        if(result==r::Advance::done){
            check(i>8 && i<45 && actual[5]>.96f && p[2]+5>1.1f,"a jump stands up well clear of the wall");return;
        }
        if(result!=r::Advance::rides){check(false,"the jump is steered");return;}
        actual=step.reference;for(unsigned k=0;k<3;++k)actual[12+k]=step.target[k]-.7f*actual[4+k];
        check(nearest(face,actual,.09f)>.015f,"no wheel meets the wall in the jump");
        next.step=std::uint64_t(i+1);next.reference=step.reference;next.owned=true;state=next;
    }
    check(false,"the jump ends");
}
static void refusals(){
    auto f=wall();r::Wall w{};
    check(r::wall(f,{10,1,-4},w) && std::abs(w.across-1)<.001f,"distance from the wall");
    check(r::startable(f,{10,1,-4}) && !r::startable(f,{10,1,-3}) && !r::startable(f,{10,1,-5.2f}),"starts beside the wall, not behind it");
    // A start is checked with the measured root, which is one of the wheels: 5,347
    // recorded steps have it .222 along, .087 beside and .058 under the board's middle.
    // Out of a ride that wheel is all but on the wall, and the jump must still start.
    {
        auto g0=wall();g::Vec p{10,1.8f,-4.1f};const g::Vec v{6,0,0};
        auto m=g::pose_spun({0,0,1},1.2f,1.5708f);const auto level=g::pose_spun({0,0,1},0,1.5708f);
        for(unsigned k=0;k<3;++k)m[12+k]=p[k]-.6f*m[4+k];
        r::State ride{};ride.begin(1,g0.ride);
        for(int i=0;i<40;++i) {
            for(unsigned k=0;k<3;++k)p[k]+=v[k]/60;
            auto next=ride;g::Step step{};
            if(r::advance(g0,next,p,v,m,level,1.f/60,1,false,false,step)!=r::Advance::rides)break;
            m=step.reference;for(unsigned k=0;k<3;++k)m[12+k]=step.target[k]-.6f*m[4+k];
            next.step=std::uint64_t(i+1);next.reference=step.reference;next.owned=true;ride=next;
        }
        for(float side:{-.087f,.087f}) {
            g::Vec wheel{};for(unsigned k=0;k<3;++k)wheel[k]=m[12+k]+side*m[k]-.058f*m[4+k]+.222f*m[8+k];
            auto off=g0;off.ride.leave=true;
            if(!r::startable(off,wheel))std::printf("wheel %.3f from the wall\n",wheel[2]+5);
            check(r::startable(off,wheel),"a jump starts from the lean of a ride");
        }
    }
    f.ride.on=false;check(!r::startable(f,{10,1,-4}),"no ride without a request");
    f=wall();f.ride.gap=.05f;check(!r::startable(f,{10,1,-4}),"tuning is bounded");
    f=wall();f.normal={0,1,0};check(!r::startable(f,{10,1,-4}),"a floor is no wall");
    f=wall();r::State s{};s.begin(1,f.ride);g::Step out{};
    const auto level=g::pose_spun({0,0,1},0,1.5708f);
    check(r::advance(f,s,{10,1,-4},{NAN,0,0},level,level,1.f/60,1,false,false,out)==r::Advance::refused,"unknown speed");
    check(r::advance(f,s,{10,1,-4},{5,0,0},level,level,.2f,1,false,false,out)==r::Advance::refused,"a frozen frame");
    check(r::advance(f,s,{10,1,-4},{5,0,0},g::pose({0,0,1},-1.5f,1),level,1.f/60,1,false,false,out)==r::Advance::refused,"a board turned to the wall");
}
static int run(){shapes();ends();recorded_board();troubles();shield();jump();refusals();return failed;}
}
