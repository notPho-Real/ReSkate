#pragma once
// The game took another grab than the one asked for: a plain Indy for Down + B,
// a plain BS for Up + B. The press was never answered, and a second one was
// refused. native_grab_stale_cases.h has the reason.
// Uses the including file's own check function.
namespace wrong_grab_cases {
using dingosdk::skater_actions::grabs::Lease;
using dingosdk::skater_actions::grabs::RetargetObservation;
namespace catalog=dingosdk::skater_actions::grabs;
inline const RetargetObservation clear{true,false,false,false,false,0,false};
inline const RetargetObservation selector{true,false,false,false,false,0,true};
inline const RetargetObservation indy{true,true,true,true,false,1,true};
inline const RetargetObservation tail{true,true,true,true,false,3,true};
inline void one_press_asks_again() {
    for(const bool held:{true,false})for(const char* name:{"tailgrab","benihana","rocket_air"}) {
        Lease lease;const auto* asked=catalog::find(name);
        lease.request(asked,1000,true);
        std::uint64_t now=1034;
        for(;now<1700 && !lease.changing_family();now+=8) {
            lease.refresh(now,held || now<1068,true);
            const auto c=lease.controls(indy,true);
            check(c.hands==(lease.changing_family()?0u:asked->hands),"the hand stays until the family is known");
        }
        check(now>=1080 && now<1300,"a plain grab in place of the one asked for is let go");
        lease.refresh(now,held,true);
        check(!lease.controls(clear,true).hands && lease.controls(selector,true).hands==asked->hands,
            "and asked for again, selector first");
        for(;now<2600;now+=8) {
            lease.refresh(now,held,true);
            if(!lease.controls(indy,true).hands)break;
        }
        check(held==(now>=2600),"a second wrong one opens the hand, but only once the button is up");
    }
}
inline void a_right_grab_is_never_dropped() {
    // Points and the landing rules hang on this one: a grab that counted, or
    // one that needs no selector, keeps the hand for as long as B is held.
    for(const auto& p:catalog::profiles) {
        Lease lease;lease.request(&p,1000,true);
        const RetargetObservation own{true,true,true,(p.hands&1u)!=0,(p.hands&2u)!=0,p.family,true};
        lease.controls(own,true);
        check(lease.acknowledge(p.detail,1,0,1,true,true,true,p.one_footer),"the grab counts");
        for(std::uint64_t now=1034;now<2400;now+=34) {
            lease.refresh(now,true,true);
            check(lease.controls(own,true).hands==p.hands && !lease.changing_family(),"it is held");
            check(lease.controls(indy,true).hands==p.hands,"whatever the game calls it later");
        }
        if(p.control().selector())continue;
        Lease plain;plain.request(&p,1000,true);
        for(std::uint64_t now=1034;now<1900;now+=34) {
            plain.refresh(now,true,true);
            for(int family:{1,2,3,6,9,10})check(plain.controls({true,true,true,true,false,family,true},true).hands==p.hands,
                "a plain grab is not let go for a family left over");
        }
    }
}
inline void rocket_waits_for_the_nose_to_go() {
    const RetargetObservation nose{true,true,true,false,true,6,true};
    Lease lease;lease.request(catalog::find("nosegrab"),1000,true);lease.controls(nose,true);
    lease.request(catalog::find("rocket_air"),1168,true);
    check(!lease.controls(nose,true).hands,"a hand added to a Nosegrab stays a Nosegrab, so it goes first");
    check(!lease.controls(clear,true).hands && lease.controls(selector,true).hands==3u,"then both hands come together");
    // A foot already off the board is put back first, as for Christ Air.
    Lease foot;foot.request(catalog::find("airwalk"),1000,true);foot.controls(nose,true);
    check(foot.acknowledge(0,3,0,3,true,true,true,12),"Airwalk counts");
    foot.observe_footer(1100,true,true,false);foot.request(catalog::find("rocket_air"),1168,true);
    foot.observe_footer(1176,true,true,true);
    check(foot.controls(nose,true).hands==2u && !foot.controls(nose,true).feet,"the hand stays while the foot comes back");
}
inline void second_press_replaces_it() {
    Lease lease;
    lease.request(catalog::find("tailgrab"),1000,true);
    lease.refresh(1060,false,true);
    check(lease.corrects(indy,1060) && !lease.corrects(tail,1060) && !lease.corrects(clear,1060),"only a wrong grab may be replaced");
    lease.request(catalog::find("one_foot_tailgrab"),1168,true);lease.correct(indy);
    check(lease.changing_family() && !lease.controls(indy,true).hands,"the second press lets go of the wrong grab");
    lease.refresh(1300,true,true);
    lease.controls(clear,true);lease.controls(selector,true);
    check(lease.controls(tail,true).feet==0x1000,"and takes its own, foot and all");
    Lease same;
    same.request(catalog::find("benihana"),1000,true);same.refresh(1060,false,true);
    same.request(catalog::find("no_foot"),1168,true);same.correct(indy);
    check(!same.changing_family() && same.controls(indy,true).feet==0x2000,"No Foot goes on from the Indy that is there");
    check(lease.acknowledge(0,1,0,1,true,true,true,8) && !lease.corrects(indy,1310),"a grab that counted is not replaced");
}
inline void run() {one_press_asks_again();a_right_grab_is_never_dropped();rocket_waits_for_the_nose_to_go();second_press_replaces_it();}
}
