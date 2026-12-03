#pragma once
#include "Engine/Game/Build/20260929/stateflow_mirroring.h"
#include "Engine/Game/Skater/native_animation_transaction_observation.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"

namespace dingosdk {
struct NativeStateFlowMirrorBinding {
    std::uintptr_t controller{},asset{},node{},child{},pipeline{},context{},view{};
    std::array<std::uint32_t,4> guid{};
    bool mirrored{};
    bool evaluation_mirrored{};
    std::uintptr_t child_type{};
    bool operator==(const NativeStateFlowMirrorBinding&) const=default;
};
// Borrow only during this graph's original evaluation. The caller separately
// authenticates the local model, residency, worker and request lifetime. This
// first supported shape has no asset signal/output: its mirror is inherited,
// so the operation cannot silently publish into a different property view.
template<class Reader>
std::optional<NativeStateFlowMirrorBinding> read_native_stateflow_mirror_binding(
        Reader&& read,std::uintptr_t base,std::uintptr_t controller,
        std::uintptr_t context,std::uintptr_t expected_view,
        const std::array<std::uint32_t,4>& expected_guid) noexcept {
    namespace a=game::build::v20260929::stateflow_mirroring;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(expected_view))return std::nullopt;
    const auto graph=read_native_stateflow(read,base,controller,context);
    if(!graph || graph->view!=expected_view || graph->guid!=expected_guid || !pointer(graph->child))return std::nullopt;
    NativeStateFlowMirrorBinding out{controller,graph->asset,graph->child,0,0,context,graph->view,graph->guid,graph->mirrored!=0};
    std::uintptr_t type{},method{},signal{},output{};
    std::uint8_t mirrored{},evaluation_mirrored{},suppressed{};
    if(!read(controller+a::interface_offset,type) || type!=base+a::graph_interface_type ||
       !read(type+a::setter_slot,method) || method!=base+a::graph_setter ||
       !read(out.asset+a::asset_signal,signal) || signal ||
       !read(out.asset+a::asset_output,output) || output ||
       !read(out.node,type) || type!=base+a::node_type ||
       !read(out.node+a::interface_offset,type) || type!=base+a::node_interface_type ||
       !read(type+a::setter_slot,method) || method!=base+a::node_setter ||
       !read(out.node+a::node_mirrored,mirrored) || mirrored>1 || (mirrored!=0)!=out.mirrored ||
       !read(out.node+a::node_evaluation_mirrored,evaluation_mirrored) || evaluation_mirrored>1 ||
       !read(out.node+a::node_suppressed,suppressed) || suppressed ||
       !read(out.node+a::node_controller,out.child) || !pointer(out.child) ||
       !read(out.child,out.child_type) || !pointer(out.child_type) ||
       !read(out.node+a::node_pipeline,out.pipeline) || (out.pipeline && !pointer(out.pipeline)))return std::nullopt;
    // This records the child's runtime table without invoking its query. The
    // table's identity alone does not establish a usable mirror interface.
    out.evaluation_mirrored=evaluation_mirrored!=0;
    return out;
}
class NativeStateFlowMirrorFunctions {
    std::uintptr_t base_{};
    bool attempted_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::stateflow_mirroring;
        if(attempted_)return bound(base);
        attempted_=true;
        if(!native_tag_binding_detail::pointer(base))return false;
        auto graph=a::graph_setter_prefix,node=a::node_setter_prefix;
        if(!read(base+a::graph_setter,graph) || graph!=a::graph_setter_prefix ||
           !read(base+a::node_setter,node) || node!=a::node_setter_prefix)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    friend class NativeStateFlowMirrorCommit;
#if defined(_WIN32)
    void publish(std::uintptr_t graph_interface,std::uintptr_t view,bool target) const noexcept {
        using Setter=void(*)(std::uintptr_t,std::uintptr_t,std::uint8_t);
        reinterpret_cast<Setter>(base_+game::build::v20260929::stateflow_mirroring::graph_setter)(
            graph_interface,view,static_cast<std::uint8_t>(target));
    }
#else
    void publish(std::uintptr_t,std::uintptr_t,bool) const=delete;
#endif
};
struct NativeStateFlowMirrorReceipt {
    std::uint64_t serial{};
    NativeStateFlowMirrorBinding before{},after{};
    bool attempted{},owner_current{},graph_and_node_updated{},quarantined{};
};
// This invokes the native graph operation, never edits graph memory directly.
// A successful receipt establishes graph/node mirror readback only. Child pose,
// physical support, persistent riding stance and downstream behavior still need
// independent observations. An incomplete attempted operation stays quarantined;
// no compensating call is safe after the graph may have forwarded to children.
class NativeStateFlowMirrorCommit {
    std::uint64_t last_serial_{};
    bool quarantined_{};
public:
    bool available() const noexcept {return !quarantined_;}
    template<class Reader,class Calls,class Current>
    NativeStateFlowMirrorReceipt publish(Reader&& read,Calls& calls,Current&& current,
            std::uintptr_t base,const NativeStateFlowMirrorBinding& admitted,
            std::uint64_t serial,bool target) noexcept {
        namespace a=game::build::v20260929::stateflow_mirroring;
        NativeStateFlowMirrorReceipt result;result.serial=serial;result.quarantined=quarantined_;
        if(quarantined_ || !serial || serial<=last_serial_)return result;
        last_serial_=serial;
        if(target==admitted.mirrored || !calls.bound(base) || !current())return result;
        const auto snapshot=[&] {
            return read_native_stateflow_mirror_binding(read,base,admitted.controller,
                admitted.context,admitted.view,admitted.guid);
        };
        const auto before=snapshot();
        if(!before || *before!=admitted || !current())return result;
        const auto second=snapshot();
        if(!second || *second!=admitted || !current())return result;
        result.before=*before;result.attempted=true;
        calls.publish(admitted.controller+a::interface_offset,admitted.view,target);
        result.owner_current=current();
        if(result.owner_current) {
            const auto after=snapshot();
            if(after) {
                result.after=*after;
                auto expected=admitted;expected.mirrored=target;
                const auto repeated=snapshot();
                result.owner_current=current();
                result.graph_and_node_updated=result.owner_current && *after==expected && repeated && *repeated==expected;
            }
        }
        quarantined_=!result.graph_and_node_updated;result.quarantined=quarantined_;
        return result;
    }
};
}
