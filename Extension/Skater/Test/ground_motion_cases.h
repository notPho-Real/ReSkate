#pragma once
#include "Extension/Skater/ground_motion.h"
// A turn of the rolling board: the bodies, then who may ask for it and when.
// Uses the fixture of surface_ride_program_cases.h, included before it.
namespace ground_motion_cases {
using namespace dingosdk;
namespace program=control_program;
using Vector=ground_motion::Vector;
inline skater_control::Frame rolling() {
    skater_control::Frame frame{};
    frame.valid=true;frame.state=100;frame.mode=1;frame.contacts=0xc000;frame.physics_step=9;
    return frame;
}
inline void bodies() {
    for(unsigned fault=0;fault<9;++fault) {
        program::AirMotionExecution e{};e.frame=rolling();e.source={{1,2,3},{6,-.1f,0},1.f/60,9};
        e.request.velocity={-4.5f,0,0};
        std::array<Vector,6> v{},w{};
        for(auto& one:v)one={6,-.1f,0};
        v[5]={6.3f,.2f,0};w[0]={0,0,-200};w[3]={0,0,-210};w[4]={1,2,3};
        if(fault==1)e.frame.contacts=0x4000;
        if(fault==2)e.frame.state=103;
        if(fault==3)v[0][0]=5.5f;           // Something else moved the board.
        if(fault==4)e.request.velocity[0]=-6.2f;
        if(fault==5)e.request.velocity[1]=1;
        if(fault==6)e.source.step=8;
        if(fault==7)e.request.velocity[0]=std::numeric_limits<float>::quiet_NaN();
        if(fault==8)e.source.position[0]=2;
        const auto before=v;const auto turning=w;
        const bool done=ground_motion::stage(e,{1,2,3},v,w,6,4);
        check(done==(fault==0),"only a level turn of the checked board is staged");
        if(!done){check(v==before && w==turning,"a refusal changes nothing");continue;}
        check(std::abs(v[0][0]+4.5f)<.001f && v[0][1]==-.1f && std::abs(v[5][0]+4.2f)<.001f && v[5][1]==.2f,"every body turns alike");
        check(std::abs(w[0][2]-150)<.01f && std::abs(w[3][2]-157.5f)<.01f && w[4]==turning[4],"the wheels roll the other way");
    }
}
// The caller may leave the wheels' spin to the ground.
inline void rolling_wheels() {
    program::AirMotionExecution e{};e.frame=rolling();e.source={{1,2,3},{6,0,0},1.f/60,9};
    e.request.velocity={-3,0,0};e.keep_spin=true;
    std::array<Vector,5> v{},w{};
    for(auto& one:v)one={6,0,0};
    w[0]={0,0,-200};
    const auto turning=w;
    check(ground_motion::stage(e,{1,2,3},v,w,5,4) && v[0][0]==-3 && w==turning,"the bodies turn, the wheels keep their spin");
}
inline program::AirMotionExecution written{};
inline bool writer(const program::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
    ++air_writer_calls;written=e;
    if(air_writer_fault)return false;
    applied=e.request.velocity;return true;
}
inline void requests() {
    for(unsigned fault=0;fault<15;++fault) {
        auto s=surface_ride_program_cases::prepare_with(15,true);if(!s.ready)return;
        program::GroundMotionRequest r{s.request.binding,15,s.request.sequence,s.request.step,240,{-5,0,1},0x37030,true};
        if(fault==1)r.velocity={-9,0,0};     // Faster than it rolls.
        if(fault==2)++r.sequence;
        if(fault==3)r.step=1;
        if(fault==4)r.valid_until=400;
        if(fault==5)r.velocity[1]=.5f;
        if(fault==6)surface_ride_program_cases::pad(0xc000,121);
        if(fault==7)surface_ride_program_cases::pad(0,121);
        if(fault==8)fixture::observed.contacts=0x8000;
        if(fault==9)fixture::observed.airborne=true;
        if(fault==10)fixture::observed.rail_family=true;
        if(fault==11)r.control=14;
        if(fault==12)++r.binding.epoch;
        if(fault==13)air_writer_fault=1;
        const auto why=program::queue_ground_motion("ride",r,121);
        const bool queued=fault==0 || fault>=13;
        if(why.empty()!=queued)std::cerr<<"ground "<<fault<<": "<<why<<"\n";
        check(why.empty()==queued,"a ground turn needs its own held press on both trucks");
        if(!queued) {
            if(fault<6)check(program::rail_entry(fixture::rider,122).decision==program::RailEntryDecision::allow,"a refusal leaves Y to the rails");
            continue;
        }
        const auto taken=program::press("ride",15,r.sequence,false,122);
        check(taken && taken->claimed,"the turn takes the press");
        check(!program::queue_ground_motion("ride",r,122).empty(),"once");
        fixture::step(130);surface_ride_program_cases::pad(0x8000,130);
        if(fault==14){fixture::observed.airborne=true;fixture::observed.state=201;fixture::observed.contacts=0;}
        program::execute_air_motion(3,131,writer);
        const bool ok=fault==0;
        check(surface_ride_program_cases::submitted(r.sequence)==ok,"written on the ground only");
        check(air_writer_calls==(fault==14?0u:1u),"one attempt");
        if(ok)check(written.ground && written.keep_spin && written.source.step==fixture::observed.physics_step && written.request.velocity[0]==-5,"with the newest step");
        program::execute_air_motion(3,132,writer);
        check(air_writer_calls==(fault==14?0u:1u),"and never again");
    }
}
// AC375: one Wallpush of 14 was refused by the writer's last checks and the press
// was lost, with the wall still ahead. A check that failed before anything was
// written gets the next step, once. It always says which one it was.
inline const char* stumble{};
inline unsigned stumbles{};
inline bool stumbling_writer(const program::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
    ++air_writer_calls;written=e;
    if(stumbles){--stumbles;e.refusal=stumble;return false;}
    applied=e.request.velocity;return true;
}
inline void second_step() {
    struct Case {const char* why;unsigned failures,after;bool lands;unsigned calls;};
    // after: 0 rolls on, 1 takes off, 2 the time is up.
    for(const auto& one:{Case{"writer_busy",1,0,true,2},Case{"rolling_changed",1,0,true,2},Case{"contact_changed",1,0,true,2},
            Case{"rolling_changed",2,0,false,2},Case{"contact_changed",1,1,false,1},Case{"contact_changed",1,2,false,1},
            Case{"body_publication",1,0,false,1},Case{"writer_refused",1,0,false,1},Case{"identity_expired",1,0,false,1}}) {
        auto s=surface_ride_program_cases::prepare_with(15,true);if(!s.ready)return;
        program::GroundMotionRequest r{s.request.binding,15,s.request.sequence,s.request.step,240,{-5,0,1},0x37030,true};
        check(program::queue_ground_motion("ride",r,121).empty(),"the turn is queued");
        stumble=one.why;stumbles=one.failures;
        fixture::step(130);surface_ride_program_cases::pad(0x8000,130);
        program::execute_air_motion(3,131,stumbling_writer);
        check(air_writer_calls==1,"the first step is tried");
        const std::uint64_t at=one.after==2?241:150;
        fixture::step(at);surface_ride_program_cases::pad(0x8000,at);
        if(one.after==1){fixture::observed.airborne=true;fixture::observed.state=201;fixture::observed.contacts=0;}
        program::execute_air_motion(3,at+1,stumbling_writer);
        program::execute_air_motion(3,at+2,stumbling_writer);
        const bool landed=surface_ride_program_cases::submitted(r.sequence);
        if(landed!=one.lands || air_writer_calls!=one.calls)
            std::cerr<<"ground retry "<<one.why<<" failures="<<one.failures<<" after="<<one.after<<": calls="<<air_writer_calls<<" landed="<<landed<<"\n";
        check(landed==one.lands && air_writer_calls==one.calls,"only an unwritten turn gets the next step, and once");
        if(landed)check(written.source.step==fixture::observed.physics_step && written.request.velocity[0]==-5,"from that step's reading");
    }
}
inline void run() {bodies();rolling_wheels();requests();second_step();surface_ride_program_cases::restore();}
}
