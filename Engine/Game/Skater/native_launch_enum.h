#pragma once
#include "Engine/Game/Build/20260929/launch_selection.h"
#include "Engine/Game/Skater/native_launch_selection.h"

namespace dingosdk {
// A cached local component/model and one occupied enum binding. Discovery is
// separate; a missing binding never falls back to an input ID or clip name.
struct NativeLaunchModelBinding {
    std::uintptr_t entity{},core{},provider{},model{},collection{},slot{},component{},animatable{},holder{};
    std::uint8_t count{};
    bool operator==(const NativeLaunchModelBinding&) const=default;
};
struct NativeLaunchEnumBinding {
    NativeLaunchModelBinding owner{};
    std::uintptr_t graph_offset{},slot_offset{},tagged_graph{},tagged_descriptor{},descriptor{},page{};
    std::uint32_t key{};
    bool operator==(const NativeLaunchEnumBinding&) const=default;
};
namespace native_launch_enum_detail {
namespace a=game::build::v20260929::launch_selection;
using native_launch_detail::pointer;
template<class Reader>
bool model_current(Reader&& read,std::uintptr_t base,const NativeLaunchModelBinding& b) noexcept {
    std::uintptr_t value{};std::uint8_t count{};
    return pointer(b.entity) && pointer(b.core) && pointer(b.provider) && pointer(b.model) &&
        pointer(b.collection) && pointer(b.component) && pointer(b.animatable) && pointer(b.holder) &&
        b.count && b.count<=a::component_limit &&
        b.slot>=b.collection+a::components &&
        (b.slot-b.collection-a::components)%a::component_stride==0 &&
        (b.slot-b.collection-a::components)/a::component_stride<b.count &&
        read(b.entity+a::collection,value) && value==b.collection &&
        read(b.collection+a::collection_owner,value) && value==b.entity &&
        read(b.collection+a::collection_count,count) && count==b.count &&
        read(b.slot,value) && value==b.component &&
        read(b.component,value) && value==base+a::component_type &&
        read(b.component+a::animatable,value) && value==b.animatable &&
        read(b.animatable+a::holder,value) && value==b.holder &&
        read(b.holder+a::state_block,value) && value==b.model &&
        read(b.model,value) && value==base+a::block_type &&
        read(b.core+a::model,value) && value==b.model &&
        read(b.core+a::provider,value) && value==b.provider;
}
}
template<class Reader,class Current>
std::optional<NativeLaunchModelBinding> prepare_native_launch_model(
        Reader&& read,Current&& current,std::uintptr_t base,std::uintptr_t entity,std::uintptr_t core) noexcept {
    namespace a=game::build::v20260929::launch_selection;
    using native_launch_detail::pointer;
    if(!current() || !pointer(base) || !pointer(entity) || !pointer(core))return {};
    NativeLaunchModelBinding b;b.entity=entity;b.core=core;
    if(!read(core+a::provider,b.provider) || !pointer(b.provider) ||
       !read(core+a::model,b.model) || !pointer(b.model) ||
       !read(entity+a::collection,b.collection) || !pointer(b.collection) ||
       !read(b.collection+a::collection_count,b.count) || !b.count || b.count>a::component_limit)return {};
    unsigned found{};
    for(unsigned i=0;i<b.count;++i) {
        std::uintptr_t component{},type{},animatable{},holder{},model{};
        const auto slot=b.collection+a::components+i*a::component_stride;
        if(!read(slot,component))return {};
        if(!pointer(component) || !read(component,type) || type!=base+a::component_type)continue;
        if(!read(component+a::animatable,animatable) || !pointer(animatable) ||
           !read(animatable+a::holder,holder) || !pointer(holder) ||
           !read(holder+a::state_block,model) || model!=b.model)continue;
        if(++found!=1)return {};
        b.slot=slot;b.component=component;b.animatable=animatable;b.holder=holder;
    }
    if(found!=1 || !native_launch_enum_detail::model_current(read,base,b) || !current())return {};
    return b;
}
template<class Reader,class Current>
std::optional<std::int32_t> read_native_launch_enum(Reader&& read,Current&& current,
        std::uintptr_t base,const NativeLaunchEnumBinding& binding) noexcept {
    namespace a=game::build::v20260929::launch_selection;
    using native_launch_detail::pointer;
    if(!current() || !pointer(base) || !pointer(binding.descriptor) || !pointer(binding.page) ||
       (binding.graph_offset!=a::input && binding.graph_offset!=a::output) ||
       binding.slot_offset>=a::graph_bytes || binding.slot_offset%sizeof(std::uintptr_t) ||
       !(binding.key>>a::key_type_shift))return {};
    const auto offset=(binding.key>>a::key_offset_shift)&a::key_offset_mask;
    const auto page_index=binding.key&a::key_page_mask;
    if(offset>a::last_value || (offset&3))return {};
    const auto snapshot=[&]() -> std::optional<std::int32_t> {
        std::uintptr_t value{},type{},secondary{};std::uint32_t key{},occupied{};
        NativeLaunchGuid guid{};std::int32_t selected{};
        if(!native_launch_enum_detail::model_current(read,base,binding.owner) ||
           !read(binding.owner.provider+binding.graph_offset,value) || value!=binding.tagged_graph)return {};
        const auto graph=value&~a::object_tag;
        if(!pointer(graph) || !read(graph+binding.slot_offset,value) || value!=binding.tagged_descriptor ||
           (value&~a::object_tag)!=binding.descriptor ||
           !read(binding.descriptor-a::guid_prefix,guid) || guid!=a::current_flip_guid ||
           !read(binding.descriptor+a::descriptor_type,type) || type!=base+a::enum_type ||
           !read(binding.descriptor+a::descriptor_secondary,secondary) || secondary!=base+a::enum_secondary ||
           !read(binding.descriptor+a::descriptor_key,key) || key!=binding.key ||
           !read(binding.owner.model+a::pages+page_index*sizeof(std::uintptr_t),value) || value!=binding.page ||
           !read(binding.page+a::occupied+(offset>>5)*sizeof(std::uint32_t),occupied) ||
           !(occupied&(1u<<(offset&31))) ||
           !read(binding.page+offset,selected))return {};
        return selected;
    };
    const auto before=snapshot(),after=snapshot();
    if(!before || !after || *before!=*after || !current())return {};
    return before;
}
// Discovery supplies the exact descriptor returned by animation_values::read.
// Bind only its selected graph, and only when one membership and an occupied
// local cell can be authenticated. No inherited/default enum is inferred.
template<class Reader,class Current>
std::optional<NativeLaunchEnumBinding> prepare_native_launch_enum(Reader&& read,Current&& current,
        std::uintptr_t base,const NativeLaunchModelBinding& owner,std::uintptr_t descriptor,
        bool output) noexcept {
    namespace a=game::build::v20260929::launch_selection;
    using native_launch_detail::pointer;
    if(!current() || !pointer(descriptor) || !native_launch_enum_detail::model_current(read,base,owner))return {};
    NativeLaunchEnumBinding b;b.owner=owner;b.descriptor=descriptor;b.graph_offset=output?a::output:a::input;
    if(!read(owner.provider+b.graph_offset,b.tagged_graph))return {};
    const auto graph=b.tagged_graph&~a::object_tag;
    if(!pointer(graph) || !read(descriptor+a::descriptor_key,b.key))return {};
    unsigned found{};
    for(std::uintptr_t slot=0;slot<a::graph_bytes;slot+=sizeof(std::uintptr_t)) {
        std::uintptr_t value{};if(!read(graph+slot,value))return {};
        if((value&~a::object_tag)!=descriptor)continue;
        if(++found!=1)return {};
        b.slot_offset=slot;b.tagged_descriptor=value;
    }
    if(found!=1 || !read(owner.model+a::pages+(b.key&a::key_page_mask)*sizeof(std::uintptr_t),b.page) ||
       !read_native_launch_enum(read,current,base,b))return {};
    return b;
}
// One-time fallback when discovery omitted a signed unavailable value such as
// -1. Exact GUID/type and configured membership identify the descriptor; no
// gameplay ID, native name or sequence is used to infer its value.
template<class Reader,class Current>
std::optional<NativeLaunchEnumBinding> discover_native_launch_enum(Reader&& read,Current&& current,
        std::uintptr_t base,const NativeLaunchModelBinding& owner) noexcept {
    namespace a=game::build::v20260929::launch_selection;
    std::optional<NativeLaunchEnumBinding> found;
    for(const auto graph_offset:{a::input,a::output}) {
        std::uintptr_t graph{};
        if(!current() || !read(owner.provider+graph_offset,graph))return {};
        graph&=~a::object_tag;if(!native_launch_detail::pointer(graph))continue;
        for(std::uintptr_t slot=0;slot<a::graph_bytes;slot+=sizeof(std::uintptr_t)) {
            std::uintptr_t descriptor{},type{},secondary{};NativeLaunchGuid guid{};
            if(!read(graph+slot,descriptor))return {};
            descriptor&=~a::object_tag;
            if(!native_launch_detail::pointer(descriptor) ||
               !read(descriptor-a::guid_prefix,guid) || guid!=a::current_flip_guid ||
               !read(descriptor+a::descriptor_type,type) || type!=base+a::enum_type ||
               !read(descriptor+a::descriptor_secondary,secondary) || secondary!=base+a::enum_secondary)continue;
            const auto binding=prepare_native_launch_enum(read,current,base,owner,descriptor,graph_offset==a::output);
            if(!binding)continue;
            if(found && found->descriptor!=binding->descriptor)return {};
            if(!found)found=binding;
        }
    }
    return found;
}

}
