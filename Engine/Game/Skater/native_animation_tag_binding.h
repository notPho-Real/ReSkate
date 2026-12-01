#pragma once
#include "Engine/Game/Build/20260929/native_actor.h"
#include <optional>
#include <cstddef>

namespace dingosdk {
// A deferred callback has outlived the evaluator's stack scope. Its embedded
// saved view identifies a collection only after type, membership and repeated
// identity reads agree. This does not identify a skater or establish completion.
struct NativeAnimationTagDispatch {
    std::uintptr_t collection{},asset{},queue{},entries{},flags{},tag{},snapshot{};
    std::uint32_t count{},index{};
    std::uint8_t phase{};
};
namespace native_tag_binding_detail {
inline bool address(std::uintptr_t value) noexcept {
    return value>=0x10000 && value<0x00007fffffff0000ULL;
}
inline bool pointer(std::uintptr_t value) noexcept {return address(value) && !(value&7);}
}
template<class Reader>
std::optional<NativeAnimationTagDispatch> read_native_animation_tag_dispatch(
    Reader&& read,std::uintptr_t base,std::uintptr_t tag,std::uintptr_t snapshot) noexcept {
    namespace a=game::build::v20260929::native_actor;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(tag) || !pointer(snapshot) || snapshot<a::tag_collection_saved_view)return std::nullopt;
    NativeAnimationTagDispatch result;result.collection=snapshot-a::tag_collection_saved_view;
    result.tag=tag;result.snapshot=snapshot;
    std::uintptr_t type{},asset_type{},after{};
    if(!pointer(result.collection) || !read(result.collection,type) || type!=base+a::tag_collection_type ||
       !read(tag,type) || type!=base+a::bool_tag_type ||
       !read(result.collection+a::tag_collection_asset,result.asset) || !pointer(result.asset) ||
       !read(result.asset,asset_type) || asset_type!=base+a::tag_collection_asset_type ||
       !read(result.collection+a::tag_collection_queue,result.queue) || !pointer(result.queue) ||
       !read(result.collection+a::tag_collection_entries,result.entries) || !pointer(result.entries) ||
       !read(result.collection+a::tag_collection_flags,result.flags) || !native_tag_binding_detail::address(result.flags) ||
       !read(result.collection+a::tag_collection_count,result.count) || !result.count || result.count>64)return std::nullopt;
    bool found{};
    for(std::uint32_t i=0;i<result.count;++i) {
        std::uintptr_t entry{};
        if(!read(result.entries+i*a::tag_entry_size+a::tag_entry_object,entry) || !pointer(entry))return std::nullopt;
        if(entry!=tag)continue;
        if(found || !read(result.flags+i,result.phase))return std::nullopt;
        found=true;result.index=i;
    }
    // The normal dispatcher invokes evaluate only for bit1. Other collections,
    // initialization/leave callbacks and ambiguous duplicate members stay unknown.
    if(!found || !(result.phase&2) || (result.phase&~7u))return std::nullopt;
    std::uint32_t count{};std::uint8_t phase{};
    if(!read(result.collection,after) || after!=base+a::tag_collection_type ||
       !read(tag,after) || after!=base+a::bool_tag_type ||
       !read(result.collection+a::tag_collection_asset,after) || after!=result.asset ||
       !read(result.asset,after) || after!=asset_type ||
       !read(result.collection+a::tag_collection_queue,after) || after!=result.queue ||
       !read(result.collection+a::tag_collection_entries,after) || after!=result.entries ||
       !read(result.collection+a::tag_collection_flags,after) || after!=result.flags ||
       !read(result.collection+a::tag_collection_count,count) || count!=result.count ||
       !read(result.entries+result.index*a::tag_entry_size+a::tag_entry_object,after) || after!=tag ||
       !read(result.flags+result.index,phase) || phase!=result.phase)return std::nullopt;
    return result;
}
// Given an already owned native controller, bind its tag bundle to an observed
// dispatch. Call only while the controller's native lifetime is held. A matching
// pointer alone, a stale capture row or an asset name never establishes ownership.
template<class Reader>
bool native_controller_owns_tag_dispatch(Reader&& read,std::uintptr_t base,std::uintptr_t controller,
    const NativeAnimationTagDispatch& dispatch) noexcept {
    namespace a=game::build::v20260929::native_actor;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(controller))return false;
    const auto current=read_native_animation_tag_dispatch(read,base,dispatch.tag,dispatch.snapshot);
    if(!current || current->collection!=dispatch.collection || current->asset!=dispatch.asset ||
       current->queue!=dispatch.queue || current->entries!=dispatch.entries || current->flags!=dispatch.flags ||
       current->count!=dispatch.count || current->index!=dispatch.index || current->phase!=dispatch.phase)return false;
    std::uintptr_t type{},bundle{},begin{},end{},queue{},after{};
    if(!read(controller,type))return false;
    bool known{};for(auto rva:a::actor_runtime_types)known|=type==base+rva;
    // Both clip evaluators use the same base controller bundle and deferred
    // tag path. This binds an event to its owner; it does not prove commitment.
    for(auto rva:a::clip_runtime_types)known|=type==base+rva;
    if(!known || !read(controller+a::controller_tag_bundle,bundle) || !pointer(bundle) ||
       !read(bundle+a::tag_bundle_begin,begin) || !pointer(begin) ||
       !read(bundle+a::tag_bundle_end,end) || end<begin || end-begin>64*sizeof(std::uintptr_t) ||
       (end-begin)%sizeof(std::uintptr_t) ||
       !read(bundle+a::tag_bundle_queue,queue) || queue!=dispatch.queue)return false;
    unsigned matches{};std::uintptr_t matched_slot{};
    for(auto slot=begin;slot<end;slot+=sizeof(std::uintptr_t)) {
        std::uintptr_t collection{};if(!read(slot,collection) || !pointer(collection))return false;
        if(collection==dispatch.collection){++matches;matched_slot=slot;}
    }
    return matches==1 && read(controller,after) && after==type &&
        read(controller+a::controller_tag_bundle,after) && after==bundle &&
        read(bundle+a::tag_bundle_begin,after) && after==begin &&
        read(bundle+a::tag_bundle_end,after) && after==end &&
        read(bundle+a::tag_bundle_queue,after) && after==queue &&
        read(matched_slot,after) && after==dispatch.collection;
}
}
