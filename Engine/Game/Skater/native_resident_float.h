#pragma once
#include "native_resident_bool.h"
#include <cmath>

namespace dingosdk {
// An occupied local or inherited graph value. This is an IK control input,
// never proof of contact or of a physical stance. Unallocated/default-only
// properties stay unavailable; this reader never allocates or writes a cell.
struct NativeFloatObservation {
    float value{};
    std::uintptr_t view{};
};
template<class Reader,class Current,class Resolve>
std::optional<NativeFloatObservation> read_native_resident_float(Reader&& read,Current&& current,
        Resolve&& resolve,std::uintptr_t base,std::uintptr_t view,const NativePropertyGuid& expected) noexcept {
    namespace a=game::build::v20260929::animation_values;
    namespace n=game::build::v20260929::native_actor;
    namespace c=game::build::v20260929::arcade_held_flip;
    namespace e=game::build::v20260929::effects;
    const auto pointer=native_tag_binding_detail::pointer;
    if(!current() || !pointer(base) || !pointer(view) || expected==NativePropertyGuid{})return std::nullopt;
    const auto descriptor=resolve();
    const auto identity=[&] {
        NativePropertyGuid guid{};std::uint16_t compartment{};std::uintptr_t type{},secondary{};
        return pointer(descriptor) && read(descriptor-c::asset_guid_prefix,guid) && guid==expected &&
            read(descriptor+e::asset_compartment,compartment) &&
            game::build::v20260929::native_pose::resident_compartment(compartment) &&
            read(descriptor+a::type,type) && type==base+a::float_type &&
            read(descriptor+a::secondary_type,secondary) && secondary==base+a::float_secondary;
    };
    std::uint32_t key{};
    if(!current() || !identity() || !read(descriptor+a::key,key) || (key>>24)!=sizeof(float))return std::nullopt;
    const auto index=(key>>12)&0x7ff;
    if(index>a::last_value || (index&3))return std::nullopt;
    std::array<std::uintptr_t,8> seen{},parents{};
    std::size_t depth{};
    for(;depth<seen.size();++depth) {
        if(!pointer(view))return std::nullopt;
        for(std::size_t i=0;i<depth;++i)if(seen[i]==view)return std::nullopt;
        seen[depth]=view;
        std::uintptr_t page{};
        if(!read(view+n::view_pages+(key&0xfff)*sizeof(std::uintptr_t),page))return std::nullopt;
        if(page) {
            std::uint32_t occupied{};
            if(!pointer(page) || !read(page+a::occupied+(index>>5)*sizeof(std::uint32_t),occupied))return std::nullopt;
            if(occupied&(1u<<(index&31))) {
                NativeFloatObservation result;result.view=view;
                std::uintptr_t after{};std::uint32_t after_key{},after_occupied{};
                if(!read(page+index,result.value) || !std::isfinite(result.value) ||
                   !read(descriptor+a::key,after_key) || after_key!=key ||
                   !read(view+n::view_pages+(key&0xfff)*sizeof(std::uintptr_t),after) || after!=page ||
                   !read(page+a::occupied+(index>>5)*sizeof(std::uint32_t),after_occupied) ||
                   !(after_occupied&(1u<<(index&31))))return std::nullopt;
                for(std::size_t i=0;i<depth;++i)
                    if(!read(seen[i]+n::view_parent,after) || after!=parents[i])return std::nullopt;
                if(!current() || !identity())return std::nullopt;
                return result;
            }
        }
        if(!read(view+n::view_parent,parents[depth]))return std::nullopt;
        view=parents[depth];
    }
    return std::nullopt;
}
}
