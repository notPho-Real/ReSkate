#pragma once
#include "Engine/Game/Skater/native_animation_tag_binding.h"

namespace dingosdk {
enum class NativeTagRetirement { unknown,pending,retired };
// Read only after the owner's native dispatch has returned, on the serialized
// animation job, while holding the controller reference and its model lifetime.
// Repeated reads reject inconsistencies; they do not create synchronization.
// Retired means no remaining owned tag work. It says nothing about pose support,
// persistent stance, or whether a leave callback restored a particular value.
template<class Reader>
NativeTagRetirement native_actor_tag_retirement(Reader&& read,std::uintptr_t base,
                                                std::uintptr_t controller) noexcept {
    namespace a=game::build::v20260929::native_actor;
    using native_tag_binding_detail::pointer;
    std::uintptr_t type{},bundle{},begin{},end{},queue{},alternative{},after{};
    if(!pointer(base) || !pointer(controller) || !read(controller,type))return NativeTagRetirement::unknown;
    bool known{};for(const auto rva:a::actor_runtime_types)known|=type==base+rva;
    // Standalone clips share11f3fe0's bundle ownership and11f4640/11f7b10's
    // queue path. A stopped clip still waits for those native tags to retire.
    for(const auto rva:a::clip_runtime_types)known|=type==base+rva;
    if(!known || !read(controller+a::controller_tag_bundle,bundle))return NativeTagRetirement::unknown;
    if(!bundle)return read(controller,after) && after==type &&
        read(controller+a::controller_tag_bundle,after) && !after?
        NativeTagRetirement::retired:NativeTagRetirement::unknown;
    if(!pointer(bundle) || !read(bundle+a::tag_bundle_begin,begin) ||
       !read(bundle+a::tag_bundle_end,end) || end<begin || end-begin>64*sizeof(std::uintptr_t) ||
       (end-begin)%sizeof(std::uintptr_t) || (begin && !pointer(begin)) || (!begin && end) ||
       !read(bundle+a::tag_bundle_queue,queue) || (queue && !pointer(queue)) ||
       !read(bundle+a::tag_bundle_alternative_queue,alternative) || alternative)return NativeTagRetirement::unknown;
    std::array<std::uintptr_t,64> collections{};std::size_t count{};bool pending{};
    for(auto slot=begin;slot<end;slot+=sizeof(std::uintptr_t)) {
        std::uintptr_t collection{},asset{},collection_queue{},previous{},flags{},next{},active{};
        std::uint32_t tags{};std::uint8_t advanced{};
        if(!read(slot,collection) || !pointer(collection) || !read(collection,after) || after!=base+a::tag_collection_type ||
           !read(collection+a::tag_collection_asset,asset) || !pointer(asset) ||
           !read(asset,after) || after!=base+a::tag_collection_asset_type ||
           !read(collection+a::tag_collection_queue,collection_queue) || (collection_queue && collection_queue!=queue) ||
           !read(collection+a::tag_collection_count,tags) || tags>64 ||
           !read(collection+a::tag_previous_flags,previous) || !read(collection+a::tag_collection_flags,flags) ||
           (tags && (!native_tag_binding_detail::address(previous) || !native_tag_binding_detail::address(flags))) ||
           !read(collection+a::tag_advanced,advanced) || advanced>1 ||
           !read(collection+a::tag_queued_next,next) || !read(collection+a::tag_active_next,active))return NativeTagRetirement::unknown;
        for(std::size_t i=0;i<count;++i)if(collections[i]==collection)return NativeTagRetirement::unknown;
        collections[count++]=collection;
        pending|=advanced || next || active;
        for(std::uint32_t i=0;i<tags;++i) {
            std::uint8_t before{},current{},repeat{};
            if(!read(previous+i,before) || !read(flags+i,current) || (before&~7u) || (current&~7u) ||
               !read(previous+i,repeat) || repeat!=before || !read(flags+i,repeat) || repeat!=current)return NativeTagRetirement::unknown;
            pending|=before || current;
        }
        std::uint32_t tags_after{};std::uint8_t advanced_after{};
        if(!read(slot,after) || after!=collection || !read(collection,after) || after!=base+a::tag_collection_type ||
           !read(collection+a::tag_collection_asset,after) || after!=asset ||
           !read(asset,after) || after!=base+a::tag_collection_asset_type ||
           !read(collection+a::tag_collection_queue,after) || after!=collection_queue ||
           !read(collection+a::tag_collection_count,tags_after) || tags_after!=tags ||
           !read(collection+a::tag_previous_flags,after) || after!=previous ||
           !read(collection+a::tag_collection_flags,after) || after!=flags ||
           !read(collection+a::tag_advanced,advanced_after) || advanced_after!=advanced ||
           !read(collection+a::tag_queued_next,after) || after!=next ||
           !read(collection+a::tag_active_next,after) || after!=active)return NativeTagRetirement::unknown;
    }
    if(queue)for(unsigned list=0;list<2;++list) {
        const auto head_offset=list?a::tag_queue_active:a::tag_queue_queued;
        const auto tail_offset=list?a::tag_queue_active_tail:a::tag_queue_queued_tail;
        const auto link=list?a::tag_active_next:a::tag_queued_next;
        std::uintptr_t head{},tail{},node{};
        if(!read(queue+head_offset,head) || !read(queue+tail_offset,tail) || (!head)!=(!tail))return NativeTagRetirement::unknown;
        std::array<std::uintptr_t,256> nodes{},links{};std::size_t size{};node=head;
        while(node) {
            if(!pointer(node) || size==nodes.size())return NativeTagRetirement::unknown;
            for(std::size_t i=0;i<size;++i)if(nodes[i]==node)return NativeTagRetirement::unknown;
            for(std::size_t i=0;i<count;++i)pending|=collections[i]==node;
            nodes[size]=node;
            if(!read(node+link,links[size]))return NativeTagRetirement::unknown;
            node=links[size++];
        }
        if((size && nodes[size-1]!=tail) || !read(queue+head_offset,after) || after!=head ||
           !read(queue+tail_offset,after) || after!=tail)return NativeTagRetirement::unknown;
        for(std::size_t i=0;i<size;++i)if(!read(nodes[i]+link,after) || after!=links[i])return NativeTagRetirement::unknown;
    }
    if(!read(controller,after) || after!=type || !read(controller+a::controller_tag_bundle,after) || after!=bundle ||
       !read(bundle+a::tag_bundle_begin,after) || after!=begin || !read(bundle+a::tag_bundle_end,after) || after!=end ||
       !read(bundle+a::tag_bundle_queue,after) || after!=queue ||
       !read(bundle+a::tag_bundle_alternative_queue,after) || after!=alternative)return NativeTagRetirement::unknown;
    return pending?NativeTagRetirement::pending:NativeTagRetirement::retired;
}
}
