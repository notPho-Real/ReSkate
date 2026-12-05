#include "arcade_native_stance.h"
#include "arcade_input_dispatch.h"
#include "arcade_stance_transaction.h"
#include "arcade_stance_physics.h"
#include "arcade_stance_animation.h"
#include "arcade_stance_jobs.h"
#include "arcade_stance_support.h"
#include "arcade_stance_routing.h"
#include "arcade_stance_pose_probe.h"
#include "Engine/Game/Skater/native_riding_actions.h"
#include "Extension/Progression/local_entitlement_trigger_runtime.h"
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Game/Build/image_identity.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Core/Log/logging.h"
#include "Engine/Game/Build/20260929/arcade_stance.h"
#include <atomic>
#include <algorithm>
#include <mutex>
#include <Windows.h>
#if defined(DINGOSDK_DEV_TOOLS)
#include "Extension/Skater/native_animation_graphs.h"
#include "arcade_mode.h"
#include "Engine/Game/Skater/animation_values.h"
#include "Engine/Game/Skater/native_launch_enum.h"
#include "Engine/Game/Build/20260929/arcade_native_probe.h"
#include "Engine/Game/Skater/native_bool_default.h"
#include "Engine/Game/Build/supported_build.h"
#include "Engine/Game/Skater/native_blendspace_observation.h"
#include "Engine/Game/Skater/native_animation_transaction_observation.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"
#include "Engine/Game/Skater/native_pose_source.h"
#include <intrin.h>
#include <string_view>
#include <cstring>
#endif

