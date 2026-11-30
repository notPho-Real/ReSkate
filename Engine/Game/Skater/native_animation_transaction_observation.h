#pragma once
#include "Engine/Game/Skater/native_actor_observation.h"
#include "Engine/Game/Skater/native_bool_default.h"

namespace dingosdk {
struct NativeClipParameters {
    NativeActorParameterStatus status{NativeActorParameterStatus::unreadable};
    float start{};
    std::uint32_t count{};
    std::array<float,4> items{};
};
template<class Reader>
NativeClipParameters read_native_clip_parameters(Reader&& read,std::uintptr_t base,std::uintptr_t parameters) noexcept {
    namespace a=game::build::v20260929::native_actor;
    NativeClipParameters result;
    if(!parameters){result.status=NativeActorParameterStatus::absent;return result;}
    std::uintptr_t type{},secondary{},after{};
    if(parameters<0x10000 || (parameters&7) || !read(parameters,type) ||
       !read(parameters+a::parameters_interface,secondary))return result;
    const bool plain=type==base+a::clip_parameters_type && secondary==base+a::clip_parameters_interface_type;
    if(!plain && (type!=base+a::nd_parameters_type || secondary!=base+a::nd_parameters_interface_type)) {
        result.status=NativeActorParameterStatus::unsupported;return result;
    }
    if(!read(parameters+a::clip_parameters_start,result.start) || !std::isfinite(result.start))return result;
    if(!plain && (!read(parameters+a::nd_count,result.count) || result.count>result.items.size()))return result;
    for(std::uint32_t i=0;i<result.count;++i)
        if(!read(parameters+a::nd_items+i*sizeof(float),result.items[i]) || !std::isfinite(result.items[i]))return result;
    if(!read(parameters,after) || after!=type || !read(parameters+a::parameters_interface,after) || after!=secondary)return result;
    result.status=NativeActorParameterStatus::valid;return result;
}
// Mirrors the read-only lookup in 11dcd40. Missing cells inherit through view+8;
// a bounded/cyclic/unreadable chain is unknown. Never allocates a property page.
template<class Reader>
std::optional<bool> read_native_bool_view(Reader&& read,std::uintptr_t base,std::uintptr_t descriptor,std::uintptr_t view) noexcept {
    namespace a=game::build::v20260929::animation_values;
    namespace n=game::build::v20260929::native_actor;
    std::uintptr_t type{},secondary{};std::uint32_t key{};
    if(!read(descriptor+a::type,type) || type!=base+a::bool_type ||
       !read(descriptor+a::secondary_type,secondary) || secondary!=base+a::bool_secondary ||
       !read(descriptor+a::key,key))return std::nullopt;
    if(!(key>>24))return read_native_bool_default(read,base,descriptor);
    const auto index=(key>>12)&0x7ff;
    if(index>a::last_value)return std::nullopt;
    std::array<std::uintptr_t,8> seen{};
    for(std::size_t depth=0;depth<seen.size();++depth) {
        if(!view)return read_native_bool_default(read,base,descriptor);
        if(view<0x10000 || (view&7))return std::nullopt;
        for(std::size_t i=0;i<depth;++i)if(seen[i]==view)return std::nullopt;
        seen[depth]=view;
        std::uintptr_t page{},after{};std::uint32_t occupied{},after_key{};
        if(!read(view+n::view_pages+(key&0xfff)*sizeof(std::uintptr_t),page))return std::nullopt;
        if(page) {
            if(page<0x10000 || (page&7) || !read(page+a::occupied+(index>>5)*sizeof(std::uint32_t),occupied))return std::nullopt;
            if(occupied&(1u<<(index&31))) {
                std::uint8_t value{};
                if(!read(page+index,value) || value>1 || !read(descriptor+a::key,after_key) || after_key!=key ||
                   !read(view+n::view_pages+(key&0xfff)*sizeof(std::uintptr_t),after) || after!=page)return std::nullopt;
                return value!=0;
            }
        }
        if(!read(view+n::view_parent,view))return std::nullopt;
    }
    return std::nullopt;
}
struct NativeStateFlowObservation {
    std::uintptr_t controller{},asset{},child{},view{};
    std::array<std::uint32_t,4> guid{};
    std::uint8_t mirrored{};
};
template<class Reader>
std::optional<NativeStateFlowObservation> read_native_stateflow(Reader&& read,std::uintptr_t base,
    std::uintptr_t controller,std::uintptr_t context) noexcept {
    namespace a=game::build::v20260929::native_actor;
    namespace c=game::build::v20260929::arcade_held_flip;
    const auto pointer=[](std::uintptr_t p){return p>=0x10000 && p<0x00007fffffff0000ULL && !(p&7);};
    NativeStateFlowObservation result;result.controller=controller;
    std::uintptr_t type{},after{};
    if(!pointer(controller) || !pointer(context) || !read(controller,type) || type!=base+a::stateflow_type ||
       !read(controller+a::stateflow_asset,result.asset) || !pointer(result.asset) ||
       !read(result.asset,type) || type!=base+a::stateflow_asset_type ||
       !read(result.asset-c::asset_guid_prefix,result.guid) ||
       !read(controller+a::stateflow_child,result.child) || (result.child && !pointer(result.child)) ||
       !read(controller+a::stateflow_mirrored,result.mirrored) || result.mirrored>1 ||
       !read(context+c::evaluation_view,result.view) || !pointer(result.view) ||
       !read(controller+a::stateflow_asset,after) || after!=result.asset ||
       !read(controller,after) || after!=base+a::stateflow_type)return std::nullopt;
    return result;
}
}
