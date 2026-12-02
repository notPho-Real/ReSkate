#include "arcade_stance_pose_probe.h"
#if defined(DINGOSDK_DEV_TOOLS)
#include "arcade_mode.h"
#include "Extension/Skater/native_animation_jobs.h"
#include "Extension/Skater/skater_physics.h"
#include "Engine/Game/Skater/native_riding_pose.h"
#include "Engine/Game/Skater/native_pose_trajectory_observation.h"
#include "Engine/Game/Build/20260929/arcade_stance.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Core/Log/logging.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

namespace dingosdk::arcade_mode::stance_pose_probe {
namespace {
namespace c=game::build::v20260929::arcade_stance;
constexpr char clip_name[]="Animation/Dingo/c_proto_onb_setup_switch_low_into_from_push_mongo_01";
constexpr std::array<std::uint32_t,4> clip_guid{0x9a95b21f,0xfead8bd0,0x1fb2959a,0xadfed08b};
struct Physical {
    std::array<float,3> left{},right{},velocity{},axis{},center{},hips_axis_z{};
    std::optional<NativeRidingPose::Transform> motion_target;
    std::optional<NativeRidingTargets> foot_targets;
    NoBailSkater owner{};
    std::uint64_t at{},sequence{};
    std::uint32_t state{};
    bool known{};
};
struct Observation {std::mutex mutex;Physical latest{};std::uint64_t sequence{};};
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
    result.foot_targets=read_native_riding_targets([](auto at,auto& value){return memory::peek(at,value);},
        [&]{NoBailSkater after{};return no_bail_skater(after) && after==owner;},
        owner.base,owner.core,owner.context);
    for(unsigned i=0;i<3;++i) {
        result.left[i]=pose->left_foot[12+i];result.right[i]=pose->right_foot[12+i];
        result.axis[i]=pose->board_reference[8+i];result.center[i]=pose->board_reference[12+i];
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
struct BooleanProperty {const char* name;NativePropertyGuid guid;};
constexpr std::array<BooleanProperty,5> riding_properties{{
    {"Animation/Dingo/Bool.Style.SkaterGoofy",{0xab489c1e,0x3df20423,0x1e9c48ab,0xf23d2304}},
    {"Animation/Dingo/Bool.Anim.Mirrored",{0x7b522e46,0x62e736fa,0x462e527b,0xe762fa36}},
    {"Animation/Dingo/Bool.Anim.BoardBackwards",{0x4b27d366,0x7bd69a2a,0x66d3274b,0xd67b2a9a}},
    {"Animation/Dingo/Bool.Physics.RidingFakie",{0xf9a95db4,0xf765e022,0xb45da9f9,0x65f722e0}},
    {"Animation/Dingo/Bool.Intent.IsRidingSwitch",{0x712f0f68,0x4f037bce,0x680f2f71,0x034fce7b}}
}};
using RidingProperties=std::array<std::optional<NativeBoolObservation>,riding_properties.size()>;
RidingProperties riding_properties_at(const native_animation_jobs::Job& job) noexcept {
    RidingProperties result;
    for(std::size_t i=0;i<riding_properties.size();++i)
        result[i]=native_animation_jobs::read_occupied_bool(job,riding_properties[i].name,riding_properties[i].guid);
    return result;
}
struct Trajectory {
    std::optional<NativePoseSource> source;
    std::optional<NativePoseTrajectoryObservation> pose;
    NativePoseTrajectoryReadStage stage=NativePoseTrajectoryReadStage::source;
};
Trajectory trajectory(const native_animation_jobs::Job& job) noexcept {
    auto read=[](auto at,auto& out){return memory::peek(at,out);};
    Trajectory result;result.source=read_native_pose_source(read,job.owner.base,job.native.view);
    if(!result.source)return result;
    result.pose=read_native_pose_trajectory_observation(read,job.owner.base,*result.source,&result.stage);
    const auto after=read_native_pose_source(read,job.owner.base,job.native.view);
    if(!after || !native_pose_submission_detail::same_source(*result.source,*after)) {
        result.pose.reset();result.stage=NativePoseTrajectoryReadStage::changed;
    }
    return result;
}
struct Row {
    std::uint64_t at{},serial{},level{};
    float elapsed{},delta{},weight{};
    NativeClipPoseResult sample{};
    Physical before{},after{};
    Reach reach_before{},reach_after{};
    RidingProperties properties_before{},properties_after{};
    std::uintptr_t property_job_view{};
    Trajectory trajectory_before{},trajectory_after{};
    bool attempted{},restoring{},waiting_physics{};
};
struct Probe {
    std::mutex mutex;
    NoBailSkater owner{};
    std::atomic<std::uint64_t> until{};
    std::uint64_t started{},epoch{},level{},admitted_step{};
    float elapsed{},strength{};
    bool mirrored{},preserve_trajectory{},exclude_trajectory{},authored_channels_only{},convert_parent{},pending{},failed{},restore_only{},cancelled{},restoration_forwarded{};
    unsigned dropped{};
    NativeClipPoseSampler sampler;
    std::array<Row,256> rows{};
    std::size_t count{},drained{};
};
Probe& probe(){static auto* value=new Probe;return *value;}
bool interested() noexcept {return probe().until.load(std::memory_order_acquire)!=0;}
void visit(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission) noexcept {
    auto& p=probe();std::lock_guard lock(p.mutex);
    const auto now=GetTickCount64(),until=p.until.load(std::memory_order_acquire);
    if(!until || now>until)return;
    Row row;row.at=now;row.serial=job.serial;row.level=job.level_epoch;row.delta=job.native.delta;
    row.before=snapshot();row.elapsed=p.elapsed;row.reach_before=reach(job);row.trajectory_before=trajectory(job);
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
       (row.before.sequence<=p.admitted_step || !riding(job.owner,row.before,now)))row.waiting_physics=true;
    else if(!p.restore_only && !riding(job.owner,row.before,now)) {p.failed=true;p.restore_only=true;}
    if(!p.level)p.level=job.level_epoch;
    const auto next=p.elapsed+job.native.delta;
    bool finishing{};
    if(!p.restore_only && !row.waiting_physics && job.native.delta>0 && next<24.f) {
        row.weight=p.strength*std::clamp(std::min(next/4.f,(24.f-next)/6.f),0.f,1.f);
        row.attempted=true;
        NativeClipPoseRequest request{clip_guid,10.f+p.elapsed,row.weight,p.mirrored,6,p.preserve_trajectory,p.exclude_trajectory,p.authored_channels_only};
        if(p.convert_parent)request.parent_guid={0x40416a72,0xd2732219,0x726a4140,0x73d21922};
        row.sample=native_animation_jobs::sample_clip(p.sampler,job,submission,clip_name,request,
            p.convert_parent?"Animation/Dingo/BoardBackwards_Config":nullptr);
        if(row.sample.submission.composed && row.sample.submission.source_current_after_return &&
           (!p.convert_parent || (row.sample.parent_prepared && row.sample.parent_converted)) &&
           row.sample.constructed && row.sample.tagless && row.sample.advanced && row.sample.retired) {
            p.elapsed=row.sample.after-10.f;
        } else {p.failed=true;p.restore_only=true;}
    } else if(!p.restore_only && !row.waiting_physics && next>=24.f) {
        p.restore_only=true;finishing=true;
    }
    // These snapshots retain their original physics-step identity. Returning
    // from an animation job does not itself produce another physics observation.
    if(!row.attempted) {
        row.sample.submission=submission.finish();
        // This records return from the unmodified native submission at the end
        // of our blend interval, not authored actor or physical completion.
        if(finishing) {
            p.restoration_forwarded=row.sample.submission.native_result!=0;
            if(!p.restoration_forwarded)p.failed=true;
        }
    }
    row.after=snapshot();row.reach_after=reach(job);row.trajectory_after=trajectory(job);row.restoring=p.restore_only;
    row.properties_after=riding_properties_at(job);
    if(p.count<p.rows.size())p.rows[p.count++]=row;else ++p.dropped;
}
}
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
    value.sequence=++source.sequence;source.latest=value;
}
bool begin(unsigned strength,bool mirrored,bool preserve_trajectory,bool exclude_trajectory,bool authored_channels_only,bool convert_parent) noexcept {
    if(!strength){cancel();return true;}
    if((convert_parent && (!authored_channels_only || !exclude_trajectory)) || (preserve_trajectory && exclude_trajectory) || (strength!=25 && strength!=50 && strength!=100) || enabled() ||
       !native_animation_jobs::level_available())return false;
    const auto admission=snapshot();
    NoBailSkater owner{};if(!no_bail_skater(owner) || !riding(owner,admission,GetTickCount64()))return false;
    auto& p=probe();std::lock_guard lock(p.mutex);
    if(p.pending || !p.sampler.empty() ||
       !native_animation_jobs::start(owner.base,{interested,visit}))return false;
    p.owner=owner;p.started=GetTickCount64();++p.epoch;p.level=0;p.admitted_step=admission.sequence;
    p.elapsed=0;p.strength=static_cast<float>(strength)/100.f;p.mirrored=mirrored;p.preserve_trajectory=preserve_trajectory;p.exclude_trajectory=exclude_trajectory;p.authored_channels_only=authored_channels_only;p.convert_parent=convert_parent;
    p.count=p.drained=0;p.dropped=0;
    p.failed=p.restore_only=p.cancelled=p.restoration_forwarded=false;p.pending=true;
    p.until.store(p.started+1500,std::memory_order_release);
    logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE POSE BEGIN: epoch={} strength={} mirrored={} preserve_trajectory={} exclude_trajectory={} authored_channels_only={} convert_parent={} started={} deadline={} authored_start=10 authored_span=24 wall_limit_ms=1500 admitted_physics_step={} persistent_commit=false.",
        p.epoch,strength,mirrored,preserve_trajectory,exclude_trajectory,authored_channels_only,convert_parent,p.started,p.started+1500,p.admitted_step);
    return true;
}
void cancel() noexcept {
    auto& p=probe();p.until.store(0,std::memory_order_release);
    // Waiting here pairs OFF with any in-flight native submission and release.
    std::lock_guard lock(p.mutex);p.restore_only=true;if(p.pending)p.cancelled=true;
}
void tick() noexcept {
    auto& p=probe();std::array<Row,256> rows{};std::size_t count{};
    std::uint64_t epoch{},at{};unsigned dropped{};float elapsed{};
    bool ended{},failed{},retired{},cancelled{},complete{},expired{},departed{};
    {
        std::lock_guard lock(p.mutex);
        if(!p.pending)return;
        const auto until=p.until.load(std::memory_order_acquire);
        at=GetTickCount64();expired=until && at>until;departed=!native_animation_jobs::level_available();
        ended=!until || expired || departed;
        if(ended)p.until.store(0,std::memory_order_release);
        epoch=p.epoch;dropped=p.dropped;failed=p.failed;retired=p.sampler.empty();
        elapsed=p.elapsed;cancelled=p.cancelled;complete=p.restoration_forwarded && retired && !failed;
        while(p.drained<p.count)rows[count++]=p.rows[p.drained++];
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
            if(value.pose)for(unsigned j=0;j<value.pose->srt.size();++j) {
                const auto& channel=value.pose->srt[j];
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE STANCE TRAJECTORY CHANNEL: epoch={} job={} phase={} srt={} index={} offset={} activity={} value={},{},{},{}.",
                    epoch,row.serial,phase,j,channel.index,channel.offset,channel.activity,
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
            "ARCADE STANCE PARENT FRAME: epoch={} job={} prepared={} converted={} parent_index={} persistent_commit=false.",
            epoch,row.serial,row.sample.parent_prepared,row.sample.parent_converted,row.sample.parent_index);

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
    if(ended)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE POSE END: epoch={} at={} elapsed={} restoration_forwarded={} cancelled={} deadline_expired={} level_departed={} failed={} retired={} dropped={} physical_acceptance=unverified persistent_commit=false.",
        epoch,at,elapsed,complete,cancelled,expired,departed,failed,retired,dropped);
}
}
#endif
