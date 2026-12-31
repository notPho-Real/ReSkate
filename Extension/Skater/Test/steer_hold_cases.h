#pragma once
// A plugin's short hold on steering: the board rolls on straight while the
// player's left and right mean something else. Uses this file's fixture.
namespace steer_hold_cases {
using namespace dingosdk;
namespace program=control_program;
inline constexpr std::uint64_t base=5000;
inline void ride(std::uint64_t now) {
    fixture::reset_frame();
    auto& f=fixture::observed;
    f.airborne=false;f.state=100;f.mode=1;f.contacts=0xc000;f.flip_id=-1;f.selection_generation=1;
    f.physics_step=9;f.sampled_at=now;
}
inline input::PadOutput stick() {
    input::PadOutput pad{};
    pad.left_x=-30000;pad.left_y=12000;
    return pad;
}
inline void begin() {
    program::cancel_all();
    fixture::rider={1,2,3,4,5};fixture::diagnostic_active=false;
    fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    ride(base);
    check(program::configure("steer",definition(),base).empty(),"the steering program configures");
    fixture::step(base+1);
    program::observe(0,stick(),base+2,true);
}
// What the game is given for the stick at this time.
inline input::PadOutput given(std::uint64_t now) {
    auto pad=stick();
    program::observe(0,pad,now,true);
    program::mask(0,pad);
    return pad;
}
inline std::string ask(std::uint64_t now,bool active=true,const char* owner="steer") {
    return program::hold(owner,program::Hold::steer,active,now);
}
inline void lease() {
    begin();
    check(given(base+3).left_x==-30000,"the stick steers until a plugin asks");
    check(ask(base+4).empty(),"a riding board's steering can be held");
    auto pad=given(base+5);
    check(pad.left_x==0 && pad.left_y==12000,"only left and right are kept from the game");
    check(given(base+103).left_x==0,"it lasts a tenth of a second");
    check(given(base+104).left_x==-30000,"then the stick steers again by itself");
    fixture::step(base+105);
    static_cast<void>(given(base+106));
    check(ask(base+107).empty() && given(base+108).left_x==0,"it can be asked for again");
    check(ask(base+109,false).empty() && given(base+110).left_x==-30000,"giving it up is at once");
    check(ask(base+111,false).empty(),"giving it up twice is harmless");
}
inline void owners() {
    begin();
    check(!ask(base+3,true,"other").empty() && given(base+4).left_x==-30000,"another plugin cannot hold it");
    check(ask(base+5).empty(),"the owner can");
    static_cast<void>(ask(base+6,false,"other"));
    check(given(base+7).left_x==0,"another plugin cannot give it up");
    program::release("steer");
    auto pad=stick();
    check(!program::mask(0,pad) && pad==stick(),"a released program leaves the stick alone");
    begin();
    check(given(base+3).left_x==-30000,"a new program does not inherit a hold");
}
inline void leaves_the_ground() {
    for(const unsigned state:{101u,103u,200u,201u,401u,500u,605u}) {
        begin();
        check(ask(base+3).empty() && given(base+4).left_x==0,"held while riding");
        auto& f=fixture::observed;
        f.state=state;f.airborne=state==200 || state==201;f.rail_family=state==401;
        ++f.action_generation;
        fixture::step(base+20);
        check(given(base+21).left_x==-30000,"steering comes back when the board stops riding");
        check(!ask(base+22).empty(),"and cannot be held there");
    }
}
inline void stale() {
    begin();
    check(!ask(base+2+input::PadOutputs::lifetime_ms).empty(),"an old controller read cannot renew it");
}
inline void run() {
    lease();owners();leaves_the_ground();stale();
    program::cancel_all();fixture::reset_frame();
}
}
