#pragma once
#include "Extension/Skater/missed_step.h"
#include <thread>
// A step of a guided flight that the program or the reference misses. Included
// by control_program_tests.cpp, whose fixture it uses. AC431, AC433 and AC439:
// each fall in the air followed one drive without a reference of ours.
namespace missed_step_cases {
namespace program=dingosdk::control_program;
namespace input=dingosdk::input;
using Pass=program::PitchPass;
struct Seen {unsigned calls{},coasts{};std::uint64_t step{};bool allow{true};program::PitchTrace trace{};};
inline bool run(Pass pass,std::uint64_t now,Seen& seen) {
    seen.trace={};
    return program::execute_landing_pitch(5,4,now,pass,
        [](const dingosdk::skater_control::Frame& frame,const dingosdk::landing_pitch::Face& face,void* user)noexcept {
            auto& s=*static_cast<Seen*>(user);
            ++s.calls;s.coasts+=s.trace.coast;s.step=frame.physics_step;
            return s.allow && face.guide.on;
        },&seen,&seen.trace);
}
// Runs `body` on a physics thread while the controller thread owns the program.
template<class Body> void while_busy(std::uint64_t now,Body body) {
    bool ran=false;
    fixture::while_sampling=[&] {
        if(ran)return;
        ran=true;std::thread physics(body);physics.join();
    };
    input::PadOutput pad{};pad.right_trigger=255;
    program::observe(0,pad,now,true);
    fixture::while_sampling={};
    check(ran,"the controller read owns the program");
}
inline bool start() {
    program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();fixture::observed.flip_id=-1;
    auto def=definition();def.capture_triggers=3;def.observe_motion=true;def.control_order={13,17};
    check(program::configure("flight",def,100).empty(),"a guided flight configures");
    input::PadOutput pad{};program::observe(0,pad,100,true);fixture::step(110);
    pad.right_trigger=255;program::observe(0,pad,120,true);
    const auto edge=program::press("flight",17,0,false,120);
    if(!edge){check(false,"its press is seen");return false;}
    (void)program::press("flight",17,edge->sequence,true,120);
    program::AirMotionRequest request{*program::binding("flight",120),17,edge->sequence,fixture::observed.physics_step,170,{5,3,6},9,
        {.05f,.00001f,1.5f,.25f},0x2000};
    request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
    request.face.owner.value=8;request.face.lip=request.face.guide.on=request.redirect_clear=true;
    const auto why=program::queue_air_motion("flight",request,121);
    if(!why.empty())std::cerr<<why<<'\n';
    program::execute_air_motion(3,125,[](const program::AirMotionExecution& e,std::array<float,3>& applied)noexcept {
        applied=e.request.velocity;return true;
    });
    check(why.empty() && program::landing_pitch_armed(5),"and starts");
    return why.empty();
}
inline void busy() {
    if(!start())return;
    Seen s{};
    fixture::step(142);
    while_busy(143,[&]{check(!run(Pass::prepare,143,s) && s.trace.busy && !s.calls,"nothing to go on from before the first step");});
    check(run(Pass::prepare,144,s) && run(Pass::drive,144,s) && !s.trace.carried && s.calls==2,"a free program drives the step");
    fixture::step(159);
    while_busy(160,[&] {
        check(run(Pass::prepare,160,s) && s.trace.carried && s.step==fixture::observed.physics_step,"a busy program keeps the reference");
        check(!run(Pass::prepare,160,s),"once");
        check(run(Pass::drive,160,s) && s.trace.carried && !s.trace.coast,"and its board");
        check(!run(Pass::drive,160,s),"once");
    });
    check(s.calls==4 && !run(Pass::prepare,161,s) && !run(Pass::drive,161,s) && s.calls==4,"the program knows that this step is done");
    fixture::step(176);
    while_busy(177,[&]{check(run(Pass::prepare,177,s),"busy for the reference only");});
    check(run(Pass::drive,178,s) && !s.trace.carried && !s.trace.coast && s.calls==6,"the board follows that reference");
    fixture::step(193);check(run(Pass::prepare,194,s),"busy for the board only");
    while_busy(195,[&]{check(run(Pass::drive,195,s) && s.trace.carried,"the board still follows");});
    check(!run(Pass::drive,196,s) && s.calls==8,"not twice");
    unsigned went=0;
    for(std::uint64_t at=210;at<300;at+=17) {
        fixture::step(at);while_busy(at+1,[&]{went+=run(Pass::prepare,at+1,s) && run(Pass::drive,at+1,s);});
    }
    check(went==dingosdk::missed_step::longest,"never for long");
    fixture::step(312);check(run(Pass::prepare,313,s) && run(Pass::drive,313,s),"and the program takes over again");
    fixture::step(329);fixture::observed.contacts=0x4000;
    while_busy(330,[&]{check(!run(Pass::prepare,330,s),"a wheel on the ground ends it");});
    program::cancel_all();
    if(!start())return;
    fixture::step(142);check(run(Pass::prepare,143,s) && run(Pass::drive,143,s),"a second flight");
    program::cancel_all();fixture::step(159);
    check(!run(Pass::prepare,160,s) && !program::landing_pitch_armed(5),"an ended flight is not carried on");
}
inline void unprepared() {
    if(!start())return;
    Seen s{};
    fixture::step(142);
    check(!run(Pass::drive,143,s) && !s.calls,"no board before the first reference");
    check(run(Pass::prepare,144,s) && run(Pass::drive,144,s),"the first step");
    fixture::step(159);s.allow=false;check(!run(Pass::prepare,160,s),"a refused reference");
    s.allow=true;check(run(Pass::drive,160,s) && s.trace.coast && s.coasts==1,"leaves the board on its way");
    check(!run(Pass::drive,161,s) && s.coasts==1,"once");
    fixture::step(176);check(run(Pass::drive,177,s) && s.trace.coast,"so does one that was never asked for");
    fixture::step(193);check(run(Pass::prepare,194,s) && run(Pass::drive,194,s) && !s.trace.coast,"the next reference is a normal one");
    unsigned went=0;
    for(std::uint64_t at=210;at<300;at+=17) {
        fixture::step(at);input::PadOutput pad{};pad.right_trigger=255;program::observe(0,pad,at,true);
        went+=run(Pass::drive,at+1,s);
    }
    check(went==dingosdk::missed_step::longest,"never for long");
    program::cancel_all();
}
inline void board() {
    namespace m=dingosdk::missed_step;
    using Matrix=dingosdk::landing_pitch::Matrix;
    const auto valid=[](const Matrix&){return true;};
    const auto at=[](float x,float y,float z,float up){
        const float side=std::sqrt(1-up*up);
        return Matrix{0,0,1,0,side,up,0,0,-up,side,0,0,x,y,z,1};
    };
    // AC439, sequence 122: steps 9476 and 9477, and the game's own target.
    m::Driven last{122,9476,at(-81.67f,24.17f,-2.29f,.870f),at(-81.685f,24.722f,-2.296f,.8602f),{.39f,-15.274f,.02f}};
    const auto now=at(-81.6585f,24.1963f,-2.2955f,.870f),native=at(-82.87f,24.03f,-2.11f,.49f);
    Matrix out{};
    check(m::coast(last,122,9477,now,{.382f,-15.634f,0},1.f/30,native,false,valid,out),"the missed step has a target");
    check(std::abs(out[12]+81.64f)<.03f && out[13]<now[13]-.5f && out[13]>now[13]-.65f && std::abs(out[14]+2.29f)<.02f,
        "on the board's way, 1.2 m from the game's");
    check(out[4]==last.target[4] && out[5]==last.target[5] && out[15]==1,"turned as it was");
    check(m::coast(last,122,9477,now,{.382f,-15.634f,0},1.f/30,native,true,valid,out) && out[5]==native[5] && out[12]>-81.7f,
        "a flip keeps the game's turn");
    check(!m::coast(last,123,9477,now,{},1.f/30,native,false,valid,out) && !m::coast(last,122,9476,now,{},1.f/30,native,false,valid,out) &&
        !m::coast(last,122,9480,now,{},1.f/30,native,false,valid,out),"another flight, the same step or a long gap has none");
    check(!m::coast(last,122,9477,at(-70,24,-2,.87f),{},1.f/30,native,false,valid,out) &&
        !m::coast(last,122,9477,now,{},1.f/30,native,false,[](const Matrix&){return false;},out),"nor a moved board or a bad target");
}
inline void run() {busy();unprepared();board();}
}