namespace dingosdk::arcade_mode::native_stance {
namespace {
namespace contract=game::build::v20260929::arcade_stance;
std::mutex mutex;
// A native submission may wait for original physics. Keep this publication
// lock independent of the coordinator/actuator lock and never hold it through
// a native submission or cleanup. When both are needed, coordinator precedes physics.
std::mutex physics_mutex;
std::uintptr_t image{};
std::atomic<bool> permitted{};
bool physical_permitted{};
StanceTransaction transaction;
StancePhysicsSource physical_source,cleanup_source;
// Both caches come from one original callback. The cleanup observer already
// exists in Arcade; this stores its receipt, without advancing another clock.
MotionCleanupProof cleanup_proof;
InputNativeContext paired_input;
void clear_physics() noexcept {
    physical_source.clear();cleanup_source.clear();cleanup_proof={};paired_input={};
}
NativeRidingDriveReader drive_reader;
std::uint64_t contact_subscription{},contact_owner_generation{};
NoBailSkater contact_owner{};
void release_contacts() noexcept {
    native_contacts::release(contact_subscription);contact_subscription=contact_owner_generation=0;contact_owner={};
}
// The native animation executor owns no additional input or physics clock.
// Worker and input callbacks serialize through its own lock; original physics
// publication never waits for native submission while holding that lock.
struct NativeStancePort {
    mutable std::mutex animation_mutex;
    StanceAnimationTransaction<> animation;
    std::atomic<bool> watching{},owned{},ready{},support_ready{};
    struct Source {
        NoBailSkater skater{};
        StancePoseProfile profile{};
        std::uintptr_t board{};
        std::uint64_t generation{},step{},at{};
    };
    std::optional<Source> source;
    // Controller polling holds Arcade's input lock. It must never wait for a
    // native submission that can depend on the original physics callback.
    mutable std::mutex receipt_mutex;
    struct Published {
        std::optional<Source> source;
        StanceTransactionOwner owner{};
        std::uint64_t serial{};
        StanceNativeObservation observation{};
        StanceCleanup cleanup{StanceCleanup::unavailable},release{StanceCleanup::unavailable};
    } published;
    struct Cancellation {StanceTransactionPlan plan;StanceStop reason;std::uint64_t at;};
    std::optional<Cancellation> pending_cancel;
    bool cancellation_failed{};
    std::uint64_t foreign_views{};
    StanceRestorationBinding restoration;
    StanceNativeOperations operations() const noexcept {
        // Native support combines original contacts and authenticated solver
        // ownership. Downstream consumers remain an independent unavailable
        // gate; passive animation properties cannot qualify them.
        const bool connected=ready.load(std::memory_order_acquire);
        return {connected,connected,connected,connected,connected,support_ready.load(std::memory_order_acquire),false,2000,1000};
    }
    StanceTransactionFrame physical_frame(const NoBailSkater& skater,const InputNativeContext& native,std::uint64_t now,bool cleanup=false) const noexcept {
        StanceTransactionFrame result;result.native=native;result.competing_action=true;
        result.owner.entity=skater.entity;result.owner.core=skater.core;result.owner.generation=native.generations.owner;
        result.enabled=!cleanup && permitted;result.gameplay=!cleanup && permitted;
        std::lock_guard physics_lock(physics_mutex);
        const auto& cache=cleanup?cleanup_source:physical_source;
        const NativeInputOwner expected{skater.base,skater.entity,skater.core,skater.context,skater.rig};
        const auto& proof=cleanup_proof.observed;
        if(cleanup_proof.inspected && proof.valid && proof.owner==expected &&
           proof.sampled_at==native.sampled_at && (cleanup || paired_input==native))
            result.pose_clock={proof.owner_generation,proof.physics_step,proof.sampled_at};
        if(const auto* pose=cache.current(
                {skater.base,skater.entity,skater.core,skater.context,skater.rig},native,now)) {
            result.owner.board=pose->board_physics;
            result.publication=cache.publication(
                {skater.base,skater.entity,skater.core,skater.context,skater.rig},native,now);
            result.board_contact=cache.board_contact(
                {skater.base,skater.entity,skater.core,skater.context,skater.rig},native,now);
            result.physical.physics_step=native.physics_step;
            result.physical.travel_velocity=pose->travel_velocity;
            result.physical.board_axis={pose->board_reference[8],pose->board_reference[9],pose->board_reference[10]};
            result.physical.board_up={pose->board_reference[4],pose->board_reference[5],pose->board_reference[6]};
            result.physical.board_center={pose->board_reference[12],pose->board_reference[13],pose->board_reference[14]};
            result.physical.left_foot={pose->left_foot[12],pose->left_foot[13],pose->left_foot[14]};
            result.physical.right_foot={pose->right_foot[12],pose->right_foot[13],pose->right_foot[14]};
            result.physical.hips_axis_z={pose->hips[8],pose->hips[9],pose->hips[10]};
            if(pose->world_motion_target) {
                const auto& target=*pose->world_motion_target;
                result.physical.motion_target_axis={target[8],target[9],target[10]};
                result.physical.motion_target_known=true;
            }
            result.physical.rigid_body_pose_known=true;result.physical.board_reference_known=true;
            result.physical.native_support=stance_riding_support(skater,native,*pose,result.board_contact,now);
            result.push_frame=pose->push_frame;
            result.actions=pose->actions;
            result.steering=pose->steering;
            result.competing_action=!pose->actions || pose->actions->classification_held();
            result.animation_root_frame=pose->animation_root_frame;
        }
        // These are authenticated rigid-body transforms, including the fixed
        // board reference8 and hips bone basis. They do not name anatomical
        // forward or nose/tail. Contact/solver support is distinct from the
        // physical endpoint and the still-unqualified downstream consumers.
        return result;
    }
    StanceTransactionFrame frame(const NoBailSkater& skater,const InputNativeContext& native,std::uint64_t now) const noexcept {
        auto result=physical_frame(skater,native,now);
        std::lock_guard lock(receipt_mutex);
        const auto& observed=published.source;
        if(observed && observed->skater==skater && observed->board==result.owner.board &&
           observed->generation==native.generations.owner && observed->step<=native.physics_step &&
           now>=observed->at && now-observed->at<=InputTiming::native_sample_lease_ms) {
            result.owner.animation=observed->profile.view;result.stance=observed->profile.source;
            result.stance_authoritative=result.physical.measured_leading()==result.stance.leading();
            result.ordinary_forward=native.flip.state==100 && native.flip.mode<=1 && !native.airborne && !native.rail_family;
            result.push_routing=observe_stance_push_routing(result,observed->profile,
                {observed->skater.entity,observed->skater.core,observed->profile.view,observed->board,observed->generation},
                observed->step,observed->at,now);
        }
        // Native interpretation remains unavailable until its actual consumers
        // qualify. This publication neither rewrites nor fabricates trick state.
        return result;
    }
    StanceTransactionFrame snapshot(const native_animation_jobs::Job& job,std::uint64_t now) noexcept {
        std::optional<InputNativeContext> native;
        {
            std::lock_guard lock(physics_mutex);
            if(animation.uses_cleanup() && !restoration.observe(job.owner,cleanup_proof,now))return {};
            const auto& cache=animation.uses_cleanup()?cleanup_source:physical_source;
            native=cache.owner_observation(
                {job.owner.base,job.owner.entity,job.owner.core,job.owner.context,job.owner.rig},now);
        }
        if(!native)return {};
        auto result=physical_frame(job.owner,*native,now,animation.uses_cleanup());
        if((animation.phase()==StanceAnimationTransaction<>::Phase::retained ||
            animation.phase()==StanceAnimationTransaction<>::Phase::failed_retained) && !result.owner.board) {
            std::lock_guard lock(physics_mutex);
            const auto& cache=animation.uses_cleanup()?cleanup_source:physical_source;
            result.owner.board=cache.owner_board(
                {job.owner.base,job.owner.entity,job.owner.core,job.owner.context,job.owner.rig},*native,now);
        }
        result.owner.animation=job.native.view;return result;
    }
    void retain_interest() noexcept {
        using Phase=StanceAnimationTransaction<>::Phase;
        const auto phase=animation.phase();
        {
            std::lock_guard lock(receipt_mutex);
            published={source,animation.plan().owner,animation.plan().serial,animation.observation(),
                cancellation_failed?StanceCleanup::unavailable:animation.cleanup(),animation.release(animation.plan())};
        }
        owned.store(animation.busy() || phase==Phase::retained || !animation.actuator.available() ||
            animation.actuator.pose_owner.active(),std::memory_order_release);
    }
    bool request(const StanceTransactionPlan& plan) noexcept {
        std::unique_lock lock(animation_mutex,std::try_to_lock);
        if(!lock.owns_lock() || !operations().complete())return false;
        NoBailSkater skater{};
        if(!no_bail_skater(skater))return false;
        StanceRestorationBinding next;
        {
            std::lock_guard physics_lock(physics_mutex);
            if(paired_input.physics_step!=plan.start_step ||
               !next.bind(plan.owner,skater,paired_input,cleanup_proof))return false;
        }
        if(!animation.request(plan,skater,GetTickCount64()))return false;
        restoration=next;cancellation_failed=false;retain_interest();return true;
    }
    StanceNativeObservation observe(const StanceTransactionPlan& plan) noexcept {
        std::lock_guard lock(receipt_mutex);
        return plan.serial==published.serial && plan.owner==published.owner?published.observation:StanceNativeObservation{};
    }
    StanceCleanup cancel_owned(const StanceTransactionPlan& plan,StanceStop reason,std::uint64_t requested_at) noexcept {
        if(!plan.serial || !plan.owner.valid() || plan.serial!=animation.plan().serial || plan.owner!=animation.plan().owner)return StanceCleanup::unavailable;
        const auto now=GetTickCount64();
        const bool off=reason==StanceStop::off || reason==StanceStop::menu || reason==StanceStop::owner_changed;
        if(off && !animation.uses_cleanup()) {
            NoBailSkater skater{};std::optional<InputNativeContext> cleanup;
            if(!no_bail_skater(skater))return StanceCleanup::unavailable;
            {
                std::lock_guard physics_lock(physics_mutex);
                if(!restoration.observe(skater,cleanup_proof,now))return StanceCleanup::unavailable;
                cleanup=cleanup_source.owner_observation(
                    {skater.base,skater.entity,skater.core,skater.context,skater.rig},restoration.generation(),now);
            }
            if(!cleanup)return StanceCleanup::unavailable;
            auto frame=physical_frame(skater,*cleanup,now,true);frame.owner.animation=plan.owner.animation;
            if(!animation.use_cleanup(restoration,frame,now))return StanceCleanup::unavailable;
        }
        const auto result=animation.cancel(plan,now,off,requested_at);
        retain_interest();return result;
    }
    StanceCleanup cancel(const StanceTransactionPlan& plan,StanceStop reason,std::uint64_t requested_at=0) noexcept {
        if(!requested_at)requested_at=GetTickCount64();
        std::unique_lock lock(animation_mutex,std::try_to_lock);
        if(lock.owns_lock())return cancel_owned(plan,reason,requested_at);
        std::lock_guard receipt_lock(receipt_mutex);
        if(!plan.serial || !plan.owner.valid() || plan.serial!=published.serial || plan.owner!=published.owner)return StanceCleanup::unavailable;
        // Only the current journal transaction can queue this withdrawal.
        // A repeated poll cannot change its source, serial or cleanup deadline.
        if(!pending_cancel)pending_cancel=Cancellation{plan,reason,requested_at};
        else {
            pending_cancel->at=std::min(pending_cancel->at,requested_at);
            if(reason==StanceStop::off || reason==StanceStop::menu || reason==StanceStop::owner_changed)
                pending_cancel->reason=reason;
        }
        return StanceCleanup::pending;
    }
    void consume_cancel() noexcept {
        std::optional<Cancellation> pending;
        {
            std::lock_guard lock(receipt_mutex);
            pending=pending_cancel;pending_cancel.reset();
        }
        if(pending) {
            const auto result=cancel_owned(pending->plan,pending->reason,pending->at);
            cancellation_failed=result==StanceCleanup::unavailable;
            retain_interest();
        }
    }
    void poll_worker() noexcept {
        std::unique_lock lock(animation_mutex,std::try_to_lock);
        if(lock.owns_lock())consume_cancel();
    }
    StanceCleanup release(const StanceTransactionPlan& plan) noexcept {
        std::lock_guard lock(receipt_mutex);
        return plan.serial==published.serial && plan.owner==published.owner?published.release:StanceCleanup::unavailable;
    }
    StanceCleanup poll_cleanup(const StanceTransactionPlan& plan) noexcept {
        std::lock_guard lock(receipt_mutex);
        if(plan.serial!=published.serial || plan.owner!=published.owner)return StanceCleanup::unavailable;
        return pending_cancel?StanceCleanup::pending:published.cleanup;
    }
    void visit_graph(const native_animation_jobs::Graph& value) noexcept {
        if(value.observed.guid!=stance_graph_guid)return;
        std::lock_guard lock(animation_mutex);
        consume_cancel();
        if(value.observed.view!=value.job.native.view) {++foreign_views;return;}
        const auto now=GetTickCount64();
        const auto current=snapshot(value.job,now);
        const auto binding=native_animation_jobs::graph_mirroring(value,stance_graph_guid);
        if(binding && current.native.fresh(now) && current.owner.board) {
            const auto profile=StancePoseProfile::capture(StanceNativeActuator::read_properties(value.job),
                value.job.native.view,current.physical.measured_leading());
            if(profile)source=Source{value.job.owner,*profile,current.owner.board,
                current.native.generations.owner,current.native.physics_step,current.native.sampled_at};
            else source.reset();
        } else source.reset();
        if(owned.load(std::memory_order_acquire))animation.graph(value,binding,current,now);
        retain_interest();
    }
    void visit(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission) noexcept {
        std::lock_guard lock(animation_mutex);
        consume_cancel();
        if(owned.load(std::memory_order_acquire))animation.visit(job,submission,
            [&]{return snapshot(job,GetTickCount64());},[]{return GetTickCount64();});
        else submission.finish();
        retain_interest();
    }
} native_port;
#if defined(DINGOSDK_DEV_TOOLS)
namespace animation=game::build::v20260929::animation_values;
constexpr std::array<std::string_view,4> producer_names{
    "Animation/Dingo/Bool.Anim.Mirrored", "Animation/Dingo/Bool.GP.Push.Mongo",
    "Animation/Dingo/Bool.GP.TwoFeetOnBoard", "Animation/Dingo/Bool.Intent.SwitchFromFakie"};
struct StateFlowScope {
    std::uint64_t epoch{};
    NativeStateFlowObservation sample{};
    std::uintptr_t context{};
    std::uint64_t invocation{};
};
thread_local StateFlowScope executing_stateflow;
struct BoolTagScope {
    std::uint64_t epoch{};
    std::uintptr_t tag{},descriptor{},model{},snapshot{};
    std::uint32_t mode{};
    int source{-1};
    std::optional<NativeAnimationTagDispatch> dispatch;
};
thread_local BoolTagScope executing_bool_tag;
struct BlendspaceScope {
    std::uint64_t epoch{};
    std::uintptr_t controller{},master{},subject{},view{};
};
thread_local BlendspaceScope executing_blendspace;
struct ProducerRow {
    std::uint64_t ms{};
    std::uintptr_t caller{},instance{};
    std::uint32_t expression{},key_before{},key_after{},state{};
    unsigned property{};
    BlendspaceScope blendspace{};
    BoolTagScope tag{};
    StateFlowScope parent{};
    std::array<std::uintptr_t,24> commit_route_rvas{};
    unsigned commit_route_depth{};
    bool commit_route_attempted{};
    std::uintptr_t view{};
    bool local_view{};
    int before{-1},after{-1};
    std::uint8_t requested{};
    bool owner_current{};
};
struct ActorRow {
    NativeActorObservation sample{};
    std::uint64_t ms{},before_ms{};
    std::uintptr_t parameters{};
    float before_tick{},delta{},start_tick{};
    bool initialized{};
    NativeActorParameters initialization{};
    std::uint32_t content_flags{};
    int actor_mirrored{-1};
    bool content_flags_known{};
};
struct FactoryRow {
    std::uint64_t ms{},before_ms{};
    std::uintptr_t asset{},view{},parameters{},actor{},runtime_type{};
    std::array<std::uint32_t,4> guid{};
    std::uint32_t content_flags{};
    float loop_point{};
    NativeActorParameterStatus parameter_status{NativeActorParameterStatus::unreadable};
    bool local_view{},result_readable{};
    NativeClipParameters clip_parameters{};
    std::array<std::uintptr_t,3> construction{},retained{};
    bool construction_readable{},construction_stable{},retained_readable{};
    std::optional<NativePoseSource> local_before{},local_after{},view_before{},view_after{};
    StateFlowScope parent{};
};
struct BlendspaceRow {
    NativeBlendspaceObservation before{},after{};
    std::uint64_t ms{},before_ms{};
    float delta{};
    bool local_view{};
    StateFlowScope parent{};
};
struct OnboardBoundary {
    std::uint64_t read_completed_ms{};
    std::optional<NativeStateFlowObservation> graph;
    std::optional<NativeStateFlowMirrorBinding> binding;
    NoBailSkater owner{};
    NativeInputFrame physics{};
    bool owner_current{},local_view{},graph_stable{},binding_stable{};
};
struct OnboardRow {
    std::uint64_t epoch{},invocation{},before_ms{},after_ms{};
    std::uintptr_t context{},native_result{};
    float delta{};
    OnboardBoundary before{},after{};
    bool within_window{},binding_unchanged{},physics_continuous{};
};
struct ProducerCapture {
    std::mutex mutex;
    std::atomic<std::uint64_t> until{},dropped{};
    NoBailSkater owner{};
    std::uintptr_t model{};
    std::array<std::uintptr_t,producer_names.size()> descriptors{};
    std::array<ProducerRow,4096> rows{};
    std::size_t count{},drained{};
    unsigned commit_route_attempts{};
    std::array<ActorRow,4096> actors{};
    std::size_t actor_count{},actors_drained{};
    std::uint64_t actor_rejected{},actor_started{},actor_paired{},actor_foreign_view{};
    std::array<FactoryRow,1024> factories{};
    std::size_t factory_count{},factories_drained{};
    std::uint64_t factory_started{},factory_paired{},factory_rejected{};
    bool factory_attached{};
    std::array<BlendspaceRow,1024> blendspaces{};
    std::size_t blendspace_count{},blendspaces_drained{};
    std::uint64_t blendspace_started{},blendspace_paired{},blendspace_rejected{};
    bool blendspace_attached{},stateflow_attached{},bool_tag_attached{};
    std::uint64_t epoch{};
    bool pending{},attached{};
    std::optional<NativeLaunchModelBinding> launch_model;
    std::optional<NativeLaunchEnumBinding> launch_enum;
    std::array<LaunchProbeTicket,1024> launches{};
    std::size_t launch_count{},launches_drained{};
    std::uint64_t launch_serial{},launch_started{},launch_paired{},launch_foreign{},launch_generation{};
    bool launch_retired{};
    std::uint64_t stateflow_invocation{};
    std::array<OnboardRow,1024> onboard{};
    std::size_t onboard_count{},onboard_drained{};
    std::uint64_t onboard_started{},onboard_paired{},onboard_unattributed{};
} producer;
// Preserve the native return register as well as its arguments. Nothing here
// invokes the setter except the original game invocation being observed.
using BoolSetter=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,std::uint8_t);
BoolSetter original_bool_setter{};
// S04 reached the real mode2 commitment without the selected shuffle actor.
// Retain the existing parent scope and one bounded native call route at that
// precise event, so graph ownership does not depend on a guessed clip GUID.
// Non-game frames retain their positions as zero RVAs; a stack is not ownership.
template<class Capture>
void capture_commit_route(ProducerRow& row,std::uintptr_t base,Capture capture) noexcept {
    if(row.property || !row.local_view || !row.owner_current || !row.tag.epoch ||
       row.tag.epoch!=producer.epoch || row.tag.mode!=2 || row.tag.source<0 || row.tag.source>1 ||
       row.before<0 || row.before>1 || row.after!=static_cast<int>(row.requested) ||
       row.after==row.before || row.after!=1-row.tag.source || producer.commit_route_attempts>=4)return;
    ++producer.commit_route_attempts;row.commit_route_attempted=true;
    std::array<void*,24> frames{};
    row.commit_route_depth=std::min<unsigned>(capture(frames.data(),static_cast<unsigned>(frames.size())),
                                            static_cast<unsigned>(frames.size()));
    for(unsigned i=0;i<row.commit_route_depth;++i) {
        const auto at=reinterpret_cast<std::uintptr_t>(frames[i]);
        if(at>=base && at-base<supported_build::game_image_size)row.commit_route_rvas[i]=at-base;
    }
}

int producer_value(std::uintptr_t base,std::uintptr_t descriptor,std::uintptr_t model,
                   std::uint32_t& key) noexcept {
    if(!memory::peek(descriptor+animation::key,key))return -1;
    const auto value=read_native_bool_view([](auto at,auto& v){return memory::peek(at,v);},base,descriptor,model);
    return value?static_cast<int>(*value):-1;
}
std::uintptr_t observe_bool_setter(std::uintptr_t secondary,std::uintptr_t model,std::uint8_t value) {
    const auto until=producer.until.load(std::memory_order_acquire);
    if(!until)return original_bool_setter(secondary,model,value);
    const auto saved_error=GetLastError();
    const auto now=GetTickCount64();
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()) {
        producer.dropped.fetch_add(1,std::memory_order_relaxed);
        SetLastError(saved_error);return original_bool_setter(secondary,model,value);
    }
    const auto descriptor=secondary>=animation::secondary_type?secondary-animation::secondary_type:0;
    const auto found=std::find(producer.descriptors.begin(),producer.descriptors.end(),descriptor);
    if(now>=until || !producer.until.load(std::memory_order_acquire) || !descriptor ||
       found==producer.descriptors.end()) {
        lock.unlock();SetLastError(saved_error);return original_bool_setter(secondary,model,value);
    }
    NoBailSkater current{};std::uintptr_t current_model{};
    if(!no_bail_skater(current) || current!=producer.owner ||
       !memory::peek(current.core+animation::model,current_model) || current_model!=producer.model) {
        producer.until.store(0,std::memory_order_release);
        producer.dropped.fetch_add(1,std::memory_order_relaxed);
        lock.unlock();SetLastError(saved_error);return original_bool_setter(secondary,model,value);
    }
    ProducerRow row{};row.ms=now;row.property=static_cast<unsigned>(found-producer.descriptors.begin());
    row.requested=value;row.view=model;row.local_view=model==producer.model+animation::model_state;
    if(executing_bool_tag.epoch && executing_bool_tag.epoch==producer.epoch &&
       executing_bool_tag.descriptor==descriptor && executing_bool_tag.model+animation::model_state==model)
        row.tag=executing_bool_tag;
    if(executing_blendspace.epoch && executing_blendspace.epoch==producer.epoch)row.blendspace=executing_blendspace;
    if(executing_stateflow.epoch && executing_stateflow.epoch==producer.epoch)row.parent=executing_stateflow;
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
    row.caller=caller>=current.base?caller-current.base:0;
    std::uintptr_t resource{};
    const auto vm=profile_runtime::executing_expression;
    if(vm) {
        namespace expression=game::build::v20260929::arcade_fingerflip;
        memory::peek(vm+expression::vm_instance,row.instance);
        if(memory::peek(vm+expression::vm_resource,resource))memory::peek(resource+expression::resource_key,row.expression);
    }
    row.before=producer_value(current.base,descriptor,model,row.key_before);
    memory::peek(current.context+contract::physics_state,row.state);
    SetLastError(saved_error);
    const auto result=original_bool_setter(secondary,model,value);
    const auto native_error=GetLastError();
    row.after=producer_value(current.base,descriptor,model,row.key_after);
    row.owner_current=no_bail_skater(current) && current==producer.owner;
    capture_commit_route(row,producer.owner.base,[](void** frames,unsigned count) {
        return CaptureStackBackTrace(1,static_cast<DWORD>(count),frames,nullptr);
    });
    if(producer.count<producer.rows.size())producer.rows[producer.count++]=row;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
    SetLastError(native_error);return result;
}
// The observer preserves last-error around reads and locks as well as around
// original setter forwarding. It never invokes or cancels an animation actor.
struct PreserveLastError {
    DWORD value=GetLastError();
    ~PreserveLastError(){SetLastError(value);}
};

