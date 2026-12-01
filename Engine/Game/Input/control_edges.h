#pragma once
#include "physical_controls.h"
#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace dingosdk::input {
// Immutable ordering compiled before the input callback. The caller keeps the
// sole physical baseline, clock and journal; these functions only enumerate
// changes into that journal. They never poll a device or run plugin code.
class ControlEdges {
public:
    // An empty value has no rules or controller actions. Public construction
    // also keeps optional<T> instantiation portable across the supported compilers.
    constexpr ControlEdges()=default;
    static constexpr std::size_t maximum_controls=18;
    static constexpr std::size_t direction_count=8;
    static constexpr std::optional<ControlEdges> make(
            std::span<const unsigned> controls,std::span<const std::int16_t> directions,
            unsigned trigger) noexcept {
        if(controls.size()>maximum_controls || directions.size()!=direction_count ||
           !trigger || trigger>255)return std::nullopt;
        ControlEdges result;
        unsigned seen{};
        for(const auto control:controls) {
            if(control>=maximum_controls || (seen&(1u<<control)))return std::nullopt;
            seen|=1u<<control;
            result.controls_[result.size_++]=static_cast<std::uint8_t>(control);
        }
        seen=0;
        for(std::size_t i=0;i<directions.size();++i) {
            const auto direction=directions[i];
            if(!valid_direction(direction) || !direction || (seen&(1u<<direction)))return std::nullopt;
            seen|=1u<<direction;
            result.ranks_[static_cast<std::size_t>(direction)]=static_cast<std::uint8_t>(i);
        }
        result.ranks_[0]=direction_count;
        result.trigger_=static_cast<std::uint8_t>(trigger);
        return result;
    }
    template<class Emit>
    bool direction(std::int16_t before,std::int16_t after,Emit&& emit) const
            noexcept(noexcept(emit(ControlToken{}))) {
        if(!valid_direction(before) || !valid_direction(after))return false;
        if(before==after)return true;
        const auto press=[&] {if(after)emit({ControlSource::direction,after,ControlEdge::press});};
        const auto release=[&] {if(before)emit({ControlSource::direction,before,ControlEdge::release});};
        if(ranks_[static_cast<std::size_t>(after)]<ranks_[static_cast<std::size_t>(before)]) {press();release();}
        else {release();press();}
        return true;
    }
    template<class Emit>
    void buttons(PhysicalControls before,PhysicalControls after,Emit&& emit) const
            noexcept(noexcept(emit(ControlToken{}))) {
        for(std::size_t i=0;i<size_;++i) {
            const auto control=controls_[i];
            if(control<16) {
                const auto mask=static_cast<std::uint16_t>(std::uint16_t{1}<<control);
                if((after.buttons^before.buttons)&mask)
                    emit({ControlSource::buttons,static_cast<std::int16_t>(control),
                        after.buttons&mask?ControlEdge::press:ControlEdge::release});
            } else {
                const bool pressed_now=control==16?after.lt>=trigger_:after.rt>=trigger_;
                const bool was=control==16?before.lt>=trigger_:before.rt>=trigger_;
                if(pressed_now!=was)emit({ControlSource::triggers,static_cast<std::int16_t>(control-16),
                    pressed_now?ControlEdge::press:ControlEdge::release});
            }
        }
    }
private:
    static constexpr bool valid_direction(std::int16_t value) noexcept {
        return value>=0 && value<=9 && value!=5;
    }
    std::array<std::uint8_t,maximum_controls> controls_{};
    std::array<std::uint8_t,10> ranks_{};
    std::size_t size_{};
    std::uint8_t trigger_{};
};
}
