#pragma once
// Body flips on the Deck, 2026-12-31 (AC325), off a 3 m quarter pipe: four of
// four fell. The game turned them at about 250 degrees a second, and the landing
// came 1.05 s after the start. It turns faster only while the stick is held, and
// the stick was let go at the start.
#include "Engine/Game/Skater/moves.h"
#include <cmath>
namespace flip_turns {
using namespace dingosdk;
inline moves::BodyObservation turned_to(float degrees,float climb,bool assist=false) {
    constexpr float unit=3.14159265f/180;
    moves::BodyObservation seen;
    seen.valid=seen.hands=seen.turning=true;seen.climb=climb;seen.assist=assist;
    const float a=degrees*unit;
    seen.up=std::cos(a);
    seen.axes=std::array<float,6>{0,std::cos(a),std::sin(a),0,-std::sin(a),std::cos(a)};
    return seen;
}
// Milliseconds since the start and degrees turned, from the first back flip.
struct Turned {unsigned ms;float degrees;};
constexpr std::array<Turned,12> recorded{{{0,0},{110,15},{200,35},{260,44},{390,73},{460,87},{520,103},{640,137},{730,164},{840,170},{930,181},{1060,183}}};
inline void recorded_flip_holds_the_stick() {
    moves::BodyFlipInput flip;
    auto first=turned_to(-167,1);first.turning=false;
    check(flip.start(*moves::find("back_flip"),false,1000,first),"the recorded flip starts");
    for(std::size_t i=0;i<recorded.size();++i) {
        const auto out=flip.poll(1000+recorded[i].ms,true,true,turned_to(-167-recorded[i].degrees,1-static_cast<float>(i)));
        check(out.owned && out.hands && out.left_y==-32767,"half way round the stick still asks for more speed, and the hands stay on");
    }
}
// The game's own step: a pull towards its speed, more of it with the stick, and
// near the ground a speed that ends level with the landing if less than half a turn is left.
struct Flown {float left{};bool hands_at_landing{},dropped{},let_go{};};
inline Flown fly(const char* name,float from,float needs,unsigned air_ms,float gain,unsigned step=17) {
    moves::BodyFlipInput flip;
    auto first=turned_to(from,3);first.turning=false;
    (void)flip.start(*moves::find(name),false,1000,first);
    const float way=std::string_view(name)=="front_flip"?1.f:-1.f;
    float turned=0,speed=250,rate=0;bool hands=true;Flown result;
    for(unsigned ms=0;ms<=air_ms;ms+=step) {
        const float left=std::remainder(needs-turned,360.f);
        const bool assist=ms+400>=air_ms;
        const auto out=flip.poll(1000+ms,true,true,turned_to(from+way*turned,static_cast<float>(air_ms)/2-static_cast<float>(ms),assist));
        const float dt=static_cast<float>(step)/1000;
        const float stick=out.owned?static_cast<float>(out.left_y)*way/32767:0.f;
        speed=std::clamp(speed+stick*gain*dt,0.f,720.f);
        if(assist && left>0 && ms<air_ms)speed=std::min(720.f,left*1000/static_cast<float>(air_ms-ms));
        rate+=(speed-rate)*.3f;turned+=rate*dt;
        if(hands && !out.hands) {
            result.let_go=true;
            if(turned<180 || ms*2<air_ms || std::cos((from+way*turned)*3.14159265f/180)<-.3f)result.dropped=true;
        }
        hands=out.hands;
    }
    result.left=std::remainder(needs-turned,360.f);result.hands_at_landing=hands;return result;
}
inline void flips_end_level_with_the_landing() {
    // From past upright on a steep ramp back onto it (85 degrees), from flat to flat, and up a kicker onto flat.
    struct Case {const char* name;float from,needs;};
    for(const auto& c:{Case{"back_flip",-103,342},Case{"front_flip",-103,378},Case{"back_flip",0,360},Case{"front_flip",0,360},Case{"back_flip",-30,330}})
        for(const float gain:{500.f,900.f,1500.f})for(unsigned air=1050;air<=2600;air+=50) {
            const auto done=fly(c.name,c.from,c.needs,air,gain);
            const auto why=std::string(c.name)+" from "+std::to_string(c.from)+" gain "+std::to_string(gain)+" air "+std::to_string(air)+" left "+std::to_string(done.left);
            check(!done.dropped,("hands stay on until it is safe: "+why).c_str());
            check(std::abs(done.left)<35,("the board meets the landing: "+why).c_str());
            check(!done.hands_at_landing && done.let_go,("the hands are off before the landing: "+why).c_str());
        }
}
inline void unread_axes_change_nothing() {
    moves::BodyFlipInput flip;
    auto seen=turned_to(0,1);seen.axes.reset();seen.turning=false;
    check(flip.start(*moves::find("front_flip"),false,1000,seen),"a flip starts without the board's axes");
    seen.turning=true;
    const auto out=flip.poll(1016,true,true,seen);
    check(out.owned && out.hands && !out.left_y,"and without them the stick is let go at the start, as before");
}
inline void cases() {recorded_flip_holds_the_stick();flips_end_level_with_the_landing();unread_axes_change_nothing();}
}
