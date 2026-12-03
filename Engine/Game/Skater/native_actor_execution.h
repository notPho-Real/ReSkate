#pragma once
#include "Engine/Game/Skater/native_animation_transaction_observation.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"
#include "Engine/Game/Skater/native_actor_tag_retirement.h"
#include "Engine/Game/Skater/native_pose_blend.h"
#include "Engine/Game/Skater/native_pose_mirror.h"
#include "Engine/Game/Skater/native_clip_mapping.h"
#include "Engine/Game/Skater/native_pose_parent_frame.h"
#if defined(_WIN32)
#include <intrin.h>
#endif

namespace dingosdk {
namespace native_actor_execution_detail {
namespace a=game::build::v20260929::native_actor;
namespace c=game::build::v20260929::arcade_held_flip;
using native_tag_binding_detail::pointer;
template<class Reader,std::size_t N>
bool code(Reader& read,std::uintptr_t at,const std::array<unsigned char,N>& expected) noexcept {
    auto actual=expected;return read(at,actual) && actual==expected;
}
inline std::uintptr_t evaluator(std::uintptr_t base,std::uintptr_t type) noexcept {
    if(type==base+a::actor_runtime_types[0])return base+a::ordinary_evaluate;
    if(type==base+a::actor_runtime_types[2])return base+a::optimized_evaluate;
    if(type==base+a::clip_runtime_types[0])return base+a::clip_evaluate;
    if(type==base+a::clip_runtime_types[1])return base+a::extended_clip_evaluate;
    return 0;
}
inline std::uintptr_t asset_type(std::uintptr_t base,std::uintptr_t type) noexcept {
    if(type==base+a::actor_runtime_types[0] || type==base+a::actor_runtime_types[2])return base+c::actor_type;
    if(type==base+a::clip_runtime_types[0] || type==base+a::clip_runtime_types[1])return base+a::clip_asset_type;
    return 0;
}
}
// Call only on the native animation job that owns the supplied asset/context.
// A readable pointer, or a cached observation of that job, does not grant this
// lifetime. Retain the source asset and model until release, not just until the
// factory returns. Image authentication belongs to the caller in addition to these
// entry checks. No function here changes an existing graph's controller slots.
class NativeActorFunctions {
    std::uintptr_t base_{};
    bool clips_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        using namespace native_actor_execution_detail;
        base_=0;clips_=false;
        if(!pointer(base) || !code(read,base+a::factory,a::factory_prefix) ||
           !code(read,base+a::ordinary_evaluate,a::ordinary_evaluate_prefix) ||
           !code(read,base+a::optimized_evaluate,a::optimized_evaluate_prefix) ||
           !code(read,base+a::destroy,a::destroy_prefix))return false;
        base_=base;return true;
    }
    // A clip binding is deliberately separate: the actor factory must never
    // receive a ClipControllerAsset through its similarly shaped interface.
    template<class Reader>
    bool bind_clip(Reader&& read,std::uintptr_t base) noexcept {
        using namespace native_actor_execution_detail;
        base_=0;clips_=false;
        if(!pointer(base) || !code(read,base+a::clip_factory,a::clip_factory_prefix) ||
           !code(read,base+a::clip_evaluate,a::clip_evaluate_prefix) ||
           !code(read,base+a::extended_clip_evaluate,a::extended_clip_evaluate_prefix) ||
           !code(read,base+a::destroy,a::destroy_prefix))return false;
        base_=base;clips_=true;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}

private:
    friend class NativeActorExecution;
#if defined(_WIN32)
    bool create(std::uintptr_t function,std::uintptr_t asset,std::uintptr_t context,std::uintptr_t& output) const noexcept {
        using namespace native_actor_execution_detail;
        if(!base_ || function!=base_+(clips_?a::clip_factory:a::factory))return false;
        using Factory=std::uintptr_t*(*)(std::uintptr_t,std::uintptr_t*,std::uintptr_t);
        return reinterpret_cast<Factory>(function)(asset+a::factory_interface,&output,context)==&output;
    }
    bool evaluate(std::uintptr_t function,std::uintptr_t actor,std::uintptr_t context,float delta,
                  std::uintptr_t& output) const noexcept {
        using namespace native_actor_execution_detail;
        if(!base_ || (clips_?
            (function!=base_+a::clip_evaluate && function!=base_+a::extended_clip_evaluate):
            (function!=base_+a::ordinary_evaluate && function!=base_+a::optimized_evaluate)))return false;
        using Evaluate=std::uintptr_t*(*)(std::uintptr_t,std::uintptr_t*,float,std::uintptr_t);
        return reinterpret_cast<Evaluate>(function)(actor,&output,delta,context)==&output;
    }
    void release(std::uintptr_t actor) const noexcept {
        using namespace native_actor_execution_detail;
        // This is the same atomic reference transfer used by native parent
        // controllers. The caller still holds one reference; never decrement
        // a borrowed actor or substitute the provider release function.
        static_assert(sizeof(long)==sizeof(std::int32_t));
        if(_InterlockedExchangeAdd(reinterpret_cast<volatile long*>(actor+a::references),-1)==1) {
            using Destroy=void(*)(std::uintptr_t);
            reinterpret_cast<Destroy>(base_+a::destroy)(actor);
        }
    }
#else
    bool create(std::uintptr_t,std::uintptr_t,std::uintptr_t,std::uintptr_t&) const=delete;
    bool evaluate(std::uintptr_t,std::uintptr_t,std::uintptr_t,float,std::uintptr_t&) const=delete;
    void release(std::uintptr_t) const=delete;
#endif
};

