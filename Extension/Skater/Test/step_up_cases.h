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
constexpr float side=.12f; // And how near the board's middle comes to a face beside it, AC495.
struct Ride {
    float speed{7},rise{.11f},away{1.5f},angle{}; // Angle from straight on, in degrees.
    unsigned contacts{0xc000},state{100},mode{1};
    bool lift{true},hops{true};
    std::uint16_t buttons{};
    int refuse{-1};      // The writer refuses this one of its calls.
    int brake{-1};       // The game takes speed in this step.
    int pop{-1};         // He jumps in this step.
    int slam{-1};        // The game has begun a slam in this step, and not shown it yet.
    int turn{-1};        // He steers in this step,
    float turned{};      // to this angle.
    float hill{};        // How much the road rises per metre straight towards the step, and behind it.
    float asked{};       // The height named for it, when that is not the rise alone.
    bool refuse_all{};   // Or all of them.
    unsigned others{};   // Skaters the game moves with him: 1 before, 2 after, 3 both.
    unsigned lag{1};     // The game's move comes this long after the step was seen.
};
// The game's own hop, from 32 rides on the Deck (AC497). He rides on all four wheels: 1.17 m before
// the face the crouch mode goes, a step later the state is 605, and a step after that a wheel lifts.
// None of it is published before the next step, so for three steps the live values are ahead, and
// these are the steps a lift has: 0 of 9 went up. In a Manual the game never hops, and 7 of 7 did.
struct Phase {unsigned state{},mode{},contacts{};};
inline constexpr float hop=1.17f;
// What is published (`shown` 1) was decided a step before what is live (0).
inline Phase phase(const Ride& r,float away,float stride,int shown,bool down,bool over) noexcept {
    const bool hops=r.hops && r.contacts==0xc000 && r.angle<=75; // Nor almost along the kerb (AC495).
    const auto since=[&](int n) {return hops && away+stride*static_cast<float>(n+shown)<=hop && away>-.3f;};
    if(!down)return {over?200u:since(1)?605u:200u,0,0};
    if(since(1))return {605,0,since(3)?0x4000u:r.contacts};
    return {r.state,since(0)?0u:r.mode,r.contacts};
}
struct Seen {
    bool hit{},crossed{};
    float slowest{1000},fastest{},highest{},end{};
    unsigned writes{},after{};
};
inline std::array<float,3> wrote{};
inline int refuse_at{-1};
inline bool refuse_each{};
inline bool writer(const program::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
    const auto call=static_cast<int>(air_writer_calls++);
    if(!e.lift || call==refuse_at || refuse_each)return false;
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
    const auto ground=[&](float z,bool above) noexcept {return 3+r.hill*(z-100)+(above?r.rise:0);};
    Vector p{20,ground(100-r.away,false)+rest,100-r.away},v{r.speed*std::sin(a),0,r.speed*std::cos(a)};
    std::uint64_t at=130;refuse_at=r.refuse;refuse_each=r.refuse_all;bool up_there=false,popped=false;
    for(int n=0;n<300 && p[2]<101.2f;++n,at+=33) {
        const float floor=ground(p[2],up_there);
        const bool down=p[1]<=floor+rest+.0005f;
        const float to_face=100-p[2],stride=std::max(v[2],.01f)*dt;
        const auto shown=phase(r,to_face,stride,1,down,p[2]>=100);
        f.state=shown.state;f.airborne=f.state==200;f.mode=shown.mode;f.contacts=shown.contacts;
        if(r.pop==n){v[1]=4.5f;popped=true;}
        if(r.turn==n){const float b=r.turned*3.14159265f/180;v[0]=r.speed*std::sin(b);v[2]=r.speed*std::cos(b);}
        if(r.brake==n){v[0]*=.5f;v[2]*=.5f;}
        fixture::redirect_position=p;fixture::motion_position=p;fixture::motion_velocity=v;
        fixture::step(at,30);pad(r.buttons,at);
        // The caller measures again every .3 s. During the lift that is refused.
        if(n%9==0 && r.lift && p[2]<100) {
            const auto why=program::step_up("ride",{s.request.binding,1u<<15,at+600,{20,3,100},{0,0,-1},r.asked>0?r.asked:r.rise},at);
            check(why.empty() || (n && why=="a step is being crossed"),"the measured step is taken");
        }
        air_writer_calls=0;
        // The game is a step further while it makes the move.
        const auto next=phase(r,to_face,stride,0,down && v[1]<=.3f,p[2]+stride>=100);
        fixture::diagnostic_sample={true,next.state,next.mode};
        fixture::diagnostic_sample.words[0]=f.stance_and_push;fixture::diagnostic_sample.words[1]=next.contacts;
        if(r.slam==n)fixture::diagnostic_sample.state=504;
        fixture::diagnostic_clock=at+r.lag;fixture::diagnostic_active=true;
        static int calls;if(n==0)calls=0;
        refuse_at=r.refuse>=0 && calls==r.refuse?0:-1;
        if(r.others&1u)program::execute_air_motion(99,at+r.lag,writer);
        check(!air_writer_calls,"another skater's move writes nothing of his");
        program::execute_air_motion(3,at+r.lag,writer);
        const auto own=air_writer_calls;
        if(r.others&2u)program::execute_air_motion(99,at+r.lag,writer);
        check(own==air_writer_calls,"nor after it");
        fixture::diagnostic_active=false;
        check(r.slam!=n || !air_writer_calls,"a slam that has begun is never lifted");
        calls+=static_cast<int>(air_writer_calls);
        if(air_writer_calls && refuse_at<0){v=wrote;++seen.writes;if(p[2]>100+.5f)++seen.after;}
        else if(!down || v[1]>0)v[1]-=9.81f*dt;
        seen.slowest=std::min(seen.slowest,step_up::level(v));seen.fastest=std::max(seen.fastest,step_up::level(v));
        // The move itself, and what the wheels meet on it.
        const Vector from=p;
        for(unsigned k=0;k<3;++k)p[k]+=v[k]*dt;
        // At an angle a corner comes first, and the far one is the last over the edge.
        const float whole=std::max(step_up::level(v),.01f);
        const float corner=(wheel*std::abs(v[2])+side*std::abs(v[0]))/whole;
        for(const float reach:{corner,-corner}) {
            const float before=from[2]+reach-100,after=p[2]+reach-100;
            if(before>=0 || after<0)continue;
            const float part=before/(before-after);
            if(from[1]+(p[1]-from[1])*part-rest<3+r.rise-.0005f && !popped) {
                seen.hit=true;p=from;v={0,0,0};
            }
        }
        // His back wheels decide which ground he stands on.
        up_there=p[2]-corner>=100;
        const float stands=ground(p[2],up_there)+rest;
        if(p[1]<stands || (p[1]<stands+.002f && v[1]<=0)){p[1]=stands;v[1]=down?r.hill*v[2]:0;}
        seen.highest=std::max(seen.highest,p[1]-rest-3);
        if(seen.hit)break;
    }
    seen.crossed=p[2]>=101.2f;seen.end=step_up::level(v);refuse_each=false;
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
// The 14 cm kerb of AC497, as ridden there: one push and two, straight and at 45 degrees.
inline void deck_rides() {
    for(const float speed:{5.f,7.f})for(const float angle:{0.f,45.f})for(const unsigned contacts:{0xc000u,0x4000u,0x8000u})
        for(int i=0;i<24;++i) {
            Ride r;r.speed=speed;r.angle=angle;r.contacts=contacts;r.rise=.137f;r.away=1.9f+.01f*static_cast<float>(i);
            const auto s=ride(r);if(!clean(r,s)){tell(r,s);std::cerr<<"wheels="<<std::hex<<contacts<<std::dec<<"\n";}
            check(clean(r,s),contacts==0xc000?"just riding he goes up it with his speed":"in a Manual he does");
        }
}
inline void speeds_and_heights() {
    for(const float speed:{2.f,3.5f,5.f,7.f,8.5f,10.f,12.f})
        for(const float rise:{.03f,.07f,.11f,.15f,.20f})
            for(const float angle:{0.f,20.f,45.f,65.f}) {
                // Under 1 m/s straight at the face the step stays the game's.
                if(speed*std::cos(angle*3.14159265f/180)<1.f)continue;
                for(int i=0;i<7;++i) {
                    Ride r;r.speed=speed;r.rise=rise;r.angle=angle;r.away=1.9f+.06f*static_cast<float>(i);
                    const auto s=ride(r);
                    if(!clean(r,s)){tell(r,s);check(false,"any low step, speed and angle");return;}
                    check(s.highest<rise+.06f,"without a jump");
                }
            }
}
// Almost along it. On the Deck he slid along the kerb at 8 to 10 degrees and never came onto the
// sidewalk (AC495, 11 of 11). `angle` is from straight on, so 80 is 10 degrees from the kerb's line.
inline void almost_along() {
    for(const float speed:{5.f,7.f,9.f,12.f})for(const float rise:{.03f,.11f,.14f,.20f})
        for(const float angle:{70.f,76.f,80.f,82.3f,84.f}) {
            const float pace=speed*std::cos(angle*3.14159265f/180);
            if(pace<step_up::nearing)continue;
            for(int i=0;i<7;++i) {
                Ride r;r.speed=speed;r.rise=rise;r.angle=angle;r.away=.35f+pace*(.1f+.005f*static_cast<float>(i));
                const auto s=ride(r);
                if(!clean(r,s)){tell(r,s);check(false,"a low step met almost along it");return;}
                check(s.highest<rise+.06f,"without a jump there too");
            }
        }
    Ride brush;brush.away=.3f;
    for(const float angle:{87.f,90.f,93.f}){brush.angle=angle;check(!ride(brush).writes,"who brushes along it stays on the road");}
    // He turns away in the middle of the lift: it ends, and he is not carried over.
    Ride leave;leave.angle=80;leave.away=.5f;leave.turn=7;leave.turned=100;
    const auto s=ride(leave);check(s.writes && s.writes<9 && !s.crossed,"and who turns away is let down again");
    Ride grind;grind.angle=80;grind.away=.5f;grind.buttons=button_y;
    check(!ride(grind).writes,"with the grind button down it is his to grind");
    Ride crouch;crouch.angle=80;crouch.away=.5f;crouch.state=103;crouch.mode=0;
    check(!ride(crouch).writes,"and a jump held beside it is for that grind");
    crouch.angle=70;check(clean(crouch,ride(crouch)),"but not where he comes at it");
}
// The city's kerbs are .199 to .203, and its roads climb. The lift aims from where it starts, so the
// caller names what the hill adds on the way from there: the board's reach and up to four steps.
inline void street_kerbs() {
    const auto named=[](const Ride& r) {
        const float across=std::cos(r.angle*3.14159265f/180),along=std::sin(r.angle*3.14159265f/180);
        return r.rise+r.hill*(step_up::front*across+(step_up::side+step_up::spare)*along+4*dt*r.speed*across);
    };
    for(const float rise:{.05f,.11f,.199f,.201f,.203f,.206f,.209f})for(const float speed:{3.f,5.f,7.f,10.f,12.f})
        for(const float angle:{0.f,30.f,60.f,80.f})for(const float hill:{0.f,.02f,.04f,.06f}) {
            const float pace=speed*std::cos(angle*3.14159265f/180);
            if(pace<(angle>75?step_up::nearing:1.f))continue;
            for(int i=0;i<7;++i) {
                Ride r;r.speed=speed;r.rise=rise;r.angle=angle;r.hill=hill;
                r.away=.5f+pace*(.15f+.005f*static_cast<float>(i));r.asked=named(r);
                if(r.asked>step_up::highest)continue;
                const auto s=ride(r);
                if(!clean(r,s)){tell(r,s);std::cerr<<"hill="<<hill<<" asked="<<r.asked<<"\n";check(false,"a street kerb, also on a climbing road");return;}
            }
        }
    // Named without the hill, a fast board on a climbing road comes too low.
    Ride low;low.rise=.203f;low.hill=.04f;low.angle=30;low.away=1.7f;low.asked=.209f;
    const auto flat=low.asked;low.asked=named(low);
    check(clean(low,ride(low)),"with the hill named he is over it");
    low.asked=flat;check(ride(low).hit,"and the hill has to be named");
    program::release("ride");program::execute_air_motion(3,fixture::observed.sampled_at+1,writer); // Ends that lift.
}
inline void riders() {
    Ride manual;manual.contacts=0x4000;check(clean(manual,ride(manual)),"a Manual goes on across it");
    manual.contacts=0x8000;check(clean(manual,ride(manual)),"and so does a Nose Manual");
    Ride crouch;crouch.state=103;crouch.mode=0;check(clean(crouch,ride(crouch)),"and a held jump");
    Ride grind;grind.buttons=button_y;
    auto s=ride(grind);check(s.hit && !s.writes,"with the grind button down the step is his to grind");
    Ride slow;slow.speed=.7f;slow.away=.6f;s=ride(slow);check(!s.writes,"a walk's pace is left alone");
    Ride along;along.angle=88;s=ride(along);check(!s.writes,"and so is a ride along the step");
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
    for(int n=0;n<9;++n){Ride slam;slam.slam=n;(void)ride(slam);}
    Ride pop;pop.pop=4;const auto s=ride(pop);
    check(s.highest>.5f,"his own jump on the way stays his");
}
// Every skater of the level goes through the same move, and the game makes it up to one step after
// it was seen. Neither may cost him the lift: on the Deck (AC485, AC487) no named kerb was lifted.
inline void as_in_the_game() {
    for(unsigned others=0;others<4;++others)for(const unsigned lag:{1u,16u,32u})for(int i=0;i<8;++i) {
        Ride r;r.others=others;r.lag=lag;r.rise=.14f;r.away=2.3f+.03f*static_cast<float>(i);
        const auto s=ride(r);if(!clean(r,s)){tell(r,s);std::cerr<<"others="<<others<<" lag="<<lag<<"\n";}
        check(clean(r,s),"other skaters and a late move don't cost him the lift");
    }
}
// Each named step is told of once, lifted or not, and says why not.
inline void told() {
    const auto after=[](const Ride& r) {
        program::StepStory old;(void)program::take_step_story(old);
        (void)ride(r);refuse_each=r.refuse_all;
        for(unsigned i=0;i<22;++i) { // He stands at the step until its time is over.
            const auto at=fixture::observed.sampled_at+33;
            fixture::step(at,30);program::execute_air_motion(3,at+1,writer);
        }
        refuse_each=false;
        std::vector<program::StepStory> all;program::StepStory one;
        while(program::take_step_story(one))all.push_back(one);
        return all;
    };
    const auto says=[](const std::vector<program::StepStory>& all,const char* why) {
        return all.size()==1 && step_up::line(all[0]).find(why)!=std::string::npos;
    };
    Ride r;auto all=after(r);check(says(all,"back wheels") && all[0].writes>2,"a lift tells its end");
    r.others=3;all=after(r);check(all.size()==1 && all[0].others>=2*all[0].asked-2 && all[0].writes>2,"and who else came by");
    check(step_up::line(all[0]).find("ARCADE STEP UP over")==0,"in one line");
    r={};r.buttons=button_y;all=after(r);check(says(all,"button") && !all[0].writes,"a grind button is named");
    r={};r.contacts=0;all=after(r);check(says(all,"not rolling"),"and so is a board off the ground");
    r={};r.refuse_all=true;all=after(r);check(says(all,"writer_refused") && !all[0].writes,"and a write the game's side refused");
    r={};r.speed=.7f;r.away=.6f;all=after(r);check(says(all,"too slow"),"and a walk's pace");
    // The game's move never came: the next named step says so.
    const auto s=surface_ride_program_cases::prepare_with(14,true);if(!s.ready)return;
    program::StepUp step{s.request.binding,1u<<15,600,{20,3,100},{0,0,-1},.11f};
    program::StepStory one;while(program::take_step_story(one)){}
    check(program::step_up("ride",step,121).empty() && !program::take_step_story(one),"nothing yet");
    check(program::step_up("ride",step,321).empty() && program::take_step_story(one) &&
        std::string_view(one.why).find("never came")!=std::string_view::npos && one.after==200,"a silent hook is told");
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
        if(bad==6)r.rise=.33f;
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
    deck_rides();kerb();speeds_and_heights();almost_along();street_kerbs();riders();trouble();as_in_the_game();told();refused();
    fixture::redirect_pose=false;refuse_at=-1;surface_ride_program_cases::restore();
}
}
// A held jump across the step, with the real button and the real stick gesture. On the Deck every
// ride with A down bounced straight back (AC483, 3 of 3, without the game's own hop): the crouch
// belongs to our jump, and the lift must not take that for a trick of its own. The jump still comes.
namespace step_up_crouch_cases {
using namespace dingosdk;
namespace program=control_program;
constexpr unsigned period=33;
struct Trial {
    float speed{7},away{1.5f};
    unsigned free{605};              // What the game calls the board without its wheels down.
    unsigned press{70},held{2000};    // From the start, in ms.
    bool lift{true};
};
struct Seen {bool hit{},crossed{},crouched{},flick{},let_go{};float slowest{1000},flick_at{};};
inline Seen play(const program::Definition& def,const Trial& t) {
    program::cancel_all();fixture::reset_frame();skater_control::State native;Seen seen;
    constexpr float rise=.11f,rest=step_up_cases::rest,dt=1.f/30;
    step_up::Vector p{20,3+rest,100-t.away},v{0,0,t.speed};
    unsigned down=0,popped=0;std::int16_t stick=0;bool up_there=false;
    fixture::redirect_pose=true;fixture::redirect_up={0,1,0};fixture::motion_available=true;
    const auto publish=[&](unsigned step) {
        const bool stands=p[1]<=(up_there?3+rise:3.f)+rest+.0005f;
        if(stick<0){++down;seen.crouched=seen.crouched || down>2;}
        else {
            if(down && !popped && stick>0) {
                if(stands){popped=step;seen.flick=true;seen.flick_at=p[2];} // With the wheels down, or it is lost.
            } else if(down && !popped)seen.let_go=true;
            down=0;
        }
        const bool rises=popped!=0;
        const unsigned state=rises?step-popped<2?103u:201u:stands?100u:t.free;
        skater_control::Sample sample{true,state,rises && step-popped>=2?2u:state==100?1u:0u};
        sample.words[1]=rises || !stands?0u:0xc000u;sample.words[3]=down>1?0x2000u:0u;
        const auto at=1000+period*step;
        fixture::redirect_position=fixture::motion_position=p;fixture::motion_velocity=v;
        fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,rises?1:-1,6},false,dt);
        if(step)fixture::listener({fixture::rider,sample,{},fixture::observed,at,fixture::observed.physics_seconds,false});
        fixture::diagnostic_sample=sample;
    };
    publish(0);
    check(program::configure("ride",def,1000).empty(),"a jump and a ride configure");
    unsigned row=0;
    for(unsigned now=1001;now<=1000+period*60 && !popped && !seen.hit && p[2]<104;++now) {
        if(now%8==0) {
            input::PadOutput pad{};
            if(now>=1000+t.press && now<1000+t.press+t.held)pad.buttons=0x1000;
            fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
            program::observe(0,pad,now,true);
            auto out=pad;program::mask(0,out);stick=out.right_y;
        }
        if(now!=1000+period*(row+1))continue;
        fixture::diagnostic_clock=now+1;publish(++row);
        if(row%7==1 && t.lift && p[2]<100) {
            const auto owner=program::binding("ride",now);check(owner.has_value(),"the program goes on");
            if(owner)(void)program::step_up("ride",{*owner,1u<<15,now+600u,{20,3,100},{0,0,-1},rise},now);
        }
        air_writer_calls=0;step_up_cases::refuse_at=-1;
        program::execute_air_motion(3,now+1,step_up_cases::writer);
        if(air_writer_calls)v=step_up_cases::wrote;
        else if(p[1]>(up_there?3+rise:3.f)+rest+.0005f)v[1]-=9.81f*dt;
        seen.slowest=std::min(seen.slowest,step_up::level(v));
        const auto from=p;
        for(unsigned k=0;k<3;++k)p[k]+=v[k]*dt;
        for(const float reach:{step_up_cases::wheel,-step_up_cases::wheel})
            if(from[2]+reach<100 && p[2]+reach>=100 &&
               from[1]+(p[1]-from[1])*(100-from[2]-reach)/(p[2]-from[2])-rest<3+rise-.0005f){seen.hit=true;p=from;}
        up_there=p[2]-step_up_cases::wheel>=100;
        const float stands=(up_there?3+rise:3)+rest;
        if(p[1]<stands+.002f && v[1]<=0){p[1]=stands;v[1]=0;}
    }
    seen.crossed=p[2]>100.3f;fixture::diagnostic_active=false;
    return seen;
}
inline void run() {
    const auto catalog=fixture::catalog;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,6000,-32000},{18,6000,32000},{21,0,0},{53,0,0}});
    fixture::rider={1,2,3,4,5};fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    auto def=definition();def.control_order={14,15,12};def.capture_buttons=0xd000;def.press_wait=program::PressWaitPolicy{250,300,250};
    def.observe_motion=true;
    auto& pop=def.rules.front();pop.action=program::Action::ollie;pop.pattern.required_tags=2;pop.pattern.steps[0].code=12;
    Trial plain;plain.lift=false;check(play(def,plain).hit,"without the lift he meets the step with A down too");
    unsigned rides=0,hits=0,lost=0,unseen=0;
    for(const float speed:{2.f,5.f,6.f,7.f,8.f})for(const unsigned free:{605u,200u,100u})for(unsigned i=0;i<7;++i)
        for(const unsigned press:{70u,130u})for(const unsigned held:{2000u,400u,300u,250u,200u}) {
            Trial t;t.speed=speed;t.free=free;t.press=press;t.held=held;
            t.away=.5f+speed*.2f+.033f*static_cast<float>(i);
            const auto s=play(def,t);
            // A jump let go before the step is his own, from there.
            if(s.flick && s.flick_at<100)continue;
            ++rides;hits+=s.hit || !s.crossed || s.slowest<speed-.01f;
            const float over=(t.away+.24f)/speed*1000;
            lost+=s.let_go || (held<2000 && static_cast<float>(press+held)<over+300 && !s.flick && !s.hit);
            if(held==2000)unseen+=!s.crouched;
        }
    std::cout<<"crouched over a step: "<<rides<<" rides, "<<hits<<" hits, "<<lost<<" jumps lost\n";
    check(rides>300 && !hits,"a crouched rider goes over it with his speed");
    check(!unseen,"the crouch is the game's to see");
    check(!lost,"and his jump comes behind it");
    fixture::catalog=catalog;fixture::redirect_pose=false;program::cancel_all();fixture::reset_frame();
}
}
