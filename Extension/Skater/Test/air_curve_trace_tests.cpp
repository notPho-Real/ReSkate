#include "Extension/Skater/air_curve_trace.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <thread>
#include <type_traits>

#if defined(DINGOSDK_DEV_TOOLS)
namespace {
using namespace dingosdk::air_curve_trace;
namespace t=dingosdk::game::build::v20260929::trajectory;
namespace spawn=dingosdk::game::build::v20260929::client_source_spawn;
constexpr dingosdk::skater_control::Owner trace_fixture_rider{100000,200000,300000,400000,500000};
constexpr std::uintptr_t trace_fixture_object=600000;
constexpr std::uintptr_t caller=trace_fixture_rider.base+spawn::air_position_return;
void check(bool value,const char* message) {
    if(!value){std::fprintf(stderr,"%s\n",message);std::abort();}
}
void snapshots() {
    Curve curve{{1,2,3},{4,5,6},{7,8,9},{10,11,12},1,0};
    unsigned reads{},fault{};
    bool changed{};
    const auto read=[&](std::uintptr_t at,auto& value) {
        if(++reads==fault)return false;
        using T=std::remove_reference_t<decltype(value)>;
        if constexpr(std::is_same_v<T,std::uintptr_t>) {
            if(at==trace_fixture_rider.core+t::core_object)value=trace_fixture_object;
            else if(at==trace_fixture_rider.rig || at==trace_fixture_object+t::object_context)value=trace_fixture_rider.context;
            else return false;
        } else if constexpr(std::is_same_v<T,Vector>) {
            if(at==trace_fixture_object+t::requested_velocity)value=curve.requested;
            else if(at==trace_fixture_object+t::reference_velocity)value=curve.reference;
            else if(at==trace_fixture_object+t::curve_position)value=curve.origin;
            else if(at==trace_fixture_object+t::curve_velocity){value=curve.velocity;if(changed)curve.velocity[2]+=1;}
            else return false;
        } else {
            if(at==trace_fixture_object+t::query_pending)value=curve.pending;
            else if(at==trace_fixture_object+t::curve_selected)value=curve.selected;
            else return false;
        }
        return true;
    };
    const auto pending=observe(trace_fixture_rider,trace_fixture_object,read);
    check(pending.known && pending.curve==curve,"retain pending, requested and previous curve independently");
    const auto count=reads;
    for(unsigned i=1;i<=count;++i) {
        reads=0;fault=i;
        check(!observe(trace_fixture_rider,trace_fixture_object,read).known,"partial read cannot claim a curve");
    }
    fault=0;
    curve.pending=0;curve.selected=1;
    const auto selected=observe(trace_fixture_rider,trace_fixture_object,read);
    check(selected.known && selected.curve==curve && selected.curve.velocity!=selected.curve.requested,
        "selection is not request equality");
    changed=true;
    check(!observe(trace_fixture_rider,trace_fixture_object,read).known,"unstable curve");
    changed=false;
    check(!observe(trace_fixture_rider,trace_fixture_object+1,read).known,"replaced object");
    auto other=trace_fixture_rider;
    ++other.context;
    check(!observe(other,trace_fixture_object,read).known,"replaced context");
    curve.origin[1]=std::numeric_limits<float>::infinity();
    check(!observe(trace_fixture_rider,trace_fixture_object,read).known,"invalid curve");
}
void tracing() {
    Tracker tracker;
    Flight flight{trace_fixture_rider,trace_fixture_object,21,3,2,11,3219,3219,100};
    dingosdk::skater_control::Frame frame{};
    frame.owner=trace_fixture_rider;frame.owner_generation=21;frame.airborne_episode=3;frame.air_departure=2;
    frame.valid=true;frame.airborne=true;frame.physics_step=3219;frame.state=201;
    check(flight.matches(frame),"identity");
    for(unsigned k=0;k<9;++k) {
        auto other=frame;
        switch(k) {
        case 0:other.valid=false;break;
        case 1:++other.owner.entity;break;
        case 2:++other.owner_generation;break;
        case 3:++other.airborne_episode;break;
        case 4:++other.air_departure;break;
        case 5:--other.physics_step;break;
        case 6:other.airborne=false;break;
        case 7:other.rail_family=true;break;
        case 8:other.state=404;break;
        }
        check(!flight.matches(other),"reject unrelated sample");
    }
    check(!tracker.begin({}) && tracker.begin(flight),"activate bounded flight");
    check(!tracker.next(trace_fixture_rider.rig,0,100).ordinal && !tracker.next(1,caller,100).ordinal,"pinned caller and rig");
    const auto first=tracker.next(trace_fixture_rider.rig,caller,100);
    check(first.ordinal==1 && first.flight.sequence==11 && !first.flight.submitted,"refusal retained");
    flight.submitted=true;flight.published=true;++flight.sequence;
    check(tracker.begin(flight),"next request");
    std::thread worker([&] {
        for(unsigned i=1;i<=Tracker::capacity;++i) {
            const auto point=tracker.next(trace_fixture_rider.rig,caller,120);
            check(point.ordinal==i && point.flight.sequence==12 && point.flight.submitted,"bounded cross-thread observation");
        }
    });
    worker.join();
    check(!tracker.next(trace_fixture_rider.rig,caller,120).ordinal && !tracker.watching(trace_fixture_rider.rig),"row cap");
    check(tracker.begin(flight) && !tracker.next(trace_fixture_rider.rig,caller,100+Tracker::lifetime_ms).ordinal,"timeout");
    check(tracker.begin(flight) && !tracker.next(trace_fixture_rider.rig,caller,99).ordinal,"time regression");
    flight.rail=true;
    check(tracker.begin(flight),"rail readback");
    for(unsigned k=1;k<=Tracker::rail_capacity;++k) {
        const auto row=tracker.next(trace_fixture_rider.rig,caller,125);
        check(row.ordinal==k && row.flight.rail && row.flight.sequence==flight.sequence,"rail owner and ordinal");
    }
    check(!tracker.next(trace_fixture_rider.rig,caller,125).ordinal && !tracker.watching(trace_fixture_rider.rig),"rail cap");
    flight.rail=false;
    check(tracker.begin(flight) && !tracker.next(trace_fixture_rider.rig,caller,126).flight.rail,"reset for next RT flight");
    check(tracker.begin(flight) && !tracker.begin({}) && !tracker.watching(trace_fixture_rider.rig),"new invalid observation retires old tag");
}
}
int main() {snapshots();tracing();std::puts("air curve readback and tracking checks passed");}
#else
#ifdef DINGOSDK_AIR_CURVE_OBSERVER
#error DEV observer present outside DEV
#endif
int main() {}
#endif