enum class NativeActorExecutionState { empty,ready,stopped,fault };
struct NativeActorPoseResult {
    std::uintptr_t pose{};
    float before_tick{},after_tick{};
    bool advanced{};
};
// Owns the actor or standalone clip factory's one reference. Explicit close is
// required on the owning animation job; an arbitrary-thread destructor must not call native code.
// Stop prevents further evaluation. It does not cancel queued animation tags,
// blend a pose back to riding, or report a gameplay transition complete.
class NativeActorExecution {
    std::uintptr_t base_{},actor_{},asset_{},asset_type_{},type_{},view_{},owner_{},provider_{},definition_{};
    std::uint64_t last_step_{},last_blend_step_{},last_mirror_step_{},last_parent_step_{};
    std::uintptr_t last_pose_{},last_context_{},last_builder_{};
    std::array<std::uint32_t,4> guid_{};
    NativeActorExecutionState state_{NativeActorExecutionState::empty};
    NativeClipMappingTransaction mapping_;
    bool mapping_attempted_{};
    std::optional<std::uint32_t> parent_rotation_;
    template<class Reader>
    bool current(Reader& read) const noexcept {
        using namespace native_actor_execution_detail;
        std::uintptr_t value{};std::int32_t count{};std::array<std::uint32_t,4> guid{};
        return actor_ && evaluator(base_,type_) && asset_type(base_,type_)==asset_type_ &&
            read(actor_,value) && value==type_ &&
            read(actor_+a::references,count) && count>0 &&
            read(actor_+c::actor_asset,value) && value==asset_ &&
            read(asset_,value) && value==asset_type_ &&
            read(asset_-c::asset_guid_prefix,guid) && guid==guid_ &&
            read(actor_+a::controller_owner,value) && value==owner_ &&
            read(actor_+a::controller_provider,value) && value==provider_ &&
            read(actor_+a::controller_definition,value) && value==definition_ &&
            read(type_+a::evaluate_slot,value) && value==evaluator(base_,type_) &&
            read(type_+a::destroy_slot,value) && value==base_+a::destroy;
    }
public:
    NativeActorExecution()=default;
    NativeActorExecution(const NativeActorExecution&)=delete;
    NativeActorExecution& operator=(const NativeActorExecution&)=delete;
    NativeActorExecutionState state() const noexcept {return state_;}
    bool reusable() const noexcept {return state_==NativeActorExecutionState::empty && mapping_.empty();}
    std::uintptr_t controller() const noexcept {return actor_;}
    std::uintptr_t view() const noexcept {return view_;}
    template<class Reader,class Calls>
    bool create(Reader&& read,Calls& calls,std::uintptr_t base,std::uintptr_t asset,
                std::uintptr_t context,std::uintptr_t expected_view) noexcept {
        using namespace native_actor_execution_detail;
        if(!reusable() || !calls.bound(base) ||
           !pointer(base) || !pointer(asset) || !pointer(context) || !pointer(expected_view))return false;
        std::uintptr_t type{},secondary{},function{},owner{},provider{},definition{},view{},parameters{},after{};
        if(!read(asset,type) || (type!=base+c::actor_type && type!=base+a::clip_asset_type))return false;
        const bool clip=type==base+a::clip_asset_type;
        if(!read(asset-c::asset_guid_prefix,guid_) ||
           !read(asset+a::factory_interface,secondary) ||
           secondary!=base+(clip?a::clip_factory_interface_type:a::factory_interface_type) ||
           !read(secondary+a::factory_slot,function) || function!=base+(clip?a::clip_factory:a::factory) ||
           !read(context+a::construction_owner,owner) || !pointer(owner) ||
           !read(context+a::construction_provider,provider) || !pointer(provider) ||
           !read(context+a::construction_definition,definition) || !pointer(definition) ||
           !read(context+a::construction_view,view) || view!=expected_view ||
           !read(context+a::construction_parameters,parameters))return false;
        if(parameters) {
            const auto actor_parameters=read_native_actor_parameters(read,base,parameters);
            const auto clip_parameters=read_native_clip_parameters(read,base,parameters);
            if(clip) {
                // An actor Mirrored field is not a clip initialization input.
                if(clip_parameters.status!=NativeActorParameterStatus::valid || clip_parameters.start<0)return false;
            } else if(actor_parameters.status!=NativeActorParameterStatus::valid &&
                      clip_parameters.status!=NativeActorParameterStatus::valid)return false;
        }
        if(!read(asset,after) || after!=type ||
           !read(context+a::construction_owner,after) || after!=owner ||
           !read(context+a::construction_provider,after) || after!=provider ||
           !read(context+a::construction_definition,after) || after!=definition ||
           !read(context+a::construction_view,after) || after!=view ||
           !read(context+a::construction_parameters,after) || after!=parameters)return false;
        base_=base;asset_=asset;asset_type_=type;view_=view;owner_=owner;
        const bool returned=calls.create(function,asset,context,actor_);
        if(!actor_) {base_=asset_=asset_type_=view_=owner_=0;return false;}
        // Keep an unexpected result quarantined instead of destroying through
        // an unrecognized table. This is a contract failure, never readiness.
        // The optimized factory may derive a new provider pair. Own and check
        // the actual returned pair, without assuming it equals the input.
        state_=NativeActorExecutionState::fault;
        if(!returned || !pointer(actor_) || !read(actor_,type_) || !evaluator(base_,type_) ||
           !read(actor_+a::controller_provider,provider_) || !pointer(provider_) ||
           !read(actor_+a::controller_definition,definition_) || !pointer(definition_) || !current(read))return false;
        state_=NativeActorExecutionState::ready;return true;
    }
    // Select native authored-channel activity before any evaluation. This
    // changes the private controller's mapping, never its shared source asset.
    // A failed attempt prevents evaluation and cannot be retried on this actor.
    template<class Reader,class Calls>
    bool use_authored_clip_channels(Reader&& read,Calls& calls,
            std::optional<std::uint32_t> parent_rotation=std::nullopt,
            std::optional<std::uint32_t> inactive_channel=std::nullopt) noexcept {
        if(state_!=NativeActorExecutionState::ready || last_step_ || mapping_attempted_ ||
           !current(read))return false;
        mapping_attempted_=true;
        const bool applied=mapping_.apply(read,calls,base_,actor_,asset_,
            std::array<std::uintptr_t,2>{provider_,definition_},[&]{return current(read);},parent_rotation,inactive_channel);
        if(!applied)state_=NativeActorExecutionState::fault;
        else parent_rotation_=parent_rotation;
        return applied;
    }
    template<class Reader,class Calls>
    std::optional<NativeActorPoseResult> evaluate(Reader&& read,Calls& calls,std::uintptr_t context,
                                                  float native_delta,std::uint64_t step) noexcept {
        using namespace native_actor_execution_detail;
        if(state_!=NativeActorExecutionState::ready || !calls.bound(base_) || !pointer(context) ||
           !step || step<=last_step_ || !std::isfinite(native_delta) || native_delta<0 || native_delta>8)return std::nullopt;
        std::uintptr_t builder{},view{},empty_pose{},after{};
        NativeActorPoseResult result;
        if(!current(read) || !read(context+a::evaluation_builder,builder) || !pointer(builder) ||
           !read(context+a::evaluation_view,view) || view!=view_ ||
           !read(base_+a::null_pose,empty_pose) ||
           !read(actor_+c::actor_time,result.before_tick) || !std::isfinite(result.before_tick))return std::nullopt;
        last_step_=step; // A failed invocation must not be retried in this step.
        last_pose_=last_context_=last_builder_=0;
        if(!calls.evaluate(evaluator(base_,type_),actor_,context,native_delta,result.pose) ||
           !current(read) || !read(context+a::evaluation_builder,after) || after!=builder ||
           !read(context+a::evaluation_view,after) || after!=view_ ||
           !read(actor_+c::actor_time,result.after_tick) || !std::isfinite(result.after_tick)) {
            state_=NativeActorExecutionState::fault;return std::nullopt;
        }
        result.advanced=result.after_tick>result.before_tick;
        if(!result.pose || result.pose==empty_pose)return std::nullopt;
        // The pose is an opaque native job result, valid only in this job.
        // It is neither a render skeleton nor a persistent reference to cache.
        last_pose_=result.pose;last_context_=context;last_builder_=builder;
        return result;
    }
    // Transform only this evaluation's owned job, before its final blend. This
    // is not a mirror toggle: repeating the call must never invert it again.
    // Native rig conventions still determine the resulting physical pose.
    template<class Reader,class MirrorCalls>
    std::optional<std::uintptr_t> mirror_current(Reader&& read,MirrorCalls& calls,
            std::uintptr_t context,std::uint64_t step) noexcept {
        using namespace native_actor_execution_detail;
        if(state_!=NativeActorExecutionState::ready || !calls.bound(base_) ||
           !step || step!=last_step_ || step==last_mirror_step_ || step==last_blend_step_ || step==last_parent_step_ ||
           context!=last_context_ || !last_pose_)return std::nullopt;
        std::uintptr_t builder{},view{},empty_pose{};std::uint32_t header{};
        if(!current(read) || !read(context+a::evaluation_builder,builder) || builder!=last_builder_ ||
           !read(context+a::evaluation_view,view) || view!=view_ ||
           !read(base_+a::null_pose,empty_pose) || last_pose_==empty_pose ||
           !read(last_pose_,header))return std::nullopt;
        const auto source=read_native_pose_source(read,base_,view_);
        if(!source || source->pose!=owner_ || source->definition!=definition_)return std::nullopt;
        const std::array<std::uintptr_t,2> pair{provider_,definition_};
        last_mirror_step_=step;
        std::uintptr_t output{},after{};
        const bool returned=calls.mirror(builder,pair,last_pose_,output);
        const auto current_source=read_native_pose_source(read,base_,view_);
        if(!returned || !pointer(output) || output==empty_pose || output==last_pose_ ||
           !read(output,header) || !current(read) ||
           !read(context+a::evaluation_builder,after) || after!=builder ||
           !read(context+a::evaluation_view,after) || after!=view || !current_source ||
           current_source->cell!=source->cell || current_source->runtime!=source->runtime ||
           current_source->source_view!=source->source_view || current_source->key!=source->key ||
           current_source->feature!=source->feature || current_source->provider!=source->provider ||
           current_source->pose!=source->pose || current_source->definition!=source->definition) {
            state_=NativeActorExecutionState::fault;return std::nullopt;
        }
        last_pose_=output;return output;
    }
    template<class Reader,class Calls>
    std::optional<std::uintptr_t> convert_parent_current(Reader&& read,Calls& calls,
            NativePoseParentFrameConfiguration& frame,std::uintptr_t context,std::uint64_t step) noexcept {
        using namespace native_actor_execution_detail;
        if(state_!=NativeActorExecutionState::ready || !parent_rotation_ || !step || step!=last_step_ ||
           step==last_parent_step_ || step==last_blend_step_ || context!=last_context_ || !last_pose_)return std::nullopt;
        std::uintptr_t builder{},view{};
        if(!read(context+a::evaluation_builder,builder) || builder!=last_builder_ ||
           !read(context+a::evaluation_view,view) || view!=view_)return std::nullopt;
        const auto source=read_native_pose_source(read,base_,view_);
        if(!source || source->pose!=owner_ || source->definition!=definition_)return std::nullopt;
        const auto same_owner=[&] {
            const auto after=read_native_pose_source(read,base_,view_);
            return current(read) && after && after->cell==source->cell && after->runtime==source->runtime &&
                after->source_view==source->source_view && after->key==source->key &&
                after->feature==source->feature && after->provider==source->provider &&
                after->pose==source->pose && after->definition==source->definition;
        };
        const auto configured=frame.binding(read,same_owner);
        if(!configured || configured->owner!=owner_ || configured->definition!=definition_ ||
           configured->view!=view_ || *parent_rotation_!=game::build::v20260929::pose_parent_frame::joint_activity_stride*static_cast<std::uint32_t>(configured->parent)+
               game::build::v20260929::pose_parent_frame::joint_rotation_activity)return std::nullopt;
        last_parent_step_=step;
        const auto converted=frame.compose(read,calls,same_owner,context,last_pose_,step);
        if(!converted || !same_owner()) {state_=NativeActorExecutionState::fault;return std::nullopt;}
        last_pose_=*converted;return converted;
    }
    // Call before returning from the same native evaluation that produced the
    // owned actor job. Identity checks are not a cross-thread lifetime lease.
    // The caller authenticates the local model and owns this serialized job.
    template<class Reader,class BlendCalls>
    std::optional<std::uintptr_t> blend_original(Reader&& read,BlendCalls& calls,
            std::uintptr_t context,std::uint64_t step,std::uintptr_t original_pose,
            float actor_weight,bool preserve_trajectory=false) noexcept {
        using namespace native_actor_execution_detail;
        if(state_!=NativeActorExecutionState::ready || !calls.bound(base_) ||
           !step || step!=last_step_ || step==last_blend_step_ || context!=last_context_ ||
           (parent_rotation_ && last_parent_step_!=step) || !last_pose_ || !pointer(original_pose) || !std::isfinite(actor_weight) ||
           actor_weight<0 || actor_weight>1)return std::nullopt;
        std::uintptr_t builder{},view{},empty_pose{};std::uint32_t header{};
        if(!current(read) || !read(context+a::evaluation_builder,builder) || builder!=last_builder_ ||
           !read(context+a::evaluation_view,view) || view!=view_ ||
           !read(base_+a::null_pose,empty_pose) || original_pose==empty_pose ||
           !read(original_pose,header) || !read(last_pose_,header))return std::nullopt;
        const auto source=read_native_pose_source(read,base_,view_);
        if(!source || source->pose!=owner_ || source->definition!=definition_)return std::nullopt;
        const std::array<std::uintptr_t,2> pair{provider_,definition_};
        last_blend_step_=step; // A failed native job construction is not retried.
        std::uintptr_t output{},after{};
        bool returned{};
        if(preserve_trajectory) {
            if constexpr(requires {calls.trajectory_bound(base_);
                calls.blend_preserving_trajectory(builder,pair,original_pose,last_pose_,actor_weight,
                    NativePoseTrajectorySets{},output);}) {
                const auto sets=read_native_pose_trajectory_sets(read,base_,pair);
                if(!sets || !calls.trajectory_bound(base_))return std::nullopt;
                returned=calls.blend_preserving_trajectory(builder,pair,original_pose,last_pose_,actor_weight,*sets,output);
                const auto after_sets=read_native_pose_trajectory_sets(read,base_,pair);
                returned=returned && after_sets && *sets==*after_sets;
            }
        } else returned=calls.blend(builder,pair,original_pose,last_pose_,actor_weight,output);
        const auto current_source=read_native_pose_source(read,base_,view_);
        if(!returned || !output || output==empty_pose || !current(read) ||
           !read(context+a::evaluation_builder,after) || after!=builder ||
           !read(context+a::evaluation_view,after) || after!=view || !current_source ||
           current_source->cell!=source->cell || current_source->runtime!=source->runtime ||
           current_source->source_view!=source->source_view || current_source->key!=source->key ||
           current_source->feature!=source->feature || current_source->provider!=source->provider ||
           current_source->pose!=source->pose || current_source->definition!=source->definition) {
            state_=NativeActorExecutionState::fault;return std::nullopt;
        }
        return output;
    }
    void stop() noexcept {if(state_==NativeActorExecutionState::ready)state_=NativeActorExecutionState::stopped;}
    template<class Reader,class Calls>
    bool release_reference(Reader&& read,Calls& calls) noexcept {
        if((state_!=NativeActorExecutionState::stopped && state_!=NativeActorExecutionState::fault) ||
           !calls.bound(base_) || !current(read) ||
           native_actor_tag_retirement(read,base_,actor_)!=NativeTagRetirement::retired)return false;
        const auto actor=actor_;actor_=0;state_=NativeActorExecutionState::empty;
        calls.release(actor);base_=asset_=asset_type_=type_=view_=owner_=provider_=definition_=0;
        last_step_=last_blend_step_=last_mirror_step_=last_parent_step_=0;last_pose_=last_context_=last_builder_=0;
        mapping_attempted_=false;parent_rotation_.reset();return true;
    }
};
}