// The existing input journal publishes this cleanup proof before mode/route
// gates. It preserves its original owner generation, physics step and time.
std::optional<NativeInputFrame> launch_physics_sample(std::uint64_t now) noexcept {
    namespace p=game::build::v20260929::arcade_native_probe;
    if(producer.launch_retired || !producer.launch_model || producer.launch_model->model!=producer.model)return {};
    NoBailSkater before{},after{};
    if(!no_bail_skater(before) || before!=producer.owner ||
       !native_launch_enum_detail::model_current([](auto at,auto& value){return memory::peek(at,value);},
           before.base,*producer.launch_model)) {
        producer.launch_retired=true;return {};
    }
    NativeRequestSample sample{};
    sample.valid=memory::peek(before.context+p::request_words,sample.words) &&
        memory::peek(before.context+p::selected_state,sample.state) &&
        memory::peek(before.rig+p::crouch_mode,sample.crouch_mode);
    MotionCleanupProof proof;
    (void)native_air_context(now,{before.base,before.entity,before.core,before.context,before.rig},sample,&proof);
    const auto& frame=proof.observed;
    if(!proof.inspected || !frame.valid || frame.owner!=NativeInputOwner{
            before.base,before.entity,before.core,before.context,before.rig} ||
       !frame.owner_generation || !frame.physics_step || now<frame.sampled_at ||
       now-frame.sampled_at>InputTiming::native_sample_lease_ms ||
       !no_bail_skater(after) || after!=before)return {};
    if(producer.launch_generation && producer.launch_generation!=frame.owner_generation) {
        // Keep optional storage alive while a nested reader holds its binding;
        // retirement revokes all current predicates until the next capture.
        producer.launch_retired=true;return {};
    }
    producer.launch_generation=frame.owner_generation;
    return frame;
}

NativeLaunchParentScope launch_parent_scope() noexcept {
    const auto& current=executing_stateflow;
    NativeLaunchParentScope out;
    out.epoch=current.epoch;out.invocation=current.invocation;
    out.graph=current.sample.controller;out.asset=current.sample.asset;
    out.context=current.context;out.view=current.sample.view;out.entry_node=current.sample.child;
    std::memcpy(out.guid.data(),current.sample.guid.data(),out.guid.size());
    return out;
}
NativeLaunchParentObservation launch_parent_sample(const LaunchProbeTicket& ticket,bool entered) noexcept {
    const auto current=[&] {
        const auto now=GetTickCount64();
        if(!ticket.physics_before.valid || !producer.pending || ticket.epoch!=producer.epoch ||
           ticket.parent_scope.epoch!=ticket.epoch ||
           now>=producer.until.load(std::memory_order_acquire) ||
           ticket.parent_scope!=launch_parent_scope() ||
           (entered && LaunchProbeScope::current()!=&ticket))return false;
        const auto physics=launch_physics_sample(now);
        return physics && launch_physics_continuity(ticket.physics_before,*physics);
    };
    return read_native_launch_parent([](auto at,auto& value){return memory::peek(at,value);},
        current,producer.owner.base,ticket.parent_scope,ticket.scope,
        producer.model+game::build::v20260929::launch_selection::model_view);
}

bool launch_current(const NativeInputFrame& before,std::uint64_t epoch,NativeLaunchScope scope) noexcept {
    const auto now=GetTickCount64();
    if(!producer.pending || producer.epoch!=epoch || now>=producer.until.load(std::memory_order_acquire))return false;
    namespace a=game::build::v20260929::launch_selection;
    std::uintptr_t view{};
    if(scope.view!=producer.model+a::model_view ||
       !memory::peek(scope.context+a::evaluation_view,view) || view!=scope.view)return false;
    const auto after=launch_physics_sample(now);
    return after && launch_physics_continuity(before,*after);
}
std::optional<std::int32_t> launch_current_flip(const NativeInputFrame& frame,std::uint64_t epoch,NativeLaunchScope scope) noexcept {
    if(!producer.launch_enum)return {};
    return read_native_launch_enum([](auto at,auto& value){return memory::peek(at,value);},
        [&]{return launch_current(frame,epoch,scope);},producer.owner.base,*producer.launch_enum);
}
void prepare_launch_binding(const NoBailSkater& owner) noexcept {
    producer.launch_model={};producer.launch_enum={};producer.launch_generation=0;producer.launch_retired=false;
    const auto current=[&] {
        NoBailSkater after{};return no_bail_skater(after) && after==owner;
    };
    const auto read=[](auto at,auto& value){return memory::peek(at,value);};
    producer.launch_model=prepare_native_launch_model(read,current,owner.base,owner.entity,owner.core);
    if(!producer.launch_model || producer.launch_model->model!=producer.model) {
        producer.launch_model={};return;
    }
    // The existing bounded discovery reader can omit a signed -1 value. In
    // that case bind by exact GUID/type and configured membership once; the
    // enum remains signed and its value is independently read on each callback.
    try {
        const auto values=animation_values::read(owner.base,owner.core);
        const auto selected=values.find("Animation/Dingo/EnumGS.Anim.CurrentFlipTrick");
        if(selected!=values.end() && !selected->second.boolean && !selected->second.real &&
           !selected->second.defaulted)
            producer.launch_enum=prepare_native_launch_enum(read,current,owner.base,*producer.launch_model,
                selected->second.descriptor,selected->second.output);
    } catch(...) {producer.launch_enum={};}
    if(!producer.launch_enum)
        producer.launch_enum=discover_native_launch_enum(read,current,owner.base,*producer.launch_model);
}

