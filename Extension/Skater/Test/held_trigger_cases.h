#pragma once
// RT held since before the edge, for a transfer or a drop. In the old games the
// search for the far ramp runs at every step while the button is down, so how
// long before the edge it went down never mattered.
namespace held_trigger_cases {
using namespace dingosdk;
namespace cp=control_program;
enum class Fault {none,let_go,let_go_late,other_rider,second_flight,landed_since,no_start,late,unguided,turning};
struct Case {
    unsigned hz=60,lead=900;   // Milliseconds from the press to the edge.
    bool turns{};              // On the flat the press turns the board first.
    unsigned state=100;        // 103 under the wheels' last step on a ramp.
    Fault fault=Fault::none;
};
struct Result {std::string why="not asked";bool flown{},turned{},claimed{};};
inline unsigned writes{};
inline Result fly(const Case& c) {
    const unsigned gap=1000/c.hz;
    cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();fixture::delivery={};
    fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
    fixture::publication_available=fixture::motion_missing=fixture::motion_state_mismatch=fixture::motion_owner_changed=false;
    fixture::motion_state_override=0;fixture::root_missing=fixture::root_nonfinite=false;
    fixture::motion_position={11,22,33};fixture::motion_velocity={4,5,6};
    auto def=definition();def.capture_triggers=3;def.observe_motion=true;
    def.balance=skater_control::BalancePolicy{1500,1500,500,0xf030,0x9030,3,0};
    def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
    auto& f=fixture::observed;
    f.airborne=false;f.state=100;f.mode=1;f.contacts=0xc000;f.flip_id=-1;
    Result result;input::PadOutput pad{};
    check(cp::configure("held",def,100).empty(),"held trigger configures");
    const std::uint64_t press=120,edge=press+c.lead;
    std::uint64_t sequence=0,now=100;
    const auto poll=[&](std::uint64_t at) {
        cp::tick(at,true);cp::observe(0,pad,at,true);
    };
    poll(100);
    bool landed=false;
    for(now=100+gap;now<edge;now+=gap) {
        // A turn takes about 0.4 s: the game's own 101, and back to riding.
        const bool turning=result.turned && now<press+(c.fault==Fault::turning?c.lead:400u) && now>press+30;
        f.state=turning?101:((now+gap>=edge)?c.state:100u);
        if(c.fault==Fault::landed_since && !landed && now>press+400) {
            landed=true;++f.airborne_episode;++f.air_departure;++f.contact_generation;
        }
        fixture::step(now,c.hz);
        pad.right_trigger=(now+1>=press && !(c.fault==Fault::let_go && now>press+200))?std::uint8_t{255}:std::uint8_t{};
        poll(now+1);
        if(!sequence)if(const auto down=cp::press("held",17,0,false,now+1);down && down->sequence) {
            sequence=down->sequence;
            if(c.turns)result.turned=cp::support_turn("held",
                {17,sequence,now+100,skater_control::RevertSide::frontside},now+1).empty();
        }
    }
    check(sequence!=0,"the press is seen");
    if(c.turns)check(result.turned,"and turns the board on the flat");
    now=edge;
    ++f.airborne_episode;if(c.fault==Fault::second_flight)++f.airborne_episode;
    if(c.fault==Fault::other_rider)++f.owner_generation;
    f.airborne=true;f.state=201;f.mode=2;f.contacts=0;f.airborne_started_known=c.fault!=Fault::no_start;f.airborne_started_at=edge;
    // The ramp is found a little later in the fall.
    const std::uint64_t found=edge+(c.fault==Fault::late?1560u:120u);
    for(;now<found;now+=gap) {fixture::step(now,c.hz);poll(now+1);}
    fixture::step(now,c.hz);poll(now+1);++now;
    if(const auto held=cp::press("held",17,sequence,true,now))result.claimed=held->claimed;
    if(c.fault==Fault::let_go_late) {pad.right_trigger=0;poll(++now);}
    const auto bound=cp::binding("held",now);
    if(!bound){result.why="no binding";return result;}
    cp::AirMotionRequest request{*bound,17,sequence,f.physics_step,now+60,{5,3,6},9,{.05f,.00001f,1.5f,.25f},0x30};
    request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
    request.face.owner.value=8;request.face.lip=true;request.face.guide.on=c.fault!=Fault::unguided;
    request.redirect_clear=true;
    result.why=cp::queue_air_motion("held",request,now);
    if(!result.why.empty())return result;
    writes=0;
    cp::execute_air_motion(3,now+2,[](const cp::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
        ++writes;applied=e.request.velocity;return true;
    });
    const auto receipt=cp::air_motion_receipt("held");
    result.flown=writes==1 && receipt && receipt->state==cp::AirMotionReceipt::State::submitted;
    return result;
}
inline void expect(const Case& c,bool good,const char* what) {
    const auto got=fly(c);
    if(got.flown!=good)std::cerr<<what<<": "<<c.hz<<" Hz, "<<c.lead<<" ms before the edge, "
        <<(c.turns?"turned":"ramp")<<": "<<(got.why.empty()?"no write":got.why)<<", claimed "<<got.claimed<<"\n";
    check(got.flown==good,what);
}
inline void run() {
    for(const unsigned hz:{30u,60u,120u})for(const bool turns:{false,true}) {
        for(const unsigned lead:{300u,600u,1200u,2400u,5000u})for(const unsigned state:{100u,103u})
            expect({hz,lead,turns,state},true,"RT held since before the edge finds the ramp");
        expect({hz,900,turns,100,Fault::let_go_late},true,"let go after the ramp was found");
        expect({hz,900,turns,100,Fault::let_go},false,"let go before the edge");
        expect({hz,900,turns,100,Fault::other_rider},false,"another rider");
        expect({hz,900,turns,100,Fault::second_flight},false,"not the next flight");
        expect({hz,900,turns,100,Fault::landed_since},false,"a flight in between");
        expect({hz,900,turns,100,Fault::no_start},false,"no known take-off");
        expect({hz,900,turns,100,Fault::late},false,"a held press has an end");
        expect({hz,900,turns,100,Fault::unguided},false,"only a guided start takes one");
    }
    // Over the edge while the board still comes round.
    for(const unsigned hz:{30u,60u,120u})expect({hz,300,true,100,Fault::turning},true,"the turn ends with the ground");
    cp::cancel_all();fixture::reset_frame();
}
}
