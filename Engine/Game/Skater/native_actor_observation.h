#pragma once
#include "Engine/Game/Build/20260929/arcade_held_flip.h"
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
