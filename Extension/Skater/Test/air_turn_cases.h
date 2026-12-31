#pragma once
// Uses the fixture of control_program_tests.cpp, included after surface_ride_program_cases.h.
// A plant at 45 degrees sent the rider off 70 degrees across the board (AC327 pack22), and it
// came down sideways. The board here answers the stick as AC33 measured it.
namespace air_turn_cases {
using namespace dingosdk;
namespace program=control_program;
using surface_ride_program_cases::button_y;
constexpr float degree=.0174532925f;
inline float wrapped(float a) {return std::remainder(a,360*degree);}
struct Board {float angle{},rate{},speed{5.2f};unsigned lag{2};std::array<float,3> stick{};};
inline void turn(Board& b,float stick,float dt) {
    // The stick reaches the board two steps later, and left (negative) turns it the positive way.
    const float want=-(b.lag?b.stick[b.lag-1]:stick)*b.speed;
    b.stick[2]=b.stick[1];b.stick[1]=b.stick[0];b.stick[0]=stick;
    b.rate+=(want-b.rate)*(1-std::exp(-dt/.09f));b.angle+=b.rate*dt;
}
inline program::AirTurn request(float to,bool either) {
    const auto owner=program::binding("ride",130);
    program::AirTurn r;if(owner)r.binding=*owner;
    r.episode=fixture::observed.airborne_episode;r.valid_until=1300;
    r.toward={std::sin(to),0,std::cos(to)};r.either=either;return r;
}
inline bool begin() {
    auto s=surface_ride_program_cases::prepare_with(14,true);if(!s.ready)return false;
    auto& f=fixture::observed;f.airborne=true;f.state=201;f.mode=2;f.contacts=0;f.flip_id=-1;
    f.airborne_started_known=true;f.airborne_started_at=121;fixture::motion_velocity={6,2,-1};
    fixture::board_angle=0;fixture::step(130);
    surface_ride_program_cases::pad(0,130);return true;
}
inline float left(std::uint64_t at,input::PadOutput physical={}) {
    program::observe(0,physical,at,true);auto out=physical;(void)program::mask(0,out);
    return static_cast<float>(out.left_x)/32767.f;
}
inline float fly(float from,float to,bool either,unsigned hz,float* most=nullptr,Board b={}) {
    b.angle=from;fixture::board_angle=from;fixture::step(130);
    check(program::turn_in_air("ride",request(to,either),130).empty(),"a turn in this flight is taken");
    const auto dt=1000/hz;
    for(std::uint64_t at=140;at<1050;at+=dt) {
        turn(b,left(at),static_cast<float>(dt)/1000);fixture::board_angle=b.angle;fixture::step(at,hz);
        if(most)*most=std::max(*most,std::abs(b.angle-from));
    }
    check(std::abs(b.rate)<.5f,"and the board has stopped turning");
    return b.angle;
}
inline void arrives() {
    for(const unsigned hz:{30u,60u})for(float off=-180;off<=180;off+=15)for(const bool either:{false,true}) {
        if(!begin())return;
        const float from=50*degree,to=from+off*degree;float most=0;
        const auto end=fly(from,to,either,hz,&most);
        float error=std::abs(wrapped(end-to))/degree;
        if(either)error=std::min(error,180-error);
        if(error>14)std::cerr<<"air turn "<<off<<" either "<<either<<" hz "<<hz<<" ends "<<error<<" off\n";
        check(error<=14,"the board ends along the asked direction");
        check(most<=(either?90+15:180+15)*degree,"by the shorter way");
    }
}
// The game's own spin is only known from two jumps. Some more or less must not swing it about.
inline void tolerates() {
    for(const unsigned hz:{30u,60u})for(const unsigned lag:{1u,2u,3u})for(const float speed:{4.4f,6.f})
        for(float off=-90;off<=90;off+=15) {
            if(!begin())return;
            Board b;b.lag=lag;b.speed=speed;
            const float to=50*degree+off*degree,end=fly(50*degree,to,true,hz,nullptr,b);
            float error=std::abs(wrapped(end-to))/degree;error=std::min(error,180-error);
            if(error>18)std::cerr<<"air turn "<<off<<" lag "<<lag<<" speed "<<speed<<" hz "<<hz<<" ends "<<error<<" off\n";
            check(error<=18,"a somewhat different spin still ends along the direction");
        }
}
// Whatever the player does next is theirs.
inline void yields() {
    for(unsigned fault=0;fault<9;++fault) {
        if(!begin())return;
        check(program::turn_in_air("ride",request(90*degree,false),130).empty(),"taken");
        fixture::step(140);check(left(140)<-.9f,"the stick is held to the left");
        fixture::step(173);auto& f=fixture::observed;input::PadOutput p{};
        if(fault==1)p.left_x=-20000;
        if(fault==2)p.buttons=0x200;
        if(fault==3)p.buttons=8;
        if(fault==4)++f.airborne_episode;
        if(fault==5){f.airborne=false;f.state=100;f.mode=1;f.contacts=0xc000;++f.air_departure;}
        if(fault==6)check(program::turn_in_air("ride",std::nullopt,173).empty(),"it can be called off");
        if(fault==7)p.left_y=-20000;
        if(fault==8)p.buttons=0x2000; // B, a grab.
        const auto now=left(173,p);
        if(fault==0){check(now<-.9f,"an undisturbed turn goes on");continue;}
        check(now>-.7f,"a player's own direction, another flight or the ground ends the turn");
        if(fault==4||fault==5)continue;
        fixture::step(206);check(left(206)==0,"and it does not come back");
    }
    if(!begin())return;
    check(program::turn_in_air("ride",request(90*degree,false),130).empty(),"taken");
    fixture::step(1310);check(left(1310)==0,"it ends in time");
}
inline void refused() {
    for(unsigned bad=0;bad<7;++bad) {
        if(!begin())return;
        auto r=request(90*degree,false);
        if(bad==1)++r.binding.epoch;
        if(bad==2)++r.episode;
        if(bad==3)r.valid_until=130+program::AirTurn::longest_ms+1;
        if(bad==4)r.toward={.5f,0,0};
        if(bad==5)r.toward={0,1,0};
        if(bad==6)r.valid_until=130;
        check(program::turn_in_air("ride",r,130).empty()==(bad==0),"only a level direction, now, in this flight");
    }
    if(begin())check(!program::turn_in_air("other",request(0,false),130).empty(),"another plugin's is refused");
}
inline void run() {arrives();tolerates();yields();refused();fixture::board_angle=0;surface_ride_program_cases::restore();}
}