using ActorFactory=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,std::uintptr_t);
ActorFactory original_actor_factory{};
// A foreign construction view is reported as foreign, never attributed to the
// local rider. The native factory owns all allocations, parameters and output.
std::uintptr_t observe_actor_factory(std::uintptr_t secondary,std::uintptr_t output,std::uintptr_t context) {
    if(!producer.until.load(std::memory_order_acquire))return original_actor_factory(secondary,output,context);
    FactoryRow row{};std::uint64_t epoch{};
    {
        const PreserveLastError error;
        std::unique_lock lock(producer.mutex,std::try_to_lock);
        if(!lock.owns_lock())producer.dropped.fetch_add(1,std::memory_order_relaxed);
        else if(producer.pending && GetTickCount64()<producer.until.load(std::memory_order_acquire)) {
            namespace layout=game::build::v20260929::native_actor;
            namespace asset_layout=game::build::v20260929::arcade_held_flip;
            NoBailSkater current{};std::uintptr_t model{},type{},interface_type{};
            row.before_ms=GetTickCount64();
            row.asset=secondary>=layout::factory_interface?secondary-layout::factory_interface:0;
            if(!no_bail_skater(current) || current!=producer.owner ||
               !memory::peek(current.core+animation::model,model) || model!=producer.model) {
                producer.until.store(0,std::memory_order_release);++producer.factory_rejected;
            } else if(row.asset>=0x10000 && !(row.asset&7) &&
                      memory::peek(row.asset,type) && type==current.base+asset_layout::actor_type &&
                      memory::peek(secondary,interface_type) && interface_type==current.base+layout::factory_interface_type &&
                      memory::peek(row.asset-asset_layout::asset_guid_prefix,row.guid) &&
                      memory::peek(row.asset+layout::asset_content_flags,row.content_flags) &&
                      memory::peek(row.asset+layout::asset_loop_point,row.loop_point) && std::isfinite(row.loop_point) &&
                      memory::peek(context+layout::construction_view,row.view) &&
                      memory::peek(context+layout::construction_parameters,row.parameters)) {
                row.local_view=row.view==model+animation::model_state;
                row.construction_readable=memory::peek(context,row.construction);
                const auto read=[](auto at,auto& v){return memory::peek(at,v);};
                row.local_before=read_native_pose_source(read,current.base,model+animation::model_state);
                row.view_before=row.local_view?row.local_before:read_native_pose_source(read,current.base,row.view);
                row.parameter_status=read_native_actor_parameters([](auto at,auto& v){return memory::peek(at,v);},
                    current.base,row.parameters).status;
                row.clip_parameters=read_native_clip_parameters([](auto at,auto& v){return memory::peek(at,v);},current.base,row.parameters);
                if(executing_stateflow.epoch==producer.epoch)row.parent=executing_stateflow;
                epoch=producer.epoch;++producer.factory_started;
            } else ++producer.factory_rejected;
        }
    }
    const auto result=original_actor_factory(secondary,output,context);
    if(!epoch)return result;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return result;}
    if(!producer.pending || epoch!=producer.epoch)return result;
    NoBailSkater current{};std::uintptr_t model{},view{},asset_type{},interface_type{};
    std::array<std::uint32_t,4> guid{};
    namespace layout=game::build::v20260929::native_actor;
    namespace asset_layout=game::build::v20260929::arcade_held_flip;
    row.ms=GetTickCount64();
    if(row.ms<row.before_ms || row.ms>=producer.until.load(std::memory_order_acquire) ||
       !no_bail_skater(current) || current!=producer.owner ||
       !memory::peek(current.core+animation::model,model) || model!=producer.model ||
       !memory::peek(context+layout::construction_view,view) || view!=row.view ||
       !memory::peek(row.asset,asset_type) || asset_type!=current.base+asset_layout::actor_type ||
       !memory::peek(secondary,interface_type) || interface_type!=current.base+layout::factory_interface_type ||
       !memory::peek(row.asset-asset_layout::asset_guid_prefix,guid) || guid!=row.guid) {
        ++producer.factory_rejected;return result;
    }
    // The ABI returns the supplied smart-pointer slot, not the controller.
    // Preserve an unreadable/null result as such; do not invent an actor.
    row.result_readable=result==output && memory::peek(output,row.actor);
    if(row.result_readable && row.actor) {
        std::uintptr_t type{};
        row.result_readable=!(row.actor&7) && memory::peek(row.actor,type) && type>=current.base;
        if(row.result_readable)row.runtime_type=type-current.base;
    }
    std::array<std::uintptr_t,3> construction_after{};
    row.construction_stable=row.construction_readable && memory::peek(context,construction_after) &&
        construction_after==row.construction;
    // Unknown returned types remain in the row, with no interpretation of their
    // private fields. Equality here is a sample, not a retained native lifetime.
    if(row.result_readable && row.actor &&
       (row.runtime_type==layout::actor_runtime_types[0] || row.runtime_type==layout::actor_runtime_types[2]))
        row.retained_readable=memory::peek(row.actor+layout::controller_owner,row.retained);
    const auto read=[](auto at,auto& v){return memory::peek(at,v);};
    row.local_after=read_native_pose_source(read,current.base,model+animation::model_state);
    row.view_after=row.local_view?row.local_after:read_native_pose_source(read,current.base,row.view);
    ++producer.factory_paired;
    if(producer.factory_count<producer.factories.size())producer.factories[producer.factory_count++]=row;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
    return result;
}
using BlendspaceEvaluate=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,float,std::uintptr_t);
BlendspaceEvaluate original_blendspace_evaluate{};
bool same_onboard_graph(const NativeStateFlowObservation& a,const NativeStateFlowObservation& b) noexcept {
    return a.controller==b.controller && a.asset==b.asset && a.child==b.child &&
        a.view==b.view && a.guid==b.guid && a.mirrored==b.mirrored;
}
OnboardBoundary onboard_boundary(std::uintptr_t controller,std::uintptr_t context,std::uint64_t now) noexcept {
    OnboardBoundary out;
    const auto read=[](auto at,auto& value){return memory::peek(at,value);};
    out.graph=read_native_stateflow(read,producer.owner.base,controller,context);
    std::uintptr_t model{};
    out.owner_current=no_bail_skater(out.owner) && out.owner==producer.owner &&
        read(out.owner.core+animation::model,model) && model==producer.model;
    out.local_view=out.owner_current && out.graph && out.graph->view==model+animation::model_state;
    if(out.graph && out.graph->guid==stance_graph_guid) {
        // Keep foreign matching graphs as raw observations. Supplying their
        // actual view authenticates shape, never local ownership or mutation.
        out.binding=read_native_stateflow_mirror_binding(read,producer.owner.base,controller,
            context,out.graph->view,stance_graph_guid);
        const auto repeated=read_native_stateflow_mirror_binding(read,producer.owner.base,controller,
            context,out.graph->view,stance_graph_guid);
        out.binding_stable=out.binding && repeated && *out.binding==*repeated &&
            out.binding->controller==out.graph->controller && out.binding->asset==out.graph->asset &&
            out.binding->node==out.graph->child && out.binding->view==out.graph->view &&
            out.binding->guid==out.graph->guid && out.binding->mirrored==(out.graph->mirrored!=0);
    }
    const auto repeated_graph=read_native_stateflow(read,producer.owner.base,controller,context);
    out.graph_stable=out.graph && repeated_graph && same_onboard_graph(*out.graph,*repeated_graph);
    // This is an optional original-physics receipt, not a new animation clock.
    // Missing publication or lock contention stays unavailable.
    std::unique_lock lock(physics_mutex,std::try_to_lock);
    if(lock.owns_lock() && out.owner_current && cleanup_proof.inspected) {
        const auto& frame=cleanup_proof.observed;
        if(frame.valid && frame.owner==NativeInputOwner{out.owner.base,out.owner.entity,out.owner.core,out.owner.context,out.owner.rig} &&
           frame.owner_generation && frame.physics_step && now>=frame.sampled_at &&
           now-frame.sampled_at<=InputTiming::native_sample_lease_ms)out.physics=frame;
    }
    if(lock.owns_lock())lock.unlock();
    NoBailSkater after{};std::uintptr_t model_after{};
    out.owner_current=out.owner_current && no_bail_skater(after) && after==out.owner &&
        read(after.core+animation::model,model_after) && model_after==model;
    out.local_view=out.owner_current && out.local_view;
    if(!out.owner_current)out.physics={};
    out.read_completed_ms=GetTickCount64();
    // The proof can age while the boundary reads run. Retain its raw receipt,
    // but only mark it available when still fresh after the last read.
    if(out.physics.valid && (out.read_completed_ms<now ||
       out.read_completed_ms<out.physics.sampled_at ||
       out.read_completed_ms-out.physics.sampled_at>InputTiming::native_sample_lease_ms))
        out.physics.valid=false;
    return out;
}
std::uintptr_t observe_stateflow_evaluate(native_animation_jobs::GraphEvaluate original_stateflow_evaluate,std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    if(!producer.until.load(std::memory_order_acquire))return original_stateflow_evaluate(controller,output,delta,context);
    StateFlowScope current;std::optional<OnboardRow> onboard;
    {
        const PreserveLastError error;
        std::unique_lock lock(producer.mutex,std::try_to_lock);
        if(!lock.owns_lock())producer.dropped.fetch_add(1,std::memory_order_relaxed);
        else if(producer.pending && GetTickCount64()<producer.until.load(std::memory_order_acquire)) {
            const auto now=GetTickCount64();
            const auto sample=read_native_stateflow([](auto at,auto& v){return memory::peek(at,v);},producer.owner.base,controller,context);
            NoBailSkater owner{};std::uintptr_t model{};
            if(no_bail_skater(owner) && owner==producer.owner &&
               memory::peek(owner.core+animation::model,model) && model==producer.model && sample)
                current={producer.epoch,*sample,context,++producer.stateflow_invocation};
            if(sample && sample->guid==stance_graph_guid) {
                OnboardRow row;row.epoch=producer.epoch;
                row.invocation=current.invocation?current.invocation:++producer.stateflow_invocation;
                row.before_ms=now;row.context=context;row.delta=delta;
                row.before=onboard_boundary(controller,context,now);
                // Preserve the matching anchor even if the repeated read lost
                // the graph; that loss cannot silently remove this callback.
                if(!row.before.graph)row.before.graph=sample;
                ++producer.onboard_started;
                if(!row.before.local_view)++producer.onboard_unattributed;
                onboard=std::move(row);
            }
        }
    }
    struct Scope {StateFlowScope previous=executing_stateflow;~Scope(){executing_stateflow=previous;}} scope;
    executing_stateflow=current;
    const auto result=original_stateflow_evaluate(controller,output,delta,context);
    if(onboard) {
        const PreserveLastError error;
        std::unique_lock lock(producer.mutex,std::try_to_lock);
        if(!lock.owns_lock())producer.dropped.fetch_add(1,std::memory_order_relaxed);
        else if(producer.pending && producer.epoch==onboard->epoch) {
            auto& row=*onboard;row.native_result=result;row.after_ms=GetTickCount64();
            row.after=onboard_boundary(controller,context,row.after_ms);
            row.within_window=row.before_ms<=row.before.read_completed_ms &&
                row.before.read_completed_ms<=row.after_ms && row.after_ms<=row.after.read_completed_ms &&
                row.after.read_completed_ms<producer.until.load(std::memory_order_acquire);
            row.binding_unchanged=row.before.graph_stable && row.after.graph_stable &&
                row.before.binding_stable && row.after.binding_stable &&
                row.before.binding && row.after.binding && *row.before.binding==*row.after.binding;
            row.physics_continuous=row.before.physics.valid && row.after.physics.valid &&
                launch_physics_continuity(row.before.physics,row.after.physics);
            ++producer.onboard_paired;
            if(row.before.local_view && !row.after.local_view)++producer.onboard_unattributed;
            if(producer.onboard_count<producer.onboard.size())producer.onboard[producer.onboard_count++]=row;
            else producer.dropped.fetch_add(1,std::memory_order_relaxed);
        }
        // A closed/replaced epoch counts this entry as unpaired. Never attach
        // its return to the next capture or manufacture a completion.
    }
    return result;
}
using BoolTagEvaluate=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,std::uintptr_t,std::uintptr_t,std::uintptr_t);
BoolTagEvaluate original_bool_tag_evaluate{};
std::uintptr_t observe_bool_tag_evaluate(std::uintptr_t tag,std::uintptr_t unused2,std::uintptr_t unused3,
                                       std::uintptr_t model,std::uintptr_t snapshot) {
    if(!producer.until.load(std::memory_order_acquire))return original_bool_tag_evaluate(tag,unused2,unused3,model,snapshot);
    BoolTagScope current;
    {
        const PreserveLastError error;
        std::unique_lock lock(producer.mutex,std::try_to_lock);
        if(!lock.owns_lock())producer.dropped.fetch_add(1,std::memory_order_relaxed);
        else if(producer.pending && GetTickCount64()<producer.until.load(std::memory_order_acquire)) {
            namespace a=game::build::v20260929::native_actor;
            NoBailSkater owner{};std::uintptr_t owner_model{},descriptor{};std::uint32_t mode{};
            if(no_bail_skater(owner) && owner==producer.owner &&
               memory::peek(owner.core+animation::model,owner_model) && owner_model==producer.model &&
               memory::peek(tag+a::bool_tag_descriptor,descriptor) && memory::peek(tag+a::bool_tag_mode,mode)) {
                descriptor&=~std::uintptr_t{4};
                if(std::find(producer.descriptors.begin(),producer.descriptors.end(),descriptor)!=producer.descriptors.end() && descriptor) {
                    const auto value=read_native_bool_view([](auto at,auto& v){return memory::peek(at,v);},owner.base,descriptor,snapshot);
                    current={producer.epoch,tag,descriptor,model,snapshot,mode,value?static_cast<int>(*value):-1,{}};
                    current.dispatch=read_native_animation_tag_dispatch(
                        [](auto at,auto& v){return memory::peek(at,v);},owner.base,tag,snapshot);
                }
            }
        }
    }
    struct Scope {BoolTagScope previous=executing_bool_tag;~Scope(){executing_bool_tag=previous;}} scope;
    executing_bool_tag=current;
    return original_bool_tag_evaluate(tag,unused2,unused3,model,snapshot);
}
std::optional<NativeBlendspaceObservation> blendspace_sample(std::uintptr_t controller,std::uintptr_t context) noexcept {
    NoBailSkater current{};std::uintptr_t model{};
    if(!no_bail_skater(current) || current!=producer.owner ||
       !memory::peek(current.core+animation::model,model) || model!=producer.model) {
        producer.until.store(0,std::memory_order_release);++producer.blendspace_rejected;return std::nullopt;
    }
    namespace layout=game::build::v20260929::native_actor;
    std::uintptr_t asset{};std::array<std::uint32_t,4> guid{};
    if(!memory::peek(controller+layout::blendspace_asset,asset) || asset<0x10000 ||
       !memory::peek(asset-contract::asset_guid_prefix,guid) || guid!=contract::shuffle_blendspace_guid_words)
        return std::nullopt;
    auto result=read_native_blendspace_observation([](auto at,auto& value){return memory::peek(at,value);},
        current.base,controller,context);
    if(!result || result->guid!=guid){++producer.blendspace_rejected;return std::nullopt;}
    return result;
}
std::uintptr_t observe_blendspace_evaluate(std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    if(!producer.until.load(std::memory_order_acquire))return original_blendspace_evaluate(controller,output,delta,context);
    BlendspaceRow row{};std::uint64_t epoch{};
    {
        const PreserveLastError error;
        std::unique_lock lock(producer.mutex,std::try_to_lock);
        if(!lock.owns_lock())producer.dropped.fetch_add(1,std::memory_order_relaxed);
        else if(producer.pending && GetTickCount64()<producer.until.load(std::memory_order_acquire)) {
            const auto before=blendspace_sample(controller,context);
            if(before && std::isfinite(delta)) {
                row.before=*before;row.before_ms=GetTickCount64();row.delta=delta;
                row.local_view=before->view==producer.model+animation::model_state;
                if(executing_stateflow.epoch==producer.epoch)row.parent=executing_stateflow;
                epoch=producer.epoch;++producer.blendspace_started;
            } else if(before)++producer.blendspace_rejected;
        }
    }
    std::uintptr_t result{};
    {
        struct Scope {
            BlendspaceScope previous=executing_blendspace;
            ~Scope(){executing_blendspace=previous;}
        } scope;
        // Correlation only. A nested evaluation cannot inherit another graph's
        // identity, and a foreign view never becomes a local ownership proof.
        executing_blendspace={epoch,controller,row.before.master,row.before.subject,row.before.view};
        result=original_blendspace_evaluate(controller,output,delta,context);
    }
    if(!epoch)return result;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return result;}
    if(!producer.pending || producer.epoch!=epoch)return result;
    row.ms=GetTickCount64();
    if(row.ms<row.before_ms || row.ms>=producer.until.load(std::memory_order_acquire)) {
        ++producer.blendspace_rejected;return result;
    }
    const auto after=blendspace_sample(controller,context);
    if(!after)return result;
    if(after->asset!=row.before.asset || after->guid!=row.before.guid || after->view!=row.before.view ||
       after->master!=row.before.master || after->subject!=row.before.subject ||
       after->master_type!=row.before.master_type || after->subject_type!=row.before.subject_type ||
       after->master_known!=row.before.master_known || after->master_asset!=row.before.master_asset ||
       after->master_guid!=row.before.master_guid || after->master_duration!=row.before.master_duration) {
        ++producer.blendspace_rejected;return result;
    }
    row.after=*after;++producer.blendspace_paired;
    if(producer.blendspace_count<producer.blendspaces.size())producer.blendspaces[producer.blendspace_count++]=row;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
    return result;
}
std::optional<NativeActorObservation> actor_sample(std::uintptr_t actor,std::uintptr_t view) noexcept {
    NoBailSkater before{},after{};std::uintptr_t model{};
    if(!no_bail_skater(before) || before!=producer.owner ||
       !memory::peek(before.core+animation::model,model) || model!=producer.model) {
        producer.until.store(0,std::memory_order_release);++producer.actor_rejected;return std::nullopt;
    }
    // A different view is outside this capture. Do not infer ownership through
    // nearby pointers or another animation instance of the same asset.
    if(view!=model+animation::model_state){++producer.actor_foreign_view;return std::nullopt;}
    auto sample=read_native_actor_observation([](auto at,auto& v){return memory::peek(at,v);},
        before.base,actor,view,model+animation::model_state);
    if(!sample || !no_bail_skater(after) || after!=before ||
       !memory::peek(before.core+animation::model,model) || model!=producer.model) {
        ++producer.actor_rejected;return std::nullopt;
    }
    return sample;
}
void append_actor(const ActorRow& row) noexcept {
    if(producer.actor_count<producer.actors.size())producer.actors[producer.actor_count++]=row;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
}
void drain_producers() noexcept {
    std::vector<OnboardRow> onboard;
    std::uint64_t onboard_total{},onboard_unpaired{},onboard_unattributed{};
    std::array<ProducerRow,64> rows{};std::array<ActorRow,64> actors{};
    std::array<FactoryRow,16> factories{};
    std::array<BlendspaceRow,16> blendspaces{};
    std::array<LaunchProbeTicket,16> launches{};std::size_t launch_count{};
    std::uint64_t launch_total{},launch_unpaired{},launch_foreign{};bool launch_bound{};
    std::size_t count{},actor_count{},factory_count{},blendspace_count{};
    std::uint64_t epoch{},dropped{},total{},actor_total{},actor_rejected{},actor_unpaired{},foreign_view{};
    std::uint64_t factory_total{},factory_rejected{},factory_unpaired{};
    std::uint64_t blendspace_total{},blendspace_rejected{},blendspace_unpaired{};bool ended{};
    {
        std::lock_guard lock(producer.mutex);
        if(!producer.pending)return;
        epoch=producer.epoch;
        NoBailSkater current{};
        if(GetTickCount64()>=producer.until.load(std::memory_order_acquire) ||
           !no_bail_skater(current) || current!=producer.owner)producer.until.store(0,std::memory_order_release);
        while(count<rows.size() && producer.drained<producer.count)rows[count++]=producer.rows[producer.drained++];
        while(actor_count<actors.size() && producer.actors_drained<producer.actor_count)
            actors[actor_count++]=producer.actors[producer.actors_drained++];
        while(factory_count<factories.size() && producer.factories_drained<producer.factory_count)
            factories[factory_count++]=producer.factories[producer.factories_drained++];
        while(blendspace_count<blendspaces.size() && producer.blendspaces_drained<producer.blendspace_count)
            blendspaces[blendspace_count++]=producer.blendspaces[producer.blendspaces_drained++];
        while(launch_count<launches.size() && producer.launches_drained<producer.launch_count)
            launches[launch_count++]=producer.launches[producer.launches_drained++];
        const auto onboard_available=std::min<std::size_t>(16,producer.onboard_count-producer.onboard_drained);
        onboard.reserve(onboard_available);
        while(onboard.size()<onboard_available)
            onboard.push_back(producer.onboard[producer.onboard_drained++]);
        ended=!producer.until.load(std::memory_order_acquire) && producer.drained==producer.count &&
            producer.actors_drained==producer.actor_count && producer.factories_drained==producer.factory_count && producer.blendspaces_drained==producer.blendspace_count && producer.launches_drained==producer.launch_count && producer.onboard_drained==producer.onboard_count;
        if(ended){onboard_total=producer.onboard_count;onboard_unpaired=producer.onboard_started-producer.onboard_paired;
            onboard_unattributed=producer.onboard_unattributed;}
        if(ended){launch_total=producer.launch_count;launch_unpaired=producer.launch_started-producer.launch_paired;
            launch_foreign=producer.launch_foreign;launch_bound=producer.launch_enum.has_value();
            producer.launch_enum={};producer.launch_model={};
            actor_total=producer.actor_count;actor_rejected=producer.actor_rejected;
            actor_unpaired=producer.actor_started-producer.actor_paired;foreign_view=producer.actor_foreign_view;
            factory_total=producer.factory_count;factory_rejected=producer.factory_rejected;
            factory_unpaired=producer.factory_started-producer.factory_paired;
            blendspace_total=producer.blendspace_count;blendspace_rejected=producer.blendspace_rejected;
            blendspace_unpaired=producer.blendspace_started-producer.blendspace_paired;}
        if(ended){producer.pending=false;total=producer.count;dropped=producer.dropped.load(std::memory_order_relaxed);}
    }
    for(std::size_t i=0;i<count;++i) {
        const auto& row=rows[i];
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE PRODUCER: epoch={} ms={} property={} requested={} before={} after={} key_before={} key_after={} caller_rva={} expression={} instance={} state={} owner_current={} blendspace={} master={} subject={} blendspace_view={} view={} local_view={} tag={} tag_mode={} tag_snapshot={} tag_source={} parent={} parent_asset={} parent_child={} parent_view={} parent_mirrored={} parent_guid_words_le={:08x},{:08x},{:08x},{:08x} commit_route_attempted={} commit_route_depth={} physical_completion=unverified.",
            epoch,row.ms,row.property,row.requested,row.before,row.after,row.key_before,row.key_after,
            row.caller,row.expression,row.instance,row.state,row.owner_current,
            row.blendspace.controller,row.blendspace.master,row.blendspace.subject,row.blendspace.view,row.view,row.local_view,row.tag.tag,row.tag.mode,row.tag.snapshot,row.tag.source,
            row.parent.sample.controller,row.parent.sample.asset,row.parent.sample.child,row.parent.sample.view,
            row.parent.epoch?static_cast<int>(row.parent.sample.mirrored):-1,
            row.parent.sample.guid[0],row.parent.sample.guid[1],row.parent.sample.guid[2],row.parent.sample.guid[3],
            row.commit_route_attempted,row.commit_route_depth);
        if(row.tag.epoch) {
            const auto dispatch=row.tag.dispatch.value_or(NativeAnimationTagDispatch{});
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE TAG DISPATCH: epoch={} ms={} tag={} snapshot={} bound={} collection={} asset={} queue={} count={} index={} phase={} actor_ownership=unattributed.",
                epoch,row.ms,row.tag.tag,row.tag.snapshot,row.tag.dispatch.has_value(),dispatch.collection,
                dispatch.asset,dispatch.queue,dispatch.count,dispatch.index,dispatch.phase);
        }
        for(unsigned frame=0;frame<row.commit_route_depth;++frame)
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE COMMIT ROUTE: epoch={} ms={} tag={} frame={} game_rva={} ownership=unattributed.",
                epoch,row.ms,row.tag.tag,frame,row.commit_route_rvas[frame]);
    }
    for(std::size_t i=0;i<actor_count;++i) {
        const auto& row=actors[i];const auto& a=row.sample;const auto& g=a.guid_words;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE ACTOR: epoch={} ms={} before_ms={} initialized={} actor={} asset={} guid_words_le={:08x},{:08x},{:08x},{:08x} parameters={} start_tick={} before_tick={} tick={} duration={} delta={} physical_completion=unverified.",
            epoch,row.ms,row.before_ms,row.initialized,a.actor,a.asset,g[0],g[1],g[2],g[3],
            row.parameters,row.start_tick,row.before_tick,a.tick,a.duration,row.delta);
        if(row.initialized) {
            const auto& p=row.initialization;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE ACTOR INIT: epoch={} ms={} actor={} parameter_status={} orientation={},{},{},{} position={},{},{} scale={} parameter_start={} facing={} parameter_mirrored={} orientation_valid={} actor_mirrored={} content_flags_known={} content_flags={} physical_completion=unverified.",
                epoch,row.ms,a.actor,static_cast<unsigned>(p.status),
                p.orientation[0],p.orientation[1],p.orientation[2],p.orientation[3],
                p.position[0],p.position[1],p.position[2],p.scale,p.start_tick,p.facing,
                p.mirrored,p.orientation_valid,row.actor_mirrored,row.content_flags_known,row.content_flags);
        }
    }
    for(std::size_t i=0;i<factory_count;++i) {
        const auto& row=factories[i];const auto& g=row.guid;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE FACTORY: epoch={} ms={} before_ms={} asset={} guid_words_le={:08x},{:08x},{:08x},{:08x} view={} local_view={} parameters={} parameter_status={} content_flags={} loop_point={} actor={} runtime_type_rva={} result_readable={} clip_parameter_status={} clip_start={} clip_count={} clip_items={},{},{},{} parent={} parent_view={} parent_mirrored={} physical_completion=unverified.",
            epoch,row.ms,row.before_ms,row.asset,g[0],g[1],g[2],g[3],row.view,row.local_view,row.parameters,
            static_cast<unsigned>(row.parameter_status),row.content_flags,row.loop_point,row.actor,row.runtime_type,row.result_readable,
            static_cast<unsigned>(row.clip_parameters.status),row.clip_parameters.start,row.clip_parameters.count,
            row.clip_parameters.items[0],row.clip_parameters.items[1],row.clip_parameters.items[2],row.clip_parameters.items[3],
            row.parent.sample.controller,row.parent.sample.view,row.parent.epoch?static_cast<int>(row.parent.sample.mirrored):-1);
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE FACTORY CONTEXT: epoch={} ms={} actor={} view={} local_view={} construction_readable={} construction_stable={} construction_owner={} construction_provider={} construction_definition={} retained_readable={} retained_owner={} retained_provider={} retained_definition={} lifetime_ownership=unattributed.",
            epoch,row.ms,row.actor,row.view,row.local_view,row.construction_readable,row.construction_stable,
            row.construction[0],row.construction[1],row.construction[2],row.retained_readable,
            row.retained[0],row.retained[1],row.retained[2]);
        const auto emit_source=[&](const char* origin,const std::optional<NativePoseSource>& source) {
            const auto value=source.value_or(NativePoseSource{});
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE FACTORY POSE SOURCE: epoch={} ms={} actor={} origin={} readable={} view={} source_view={} inherited={} cell={} runtime={} feature={} provider={} pose={} definition={} lifetime_ownership=unattributed.",
                epoch,row.ms,row.actor,origin,source.has_value(),value.view,value.source_view,value.inheritance,
                value.cell,value.runtime,value.feature,value.provider,value.pose,value.definition);
        };
        emit_source("local_before",row.local_before);emit_source("local_after",row.local_after);
        emit_source("construction_before",row.view_before);emit_source("construction_after",row.view_after);
    }
    for(std::size_t i=0;i<blendspace_count;++i) {
        const auto& row=blendspaces[i];const auto& a=row.before;const auto& g=a.master_guid;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE BLENDSPACE: epoch={} ms={} before_ms={} controller={} asset={} view={} local_view={} master={} subject={} master_type_rva={} subject_type_rva={} master_known={} master_asset={} master_guid_words_le={:08x},{:08x},{:08x},{:08x} master_before={} master_after={} master_duration={} delta={} parent={} parent_asset={} parent_guid_words_le={:08x},{:08x},{:08x},{:08x} parent_child={} parent_view={} parent_mirrored={} physical_completion=unverified.",
            epoch,row.ms,row.before_ms,a.controller,a.asset,a.view,row.local_view,a.master,a.subject,a.master_type,a.subject_type,
            a.master_known,a.master_asset,g[0],g[1],g[2],g[3],a.master_tick,row.after.master_tick,a.master_duration,row.delta,row.parent.sample.controller,row.parent.sample.asset,
            row.parent.sample.guid[0],row.parent.sample.guid[1],row.parent.sample.guid[2],row.parent.sample.guid[3],
            row.parent.sample.child,row.parent.sample.view,row.parent.epoch?static_cast<int>(row.parent.sample.mirrored):-1);
    }

    for(std::size_t i=0;i<launch_count;++i) {
        const auto& row=launches[i];
        const auto a=row.before.value_or(NativeLaunchPtmObservation{});
        const auto b=row.after.value_or(NativeLaunchPtmObservation{});
        const auto s=row.selection.value_or(NativeLaunchSelectionObservation{});
        const auto emit_parent=[&](const char* phase,const NativeLaunchParentObservation& parent) {
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE LAUNCH PARENT: epoch={} serial={} phase={} status={} repeated_stable={} interval_stable={} graph_epoch={} invocation={} graph={} graph_asset={} graph_context={} entry_view={} entry_node={} current_view={} current_graph_type={} current_graph_asset={} local_view={} node={} node_type={} node_asset={} node_child={} child_type={} adapter={} adapter_child={} adapter_mapping={} wrapper={} wrapper_type={} wrapper_asset={} tagged_config={} config_asset={} configuration={} configuration_type={} wrapper_child={} ptm={} ptm_asset={} launch_context={} launch_view={} view_parent={} view_root={} node_mirrored={} node_evaluation_mirrored={} wrapper_parity={} candidate_only=true foreign_attribution=false consumer_authority=false.",
                row.epoch,row.serial,phase,static_cast<unsigned>(parent.status),parent.stable,row.parent_interval_stable,
                parent.scope.epoch,parent.scope.invocation,parent.scope.graph,parent.scope.asset,parent.scope.context,
                parent.scope.view,parent.scope.entry_node,parent.graph_view,parent.graph_type,parent.graph_asset,parent.local_view,parent.node,parent.node_type,
                parent.node_asset,parent.node_child,parent.child_type,parent.adapter,parent.adapter_child,parent.adapter_mapping,
                parent.wrapper,parent.wrapper_type,parent.wrapper_asset,parent.tagged_config,parent.config_asset,
                parent.configuration,parent.configuration_type,parent.wrapper_child,parent.launch.ptm,parent.ptm_asset,
                parent.launch.context,parent.launch.view,parent.view_parent,parent.view_root,
                parent.node_mirrored,parent.node_evaluation_mirrored,parent.wrapper_parity);
        };
        emit_parent("entry",row.parent_before);emit_parent("exit",row.parent_after);

        std::array<std::uint32_t,4> database_guid{},sequence_guid{};
        std::memcpy(database_guid.data(),s.database_guid.data(),s.database_guid.size());
        std::memcpy(sequence_guid.data(),s.sequence_guid.data(),s.sequence_guid.size());
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE LAUNCH: epoch={} serial={} before_ms={} after_ms={} status={} ptm={} view={} before_known={} after_known={} before_asset={} after_asset={} selection_asset={} before_tick={} after_tick={} before_duration={} after_duration={} delta={} current_before_known={} current_before={} current_after_known={} current_after={} owner_generation={} physics_step={} physics_ms={} after_step={} after_physics_ms={} commits={} committed={} unmatched={} selection_known={} key={} database={} clip={} sequence={} selection_mirrored={} initialization={} advanced={} contaminated={} selection_changed={} parent_parity=unavailable effective_pose=unavailable consumer_authority=false.",
            row.epoch,row.serial,row.before_ms,row.after_ms,static_cast<unsigned>(row.status),row.scope.ptm,row.scope.view,
            row.before.has_value(),row.after.has_value(),a.asset,b.asset,s.ptm.asset,a.tick,b.tick,a.duration,b.duration,row.delta,
            row.current_before.has_value(),row.current_before.value_or(-1),row.current_after.has_value(),row.current_after.value_or(-1),
            row.physics_before.owner_generation,row.physics_before.physics_step,row.physics_before.sampled_at,
            row.physics_after.physics_step,row.physics_after.sampled_at,row.commits,row.committed,row.unmatched_commits,
            row.selection.has_value(),s.key,s.database,s.clip,s.sequence,s.selection_mirrored,row.initialization,row.advanced,
            row.contaminated,row.selection_changed);
        if(row.selection)logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE LAUNCH SELECTION: epoch={} serial={} clip_index={} sample_index={} database_guid_words_le={:08x},{:08x},{:08x},{:08x} sequence_guid_words_le={:08x},{:08x},{:08x},{:08x} table_length=unavailable sample_semantics=unavailable.",
            row.epoch,row.serial,s.clip_index,s.sample_index,database_guid[0],database_guid[1],database_guid[2],database_guid[3],
            sequence_guid[0],sequence_guid[1],sequence_guid[2],sequence_guid[3]);
    }
    for(std::size_t i=0;i<onboard.size();++i) {
        const auto& row=onboard[i];
        const auto emit=[&](const char* phase,const OnboardBoundary& boundary) {
            const auto graph=boundary.graph.value_or(NativeStateFlowObservation{});
            const auto binding=boundary.binding.value_or(NativeStateFlowMirrorBinding{});
            const auto& physical=boundary.physics;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE ONBOARD BINDING: epoch={} invocation={} phase={} before_ms={} after_ms={} read_completed_ms={} delta={} native_result={} within_window={} graph_known={} graph_stable={} controller={} asset={} entry_child={} view={} guid_words_le={:08x},{:08x},{:08x},{:08x} graph_mirrored={} binding_known={} binding_stable={} binding_unchanged={} context={} node={} child={} child_type={} pipeline={} mirrored={} evaluation_mirrored={} local_view={} owner_current={} owner_base={} owner_entity={} owner_core={} owner_context={} owner_rig={} physics_known={} physics_owner={} physics_owner_base={} physics_owner_core={} physics_owner_context={} physics_owner_rig={} physics_generation={} physics_step={} physics_ms={} physics_state={} physics_airborne={} physics_continuous={} physics_domain=original_cleanup consumer_authority=false physical_completion=unverified.",
                row.epoch,row.invocation,phase,row.before_ms,row.after_ms,boundary.read_completed_ms,row.delta,row.native_result,row.within_window,
                boundary.graph.has_value(),boundary.graph_stable,graph.controller,graph.asset,graph.child,graph.view,
                graph.guid[0],graph.guid[1],graph.guid[2],graph.guid[3],graph.mirrored,
                boundary.binding.has_value(),boundary.binding_stable,row.binding_unchanged,row.context,
                binding.node,binding.child,binding.child_type,binding.pipeline,binding.mirrored,binding.evaluation_mirrored,
                boundary.local_view,boundary.owner_current,boundary.owner.base,boundary.owner.entity,boundary.owner.core,
                boundary.owner.context,boundary.owner.rig,physical.valid,physical.owner.entity,physical.owner.base,physical.owner.core,
                physical.owner.context,physical.owner.rig,physical.owner_generation,
                physical.physics_step,physical.sampled_at,physical.state,physical.airborne,row.physics_continuous);
        };
        emit("entry",row.before);emit("exit",row.after);
    }
    if(ended)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE ONBOARD END: epoch={} rows={} unpaired={} unattributed_callbacks={} consumer_authority=false physical_completion=unverified.",
        epoch,onboard_total,onboard_unpaired,onboard_unattributed);
    if(ended)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE LAUNCH END: epoch={} rows={} unpaired={} foreign_views={} current_binding={} inherited_enum=unavailable physical_completion=unverified.",
        epoch,launch_total,launch_unpaired,launch_foreign,launch_bound);
    if(ended)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE PRODUCER END: epoch={} rows={} dropped={} actor_rows={} actor_rejected={} actor_unpaired={} actor_foreign_view={} factory_rows={} factory_rejected={} factory_unpaired={} blendspace_rows={} blendspace_rejected={} blendspace_unpaired={} all_native_producers_covered=false physical_completion=unverified.",
        epoch,total,dropped,actor_total,actor_rejected,actor_unpaired,foreign_view,factory_total,factory_rejected,factory_unpaired,
        blendspace_total,blendspace_rejected,blendspace_unpaired);
}
#endif
}
native_animation_jobs::Client animation_client() noexcept {
    return {[]() noexcept {
        return native_port.watching.load(std::memory_order_acquire) || native_port.owned.load(std::memory_order_acquire);
    },[](const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission) noexcept {
        native_port.visit(job,submission);
    },[](const native_animation_jobs::Graph& value) noexcept {native_port.visit_graph(value);}};
}
void tick(std::uintptr_t base,bool gameplay) noexcept {
#if defined(DINGOSDK_DEV_TOOLS)
    drain_producers();
    stance_pose_probe::tick();
#endif
    // Hook startup may synchronize game threads. Hold no transaction or
    // physics-publication lock while starting the shared contact service.
    const bool retaining=native_port.owned.load(std::memory_order_acquire);
    const bool contacts_ready=(gameplay || retaining) && base && native_contacts::start(base);
    const bool animation_ready=base && (gameplay || native_port.owned.load(std::memory_order_acquire)) &&
        stance_jobs::start(base,stance_jobs::Owner::production);
    native_port.ready.store(animation_ready,std::memory_order_release);
    native_port.watching.store(gameplay && animation_ready,std::memory_order_release);
    std::lock_guard lock(mutex);
    permitted=gameplay && base && (!image || image==base);
    {
        std::lock_guard physics_lock(physics_mutex);
        physical_permitted=permitted || retaining;
        if(!image && base) {
            image=base;
            drive_reader.bind([](auto at,auto& value){return memory::peek(at,value);},base);
        }
        NoBailSkater owner{};
        const bool owned=physical_permitted && no_bail_skater(owner) && owner.base==base;
        if(!owned || (contact_subscription && owner!=contact_owner)) {
            release_contacts();clear_physics();
        }
        if(owned && !contact_subscription && contacts_ready) {
            contact_subscription=native_contacts::acquire();
            if(contact_subscription)contact_owner=owner;
        }
        if(!physical_permitted)clear_physics();
        native_port.support_ready.store(contacts_ready && drive_reader.available(base),std::memory_order_release);
    }
    native_port.poll_worker();
    if(!permitted)
        transaction.restore(gameplay?StanceStop::owner_changed:StanceStop::off,GetTickCount64(),native_port);
    if(transaction.phase()==StanceTransactionPhase::cleanup)transaction.update({},GetTickCount64(),native_port);
}
void observe_physics(const NoBailSkater& skater,const InputNativeContext& native,bool readable,float seconds,const MotionCleanupProof& proof) noexcept {
    std::lock_guard lock(physics_mutex);
    const auto cleanup=InputNativeContext::from_frame(proof.observed);
    const NativeInputOwner input_owner{skater.base,skater.entity,skater.core,skater.context,skater.rig};
    const bool paired=proof.inspected && proof.observed.valid && proof.observed.owner==input_owner &&
        native.required && native.fresh(native.sampled_at) && cleanup.sampled_at==native.sampled_at &&
        cleanup.flip.state==native.flip.state && cleanup.flip.mode==native.flip.mode &&
        cleanup.flip.stance==native.flip.stance && cleanup.flip.valid==native.flip.valid &&
        cleanup.flip.object==native.flip.object && cleanup.flip.id==native.flip.id &&
        cleanup.airborne==native.airborne && cleanup.rail_family==native.rail_family;
    const auto generation=paired?cleanup.generations.owner:native.generations.owner;
    if(contact_subscription && (skater!=contact_owner ||
       (contact_owner_generation && generation && generation!=contact_owner_generation)))release_contacts();
    if(!physical_permitted || !readable || skater.base!=image) {
        clear_physics();return;
    }
    cleanup_proof=paired?proof:MotionCleanupProof{};paired_input=paired?native:InputNativeContext{};
    if(!paired)cleanup_source.clear();
    // Pointer equality alone cannot carry a contact subscription across an
    // original-input owner epoch. Reacquisition starts with an empty snapshot.
    if(contact_subscription && !contact_owner_generation)contact_owner_generation=generation;
    auto pose=read_native_riding_pose([](auto at,auto& value){return memory::peek(at,value);},
                                          skater.base,skater.core,skater.rig);
    if(pose) {
        const auto current=[&] {
            namespace r=game::build::v20260929::rigid_bodies;
            std::uintptr_t context{},rig{};
            return memory::peek(skater.core+r::core_context,context) && context==skater.context &&
                memory::peek(skater.core+r::core_rig,rig) && rig==skater.rig;
        };
        pose->drives=drive_reader.observe([](auto at,auto& value){return memory::peek(at,value);},
                                         current,skater.base,skater.core);
        // Action state shares the original pose clock; input polling cannot
        // replace it or renew an unavailable observation.
        pose->actions=read_native_riding_actions([](auto at,auto& value){return memory::peek(at,value);},
            current,skater.base,skater.core);
        // Steering is observed once here with the original physics cache.
        // Input/animation consumers only copy it; it grants no interpretation.
        pose->steering=read_native_riding_steering([](auto at,auto& value){return memory::peek(at,value);},
            current,skater.base,skater.core,skater.context);
        pose->push_frame=read_native_push_frame([](auto at,auto& value){return memory::peek(at,value);},
            current,skater.base,skater.core,skater.context);
        pose->animation_root_frame=read_native_animation_root_frame([](auto at,auto& value){return memory::peek(at,value);},
            current,skater.base,skater.core,skater.rig);
        pose->foot_targets=read_native_riding_targets([](auto at,auto& value){return memory::peek(at,value);},
            current,skater.base,skater.core,skater.context);
    }
    const auto publication=read_native_riding_publication([](auto at,auto& value){return memory::peek(at,value);},
                                                         skater.core,skater.context);
    // Use only this callback's authenticated physical board frame. Input
    // polling never selects another contact or fills a missing pose.
    const std::optional<native_contacts::Vec> support_up=pose?
        std::optional{native_contacts::Vec{pose->board_reference[4],pose->board_reference[5],pose->board_reference[6]}}:
        std::nullopt;
    const auto contact=contact_subscription && contact_owner==skater?
        observe_stance_board_contact(native_contacts::riding_support(contact_subscription,skater,native.sampled_at),
                                     skater,native,seconds,GetCurrentThreadId(),support_up):std::nullopt;
    NoBailSkater after{};
    if(!no_bail_skater(after) || after!=skater){clear_physics();release_contacts();return;}
    physical_source.publish(input_owner,native,pose,publication,contact);
    if(paired) {
        const auto cleanup_contact=contact_subscription && contact_owner==skater?
            observe_stance_board_contact(native_contacts::riding_support(contact_subscription,skater,cleanup.sampled_at),
                                         skater,cleanup,seconds,GetCurrentThreadId(),support_up):std::nullopt;
        cleanup_source.publish(input_owner,cleanup,pose,publication,cleanup_contact);
    }
}
bool available() noexcept {
    std::lock_guard lock(mutex);
    return permitted && native_port.operations().complete() && transaction.phase()!=StanceTransactionPhase::faulted;
}
bool request(const NoBailSkater& skater,const InputRequest& request,const InputNativeContext& native,std::uint64_t now) noexcept {
    std::lock_guard lock(mutex);
    if(request.action!=InputAction::switch_stance || request.input_sequence!=request.trigger.press.sequence)return false;
    return transaction.request(request.trigger,native_port.frame(skater,native,now),now,native_port);
}
StanceControl controls(const NoBailSkater& skater,const InputNativeContext& native,std::uint64_t now,std::uint64_t tick) noexcept {
    std::lock_guard lock(mutex);(void)tick;
    transaction.update(native_port.frame(skater,native,now),now,native_port);
    return transaction.owns_input()?StanceControl{true,0,transaction.plan().serial,5}:StanceControl{};
}
void delivered(const NoBailSkater& skater,const InputNativeContext& native,StanceControl control,
               std::uint16_t final_buttons,std::uint64_t now,std::uint64_t tick) noexcept {
    std::lock_guard lock(mutex);(void)tick;
    transaction.update(native_port.frame(skater,native,now),now,native_port);
    if(transaction.owns_input() && (!control.owned || control.serial!=transaction.plan().serial ||
       control.phase!=5 || control.buttons || final_buttons))transaction.cancel(StanceStop::publication_mismatch,now,native_port);
}
void cancel() noexcept {
    // Mode/controller withdrawal also restores a pose retained after RT ended.
    // The OFF-only physical probe is closed separately by its explicit reset.
    std::lock_guard lock(mutex);
    permitted=false;native_port.watching.store(false,std::memory_order_release);
    transaction.restore(StanceStop::off,GetTickCount64(),native_port);
    if(!native_port.owned.load(std::memory_order_acquire)) {
        std::lock_guard physics_lock(physics_mutex);
        physical_permitted=false;clear_physics();release_contacts();
    }
}
void cancel_pending() noexcept {
    // A competing native push/trick withdraws RT, not the completed stance.
    // Keep the original owner clock and independent contact observation alive.
    std::lock_guard lock(mutex);
    transaction.cancel(StanceStop::manual_or_action,GetTickCount64(),native_port);
}
#if defined(DINGOSDK_DEV_TOOLS)

