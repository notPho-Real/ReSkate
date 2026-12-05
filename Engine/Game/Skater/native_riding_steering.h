#pragma once
#include "Engine/Game/Build/20260929/riding_steering.h"
#include "Engine/Game/Build/20260929/rigid_bodies.h"
#include "native_resident_bool.h"
#include <cmath>

namespace dingosdk {
// Cached native steering inputs, not a requested turn or physical response.
// These identities name the configured local provider/model, not the supplying
// occupied/inherited/default property view. No consumer coverage is granted.
struct NativeRidingSteering {
    std::uintptr_t core{},context{},provider{},model{},config{};
    float turning{},damping{},hard_turn{},kickturn_override{};
    bool operator==(const NativeRidingSteering&) const=default;
};
// Call only within the existing original local physics observation and retain
// that caller's owner/step/time. Repeated reads reject witnessed changes; they
// neither establish when each producer ran nor advance freshness. In particular,
// current backwards classification/timer cannot authenticate the earlier sign
// selection of cached Turning. Read no live graph cells and invoke no getters.
template<class Reader,class Current>
std::optional<NativeRidingSteering> read_native_riding_steering(Reader&& read,Current&& current,
        std::uintptr_t base,std::uintptr_t core,std::uintptr_t context) noexcept {
    namespace a=game::build::v20260929::animation_values;
    namespace r=game::build::v20260929::riding_steering;
    namespace b=game::build::v20260929::rigid_bodies;
    namespace e=game::build::v20260929::effects;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(core) || !pointer(context) || !current())return std::nullopt;
    for(const auto& pin:r::contracts) {
        auto bytes=pin.bytes;
        if(!read(base+pin.rva,bytes) || bytes!=pin.bytes)return std::nullopt;
    }
    struct Snapshot {
        NativeRidingSteering inputs;
        std::uintptr_t tagged_config{};
        std::array<std::uintptr_t,4> tagged_assets{};
        bool operator==(const Snapshot&) const=default;
    };
    const auto snapshot=[&]()->std::optional<Snapshot> {
        Snapshot out;auto& value=out.inputs;value.core=core;value.context=context;
        std::uintptr_t owner_context{};NativePropertyGuid config_guid{};
        if(!current() || !read(core+b::core_context,owner_context) || owner_context!=context ||
           !read(core+a::provider,value.provider) || !pointer(value.provider) ||
           !read(core+a::model,value.model) || !pointer(value.model) ||
           !read(value.provider+a::input,out.tagged_config))return std::nullopt;
        value.config=out.tagged_config&~std::uintptr_t{4};
        if(!pointer(value.config) || !read(value.config-r::guid_prefix,config_guid) ||
           config_guid!=r::config_guid)return std::nullopt;
        for(std::size_t i=0;i<out.tagged_assets.size();++i) {
            if(!read(value.config+r::config_fields[i],out.tagged_assets[i]))return std::nullopt;
            const auto descriptor=out.tagged_assets[i]&~std::uintptr_t{4};
            NativePropertyGuid guid{};std::uint16_t compartment{};std::uintptr_t type{},secondary{};
            const bool boolean=i==3;
            if(!pointer(descriptor) || !read(descriptor-r::guid_prefix,guid) || guid!=r::property_guids[i] ||
               !read(descriptor+e::asset_compartment,compartment) ||
               !game::build::v20260929::native_pose::resident_compartment(compartment) ||
               !read(descriptor+a::type,type) || type!=base+(boolean?a::bool_type:a::float_type) ||
               !read(descriptor+a::secondary_type,secondary) ||
               secondary!=base+(boolean?a::bool_secondary:a::float_secondary))return std::nullopt;
        }
        if(!read(context+r::turning,value.turning) || !read(context+r::damping,value.damping) ||
           !read(context+r::hard_turn,value.hard_turn) ||
           !read(context+r::kickturn_override,value.kickturn_override))return std::nullopt;
        for(float scalar:{value.turning,value.damping,value.hard_turn,value.kickturn_override})
            if(!std::isfinite(scalar))return std::nullopt;
        return out;
    };
    const auto before=snapshot(),after=snapshot();
    if(!before || !after || *before!=*after || !current())return std::nullopt;
    return before->inputs;
}
}
