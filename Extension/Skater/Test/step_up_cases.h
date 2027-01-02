#pragma once
#include "Extension/Skater/step_up.h"
// A rolling board meets a low step. The ride is played 30 times a second, as the game does, against
// a face that stops what runs into it. Uses the fixture of surface_ride_program_cases.h.
namespace step_up_cases {
using namespace dingosdk;
namespace program=control_program;
using Vector=step_up::Vector;
using surface_ride_program_cases::pad;
using surface_ride_program_cases::button_y;
constexpr float dt=1.f/30,wheel=.21f,rest=.04f; // The wheels' reach and the root's height, AC453.
struct Ride {
    float speed{7},rise{.11f},away{1.5f},angle{}; // Angle from straight on, in degrees.
    unsigned contacts{0xc000},state{100},mode{1};
    bool lift{true};
    std::uint16_t buttons{};
    int refuse{-1};      // The writer refuses this one of its calls.
    int brake{-1};       // The game takes speed in this step.
    int pop{-1};         // He jumps in this step.
};
struct Seen {
    bool hit{},crossed{};
    float slowest{1000},fastest{},highest{},end{};
    unsigned writes{},after{};
};
inline std::array<float,3> wrote{};
inline int refuse_at{-1};
inline bool writer(const program::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
    const auto call=static_cast<int>(air_writer_calls++);
    if(!e.lift || call==refuse_at)return false;
    std::array<Vector,6> bodies{};
    for(auto& b:bodies)b=fixture::motion_velocity;
    if(!step_up::stage(e,fixture::redirect_position,bodies,bodies.size()))return false;
    applied=wrote=bodies[0];return true;
}
// The face is at z 100 and he comes from below it. The ground before it is at 3.
inline Seen ride(const Ride& r) {
    Seen seen{};
    const auto s=surface_ride_program_cases::prepare_with(14,true);if(!s.ready)return seen;
    pad(0,125);
    auto& f=fixture::observed;fixture::redirect_pose=true;fixture::redirect_up={0,1,0};
    const float a=r.angle*3.14159265f/180;
    Vector p{20,3+rest,100-r.away},v{r.speed*std::sin(a),0,r.speed*std::cos(a)};
    std::uint64_t at=130;refuse_at=r.refuse;bool up_there=false,popped=false;
    for(int n=0;n<80 && p[2]<101.2f;++n,at+=33) {
        const float floor=up_there?3+r.rise:3.f;
        const bool down=p[1]<=floor+rest+.0005f;
        f.state=down?r.state:p[2]<100?605u:200u;f.airborne=f.state==200;f.mode=down?r.mode:0;
        f.contacts=down?r.contacts:0;
        if(r.pop==n){v[1]=4.5f;popped=true;}
        if(r.brake==n){v[0]*=.5f;v[2]*=.5f;}
        fixture::redirect_position=p;fixture::motion_position=p;fixture::motion_velocity=v;
        fixture::step(at,30);pad(r.buttons,at);
        // The caller measures again every .3 s. During the lift that is refused.
        if(n%9==0 && r.lift && p[2]<100) {
            const auto why=program::step_up("ride",{s.request.binding,1u<<15,at+600,{20,3,100},{0,0,-1},r.rise},at);
            check(why.empty() || (n && why=="a step is being crossed"),"the measured step is taken");
        }
        air_writer_calls=0;
        static int calls;if(n==0)calls=0;
        refuse_at=r.refuse>=0 && calls==r.refuse?0:-1;
        program::execute_air_motion(3,at+1,writer);
        calls+=static_cast<int>(air_writer_calls);
        if(air_writer_calls && refuse_at<0){v=wrote;++seen.writes;if(p[2]>100+.5f)++seen.after;}
        else if(!down || v[1]>0)v[1]-=9.81f*dt;
        seen.slowest=std::min(seen.slowest,step_up::level(v));seen.fastest=std::max(seen.fastest,step_up::level(v));
        // The move itself, and what the wheels meet on it.
        const Vector from=p;
        for(unsigned k=0;k<3;++k)p[k]+=v[k]*dt;
        for(const float reach:{wheel,-wheel}) {
            const float before=from[2]+reach-100,after=p[2]+reach-100;
            if(before>=0 || after<0)continue;
            const float part=before/(before-after);
            if(from[1]+(p[1]-from[1])*part-rest<3+r.rise-.0005f && !popped) {
                seen.hit=true;p=from;v={0,0,0};
            }
        }
        // His back wheels decide which ground he stands on.
        up_there=p[2]-wheel>=100;
        const float stands=(up_there?3+r.rise:3)+rest;
        if(p[1]<stands || (p[1]<stands+.002f && v[1]<=0)){p[1]=stands;v[1]=0;}
        seen.highest=std::max(seen.highest,p[1]-rest-3);
        if(seen.hit)break;
    }
    seen.crossed=p[2]>=101.2f;seen.end=step_up::level(v);
    return seen;
}
inline bool clean(const Ride& r,const Seen& s) noexcept {
    return s.crossed && !s.hit && s.slowest>r.speed-.01f && s.fastest<r.speed+.01f;
}
inline void tell(const Ride& r,const Seen& s) {
    std::cerr<<"step up speed="<<r.speed<<" rise="<<r.rise<<" away="<<r.away<<" angle="<<r.angle<<": hit="<<s.hit<<
        " crossed="<<s.crossed<<" slowest="<<s.slowest<<" highest="<<s.highest<<" writes="<<s.writes<<"\n";
}
// The kerb of AC453 in all 24 places within one step: with nothing asked for he meets its face from
// every one of them, as in all 35 recorded rides. Lifted, from none.
inline void kerb() {
    for(int i=0;i<24;++i) {
        Ride r;r.away=1.5f+.01f*static_cast<float>(i);
        r.lift=false;check(ride(r).hit,"without the lift the front wheels meet the kerb");
        r.lift=true;const auto s=ride(r);
        if(!clean(r,s))tell(r,s);
        check(clean(r,s),"lifted, he crosses it with his speed from every place in a step");
        check(s.highest<r.rise+.05f && !s.after,"and not as a jump");
    }
}
inline void speeds_and_heights() {
    for(const float speed:{2.f,3.5f,5.f,7.f,8.5f,10.f,12.f})
        for(const float rise:{.03f,.07f,.11f,.15f,.20f})
            for(const float angle:{0.f,20.f,45.f,65.f}) {
                // Under 1 m/s straight at the face the step stays the game's.
                if(speed*std::cos(angle*3.14159265f/180)<step_up::slowest)continue;
                for(int i=0;i<7;++i) {
                    Ride r;r.speed=speed;r.rise=rise;r.angle=angle;r.away=1.9f+.06f*static_cast<float>(i);
                    const auto s=ride(r);
                    if(!clean(r,s)){tell(r,s);check(false,"any low step, speed and angle");return;}
                    check(s.highest<rise+.06f,"without a jump");
                }
            }
}
inline void riders() {
    Ride manual;manual.contacts=0x4000;check(clean(manual,ride(manual)),"a Manual goes on across it");
    manual.contacts=0x8000;check(clean(manual,ride(manual)),"and so does a Nose Manual");
    Ride crouch;crouch.state=103;crouch.mode=0;check(clean(crouch,ride(crouch)),"and a held jump");
    Ride grind;grind.buttons=button_y;
    auto s=ride(grind);check(s.hit && !s.writes,"with the grind button down the step is his to grind");
    Ride slow;slow.speed=.7f;slow.away=.6f;s=ride(slow);check(!s.writes,"a walk's pace is left alone");
    Ride along;along.angle=80;s=ride(along);check(!s.writes,"and so is a ride along the step");
    Ride late;late.away=.35f;s=ride(late);check(!s.writes,"a step met too late is the game's");
}
// What may go wrong on the way.
inline void trouble() {
    for(int call=0;call<2;++call) {
        Ride r;r.refuse=call;const auto s=ride(r);
        if(!s.crossed || s.hit)tell(r,s);
        check(s.crossed && !s.hit && s.highest<.45f,"one refused write is made good by the next");
    }
    for(int n=0;n<9;++n) {
        Ride r;r.brake=n;const auto s=ride(r);
        // Before the lift the lost speed is his own. In it the lift gives it back.
        check(s.crossed && !s.hit && s.fastest<7.01f && (s.end<3.6f || s.end>6.99f),"speed lost to the step comes back, never more");
    }
    Ride pop;pop.pop=4;const auto s=ride(pop);
    check(s.highest>.5f,"his own jump on the way stays his");
}
inline void refused() {
    const auto s=surface_ride_program_cases::prepare_with(14,true);if(!s.ready)return;
    const program::StepUp good{s.request.binding,1u<<15,600,{20,3,100},{0,0,-1},.11f};
    for(unsigned bad=0;bad<8;++bad) {
        auto r=good;
        if(bad==0)r.out={0,.1f,-1};
        if(bad==1)r.out={0,0,-.5f};
        if(bad==2)r.valid_until=121+step_up::longest_arm_ms+1;
        if(bad==3)++r.binding.epoch;
        if(bad==4)r.controls=1u<<4;
        if(bad==5)r.point[0]=std::numeric_limits<float>::quiet_NaN();
        if(bad==6)r.rise=.3f;
        if(bad==7)r.rise=.005f;
        check(!program::step_up("ride",r,121).empty(),"a bad step is refused");
    }
    check(!program::step_up("other",good,121).empty(),"and so is another plugin's");
    check(program::step_up("ride",good,121).empty(),"a good one is taken");
    check(program::step_up("ride",good,122).empty(),"and may be measured again");
    program::release("ride");air_writer_calls=0;
    fixture::step(130,30);program::execute_air_motion(3,131,writer);
    check(!air_writer_calls,"nothing is lifted once the program is gone");
}
inline void run() {
    kerb();speeds_and_heights();riders();trouble();refused();
    fixture::redirect_pose=false;refuse_at=-1;surface_ride_program_cases::restore();
}
}
