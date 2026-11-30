#pragma once
#include "Engine/Game/Skater/native_actor_observation.h"

namespace dingosdk {
// Read-only identities from one native blendspace evaluation. The subject
// produces pose; the master advances its own clock/tags. Neither is completion.
struct NativeBlendspaceObservation {
    std::uintptr_t controller{},asset{},view{},master{},subject{},master_type{},subject_type{},master_asset{};
    std::array<std::uint32_t,4> guid{},master_guid{};
    float master_tick{},master_duration{};
    bool master_known{};
};
template<class Reader>
std::optional<NativeBlendspaceObservation> read_native_blendspace_observation(
    Reader&& read,std::uintptr_t base,std::uintptr_t controller,std::uintptr_t context) noexcept {
    namespace layout=game::build::v20260929::native_actor;
    namespace actor=game::build::v20260929::arcade_held_flip;
    const auto pointer=[](std::uintptr_t p){return p>=0x10000 && p<0x00007fffffff0000ULL && !(p&7);};
    NativeBlendspaceObservation result;result.controller=controller;
    std::uintptr_t type{},asset_type{},after{},master_type{},subject_type{};
    if(!pointer(base) || !pointer(controller) || !pointer(context) ||
       !read(controller,type) || type!=base+layout::blendspace_type ||
       !read(controller+layout::blendspace_asset,result.asset) || !pointer(result.asset) ||
       !read(result.asset,asset_type) || asset_type!=base+layout::blendspace_asset_type ||
       !read(result.asset-actor::asset_guid_prefix,result.guid) ||
       !read(context+actor::evaluation_view,result.view) || !pointer(result.view) ||
       !read(controller+layout::blendspace_master,result.master) || !pointer(result.master) ||
       !read(controller+layout::blendspace_subject,result.subject) || !pointer(result.subject) ||
       !read(result.master,master_type) || master_type<base ||
       !read(result.subject,subject_type) || subject_type<base)return std::nullopt;
    result.master_type=master_type-base;result.subject_type=subject_type-base;
    // Unknown runtime types remain opaque. Never query an arbitrary native
    // interface or apply an ActorController layout just because it has a pointer.
    for(const auto known:layout::actor_runtime_types)if(result.master_type==known) {
        std::uintptr_t source_type{};
        if(!read(result.master+actor::actor_asset,result.master_asset) || !pointer(result.master_asset) ||
           !read(result.master_asset,source_type) ||
           (source_type!=base+actor::actor_type && source_type!=base+layout::sequence_asset_type) ||
           !read(result.master_asset-actor::asset_guid_prefix,result.master_guid) ||
           !read(result.master+actor::actor_time,result.master_tick) || !std::isfinite(result.master_tick) ||
           !read(result.master+actor::actor_duration,result.master_duration) ||
           !std::isfinite(result.master_duration) || result.master_duration<=0 || result.master_duration>=10000)
            return std::nullopt;
        result.master_known=true;
    }
    if(!read(controller,type) || type!=base+layout::blendspace_type ||
       !read(controller+layout::blendspace_asset,after) || after!=result.asset ||
       !read(result.asset,after) || after!=asset_type ||
       !read(controller+layout::blendspace_master,after) || after!=result.master ||
       !read(controller+layout::blendspace_subject,after) || after!=result.subject ||
       !read(result.master,after) || after!=master_type ||
       !read(result.subject,after) || after!=subject_type ||
       !read(context+actor::evaluation_view,after) || after!=result.view)return std::nullopt;
    return result;
}
}
