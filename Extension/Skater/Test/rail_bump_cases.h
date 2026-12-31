#pragma once
// Riding into a kerb puts the board in state 605 for some steps, and the game
// can choose a grind from there. That needs the grind button like any other.
// Recorded on AC325: state 100 to 605, no button, a 50-50 about 0.25 s later.
namespace rail_bump_cases {
using namespace dingosdk;
namespace cp=control_program;
using Decision=cp::RailEntryDecision;
using grind_target::deny_new_air_proposal;
inline grind_target::AirProposal bump(unsigned family,Decision decision,std::uint64_t sequence) {
    // Owner 14, session 6 and step 17465 are the recording's.
    return {{1,2,3,4,5},{decision,0,6,14,sequence,100,17465,605},605,family,0,0,6};
}
inline bool withheld(grind_target::AirProposal before) {
    auto after=before;after.selected=1;
    return deny_new_air_proposal(before,after);
}
inline void selection() {
    for(const unsigned family:{100u,600u}) {
        check(withheld(bump(family,Decision::deny,0)),"a kerb bumped without the button is not ground");
        check(withheld(bump(family,Decision::unknown,0)),"nor when the last read is late");
        check(!withheld(bump(family,Decision::allow,77)),"the button grinds it");
        check(!withheld(bump(family,Decision::deny,77)),"a held button is never refused in a bump");
        check(!withheld(bump(family,Decision::unknown,77)),"nor when the last read is late");
        check(!withheld(bump(family,Decision::stock,0)),"with the rule off the game chooses");
        for(const unsigned from:{100u,101u,103u}) {
            auto entering=bump(family,Decision::deny,0);entering.intent.state=from;
            check(withheld(entering),"the first step of the bump, before it is published, counts too");
        }
        auto rail=bump(family,Decision::deny,0);rail.intent.state=401;
        check(!withheld(rail),"a grind already running is left alone");
        auto pressed=bump(family,Decision::deny,0);
        auto after=pressed;after.selected=1;after.intent.sequence=78;
        check(!deny_new_air_proposal(pressed,after),"a press during the choice counts");
    }
    for(const unsigned family:{0u,200u,400u,500u})
        check(!withheld(bump(family,Decision::deny,0)),"another kind of action is not a bump");
    for(const unsigned state:{600u,604u,606u,601u}) {
        auto other=bump(600,Decision::deny,0);other.state=state;
        check(!withheld(other),"no other state of that family is touched");
    }
}
// What the program publishes while a real button is held through the bump.
inline void button() {
    for(const bool held:{false,true}) {
        cp::cancel_all();fixture::reset_frame();
        fixture::rider={1,2,3,4,5};fixture::diagnostic_active=false;
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
        auto def=definition();
        def.capture_buttons=0xf38f;def.capture_triggers=3;def.control_order={14,15,12,13,8,9,16,17};
        def.rail_entry=cp::RailEntryPolicy{15,0x37030};
        auto& f=fixture::observed;
        f.airborne=false;f.state=100;f.mode=1;f.contacts=0xc000;f.flip_id=-1;f.selection_generation=1;f.sampled_at=7000;
        check(cp::configure("bump",def,7000).empty(),"the bump program configures");
        input::PadOutput up{},y{};y.buttons=0x8000;
        fixture::step(7001);cp::observe(0,up,7002,true);
        fixture::step(7017);cp::observe(0,held?y:up,7018,true);
        check((cp::rail_entry(fixture::rider,7018).decision==Decision::allow)==held,"the button allows a grind while riding");
        f.state=605;++f.action_generation;
        for(unsigned at=7034;at<7200;at+=16) {
            fixture::step(at);cp::observe(0,held?y:up,at+1,true);
            const auto intent=cp::rail_entry(fixture::rider,at+1);
            grind_target::AirProposal before{fixture::rider,intent,605,600,0,0,6};
            check(withheld(before)==!held,"through the whole bump only the button lets it grind");
        }
        cp::observe(0,up,7201,true);
        check(withheld({fixture::rider,cp::rail_entry(fixture::rider,7201),605,600,0,0,6}),"letting go ends that");
    }
    cp::cancel_all();fixture::reset_frame();
}
inline void run() {selection();button();}
}
