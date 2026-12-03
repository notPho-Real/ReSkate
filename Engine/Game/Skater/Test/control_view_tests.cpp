#include "Engine/Game/Skater/native_control_state.h"
#include <cstdlib>
#include <iostream>
using namespace dingosdk::skater_control;
namespace {
unsigned checks{};
void check(bool condition, const char* why) {
    ++checks;
    if (!condition) { std::cerr << why << '\n'; std::exit(1); }
}
}
int main() {
    const Owner rider{1,2,3,4,5};
    Sample ground{true,100,1,{}};
    ground.words[1]=0xc000;
    State producer;
    View first,second;
    const auto one=producer.observe(1000,rider,ground,{true,-1,16},false,1.f/60);
    const auto a=first.publish(one),b=second.publish(one);
    check(a.physics_step==b.physics_step && a.sampled_at==1000,"consumers share the original physics identity and time");
    first.invalidate();
    check(!first.correlate(1000,rider,ground).valid,"session cancellation is effective");
    check(second.correlate(1000,rider,ground).valid && producer.correlate(1000,rider,ground).valid,
        "one session cannot revoke another consumer or the sole producer");
    check(!first.publish(one).valid,"a cancelled session cannot replay its previous physics step");
    const auto two=producer.observe(1016,rider,ground,{true,-1,16},false,1.f/60);
    check(first.publish(two).valid && second.publish(two).valid,"a genuinely new native step is available independently");
    check(two.owner_generation==one.owner_generation && two.physics_step==one.physics_step+1,
        "session cancellation does not manufacture native owner changes");
    check(first.correlate(1166,rider,ground).valid && !first.correlate(1167,rider,ground).valid,
        "the original freshness deadline is unchanged by copying");
    check(!first.correlate(1015,rider,ground).valid,"future physical observations are refused");
    auto air=ground;air.state=200;air.crouch_mode=2;air.words[1]=0;
    check(!first.correlate(1017,rider,air).valid,"client phase cannot replace the original physical phase");
    const auto bound=first.binding_owner_proof(1017,rider,air);
    check(bound.valid && bound.state==100 && bound.sampled_at==1016,"transport correlation retains original phase and clock");
    auto other=rider;++other.entity;
    check(!first.binding_owner_proof(1017,other,ground).valid,"owner replacement revokes transport proof");
    // Report the first failed transport predicate without extending freshness
    // or allowing a new action phase to borrow an older physics publication.
    for(unsigned fault=0;fault<7;++fault) {
        View checked;checked.publish(two);
        auto live=ground;auto identity=rider;auto at=std::uint64_t{1017};
        BindingFailure expected=BindingFailure::none;
        if(fault==1){checked.invalidate();expected=BindingFailure::unpublished;}
        if(fault==2){live.valid=false;expected=BindingFailure::sample;}
        if(fault==3){identity={};expected=BindingFailure::owner;}
        if(fault==4){++identity.entity;expected=BindingFailure::replaced;}
        if(fault==5){at=1015;expected=BindingFailure::future;}
        if(fault==6){at=1167;expected=BindingFailure::expired;}
        BindingFailure reason=BindingFailure::expired;
        const auto result=checked.binding_owner_proof(at,identity,live,&reason);
        check(reason==expected,"binding refusal identifies the original failed check");
        check(result.valid==(fault==0),"binding diagnostics never admit a refused owner");
        check(result==checked.binding_owner_proof(at,identity,live),
            "asking for a reason does not mutate the native observation");
    }
    // Reproduce AC20's live zero selector without replacing the original
    // physics publication. Held input must not acquire an invented action.
    for(const unsigned hz:{30u,60u,120u}) {
        State source; View view;
        const auto original=source.observe(2000,rider,ground,{true,-1,16},false,1.f/static_cast<float>(hz));
        view.publish(original);
        auto unpublished=ground;unpublished.state=0;
        const auto at=2000+1000/hz-1;
        check(view.binding_owner_proof(at,rider,unpublished)==original,
            "a live zero selector preserves only the fresh original transport owner");
        check(!view.correlate(at,rider,unpublished).valid,
            "an unpublished action never inherits prior ground authority");
        check(!view.binding_owner_proof(2151,rider,unpublished).valid,
            "zero selector cannot extend the original transport deadline");
        check(!view.binding_owner_proof(at,other,unpublished).valid,
            "zero selector cannot hide a replaced owner");
        unpublished.valid=false;
        check(!view.binding_owner_proof(at,rider,unpublished).valid,
            "an unreadable selector still revokes transport");
        unpublished.valid=true;
        check(!source.observe(2000+1000/hz,rider,unpublished,{true,-1,16}).valid,
            "zero at the authoritative physics boundary remains invalid");
        check(!view.publish(source.binding_owner_proof(at,rider,ground)).valid,
            "an invalid original publication revokes every consumer");
    }
    const auto flight=producer.observe(1032,rider,air,{true,1,16},false,1.f/60);
    check(first.publish(flight).airborne && second.publish(flight).airborne,"flight has one source episode");
    check(!second.publish(two).valid && !second.correlate(1032,rider,air).valid,"reordered delivery fails closed");
    const auto landing=producer.observe(1048,rider,ground,{true,-1,16},false,1.f/60);
    check(first.publish(landing).air_departure==flight.air_departure+1,"original departure is retained");
    check(second.publish(landing).air_departure==landing.air_departure,"a lagged consumer does not invent another departure");
    producer.invalidate(); first.publish({}); second.publish({});
    check(!first.correlate(1048,rider,ground).valid && !second.correlate(1048,rider,ground).valid,"invalid source withdraws both views");
    const auto resumed=producer.observe(1064,rider,ground,{true,-1,16});
    check(resumed.owner_generation>landing.owner_generation && first.publish(resumed).valid,
        "actual source interruption creates the next owner episode");
    const auto wipeout=producer.observe(1080,rider,ground,{true,-1,16},true);
    check(wipeout.owner_generation>resumed.owner_generation && first.publish(wipeout).valid,"wipeout retains the existing native boundary");
    for (const unsigned hz : {30u,60u,120u}) {
        State source; View view;
        for (unsigned i=0;i<60;++i) {
            const auto now=1000+1000*i/hz;
            const auto native=source.observe(now,rider,ground,{true,-1,16},false,1.f/static_cast<float>(hz));
            const auto copied=view.publish(native);
            check(copied.physics_step==i+1 && copied.sampled_at==now && copied.physics_seconds==1.f/static_cast<float>(hz),
                "view never substitutes client cadence for original physics time");
        }
    }
    std::cout << checks << " shared native observation checks passed\n";
}
