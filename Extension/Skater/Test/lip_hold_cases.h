#pragma once
// Stalls on a lip. The game begins its catch (603) with the left stick down or
// sideways at the lip, and never did without it. In AC343 straight down then
// stalled the board, and every catch with a sideways part became an ordinary
// grind along the lip. In a stall the same down makes the game drop back in
// (604). So a plugin can keep the whole stick from the game, and can give it
// straight down at the lip, whatever the player holds.
namespace lip_hold_cases {
using namespace dingosdk;
namespace program=control_program;
using program::Hold;
using steer_hold_cases::base;
using steer_hold_cases::ride;
constexpr std::uint16_t dpad_down=2,button_y=0x8000;
inline input::PadOutput pad_of(std::int16_t x,std::int16_t y,std::uint16_t buttons=button_y) {
    input::PadOutput pad{};
    pad.buttons=buttons;pad.left_x=x;pad.left_y=y;
    return pad;
}
inline void begin() {
    program::cancel_all();
    fixture::rider={1,2,3,4,5};fixture::diagnostic_active=false;
    fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    ride(base);
    auto def=definition();def.control_order={12,13,14,15,8,16,6,9,17,7};def.capture_buttons=0xf38f;
    check(program::configure("lip",def,base).empty(),"the lip program configures");
    fixture::step(base+1);
    program::observe(0,input::PadOutput{},base+2,true);
}
inline input::PadOutput given(std::uint64_t now,input::PadOutput pad) {
    program::observe(0,pad,now,true);
    program::mask(0,pad);
    return pad;
}
inline std::string ask(Hold kind,std::uint64_t now,bool active=true,const char* owner="lip") {
    return program::hold(owner,kind,active,now);
}
inline void enter(unsigned state,std::uint64_t now) {
    auto& f=fixture::observed;
    f.state=state;f.airborne=state==200 || state==201;f.rail_family=state>=400 && state<500;
    f.contacts=f.airborne?0u:0xc000u;++f.action_generation;
    fixture::step(now);
}
inline bool neutral(const input::PadOutput& pad) {return !pad.left_x && !pad.left_y;}
inline bool down(const input::PadOutput& pad) {return !pad.left_x && pad.left_y<=-32000;}
inline void rests() {
    begin();
    check(given(base+3,pad_of(-30000,20000)).left_x==-30000,"without a hold the game has the stick");
    check(ask(Hold::rest,base+4).empty(),"a riding board's stick can rest");
    for(const auto& pad:{pad_of(-30000,0),pad_of(30000,0),pad_of(0,32000),pad_of(0,-32000),pad_of(20000,-20000)})
        check(neutral(given(base+5,pad)),"no direction reaches the game");
    check(neutral(given(base+103,pad_of(9000,-32000))),"it lasts a tenth of a second");
    check(given(base+104,pad_of(9000,-32000)).left_y==-32000,"then the game has the stick again");
}
inline void rests_in_a_stall() {
    for(const unsigned state:{603u,400u,401u,402u,403u,404u}) {
        begin();
        enter(state,base+10);
        static_cast<void>(given(base+11,pad_of(0,0,0)));
        check(ask(Hold::rest,base+12).empty(),"a stalled board's stick can rest");
        check(neutral(given(base+13,pad_of(0,-32000,0))),"down does not drop a stalled board back in");
        check(ask(Hold::rest,base+14,false).empty() && given(base+15,pad_of(0,-32000,0)).left_y==-32000,
            "the stick is back at once when the trick ends");
    }
}
// A direction and Y in a stall is also the game's pressure on the nose or the tail.
inline void no_pressure_in_a_stall() {
    for(const bool held:{false,true}) {
        begin();
        enter(401,base+10);
        static_cast<void>(given(base+11,pad_of(0,0,0)));
        if(held)check(ask(Hold::rest,base+12).empty(),"resting in a stall");
        static_cast<void>(given(base+13,pad_of(0,0,dpad_down)));
        bool pressed=false;
        for(std::uint64_t at=base+15;at<base+60;at+=8) {
            const auto pad=given(at,pad_of(0,0,dpad_down|button_y));
            pressed=pressed || pad.right_x || pad.right_y;
        }
        const auto seen=program::press("lip",15,0,false,base+60);
        check(seen && seen->direction==2,"the plugin reads the press either way");
        check(!held || !pressed,"a resting stick gives no pressure");
    }
}
inline void lips() {
    for(const auto& pad:{pad_of(0,0,dpad_down|button_y),pad_of(0,0,button_y),pad_of(-32000,0),pad_of(32000,0),
            pad_of(0,32000),pad_of(0,-32000)}) {
        begin();
        check(!down(given(base+3,pad)) || pad.left_y<0,"nothing is added without a hold");
        check(ask(Hold::rest,base+4).empty() && ask(Hold::lip,base+4).empty(),"a riding board can ask for the lip");
        check(down(given(base+5,pad)),"the game gets down, from either control and for every direction");
        check(given(base+5,pad).buttons==0,"and no button with it");
        check(ask(Hold::lip,base+6,false).empty() && neutral(given(base+7,pad)),"giving it up leaves the stick resting");
    }
    begin();
    check(ask(Hold::lip,base+4).empty() && down(given(base+103,pad_of(0,0))),"it lasts a tenth of a second");
    check(neutral(given(base+104,pad_of(0,0))),"and then ends by itself");
}
// The game answers down with a turn (101) or the brake at the lip (603) first.
inline void lips_until_caught() {
    for(const unsigned state:{101u,603u,103u,200u,201u,401u,500u,605u}) {
        begin();
        check(ask(Hold::lip,base+3).empty() && down(given(base+4,pad_of(0,0))),"asked for while riding");
        enter(state,base+20);
        const bool going=state==101 || state==603;
        check(down(given(base+21,pad_of(0,0)))==going,"it goes on up to the catch and no further");
        check(ask(Hold::lip,base+22).empty()==going,"and cannot be asked for after it");
    }
}
inline void owners() {
    begin();
    check(!ask(Hold::lip,base+3,true,"other").empty() && !ask(Hold::rest,base+3,true,"other").empty(),
        "another plugin cannot ask");
    check(neutral(given(base+4,pad_of(0,0))),"and nothing is added for it");
    check(ask(Hold::lip,base+5).empty(),"the owner can");
    static_cast<void>(ask(Hold::lip,base+6,false,"other"));
    check(down(given(base+7,pad_of(0,0))),"another plugin cannot end it");
    program::release("lip");
    auto pad=pad_of(0,0);
    check(!program::mask(0,pad) && pad==pad_of(0,0),"a released program adds nothing");
    begin();
    check(neutral(given(base+3,pad_of(0,0))),"a new program does not inherit it");
    check(!ask(Hold::lip,base+2+input::PadOutputs::lifetime_ms+2).empty(),"an old controller read cannot renew it");
}
inline void run() {
    rests();rests_in_a_stall();no_pressure_in_a_stall();lips();lips_until_caught();owners();
    program::cancel_all();fixture::reset_frame();
}
}
