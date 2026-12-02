#pragma once
#include "Engine/Game/Build/20260929/native_actor.h"
#include "Engine/Game/Build/20260929/pose_parent_frame.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"

namespace dingosdk {
// Both inputs must be new, uniquely owned native mappings built from identical
// clip/resource/provider inputs, differing only in the native defaults policy.
// Keep the default mapping's native values and copy authored activity, admitting
// just the missing parent rotation needed by the native frame-conversion job.
// Partial failure discards the unpublished mapping; it never restores a cache.
template<class Reader,class Writer,class Current>
bool select_native_clip_parent_activity(Reader&& read,Writer&& write,Current&& current,
        std::uintptr_t base,std::uintptr_t defaults,std::uintptr_t authored,
        std::uint32_t parent_rotation) noexcept {
    namespace a=game::build::v20260929::native_actor;
    namespace p=game::build::v20260929::pose_parent_frame;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(defaults) || !pointer(authored) || defaults==authored || !current())return false;
    for(const auto& contract:p::activity_contracts) {
        auto bytes=contract.bytes;
        if(!read(base+contract.rva,bytes) || bytes!=contract.bytes)return false;
    }
    struct Layout {
        std::uintptr_t type{},cache{},destroy{},dispose{};
        std::int32_t references{};
        std::uint32_t size{},offset{},bytes{},count{};
        bool operator==(const Layout&) const=default;
    };
    const auto layout=[&](std::uintptr_t at,Layout& out) {
        return read(at,out.type) && out.type==base+a::clip_mapping_type &&
            read(out.type,out.destroy) && out.destroy==base+a::clip_mapping_destroy &&
            read(out.type+sizeof(std::uintptr_t),out.dispose) && out.dispose==base+a::clip_mapping_dispose &&
            read(at+a::mapping_references,out.references) && out.references==1 &&
            read(at+a::mapping_cache_owner,out.cache) && !out.cache &&
            read(at+a::mapping_size,out.size) && out.size>=a::mapping_header_size && out.size<=16*1024*1024 &&
            read(at+a::mapping_activity_offset,out.offset) && out.offset>=a::mapping_header_size && out.offset<=out.size &&
            read(at+a::mapping_activity_size,out.bytes) && out.bytes>=a::mapping_activity_header_size &&
            out.bytes<=out.size-out.offset && read(at+out.offset,out.count) && out.count>0 && out.count<=16384 &&
            out.count<=out.bytes-a::mapping_activity_header_size;
    };
    Layout first,second,check;
    if(!layout(defaults,first) || !layout(authored,second) || first.count!=second.count ||
       parent_rotation>=first.count)return false;
    std::array<std::uint8_t,16384> expected{},initial{};
    const auto destination=defaults+first.offset+a::mapping_activity_header_size;
    const auto source=authored+second.offset+a::mapping_activity_header_size;
    for(std::uint32_t i=0;i<first.count;++i) {
        if(!read(destination+i,initial[i]) || !read(source+i,expected[i]) ||
           (initial[i]!=0 && initial[i]!=0xff) || (expected[i]!=0 && expected[i]!=0xff) ||
           (expected[i] && !initial[i]))return false;
    }
    // Authored parent rotation requires a different trajectory review. Never
    // override it or claim that an absent default has been initialized.
    if(initial[parent_rotation]!=0xff || expected[parent_rotation]!=0)return false;
    if(!current() || !layout(defaults,check) || check!=first || !layout(authored,check) || check!=second)return false;
    for(std::uint32_t i=0;i<first.count;++i) {
        std::uint8_t a0{},b0{};
        if(!read(destination+i,a0) || a0!=initial[i] || !read(source+i,b0) || b0!=expected[i])return false;
    }
    expected[parent_rotation]=0xff;
    if(!current())return false;
    for(std::uint32_t i=0;i<first.count;++i)
        if(initial[i]!=expected[i] && !write(destination+i,expected[i]))return false;
    if(!current() || !layout(defaults,check) || check!=first || !layout(authored,check) || check!=second)return false;
    for(std::uint32_t i=0;i<first.count;++i) {
        std::uint8_t value{};
        if(!read(destination+i,value) || value!=expected[i])return false;
        if(!read(source+i,value) || value!=(i==parent_rotation?0:expected[i]))return false;
    }
    return current();
}
}
