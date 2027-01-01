#pragma once
// A one-foot grab let go shortly before a landing (AC395, 2027-01-01, twelve
// drops off a Hollywood roof). The hand stayed on the board until the foot was
// back, about half a second, so he landed folded onto the board: 0.46 to 0.53 m
// above it in the last step but one, against 0.71 to 0.83 m in the others.
// Five of those six fell, none of the other nine did.
// Uses the including file's own check function.
namespace late_release_cases {
using dingosdk::skater_actions::grabs::Lease;
using dingosdk::skater_actions::grabs::RetargetObservation;
namespace catalog=dingosdk::skater_actions::grabs;
struct Drop {unsigned released_ms,landed_ms;bool late;}; // from the press of B
inline constexpr Drop drops[]{
    {416,948,true},{420,948,true},{424,920,true},{430,922,true},{420,958,true},{424,951,true},
    {429,1713,false},{447,1722,false},{420,1712,false},{456,1708,false},{428,1729,false},{448,1748,false}};
inline std::uint64_t hand_off(const catalog::Profile& p,const Drop& drop,std::optional<float> known,bool full) {
    Lease lease;lease.request(&p,1000,true,full);
    const RetargetObservation own{true,true,true,(p.hands&1u)!=0,(p.hands&2u)!=0,p.family,true};
    lease.controls(own,true);
    check(lease.acknowledge(0,1,0,1,true,true,true,p.one_footer),"the grab counts");
    for(std::uint64_t now=1034;now<1000+drop.landed_ms;now+=17) {
        const auto left=static_cast<float>(1000+drop.landed_ms-now)/1000.f;
        lease.refresh(now,now<1000+drop.released_ms,true);
        lease.observe_footer(now,true,true,now>1000+drop.released_ms+60,known?std::optional{left}:std::nullopt);
        const bool hand=lease.controls(own,true).hands!=0;
        if(now<1000+drop.released_ms)check(hand,"a held grab stays, however near the landing");
        else if(!hand || !lease.intent(now))return now-1000;
        // The foot is back after about 0.46 s.
        if(now>1000+drop.released_ms+520)lease.observe_footer(now,true,false,false);
    }
    return drop.landed_ms;
}
inline void hand_leaves_in_time() {
    for(const auto& p:catalog::profiles) {
        if(!p.one_footer)continue;
        for(const auto& drop:drops) {
            const auto off=hand_off(p,drop,1.f,false);
            if(drop.late)check(off<=drop.released_ms+34,"let go near the landing: the hand leaves at once");
            else check(off>drop.released_ms+450,"with time left the foot comes back first, as before");
            check(hand_off(p,drop,{},false)>drop.released_ms+450,"no known landing: as before");
            check(hand_off(p,drop,1.f,true)>drop.released_ms+450,"switched off: as before");
        }
        // Still held when he lands: nothing lets go for him.
        Lease lease;lease.request(&p,1000,true);
        const RetargetObservation own{true,true,true,(p.hands&1u)!=0,(p.hands&2u)!=0,p.family,true};
        lease.controls(own,true);lease.acknowledge(0,1,0,1,true,true,true,p.one_footer);
        for(std::uint64_t now=1034;now<1900;now+=17) {
            lease.refresh(now,true,true);lease.observe_footer(now,true,true,false,static_cast<float>(1900-now)/1000.f);
            check(lease.controls(own,true).hands==p.hands,"a held grab is held to the ground");
        }
        // Readings that say nothing about a landing.
        for(const float odd:{0.f,-1.f,std::numeric_limits<float>::quiet_NaN()})
            check(!Lease::lands_soon(odd),"no landing is known from this");
    }
}
inline void run() {hand_leaves_in_time();}
}
