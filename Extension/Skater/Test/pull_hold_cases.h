#pragma once
// A plugin's short hold on the stick's down. On a ramp the game answers down
// with its sliding turn (state 101) about 40 ms later. In six of six recorded
// slow rides (AC338) that left the board sideways on the steep face, and the
// rider fell. Uses this file's fixture and the riding board of the steer cases.
namespace pull_hold_cases {
using namespace dingosdk;
namespace program=control_program;
using steer_hold_cases::base;
using steer_hold_cases::ride;
constexpr std::uint16_t button_y=0x8000;
inline input::PadOutput stick(std::int16_t y=-32000,std::uint16_t buttons=button_y) {
    input::PadOutput pad{};
    pad.buttons=buttons;pad.left_x=9000;pad.left_y=y;
    return pad;
}
inline void begin() {
    program::cancel_all();
    fixture::rider={1,2,3,4,5};fixture::diagnostic_active=false;
    fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    ride(base);
    auto def=definition();def.control_order={12,13,14,15,8,16,6,9,17,7};def.capture_buttons=0xf38f;
    check(program::configure("pull",def,base).empty(),"the pull program configures");
    fixture::step(base+1);
    program::observe(0,input::PadOutput{},base+2,true);
}
inline input::PadOutput given(std::uint64_t now,input::PadOutput pad=stick()) {
    program::observe(0,pad,now,true);
    program::mask(0,pad);
    return pad;
}
inline std::string ask(std::uint64_t now,bool active=true,const char* owner="pull") {
    return program::hold(owner,program::Hold::pull,active,now);
}
inline void lease() {
    begin();
    check(ask(base+3).empty(),"down can be held back before it is pressed");
    auto pad=given(base+4);
    check(pad.left_y==0 && pad.left_x==9000,"a held down stays from the game, and steering does not");
    const auto seen=program::press("pull",15,0,false,base+4);
    check(seen && seen->direction==2,"the plugin still reads down with the button");
    check(given(base+5,stick(20000)).left_y==20000,"up is never kept");
    check(given(base+102).left_y==0,"it lasts a tenth of a second");
    check(given(base+103).left_y==-32000,"then the game has the stick again by itself");
    fixture::step(base+104);
    static_cast<void>(given(base+105));
    check(ask(base+106).empty() && given(base+107).left_y==0,"it can be asked for again");
    check(ask(base+108,false).empty() && given(base+109).left_y==-32000,"giving it up is at once");
}
inline void owners() {
    begin();
    check(given(base+3).left_y==-32000,"without a hold the game has the stick");
    check(!ask(base+4,true,"other").empty() && given(base+5).left_y==-32000,"another plugin cannot hold it");
    check(ask(base+6).empty(),"the owner can");
    static_cast<void>(ask(base+7,false,"other"));
    check(given(base+8).left_y==0,"another plugin cannot give it up");
    check(program::hold("pull",program::Hold::steer,false,base+9).empty() && given(base+10).left_y==0,
        "giving up steering leaves this one");
    program::release("pull");
    auto pad=stick();
    check(!program::mask(0,pad) && pad==stick(),"a released program leaves the stick alone");
    begin();
    check(given(base+3).left_y==-32000,"a new program does not inherit a hold");
}
inline void leaves_the_ground() {
    for(const unsigned state:{101u,103u,200u,201u,401u,500u,605u}) {
        begin();
        check(ask(base+3).empty() && given(base+4).left_y==0,"held while riding");
        auto& f=fixture::observed;
        f.state=state;f.airborne=state==200 || state==201;f.rail_family=state==401;
        ++f.action_generation;
        fixture::step(base+20);
        check(given(base+21).left_y==-32000,"down comes back when the board stops riding");
        check(!ask(base+22).empty(),"and cannot be held there");
    }
}
inline void stops_at_the_lip() {
    begin();
    check(ask(base+3).empty(),"held on the way up");
    fixture::observed.state=603;++fixture::observed.action_generation;fixture::step(base+20);
    check(given(base+21).left_y==0,"the brake at the lip does not hand the pull over");
    check(ask(base+22).empty(),"and it can be held on there");
}
inline void stale() {
    begin();
    check(!ask(base+2+input::PadOutputs::lifetime_ms).empty(),"an old controller read cannot renew it");
}
inline void run() {
    lease();owners();leaves_the_ground();stops_at_the_lip();stale();
    program::cancel_all();fixture::reset_frame();
}
}
