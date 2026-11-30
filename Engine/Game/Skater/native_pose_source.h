#pragma once
#include "Engine/Game/Build/20260929/native_pose.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"

namespace dingosdk {
// Read-only identity at one serialized native animation/physics boundary.
// Matching pointers do not retain any lifetime or authorize pose publication.
// Inherited views remain explicit; a caller must authenticate the local model.
struct NativePoseSource {
    std::uintptr_t view{},source_view{},cell{},runtime{},feature{},provider{},pose{},definition{};
    std::uint32_t key{};
    unsigned inheritance{};
};
template<class Reader>
std::optional<NativePoseSource> read_native_pose_source(Reader&& read,std::uintptr_t base,
                                                       std::uintptr_t view) noexcept {
    namespace a=game::build::v20260929::native_pose;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(view))return std::nullopt;
    NativePoseSource result;result.view=view;
    const auto descriptor=base+a::descriptor;
    std::uintptr_t value{};
    if(!read(descriptor,value) || value!=base+a::descriptor_type ||
       !read(descriptor+a::descriptor_secondary,value) || value!=base+a::descriptor_secondary_type ||
       !read(base+a::descriptor_type+a::get_slot,value) || value!=base+a::get ||
       !read(descriptor+a::key,result.key) || !(result.key>>24))return std::nullopt;
    const auto offset=(result.key>>12)&0x7ff;
    // A pointer cell cannot overlap the occupation map or be misaligned.
    if((offset&7) || offset+sizeof(std::uintptr_t)>a::occupied)return std::nullopt;
    struct Link {std::uintptr_t view{},page{},parent{};std::uint32_t occupied{};};
    std::array<Link,8> links{};
    bool found{};
    for(unsigned i=0;i<links.size();++i) {
        if(!pointer(view))return std::nullopt;
        for(unsigned j=0;j<i;++j)if(links[j].view==view)return std::nullopt;
        auto& link=links[i];link.view=view;
        if(!read(view+a::pages+(result.key&0xfff)*sizeof(std::uintptr_t),link.page))return std::nullopt;
        if(link.page) {
            if(!pointer(link.page) || !read(link.page+a::occupied+(offset>>5)*sizeof(std::uint32_t),link.occupied))return std::nullopt;
            if(link.occupied&(1u<<(offset&31))) {
                result.source_view=view;result.cell=link.page+offset;result.inheritance=i;
                if(!read(result.cell,result.runtime) || !pointer(result.runtime))return std::nullopt;
                found=true;break;
            }
        }
        if(!read(view+a::parent,link.parent))return std::nullopt;
        view=link.parent;
    }
    // Unlike the native general getter, never accept its shared default cell.
    if(!found || !read(result.runtime,value) || value!=base+a::runtime_type ||
       !read(result.runtime+a::feature,result.feature) || !pointer(result.feature) ||
       !read(result.runtime+a::provider,result.provider) || !pointer(result.provider) ||
       !read(result.runtime+a::pose,result.pose) || !pointer(result.pose) ||
       !read(result.pose+a::pose_definition,result.definition) || !pointer(result.definition))return std::nullopt;
    std::uint32_t key{},occupation{};
    if(!read(descriptor,value) || value!=base+a::descriptor_type ||
       !read(descriptor+a::descriptor_secondary,value) || value!=base+a::descriptor_secondary_type ||
       !read(base+a::descriptor_type+a::get_slot,value) || value!=base+a::get ||
       !read(descriptor+a::key,key) || key!=result.key)return std::nullopt;
    for(unsigned i=0;i<=result.inheritance;++i) {
        const auto& link=links[i];
        if(!read(link.view+a::pages+(key&0xfff)*sizeof(std::uintptr_t),value) || value!=link.page ||
           (link.page && (!read(link.page+a::occupied+(offset>>5)*sizeof(std::uint32_t),occupation) || occupation!=link.occupied)) ||
           (i<result.inheritance && (!read(link.view+a::parent,value) || value!=link.parent)))return std::nullopt;
    }
    if(!read(result.cell,value) || value!=result.runtime ||
       !read(result.runtime,value) || value!=base+a::runtime_type ||
       !read(result.runtime+a::feature,value) || value!=result.feature ||
       !read(result.runtime+a::provider,value) || value!=result.provider ||
       !read(result.runtime+a::pose,value) || value!=result.pose ||
       !read(result.pose+a::pose_definition,value) || value!=result.definition)return std::nullopt;
    return result;
}
}
