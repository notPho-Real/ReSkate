#pragma once
#include "Engine/Game/Build/20260929/launch_parent.h"
#include "native_launch_selection.h"

namespace dingosdk {
struct NativeLaunchParentScope {
    std::uint64_t epoch{},invocation{};
    std::uintptr_t graph{},asset{},context{},view{},entry_node{};
    NativeLaunchGuid guid{};
    bool operator==(const NativeLaunchParentScope&) const=default;
};
enum class NativeLaunchParentStatus : unsigned {
    unavailable_scope,owner_unavailable,contract_mismatch,unreadable,graph_changed,
    unknown_node,unknown_child,unknown_wrapper,wrong_ptm,unsupported_view,
    direct_candidate,derived_candidate,changed
};
struct NativeLaunchParentObservation {
    NativeLaunchParentScope scope{};
    NativeLaunchScope launch{};
    std::uintptr_t local_view{},graph_view{},graph_type{},graph_asset{},node{},node_type{},node_asset{},node_child{},child_type{};
    std::uintptr_t adapter{},adapter_child{},adapter_mapping{};
    std::uintptr_t wrapper{},wrapper_type{},wrapper_asset{},tagged_config{},config_asset{},configuration{},configuration_type{};
    std::uintptr_t wrapper_child{},ptm_asset{},view_parent{},view_root{};
    NativeLaunchGuid graph_guid{},node_guid{},wrapper_guid{},config_guid{},ptm_guid{};
    std::uint8_t node_mirrored{},node_evaluation_mirrored{},wrapper_parity{};
    NativeLaunchParentStatus status{NativeLaunchParentStatus::unavailable_scope};
    bool stable{};
    bool operator==(const NativeLaunchParentObservation&) const=default;
};
namespace native_launch_parent_detail {
namespace a=game::build::v20260929::launch_parent;
namespace l=game::build::v20260929::launch_selection;
using native_launch_detail::pointer;
template<class Reader>
NativeLaunchParentObservation snapshot(Reader&& read,std::uintptr_t base,
        NativeLaunchParentScope scope,NativeLaunchScope launch,std::uintptr_t local_view) noexcept {
    NativeLaunchParentObservation out;out.scope=scope;out.launch=launch;out.local_view=local_view;
    if(!scope.epoch || !scope.invocation || !pointer(scope.graph) || !pointer(scope.asset) ||
       !pointer(scope.context) || !pointer(scope.view) || !pointer(local_view) ||
       !pointer(launch.ptm) || !pointer(launch.context) || !pointer(launch.view))return out;
    out.status=NativeLaunchParentStatus::unreadable;
    std::uintptr_t type{},view{};
    if(!read(scope.graph,out.graph_type) || !read(scope.graph+a::graph_asset,out.graph_asset) ||
       !pointer(out.graph_asset) || !read(out.graph_asset-l::guid_prefix,out.graph_guid) ||
       !read(scope.context+a::evaluation_view,out.graph_view))return out;
    if(out.graph_type!=base+a::graph_type || out.graph_asset!=scope.asset ||
       out.graph_guid!=scope.guid || out.graph_view!=scope.view) {
        out.status=NativeLaunchParentStatus::graph_changed;return out;
    }
    if(!read(out.graph_asset,type) || type!=base+a::graph_asset_type)return out;
    // A derived graph root needs its own independently observed ancestry.
    if(out.graph_view!=local_view){out.status=NativeLaunchParentStatus::unsupported_view;return out;}
    if(!read(scope.graph+a::graph_child,out.node) || !pointer(out.node) ||
       !read(out.node,out.node_type))return out;
    if(out.node_type!=base+a::node_type){out.status=NativeLaunchParentStatus::unknown_node;return out;}
    if(!read(out.node+a::node_asset,out.node_asset) || !pointer(out.node_asset) ||
       !read(out.node_asset-l::guid_prefix,out.node_guid) ||
       !read(out.node+a::node_mirrored,out.node_mirrored) ||
       !read(out.node+a::node_evaluation_mirrored,out.node_evaluation_mirrored) ||
       !read(out.node+a::node_child,out.node_child) || !pointer(out.node_child) ||
       !read(out.node_child,out.child_type))return out;
    if(out.node_guid!=a::node_guid || out.node_mirrored>1 || out.node_evaluation_mirrored>1) {
        out.status=NativeLaunchParentStatus::unknown_node;return out;
    }
    out.wrapper=out.node_child;
    if(out.child_type==base+a::adapter_type) {
        out.adapter=out.node_child;
        if(!read(out.adapter+a::adapter_child,out.adapter_child) || !pointer(out.adapter_child) ||
           !read(out.adapter+a::adapter_mapping,out.adapter_mapping))return out;
        out.wrapper=out.adapter_child;
    } else if(out.child_type!=base+a::wrapper_type) {
        out.status=NativeLaunchParentStatus::unknown_child;return out;
    }
    if(!read(out.wrapper,out.wrapper_type))return out;
    if(out.wrapper_type!=base+a::wrapper_type){out.status=NativeLaunchParentStatus::unknown_wrapper;return out;}
    if(!read(out.wrapper+a::wrapper_asset,out.wrapper_asset) || !pointer(out.wrapper_asset) ||
       !read(out.wrapper_asset,type) || type!=base+a::wrapper_asset_type ||
       !read(out.wrapper_asset-l::guid_prefix,out.wrapper_guid) ||
       !read(out.wrapper_asset+a::asset_config,out.tagged_config))return out;
    out.config_asset=out.tagged_config&~l::object_tag;
    if(!pointer(out.config_asset) || !read(out.config_asset,type) || type!=base+a::config_asset_type ||
       !read(out.config_asset-l::guid_prefix,out.config_guid) ||
       !read(out.wrapper+a::wrapper_config,out.configuration) || !pointer(out.configuration) ||
       !read(out.configuration,out.configuration_type) ||
       !read(out.wrapper+a::wrapper_parity,out.wrapper_parity) ||
       !read(out.wrapper+a::wrapper_child,out.wrapper_child))return out;
    if(out.wrapper_guid!=a::wrapper_guid || out.config_guid!=a::config_guid ||
       out.configuration_type!=base+a::configuration_type || out.wrapper_parity>1) {
        out.status=NativeLaunchParentStatus::unknown_wrapper;return out;
    }
    if(out.wrapper_child!=launch.ptm){out.status=NativeLaunchParentStatus::wrong_ptm;return out;}
    if(!read(launch.ptm,type) || type!=base+l::ptm_type ||
       !read(launch.ptm+l::ptm_asset,out.ptm_asset) || !pointer(out.ptm_asset) ||
       !read(out.ptm_asset-l::guid_prefix,out.ptm_guid) ||
       !read(launch.context+a::evaluation_view,view))return out;
    if(out.ptm_guid!=l::launch_asset_guid || view!=launch.view) {
        out.status=NativeLaunchParentStatus::wrong_ptm;return out;
    }
    if(!out.adapter || !out.adapter_mapping) {
        out.status=view==local_view?NativeLaunchParentStatus::direct_candidate:NativeLaunchParentStatus::unsupported_view;
        return out;
    }
    if(!pointer(out.adapter_mapping) || view==local_view || view==out.adapter+a::adapter_view ||
       !read(view+a::view_parent,out.view_parent) || out.view_parent!=out.adapter+a::adapter_view ||
       !read(out.view_parent+a::view_parent,out.view_root) || out.view_root!=local_view) {
        out.status=NativeLaunchParentStatus::unsupported_view;return out;
    }
    out.status=NativeLaunchParentStatus::derived_candidate;return out;
}
}
// Borrowed only inside both existing graph and PTM callbacks. A recognized
// candidate shape does not authorize foreign-view properties or native input.
template<class Reader,class Current>
NativeLaunchParentObservation read_native_launch_parent(Reader&& read,Current&& current,
        std::uintptr_t base,NativeLaunchParentScope scope,NativeLaunchScope launch,
        std::uintptr_t local_view) noexcept {
    NativeLaunchParentObservation unavailable;unavailable.scope=scope;unavailable.launch=launch;
    unavailable.local_view=local_view;
    if(!scope.epoch || !scope.invocation)return unavailable;
    if(!native_launch_detail::pointer(base)) {
        unavailable.status=NativeLaunchParentStatus::contract_mismatch;return unavailable;
    }
    if(!current()){unavailable.status=NativeLaunchParentStatus::owner_unavailable;return unavailable;}
    for(const auto& pin:game::build::v20260929::launch_parent::contracts) {
        auto bytes=pin.bytes;
        if(!read(base+pin.rva,bytes) || bytes!=pin.bytes) {
            unavailable.status=NativeLaunchParentStatus::contract_mismatch;return unavailable;
        }
    }
    auto before=native_launch_parent_detail::snapshot(read,base,scope,launch,local_view);
    const auto after=native_launch_parent_detail::snapshot(read,base,scope,launch,local_view);
    if(!current()){before.status=NativeLaunchParentStatus::owner_unavailable;return before;}
    if(before!=after){before.status=NativeLaunchParentStatus::changed;return before;}
    before.stable=true;return before;
}
}
