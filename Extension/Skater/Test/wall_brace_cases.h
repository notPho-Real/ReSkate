#pragma once
#include "Extension/Skater/wall_brace.h"
// The two falls of AC325 beside a wall, then who is not protected.
// Uses the fixture of surface_ride_program_cases.h, included before it.
namespace wall_brace_cases {
using namespace dingosdk;
namespace program=control_program;
using surface_ride_program_cases::pad;
using surface_ride_program_cases::button_y;
constexpr std::uint64_t core=3;
struct Row {std::uint64_t at;unsigned state;std::array<float,3> root;std::array<float,3> velocity;bool y;};
inline std::uint64_t covered(std::uint64_t now) {return transfer_guide::landing_shield().covers(core,now);}
inline void place(unsigned state,const std::array<float,3>& root,const std::array<float,3>& velocity) {
    auto& f=fixture::observed;
    f.state=state;f.airborne=state>=200;f.mode=2;f.contacts=0;f.flip_id=1;
    if(state==100){f.mode=1;f.contacts=0xc000;f.flip_id=-1;}
    fixture::redirect_pose=true;fixture::redirect_up={0,1,0};fixture::redirect_position=root;
    fixture::motion_position=root;fixture::motion_velocity=velocity;
}
inline bool setup(program::WallBrace& brace,const std::array<float,3>& root) {
    transfer_guide::landing_shield().drop();
    auto s=surface_ride_program_cases::prepare_with(14,true);if(!s.ready)return false;
    pad(0,130);
    place(103,root,{-1.7f,0,4.7f});fixture::step(140);pad(0,140);
    brace={s.request.binding,1u<<15,600,{48.40f,.9f,1.5f},{1,0,0}};
    return true;
}
// Held Y: the press is read at one step and the game picks its wipeout at the next.
inline void recorded() {
    constexpr std::array rows{
        Row{165,103,{48.54f,.19f,1.51f},{-1.24f,3.03f,3.81f},false},
        Row{208,200,{48.49f,.32f,1.65f},{-1.30f,3.65f,4.08f},false},
        Row{248,201,{48.48f,.44f,1.76f},{-.35f,4.09f,2.95f},true},
        Row{280,201,{48.43f,.55f,1.92f},{-1.38f,3.80f,3.49f},true}};
    for(const bool named:{false,true}) {
        program::WallBrace brace;if(!setup(brace,rows[0].root))return;
        if(named)check(program::brace_wall("ride",brace,141).empty(),"the measured wall is taken");
        for(const auto& row:rows) {
            place(row.state,row.root,row.velocity);fixture::step(row.at);pad(row.y?button_y:std::uint16_t{0},row.at);
            check(!covered(row.at) || row.y,"nothing is withheld before the press");
        }
        check((covered(282)!=0)==named,"the wipeout one step after Y is withheld beside the named wall");
    }
}
inline void refused() {
    for(unsigned fault=0;fault<9;++fault) {
        program::WallBrace brace;if(!setup(brace,{48.54f,.19f,1.51f}))return;
        if(fault==1)brace.point[0]=47;                 // 1.5 m away.
        if(fault==2)brace.point[2]=9;                  // Along the wall, far off.
        if(fault==3)brace.valid_until=200;
        check(program::brace_wall("ride",brace,141).empty(),"taken");
        place(fault==4?100u:201u,{48.49f,.32f,1.65f},{-1,3,4});
        if(fault==5)fixture::observed.rail_family=true;
        if(fault==6)fixture::observed.state=504;
        fixture::step(208);
        pad(fault==7?std::uint16_t{0}:fault==8?std::uint16_t{0x4000}:button_y,208);
        check((covered(210)!=0)==(fault==0),"only a jump with Y down beside the wall is protected");
    }
}
inline void ends() {
    program::WallBrace brace;if(!setup(brace,{48.54f,.19f,1.51f}))return;
    check(program::brace_wall("ride",brace,141).empty(),"taken");
    place(201,{48.49f,.32f,1.65f},{-1,3,4});fixture::step(208);pad(button_y,208);pad(0,220);
    check(covered(300)!=0,"a tap counts for a third of a second");
    // A landing is judged by the game as always.
    place(100,{48.6f,0,2.6f},{0,0,4});fixture::step(320);pad(0,320);
    check(!covered(321),"and not on the ground");
    if(!setup(brace,{48.54f,.19f,1.51f}))return;
    for(unsigned bad=0;bad<6;++bad) {
        auto b=brace;
        if(bad==0)b.out={1,.1f,0};
        if(bad==1)b.out={.5f,0,0};
        if(bad==2)b.valid_until=141+wall_brace::longest_arm_ms+1;
        if(bad==3)++b.binding.epoch;
        if(bad==4)b.controls=1u<<4;
        if(bad==5)b.point[1]=std::numeric_limits<float>::quiet_NaN();
        check(!program::brace_wall("ride",b,141).empty(),"a bad wall is refused");
    }
    check(!program::brace_wall("other",brace,141).empty(),"and so is another plugin's");
    transfer_guide::landing_shield().drop();
}
// AC327 pack20: A came after the touch, and the game chose its wipeout in the very step the board
// stopped. A caller may ask for the touch itself to be forgiven, before any button.
inline void touched() {
    constexpr std::array rows{
        Row{165,103,{48.54f,.19f,1.51f},{-1.24f,3.03f,3.81f},false},
        Row{208,200,{48.49f,.32f,1.65f},{-1.30f,3.65f,4.08f},false},
        Row{248,201,{48.48f,.44f,1.76f},{-3.35f,4.09f,2.95f},false},
        Row{280,201,{48.43f,.55f,1.92f},{0,2.10f,.1f},false}};
    for(const bool forgiven:{false,true}) {
        program::WallBrace brace;if(!setup(brace,rows[0].root))return;
        brace.controls=(1u<<12)|(1u<<15);brace.unpressed=forgiven;
        check(program::brace_wall("ride",brace,141).empty(),"two buttons may name one wall");
        for(const auto& row:rows){place(row.state,row.root,row.velocity);fixture::step(row.at);pad(0,row.at);}
        check((covered(282)!=0)==forgiven,"a touch before the press is forgiven only when asked for");
        const auto before=covered(282);
        place(201,rows[3].root,{0,1.8f,0});fixture::step(313);pad(0x1000,313);
        check(covered(314)!=0 && covered(314)!=before,"either button's own press starts its own time");
        place(100,{48.6f,0,2.6f},{0,0,4});fixture::step(420);pad(0,420);
        check(!covered(421),"the ground is judged as always");
    }
    // Leaning on a wall never makes a rider safe for good.
    program::WallBrace brace;if(!setup(brace,rows[0].root))return;
    brace.unpressed=true;bool ended=false;
    for(std::uint64_t at=165;at<1400;at+=33) {
        brace.valid_until=at+300;check(program::brace_wall("ride",brace,at).empty(),"the wall is measured again");
        place(201,rows[3].root,{0,-1,0});fixture::step(at);pad(0,at);
        if(at>165+transfer_guide::longest_shield_ms+40)ended=ended || !covered(at+1);
        if(at>165+transfer_guide::longest_shield_ms+40)check(!covered(at+1),"one touch is forgiven for one shield's time");
    }
    check(ended,"and it ended");
}
inline void run() {recorded();touched();refused();ends();fixture::redirect_pose=false;surface_ride_program_cases::restore();}
}
