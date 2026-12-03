#pragma once
#include "Engine/Game/Skater/native_actor_execution.h"
#include "Engine/Game/Skater/native_clip_parameters.h"
#include "Engine/Game/Skater/native_pose_construction.h"
#include "Engine/Game/Skater/native_pose_parent_job.h"
#include "Engine/Game/Build/20260929/effects.h"
#include "Engine/Game/Build/20260929/native_asset_scope.h"
#include <algorithm>
#include <cstring>
#include <optional>
#include <span>

namespace dingosdk {
struct NativeClipPoseRequest {
    std::array<std::uint32_t,4> guid{};
    float start{},weight{};
    bool mirrored{};
    std::uint16_t lookup_compartment=5;
    bool preserve_trajectory{};
    // Omit the two native sets before clip/mapping construction. Mutually
    // exclusive with the older weighted-mask experiment; neither is acceptance.
    bool exclude_trajectory{};
    // Native mapping policy: unanimated defaults stay inactive. This alone
    // does not preserve authored board channels or establish a stance change.
    bool authored_channels_only{};
    // Optional existing native parent-frame configuration; supplied under the same asset scope.
    std::array<std::uint32_t,4> parent_guid{};
    // Evaluate the requested authored pose with zero clip delta while the
    // original native job keeps its own clock. A hold is not advancement,
    // completion, a persistent actor or a stance commitment.
    bool hold_sample{};
    // Bound only this clip evaluation, leaving the original job clock intact.
    // The caller must observe reaching this phase before requesting a hold.
    std::optional<float> end_tick{};
    // Refuse a mapping that authors this channel. This checks native activity;
    // it neither clears the channel nor proves later mirroring preserves it.
    std::optional<std::uint32_t> inactive_channel{};
};
struct NativeClipPoseResult {
    NativePoseSubmissionResult submission{};
    std::uintptr_t asset{},controller{};
    float before{},after{};
    bool constructed{},advanced{},retired{},tagless{},asset_readable{};
    std::uintptr_t asset_type{},asset_tags{};
    std::array<std::uint32_t,4> actual_guid{};
    std::uint16_t asset_compartment{};
    bool parent_prepared{},parent_converted{},held{};
    std::int32_t parent_index=-1;
    // Attempted operation: source1, parameters2, factory3, evaluate4, mirror5,
    // blend6, parent initialization7, parent conversion8.
    unsigned stage{};
};
struct NativeClipPoseFunctions {
    NativeActorFunctions actor;
    NativeClipParameterFunctions parameters;
    NativePoseConstructionFunctions construction;
    NativePoseBlendFunctions blend;
    NativePoseMirrorFunctions mirror;
    NativeClipMappingFunctions mapping;
    NativePoseParentFrameFunctions parent;
    NativePoseParentJobFunctions parent_job;
    std::uintptr_t image{};
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        image=0;
        if(!actor.bind_clip(read,base) || !parameters.bind(read,base) ||
           !construction.bind(read,base) || !blend.bind(read,base) || !mirror.bind(read,base))return false;
        mapping.bind(read,base);parent.bind(read,base);parent_job.bind(read,base);image=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return image && image==base;}
};
namespace native_clip_pose_detail {
template<class T>
bool local_read(std::uintptr_t at,T& output,std::uintptr_t begin,std::size_t size) noexcept {
    if(at<begin || at-begin>size || sizeof(T)>size-(at-begin))return false;
    std::memcpy(&output,reinterpret_cast<const void*>(at),sizeof(T));return true;
}
}
// Construct/evaluate/submit/release a tagless native clip within ONE native job.
// The caller holds the level lease and native asset scope through the entire call.
// Only the scalar authored phase survives to a later job; native controllers and
// their borrowed assets do not. This is a pose operation, not stance commitment.
// A contract failure keeps an unretirable reference quarantined and unavailable;
// it never manufactures completion or invokes an unknown destructor.
class NativeClipPoseSampler {
    NativeActorExecution execution_;
    NativePoseParentFrameConfiguration parent_;
    std::uint64_t last_serial_{};
public:
    bool empty() const noexcept {return execution_.reusable() && parent_.reusable();}
    template<class Reader,class Calls,class Submission,class Resolve>
    NativeClipPoseResult sample(Reader&& read,Calls& calls,std::uintptr_t base,std::uintptr_t view,
            float delta,std::uint64_t serial,const NativeClipPoseRequest& request,
            Submission& submission,Resolve&& resolve,std::uintptr_t parent_config=0) noexcept {
        namespace a=game::build::v20260929::native_actor;
        namespace c=game::build::v20260929::arcade_held_flip;
        namespace e=game::build::v20260929::effects;
        NativeClipPoseResult result;
        const bool convert_parent=request.parent_guid!=std::array<std::uint32_t,4>{};
        const auto eligible=[&] {
            return empty() && !(request.preserve_trajectory && request.exclude_trajectory) &&
                (!request.inactive_channel || (request.authored_channels_only && !convert_parent)) &&
                (!convert_parent || (request.authored_channels_only && native_tag_binding_detail::pointer(parent_config))) &&
                calls.bound(base) && native_tag_binding_detail::pointer(view) &&
                serial && serial>last_serial_ && std::isfinite(delta) && delta>0 && delta<=8 &&
                std::isfinite(request.start) && request.start>=0 &&
                (!request.end_tick || (std::isfinite(*request.end_tick) &&
                    (request.hold_sample?*request.end_tick>=request.start:*request.end_tick>request.start))) &&
                std::isfinite(request.weight) && request.weight>0 && request.weight<=1 &&
                request.guid!=std::array<std::uint32_t,4>{} &&
                game::build::v20260929::native_asset_scope::clip_lookup_compartment(request.lookup_compartment);
        };
        result.submission=submission.finish([&](const NativePoseSubmissionArguments& input,
                const NativePoseSource& source)->std::optional<std::uintptr_t> {
            if(!eligible() || view!=input.view || source.view!=view)return std::nullopt;
            last_serial_=serial;
            result.stage=1;result.asset=resolve();
            const auto current_asset=[&] {
                std::uintptr_t type{},tags{};std::uint16_t compartment{};
                std::array<std::uint32_t,4> guid{};
                result.asset_readable=native_tag_binding_detail::pointer(result.asset) &&
                    read(result.asset,type) && read(result.asset-c::asset_guid_prefix,guid) &&
                    read(result.asset+e::asset_compartment,compartment) &&
                    read(result.asset+a::asset_tag_collection,tags);
                if(!result.asset_readable)return false;
                result.asset_type=type;result.actual_guid=guid;
                result.asset_compartment=compartment;result.asset_tags=tags;
                if(type!=base+a::clip_asset_type || guid!=request.guid ||
                   !game::build::v20260929::native_asset_scope::clip_owner(request.lookup_compartment,compartment) ||
                   (tags&~std::uintptr_t{4}))return false;
                // The native factory assumes primary animation data exists.
                // A loaded asset record alone does not establish this. These
                // are borrowed only under the caller's native lifetime locks.
                std::uintptr_t data{},resource{},mapping{},runtime{},table{};
                if(!read(result.asset+a::clip_primary_data,data))return false;
                data&=~std::uintptr_t{4};
                if(!native_tag_binding_detail::pointer(data) ||
                   !read(data,table) || !native_tag_binding_detail::pointer(table) ||
                   !read(data+a::clip_data_resource,resource) ||
                   !read(data+a::clip_data_mapping,mapping))return false;
                resource&=~std::uintptr_t{4};mapping&=~std::uintptr_t{4};
                return native_tag_binding_detail::pointer(mapping) && read(mapping,table) &&
                    native_tag_binding_detail::pointer(table) &&
                    native_tag_binding_detail::pointer(resource) &&
                    read(resource+a::clip_resource_runtime,runtime) &&
                    native_tag_binding_detail::pointer(runtime) && read(runtime,table) &&
                    native_tag_binding_detail::pointer(table);
            };
            if(!current_asset())return std::nullopt;
            std::optional<std::uint32_t> parent_rotation;
            const auto current_source=[&] {
                const auto now=read_native_pose_source(read,base,view);
                return current_asset() && now && native_pose_submission_detail::same_source(*now,source);
            };
            if(convert_parent) {
                if constexpr(requires {calls.parent;calls.parent_job;}) {
                    result.stage=7;
                    if(!calls.parent.bound(base) || !calls.parent_job.bound(base))return std::nullopt;
                    result.parent_prepared=with_native_pose_construction(read,calls.construction,base,source,0,
                        [&](auto context) {
                            const auto constructing=[&](auto at,auto& value) {
                                return native_clip_pose_detail::local_read(at,value,context,5*sizeof(std::uintptr_t)) ||
                                    read(at,value);
                            };
                            return parent_.open(constructing,calls.parent,current_source,base,parent_config,
                                request.parent_guid,context,view);
                        },request.exclude_trajectory);
                    if(!result.parent_prepared)return std::nullopt;
                    const auto configured=parent_.binding(read,current_source);
                    if(!configured)return std::nullopt;
                    result.parent_index=configured->parent;
                    namespace p=game::build::v20260929::pose_parent_frame;
                    parent_rotation=p::joint_activity_stride*static_cast<std::uint32_t>(configured->parent)+p::joint_rotation_activity;
                } else return std::nullopt;
            }
            result.stage=2;
            const bool initialized=with_native_clip_parameters(calls.parameters,base,request.start,[&](auto parameters) {
                return with_native_pose_construction(read,calls.construction,base,source,parameters,[&](auto context) {
                    // Both structures are our scoped stack storage; no remote
                    // memory reader is needed to validate these local values.
                    const auto constructing=[&](auto at,auto& value) {
                        return native_clip_pose_detail::local_read(at,value,context,5*sizeof(std::uintptr_t)) ||
                            native_clip_pose_detail::local_read(at,value,parameters,a::clip_parameters_size) ||
                            read(at,value);
                    };
                    result.stage=3;
                    const bool made=execution_.create(constructing,calls.actor,base,result.asset,context,view);
                    result.controller=execution_.controller();
                    if(!made || !request.authored_channels_only)return made;
                    if constexpr(requires {calls.mapping;}) {
                        return execution_.use_authored_clip_channels(constructing,calls.mapping,parent_rotation,request.inactive_channel);
                    } else return false;
                },request.exclude_trajectory);
            });
            result.constructed=initialized;
            const auto current_profile=[&] {
                if(!request.exclude_trajectory)return true;
                std::array<std::uintptr_t,2> pair{},after{};
                return read(execution_.controller()+a::controller_provider,pair[0]) &&
                    read(execution_.controller()+a::controller_definition,pair[1]) &&
                    pair[1]==source.definition && native_pose_trajectory_excluded(read,base,pair) &&
                    read(execution_.controller()+a::controller_provider,after[0]) &&
                    read(execution_.controller()+a::controller_definition,after[1]) && after==pair;
            };
            std::uintptr_t tags{};
            if(!initialized || !current_asset() || !current_profile() ||
               !read(execution_.controller()+a::controller_tag_bundle,tags) || tags)return std::nullopt;
            result.tagless=true;
            const std::array<std::uintptr_t,3> context{input.builder,view,0};
            const auto at=reinterpret_cast<std::uintptr_t>(context.data());
            const auto evaluating=[&](auto address,auto& value) {
                return native_clip_pose_detail::local_read(address,value,at,sizeof(context)) || read(address,value);
            };
            result.stage=4;
            const float clip_delta=request.hold_sample?0.f:
                (request.end_tick?std::min(delta,*request.end_tick-request.start):delta);
            const auto pose=execution_.evaluate(evaluating,calls.actor,at,clip_delta,serial);
            if(!pose)return std::nullopt;
            result.before=pose->before_tick;result.after=pose->after_tick;
            result.advanced=pose->advanced && result.before==request.start;
            result.held=request.hold_sample && !pose->advanced &&
                result.before==request.start && result.after==result.before;
            if((request.hold_sample?!result.held:!result.advanced) ||
               (request.end_tick && result.after>*request.end_tick) || !current_asset() || !current_profile() ||
               !read(execution_.controller()+a::controller_tag_bundle,tags) || tags)return std::nullopt;
            if(request.mirrored) {
                result.stage=5;
                if(!execution_.mirror_current(evaluating,calls.mirror,at,serial) || !current_profile())return std::nullopt;
            }
            if(convert_parent) {
                if constexpr(requires {calls.parent_job;}) {
                    result.stage=8;
                    result.parent_converted=execution_.convert_parent_current(
                        evaluating,calls.parent_job,parent_,at,serial).has_value();
                    if(!result.parent_converted || !current_profile())return std::nullopt;
                } else return std::nullopt;
            }
            result.stage=6;
            const auto blended=execution_.blend_original(evaluating,calls.blend,at,serial,input.job,request.weight,request.preserve_trajectory);
            return current_asset() && current_profile()?blended:std::nullopt;
        });
        // The synchronous original submission has now consumed the pose job.
        // Releasing before finish returned would invalidate its retained inputs.
        execution_.stop();
        const bool actor_retired=execution_.state()==NativeActorExecutionState::empty ||
            execution_.release_reference(read,calls.actor);
        bool parent_retired=parent_.reusable();
        if constexpr(requires {calls.parent;})
            if(!parent_retired)parent_retired=parent_.close(read,calls.parent);
        result.retired=actor_retired && parent_retired && empty();
        return result;
    }
};
}
