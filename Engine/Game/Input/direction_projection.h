#pragma once
#include "physical_controls.h"
#include "event_sequence.h"
#include <type_traits>

namespace dingosdk::input {
// Interpretation of an existing direction edge, never another physical edge.
// The caller supplies cone and magnitude policy; original time/identity survive
// qualification within an unchanged eight-way direction.
struct DirectionQualification {
    std::int16_t value{};
    std::uint64_t at{};
};
struct AxisProjection {
    unsigned positive{}, negative{}, axis_multiplier{}, cross_multiplier{};
    bool horizontal{};
    bool valid() const noexcept {
        return positive>0 && positive<=32767 && negative>0 && negative<=32768 &&
            axis_multiplier>0 && axis_multiplier<=16 && cross_multiplier>0 && cross_multiplier<=16;
    }
    std::int16_t positive_code() const noexcept {return horizontal?6:8;}
    std::int16_t negative_code() const noexcept {return horizontal?4:2;}
    std::int16_t sample(PhysicalControls controls) const noexcept {
        if(!valid())return 0;
        const auto pad=controls.buttons&15u;
        if(pad)return pad==(horizontal?8u:1u)?1:pad==(horizontal?4u:2u)?-1:0;
        const int axis=horizontal?controls.x:controls.y, cross=horizontal?controls.y:controls.x;
        const auto magnitude=static_cast<unsigned>(axis<0?-axis:axis);
        const auto transverse=static_cast<unsigned>(cross<0?-cross:cross);
        return magnitude*axis_multiplier>=transverse*cross_multiplier &&
            (axis>=static_cast<int>(positive) || axis<=-static_cast<int>(negative)) ?
            static_cast<std::int16_t>(axis>0?1:-1):0;
    }
};
template<class Event>
bool qualify_direction(const Event& event,DirectionQualification& value,
                       std::int16_t sign,std::uint64_t now) noexcept {
    if(!sign || (sign!=1 && sign!=-1) || event.token.source!=ControlSource::direction ||
       event.token.edge!=ControlEdge::press || event.owners || value.value || now<event.at)return false;
    value={sign,now};return true;
}
template<class Event>
struct DirectionThrows {
    const Event* prior{};
    const Event* latest{};
    int prior_sign{},latest_sign{};
    std::uint64_t qualified_at{};
    bool fresh(std::uint64_t now,std::uint64_t window,bool inclusive) const noexcept {
        return latest && latest->at<=now && (inclusive?now-latest->at<=window:now-latest->at<window);
    }
    template<std::size_t Capacity=100>
    EventMatch<Capacity> match(std::uint64_t now,std::uint64_t window,bool inclusive) const noexcept {
        static_assert(Capacity>=2);
        if(!fresh(now,window,inclusive) || (latest->at!=now && qualified_at!=now) ||
           !prior || prior_sign!=-latest_sign || prior->at>now ||
           (inclusive?now-prior->at>window:now-prior->at>=window))return {};
        auto result=EventMatch<Capacity>::single(*prior);
        result.events[result.count++]=latest->sequence;result.last_at=latest->at;return result;
    }
};
// Sideways jitter within one qualified throw must not restart its clock.
// Return the two original event identities; a later token-name search could
// select different edges and incorrectly renew or backdate recognition.
template<class Events,class Qualification>
auto direction_throws(const Events& events,std::uint64_t after,std::uint64_t now,
                      std::int16_t positive,std::int16_t negative,bool projected,
                      Qualification&& qualification,std::uint32_t reject=~std::uint32_t{0}) noexcept {
    using Event=std::remove_cvref_t<decltype(events[0])>;
    DirectionThrows<Event> result;
    bool separate=true;
    for(const auto& event:events) {
        if(event.sequence<=after || event.at>now || event.token.source!=ControlSource::direction)continue;
        auto value=qualification(event);
        if(value.at>now)value={};
        if(!value.value)separate=true;
        const int sign=event.token.code==positive?1:event.token.code==negative?-1:projected?value.value:0;
        if(event.token.edge!=ControlEdge::press || (event.owners&reject) || !sign)continue;
        if(!projected || separate || sign!=result.latest_sign) {
            result.prior=result.latest;result.prior_sign=result.latest_sign;
            result.latest=&event;result.latest_sign=sign;result.qualified_at=projected?value.at:0;
        }
        separate=false;
    }
    return result;
}
}
