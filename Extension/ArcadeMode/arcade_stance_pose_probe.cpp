#include "arcade_stance_pose_probe.h"
#if defined(DINGOSDK_DEV_TOOLS)
#include "arcade_mode.h"
#include "arcade_stance_contacts.h"
#include "arcade_stance_actuator.h"
#include "arcade_stance_jobs.h"
#include "Engine/Game/Skater/native_riding_publication.h"
#include "Engine/Game/Build/20260929/arcade_native_probe.h"
#include "Extension/Skater/native_animation_jobs.h"
#include "Extension/Skater/native_pose_mirror_session.h"
#include "Extension/Skater/skater_physics.h"
#include "Engine/Game/Skater/native_riding_pose.h"
#include "Engine/Game/Skater/native_pose_trajectory_observation.h"
#include "Engine/Game/Skater/native_pose_root_rotation.h"
#include "Engine/Game/Build/20260929/arcade_stance.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Core/Log/logging.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <vector>

namespace dingosdk::arcade_mode::stance_pose_probe {
namespace {
namespace c=game::build::v20260929::arcade_stance;
constexpr auto& clip_name=stance_clip_name;
constexpr auto& clip_guid=stance_clip_guid;
struct Physical {
    std::array<float,3> left{},right{},velocity{},axis{},center{},hips_axis_z{},up{};
    std::optional<NativeRidingPose::Transform> motion_target;
    std::optional<NativeRidingTargets> foot_targets;
    std::optional<NativeRidingDrives> drives;
    std::optional<NativeRidingPublication> publication;
    std::optional<NativeRidingActions> actions;
    std::optional<NativePushFrame> push_frame;
    NativePushFrameStatus push_frame_status{NativePushFrameStatus::not_sampled};
    std::optional<NativeAnimationRootFrame> animation_root_frame;
    std::array<std::uint32_t,3> request_words{};
    std::uint32_t mode{};
    bool input_known{};
    std::optional<StanceBoardContactObservation> board_contact;
    std::uint64_t contact_reader{};
    NoBailSkater owner{};
    std::uint64_t at{},sequence{};
    std::uint32_t state{};
    bool known{};
};
std::atomic<std::uint64_t> contact_reader{};
void release_contact_reader() noexcept {
    native_contacts::release(contact_reader.exchange(0,std::memory_order_acq_rel));
}
struct Observation {std::mutex mutex;Physical latest{};std::uint64_t sequence{};NativeRidingDriveReader drives;};
Observation& observation(){static auto* value=new Observation;return *value;}
Physical snapshot() noexcept {
    auto& source=observation();std::lock_guard lock(source.mutex);return source.latest;
}
Physical physical(const NoBailSkater& owner) noexcept {
    Physical result;
    const auto pose=read_native_riding_pose([](auto at,auto& value){return memory::peek(at,value);},
                                          owner.base,owner.core,owner.rig);
    if(!pose)return result;
    result.known=true;result.velocity=pose->travel_velocity;result.motion_target=pose->world_motion_target;
    if(contact_reader.load(std::memory_order_acquire)) {
        auto& source=observation();std::lock_guard lock(source.mutex);
        const auto read=[](auto at,auto& out){return memory::peek(at,out);};
        if(source.drives.bind(read,owner.base))
            result.drives=source.drives.observe(read,[&]{NoBailSkater after{};return no_bail_skater(after) && after==owner;},
                                                owner.base,owner.core);
        result.publication=read_native_riding_publication(read,owner.core,owner.context);
        result.actions=read_native_riding_actions(read,[&]{NoBailSkater after{};return no_bail_skater(after) && after==owner;},
            owner.base,owner.core);
        result.push_frame=read_native_push_frame(read,[&]{NoBailSkater after{};return no_bail_skater(after) && after==owner;},
            owner.base,owner.core,owner.context,&result.push_frame_status);
        namespace input=game::build::v20260929::arcade_native_probe;
        result.input_known=memory::peek(owner.context+input::request_words,result.request_words) &&
            memory::peek(owner.rig+input::crouch_mode,result.mode);
    }
    result.animation_root_frame=read_native_animation_root_frame([](auto at,auto& value){return memory::peek(at,value);},
        [&]{NoBailSkater after{};return no_bail_skater(after) && after==owner;},owner.base,owner.core,owner.rig);
    result.foot_targets=read_native_riding_targets([](auto at,auto& value){return memory::peek(at,value);},
        [&]{NoBailSkater after{};return no_bail_skater(after) && after==owner;},
        owner.base,owner.core,owner.context);
    for(unsigned i=0;i<3;++i) {
        result.left[i]=pose->left_foot[12+i];result.right[i]=pose->right_foot[12+i];
        result.axis[i]=pose->board_reference[8+i];result.center[i]=pose->board_reference[12+i];
        result.up[i]=pose->board_reference[4+i];
        // This is the physical bone basis, not authenticated anatomical facing.
        result.hips_axis_z[i]=pose->hips[8+i];
    }
    return result;
}
bool riding_geometry(const NoBailSkater& owner,const Physical& pose) noexcept {
    if(!pose.known || pose.owner!=owner || !pose.sequence || pose.state!=100)return false;
    float speed2{},along{};
    for(unsigned i=0;i<3;++i){speed2+=pose.velocity[i]*pose.velocity[i];along+=pose.velocity[i]*pose.axis[i];}
    return speed2>=.25f && speed2<=64.f && std::abs(along)>=.85f*std::sqrt(speed2);
}
bool riding(const NoBailSkater& owner,const Physical& pose,std::uint64_t now) noexcept {
    return riding_geometry(owner,pose) && now>=pose.at && now-pose.at<=100;
}
RidingFoot physical_lead(const Physical& pose) noexcept {
    if(!riding_geometry(pose.owner,pose))return RidingFoot::unknown;
    double speed2{},lead{};
    for(unsigned i=0;i<3;++i) {
        speed2+=static_cast<double>(pose.velocity[i])*pose.velocity[i];
        lead+=static_cast<double>(pose.left[i]-pose.right[i])*pose.velocity[i];
    }
    if(!std::isfinite(lead) || std::abs(lead)<.05*std::sqrt(speed2))return RidingFoot::unknown;
    return lead>0?RidingFoot::left:RidingFoot::right;
}
struct Reach {
    std::optional<NativeFloatObservation> left{},right{};
};
Reach reach(const native_animation_jobs::Job& job) noexcept {
    // IK config+ c0/c8 names these exact Float assets;1012fc0 reads them
    // from the owning model view. They control foot-to-deck reach, not contact.
    return {
        native_animation_jobs::read_occupied_float(job,"Animation/Dingo/Float.IK.Physics.FootToDeck.Left.Reach",
            {0x41b56c2b,0x38e0f8a4,0x2b6cb541,0xe038a4f8}),
        native_animation_jobs::read_occupied_float(job,"Animation/Dingo/Float.IK.Physics.FootToDeck.Right.Reach",
            {0xffdff150,0xbbb58a22,0x50f1dfff,0xb5bb228a})};
}
using BooleanProperty=StanceBooleanProperty;
constexpr auto& riding_properties=stance_properties;
using RidingProperties=StanceProperties;
RidingProperties riding_properties_at(const native_animation_jobs::Job& job) noexcept {
    RidingProperties result;
    for(std::size_t i=0;i<riding_properties.size();++i)
        result[i]=native_animation_jobs::read_occupied_bool(job,riding_properties[i].name,riding_properties[i].guid);
    return result;
}
struct Trajectory {
    std::optional<NativePoseSource> source;
    std::optional<NativePoseTrajectoryObservation> pose;
    std::optional<NativePoseRotationPair> root;
    NativePoseTrajectoryReadStage stage=NativePoseTrajectoryReadStage::source;
};
Trajectory trajectory(const native_animation_jobs::Job& job,const Physical& physical) noexcept {
    auto read=[](auto at,auto& out){return memory::peek(at,out);};
    Trajectory result;result.source=read_native_pose_source(read,job.owner.base,job.native.view);
    if(!result.source)return result;
    result.pose=read_native_pose_trajectory_observation(read,job.owner.base,*result.source,&result.stage);
    // Read the definition used by this exact animation job. Physics input
    // matrices and final render bones use separate frames and stay separate.
    if(physical.owner==job.owner && physical.animation_root_frame) {
        const auto current=[&] {
            const auto observed=read_native_pose_source(read,job.owner.base,job.native.view);
            return observed && native_pose_submission_detail::same_source(*result.source,*observed);
        };
        result.root=read_native_pose_rotation_pair(read,current,job.owner.base,*result.source,
            static_cast<std::uint32_t>(physical.animation_root_frame->root));
    }
    const auto after=read_native_pose_source(read,job.owner.base,job.native.view);
    if(!after || !native_pose_submission_detail::same_source(*result.source,*after)) {
        result.pose.reset();result.root.reset();result.stage=NativePoseTrajectoryReadStage::changed;
    }
    return result;
}
// This is a measured endpoint gate for the bounded commitment experiment, not
// a native support verdict. It never changes a pose, heading or velocity.
bool opposite_endpoint(const Physical& source,const Physical& current) noexcept {
    if(!riding_geometry(source.owner,source) || !riding_geometry(source.owner,current))return false;
    const auto dot=[](const auto& a,const auto& b){double out{};for(unsigned i=0;i<3;++i)out+=static_cast<double>(a[i])*b[i];return out;};
    const auto aligned=[&](const auto& a,const auto& b){const auto product=dot(a,a)*dot(b,b);return product>0 && dot(a,b)>.99*std::sqrt(product);};
    if(!aligned(source.axis,current.axis) || !aligned(source.up,current.up) ||
       !aligned(source.velocity,current.velocity))return false;
    const auto speed_ratio=dot(current.velocity,current.velocity)/dot(source.velocity,source.velocity);
    if(speed_ratio<.95*.95 || speed_ratio>1.05*1.05)return false;
    const auto lead=[&](const Physical& value){std::array<float,3> feet{};for(unsigned i=0;i<3;++i)feet[i]=value.left[i]-value.right[i];return dot(feet,value.velocity)/std::sqrt(dot(value.velocity,value.velocity));};
    const auto source_lead=lead(source),current_lead=lead(current);
    if(!std::isfinite(source_lead) || !std::isfinite(current_lead) ||
       std::abs(source_lead)<.05 || std::abs(current_lead)<.05 || source_lead*current_lead>=0)return false;
    const auto height=[&](const auto& foot,const Physical& pose){std::array<float,3> relative{};for(unsigned i=0;i<3;++i)relative[i]=foot[i]-pose.center[i];return dot(relative,pose.up)/std::sqrt(dot(pose.up,pose.up));};
    const auto left=height(source.left,source),right=height(source.right,source);
    const auto low=std::min(left,right)-.05,high=std::max(left,right)+.05;
    const auto current_left=height(current.left,current),current_right=height(current.right,current);
    return std::isfinite(current_left) && std::isfinite(current_right) &&
        current_left>=low && current_left<=high && current_right>=low && current_right<=high;
}
// During the bounded push interval, use the native signed push input rather
// than the animated rig target as evidence about travel. The target remains
// observed and must settle before return; neither observation proves a push.
bool push_frame(const Physical& source,const Physical& current) noexcept {
    const auto aligned=[](const auto& a,const auto& b) {
        double dot{},a2{},b2{};
        for(unsigned i=0;i<3;++i){dot+=static_cast<double>(a[i])*b[i];a2+=static_cast<double>(a[i])*a[i];b2+=static_cast<double>(b[i])*b[i];}
        return a2>0 && b2>0 && dot>.99*std::sqrt(a2*b2);
    };
    if(!riding_geometry(source.owner,current) || !aligned(source.axis,current.axis) ||
       !aligned(source.up,current.up) || !aligned(source.velocity,current.velocity) ||
       !source.motion_target || !current.motion_target)return false;
    return source.push_frame && source.push_frame->follows(source.velocity) &&
        current.push_frame && current.push_frame->follows(current.velocity);
}
bool push_return_ready(const Physical& source,const Physical& current) noexcept {
    if(!push_frame(source,current))return false;
    double dot{},before2{},after2{};
    for(unsigned i=8;i<11;++i) {
        const auto before=(*source.motion_target)[i],after=(*current.motion_target)[i];
        dot+=static_cast<double>(before)*after;
        before2+=static_cast<double>(before)*before;after2+=static_cast<double>(after)*after;
    }
    if(!(before2>0 && after2>0 && dot>.99*std::sqrt(before2*after2)))return false;
    auto admitted=source;admitted.velocity=current.velocity;
    return opposite_endpoint(admitted,current);
}
// Both values belong to the admitted local physics provider. An inherited
// property source is retained separately and must not be mistaken for a
// different model's observation.
bool action_frame(const Physical& source,const Physical& current,std::uintptr_t view) noexcept {
    if(!view || !source.actions || !current.actions || current.owner!=source.owner)return false;
    const auto& a=*source.actions;const auto& b=*current.actions;
    return a.view==view && b.view==view && a.provider==b.provider &&
        a.model==b.model && a.config==b.config;
}
// Compare spatial axes, never transform padding or world translation. The
// observed source may be the original convention or its measured half turn.
bool frame_alignment(const Physical& a,const Physical& b,bool allow_opposed=false) noexcept {
    if(!a.motion_target || !b.motion_target || !a.animation_root_frame || !b.animation_root_frame)return false;
    const auto aligned=[&](const auto& x,const auto& y,unsigned offset,bool opposite) {
        double dot{},xx{},yy{};
        for(unsigned i=offset;i<offset+3;++i) {
            if(!std::isfinite(x[i]) || !std::isfinite(y[i]))return false;
            dot+=static_cast<double>(x[i])*y[i];xx+=static_cast<double>(x[i])*x[i];yy+=static_cast<double>(y[i])*y[i];
        }
        return xx>0 && yy>0 && (opposite?std::abs(dot):dot)>.99*std::sqrt(xx*yy);
    };
    const auto& x=*a.animation_root_frame;const auto& y=*b.animation_root_frame;
    if(x.skeleton!=y.skeleton || x.records!=y.records || x.record!=y.record || x.view!=y.view ||
       x.matrices!=y.matrices || x.local_matrices!=y.local_matrices || x.parent_node!=y.parent_node ||
       x.root!=y.root || x.parent!=y.parent || x.count!=y.count || x.mapping_count!=y.mapping_count)return false;
    for(unsigned offset:{0u,4u,8u}) {
        const bool opposite=allow_opposed && offset!=4;
        if(!aligned(*a.motion_target,*b.motion_target,offset,opposite) ||
           !aligned(x.evaluated,y.evaluated,offset,opposite) ||
           !aligned(x.calibrated,y.calibrated,offset,opposite))return false;
    }
    return aligned(x.local_x,y.local_x,0,false) && aligned(x.local_y,y.local_y,0,false) &&
        aligned(x.local_z,y.local_z,0,false);
}
bool measured_board_support(const Physical& value) noexcept {
    return value.board_contact && value.board_contact->owner==value.owner &&
        value.board_contact->observed_step==value.sequence && value.board_contact->surface_count &&
        value.at>=value.board_contact->sampled_at && value.at-value.board_contact->sampled_at<=100;
}
bool observed_source_geometry(const Physical& initial,const Physical& current) noexcept {
    auto measured=initial;measured.velocity=current.velocity;
    return measured_board_support(initial) && measured_board_support(current) &&
        push_frame(initial,current) && opposite_endpoint(measured,current) &&
        frame_alignment(initial,current,true);
}
bool restored_geometry(const Physical& initial,const Physical& inverse,const Physical& current) noexcept {
    auto exchanged=initial;std::swap(exchanged.left,exchanged.right);exchanged.velocity=inverse.velocity;
    return measured_board_support(initial) && measured_board_support(current) &&
        opposite_endpoint(exchanged,current) && frame_alignment(initial,current);
}
struct PushReturnBoundary {
    bool seen{},ready{};
    std::uint64_t last_step{},last_at{},stable_at{},stable_step{};
    Physical stable_source{};
    std::optional<bool> stable_fakie;
    bool observe_actual(const Physical& source,const Physical& current,bool fakie) noexcept {
        const bool clock_valid=!last_step || (current.sequence>=last_step && current.at>=last_at &&
            (current.sequence!=last_step || current.at==last_at));
        const bool eligible=clock_valid && current.actions && !current.actions->classification_held() &&
            observed_source_geometry(source,current);
        if(clock_valid && current.actions)seen=seen || current.actions->generally_pushing.value;
        // Entry observations must invalidate an interval even if a later
        // submission returns a clear successor, or the entry repeats a step.
        if(!seen || !eligible || current.sequence<last_step ||
           (stable_step && (current.at<stable_source.at || fakie!=stable_fakie ||
                            !frame_alignment(stable_source,current)))) {
            ready=false;stable_at=stable_step=0;stable_fakie.reset();
        }
        const bool fresh=current.sequence>last_step;
        if(clock_valid && fresh){last_step=current.sequence;last_at=current.at;}
        if(!seen || !eligible || !fresh)return ready;
        if(!stable_step) {
            stable_source=current;stable_fakie=fakie;stable_at=current.at;stable_step=current.sequence;
        } else ready=current.sequence>stable_step && current.at>=stable_at && current.at-stable_at>=50;
        return ready;
    }
    bool observe(const Physical& source,const Physical& current) noexcept {
        if(current.sequence<=last_step)return ready;
        last_step=current.sequence;
        seen=seen || current.actions->generally_pushing.value;
        if(!seen || current.actions->classification_held() || !push_return_ready(source,current)) {
            ready=false;stable_at=stable_step=0;
        } else if(!stable_step) {
            stable_at=current.at;stable_step=current.sequence;
        } else ready=current.sequence>stable_step && current.at>=stable_at && current.at-stable_at>=50;
        return ready;
    }
};
bool captured_regular_source(const RidingProperties& properties,std::uintptr_t view) noexcept {
    constexpr std::array<bool,5> expected{false,true,true,false,false};
    if(!view)return false;
    for(std::size_t i=0;i<expected.size();++i)
        if(!properties[i] || properties[i]->view!=view || properties[i]->value!=expected[i])return false;
    return true;
}
struct Row {
    std::uint64_t at{},serial{},level{};
    float elapsed{},delta{},weight{};
    NativeClipPoseResult sample{};
    NativePoseLiveReflectionResult live_pose{};
    NativePoseSubmissionResult live_submission{};
    bool live_current{},live_retired{};
    bool live_attempted{},reverse{},observed_inverse_admitted{},observed_source_fakie{};
    bool physical_return_candidate{},post_withdraw{};
    std::uint64_t original_step{},original_at{},withdraw_step{},withdraw_at{},original_graph_job{},original_graph_step{},original_graph_at{};
    native_animation_jobs::MirrorPoseRoute live_route{};
    NativePoseLiveReflectionResult transition_source{};
    RidingStance profile_source{},profile_target{};
    std::uint64_t commit_serial{};
    float live_elapsed{};
    PushReturnBoundary push_return{};
    bool push_return_ready{};
    Physical before{},after{};
    Reach reach_before{},reach_after{};
    RidingProperties properties_before{},properties_after{};
    std::uintptr_t property_job_view{};
    Trajectory trajectory_before{},trajectory_after{};
    bool attempted{},restoring{},waiting_physics{},commit_requested{},physical_ready{},parent_requested{};
    std::uint64_t endpoint_returned_at{},endpoint_source_step{},stable_at{},stable_step{};
};
struct GraphRow {
    std::uint64_t at{},serial{},level{},returned_at{};
    NativeStateFlowObservation observed{};
    std::uintptr_t job_view{};
    float delta{};
    Physical physical{};
    std::optional<NativeStateFlowMirrorBinding> binding;
    NativeStateFlowMirrorReceipt graph_commit{};
    NativeBoolPairCommitReceipt property_commit{};
    bool local_view{},source_captured{},endpoint_ready{},attempted{};
};
struct Probe {
    std::mutex mutex;
    NoBailSkater owner{};
    std::atomic<std::uint64_t> until{};
    std::atomic<bool> publishing{};
    std::uint64_t started{},epoch{},level{},admitted_step{};
    float elapsed{},strength{};
    bool mirrored{},preserve_trajectory{},exclude_trajectory{},authored_channels_only{},convert_parent{},pending{},failed{},restore_only{},cancelled{},restoration_forwarded{};
    unsigned dropped{};
    StanceNativeActuator actuator;
    bool retain_live_pose{},round_trip{},reverse{},round_trip_complete{},push_window{};
    std::optional<StancePoseProfile> profile,original_profile;
    std::optional<StanceObservedInverseSource> observed_inverse;
    Physical original_source{};
    std::optional<NativeStateFlowMirrorBinding> original_binding;
    bool physical_return_candidate{};
    std::uint64_t withdraw_step{},withdraw_at{},return_stable_step{},return_stable_at{},return_last_step{},return_last_at{};
    std::uint64_t original_graph_job{},original_graph_step{},original_graph_at{};
    // Relative publication may lag the setter within its original step. The
    // first successor must show the target, and inverse admission always does.
    std::uint64_t commit_serial{},paired_commit_step{};
    float live_limit() const noexcept {return round_trip?30.f:12.f;}
    bool retain_live() const noexcept {return (push_window && !reverse) || live_elapsed<live_limit();}
    PushReturnBoundary push_return{};
    bool source_matches(const RidingProperties& properties,std::uintptr_t view) const noexcept {
        return profile?profile->view==view &&
            (observed_inverse?(profile->diagnostic_owned(properties,false) &&
                (elapsed>0 || properties[3]->value==observed_inverse->riding_fakie)):profile->matches(properties,false)):
            captured_regular_source(properties,view);
    }
    bool target_matches(const RidingProperties& properties,bool relative=false) const noexcept {
        if(profile)return push_window && committed?
            profile->diagnostic_owned(properties,true,relative):profile->matches(properties,true,relative);
        constexpr std::array<bool,5> expected{false,false,true,false,true};
        for(std::size_t i=0;i<(relative?5u:4u);++i)
            if(!properties[i] || properties[i]->view!=source_view || properties[i]->value!=expected[i])return false;
        return true;
    }
    float live_elapsed{};
    std::uintptr_t source_graph{};
    std::optional<NativeStateFlowMirrorBinding> source_binding;
    bool source_graph_mirrored{},graph_source_known{},graph_pending{};
    std::array<GraphRow,1024> graphs{};
    std::size_t graph_count{},graphs_drained{};
    Physical source{};
    std::uintptr_t source_view{};
    std::uint64_t endpoint_returned_at{},endpoint_source_step{},stable_at{},stable_step{};
    bool commit_requested{},committed{},commit_quarantined{};
    std::array<Row,1024> rows{};
    std::size_t count{},drained{};
};
Probe& probe(){static auto* value=new Probe;return *value;}
bool interested() noexcept {
    auto& p=probe();
    return p.until.load(std::memory_order_acquire)!=0 || p.publishing.load(std::memory_order_acquire);
}
constexpr auto& onboard_graph_guid=stance_graph_guid;
void visit_graph(const native_animation_jobs::Graph& graph) noexcept {
    auto& p=probe();std::lock_guard lock(p.mutex);
    const auto now=GetTickCount64(),until=p.until.load(std::memory_order_acquire);
    if(!until || now>until || !p.commit_requested || graph.observed.guid!=onboard_graph_guid)return;
    GraphRow row;row.at=now;row.serial=graph.job.serial;row.level=graph.job.level_epoch;
    row.observed=graph.observed;row.job_view=graph.job.native.view;row.delta=graph.delta;
    row.local_view=graph.observed.view==row.job_view;row.physical=snapshot();
    row.binding=native_animation_jobs::graph_mirroring(graph,onboard_graph_guid);
    const bool owned=!enabled() && std::isfinite(graph.delta) && graph.delta>0 && graph.delta<=2.5f && graph.job.owner==p.owner && (!p.level || p.level==graph.job.level_epoch) &&
        row.local_view && row.binding && riding(p.owner,row.physical,now);
    if(owned && p.round_trip && !p.profile && p.elapsed==0 && !p.restore_only) {
        p.profile=StancePoseProfile::capture(riding_properties_at(graph.job),row.job_view,physical_lead(row.physical),row.physical.animation_root_frame,
            StanceNativeActuator::read_root(graph.job,row.physical.animation_root_frame));
        if(p.profile && !p.profile->clip_parent_conversion())p.profile.reset();
        if(p.profile)p.mirrored=p.profile->clip_mirrored();
    }
    if(owned && !p.graph_source_known && p.elapsed==0 && !p.restore_only &&
       (!p.round_trip || p.profile) && (!p.round_trip || p.reverse ||
       row.binding->mirrored==row.binding->evaluation_mirrored) &&
       p.source_matches(riding_properties_at(graph.job),row.job_view)) {
        // Retain identity and the observed source value only. Never dereference
        // this controller outside a later independently authenticated callback.
        p.source_graph=row.observed.controller;p.source_graph_mirrored=row.binding->mirrored;
        p.source_binding=row.binding;p.graph_source_known=true;row.source_captured=true;
    }
    if(owned && p.graph_source_known && !p.committed) {
        auto expected=p.source_binding,observed=row.binding;
        if(expected)expected->context=0;
        if(observed)observed->context=0;
        if(!expected || expected!=observed) {
            p.failed=true;p.restore_only=true;p.graph_pending=false;
        }
        if(p.reverse && (!p.actuator.pose_owner.active() ||
           !p.actuator.pose_owner.renew(graph.job,row.physical.sequence,row.physical.at,now) ||
           !p.actuator.pose_owner.observe_graph(graph.job,*row.binding,now))) {
            p.failed=true;p.restore_only=true;p.graph_pending=false;
        }
    }
    if(p.graph_pending && row.local_view && graph.job.owner==p.owner &&
       (!row.binding || row.observed.controller!=p.source_graph ||
        row.binding->mirrored!=p.source_graph_mirrored)) {
        p.failed=true;p.restore_only=true;p.graph_pending=false;
    }
    row.endpoint_ready=owned && (!p.push_window ||
        (action_frame(p.source,row.physical,row.job_view) && !row.physical.actions->classification_held())) && !p.failed && p.graph_pending && !p.restore_only && !p.committed &&
        p.graph_source_known && row.observed.controller==p.source_graph &&
        row.binding->mirrored==p.source_graph_mirrored && row.job_view==p.source_view &&
        p.elapsed==24.f && row.physical.sequence>p.stable_step &&
        row.physical.at>=p.stable_at && row.physical.at-p.stable_at>=50 &&
        opposite_endpoint(p.source,row.physical) &&
        p.source_matches(riding_properties_at(graph.job),row.job_view);
    if(row.endpoint_ready) {
        p.publishing.store(true,std::memory_order_release);
        if(p.until.load(std::memory_order_acquire)==until && GetTickCount64()<=until) {
            row.attempted=true;
            if(p.profile) {
                const auto committed=p.observed_inverse?
                    p.actuator.commit_observed_inverse(graph,*row.binding,*p.observed_inverse,p.commit_serial):
                    p.actuator.commit(graph,*row.binding,*p.profile,p.commit_serial);
                row.graph_commit=committed.graph;row.property_commit=committed.properties;
                p.committed=committed.complete;
            } else {
                row.graph_commit=native_animation_jobs::commit_graph_mirroring(p.actuator.graph,graph,
                    *row.binding,p.commit_serial,!p.source_graph_mirrored);
                if(row.graph_commit.graph_and_node_updated && row.graph_commit.owner_current && !row.graph_commit.quarantined) {
                    // The graph may itself publish mirroring through child signals.
                    // Read that actual occupied source; retain BoardBackwards exactly.
                    const auto properties=riding_properties_at(graph.job);
                    const bool target_mirror=p.profile?p.profile->target_mirrored():false;
                    const bool retained_board=p.profile?p.profile->board_backwards:true;
                    if(properties[1] && properties[2] && properties[1]->view==row.job_view &&
                       properties[2]->view==row.job_view && properties[2]->value==retained_board) {
                        const auto publish=properties[1]->value!=target_mirror?native_animation_jobs::commit_bool_pair:
                            native_animation_jobs::retain_bool_pair;
                        row.property_commit=publish(p.actuator.properties,graph.job,
                            {riding_properties[1].name,riding_properties[2].name},
                            {{{riding_properties[1].guid,properties[1]->value,target_mirror},
                              {riding_properties[2].guid,retained_board,retained_board}}},p.commit_serial);
                    }
                    p.committed=row.property_commit.complete && row.property_commit.owner_current && !row.property_commit.quarantined;
                }
            }
            p.commit_quarantined=row.graph_commit.quarantined || row.property_commit.quarantined ||
                (row.graph_commit.attempted && !p.committed);
            row.returned_at=GetTickCount64();
            if(p.committed && p.retain_live_pose) {
                p.paired_commit_step=row.physical.sequence;
                p.actuator.pose_owner.withdraw();
                if(!p.actuator.pose_owner.adopt(graph.job,row.graph_commit,row.physical.sequence,row.physical.at,row.returned_at,
                    p.round_trip?NativePoseParentPolicy::inherit:NativePoseParentPolicy::convert))
                    p.failed=true;
            }
            p.failed=p.failed || !p.committed;p.restore_only=true;p.graph_pending=false;
        }
        p.publishing.store(false,std::memory_order_release);
    }
    if(p.retain_live_pose && p.actuator.pose_owner.active() && p.retain_live() && row.local_view) {
        const auto binding=row.graph_commit.graph_and_node_updated?
            std::optional{row.graph_commit.after}:row.binding;
        if(!binding || !p.actuator.pose_owner.renew(graph.job,row.physical.sequence,row.physical.at,now) ||
           !p.actuator.pose_owner.observe_graph(graph.job,*binding,now))p.failed=true;
    }
    if(p.push_window && p.reverse && p.committed) {
        auto expected=p.original_binding;
        auto observed=row.graph_commit.graph_and_node_updated?
            std::optional{row.graph_commit.after}:row.binding;
        if(expected)expected->context=0;
        if(observed)observed->context=0;
        p.original_graph_job=0;
        if(owned && expected && observed==expected) {
            p.original_graph_job=graph.job.serial;p.original_graph_step=row.physical.sequence;
            p.original_graph_at=row.physical.at;
        }
    }
    if(p.graph_count<p.graphs.size())p.graphs[p.graph_count++]=row;else ++p.dropped;
}
void visit(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission) noexcept {
    auto& p=probe();std::lock_guard lock(p.mutex);
    const auto now=GetTickCount64(),until=p.until.load(std::memory_order_acquire);
    if(!until || now>until)return;
    Row row;row.at=now;row.serial=job.serial;row.level=job.level_epoch;row.delta=job.native.delta;
    row.before=snapshot();row.elapsed=p.elapsed;row.reach_before=reach(job);row.trajectory_before=trajectory(job,row.before);
    row.property_job_view=job.native.view;row.properties_before=riding_properties_at(job);
    if(enabled() || job.owner!=p.owner || (p.level && p.level!=job.level_epoch) ||
       !riding_geometry(job.owner,row.before) || now<row.before.at ||
       !std::isfinite(job.native.delta) || job.native.delta<0 || job.native.delta>2.5f) {
        p.failed=true;p.restore_only=true;
    }
    // A console request can precede the next original physics callback. Forward
    // untouched until a fresh successor of its admitted step exists. This is
    // pre-execution admission, not a longer source lease or an animation retry.
    // Once a clip advances, stale physics still cancels immediately.
    if(!p.restore_only && p.elapsed==0 &&
       ((p.commit_requested && !p.graph_source_known) || row.before.sequence<=p.admitted_step || !riding(job.owner,row.before,now)))row.waiting_physics=true;
    else if(!p.restore_only && !riding(job.owner,row.before,now)) {p.failed=true;p.restore_only=true;}
    if(!p.level)p.level=job.level_epoch;
    // The profile transaction must first capture its explicit source in a
    // fresh owned graph callback. Its pre-execution wait cannot use the
    // legacy single-direction experiment's Regular-only fallback.
    if(p.commit_requested && !p.committed &&
       (((!p.round_trip || p.profile) && !p.source_matches(row.properties_before,job.native.view)) ||
        (p.source_view && p.source_view!=job.native.view))) {p.failed=true;p.restore_only=true;}
    if(p.push_window && !row.waiting_physics &&
       (!action_frame(p.source.known?p.source:row.before,row.before,job.native.view) ||
        (!p.committed && row.before.actions->classification_held()))) {
        p.failed=true;p.restore_only=true;
    }
    if(p.push_window && p.reverse && !p.committed && p.elapsed==0 && !p.restore_only &&
       (!observed_source_geometry(p.original_source,row.before) || !frame_alignment(p.source,row.before))) {
        p.failed=true;p.restore_only=true;
    }
    const auto next=p.elapsed+job.native.delta;
    bool finishing=p.commit_requested && p.committed && !p.restoration_forwarded;
    if(!p.restore_only && !row.waiting_physics && job.native.delta>0 && (p.commit_requested || next<24.f)) {
        if(p.commit_requested && !p.source.known) {
            p.source=row.before;p.source_view=job.native.view;
            if(p.push_window && !p.reverse) {
                p.original_source=p.source;p.original_profile=p.profile;p.original_binding=p.source_binding;
            }
            double speed2{},lead{};
            for(unsigned i=0;i<3;++i){speed2+=static_cast<double>(p.source.velocity[i])*p.source.velocity[i];
                lead+=static_cast<double>(p.source.left[i]-p.source.right[i])*p.source.velocity[i];}
            if(!std::isfinite(lead) || std::abs(lead)<.05*std::sqrt(speed2) ||
               (p.profile && physical_lead(p.source)!=p.profile->source.leading()) ||
               (!p.profile && lead<0)) {p.failed=true;p.restore_only=true;}
        }
        if(!p.restore_only) {
            row.weight=p.strength*std::clamp(p.commit_requested?next/4.f:std::min(next/4.f,(24.f-next)/6.f),0.f,1.f);
            row.attempted=true;
            NativeClipPoseRequest request{clip_guid,10.f+p.elapsed,row.weight,p.mirrored,6,p.preserve_trajectory,p.exclude_trajectory,p.authored_channels_only};
            // The captured original board-parent frame matches the mirrored
            // clip default. Applying the unmirrored half-turn again reversed
            // the motion target in S28. Keep that channel inherited for the
            // mirrored destination; the reflected entrance still converts its
            // own parent independently. Native source/endpoint guards remain.
            constexpr NativePropertyGuid parent_guid{0x40416a72,0xd2732219,0x726a4140,0x73d21922};
            row.parent_requested=p.convert_parent && !(p.round_trip && p.mirrored);
            if(row.parent_requested)request.parent_guid=parent_guid;
            const auto* clip_parent=row.parent_requested?"Animation/Dingo/BoardBackwards_Config":nullptr;
            if(p.commit_requested){request.end_tick=34.f;request.hold_sample=p.elapsed==24.f;}
            if(p.round_trip && p.profile) {
                const auto sampled=p.actuator.sample(job,submission,*p.profile,p.elapsed,p.reverse,now);
                row.sample=sampled.clip;row.transition_source=sampled.source;
                row.live_route=sampled.route;row.parent_requested=sampled.parent_requested;
                if(!sampled.current){p.failed=true;p.restore_only=true;}
            } else if(p.reverse) {
                const auto transition=p.actuator.pose_owner.transition(job,submission,now,
                    [&](auto& destination) {
                        return native_animation_jobs::sample_clip(p.actuator.sampler,job,destination,clip_name,request,
                            clip_parent);
                    },[&](auto& destination) {
                        return native_animation_jobs::sample_clip_from_reflected_original(p.actuator.sampler,p.actuator.reflection,job,
                            destination,clip_name,request,"Animation/Dingo/BoardBackwards_Config",parent_guid);
                    });
                row.sample=transition.sample.clip;row.transition_source=transition.sample.source;
                row.live_route=transition.route;
                if(!transition.current){p.failed=true;p.restore_only=true;}
            } else row.sample=native_animation_jobs::sample_clip(p.actuator.sampler,job,submission,clip_name,request,
                clip_parent);
            const bool phase=request.hold_sample?
                row.sample.held && !row.sample.advanced && row.sample.before==34.f && row.sample.after==34.f:
                row.sample.advanced && !row.sample.held && row.sample.before==request.start &&
                    (!p.commit_requested || (row.sample.after>row.sample.before && row.sample.after<=34.f));
            if(row.sample.submission.composed && row.sample.submission.source_current_after_return &&
               (!row.parent_requested || (row.sample.parent_prepared && row.sample.parent_converted)) &&
               row.sample.constructed && row.sample.tagless && phase && row.sample.retired) {
                p.elapsed=row.sample.after-10.f;
                if(p.commit_requested && p.elapsed==24.f && !p.endpoint_returned_at) {
                    p.endpoint_returned_at=GetTickCount64();p.endpoint_source_step=row.before.sequence;
                }
                // An endpoint animation job is not a physical observation. Wait
                // for later original steps, then preserve their actual timestamp
                // and step at the setter boundary. Duplicate jobs cannot settle.
                // The native submission can wait for original physics and
                // evaluate graph providers. Entry-time eligibility cannot
                // authorize a setter after either source has changed.
                const auto returned_properties=request.hold_sample?riding_properties_at(job):RidingProperties{};
                const auto returned_physical=snapshot();
                const auto commit_now=GetTickCount64();
                const bool returned_source=request.hold_sample && !enabled() &&
                    p.source_matches(returned_properties,job.native.view) &&
                    riding(job.owner,returned_physical,commit_now) &&
                    returned_physical.sequence>=row.before.sequence && returned_physical.at>=row.before.at;
                if(request.hold_sample && !returned_source){p.failed=true;p.restore_only=true;}
                row.physical_ready=returned_source && commit_now<=until &&
                    p.until.load(std::memory_order_acquire)==until && riding(job.owner,row.before,commit_now) &&
                    row.before.sequence>p.endpoint_source_step && row.before.at>p.endpoint_returned_at &&
                    opposite_endpoint(p.source,row.before) && opposite_endpoint(p.source,returned_physical);
                if(row.physical_ready) {
                    if(!p.stable_at){p.stable_at=row.before.at;p.stable_step=row.before.sequence;}
                    else if(row.before.sequence>p.stable_step && row.before.at>=p.stable_at && row.before.at-p.stable_at>=50) {
                        // Keep the measured endpoint held until the next
                        // independently owned original graph callback. The pose
                        // job cannot borrow a graph from a previous evaluation.
                        p.graph_pending=true;
                    }
                } else if(p.commit_requested){p.stable_at=p.stable_step=0;}
            } else {p.failed=true;p.restore_only=true;}
        }
    } else if(!p.restore_only && !row.waiting_physics && next>=24.f) {
        p.restore_only=true;finishing=true;
    }
    // These snapshots retain their original physics-step identity. Returning
    // from an animation job does not itself produce another physics observation.
    if(!row.attempted && p.retain_live_pose && p.committed && !p.failed && !p.cancelled &&
       p.retain_live()) {
        if(job.native.view==p.source_view && job.native.delta>0 &&
           riding(job.owner,row.before,now) &&
           (p.push_window && !p.reverse?push_frame(p.source,row.before):opposite_endpoint(p.source,row.before)) &&
           p.target_matches(row.properties_before,p.push_window && row.before.sequence>p.paired_commit_step) &&
           p.actuator.pose_owner.renew(job,row.before.sequence,row.before.at,now)) {
            if(p.push_window && !p.reverse)
                p.push_return.observe_actual(p.original_source,row.before,row.properties_before[3]->value);
            row.live_attempted=true;
            const auto owned=p.actuator.retain(job,submission,now);
            row.live_pose=owned.reflection;row.live_route=owned.route;
            row.live_submission=owned.submission;row.live_current=owned.current;row.live_retired=owned.retired;
            const bool completed=owned.current && owned.retired;
            if(completed)p.live_elapsed+=job.native.delta;
            else p.failed=true;
            // A retained original pose is separate from the authored endpoint
            // and from forwarding an unmodified original for restoration.
            if(!p.target_matches(riding_properties_at(job)) || enabled())p.failed=true;
        } else p.failed=true;
    }
    row.live_elapsed=p.live_elapsed;
    if(!row.attempted && !row.live_attempted) {
        p.actuator.pose_owner.withdraw();
        row.sample.submission=submission.finish();
        // This records return from the unmodified native submission at the end
        // of our blend interval, not authored actor or physical completion.
        if(finishing) {
            p.restoration_forwarded=row.sample.submission.native_result!=0;
            if(p.push_window && p.reverse && p.restoration_forwarded) {
                p.withdraw_step=row.before.sequence;p.withdraw_at=GetTickCount64();
            }
            if(!p.restoration_forwarded)p.failed=true;
        }
    }
    row.after=snapshot();row.reach_after=reach(job);row.trajectory_after=trajectory(job,row.after);row.restoring=p.restore_only;
    row.properties_after=riding_properties_at(job);
    if(p.push_window && p.committed && row.live_attempted &&
       (!p.target_matches(row.properties_after,row.after.sequence>p.paired_commit_step) ||
        !action_frame(p.source,row.after,job.native.view) || !riding(job.owner,row.after,GetTickCount64()) ||
        row.after.sequence<row.before.sequence || row.after.at<row.before.at ||
        (row.after.sequence==row.before.sequence && row.after.at!=row.before.at) ||
        (p.reverse?!opposite_endpoint(p.source,row.after):!push_frame(p.original_source,row.after))))p.failed=true;
    row.reverse=p.reverse;row.commit_serial=p.commit_serial;
    if(p.profile){row.profile_source=p.profile->source;row.profile_target=p.profile->target;}
    // This bounded trial exercises the same native return operation after a
    // sustained, physically observed destination. It does not synthesize RT.
    bool return_ready=p.live_elapsed>=p.live_limit();
    if(p.push_window && !p.reverse && p.committed && row.live_attempted && !p.failed) {
        // Keep the owned native pose through the actual whole-Push lifecycle.
        // The short animation tag and elapsed tick count cannot authorize a
        // return. The existing wall deadline still bounds every submission.
        // Entry was processed before retain, so a bad boundary cannot
        // disappear behind an in-flight native successor.
        const bool before_ready=p.push_return.ready;
        return_ready=p.push_return.observe_actual(p.original_source,row.after,row.properties_after[3]->value) &&
            before_ready && row.properties_before[3]->value==row.properties_after[3]->value;
    }
    row.push_return=p.push_return;row.push_return_ready=return_ready;
    if(p.round_trip && !p.failed && !p.cancelled && p.committed &&
       row.live_attempted && return_ready) {
        if(p.failed || !p.target_matches(row.properties_after,true) || !p.profile ||
           physical_lead(row.before)!=p.profile->target.leading())p.failed=true;
        else if(!p.reverse) {
            const auto actual=p.push_window?row.after:row.before;
            if(p.push_window && p.original_profile)
                p.observed_inverse=StanceObservedInverseSource::capture(*p.original_profile,row.properties_after,
                    physical_lead(actual),actual.animation_root_frame,StanceNativeActuator::read_root(job,actual.animation_root_frame));
            const auto reverse=p.push_window?
                (p.observed_inverse?std::optional{p.observed_inverse->profile}:std::nullopt):
                StancePoseProfile::capture(row.properties_after,p.source_view,physical_lead(actual),actual.animation_root_frame,
                    StanceNativeActuator::read_root(job,actual.animation_root_frame));
            if(!reverse || reverse->source!=p.profile->target || reverse->target!=p.profile->source)p.failed=true;
            else {
                row.observed_inverse_admitted=p.push_window;
                row.observed_source_fakie=p.observed_inverse && p.observed_inverse->riding_fakie;
                row.original_step=p.original_source.sequence;row.original_at=p.original_source.at;
                p.profile=reverse;p.reverse=true;++p.commit_serial;p.mirrored=reverse->clip_mirrored();
                p.source=actual;p.elapsed=p.live_elapsed=0;p.restore_only=p.committed=false;
                p.source_graph=0;p.source_binding.reset();p.graph_source_known=p.graph_pending=false;
                p.endpoint_returned_at=p.endpoint_source_step=p.stable_at=p.stable_step=0;
            }
        } else if(!p.push_window)p.round_trip_complete=true;
    }
    if(p.push_window && p.reverse && p.restoration_forwarded && !p.failed && !p.cancelled) {
        row.post_withdraw=true;row.withdraw_step=p.withdraw_step;row.withdraw_at=p.withdraw_at;
        row.original_graph_job=p.original_graph_job;row.original_graph_step=p.original_graph_step;
        row.original_graph_at=p.original_graph_at;
        const auto eligible=[&](const Physical& value,const RidingProperties& properties) {
            return p.original_profile && p.original_profile->matches(properties,false) &&
                riding(p.owner,value,GetTickCount64()) && value.sequence>p.withdraw_step &&
                value.at>=p.withdraw_at && action_frame(p.original_source,value,job.native.view) &&
                !value.actions->classification_held() && restored_geometry(p.original_source,p.source,value);
        };
        const bool ordered=row.after.sequence>=row.before.sequence && row.after.at>=row.before.at &&
            (row.after.sequence!=row.before.sequence || row.after.at==row.before.at) &&
            (!p.return_last_step || (row.before.sequence>=p.return_last_step && row.before.at>=p.return_last_at &&
             (row.before.sequence!=p.return_last_step || row.before.at==p.return_last_at)));
        if(!ordered || p.original_graph_job!=job.serial ||
           !eligible(row.before,row.properties_before) || !eligible(row.after,row.properties_after)) {
            p.return_stable_step=p.return_stable_at=0;p.physical_return_candidate=false;
        } else for(const auto* value:{&row.before,&row.after}) {
            if(value->sequence<=p.return_last_step)continue;
            if(!p.return_stable_step){p.return_stable_step=value->sequence;p.return_stable_at=value->at;}
            else if(value->sequence>p.return_stable_step && value->at>=p.return_stable_at &&
                    value->at-p.return_stable_at>=50)p.physical_return_candidate=true;
            p.return_last_step=value->sequence;p.return_last_at=value->at;
        }
        if(ordered) {p.return_last_step=row.after.sequence;p.return_last_at=row.after.at;}
        row.physical_return_candidate=p.physical_return_candidate;
        // Existing observations do not prove foot-to-deck support or all
        // consumers. Even this post-withdraw candidate is not full acceptance.
    }
    row.commit_requested=p.commit_requested;row.endpoint_returned_at=p.endpoint_returned_at;
    row.endpoint_source_step=p.endpoint_source_step;row.stable_at=p.stable_at;row.stable_step=p.stable_step;
    if(p.count<p.rows.size())p.rows[p.count++]=row;else ++p.dropped;
}
}
native_animation_jobs::Client animation_client() noexcept {return {interested,visit,visit_graph};}
void observe_physics(const NoBailSkater& owner,float seconds,bool wipeout) noexcept {
    // Called only by the existing original local physics listener. Its separate
    // publication lock is never held through a native animation submission.
    Physical value;value.owner=owner;value.at=GetTickCount64();
    if(skater_physics::available() && !wipeout && std::isfinite(seconds) && seconds>=.001f && seconds<=.1f) {
        value=physical(owner);value.owner=owner;value.at=GetTickCount64();
        NoBailSkater after{};
        if(!memory::peek(owner.context+c::physics_state,value.state) || !no_bail_skater(after) || after!=owner)
            value.known=false;
    }
    auto& source=observation();std::lock_guard lock(source.mutex);
    value.sequence=++source.sequence;
    value.contact_reader=contact_reader.load(std::memory_order_acquire);
    if(value.known && value.contact_reader) {
        const auto contacts=native_contacts::riding_support(value.contact_reader,owner,value.at);
        value.board_contact=observe_stance_board_contact(contacts,
            {owner,value.sequence,value.at,value.state,GetCurrentThreadId(),seconds});
        // A retired subscription cannot attach a late receipt to this step.
        if(value.contact_reader!=contact_reader.load(std::memory_order_acquire))value.board_contact.reset();
    }
    source.latest=value;
}
bool begin(unsigned strength,bool mirrored,bool preserve_trajectory,bool exclude_trajectory,bool authored_channels_only,bool convert_parent,bool commit_endpoint,bool retain_live_pose,bool round_trip,bool push_window) noexcept {
    if(!strength){cancel();return true;}
    if((push_window && !round_trip) || (round_trip && !retain_live_pose) || (retain_live_pose && !commit_endpoint) || (commit_endpoint && (strength!=100 || mirrored || preserve_trajectory || !exclude_trajectory || !authored_channels_only || !convert_parent)) ||
       (convert_parent && (!authored_channels_only || !exclude_trajectory)) || (preserve_trajectory && exclude_trajectory) || (strength!=25 && strength!=50 && strength!=100) || enabled() ||
       !native_animation_jobs::level_available())return false;
    const auto admission=snapshot();
    NoBailSkater owner{};if(!no_bail_skater(owner) || !riding(owner,admission,GetTickCount64()))return false;
    // Hook installation can synchronize native workers. Hold no transaction
    // or physical-publication lock while preparing this shared read-only service.
    if(commit_endpoint && !native_contacts::start(owner.base))return false;
    if(!stance_jobs::start(owner.base,stance_jobs::Owner::diagnostic))return false;
    auto& p=probe();std::lock_guard lock(p.mutex);
    if(p.pending || !p.actuator.sampler.empty() || !p.actuator.reflection.empty() || (commit_endpoint && (!p.actuator.properties.available() || !p.actuator.graph.available() || p.actuator.quarantined || p.commit_quarantined)))return false;
    const auto subscription=commit_endpoint?native_contacts::acquire():0;
    if(commit_endpoint && !subscription)return false;
    contact_reader.store(subscription,std::memory_order_release);
    p.owner=owner;p.started=GetTickCount64();++p.epoch;++p.commit_serial;p.level=0;p.admitted_step=admission.sequence;
    p.elapsed=0;p.strength=static_cast<float>(strength)/100.f;p.mirrored=mirrored;p.preserve_trajectory=preserve_trajectory;p.exclude_trajectory=exclude_trajectory;p.authored_channels_only=authored_channels_only;p.convert_parent=convert_parent;
    p.count=p.drained=0;p.dropped=0;p.graph_count=p.graphs_drained=0;
    p.source_graph=0;p.source_binding.reset();p.graph_source_known=p.graph_pending=false;
    p.actuator.pose_owner.withdraw();p.retain_live_pose=retain_live_pose;p.live_elapsed=0;
    p.push_return={};p.original_source={};p.original_profile.reset();p.original_binding.reset();
    p.observed_inverse.reset();p.physical_return_candidate=false;
    p.withdraw_step=p.withdraw_at=p.return_stable_step=p.return_stable_at=p.return_last_step=p.return_last_at=0;
    p.original_graph_job=p.original_graph_step=p.original_graph_at=p.paired_commit_step=0;
    p.push_window=push_window;p.round_trip=round_trip;p.reverse=p.round_trip_complete=false;p.profile.reset();
    p.commit_requested=commit_endpoint;p.committed=false;p.source={};p.source_view=0;
    p.endpoint_returned_at=p.endpoint_source_step=p.stable_at=p.stable_step=0;
    p.failed=p.restore_only=p.cancelled=p.restoration_forwarded=false;p.pending=true;
    // S44's late stable source plus S39's measured inverse and handback
    // exceed five seconds. This fixed diagnostic cap adds no production lease.
    const auto limit=push_window?6000u:round_trip?3000u:1500u;
    p.until.store(p.started+limit,std::memory_order_release);
    logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE POSE BEGIN: epoch={} strength={} mirrored={} preserve_trajectory={} exclude_trajectory={} authored_channels_only={} convert_parent={} started={} deadline={} authored_start=10 authored_span=24 wall_limit_ms={} admitted_physics_step={} property_transaction_complete=false commit_endpoint={} retain_live_pose={} round_trip={} push_window={}.",
        p.epoch,strength,mirrored,preserve_trajectory,exclude_trajectory,authored_channels_only,convert_parent,p.started,p.started+limit,limit,p.admitted_step,commit_endpoint,retain_live_pose,round_trip,push_window);
    if(commit_endpoint)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE COMMIT REQUEST: epoch={} endpoint=34 physical_settle_ms=50 source=observed_local_profile changed=NativeGraphMirroring,Mirrored paired_board_frame={} support_verified=false native_acceptance=false.",p.epoch,p.round_trip);
    return true;
}
void cancel() noexcept {
    auto& p=probe();p.until.store(0,std::memory_order_release);
    // Waiting here pairs OFF with any in-flight native submission and release.
    std::lock_guard lock(p.mutex);release_contact_reader();p.actuator.pose_owner.withdraw();p.restore_only=true;if(p.pending)p.cancelled=true;
}
void tick() noexcept {
    auto& p=probe();std::vector<Row> rows;std::size_t count{};
    std::vector<GraphRow> graphs;std::size_t graph_count{};
    std::uint64_t epoch{},at{};unsigned dropped{};float elapsed{};
    bool ended{},failed{},retired{},cancelled{},complete{},expired{},departed{},commit_requested{},committed{},quarantined{};
    {
        std::lock_guard lock(p.mutex);
        if(!p.pending)return;
        const auto until=p.until.load(std::memory_order_acquire);
        at=GetTickCount64();expired=until && at>until;departed=!native_animation_jobs::level_available();
        ended=!until || expired || departed;
        if(ended){p.until.store(0,std::memory_order_release);release_contact_reader();p.actuator.pose_owner.withdraw();}
        epoch=p.epoch;dropped=p.dropped;failed=p.failed;retired=p.actuator.sampler.empty() && p.actuator.reflection.empty();
        elapsed=p.elapsed;cancelled=p.cancelled;complete=p.restoration_forwarded && retired && !failed;
        commit_requested=p.commit_requested;committed=p.committed;quarantined=p.commit_quarantined || !p.actuator.properties.available();
        // The longer return window retains all foreign observations too.
        // Drain on the heap instead of growing the client thread stack.
        rows.assign(p.rows.begin()+p.drained,p.rows.begin()+p.count);
        graphs.assign(p.graphs.begin()+p.graphs_drained,p.graphs.begin()+p.graph_count);
        count=rows.size();graph_count=graphs.size();p.drained=p.count;p.graphs_drained=p.graph_count;
        if(ended)p.pending=false;
    }
    for(std::size_t i=0;i<count;++i) {
        const auto& row=rows[i];const auto& b=row.before;const auto& a=row.after;const auto& s=row.sample;
        const auto log_properties=[&](const char* phase,const RidingProperties& properties) {
            for(std::size_t j=0;j<properties.size();++j) {
                const auto& value=properties[j];
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE STANCE PROPERTY: epoch={} job={} phase={} name={} known={} value={} job_view=0x{:x} source_view=0x{:x} physical_authority=false.",
                    epoch,row.serial,phase,riding_properties[j].name,value.has_value(),value?value->value:false,
                    row.property_job_view,value?value->view:0);
            }
        };
        log_properties("before",row.properties_before);log_properties("after",row.properties_after);
        const auto log_input=[&](const char* phase,const Physical& value) {
            unsigned enabled{};
            if(value.drives)for(unsigned j=0;j<value.drives->joints.size();++j)
                if(value.drives->joints[j].enabled)enabled|=1u<<j;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE RIDING INPUT: epoch={} job={} phase={} physics_step={} physics_at={} input_known={} state={} mode={} word0={} word1={} drives_known={} drives_enabled={} publication_known={} packet=0x{:x} board_relative={} mirrored={} preferred_mirroring={} fakie={} consumer_acceptance=false.",
                epoch,row.serial,phase,value.sequence,value.at,value.input_known,value.state,value.mode,value.request_words[0],value.request_words[1],
                value.drives.has_value(),enabled,value.publication.has_value(),value.publication?value.publication->packet:0,
                value.publication?value.publication->board_relative:false,value.publication?value.publication->mirrored:false,
                value.publication?value.publication->preferred_mirroring:false,value.publication?value.publication->fakie:false);
            const auto actions=value.actions.value_or(NativeRidingActions{});
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE ACTION: epoch={} job={} phase={} physics_step={} physics_at={} known={} provider=0x{:x} model=0x{:x} config=0x{:x} view=0x{:x} pushing={} pushing_default={} pushing_view=0x{:x} trick={} trick_default={} trick_view=0x{:x} consumer_acceptance=false.",
                epoch,row.serial,phase,value.sequence,value.at,value.actions.has_value(),
                actions.provider,actions.model,actions.config,actions.view,
                actions.generally_pushing.value,actions.generally_pushing.defaulted,actions.generally_pushing.source_view,
                actions.doing_trick.value,actions.doing_trick.defaulted,actions.doing_trick.source_view);
            if(!value.push_frame)logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE PUSH READ: epoch={} job={} phase={} physics_step={} physics_at={} status={} native_acceptance=false.",
                epoch,row.serial,phase,value.sequence,value.at,native_push_frame_status_name(value.push_frame_status));
            const auto push=value.push_frame.value_or(NativePushFrame{});
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE PUSH FRAME: epoch={} job={} phase={} physics_step={} physics_at={} known={} board_axis={},{},{} push_axis={},{},{} sign={} requested_speed={} fallback_speed={} forward_speed={} request_word={} follows_travel={} consumer_acceptance=false.",
                epoch,row.serial,phase,value.sequence,value.at,value.push_frame.has_value(),
                push.board_axis[0],push.board_axis[1],push.board_axis[2],push.push_axis[0],push.push_axis[1],push.push_axis[2],
                push.direction_sign,push.requested_speed,push.fallback_speed,push.forward_speed,push.request_word,
                value.push_frame && push.follows(value.velocity));
            const auto root=value.animation_root_frame.value_or(NativeAnimationRootFrame{});
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE ROOT FRAME: epoch={} job={} phase={} physics_step={} physics_at={} known={} root={} parent={} pose_count={} mapping_count={} skeleton=0x{:x} view=0x{:x} matrices=0x{:x} local_matrices=0x{:x} local_x={},{},{} local_y={},{},{} local_z={},{},{} root_z={},{},{} physical_authority=false.",
                epoch,row.serial,phase,value.sequence,value.at,value.animation_root_frame.has_value(),root.root,root.parent,root.count,root.mapping_count,
                root.skeleton,root.view,root.matrices,root.local_matrices,root.local_x[0],root.local_x[1],root.local_x[2],
                root.local_y[0],root.local_y[1],root.local_y[2],root.local_z[0],root.local_z[1],root.local_z[2],
                root.evaluated[8],root.evaluated[9],root.evaluated[10]);
        };
        log_input("before",b);log_input("after",a);
        if(row.profile_source.known())logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE PROFILE: epoch={} job={} commit_serial={} reverse={} preferred={} source={} target={} route={} reflected_source_prepared={} reflected_source_composed={} reflected_source_current={} reflected_source_retired={} native_acceptance=false.",
            epoch,row.serial,row.commit_serial,row.reverse,static_cast<unsigned>(row.profile_source.preferred),
            static_cast<unsigned>(row.profile_source.relative),static_cast<unsigned>(row.profile_target.relative),
            static_cast<unsigned>(row.live_route),row.transition_source.prepared,row.transition_source.submission.composed,
            row.transition_source.submission.source_current_after_return,row.transition_source.retired);
        if(row.observed_inverse_admitted)logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE OBSERVED INVERSE: epoch={} job={} source_step={} source_at={} source_phase=after source_fakie={} original_step={} original_at={} original_fakie=false native_acceptance=false.",
            epoch,row.serial,row.after.sequence,row.after.at,row.observed_source_fakie,row.original_step,row.original_at);
        if(row.observed_inverse_admitted)logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE INVERSE SOURCE GEOMETRY: epoch={} job={} physics_step={} physics_at={} left={},{},{} right={},{},{} velocity={},{},{} board_axis={},{},{} board_up={},{},{} board_center={},{},{} support_verified=false native_acceptance=false.",
            epoch,row.serial,a.sequence,a.at,a.left[0],a.left[1],a.left[2],a.right[0],a.right[1],a.right[2],
            a.velocity[0],a.velocity[1],a.velocity[2],a.axis[0],a.axis[1],a.axis[2],
            a.up[0],a.up[1],a.up[2],a.center[0],a.center[1],a.center[2]);
        if(row.post_withdraw)logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE POST WITHDRAW: epoch={} job={} withdraw_step={} withdraw_at={} physics_step={} physics_at={} physical_return_candidate={} original_graph_job={} original_graph_step={} original_graph_at={} support_verified=false full_restoration=false native_acceptance=false.",
            epoch,row.serial,row.withdraw_step,row.withdraw_at,row.after.sequence,row.after.at,row.physical_return_candidate,row.original_graph_job,row.original_graph_step,row.original_graph_at);
        if(row.live_attempted)logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE RETURN GATE: epoch={} job={} push_seen={} observed_step={} stable_at={} stable_step={} ready={} native_acceptance=false.",
            epoch,row.serial,row.push_return.seen,row.push_return.last_step,row.push_return.stable_at,
            row.push_return.stable_step,row.push_return_ready);
        if(row.live_attempted)logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE LIVE POSE: epoch={} job={} elapsed={} prepared={} mirrored={} parent_converted={} composed={} source_current={} retired={} route={} native_result=0x{:x} owner_current={} physical_acceptance=unverified.",
            epoch,row.serial,row.live_elapsed,row.live_pose.prepared,row.live_pose.mirrored,
            row.live_pose.parent_converted,row.live_submission.composed,
            row.live_submission.source_current_after_return,row.live_retired,
            static_cast<unsigned>(row.live_route),row.live_submission.native_result,row.live_current);
        if(row.commit_requested)logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE COMMIT GATE: epoch={} job={} held={} physical_ready={} endpoint_returned_at={} endpoint_source_step={} stable_at={} stable_step={} physics_step={} physics_at={} board_up={},{},{} support_verified=false.",
            epoch,row.serial,s.held,row.physical_ready,row.endpoint_returned_at,row.endpoint_source_step,
            row.stable_at,row.stable_step,b.sequence,b.at,b.up[0],b.up[1],b.up[2]);
        const auto log_reach=[&](const char* phase,const Reach& value) {
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE REACH: epoch={} job={} phase={} left_known={} left={} left_view=0x{:x} right_known={} right={} right_view=0x{:x} contact_verified=false.",
                epoch,row.serial,phase,value.left.has_value(),value.left?value.left->value:0.f,value.left?value.left->view:0,
                value.right.has_value(),value.right?value.right->value:0.f,value.right?value.right->view:0);
        };
        log_reach("before",row.reach_before);log_reach("after",row.reach_after);
        const auto log_trajectory=[&](const char* phase,const Trajectory& value) {
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE TRAJECTORY: epoch={} job={} phase={} known={} read_stage={} source_known={} view=0x{:x} source_view=0x{:x} inheritance={} pose=0x{:x} definition=0x{:x} physical_authority=false.",
                epoch,row.serial,phase,value.pose.has_value(),static_cast<unsigned>(value.stage),value.source.has_value(),value.source?value.source->view:0,
                value.source?value.source->source_view:0,value.source?value.source->inheritance:0,
                value.pose?value.pose->pose:0,value.pose?value.pose->definition:0);
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE SOURCE ROOT: epoch={} job={} phase={} known={} view=0x{:x} source_view=0x{:x} definition=0x{:x} layout=0x{:x} physical_authority=false.",
                epoch,row.serial,phase,value.root.has_value(),value.source?value.source->view:0,
                value.source?value.source->source_view:0,value.root?value.root->definition:0,value.root?value.root->layout:0);
            if(value.root)for(unsigned j=0;j<2;++j) {
                const auto& rotation=j?value.root->defaults:value.root->current;
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE STANCE SOURCE ROOT CHANNEL: epoch={} job={} phase={} default={} pose=0x{:x} channel={} name={} activity={} rotation={},{},{},{}.",
                    epoch,row.serial,phase,j!=0,rotation.pose,rotation.channel,rotation.name.data(),rotation.activity,
                    rotation.value[0],rotation.value[1],rotation.value[2],rotation.value[3]);
            }
            if(value.pose)for(unsigned j=0;j<value.pose->channels.size();++j) {
                const auto& channel=value.pose->channels[j];
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE STANCE TRAJECTORY CHANNEL: epoch={} job={} phase={} channel={} index={} offset={} components={} activity={} value={},{},{},{}.",
                    epoch,row.serial,phase,j,channel.index,channel.offset,channel.components,channel.activity,
                    channel.value[0],channel.value[1],channel.value[2],channel.value[3]);
            }
        };
        log_trajectory("before",row.trajectory_before);log_trajectory("after",row.trajectory_after);
        const auto log_target=[&](const char* phase,const Physical& value) {
            const auto target=value.motion_target.value_or(NativeRidingPose::Transform{});
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE MOTION TARGET: epoch={} job={} phase={} physics_step={} physics_at={} known={} axis_x={},{},{} axis_y={},{},{} axis_z={},{},{} position={},{},{} physical_authority=false.",
                epoch,row.serial,phase,value.sequence,value.at,value.known && value.motion_target.has_value(),
                target[0],target[1],target[2],target[4],target[5],target[6],
                target[8],target[9],target[10],target[12],target[13],target[14]);
        };
        log_target("before",b);log_target("after",a);
        const auto log_contact=[&](const char* phase,const Physical& value) {
            const auto contact=value.board_contact.value_or(StanceBoardContactObservation{});
            const auto& hit=contact.contact;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE BOARD CONTACT: epoch={} job={} phase={} physics_step={} physics_at={} reader={} known={} contact_serial={} source_serial={} contact_at={} observed_step={} physics_thread={} seconds={} native_count={} surface_count={} bone={} kind={} shape_world=0x{:x} shape_index={} shape_generation={} body_world=0x{:x} body_index={} body_generation={} point={},{},{} normal={},{},{} foot_support_verified=false.",
                epoch,row.serial,phase,value.sequence,value.at,value.contact_reader,value.known && value.board_contact.has_value(),
                contact.contact_serial,contact.source_serial,contact.sampled_at,contact.observed_step,contact.physics_thread,contact.seconds,
                contact.native_count,contact.surface_count,hit.bone,hit.kind,hit.shape.world,hit.shape.index,hit.shape.generation,
                hit.body.world,hit.body.index,hit.body.generation,hit.point[0],hit.point[1],hit.point[2],hit.normal[0],hit.normal[1],hit.normal[2]);
        };
        log_contact("before",b);log_contact("after",a);
        const auto log_feet=[&](const char* phase,const Physical& value) {
            const auto targets=value.foot_targets.value_or(NativeRidingTargets{});
            const auto& left=targets.positions[0];const auto& right=targets.positions[1];
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE FOOT TARGETS: epoch={} job={} phase={} physics_step={} physics_at={} known={} packet=0x{:x} left_index={} right_index={} left={},{},{},{} right={},{},{},{} physical_authority=false.",
                epoch,row.serial,phase,value.sequence,value.at,value.known && value.foot_targets.has_value(),
                targets.packet,targets.indices[0],targets.indices[1],
                left[0],left[1],left[2],left[3],right[0],right[1],right[2],right[3]);
        };
        log_feet("before",b);log_feet("after",a);

        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE PARENT FRAME: epoch={} job={} requested={} prepared={} converted={} parent_index={} persistent_commit=false.",
            epoch,row.serial,row.parent_requested,row.sample.parent_prepared,row.sample.parent_converted,row.sample.parent_index);

        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE POSE: epoch={} at={} job={} level={} elapsed={} delta={} weight={} attempted={} restoring={} waiting_physics={} asset=0x{:x} controller=0x{:x} stage={} asset_readable={} asset_type=0x{:x} compartment={} asset_tags=0x{:x} actual_guid={:08x}/{:08x}/{:08x}/{:08x} constructed={} tagless={} advanced={} before_tick={} after_tick={} composed={} current_after={} retired={} physics_before_at={} physics_before_step={} physics_before_state={} rig_before_known={} left={},{},{} right={},{},{} velocity={},{},{} board_axis={},{},{} board_center={},{},{} hips_axis_z={},{},{} physics_after_at={} physics_after_step={} rig_after_known={} after_left={},{},{} after_right={},{},{}.",
            epoch,row.at,row.serial,row.level,row.elapsed,row.delta,row.weight,row.attempted,row.restoring,row.waiting_physics,
            s.asset,s.controller,s.stage,s.asset_readable,s.asset_type,s.asset_compartment,s.asset_tags,
            s.actual_guid[0],s.actual_guid[1],s.actual_guid[2],s.actual_guid[3],s.constructed,s.tagless,s.advanced,s.before,s.after,s.submission.composed,
            s.submission.source_current_after_return,s.retired,b.at,b.sequence,b.state,b.known,b.left[0],b.left[1],b.left[2],
            b.right[0],b.right[1],b.right[2],b.velocity[0],b.velocity[1],b.velocity[2],
            b.axis[0],b.axis[1],b.axis[2],b.center[0],b.center[1],b.center[2],
            b.hips_axis_z[0],b.hips_axis_z[1],b.hips_axis_z[2],a.at,a.sequence,a.known,
            a.left[0],a.left[1],a.left[2],a.right[0],a.right[1],a.right[2]);
    }
    for(std::size_t i=0;i<graph_count;++i) {
        const auto& row=graphs[i];const auto& g=row.graph_commit;const auto& b=row.property_commit;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE GRAPH: epoch={} job={} level={} at={} delta={} controller=0x{:x} asset=0x{:x} child=0x{:x} source_view=0x{:x} job_view=0x{:x} local_view={} source_mirrored={} binding={} source_captured={} endpoint_ready={} physics_step={} physics_at={} attempted={} graph_attempted={} graph_updated={} graph_owner_current={} graph_quarantined={} node=0x{:x} active=0x{:x} pipeline=0x{:x} target_mirrored={} properties_complete={} properties_owner_current={} properties_quarantined={} returned_at={} evaluation_mirrored={} active_type=0x{:x} evaluation_after={} active_type_after=0x{:x} physical_acceptance=unverified.",
            epoch,row.serial,row.level,row.at,row.delta,row.observed.controller,row.observed.asset,row.observed.child,
            row.observed.view,row.job_view,row.local_view,row.observed.mirrored,row.binding.has_value(),row.source_captured,
            row.endpoint_ready,row.physical.sequence,row.physical.at,row.attempted,g.attempted,g.graph_and_node_updated,
            g.owner_current,g.quarantined,g.before.node,g.before.child,g.before.pipeline,g.after.mirrored,
            b.complete,b.owner_current,b.quarantined,row.returned_at,
            row.binding?static_cast<int>(row.binding->evaluation_mirrored):-1,row.binding?row.binding->child_type:0,
            g.after.node?static_cast<int>(g.after.evaluation_mirrored):-1,g.after.child_type);
        if(row.attempted)logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE COMMIT: epoch={} job={} physical_step={} physical_at={} view=0x{:x} prepared={} first_attempted={} first_published={} first_retained={} first_target_verified={} second_attempted={} second_published={} second_retained={} second_target_verified={} owner_current={} complete={} quarantined={} support_verified=false native_acceptance=false.",
            epoch,row.serial,row.physical.sequence,row.physical.at,row.job_view,b.prepared,
            b.properties[0].attempted,b.properties[0].published,b.retained[0],b.target_verified[0],
            b.properties[1].attempted,b.properties[1].published,b.retained[1],b.target_verified[1],
            b.owner_current,b.complete,b.quarantined);
    }
    if(ended)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE POSE END: epoch={} at={} elapsed={} restoration_forwarded={} cancelled={} deadline_expired={} level_departed={} failed={} retired={} dropped={} physical_acceptance=unverified property_transaction_complete={}.",
        epoch,at,elapsed,complete,cancelled,expired,departed,failed,retired,dropped,committed);
    if(ended && commit_requested)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE COMMIT END: epoch={} committed={} original_forwarded={} quarantined={} persistent_result=unverified native_acceptance=false.",
        epoch,committed,complete,quarantined);
}
}
#endif
