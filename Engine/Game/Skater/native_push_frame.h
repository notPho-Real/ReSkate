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
enum class NativePushFrameStatus {
    not_sampled,ready,owner_unavailable,contract_unavailable,snapshot_unavailable,
    inconsistent_sign,inconsistent_axis,invalid_speed,changed_snapshot
};
inline const char* native_push_frame_status_name(NativePushFrameStatus status) noexcept {
    switch(status) {
    case NativePushFrameStatus::not_sampled:return "not_sampled";
    case NativePushFrameStatus::ready:return "ready";
    case NativePushFrameStatus::owner_unavailable:return "owner_unavailable";
    case NativePushFrameStatus::contract_unavailable:return "contract_unavailable";
    case NativePushFrameStatus::snapshot_unavailable:return "snapshot_unavailable";
    case NativePushFrameStatus::inconsistent_sign:return "inconsistent_sign";
    case NativePushFrameStatus::inconsistent_axis:return "inconsistent_axis";
    case NativePushFrameStatus::invalid_speed:return "invalid_speed";
    case NativePushFrameStatus::changed_snapshot:return "changed_snapshot";
    }
    return "unknown";
}
// Read the authenticated native push producer's cached frame in the original
// physics callback. Its board axis is a copy, not an alias of the current rigid
// body8 transform. Physical support and travel coherence belong to the caller;
// requiring component equality here would erase valid inputs during board motion.
// This never polls input, advances a clock or writes any native field.
// Double reads reject a witnessed publication boundary.
template<class Reader,class Current>
std::optional<NativePushFrame> read_native_push_frame(Reader&& read,Current&& current,
        std::uintptr_t base,std::uintptr_t core,std::uintptr_t context,
        NativePushFrameStatus* status=nullptr) noexcept {
    namespace a=game::build::v20260929::push_frame;
    const auto reject=[&](NativePushFrameStatus reason)->std::optional<NativePushFrame> {
        if(status)*status=reason;
        return std::nullopt;
    };
    const auto pointer=[](std::uintptr_t p){return p>=0x10000 && p<0x00007fffffff0000ULL && !(p&7);};
    if(!pointer(base) || !pointer(core) || !pointer(context) || !current())return reject(NativePushFrameStatus::owner_unavailable);
    auto update=a::update_prefix,increment=a::increment_prefix;
    if(!read(base+a::update,update) || update!=a::update_prefix ||
       !read(base+a::increment,increment) || increment!=a::increment_prefix)return reject(NativePushFrameStatus::contract_unavailable);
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
    if(!sample(before))return reject(NativePushFrameStatus::snapshot_unavailable);
    const float sign=(before.request_word&a::reverse_mask)?-1.f:1.f;
    if(before.direction_sign!=sign)return reject(NativePushFrameStatus::inconsistent_sign);
    double axis2{};
    for(unsigned i=0;i<3;++i) {
        const auto axis=before.board_axis[i],push=before.push_axis[i];
        if(!std::isfinite(axis) || !std::isfinite(push) ||
           std::abs(push-sign*axis)>.001f)return reject(NativePushFrameStatus::inconsistent_axis);
        axis2+=static_cast<double>(axis)*axis;
    }
    for(float value:{before.requested_speed,before.fallback_speed,before.forward_speed})
        if(!std::isfinite(value) || std::abs(value)>=1000)return reject(NativePushFrameStatus::invalid_speed);
    if(axis2<=.5 || axis2>=1.5)return reject(NativePushFrameStatus::inconsistent_axis);
    if(!sample(after))return reject(NativePushFrameStatus::snapshot_unavailable);
    if(before!=after)return reject(NativePushFrameStatus::changed_snapshot);
    if(!current())return reject(NativePushFrameStatus::owner_unavailable);
    if(status)*status=NativePushFrameStatus::ready;
    return before;
}
}