LaunchProbeTicket before_launch_evaluate(std::uintptr_t ptm,std::uintptr_t context,float delta) noexcept {
    if(!producer.until.load(std::memory_order_acquire))return {};
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return {};}
    const auto now=GetTickCount64();
    if(!producer.pending || now>=producer.until.load(std::memory_order_acquire))return {};
    LaunchProbeTicket ticket;ticket.epoch=producer.epoch;ticket.serial=++producer.launch_serial;
    ticket.before_ms=now;ticket.delta=delta;ticket.scope.ptm=ptm;ticket.scope.context=context;
    ++producer.launch_started;
    namespace a=game::build::v20260929::launch_selection;
    if(!memory::peek(context+a::evaluation_view,ticket.scope.view)) {
        ticket.status=LaunchProbeStatus::ptm_unavailable;return ticket;
    }
    ticket.parent_scope=launch_parent_scope();
    const auto physics=launch_physics_sample(now);
    if(physics)ticket.physics_before=*physics;
    ticket.parent_before=launch_parent_sample(ticket,false);
    if(ticket.scope.view!=producer.model+a::model_view) {
        ticket.status=LaunchProbeStatus::foreign_view;++producer.launch_foreign;return ticket;
    }
    if(!physics){ticket.status=LaunchProbeStatus::owner_unavailable;return ticket;}
    ticket.before=read_native_launch_ptm([](auto at,auto& value){return memory::peek(at,value);},
        [&]{return launch_current(*physics,ticket.epoch,ticket.scope);},producer.owner.base,ticket.scope,a::launch_asset_guid);
    ticket.status=ticket.before?LaunchProbeStatus::ready:LaunchProbeStatus::ptm_unavailable;
    ticket.current_before=launch_current_flip(*physics,ticket.epoch,ticket.scope);
    return ticket;
}
LaunchCommitTicket before_launch_commit(std::uintptr_t path,std::uintptr_t result,bool contaminated) noexcept {
    auto* parent=LaunchProbeScope::current();
    if(!parent || !parent->epoch)return {};
    const PreserveLastError error;
    if(contaminated)LaunchProbeScope::contaminate();
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){parent->selection_changed=true;producer.dropped.fetch_add(1,std::memory_order_relaxed);return {};}
    if(!producer.pending || producer.epoch!=parent->epoch)return {};
    namespace a=game::build::v20260929::launch_selection;
    if(parent->status!=LaunchProbeStatus::ready || path!=parent->scope.ptm+a::motion_path) {
        ++parent->unmatched_commits;return {};
    }
    ++parent->commits;
    LaunchCommitTicket ticket{parent,parent->epoch,parent->serial,path,result};
    ticket.before=read_native_launch_selection([](auto at,auto& value){return memory::peek(at,value);},
        [&]{return LaunchProbeScope::current()==parent && launch_current(parent->physics_before,parent->epoch,parent->scope);},
        producer.owner.base,parent->scope,path,result,a::launch_asset_guid,a::ground_database_guid);
    if(!ticket.before || !parent->before ||
       !launch_ptm_identity(ticket.before->ptm,*parent->before))parent->selection_changed=true;
    return ticket;
}
void after_launch_commit(const LaunchCommitTicket& ticket,bool committed) noexcept {
    auto* parent=LaunchProbeScope::current();
    if(!parent || parent!=ticket.parent || !ticket.epoch || parent->epoch!=ticket.epoch ||
       parent->serial!=ticket.serial)return;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){parent->selection_changed=true;producer.dropped.fetch_add(1,std::memory_order_relaxed);return;}
    if(!producer.pending || producer.epoch!=ticket.epoch)return;
    namespace a=game::build::v20260929::launch_selection;
    const auto after=read_native_launch_selection([](auto at,auto& value){return memory::peek(at,value);},
        [&]{return LaunchProbeScope::current()==parent && launch_current(parent->physics_before,parent->epoch,parent->scope);},
        producer.owner.base,parent->scope,ticket.path,ticket.result,a::launch_asset_guid,a::ground_database_guid);
    if(committed)++parent->committed;
    if(!committed || !ticket.before || !after || ticket.before->key!=after->key ||
       !launch_selection_identity(*ticket.before,*after)) {parent->selection_changed=true;return;}
    if(!parent->before || !launch_ptm_identity(after->ptm,*parent->before) ||
       (parent->selection && !launch_selection_identity(*parent->selection,*after)))parent->selection_changed=true;
    parent->selection=*after;
}
void after_launch_evaluate(LaunchProbeTicket& ticket,std::uintptr_t context) noexcept {
    if(!ticket.epoch || LaunchProbeScope::current()!=&ticket)return;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return;}
    if(!producer.pending || ticket.epoch!=producer.epoch)return;
    ticket.after_ms=GetTickCount64();
    if(ticket.after_ms<ticket.before_ms || ticket.after_ms>=producer.until.load(std::memory_order_acquire))
        ticket.status=LaunchProbeStatus::expired;
    else if(ticket.status==LaunchProbeStatus::ready) {
        const auto physics=launch_physics_sample(ticket.after_ms);
        if(!physics || !launch_physics_continuity(ticket.physics_before,*physics))
            ticket.status=LaunchProbeStatus::owner_changed;
        else {
            ticket.physics_after=*physics;
            namespace a=game::build::v20260929::launch_selection;
            if(context==ticket.scope.context)
                ticket.after=read_native_launch_ptm([](auto at,auto& value){return memory::peek(at,value);},
                    [&]{return LaunchProbeScope::current()==&ticket && launch_current(*physics,ticket.epoch,ticket.scope);},
                    producer.owner.base,ticket.scope,a::launch_asset_guid);
            if(!ticket.after)ticket.status=LaunchProbeStatus::ptm_unavailable;
            ticket.current_after=launch_current_flip(*physics,ticket.epoch,ticket.scope);
            if(ticket.status==LaunchProbeStatus::ready && (!ticket.commits || !ticket.selection))
                ticket.status=LaunchProbeStatus::selection_unavailable;
        }
    }
    ticket.parent_after=launch_parent_sample(ticket,true);
    ticket.parent_interval_stable=ticket.parent_before.stable && ticket.parent_after.stable &&
        ticket.parent_before==ticket.parent_after;
    classify_launch_observation(ticket);
    ++producer.launch_paired;
    if(producer.launch_count<producer.launches.size())producer.launches[producer.launch_count++]=ticket;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
}

