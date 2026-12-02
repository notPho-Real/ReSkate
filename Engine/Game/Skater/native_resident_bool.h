#pragma once
#include "native_bool_commit.h"
#include "Engine/Game/Build/20260929/arcade_held_flip.h"
#include "Engine/Game/Build/20260929/effects.h"
#include "Engine/Game/Build/20260929/native_pose.h"

namespace dingosdk {
using NativePropertyGuid=std::array<std::uint32_t,4>;
// The caller holds the guarded resident-compartment lease and original local animation job.
// Lookup names alone cannot identify a writable per-player property. Require
// the exported GUID, own resident compartment and exact Boolean descriptor.
template<class Reader>
bool native_resident_bool_identity(Reader&& read,std::uintptr_t base,
        std::uintptr_t descriptor,const NativePropertyGuid& expected) noexcept {
    namespace a=game::build::v20260929::animation_values;
    namespace c=game::build::v20260929::arcade_held_flip;
    namespace e=game::build::v20260929::effects;
    NativePropertyGuid guid{};std::uint16_t compartment{};std::uintptr_t type{},secondary{};
    return native_tag_binding_detail::pointer(base) && native_tag_binding_detail::pointer(descriptor) &&
        expected!=NativePropertyGuid{} && read(descriptor-c::asset_guid_prefix,guid) && guid==expected &&
        read(descriptor+e::asset_compartment,compartment) && game::build::v20260929::native_pose::resident_compartment(compartment) &&
        read(descriptor+a::type,type) && type==base+a::bool_type &&
        read(descriptor+a::secondary_type,secondary) && secondary==base+a::bool_secondary;
}
// An occupied Boolean and its supplying animation view. Asset defaults stay
// unavailable so callers can distinguish local publication from inheritance.
// Reading an occupied value does not establish physical or persistent stance.
struct NativeBoolObservation {
    bool value{};
    std::uintptr_t view{};
};
template<class Reader,class Current,class Resolve>
std::optional<NativeBoolObservation> read_native_resident_occupied_bool(Reader&& read,Current&& current,
        Resolve&& resolve,std::uintptr_t base,std::uintptr_t view,const NativePropertyGuid& expected) noexcept {
    namespace a=game::build::v20260929::animation_values;
    namespace n=game::build::v20260929::native_actor;
    const auto pointer=native_tag_binding_detail::pointer;
    if(!current() || !pointer(base) || !pointer(view))return std::nullopt;
    const auto descriptor=resolve();
    const auto identity=[&]{return native_resident_bool_identity(read,base,descriptor,expected);};
    std::uint32_t key{};
    if(!current() || !identity() || !read(descriptor+a::key,key) || (key>>24)!=1)return std::nullopt;
    const auto index=(key>>12)&0x7ff;
    if(index>a::last_value)return std::nullopt;
    struct Link {std::uintptr_t view{},page{},parent{};std::uint32_t occupied{};};
    std::array<Link,8> links{};
    for(std::size_t depth=0;depth<links.size();++depth) {
        if(!pointer(view))return std::nullopt;
        for(std::size_t i=0;i<depth;++i)if(links[i].view==view)return std::nullopt;
        auto& link=links[depth];link.view=view;
        const auto page_offset=n::view_pages+(key&0xfff)*sizeof(std::uintptr_t);
        const auto occupied_offset=a::occupied+(index>>5)*sizeof(std::uint32_t);
        const auto mask=1u<<(index&31);
        if(!read(view+page_offset,link.page))return std::nullopt;
        if(link.page) {
            if(!pointer(link.page) || !read(link.page+occupied_offset,link.occupied))return std::nullopt;
            if(link.occupied&mask) {
                std::uint8_t value{},after_value{};std::uint32_t after_key{};
                if(!read(link.page+index,value) || value>1)return std::nullopt;
                // A new local value can shadow the inherited cell without
                // changing any parent pointer. Recheck the complete path.
                for(std::size_t i=0;i<=depth;++i) {
                    const auto& prior=links[i];std::uintptr_t page{},parent{};std::uint32_t occupied{};
                    if(!read(prior.view+page_offset,page) || page!=prior.page ||
                       (page && (!read(page+occupied_offset,occupied) || (occupied&mask)!=(prior.occupied&mask))) ||
                       (i<depth && (!read(prior.view+n::view_parent,parent) || parent!=prior.parent)))return std::nullopt;
                }
                if(!read(link.page+index,after_value) || after_value!=value ||
                   !read(descriptor+a::key,after_key) || after_key!=key || !current() || !identity())return std::nullopt;
                return NativeBoolObservation{value!=0,view};
            }
        }
        if(!read(view+n::view_parent,link.parent))return std::nullopt;
        view=link.parent;
    }
    return std::nullopt;
}
template<class Reader,class Current,class Resolve>
std::optional<bool> read_native_resident_bool(Reader&& read,Current&& current,Resolve&& resolve,
        std::uintptr_t base,std::uintptr_t view,const NativePropertyGuid& expected) noexcept {
    if(!current())return std::nullopt;
    const auto descriptor=resolve();
    if(!current() || !native_resident_bool_identity(read,base,descriptor,expected))return std::nullopt;
    const auto result=read_native_bool_view(read,base,descriptor,view);
    if(!current() || !native_resident_bool_identity(read,base,descriptor,expected))return std::nullopt;
    return result;
}
template<class Reader,class Calls,class Current,class Resolve>
NativeBoolCommitReceipt commit_native_resident_bool(Reader&& read,Calls& calls,Current&& current,
        Resolve&& resolve,NativeBoolCommit& commit,std::uintptr_t base,std::uintptr_t view,
        const NativePropertyGuid& expected,std::uint64_t serial,bool source,bool target) noexcept {
    // NativeBoolCommit consumes the serial even when the current job or asset
    // refuses. A failed request must not become a delayed write on a later job.
    const auto descriptor=current()?resolve():std::uintptr_t{};
    return commit.publish(read,calls,[&] {
        return current() && native_resident_bool_identity(read,base,descriptor,expected);
    },base,descriptor,view,serial,source,target);
}
}
