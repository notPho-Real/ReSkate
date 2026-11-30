#pragma once
#include "Engine/Game/Build/20260929/arcade_held_flip.h"
#include "Engine/Game/Build/20260929/native_actor.h"
#include <cmath>
#include <optional>

namespace dingosdk {
// Read-only observation of an original ActorController call. Matching a model
// view establishes scope, not physical animation or completion. Reads are not atomic.
struct NativeActorObservation {
    std::uintptr_t actor{},asset{};
    std::array<std::uint32_t,4> guid_words{};
    float tick{},duration{};
};
// Unknown types remain unknown, including derived parameter types. A missing
// parameter object is distinct from an explicit unmirrored initialization.
enum class NativeActorParameterStatus { absent,unsupported,unreadable,valid };
struct NativeActorParameters {
    NativeActorParameterStatus status{NativeActorParameterStatus::unreadable};
    std::array<float,4> orientation{};
    std::array<float,3> position{};
    float scale{},start_tick{},facing{};
    std::uint8_t mirrored{},orientation_valid{};
};
template<class Reader>
NativeActorParameters read_native_actor_parameters(
    Reader&& read,std::uintptr_t base,std::uintptr_t parameters) noexcept {
    namespace layout=game::build::v20260929::native_actor;
    NativeActorParameters result;
    if(!parameters){result.status=NativeActorParameterStatus::absent;return result;}
    const auto pointer=[](std::uintptr_t p) {
        return p>=0x10000 && p<0x00007fffffff0000ULL && !(p&7);
    };
    std::uintptr_t type{},interface_type{},after_type{},after_interface{};
    if(!pointer(base) || !pointer(parameters) || !read(parameters,type) ||
       !read(parameters+layout::parameters_interface,interface_type))return result;
    if(type!=base+layout::parameters_type || interface_type!=base+layout::parameters_interface_type) {
        result.status=NativeActorParameterStatus::unsupported;return result;
    }
    if(!read(parameters+layout::orientation,result.orientation) ||
       !read(parameters+layout::position,result.position) ||
       !read(parameters+layout::scale,result.scale) ||
       !read(parameters+layout::start_tick,result.start_tick) ||
       !read(parameters+layout::facing,result.facing) ||
       !read(parameters+layout::mirrored,result.mirrored) ||
       !read(parameters+layout::orientation_valid,result.orientation_valid) ||
       !read(parameters,after_type) || after_type!=type ||
       !read(parameters+layout::parameters_interface,after_interface) || after_interface!=interface_type)
        return result;
    for(auto value:result.orientation)if(!std::isfinite(value))return result;
    for(auto value:result.position)if(!std::isfinite(value))return result;
    if(!std::isfinite(result.scale) || !std::isfinite(result.start_tick) ||
       !std::isfinite(result.facing) || result.mirrored>1 || result.orientation_valid>1)return result;
    result.status=NativeActorParameterStatus::valid;
    return result;
}
template<class Reader>
std::optional<NativeActorObservation> read_native_actor_observation(
    Reader&& read,std::uintptr_t base,std::uintptr_t actor,
    std::uintptr_t view,std::uintptr_t expected_view) noexcept {
    namespace layout=game::build::v20260929::arcade_held_flip;
    const auto pointer=[](std::uintptr_t p) {
        return p>=0x10000 && p<0x00007fffffff0000ULL && !(p&7);
    };
    if(!pointer(base) || !pointer(actor) || !pointer(view) || view!=expected_view)return std::nullopt;
    NativeActorObservation result;result.actor=actor;
    std::uintptr_t type{},after{},after_type{};
    if(!read(actor+layout::actor_asset,result.asset) || !pointer(result.asset) ||
       !read(result.asset,type) || type!=base+layout::actor_type ||
       !read(result.asset-layout::asset_guid_prefix,result.guid_words) ||
       !read(actor+layout::actor_time,result.tick) || !std::isfinite(result.tick) ||
       !read(actor+layout::actor_duration,result.duration) || !std::isfinite(result.duration) ||
       result.duration<=0 || result.duration>=10000 ||
       !read(actor+layout::actor_asset,after) || after!=result.asset ||
       !read(result.asset,after_type) || after_type!=type)return std::nullopt;
    return result;
}
}