void observed_actor_initialized(std::uintptr_t actor,float start_tick,
                                std::uintptr_t view,std::uintptr_t parameters) noexcept {
    if(!producer.until.load(std::memory_order_acquire))return;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return;}
    const auto now=GetTickCount64();
    if(!producer.pending || now>=producer.until.load(std::memory_order_acquire))return;
    const auto sample=actor_sample(actor,view);if(!sample)return;
    if(!std::isfinite(start_tick)){++producer.actor_rejected;return;}
    ActorRow row{*sample,now,now,parameters,sample->tick,0,start_tick,true};
    row.initialization=read_native_actor_parameters([](auto at,auto& v){return memory::peek(at,v);},
        producer.owner.base,parameters);
    namespace layout=game::build::v20260929::native_actor;
    std::uint8_t mirrored{};
    if(memory::peek(actor+layout::actor_mirrored,mirrored) && mirrored<=1)row.actor_mirrored=mirrored;
    row.content_flags_known=memory::peek(sample->asset+layout::asset_content_flags,row.content_flags);
    append_actor(row);
}
ActorProbeTicket before_actor_evaluate(std::uintptr_t actor,std::uintptr_t context,float delta) noexcept {
    if(!producer.until.load(std::memory_order_acquire))return {};
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return {};}
    const auto now=GetTickCount64();
    if(!producer.pending || now>=producer.until.load(std::memory_order_acquire))return {};
    std::uintptr_t view{};
    if(!memory::peek(context+game::build::v20260929::arcade_held_flip::evaluation_view,view))return {};
    const auto sample=actor_sample(actor,view);if(!sample)return {};
    if(!std::isfinite(delta)){++producer.actor_rejected;return {};}
    ++producer.actor_started;
    return {*sample,producer.epoch,now,delta};
}
void after_actor_evaluate(const ActorProbeTicket& ticket,std::uintptr_t context) noexcept {
    if(!ticket.epoch || !producer.until.load(std::memory_order_acquire))return;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return;}
    const auto now=GetTickCount64();
    if(!producer.pending || ticket.epoch!=producer.epoch)return;
    if(now<ticket.ms || now>=producer.until.load(std::memory_order_acquire)) {
        ++producer.actor_rejected;return;
    }
    std::uintptr_t view{};
    if(!memory::peek(context+game::build::v20260929::arcade_held_flip::evaluation_view,view)) {
        ++producer.actor_rejected;return;
    }
    const auto sample=actor_sample(ticket.before.actor,view);if(!sample)return;
    if(sample->asset!=ticket.before.asset || sample->guid_words!=ticket.before.guid_words ||
       sample->duration!=ticket.before.duration){++producer.actor_rejected;return;}
    ++producer.actor_paired;
    append_actor({*sample,now,ticket.ms,0,ticket.before.tick,ticket.delta,0,false});
}
bool capture_producers(unsigned milliseconds) noexcept {
    std::lock_guard lock(producer.mutex);
    if(!milliseconds) {
        if(!producer.pending)return false;
        producer.until.store(0,std::memory_order_release);return true;
    }
    if(milliseconds>5000 || producer.pending)return false;
    NoBailSkater skater{};std::uintptr_t model{},provider{};
    if(!no_bail_skater(skater) || !supported_build::running_image_matches(skater.base) ||
       !memory::peek(skater.core+animation::model,model) || model<0x10000 || (model&7) ||
       !memory::peek(skater.core+animation::provider,provider) || provider<0x10000 || (provider&7))return false;
    std::array<std::uintptr_t,producer_names.size()> descriptors{};
    for(const auto offset:{animation::input,animation::output}) {
        std::uintptr_t graph{};
        if(!memory::peek(provider+offset,graph))continue;
        graph&=~std::uintptr_t{4};
        if(graph<0x10000 || (graph&7))continue;
        for(std::uintptr_t slot=0;slot<animation::graph_bytes;slot+=sizeof(std::uintptr_t)) {
            std::uintptr_t descriptor{},type{},secondary{};char name[96]{};
            if(!memory::peek(graph+slot,descriptor))break;
            descriptor&=~std::uintptr_t{4};
            if(descriptor<0x10000 || (descriptor&7) ||
               !memory::peek(descriptor+animation::type,type) || type!=skater.base+animation::bool_type ||
               !memory::peek(descriptor+animation::secondary_type,secondary) || secondary!=skater.base+animation::bool_secondary ||
               memory::peek_cstring(descriptor+animation::bool_name,name,sizeof(name))<0)continue;
            for(std::size_t i=0;i<producer_names.size();++i)
                if(!descriptors[i] && producer_names[i]==name)descriptors[i]=descriptor;
        }
    }
    // Mirroring is the positive-control producer. Missing other properties
    // are recorded by the mask, never inferred false or force-initialized.
    if(!descriptors[0])return false;
    if(!producer.attached) {
        auto bytes=animation::bool_setter_prefix;
        if(!memory::peek(skater.base+animation::bool_setter,bytes) || bytes!=animation::bool_setter_prefix)return false;
        auto* target=reinterpret_cast<void*>(skater.base+animation::bool_setter);void* original{};
        if(hook_prepare(target,reinterpret_cast<void*>(&observe_bool_setter),&original)!=HookOk)return false;
        original_bool_setter=reinterpret_cast<BoolSetter>(original);
        HookBatch batch;
        if(hook_enable(target)!=HookOk)return false;
        producer.attached=true;
    }
    if(!producer.factory_attached) {
        namespace layout=game::build::v20260929::native_actor;
        auto bytes=layout::factory_prefix;
        if(!memory::peek(skater.base+layout::factory,bytes) || bytes!=layout::factory_prefix)return false;
        auto* target=reinterpret_cast<void*>(skater.base+layout::factory);void* original{};
        if(hook_prepare(target,reinterpret_cast<void*>(&observe_actor_factory),&original)!=HookOk)return false;
        original_actor_factory=reinterpret_cast<ActorFactory>(original);
        HookBatch batch;
        if(hook_enable(target)!=HookOk)return false;
        producer.factory_attached=true;
    }
    if(!producer.blendspace_attached) {
        namespace layout=game::build::v20260929::native_actor;
        auto bytes=layout::blendspace_evaluate_prefix;
        if(!memory::peek(skater.base+layout::blendspace_evaluate,bytes) || bytes!=layout::blendspace_evaluate_prefix)return false;
        auto* target=reinterpret_cast<void*>(skater.base+layout::blendspace_evaluate);void* original{};
        if(hook_prepare(target,reinterpret_cast<void*>(&observe_blendspace_evaluate),&original)!=HookOk)return false;
        original_blendspace_evaluate=reinterpret_cast<BlendspaceEvaluate>(original);
        HookBatch batch;
        if(hook_enable(target)!=HookOk)return false;
        producer.blendspace_attached=true;
    }
    if(!producer.stateflow_attached) {
        if(!native_animation_jobs::observe_graphs(skater.base,&observe_stateflow_evaluate))return false;
        producer.stateflow_attached=true;
    }
    if(!producer.bool_tag_attached) {
        namespace a=game::build::v20260929::native_actor;
        auto bytes=a::bool_tag_evaluate_prefix;
        if(!memory::peek(skater.base+a::bool_tag_evaluate,bytes) || bytes!=a::bool_tag_evaluate_prefix)return false;
        auto* target=reinterpret_cast<void*>(skater.base+a::bool_tag_evaluate);void* original{};
        if(hook_prepare(target,reinterpret_cast<void*>(&observe_bool_tag_evaluate),&original)!=HookOk)return false;
        original_bool_tag_evaluate=reinterpret_cast<BoolTagEvaluate>(original);
        HookBatch batch;if(hook_enable(target)!=HookOk)return false;producer.bool_tag_attached=true;
    }
    producer.owner=skater;producer.model=model;producer.descriptors=descriptors;
    prepare_launch_binding(skater);
    producer.onboard_count=producer.onboard_drained=0;
    producer.onboard_started=producer.onboard_paired=producer.onboard_unattributed=0;
    producer.launch_count=producer.launches_drained=0;
    producer.launch_started=producer.launch_paired=producer.launch_foreign=0;
    producer.count=producer.drained=0;producer.commit_route_attempts=0;
    producer.actor_count=producer.actors_drained=0;producer.actor_rejected=0;
    producer.actor_started=producer.actor_paired=producer.actor_foreign_view=0;
    producer.factory_count=producer.factories_drained=0;
    producer.factory_started=producer.factory_paired=producer.factory_rejected=0;
    producer.blendspace_count=producer.blendspaces_drained=0;
    producer.blendspace_started=producer.blendspace_paired=producer.blendspace_rejected=0;
    producer.dropped.store(0,std::memory_order_relaxed);
    producer.pending=true;++producer.epoch;
    unsigned mask{};for(unsigned i=0;i<descriptors.size();++i)if(descriptors[i])mask|=1u<<i;
    const auto now=GetTickCount64();
    logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE PRODUCER BEGIN: epoch={} ms={} duration={} property_mask={} observational=true physical_completion=unverified.",
        producer.epoch,now,milliseconds,mask);
    producer.until.store(now+milliseconds,std::memory_order_release);
    return true;
}
#endif
}
