#include "Engine/Game/Skater/action_delivery.h"
#include <cstdlib>
#include <iostream>
using dingosdk::skater_control::ActionDelivery;
namespace {
unsigned checks{};
void check(bool value,const char* why) {
    ++checks;
    if (!value) { std::cerr << why << '\n'; std::exit(1); }
}
}
int main() {
    using P=ActionDelivery::Phase;
    ActionDelivery state;
    check(state.snapshot(1).phase==P::unavailable,"no manufactured receipt before native arm");
    state.begin(1,100);
    check(!state.initialize(1,101) && !state.commit(1,101),"arm is neither native commit nor initialization");
    check(!state.intent(1,101),"intent requires an accepted request");
    check(!state.request(2,2,101) && !state.request(1,-1,101),"foreign ticket and absent selection refused");
    check(!state.request(1,2,99),"future receipt cannot be backdated");
    check(state.request(1,2,101),"actual request site publishes selection");
    check(!state.request(1,3,102) && state.snapshot(1).selection==2,"repeat cannot relabel the original request");
    check(!state.commit(1,102),"queued request cannot prove native intent delivery");
    check(state.intent(1,102),"native intent write recorded separately");
    check(!state.initialize(1,103),"intent alone cannot prove actor initialization");
    check(state.commit(1,103),"native motion commit observed");
    check(state.snapshot(1).phase==P::committed && !state.snapshot(1).initialized_at,
        "prediction commit remains distinct from advancing actor evaluation");
    check(state.commit(1,104) && state.snapshot(1).committed_at==103,"repeated commits retain original provenance");
    check(!state.initialize(1,103),"later evidence cannot reverse the observation clock");
    check(state.initialize(1,105),"advancing native evaluation confirms initialization");
    const auto initialized=state.snapshot(1);
    check(initialized.requested_at==101 && initialized.intent_at==102 &&
        initialized.committed_at==103 && initialized.initialized_at==105,"all native delivery stages retain their original times");
    check(!state.cancel(1,106) && !state.commit(1,106) && !state.initialize(1,106),
        "cleanup cannot rewrite initialized evidence as cancellation or repeat initialization");
    for (const bool expired : {false,true}) {
        state.begin(2,200);
        check(state.request(2,3,201) && state.intent(2,202),"second ticket independently acquires delivery evidence");
        check(state.cancel(2,203,expired),"native cancellation or deadline is terminal");
        check(state.snapshot(2).phase==(expired?P::expired:P::cancelled) &&
            state.snapshot(2).ended_at==203,"terminal cause stays explicit");
        check(!state.commit(2,204) && !state.initialize(2,204),"late callbacks cannot revive cancelled input");
        check(state.snapshot(1).phase==P::unavailable,"overwritten ticket is explicitly unavailable, not the new request");
    }
    state.begin(3,0);
    check(state.request(3,2,0) && state.intent(3,0) && state.commit(3,0) && state.initialize(3,0),
        "zero clock origin is valid; phase rather than timestamp zero establishes evidence");
    state.begin(0,300);
    check(state.snapshot(3).phase==P::unavailable && !state.request(0,2,300),"zero/retired ticket never aliases another action");
    std::cout << checks << " native action delivery checks passed\n";
}
