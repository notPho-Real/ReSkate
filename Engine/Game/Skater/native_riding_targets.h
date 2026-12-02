#pragma once
#include "Engine/Game/Build/20260929/riding_targets.h"
#include "Engine/Game/Build/20260929/animation_values.h"
#include "Engine/Game/Build/20260929/rigid_bodies.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"
#include <cmath>
#include <optional>

namespace dingosdk {
// Accumulated native skeleton effector positions exported to physics. These are
// animation targets, not rigid ankles, soles, contacts or authoritative stance.
// Keep their source indices and packet identity when comparing coordinate frames.
struct NativeRidingTargets {
    using Position=std::array<float,4>;
    std::uintptr_t packet{};
    std::array<std::int32_t,2> indices{};
    std::array<Position,2> positions{};
    bool operator==(const NativeRidingTargets&) const=default;
};
// Only the original local physics callback supplies the owner lifetime. Exact
// packet/context agreement rejects a partial import; two snapshots reject an
// observed update. Missing targets must not erase independent rigid-body data.
template<class Reader,class Current>
std::optional<NativeRidingTargets> read_native_riding_targets(Reader&& read,Current&& current,
        std::uintptr_t base,std::uintptr_t core,std::uintptr_t context) noexcept {
    namespace a=game::build::v20260929::riding_targets;
    namespace v=game::build::v20260929::animation_values;
    namespace r=game::build::v20260929::rigid_bodies;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(core) || !pointer(context) || !current())return std::nullopt;
    for(const auto& pin:a::contracts) {
        auto bytes=pin.bytes;
        if(!read(base+pin.rva,bytes) || bytes!=pin.bytes)return std::nullopt;
    }
    const auto snapshot=[&]()->std::optional<NativeRidingTargets> {
        NativeRidingTargets out;std::uintptr_t owner_context{};
        std::array<NativeRidingTargets::Position,2> imported{};
        if(!current() || !read(core+r::core_context,owner_context) || owner_context!=context ||
           !read(core+v::frame_source,out.packet) || !pointer(out.packet) ||
           !read(core+a::effector_indices,out.indices) ||
           out.indices[0]<0 || out.indices[1]<0 || out.indices[0]>4095 || out.indices[1]>4095 ||
           out.indices[0]==out.indices[1] ||
           !read(out.packet+a::packet_positions,out.positions) ||
           !read(context+a::context_positions,imported) || imported!=out.positions)return std::nullopt;
        for(const auto& position:out.positions)for(float x:position)
            if(!std::isfinite(x) || std::abs(x)>=100000)return std::nullopt;
        return out;
    };
    const auto before=snapshot(),after=snapshot();
    if(!before || !after || *before!=*after || !current())return std::nullopt;
    return before;
}
}
