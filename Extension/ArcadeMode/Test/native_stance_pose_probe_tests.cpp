#include "native_animation_root_frame_fixture.h"
#if defined(_WIN32)
#include <Windows.h>
#endif
#include <cstdint>
namespace pose_fixture {inline std::uint64_t original_clock=10000;}
static std::uint64_t pose_probe_test_time() noexcept {return pose_fixture::original_clock;}
#define GetTickCount64 pose_probe_test_time
// Test the actual bounded pose-test controller with native job results supplied
// by a fixture. This does not execute a game clip or establish physical success.
#include "Extension/ArcadeMode/arcade_stance_pose_probe.cpp"
#include "native_bool_pair_commit_tests.h"
#include "arcade_stance_profile_tests.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <limits>
namespace pose_fixture {
using namespace dingosdk;
using namespace dingosdk::arcade_mode::stance_pose_probe;
unsigned checks{},samples{},fault{};
bool mode_on{},owner_available=true,level_active=true,reach_available{};
unsigned property_mode{},commits{},commit_fault{},changed_property{},graph_commits{},graph_fault{};
bool graph_mirrored=true,graph_publishes_property{};
unsigned retention_fault{},live_calls{},live_fault{},reverse_samples{};
std::optional<std::array<bool,5>> explicit_properties;
bool pair_published{},off_during_pair{},profile_support_fixture{};
bool missing_after_retain{},track_retained_properties{},reverse_step_fault{};
unsigned retained_property_reads{},finish_advance_ms{};
bool contacts_started=true,contacts_available=true,retire_contact_during_read{};
std::uint64_t next_contact_reader{},active_contact_reader{};
native_contacts::Snapshot contact_snapshot{};
NoBailSkater local_owner;
native_animation_jobs::Client client;
NativeClipPoseRequest last_request;
native_animation_jobs::Graph graph_job(const native_animation_jobs::Job& job) {
    return {job,{0x120000,0x130000,0x140000,job.native.view,
        {0xcfffa0ab,0x4a181229,0xaba0ffcf,0x184a2912},static_cast<std::uint8_t>(graph_mirrored)},0x150000,job.native.delta};
}
void check(bool value,const char* message) {
    ++checks;if(!value){std::fprintf(stderr,"FAIL pose probe: %s\n",message);std::exit(1);}
}
struct Original final:native_animation_jobs::Submission {
    unsigned calls{};
    NativePoseSubmissionResult finish(void*,native_animation_jobs::Compose) noexcept override {
        ++calls;
        if(finish_advance_ms || (reverse_step_fault && probe().reverse && probe().committed)) {
            original_clock+=finish_advance_ms?finish_advance_ms:1;
            auto& value=observation().latest;++value.sequence;value.at=original_clock;
            if(value.board_contact){value.board_contact->observed_step=value.sequence;value.board_contact->sampled_at=value.at;}
        }
        return {0x90000,false,true};
    }
};
}
namespace dingosdk {
bool no_bail_skater(NoBailSkater& owner) noexcept {owner=pose_fixture::local_owner;return pose_fixture::owner_available;}
}
namespace dingosdk::native_contacts {
bool start(std::uintptr_t base) noexcept {return pose_fixture::contacts_started && base==pose_fixture::local_owner.base;}
std::uint64_t acquire(Listener) noexcept {
    using namespace pose_fixture;
    if(!contacts_available || active_contact_reader)return 0;
    return active_contact_reader=++next_contact_reader;
}
void release(std::uint64_t token) noexcept {
    if(token && token==pose_fixture::active_contact_reader)pose_fixture::active_contact_reader=0;
}
Snapshot riding_support(std::uint64_t token,const NoBailSkater& owner,std::uint64_t) noexcept {
    using namespace pose_fixture;
    if(token!=active_contact_reader || owner!=local_owner)return {};
    if(retire_contact_during_read)arcade_mode::stance_pose_probe::release_contact_reader();
    return contact_snapshot;
}
}
namespace dingosdk::skater_physics {bool available() noexcept {return true;}}
namespace dingosdk::arcade_mode {bool enabled() noexcept {return pose_fixture::mode_on;}}
namespace dingosdk::arcade_mode::stance_jobs {
bool start(std::uintptr_t base,Owner owner) noexcept {
    pose_fixture::check(owner==Owner::diagnostic,"bounded probe selects only diagnostic composition ownership");
    return native_animation_jobs::start(base,stance_pose_probe::animation_client());
}
}
namespace dingosdk::native_animation_jobs {
bool level_available() noexcept {return pose_fixture::level_active;}
bool start(std::uintptr_t base,Client input) noexcept {
    pose_fixture::client=input;return base==pose_fixture::local_owner.base;
}
std::optional<NativeStateFlowMirrorBinding> graph_mirroring(const Graph& graph,
        const std::array<std::uint32_t,4>& guid) noexcept {
    using namespace pose_fixture;
    if(graph_fault==1 || graph.observed.view!=graph.job.native.view || graph.job.owner!=local_owner)return std::nullopt;
    check(guid==std::array<std::uint32_t,4>{0xcfffa0ab,0x4a181229,0xaba0ffcf,0x184a2912},
          "graph handoff selects the independently decoded on-board asset");
    return NativeStateFlowMirrorBinding{graph.observed.controller,graph.observed.asset,graph.observed.child,
        0x160000,0,graph.context,graph.job.native.view,guid,graph_mirrored,false,0x170000};
}
NativeStateFlowMirrorReceipt commit_graph_mirroring(NativeStateFlowMirrorCommit&,const Graph& graph,
        const NativeStateFlowMirrorBinding& binding,std::uint64_t serial,bool target) noexcept {
    using namespace pose_fixture;++graph_commits;
    check(client.interested() && probe().publishing && graph.job.owner==local_owner &&
          graph.job.native.view==0x80000 && serial==probe().commit_serial && target!=graph_mirrored,
          "graph handoff retains exact owner, view, request and explicit observed source");
    NativeStateFlowMirrorReceipt receipt;receipt.serial=serial;receipt.before=binding;
    receipt.attempted=true;receipt.owner_current=graph_fault!=3;
    receipt.graph_and_node_updated=graph_fault==0;receipt.quarantined=graph_fault!=0;
    receipt.after=binding;receipt.after.mirrored=target;
    if(!graph_fault){graph_mirrored=target;if(graph_publishes_property)pair_published=true;}
    return receipt;
}
std::optional<NativePoseRotationPair> read_root_rotations(const Job&,std::uint32_t joint) noexcept {
    using namespace pose_fixture;
    return dingosdk::arcade_mode::fixture_animation_root_rotations(
        explicit_properties && (*explicit_properties)[0],joint);
}
std::optional<NativeBoolObservation> read_occupied_bool(const Job& job,const char* name,const NativePropertyGuid& guid) noexcept {
    using namespace pose_fixture;
    // These expected identities are independent of the diagnostic's table.
    const std::array<BooleanProperty,5> expected{{
    {"Animation/Dingo/Bool.Style.SkaterGoofy",{0xab489c1e,0x3df20423,0x1e9c48ab,0xf23d2304}},
    {"Animation/Dingo/Bool.Anim.Mirrored",{0x7b522e46,0x62e736fa,0x462e527b,0xe762fa36}},
    {"Animation/Dingo/Bool.Anim.BoardBackwards",{0x4b27d366,0x7bd69a2a,0x66d3274b,0xd67b2a9a}},
    {"Animation/Dingo/Bool.Physics.RidingFakie",{0xf9a95db4,0xf765e022,0xb45da9f9,0x65f722e0}},
    {"Animation/Dingo/Bool.Intent.IsRidingSwitch",{0x712f0f68,0x4f037bce,0x680f2f71,0x034fce7b}}
    }};
    const auto found=std::find_if(expected.begin(),expected.end(),
        [&](const auto& property){return std::string_view(property.name)==name && property.guid==guid;});
    check(found!=expected.end(),"riding property names retain exact supported asset identities");
    if(track_retained_properties && ++retained_property_reads>5 &&
       found-expected.begin()==3)return std::nullopt;
    if(explicit_properties)return NativeBoolObservation{(*explicit_properties)[static_cast<std::size_t>(found-expected.begin())],job.native.view};
    if(!property_mode)return std::nullopt;
    bool value=property_mode>=3?(((!pair_published && std::string_view(name)=="Animation/Dingo/Bool.Anim.Mirrored") ||
        std::string_view(name)=="Animation/Dingo/Bool.Anim.BoardBackwards")):std::string_view(name)=="Animation/Dingo/Bool.Anim.Mirrored";
    if(changed_property && static_cast<unsigned>(found-expected.begin())+1==changed_property)value=!value;
    return NativeBoolObservation{value,property_mode==1 || property_mode==3?job.native.view:job.native.view+0x1000};
}
std::optional<NativeFloatObservation> read_occupied_float(const Job& job,const char* name,const NativePropertyGuid& guid) noexcept {
    using namespace pose_fixture;
    const bool left=std::string_view(name)=="Animation/Dingo/Float.IK.Physics.FootToDeck.Left.Reach";
    check(left || std::string_view(name)=="Animation/Dingo/Float.IK.Physics.FootToDeck.Right.Reach",
          "only the authenticated foot-to-deck control pair is observed");
    check(guid==(left?NativePropertyGuid{0x41b56c2b,0x38e0f8a4,0x2b6cb541,0xe038a4f8}:
                       NativePropertyGuid{0xffdff150,0xbbb58a22,0x50f1dfff,0xb5bb228a}),
          "support control names retain exact asset identities");
    if(!reach_available)return std::nullopt;
    return NativeFloatObservation{left?.75f:.25f,job.native.view};
}
NativePoseLiveReflectionResult reflect_original(NativePoseLiveReflection&,const Job& job,Submission& submission,
        const char* name,const NativePropertyGuid& guid,std::uint16_t compartment,NativePoseParentPolicy policy) noexcept {
    using namespace pose_fixture;++live_calls;
    check(policy==probe().actuator.pose_owner.parent_policy(),"retention uses the owned parent policy");
    check(job.owner==local_owner && job.native.view==0x80000 && compartment==6 &&
          std::string_view(name)=="Animation/Dingo/BoardBackwards_Config" &&
          guid==NativePropertyGuid{0x40416a72,0xd2732219,0x726a4140,0x73d21922},
          "live handoff retains the exact local job and existing configuration");
    NativePoseLiveReflectionResult result;result.submission=submission.finish();
    result.prepared=live_fault!=1;result.mirrored=live_fault!=2;
    result.parent_policy=policy;
    result.parent_converted=(policy==NativePoseParentPolicy::convert)!=(live_fault==3);
    result.submission.composed=live_fault!=4;result.submission.source_current_after_return=live_fault!=5;
    result.retired=live_fault!=6;
    if(live_fault==7)mode_on=true;
    if(live_fault==8)changed_property=1;
    if(live_fault==9) {
        ++original_clock;auto& value=observation().latest;++value.sequence;value.at=original_clock;
        if(value.board_contact){value.board_contact->observed_step=value.sequence;value.board_contact->sampled_at=value.at;}
    }
    if(missing_after_retain){track_retained_properties=true;retained_property_reads=0;}
    return result;
}
NativeClipPoseResult sample_clip(NativeClipPoseSampler&,const Job& job,Submission& submission,
                                const char* name,const NativeClipPoseRequest& request,const char* parent_config_name) noexcept {
    using namespace pose_fixture;
    ++samples;last_request=request;
    check((!parent_config_name && request.parent_guid==std::array<std::uint32_t,4>{}) ||
          (parent_config_name && std::string_view(parent_config_name)=="Animation/Dingo/BoardBackwards_Config" &&
           request.parent_guid==std::array<std::uint32_t,4>{0x40416a72,0xd2732219,0x726a4140,0x73d21922}),
          "optional conversion keeps the exact existing native configuration identity");
    check(std::string_view(name)=="Animation/Dingo/c_proto_onb_setup_switch_low_into_from_push_mongo_01",
          "only the selected existing clip is requested");
    check(job.owner==local_owner && request.lookup_compartment==6 && request.weight>0 && request.weight<=1 && request.start>=10 && (request.start<34 || (request.start==34 && request.hold_sample)),
          "pose operation remains bound to the selected owner and authored range");
    NativeClipPoseResult result;
    result.submission=submission.finish();result.submission.composed=fault!=1;
    result.submission.source_current_after_return=fault!=2;
    result.constructed=result.tagless=true;result.advanced=!request.hold_sample && fault!=3;result.retired=fault!=4;
    result.held=request.hold_sample;
    result.parent_prepared=parent_config_name && fault!=5;result.parent_converted=parent_config_name && fault!=6;
    result.before=request.start;result.after=request.start+(request.hold_sample?0:job.native.delta);
    if(request.end_tick)result.after=std::min(result.after,*request.end_tick);
    if(fault==7 && request.hold_sample){result.held=false;result.advanced=true;result.after+=job.native.delta;}
    if(fault==8 && request.hold_sample)probe().until.store(0);
    if(request.hold_sample) {
        if(fault==9)observation().latest.state=200;
        if(fault==10)observation().latest.known=false;
        if(fault==11)++observation().latest.owner.entity;
        if(fault==12)changed_property=1;
        if(fault==13)changed_property=4;
        if(fault==14)changed_property=5;
        if(fault==15)std::swap(observation().latest.left,observation().latest.right);
        if(fault==16)mode_on=true;
        if(fault==17){++observation().latest.sequence;observation().latest.at=GetTickCount64();}
    }
    return result;
}
ReflectedClipResult sample_clip_from_reflected_original(NativeClipPoseSampler& sampler,NativePoseLiveReflection&,
        const Job& job,Submission& submission,const char* name,const NativeClipPoseRequest& request,
        const char* parent,const NativePropertyGuid& source_guid,NativePoseParentPolicy policy) noexcept {
    using namespace pose_fixture;++reverse_samples;
    check(policy==probe().actuator.pose_owner.parent_policy(),"return preserves its exact owned parent policy");
    check(source_guid==NativePropertyGuid{0x40416a72,0xd2732219,0x726a4140,0x73d21922} &&
          request.mirrored==probe().profile->clip_mirrored() &&
          (request.parent_guid!=NativePropertyGuid{})==probe().profile->clip_parent_conversion(),
          "return keeps source conversion independent of the mirrored destination parent");
    check(parent && std::string_view(parent)=="Animation/Dingo/BoardBackwards_Config",
          "inherited destination does not remove the reflected source configuration");
    ReflectedClipResult result;
    result.clip=sample_clip(sampler,job,submission,name,request,request.parent_guid==NativePropertyGuid{}?nullptr:parent);
    result.source.prepared=result.source.mirrored=result.source.retired=true;
    result.source.parent_policy=policy;result.source.parent_converted=policy==NativePoseParentPolicy::convert;
    result.source.submission=result.clip.submission;
    return result;
}
NativeBoolPairCommitReceipt retain_bool_pair(NativeBoolPairCommit& publisher,const Job& job,
        const std::array<const char*,2>& names,const std::array<NativeBoolChange,2>& changes,
        std::uint64_t serial) noexcept {
    using namespace pose_fixture;++commits;
    namespace pair=arcade_mode::native_bool_pair_commit_test;
    check(job.owner==local_owner && job.native.view==0x80000 && serial==probe().commit_serial &&
          graph_commits==1 && pair_published && probe().publishing,
          "retention follows the exact successful graph operation within its owned callback");
    check(std::string_view(names[0])=="Animation/Dingo/Bool.Anim.Mirrored" &&
          std::string_view(names[1])=="Animation/Dingo/Bool.Anim.BoardBackwards" &&
          (!explicit_properties || changes[0].source==(*explicit_properties)[1]) &&
          changes[0].source==changes[0].target && changes[1].source==changes[1].target,
          "graph-owned target selects explicit read-only pair verification");
    auto memory=pair::fixture(false,true);bool owned=retention_fault!=1;pair::Calls calls{memory,owned};
    for(unsigned i=0;i<2;++i)memory.put(pair::descriptors[i]-pair::c::asset_guid_prefix,changes[i].guid);
    if(retention_fault==2)memory.put(pair::page+5,std::uint8_t{1});
    if(retention_fault==4)memory.put(pair::view+pair::n::view_pages,std::uintptr_t{});
    const auto receipt=publisher.retain([&](auto at,auto& value){return memory.read(at,value);},calls,
        [&]{return owned && client.interested();},[&](std::size_t i) {
            if(retention_fault==3 && i==1)probe().until.store(0);
            return pair::descriptors[i];
        },pair::base,pair::view,serial,changes);
    check(!calls.count && !receipt.attempted() && !receipt.properties[0].published && !receipt.properties[1].published,
          "actual retention algorithm performs no setter and invents no publication");
    return receipt;
}
NativeBoolPairCommitReceipt commit_bool_pair(NativeBoolPairCommit& publisher,const Job& job,
        const std::array<const char*,2>& names,const std::array<NativeBoolChange,2>& changes,
        std::uint64_t serial) noexcept {
    using namespace pose_fixture;
    ++commits;
    check(job.owner==local_owner && job.native.view==0x80000 && serial==probe().commit_serial,
          "paired publication retains the exact native job owner and transaction serial");
    check(std::string_view(names[0])=="Animation/Dingo/Bool.Anim.Mirrored" &&
          std::string_view(names[1])=="Animation/Dingo/Bool.Anim.BoardBackwards" &&
          changes[0].source!=changes[0].target &&
          (changes[1].source!=changes[1].target)==probe().round_trip,
          "paired candidate changes both conventions; legacy diagnostic retains its board property");
    if(off_during_pair) {
        // Execute the real paired-publication algorithm against the existing
        // memory fixture. OFF arrives after the first native setter, before
        // its readback and invariant check; no successful result is synthesized.
        namespace pair=arcade_mode::native_bool_pair_commit_test;
        auto memory=pair::fixture(true,true);bool owned=true;
        for(unsigned i=0;i<2;++i)memory.put(pair::descriptors[i]-pair::c::asset_guid_prefix,changes[i].guid);
        struct Calls:pair::Calls {
            std::uintptr_t publish(std::uintptr_t secondary,std::uintptr_t view,bool target) {
                const auto cell=pair::Calls::publish(secondary,view,target);
                if(count==1)probe().until.store(0);
                return cell;
            }
        } calls{{memory,owned}};
        calls.fault=commit_fault==2?3u:0u;
        const auto receipt=publisher.publish([&](auto at,auto& value){return memory.read(at,value);},calls,
            [&]{return owned && client.interested();},[](std::size_t i){return pair::descriptors[i];},
            pair::base,pair::view,serial,changes);
        check(calls.count==1 && receipt.complete==(commit_fault==0) &&
              receipt.quarantined==(commit_fault==2),
              "OFF preserves an owned pair, but actual native owner loss still stops and quarantines it");
        pair_published=receipt.complete;
        if(explicit_properties && receipt.complete) {
        (*explicit_properties)[1]=changes[0].target;(*explicit_properties)[2]=changes[1].target;
    }
        return receipt;
    }
    NativeBoolPairCommitReceipt receipt;receipt.serial=serial;receipt.prepared=true;receipt.owner_current=true;
    receipt.complete=commit_fault==0;receipt.quarantined=commit_fault==2;
    receipt.retained[1]=true;receipt.target_verified={receipt.complete,receipt.complete};
    receipt.properties[0].attempted=commit_fault!=1;
    receipt.properties[0].published=receipt.complete || commit_fault==2;
    pair_published=receipt.complete;
    if(explicit_properties && receipt.complete) {
        (*explicit_properties)[1]=changes[0].target;(*explicit_properties)[2]=changes[1].target;
    }
    return receipt;
}
}
namespace dingosdk::logging {
bool enabled(Level) noexcept{return false;}
void write(Level,Context,Channel,std::string_view) noexcept{}
void write(Level,Channel,std::string_view) noexcept{}
}
// The callback itself reads real fixture rigid bodies. Supply the separately
// tested native root-reader boundary explicitly; this is not a game receipt.
static void observe_fixture_physics(const dingosdk::NoBailSkater& owner,float seconds,bool flag) {
    using namespace pose_fixture;
    observe_physics(owner,seconds,flag);
    auto& cache=observation();std::lock_guard lock(cache.mutex);
    cache.latest.animation_root_frame=dingosdk::arcade_mode::fixture_animation_root_frame(
        explicit_properties && (*explicit_properties)[0]);
    auto& root=*cache.latest.animation_root_frame;
    root.evaluated=root.calibrated=root.local_root=root.calibration=
        std::array<float,16>{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    if(profile_support_fixture) {
        dingosdk::arcade_mode::StanceBoardContactObservation support;
        support.owner=owner;support.observed_step=cache.latest.sequence;support.sampled_at=cache.latest.at;
        support.contact_serial=support.source_serial=cache.latest.sequence;support.surface_count=1;
        cache.latest.board_contact=support;
    }
    // The push reader has its own owner/fingerprint tests. Supply its
    // result at the original-physics boundary, separate from the rig target.
    dingosdk::NativePushFrame push;
    push.board_axis=push.push_axis=cache.latest.axis;push.direction_sign=1;
    cache.latest.push_frame=push;
    // Synthetic result of the separately tested action reader, cached with
    // this original physics step. No game action is executed by this fixture.
    cache.latest.actions=dingosdk::NativeRidingActions{0x81000,0x7ffb8,0x82000,0x80000,
        {false,false,0x80000},{false,true,0}};
}
int main() {
    using namespace pose_fixture;
    checks+=dingosdk::arcade_mode::stance_profile_test::run();
    namespace state=dingosdk::game::build::v20260929::skater_state;
    namespace body=dingosdk::game::build::v20260929::skater_body;
    namespace stance=dingosdk::game::build::v20260929::arcade_stance;
    std::vector<unsigned char> core(0x650),context(0x1500),rig(dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target+sizeof(NativeRidingPose::Transform)),rig_physics(0x30),
        rig_bodies(26*state::physics_body_size),holder(0x20),board_physics(0x30),board_bodies(9*state::physics_body_size);
    const auto address=[](auto& bytes){return reinterpret_cast<std::uintptr_t>(bytes.data());};
    const auto put=[](auto& bytes,std::size_t at,const auto& value){std::memcpy(bytes.data()+at,&value,sizeof(value));};
    local_owner={0x140000000,0x20000,address(core),address(context),address(rig)};
    put(context,stance::physics_state,std::uint32_t{100});
    put(rig,state::rig_physics_offset,address(rig_physics));put(rig_physics,0,local_owner.base+state::rig_physics_vtable);
    put(rig_physics,state::physics_bodies_offset,address(rig_bodies));put(rig_bodies,0,state::rig_body_count);
    put(core,state::board_holder_offset,address(holder));put(holder,state::board_physics_offset,address(board_physics));
    put(board_physics,0,local_owner.base+state::board_physics_vtable);
    put(board_physics,state::physics_bodies_offset,address(board_bodies));put(board_bodies,0,state::board_body_count);
    const auto pose=[&](auto& pool,std::uintptr_t physical_owner,unsigned index,float z) {
        NativeRidingPose::Transform transform{};transform[0]=transform[5]=transform[10]=transform[15]=1;transform[14]=z;
        put(pool,index*state::physics_body_size+state::body_owner_offset,physical_owner);
        put(pool,index*state::physics_body_size+body::body_transform_offset,transform);
    };
    pose(rig_bodies,address(rig_physics),16,.3f);pose(rig_bodies,address(rig_physics),20,-.3f);
    pose(rig_bodies,address(rig_physics),23,0);pose(board_bodies,address(board_physics),8,0);
    put(board_bodies,state::body_owner_offset,address(board_physics));
    put(board_bodies,state::body_velocity_offset,std::array<float,3>{0,0,4});
    NativeRidingPose::Transform target{};target[0]=target[5]=target[10]=target[15]=1;
    put(rig,dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target,target);
    const auto physical_target=physical(local_owner);
    check(physical_target.known && physical_target.motion_target==target,
          "original physical observation retains the independent native motion target");
    check(physical_target.known && !physical_target.foot_targets,
          "unavailable evaluated foot targets remain explicit without losing rigid-body observations");
    target[0]=std::numeric_limits<float>::quiet_NaN();
    put(rig,dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target,target);
    const auto unknown_target=physical(local_owner);
    check(unknown_target.known && !unknown_target.motion_target,
          "invalid motion target cannot erase rigid-body observations or become a frame");
    native_animation_jobs::Job reach_job;reach_job.native.view=0x80000;
    check(!reach(reach_job).left && !reach(reach_job).right,"absent support controls remain explicitly unknown");
    reach_available=true;
    const auto known_reach=reach(reach_job);
    check(known_reach.left && known_reach.right && known_reach.left->value==.75f &&
          known_reach.right->value==.25f && known_reach.left->view==reach_job.native.view,
          "support observations preserve values and their supplying view");
    reach_available=false;
    for(property_mode=0;property_mode<3;++property_mode) {
        const auto properties=riding_properties_at(reach_job);
        for(std::size_t i=0;i<properties.size();++i) {
            check(properties[i].has_value()==(property_mode!=0),"absent Boolean properties remain unknown");
            if(properties[i]) {
                check(properties[i]->value==(i==1),"false occupied values are retained");
                check(properties[i]->view==reach_job.native.view+(property_mode==2?0x1000:0),
                      "inherited or foreign views remain explicit without becoming local commitment");
            }
        }
    }
    property_mode=0;
    // The actual observer borrows a contact's original clock, never a pose-job
    // clock. Its token is separate from every other contact service consumer.
    for(unsigned hz:{30u,60u,120u}) {
        const float seconds=1.f/static_cast<float>(hz);
        observe_fixture_physics(local_owner,seconds,false);
        check(begin(100,false,false,true,true,true,true),"contact observer admits the frozen endpoint recipe");
        const auto token=contact_reader.load();
        check(token && token==active_contact_reader,"bounded diagnostic acquires its own contact reader");
        contact_snapshot={};contact_snapshot.owner=local_owner;contact_snapshot.source=native_contacts::Source::board;
        contact_snapshot.serial=contact_snapshot.source_serial=19;contact_snapshot.sampled_at=GetTickCount64();
        contact_snapshot.physics_thread=GetCurrentThreadId();contact_snapshot.seconds=seconds;
        contact_snapshot.state=contact_snapshot.state_after=100;contact_snapshot.valid=contact_snapshot.after_valid=true;
        contact_snapshot.count=1;auto& hit=contact_snapshot.contacts[0];
        hit.identity_valid=hit.static_body=hit.categories_known=true;hit.bone=1;hit.normal={0,1,0};
        observe_fixture_physics(local_owner,seconds,false);const auto observed=snapshot();
        check(observed.board_contact && observed.contact_reader==token &&
              observed.board_contact->contact_serial==19 && observed.board_contact->observed_step==observed.sequence &&
              observed.board_contact->sampled_at==contact_snapshot.sampled_at,
              "actual callback joins board contact to its exact original physical step");
        ++contact_snapshot.owner.entity;observe_fixture_physics(local_owner,seconds,false);
        check(!snapshot().board_contact,"foreign contact receipt remains unavailable");
        contact_snapshot.owner=local_owner;retire_contact_during_read=true;observe_fixture_physics(local_owner,seconds,false);
        check(!snapshot().board_contact && !contact_reader.load(),"late retired-reader receipt is rejected");
        retire_contact_during_read=false;cancel();tick();
        check(!active_contact_reader,"OFF releases only this diagnostic subscription");
    }
    for(unsigned stop=0;stop<2;++stop) {
        observe_fixture_physics(local_owner,1.f/60.f,false);
        check(begin(100,false,false,true,true,true,true),"contact cleanup fixture admits one bounded owner");
        const auto token=active_contact_reader;
        native_contacts::release(token+1);
        check(active_contact_reader==token,"another token cannot release the active contact reader");
        if(stop==0)probe().until.store(GetTickCount64()-1);
        else level_active=false;
        tick();level_active=true;
        check(!active_contact_reader && !contact_reader.load() && !probe().pending,
              "deadline and level departure retire contact ownership without another pose job");
    }
    contact_snapshot={};
    for(unsigned service_fault=0;service_fault<2;++service_fault) {
        contacts_started=service_fault!=0;contacts_available=service_fault!=1;
        observe_fixture_physics(local_owner,1.f/60.f,false);
        check(!begin(100,false,false,true,true,true,true) && !active_contact_reader && !probe().pending,
              "missing contact service or exhausted readers cannot admit endpoint work");
    }
    contacts_started=contacts_available=true;
    for(float delta:{.5f,1.f,2.f})for(bool mirrored:{false,true})for(unsigned channel_profile:{0u,1u,2u})for(bool authored_channels_only:{false,true})for(bool convert_parent:{false,true}) {
        if(convert_parent && (channel_profile!=2 || !authored_channels_only))continue;
        const bool preserve_trajectory=channel_profile==1,exclude_trajectory=channel_profile==2;
        samples=0;fault=0;
        observe_fixture_physics(local_owner,1.f/60.f,false);
        check(begin(100,mirrored,preserve_trajectory,exclude_trajectory,authored_channels_only,convert_parent) && client.interested(),"explicit valid diagnostic acquires one bounded request");
        check(!begin(25,false),"pending pose work cannot be replaced or extended");
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0,0,0,delta},1,1};
        {
            Original original;job.native.delta=0;client.visit(job,original);job.native.delta=delta;
            check(!samples && !probe().restore_only && original.calls==1,
                  "zero native delta preserves the request without animation advancement");
        }
        for(unsigned frame=0;frame<64;++frame) {
            observe_fixture_physics(local_owner,1.f/60.f,false);
            Original original;client.visit(job,original);++job.serial;
            check(original.calls==1,"every diagnostic frame forwards one original native submission");
            if(probe().restore_only)break;
        }
        check(samples && probe().restore_only && probe().restoration_forwarded && !probe().failed && last_request.mirrored==mirrored && last_request.preserve_trajectory==preserve_trajectory && last_request.exclude_trajectory==exclude_trajectory && last_request.authored_channels_only==authored_channels_only &&
              (last_request.parent_guid!=std::array<std::uint32_t,4>{})==convert_parent,
              "native phase reaches the original-graph restoration tail for either mirrored direction");
        const auto count=samples;
        for(unsigned i=0;i<3;++i) {Original original;client.visit(job,original);++job.serial;}
        check(samples==count,"passive tail never constructs another clip");
        cancel();tick();check(!client.interested() && !probe().pending,"explicit stop drains and permits a later request");
    }
    for(bool excluded:{false,true})for(bool authored:{false,true}) {
        if(excluded && authored)continue;
        check(!begin(100,false,false,excluded,authored,true),"conversion requires the authored-only trajectory-excluded profile");
    }
    for(unsigned conversion_fault:{5u,6u}) {
        samples=0;fault=conversion_fault;observe_fixture_physics(local_owner,1.f/60.f,false);
        check(begin(100,false,false,true,true,true),"explicit conversion starts one diagnostic");
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0,0,0,1.f},1,1};
        observe_fixture_physics(local_owner,1.f/60.f,false);Original original;client.visit(job,original);
        check(samples==1 && original.calls==1 && probe().failed && probe().restore_only,
              "missing configuration or conversion cannot masquerade as a successful clip");
        Original later;client.visit(job,later);check(samples==1 && later.calls==1,"conversion failure only forwards the original tail");
        cancel();tick();
    }
    fault=0;
    check(!begin(100,false,true,true),"conflicting trajectory profiles cannot acquire a diagnostic");
    for(unsigned variant=0;variant<10;++variant) {
        samples=0;fault=0;mode_on=false;level_active=true;owner_available=true;
        put(context,stance::physics_state,std::uint32_t{100});
        observe_fixture_physics(local_owner,1.f/60.f,false);
        check(begin(25,false),"negative begins one bounded request");
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0,0,0,1.f},1,1};
        if(variant<4)fault=variant+1;
        if(variant==4)++job.owner.entity;
        if(variant==5)put(context,stance::physics_state,std::uint32_t{602});
        if(variant==6)mode_on=true;
        if(variant==7)job.native.delta=3.f;
        if(variant==8)job.native.delta=std::numeric_limits<float>::quiet_NaN();
        if(variant==9)probe().level=2;
        observe_fixture_physics(local_owner,1.f/60.f,false);
        Original original;client.visit(job,original);
        check(probe().failed && probe().restore_only && !probe().restoration_forwarded && original.calls==1,
              "uncommitted, unretired, stale, changed-owner, bail, conflict and invalid-delta results restore the native path");
        const auto count=samples;Original later;client.visit(job,later);
        check(samples==count,"failure cannot retry native animation on a later poll");
        mode_on=false;cancel();tick();
    }
    put(context,stance::physics_state,std::uint32_t{100});
    for(unsigned strength:{1u,24u,26u,49u,51u,99u,101u})
        check(!begin(strength,false),"unknown strengths cannot create an arbitrary animation experiment");
    observe_fixture_physics(local_owner,1.f/60.f,false);
    observation().latest.at=GetTickCount64()-101;
    check(!begin(25,false),"stale physics cannot admit a native pose request");
    observe_fixture_physics(local_owner,1.f/60.f,true);
    check(!begin(25,false),"wipeout observation invalidates admission");
    observe_fixture_physics(local_owner,0.f,false);
    check(!begin(25,false),"invalid original physics clock invalidates admission");
    observe_fixture_physics(local_owner,1.f/60.f,false);
    check(begin(25,false),"fresh original physics permits admission");
    observe_fixture_physics(local_owner,1.f/60.f,false);
    {native_animation_jobs::Job first{local_owner,{0,0,0,0,0,0,0,1.f},1,1};Original forward;client.visit(first,forward);}
    observation().latest.at=GetTickCount64()-101;
    native_animation_jobs::Job stale{local_owner,{0,0,0,0,0,0,0,1.f},1,1};
    Original original;client.visit(stale,original);
    check(probe().failed && probe().restore_only && original.calls==1,"stale physics during playback restores the original graph");
    cancel();tick();
    observe_fixture_physics(local_owner,1.f/60.f,false);fault=0;
    check(begin(25,false),"partial trajectory fixture starts one owned native window");
    observe_fixture_physics(local_owner,1.f/60.f,false);
    native_animation_jobs::Job partial{local_owner,{0,0,0,0,0,0,0,2.f},1,1};
    for(unsigned i=0;i<3;++i) {Original forward;client.visit(partial,forward);++partial.serial;}
    check(probe().elapsed==6.f && !probe().restoration_forwarded,
          "three successful jobs do not certify the authored trajectory or restoration tail");
    cancel();tick();
    check(probe().cancelled && !probe().restoration_forwarded && !probe().pending,
          "an early cancelled END remains distinct from completed animation");
    // S17: admission source age93ms; first job sees the same source at104ms.
    // The next original physics observation follows that job. No clip has run.
    for(unsigned hz:{30u,60u,120u})for(bool mirrored:{false,true}) {
        samples=0;fault=0;observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
        observation().latest.at=GetTickCount64()-93;
        check(begin(100,mirrored),"fresh S17 source admits the bounded request");
        const auto deadline=probe().until.load();const auto admitted=probe().admitted_step;
        observation().latest.at=GetTickCount64()-104;
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0,0,0,2.f},1,1};
        for(unsigned i=0;i<3;++i) {
            Original forward;client.visit(job,forward);++job.serial;
            check(forward.calls==1 && !samples && !probe().failed && !probe().restore_only &&
                  probe().elapsed==0 && probe().until.load()==deadline && probe().admitted_step==admitted &&
                  probe().rows[probe().count-1].waiting_physics,
                  "waiting for the first fresh original step neither samples nor renews the deadline");
        }
        observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
        {Original forward;client.visit(job,forward);++job.serial;
         check(samples==1 && probe().elapsed==2.f && !probe().failed && last_request.mirrored==mirrored &&
               last_request.start==10.f && forward.calls==1,"a fresh successor starts exactly once at the original authored phase");}
        observation().latest.at=GetTickCount64()-101;
        {Original forward;client.visit(job,forward);
         check(samples==1 && probe().failed && probe().restore_only && forward.calls==1,
               "stale physics after native execution still cancels without retry");}
        cancel();tick();
    }
    for(unsigned stop=0;stop<3;++stop) {
        samples=0;observe_fixture_physics(local_owner,1.f/60.f,false);check(begin(100,true),"waiting cancellation fixture");
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0,0,0,2.f},1,1};
        {Original forward;client.visit(job,forward);check(!samples && !probe().failed,"same admitted physics step cannot start a clip");}
        if(stop==0)cancel();
        if(stop==1)probe().until.store(GetTickCount64()-1);
        if(stop==2){observe_fixture_physics(local_owner,1.f/60.f,true);Original forward;client.visit(job,forward);
            check(probe().failed && probe().restore_only,"wipeout during pre-execution wait refuses the trajectory");cancel();}
        tick();check(!samples && !client.interested() && !probe().pending && !probe().restoration_forwarded,
                     "OFF, deadline and wipeout cannot convert a waiting request into completed animation");
    }
    for(unsigned hz:{30u,60u,120u})for(unsigned variant=0;variant<48;++variant) {
        if(variant==27 && hz!=120)continue;
        mode_on=false;off_during_pair=false;property_mode=3;changed_property=0;pair_published=false;commits=0;
        graph_commits=graph_fault=0;graph_publishes_property=variant>=43;retention_fault=variant>=43?variant-43:0;graph_mirrored=variant!=28;probe().commit_quarantined=false;
        probe().actuator.properties={};probe().actuator.graph={};probe().actuator.quarantined=false;commit_fault=variant==27?2:(variant==10?1:0);fault=0;
        pose(rig_bodies,address(rig_physics),16,.3f);pose(rig_bodies,address(rig_physics),20,-.3f);
        observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
        check(begin(100,false,false,true,true,true,true),"captured Regular endpoint experiment starts");
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0x80000,0,0,60.f/static_cast<float>(hz)},1,1};
        // Name the view explicitly; the aggregate above retains the native argument layout.
        job.native.view=0x80000;
        if(variant==32) {
            graph_fault=1;client.graph(graph_job(job));
            observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
            const auto before_samples=samples;Original waiting;client.visit(job,waiting);++job.serial;
            check(!probe().graph_source_known && !graph_commits && samples==before_samples && !probe().elapsed,
                  "unsupported source graph cannot start a physical clip or publish a stance");
            graph_fault=0;
        }
        client.graph(graph_job(job));
        check(probe().graph_source_known && !graph_commits,"capture the graph source before any native trajectory");
        while(probe().elapsed<24.f && !probe().restore_only) {
            observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
            Original forward;client.visit(job,forward);++job.serial;
            check(forward.calls==1 && !commits,"advancement alone never commits native stance");
        }
        check(probe().elapsed==24.f && probe().endpoint_returned_at && !probe().failed,
              "the native endpoint is actually reached before holding");
        probe().endpoint_returned_at=GetTickCount64()-80;
        pose(rig_bodies,address(rig_physics),16,-.3f);pose(rig_bodies,address(rig_physics),20,.3f);
        observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
        observation().latest.at=GetTickCount64()-60;
        if(variant==1)std::swap(observation().latest.left,observation().latest.right);
        if(variant==2)observation().latest.axis[2]=-1;
        if(variant==3)observation().latest.up[1]=-1;
        if(variant==4)observation().latest.velocity[2]=5;
        if(variant==5)observation().latest.left[1]=.2f;
        if(variant==6)property_mode=4;
        if(variant==7)fault=7;
        if(variant==8)observation().latest.sequence=probe().endpoint_source_step;
        if(variant==11)fault=8;
        if(variant==12)job.native.view+=0x1000;
        if(variant==13)++job.owner.entity;
        if(variant==14)observation().latest.state=200;
        if(variant==15)mode_on=true;
        if(variant==16)++job.level_epoch;
        {Original forward;client.visit(job,forward);++job.serial;
         check(!commits && forward.calls==1,"first physical witness cannot satisfy persistence");}
        for(unsigned duplicate=0;duplicate<3;++duplicate) {
            Original forward;client.visit(job,forward);++job.serial;
            check(!commits,"duplicate original physics cannot advance the commit boundary");
        }
        const auto first_witness=observation().latest;
        if(variant!=9) {
            ++observation().latest.sequence;observation().latest.at=GetTickCount64();
        }
        // Inject cancellation during the native submission, after its original
        // entry checks and after the physical witness has already settled.
        if(variant>=17 && variant<=25)fault=variant-8;
        off_during_pair=variant==26 || variant==27;
        {Original forward;client.visit(job,forward);++job.serial;
         check(!commits && !graph_commits,"pose endpoint only queues graph handoff; it cannot publish stance");
         auto graph=graph_job(job);
         if(variant==29)graph.observed.view+=8;
         if(variant==30)graph.observed.controller+=8;
         if(variant==31)graph_mirrored=!graph_mirrored;
         if(variant==32)graph_fault=1;
         if(variant==33)graph_fault=2;
         if(variant==34)graph_fault=3;
         if(variant==35)cancel();
         if(variant==36)probe().until.store(GetTickCount64()-1);
         if(variant==37)++graph.job.owner.entity;
         if(variant==38)++graph.job.level_epoch;
         if(variant==39)graph.delta=0;
         if(variant==40)graph.delta=std::numeric_limits<float>::quiet_NaN();
         if(variant==41)std::swap(observation().latest.left,observation().latest.right);
         if(variant==42)observation().latest.at=GetTickCount64()-101;
         client.graph(graph);
         const bool attempted=variant==0 || variant==25 || variant==26 || variant==10 || variant==27 || variant==28 || variant>=43;
         check(commits==(attempted?1u:0u),"only fresh coherent persistent physical exchange can request the setters");
         check(probe().committed==(variant==0 || variant==25 || variant==26 || variant==28 || variant==43 || variant==46),"a refused pair never becomes a commitment receipt");
         if(variant==30 || variant==31 || variant==32)
             check(probe().failed && probe().restore_only && !probe().graph_pending,
                   "changed or unsupported local graph cancels a queued handoff immediately");
         if(variant==29)check(!probe().graphs[probe().graph_count-1].local_view && !graph_commits,
              "foreign on-board graph is retained explicitly without native mutation");
         if(variant==33 || variant==34)check(graph_commits==1 && !commits && probe().commit_quarantined,
              "partial graph propagation or owner loss refuses property publication and quarantines");
         if(variant>=29 && variant<=42 && variant!=33 && variant!=34)check(!graph_commits,
              "cancelled, stale or unsupported graph handoff never invokes the native setter");
         if(variant==10 || variant==44 || variant==45 || variant==47)check(probe().commit_quarantined,"graph propagation followed by refused property publication stays quarantined");}
        if(variant==0 || variant==25 || variant==28 || variant==43) {
            client.graph(graph_job(job));check(graph_commits==1,"duplicate graph evaluation cannot repeat the original request");
            Original forward;client.visit(job,forward);++job.serial;
            check(commits==1 && forward.calls==1 && probe().restoration_forwarded,
                  "a committed endpoint releases to one unmodified native submission without republishing");
        }
        if(variant==26 || variant==46)check(!client.interested() && probe().committed && !probe().commit_quarantined,
            "OFF becomes effective after the complete native pair without retaining composition ownership");
        check(first_witness.sequence<=observation().latest.sequence,"fixture preserves source step direction");
        mode_on=false;cancel();tick();
        if(variant==27) {
            check(probe().commit_quarantined && probe().failed && !probe().committed,
                  "a partial native pair remains an explicit failed quarantined transaction");
            observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
            check(!begin(100,false,false,true,true,true,true),"a quarantined pair cannot acquire another native experiment");
        }
    }
    // Exercise the tail callback with the preceding graph/native pair boundary
    // supplied by a fixture. The full boundary is covered above; these cases
    // isolate live original ownership, bounded duration and restoration.
    for(unsigned hz:{30u,60u,120u})for(unsigned variant=0;variant<20;++variant) {
        mode_on=false;level_active=true;property_mode=3;changed_property=0;pair_published=false;
        live_calls=live_fault=0;probe().actuator.properties={};probe().actuator.graph={};probe().actuator.quarantined=false;probe().commit_quarantined=false;
        pose(rig_bodies,address(rig_physics),16,.3f);pose(rig_bodies,address(rig_physics),20,-.3f);
        observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
        check(!begin(100,false,false,true,true,true,false,true),"live tail cannot bypass endpoint admission");
        check(begin(100,false,false,true,true,true,true,true),"explicit live original candidate starts");
        probe().source=snapshot();probe().source_view=0x80000;
        probe().committed=true;probe().restore_only=true;probe().elapsed=24;probe().level=1;pair_published=true;
        std::swap(observation().latest.left,observation().latest.right);++observation().latest.sequence;
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0x80000,0,0,60.f/static_cast<float>(hz)},1,1};
        job.native.view=0x80000;
        graph_mirrored=false;
        const auto source_graph=graph_job(job);
        NativeStateFlowMirrorReceipt owner_commit;owner_commit.serial=probe().commit_serial;
        owner_commit.before=*native_animation_jobs::graph_mirroring(source_graph,onboard_graph_guid);
        owner_commit.after=owner_commit.before;owner_commit.after.mirrored=true;
        owner_commit.attempted=owner_commit.owner_current=owner_commit.graph_and_node_updated=true;
        check(probe().actuator.pose_owner.adopt(job,owner_commit,observation().latest.sequence,
              observation().latest.at,GetTickCount64()),"tail fixture adopts the actual committed graph/evaluation distinction");
        graph_mirrored=true;
        if(variant==1)mode_on=true;
        if(variant==2)++job.owner.entity;
        if(variant==3)++job.native.view;
        if(variant==4)++job.level_epoch;
        if(variant==5)observation().latest.at=GetTickCount64()-101;
        if(variant==6)observation().latest.state=200;
        if(variant==7)observation().latest.up[1]=-1;
        if(variant==8)changed_property=1;
        if(variant==9)job.native.delta=0;
        if(variant==10)std::swap(observation().latest.left,observation().latest.right);
        if(variant>=11 && variant<=18)live_fault=variant-10;
        if(variant==19)job.native.delta=std::numeric_limits<float>::quiet_NaN();
        for(unsigned step=0;step<64 && !probe().restoration_forwarded;++step) {
            client.graph(graph_job(job));
            Original forward;client.visit(job,forward);++job.serial;
            check(forward.calls==1,"every live tail or restoration forwards one original submission");
            if(variant && probe().failed) {
                mode_on=false;Original restore;client.visit(job,restore);++job.serial;
                check(restore.calls==1,"failed live tail returns to the original submission");
            }
        }
        check(probe().restoration_forwarded && (variant?probe().failed:!probe().failed),
              "live tail always ends at restoration and never hides refusal");
        check(live_calls==(variant?(variant>=11 && variant<=18?1u:0u):hz/5),
              "fresh physical target admits only a fixed 12 native-tick live tail");
        if(!variant)check(probe().live_elapsed==12.f,"30/60/120Hz use the same native duration");
        mode_on=false;changed_property=0;cancel();tick();
    }
    using namespace dingosdk::arcade_mode;
    // S35 entered before a fresh graph observation. The old Regular-only
    // fallback cancelled Goofy while the explicit source profile was absent.
    for(unsigned hz:{30u,60u,120u})for(bool goofy:{false,true})for(bool relative:{false,true}) {
        pose_fixture::original_clock=10000;mode_on=false;level_active=true;property_mode=3;changed_property=0;
        target[0]=1;put(rig,dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target,target);
        put(board_bodies,state::body_velocity_offset,std::array<float,3>{0,0,4});
        pair_published=false;graph_publishes_property=false;graph_mirrored=false;
        fault=live_fault=graph_fault=commit_fault=retention_fault=0;
        samples=graph_commits=commits=reverse_samples=0;off_during_pair=false;
        probe().actuator.properties={};probe().actuator.graph={};probe().actuator.quarantined=false;
        probe().commit_quarantined=false;
        const RidingStance initial{goofy?PreferredRidingStance::goofy:PreferredRidingStance::regular,
            relative?RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
        const bool mirrored=goofy?relative:!relative;
        explicit_properties=std::array<bool,5>{goofy,mirrored,mirrored,false,relative};
        pose(rig_bodies,address(rig_physics),16,initial.leading()==RidingFoot::left?.3f:-.3f);
        pose(rig_bodies,address(rig_physics),20,initial.leading()==RidingFoot::left?-.3f:.3f);
        observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
        observation().latest.at=GetTickCount64()-93;
        check(begin(100,false,false,true,true,true,true,true,true,true),"S35 admits the original fresh source");
        const auto deadline=probe().until.load(),admitted=probe().admitted_step;
        pose_fixture::original_clock+=74; // The same original sample is now167ms old.
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0x80000,0,0,60.f/static_cast<float>(hz)},1,1};
        for(unsigned poll=0;poll<3;++poll) {
            client.graph(graph_job(job));Original pre_source_submission;client.visit(job,pre_source_submission);++job.serial;
            check(pre_source_submission.calls==1 && !samples && !commits && !graph_commits &&
                  !probe().profile && !probe().graph_source_known && !probe().failed && !probe().restore_only &&
                  probe().elapsed==0 && probe().until.load()==deadline && probe().admitted_step==admitted &&
                  probe().rows[probe().count-1].waiting_physics,
                  "pre-profile polling cannot apply the legacy Regular tuple or extend admission");
        }
        pose_fixture::original_clock+=1000/hz;
        observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
        client.graph(graph_job(job));Original fresh_source_submission;client.visit(job,fresh_source_submission);
        check(fresh_source_submission.calls==1 && samples==1 && !probe().failed && probe().profile &&
              probe().profile->source==initial && probe().profile->target==initial.opposite() &&
              probe().graph_source_known && probe().until.load()==deadline && !commits && !graph_commits,
              "the first fresh graph captures the actual source and starts the authored clip once");
        cancel();tick();explicit_properties.reset();
    }
    // Native results and physical poses here are fixture inputs, not native
    // acceptance. The actual controller must wait for each original physical
    // endpoint before committing, keep its source through the reverse blend,
    // and eventually return graph/property ownership to its initial values.
    for(unsigned hz:{30u,60u,120u})for(bool goofy:{false,true})for(bool relative:{false,true})for(unsigned interruption=0;interruption<19;++interruption) for(bool push_window:{false,true}) for(bool delayed_physics:{false,true}) for(bool observed_case:{false,true}) {
        if(observed_case && (!push_window || interruption || hz!=60 || delayed_physics))continue;
        profile_support_fixture=true;missing_after_retain=track_retained_properties=false;retained_property_reads=0;
        reverse_step_fault=interruption==18;
        if(interruption>=8 && !push_window)continue;
        pose_fixture::original_clock=10000;mode_on=false;level_active=true;property_mode=3;changed_property=0;
        target[0]=1;put(rig,dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target,target);
        put(board_bodies,state::body_velocity_offset,std::array<float,3>{0,0,4});
        pair_published=false;graph_publishes_property=false;graph_mirrored=false;
        fault=live_fault=graph_fault=commit_fault=retention_fault=0;
        graph_commits=commits=reverse_samples=0;off_during_pair=false;
        if(interruption==17)live_fault=9;
        probe().actuator.properties={};probe().actuator.graph={};probe().actuator.quarantined=false;probe().commit_quarantined=false;
        const RidingStance initial{goofy?PreferredRidingStance::goofy:PreferredRidingStance::regular,
            relative?RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
        explicit_properties=std::array<bool,5>{goofy,!relative,true,false,relative};
        const auto set_feet=[&](RidingFoot lead) {
            pose(rig_bodies,address(rig_physics),16,lead==RidingFoot::left?.3f:-.3f);
            pose(rig_bodies,address(rig_physics),20,lead==RidingFoot::left?-.3f:.3f);
        };
        set_feet(initial.leading());observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
        check(begin(100,false,false,true,true,true,true,true,true,push_window),"explicit profile starts one bounded native round trip");
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0x80000,0,0,60.f/static_cast<float>(hz)},1,1};
        job.native.view=0x80000;
        if(!interruption && hz==60 && !goofy && !relative) {
            const auto prior_samples=samples;
            graph_mirrored=true;client.graph(graph_job(job));
            Original waiting_source;client.visit(job,waiting_source);++job.serial;
            check(!probe().graph_source_known && samples==prior_samples && !graph_commits,
                  "a mismatched initial graph/evaluation basis cannot execute the selected native recipe");
            graph_mirrored=false;
        }
        bool interrupted{};
        for(unsigned step=1;step<=hz*(push_window?6u:3u) && !(push_window?probe().physical_return_candidate:probe().restoration_forwarded) && !probe().failed;++step) {
            pose_fixture::original_clock=10000+1000*step/hz;
            if(probe().profile && probe().elapsed==24.f)set_feet(probe().profile->target.leading());
            if(probe().committed && probe().profile)
                (*explicit_properties)[4]=probe().profile->target.relative==RelativeRidingStance::switch_stance;
            if(push_window && probe().committed && !probe().reverse && probe().live_elapsed>=10.f) {
                put(board_bodies,state::body_velocity_offset,std::array<float,3>{0,0,6});
                if(probe().live_elapsed<50.f)set_feet(initial.leading());
                auto moving_target=target;
                if(probe().live_elapsed<50.f || interruption==13) {
                    // S38 observed this target/travel cosine while the actual
                    // board and signed native push axis still followed travel.
                    constexpr float cosine=.97973108f;
                    const float sine=std::sqrt(1-cosine*cosine);
                    moving_target[0]=moving_target[10]=cosine;
                    moving_target[2]=-sine;moving_target[8]=sine;
                }
                put(rig,dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target,moving_target);
            }
            if(observed_case) {
                const bool opposed=!probe().restoration_forwarded &&
                    (probe().reverse || (probe().committed && probe().live_elapsed>=50.f));
                (*explicit_properties)[3]=!probe().restoration_forwarded &&
                    (probe().reverse || (probe().committed &&
                    ((probe().live_elapsed>=90.f && probe().live_elapsed<95.f) || probe().live_elapsed>=110.f)));
                auto actual_target=target;
                if(opposed){actual_target[0]*=-1;actual_target[10]*=-1;}
                put(rig,dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target,actual_target);
            }
            observe_fixture_physics(local_owner,1.f/static_cast<float>(hz),false);
            if(observed_case && !probe().restoration_forwarded &&
               (probe().reverse || (probe().committed && probe().live_elapsed>=50.f))) {
                auto& frame=*observation().latest.animation_root_frame;
                frame.evaluated[0]*=-1;frame.evaluated[10]*=-1;frame.calibrated=frame.evaluated;
            }
            if(push_window && probe().committed && !probe().reverse) {
                auto& actions=observation().latest.actions;
                const auto live=probe().live_elapsed;
                if(interruption==16 && live>=110.f)missing_after_retain=true;
                actions->generally_pushing.value=interruption!=11 && live>=10.f &&
                    (live<110.f || interruption==12 || (interruption==14 && live>=112.f && live<116.f));
                actions->doing_trick.value=interruption==15 && live>=110.f && live<120.f;
                if(live>=90.f) {
                    if(interruption==8)actions.reset();
                    if(interruption==9)actions->view+=0x1000;
                    if(interruption==10)++actions->provider;
                }
            }
            // Native S36 graph callbacks lagged their latest original sample.
            // Each successor overlaps the previous sample's 100ms lease; a
            // current observation must not be rejected for its predecessor's age.
            if(delayed_physics)pose_fixture::original_clock+=95;
            auto graph=graph_job(job);
            if(interruption && interruption<8 && !interrupted && probe().reverse && !probe().committed &&
               (interruption!=7 || probe().elapsed>=4.f)) {
                interrupted=true;
                if(interruption==1){++graph.observed.child;}
                if(interruption==2){observation().latest.at=pose_fixture::original_clock-101;}
                if(interruption==3){(*explicit_properties)[4]=!(*explicit_properties)[4];}
                if(interruption==4){fault=1;}
                if(interruption==5){++job.owner.entity;graph.job=job;}
                if(interruption==6){mode_on=true;}
                if(interruption==7){if(push_window)(*explicit_properties)[0]=!goofy;else (*explicit_properties)[3]=true;}
            }
            client.graph(graph);Original native_submission;client.visit(job,native_submission);++job.serial;
            if(GetTickCount64()>probe().until.load()) {
                check(native_submission.calls==0 && !probe().round_trip_complete,
                      "expired diagnostic leaves submission to the existing animation owner");
                break;
            }
            check(native_submission.calls==1,"forward, retained, reverse and restored routes each submit once");
            if(push_window && (interruption<8 || interruption==14 || interruption==15) && observation().latest.actions &&
               observation().latest.actions->classification_held())
                check(!probe().reverse && !probe().failed && probe().actuator.pose_owner.active(),
                      "whole native Push retains ownership past the former 90-tick return boundary");
            const auto& latest=probe().rows[probe().count-1];
            if(latest.attempted)check(latest.parent_requested==probe().profile->clip_parent_conversion() &&
                latest.sample.parent_prepared==latest.parent_requested &&
                latest.sample.parent_converted==latest.parent_requested,
                "selected clip polarity owns only its matching parent conversion");
        }
        if(!interruption || interruption==14 || interruption==15) {
            if(probe().failed || !(push_window?probe().physical_return_candidate:probe().round_trip_complete) || !probe().restoration_forwarded)
                std::fprintf(stderr,"case hz=%u goofy=%u relative=%u push=%u delayed=%u observed=%u failed=%u reverse=%u committed=%u forwarded=%u graph=%llu rows=%zu stable=%llu at=%llu now=%llu\n",
                    hz,goofy,relative,push_window,delayed_physics,observed_case,probe().failed,probe().reverse,probe().committed,
                    probe().restoration_forwarded,static_cast<unsigned long long>(probe().original_graph_job),probe().count,
                    static_cast<unsigned long long>(probe().return_stable_step),static_cast<unsigned long long>(probe().return_stable_at),
                    static_cast<unsigned long long>(GetTickCount64()));
            check(!probe().failed && (push_window?probe().physical_return_candidate:probe().round_trip_complete) &&
                  probe().restoration_forwarded,"both preferred/source profiles finish their measured return schedule");
            if(push_window)check(!probe().round_trip_complete,
                "post-withdraw measured geometry cannot invent missing foot support or full native acceptance");
            check(graph_commits==2 && commits==2 && !graph_mirrored && reverse_samples>0,
                  "return uses a separate verified commit and reflected-source clip before native handback");
            unsigned reflected_receipts{},original_receipts{};
            for(std::size_t i=0;i<probe().count;++i)if(probe().rows[i].live_attempted) {
                const auto& row=probe().rows[i];
                check(row.live_current && row.live_retired && row.live_submission.native_result &&
                      row.live_submission.source_current_after_return,
                      "each retained route exposes its actual native return receipt");
                if(row.live_route==native_animation_jobs::MirrorPoseRoute::original)++original_receipts;
                if(row.live_route==native_animation_jobs::MirrorPoseRoute::reflected)++reflected_receipts;
            }
            check(reflected_receipts && original_receipts,
                  "reflected retention and native handback have separate observed submission evidence");
            if(push_window)check(probe().source.velocity[2]==6 && snapshot().velocity[2]==6 &&
                  probe().rows[0].before.velocity[2]==4,
                  "the bounded push window retains native acceleration and admits return from the later settled source");
            check((*explicit_properties)[1]==!relative && (*explicit_properties)[4]==relative &&
                  physical_lead(snapshot())==initial.leading(),"native property and measured foot fixture return to the original configuration");
            if(observed_case && !goofy && !relative) {
                probe().physical_return_candidate=false;
                probe().return_stable_step=probe().return_stable_at=probe().return_last_step=probe().return_last_at=0;
                for(unsigned duplicate=0;duplicate<8;++duplicate) {
                    client.graph(graph_job(job));Original native_submission;client.visit(job,native_submission);++job.serial;
                    check(!probe().physical_return_candidate,"duplicate postwithdraw jobs cannot settle physical return");
                }
                finish_advance_ms=17;
                for(unsigned fresh=0;fresh<4;++fresh) {
                    const auto before=snapshot();
                    client.graph(graph_job(job));Original native_submission;client.visit(job,native_submission);++job.serial;
                    check(snapshot().sequence==before.sequence+1 && snapshot().at==before.at+17,
                        "fixture advances original physics only inside native submission");
                }
                finish_advance_ms=0;
                check(probe().physical_return_candidate && !probe().round_trip_complete,
                    "after-only successors settle candidate without inventing full restoration");
                const auto stable=snapshot();
                observation().latest.animation_root_frame->evaluated[0]=0;
                observation().latest.animation_root_frame->evaluated[1]=1;
                observation().latest.animation_root_frame->evaluated[4]=-1;
                observation().latest.animation_root_frame->evaluated[5]=0;
                client.graph(graph_job(job));Original rolled;client.visit(job,rolled);++job.serial;
                check(!probe().physical_return_candidate,"same longitudinal axis cannot hide changed root roll after withdrawal");
                observation().latest=stable;probe().original_binding->child++;
                client.graph(graph_job(job));Original foreign_graph;client.visit(job,foreign_graph);++job.serial;
                check(!probe().physical_return_candidate && !probe().original_graph_job,
                    "missing original graph identity prevents a postwithdraw return candidate");
                probe().original_binding->child--;
            }

        } else if(interruption==18) {
            check(probe().failed && probe().reverse && !probe().round_trip_complete &&
                  !probe().physical_return_candidate && graph_commits==2 && commits==2,
                "second commitment cannot retain a successor with stale native relative publication");
            check(probe().rows[probe().count-1].after.sequence>probe().paired_commit_step &&
                  (*explicit_properties)[4]==!relative,
                "reverse returned observation uses its own successor step, not the setter's entry step");
        } else if(interruption>=8) {
            check(!probe().reverse && !probe().round_trip_complete && graph_commits==1 && commits==1,
                  "missing or foreign actions, absent push, unfinished action and unsettled target cannot admit return");
            if(interruption<=10 || interruption>=16)check(probe().failed,"changed action identity fails the owned transaction");
            if(interruption==17)check(probe().rows[probe().count-1].after.sequence>probe().paired_commit_step &&
                (*explicit_properties)[4]==relative,"an in-flight successor cannot borrow setter-entry time to skip relative publication");
            const auto deadline=probe().until.load();
            check(deadline==16000,"waiting for actual action exit never extends the fixed six-second diagnostic deadline");
            pose_fixture::original_clock=deadline+1;tick();
            check(!probe().pending && !probe().actuator.pose_owner.active() && !probe().round_trip_complete &&
                  (probe().failed || !probe().restoration_forwarded),
                  "expiry withdraws ownership without inventing a completed return");
        } else check(interrupted && probe().failed && !probe().round_trip_complete && graph_commits==1 && commits==1,
                     "source replacement, stale physics, wrong stance, clip refusal, owner loss and mode change cannot publish return completion");
        mode_on=false;missing_after_retain=track_retained_properties=reverse_step_fault=false;cancel();tick();explicit_properties.reset();
        put(board_bodies,state::body_velocity_offset,std::array<float,3>{0,0,4});
    }
    // The DEV observed inverse admits an explicitly measured opposite root
    // convention. Derived Fakie is recorded, never written or made authority.
    {
        auto initial=snapshot();initial.owner=local_owner;initial.known=true;initial.state=100;
        initial.sequence=1;initial.at=100;initial.velocity={0,0,4};initial.axis={0,0,1};initial.up={0,1,0};
        initial.center={};initial.left={0,0,.3f};initial.right={0,0,-.3f};initial.motion_target=target;
        initial.actions=NativeRidingActions{0x81000,0x7ffb8,0x82000,0x80000,{false,false,0x80000},{false,true,0}};
        NativePushFrame push;push.board_axis=push.push_axis=initial.axis;push.direction_sign=1;initial.push_frame=push;
        StanceBoardContactObservation support;support.owner=initial.owner;support.observed_step=initial.sequence;
        support.sampled_at=initial.at;support.surface_count=1;initial.board_contact=support;
        auto actual=initial;std::swap(actual.left,actual.right);actual.velocity={0,0,6};
        (*actual.motion_target)[0]*=-1;(*actual.motion_target)[10]*=-1;
        actual.animation_root_frame->evaluated[0]*=-1;actual.animation_root_frame->evaluated[10]*=-1;
        actual.animation_root_frame->calibrated=actual.animation_root_frame->evaluated;
        check(observed_source_geometry(initial,actual) && !push_return_ready(initial,actual),
            "opposed evaluated root and target are explicit source evidence, not original restoration");
        PushReturnBoundary gate;
        const auto observe=[&](Physical& value,bool fakie) {
            if(value.board_contact){value.board_contact->observed_step=value.sequence;value.board_contact->sampled_at=value.at;}
            return gate.observe_actual(initial,value,fakie);
        };
        actual.sequence=2;actual.at=110;actual.actions->generally_pushing.value=true;
        check(!observe(actual,true) && gate.seen,"owned whole action is observed before inverse admission");
        actual.actions->generally_pushing.value=false;actual.sequence=3;actual.at=120;
        check(!observe(actual,true),"first idle sample is not settled");
        actual.sequence=4;actual.at=170;
        check(observe(actual,true),"fresh stable observed Fakie true frame permits candidate source");
        check(!observe(actual,false) && !gate.stable_step,
            "contradictory Fakie on duplicate step immediately invalidates ready source");
        actual.sequence=5;actual.at=180;check(!observe(actual,false),"changed Fakie begins a new interval");
        actual.sequence=6;actual.at=230;check(observe(actual,false),"new interval independently settles");
        auto changed=actual;(*changed.motion_target)[8]=1;(*changed.motion_target)[10]=0;
        check(!observe(changed,false) && !gate.stable_step,
            "contradictory target on duplicate step invalidates before a successor returns");
        actual.sequence=7;actual.at=240;check(!observe(actual,true),"clear successor cannot reuse stale interval");
        actual.sequence=8;actual.at=290;check(observe(actual,true),"clear successor needs its own fifty milliseconds");
        changed=actual;changed.animation_root_frame->evaluated[8]=1;changed.animation_root_frame->evaluated[10]=0;
        check(!observe(changed,true),"same-step changed evaluated root cancels ready source");
        actual.sequence=9;actual.at=300;check(!observe(actual,true),"root recovery starts new stable clock");
        actual.sequence=10;actual.at=340;check(!observe(actual,true),"subthreshold later step remains pending");
        actual.sequence=11;actual.at=330;check(!observe(actual,true) && !gate.stable_step,
            "newer original step with backward timestamp resets interval");
        actual.sequence=12;actual.at=360;check(!observe(actual,true),"clock recovery cannot reuse pre-rollback anchor");
        actual.at=361;check(!observe(actual,true) && !gate.stable_step,
            "same original step with mismatched timestamp resets interval");

        for(unsigned fault_kind=0;fault_kind<5;++fault_kind) {
            auto bad=actual;
            if(fault_kind==0)bad.animation_root_frame.reset();
            if(fault_kind==1)++bad.animation_root_frame->view;
            if(fault_kind==2)bad.animation_root_frame->local_z={0,0,1};
            if(fault_kind==3)(*bad.motion_target)[10]=std::numeric_limits<float>::quiet_NaN();
            if(fault_kind==4)bad.owner.entity++;
            check(!observed_source_geometry(initial,bad),"missing foreign or changed source frame refuses observed inverse");
        }
        auto restored=initial;restored.velocity=actual.velocity;
        check(restored_geometry(initial,actual,restored),"return preserves gained speed and immutable original frame");
        restored.velocity=initial.velocity;
        check(!restored_geometry(initial,actual,restored),"old pre-push speed cannot replace inverse-entry momentum");
        restored=actual;
        check(!restored_geometry(initial,actual,restored),"opposite observed source cannot masquerade as final return");
    }
    // An animated rig target is not the board or native signed push axis.
    // It must settle before return, but cannot alone declare lost travel.
    {
        auto source=snapshot();source.owner=local_owner;source.state=100;source.known=true;
        source.sequence=1;source.velocity={0,0,4};source.axis={0,0,1};source.up={0,1,0};
        source.center={0,0,0};source.left={0,0,.3f};source.right={0,0,-.3f};source.motion_target=target;
        source.actions=NativeRidingActions{0x81000,0x7ffb8,0x82000,0x80000,{false,false,0x80000},{false,true,0}};
        NativePushFrame native_push;native_push.board_axis=native_push.push_axis=source.axis;
        native_push.direction_sign=1;source.push_frame=native_push;
        auto current=source;current.velocity={0,0,6};std::swap(current.left,current.right);
        check(push_frame(source,current) && push_return_ready(source,current),"push acceleration keeps a coherent measured return source");
        PushReturnBoundary gate;
        current.sequence=2;current.at=100;
        check(action_frame(source,current,0x80000) && !gate.observe(source,current) && !gate.seen,
              "an idle snapshot cannot invent a preceding native push");
        current.sequence=3;current.at=110;current.actions->generally_pushing.value=true;
        check(!gate.observe(source,current) && gate.seen,"only observed native Push opens its exit gate");
        current.sequence=4;current.at=120;current.actions->generally_pushing.value=false;
        check(!gate.observe(source,current) && gate.stable_step==4,"first idle original step starts settling");
        for(unsigned duplicate=0;duplicate<100;++duplicate)
            check(!gate.observe(source,current) && gate.stable_at==120 && gate.stable_step==4,
                  "duplicate animation polling cannot advance original physics settling");
        current.sequence=5;current.at=169;
        check(!gate.observe(source,current),"successor physics below fifty milliseconds cannot finish settling");
        current.sequence=6;current.at=170;current.actions->doing_trick.value=true;
        check(!gate.observe(source,current) && !gate.stable_step,"a competing native action resets settling");
        current.sequence=7;current.at=180;current.actions->doing_trick.value=false;
        check(!gate.observe(source,current),"native idle must settle again after reactivation");
        current.sequence=8;current.at=230;
        check(gate.observe(source,current),"idle successor physics with settled pose admits return");
        current.sequence=9;current.at=240;current.right[1]=.2f;
        check(!gate.observe(source,current) && !gate.stable_step,"lost measured foot support resets readiness");
        current.right[1]=0;
        // Keep the later physical pitch separate from the native cached basis.
        current.axis={0,-.0030947765f,.9999952f};
        current.up={0,.9999952f,.0030947765f};
        check(push_frame(source,current),"physical pitch preserves a coherent cached native push frame");
        current.axis=source.axis;current.up=source.up;
        constexpr float cosine=.97973108f;
        const float sine=std::sqrt(1-cosine*cosine);
        (*current.motion_target)[0]=(*current.motion_target)[10]=cosine;
        (*current.motion_target)[2]=-sine;(*current.motion_target)[8]=sine;
        check(push_frame(source,current) && !push_return_ready(source,current),
              "S38 target yaw does not replace native push direction or qualify settled return");
        current.motion_target=source.motion_target;current.left[1]=1;
        check(push_frame(source,current) && !push_return_ready(source,current),"a moving push foot cannot admit the return clip");
        for(unsigned fault_kind=0;fault_kind<7;++fault_kind) {
            auto changed=current;
            if(fault_kind==0)changed.axis={1,0,0};
            if(fault_kind==1)changed.up={0,-1,0};
            if(fault_kind==2)changed.motion_target.reset();
            if(fault_kind==3)changed.push_frame.reset();
            if(fault_kind==4)changed.push_frame->push_axis={0,0,-1};
            if(fault_kind==5)changed.velocity={0,0,-6};
            if(fault_kind==6)changed.push_frame->push_axis[0]=std::numeric_limits<float>::quiet_NaN();
            check(!push_frame(source,changed),"push window refuses missing or incoherent native travel evidence");
        }
        source.push_frame.reset();
        check(!push_frame(source,current),"an unknown source push convention cannot admit retention");
    }
    // Exercise the shared production actuator's preconditions directly. No
    // invalid request may reach a native clip or publish an observed graph.
    for(bool goofy:{false,true})for(bool relative:{false,true}) {
        const RidingStance source{goofy?PreferredRidingStance::goofy:PreferredRidingStance::regular,
            relative?RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
        StancePoseProfile profile{source,source.opposite(),0x80000,!relative,true};
        check(!StanceNativeActuator::request(profile,0,1),"an unobserved root frame cannot select a clip conversion");
        profile.root_frame=dingosdk::arcade_mode::fixture_animation_root_frame(goofy);
        profile.animation_root=dingosdk::arcade_mode::fixture_animation_root_rotations(goofy);
        for(float delta:{.5f,1.f,2.f}) {
            const auto start=StanceNativeActuator::request(profile,0,delta);
            const auto held=StanceNativeActuator::request(profile,24,delta);
            check(start && held && start->start==10 && held->start==34 &&
                  !start->hold_sample && held->hold_sample && held->weight==1 &&
                  start->mirrored==profile.clip_mirrored() &&
                  (start->parent_guid!=NativePropertyGuid{})==profile.clip_parent_conversion(),
                  "production recipe preserves physical destination polarity and endpoint hold");
            const auto inactive=*profile.clip_parent_conversion()?std::nullopt:
                std::optional<std::uint32_t>{3u*static_cast<std::uint32_t>(profile.root_frame->root)+1};
            check(start->inactive_channel==inactive && held->inactive_channel==inactive,
                  "inherited destination requests native inactivity for the exact observed root rotation");
        }
        native_animation_jobs::Job job{local_owner,{0,0,0,0,0x80000,0,0,1.f},1,1};
        for(float elapsed:{-1.f,25.f,std::numeric_limits<float>::quiet_NaN()}) {
            StanceNativeActuator actuator;Original submission;const auto before=samples;
            const auto receipt=actuator.sample(job,submission,profile,elapsed,false,GetTickCount64());
            check(!receipt.current && samples==before && submission.calls==1,
                  "invalid production phase forwards once without native sampling");
        }
        StanceNativeActuator actuator;Original submission;const auto before=samples;
        auto foreign=job;foreign.native.view+=0x1000;
        const auto receipt=actuator.sample(foreign,submission,profile,0,false,GetTickCount64());
        check(!receipt.current && samples==before && submission.calls==1,
              "foreign production view cannot compose the local stance");
        auto callback=graph_job(job);callback.observed.view+=0x1000;
        NativeStateFlowMirrorBinding binding;binding.view=job.native.view;binding.guid=stance_graph_guid;
        const auto before_graphs=graph_commits;
        const auto commit=actuator.commit(callback,binding,profile,1);
        check(commit.unattributed && !commit.complete && !commit.graph.attempted && graph_commits==before_graphs,
              "foreign graph remains explicitly unattributed and cannot commit");
    }
    property_mode=0;fault=0;pair_published=false;graph_publishes_property=false;
    pose(rig_bodies,address(rig_physics),16,.3f);pose(rig_bodies,address(rig_physics),20,-.3f);
    mode_on=true;check(!begin(25,false),"production Arcade input ownership excludes the diagnostic");
    mode_on=false;level_active=false;check(!begin(25,false),"closed resident lifetime excludes the diagnostic");
    std::printf("native pose probe: %u checks passed\n",checks);
}
