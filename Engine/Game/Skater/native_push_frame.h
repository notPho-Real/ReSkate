#pragma once
#include "Engine/Game/Build/20260929/push_frame.h"
#include <array>
#include <cmath>
#include <optional>

namespace dingosdk {
// Actual native push inputs, not a force measurement or successful action.
// In particular a reversed axis remains readable evidence, not an unavailable
// observation that would hide an incompatible stance commitment.
struct NativePushFrame {
    std::array<float,3> board_axis{},push_axis{};
    float direction_sign{},requested_speed{},fallback_speed{},forward_speed{};
    std::uint32_t request_word{};
    bool operator==(const NativePushFrame&) const=default;
    bool follows(const std::array<float,3>& travel) const noexcept {
        double dot{},axis2{},speed2{};
        for(unsigned i=0;i<3;++i) {
            if(!std::isfinite(travel[i]) || !std::isfinite(push_axis[i]))return false;
            dot+=static_cast<double>(push_axis[i])*travel[i];
            axis2+=static_cast<double>(push_axis[i])*push_axis[i];
            speed2+=static_cast<double>(travel[i])*travel[i];
        }
        return axis2>.5 && axis2<1.5 && speed2>=.25 && dot>.99*std::sqrt(axis2*speed2);
    }
};
// Borrow the authenticated owner and physical board8 axis from the same
// original physics callback. This never polls input, advances a clock or writes
// any native field. Double reads reject a witnessed publication boundary.
template<class Reader,class Current>
std::optional<NativePushFrame> read_native_push_frame(Reader&& read,Current&& current,
        std::uintptr_t base,std::uintptr_t core,std::uintptr_t context,
        const std::array<float,3>& physical_board_axis) noexcept {
    namespace a=game::build::v20260929::push_frame;
    const auto pointer=[](std::uintptr_t p){return p>=0x10000 && p<0x00007fffffff0000ULL && !(p&7);};
    if(!pointer(base) || !pointer(core) || !pointer(context) || !current())return std::nullopt;
    auto update=a::update_prefix,increment=a::increment_prefix;
    if(!read(base+a::update,update) || update!=a::update_prefix ||
       !read(base+a::increment,increment) || increment!=a::increment_prefix)return std::nullopt;
    const auto sample=[&](NativePushFrame& value) {
        std::uintptr_t owner_context{};
        return read(core+a::core_context,owner_context) && owner_context==context &&
            read(context+a::board_axis,value.board_axis) && read(context+a::push_axis,value.push_axis) &&
            read(context+a::direction_sign,value.direction_sign) &&
            read(context+a::requested_speed,value.requested_speed) &&
            read(context+a::fallback_speed,value.fallback_speed) &&
            read(context+a::forward_speed,value.forward_speed) &&
            read(context+a::request_word,value.request_word);
    };
    NativePushFrame before,after;
    if(!sample(before))return std::nullopt;
    const float sign=(before.request_word&a::reverse_mask)?-1.f:1.f;
    if(before.direction_sign!=sign)return std::nullopt;
    double axis2{};
    for(unsigned i=0;i<3;++i) {
        const auto axis=before.board_axis[i],push=before.push_axis[i],physical=physical_board_axis[i];
        if(!std::isfinite(axis) || !std::isfinite(push) || !std::isfinite(physical) ||
           std::abs(axis-physical)>.001f || std::abs(push-sign*axis)>.001f)return std::nullopt;
        axis2+=static_cast<double>(axis)*axis;
    }
    for(float value:{before.requested_speed,before.fallback_speed,before.forward_speed})
        if(!std::isfinite(value) || std::abs(value)>=1000)return std::nullopt;
    if(axis2<=.5 || axis2>=1.5 || !sample(after) || before!=after || !current())return std::nullopt;
    return before;
}
}
