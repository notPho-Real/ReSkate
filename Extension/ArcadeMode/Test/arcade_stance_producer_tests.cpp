// Exercise the actual native adapter with a fake original setter. No game,
// hook installation or synthetic stance transition is involved.
// Observe only test-fixture float reads; production uses its unchanged memory API.
// The overload delegates every read and can alter one returned snapshot for the
// deterministic torn-read case. It never changes the fixture's native memory.
#include "Engine/Core/Platform/memory.h"
namespace steering_fixture {
std::uintptr_t watched{};
unsigned reads{};
bool torn{};
}
namespace onboard_read_fixture {
std::uintptr_t watched{},alternate{};
unsigned reads{};
bool aba{};
void (*after_read)(){};
}
namespace dingosdk::memory {
inline bool peek(std::uintptr_t at,std::uintptr_t& value) noexcept {
    const bool result=peek<std::uintptr_t>(at,value);
    if(result && at==onboard_read_fixture::watched) {
        const auto read=++onboard_read_fixture::reads;
        if(onboard_read_fixture::aba && (read==3 || read==4))value=onboard_read_fixture::alternate;
        if(read==5 && onboard_read_fixture::after_read)onboard_read_fixture::after_read();
    }
    return result;
}
inline bool peek(std::uintptr_t at,float& value) noexcept {
    const bool result=peek<float>(at,value);
    if(at==steering_fixture::watched && result && ++steering_fixture::reads==2 && steering_fixture::torn)
        value+=.25f;
    return result;
}
}
// Header declarations keep the real platform symbol. Only this included
// adapter sees the test clock; its default path delegates without adjustment.
namespace onboard_clock_fixture {
std::uint64_t offset{};
std::uint64_t now() noexcept {return ::GetTickCount64()+offset;}
}
#define GetTickCount64 onboard_clock_fixture::now
#include "Extension/ArcadeMode/arcade_native_stance.cpp"
#undef GetTickCount64
// The portable fixture never enters native writes. Translate only the platform
// exception syntax so the unchanged ordinary-flip wrapper can be exercised.
#if !defined(_WIN32)
#define __try try
#define __except(...) catch(...)
#endif
#include "Extension/ArcadeMode/arcade_native_flip_transition.cpp"
#if !defined(_WIN32)
#undef __try
#undef __except
#endif
#include <cstdlib>
#include <chrono>
#include <future>
#include <iostream>
#include <vector>

namespace dingosdk::arcade_mode::stance_pose_probe {
unsigned cancellations{};void tick() noexcept{} void cancel() noexcept{++cancellations;}
}
namespace dingosdk::native_contacts {
unsigned acquisitions{},releases{};
std::uint64_t token{};
Snapshot test_snapshot{};
bool start(std::uintptr_t base) noexcept{return base!=0;}
std::uint64_t acquire(Listener) noexcept {return token=++acquisitions;}
void release(std::uint64_t selected) noexcept {if(selected){++releases;if(token==selected)token=0;}}
Snapshot riding_support(std::uint64_t selected,const NoBailSkater& owner,std::uint64_t) noexcept {
    if(!selected || selected!=token || test_snapshot.owner!=owner)return {};
    auto result=test_snapshot;result.physics_thread=GetCurrentThreadId();return result;
}
}
namespace dingosdk::arcade_mode::native_grab {
bool blocks_flip(const NoBailSkater&) noexcept {return false;}
void before_transition(std::uintptr_t,float) noexcept {}
}
namespace dingosdk::arcade_mode::stance_jobs {
bool start(std::uintptr_t,Owner) noexcept {return false;}
}
namespace dingosdk::native_animation_jobs {
// Keep unexpected native calls fatal at runtime without making the compiler
// infer that the surrounding production path can never return (MSVC C4702).
void (*volatile unexpected_native_call)()=std::abort;
std::optional<NativeStateFlowMirrorBinding> graph_mirroring(const Graph&,const std::array<std::uint32_t,4>&) noexcept {return {};}
std::optional<NativePoseRotationPair> read_root_rotations(const Job&,std::uint32_t) noexcept {return {};}
std::optional<NativeBoolObservation> read_occupied_bool(const Job&,const char*,const NativePropertyGuid&) noexcept {return {};}
NativeStateFlowMirrorReceipt commit_graph_mirroring(NativeStateFlowMirrorCommit&,const Graph&,
    const NativeStateFlowMirrorBinding&,std::uint64_t,bool) noexcept {unexpected_native_call();return {};}
NativeBoolPairCommitReceipt commit_bool_pair(NativeBoolPairCommit&,const Job&,const std::array<const char*,2>&,
    const std::array<NativeBoolChange,2>&,std::uint64_t) noexcept {unexpected_native_call();return {};}
NativeBoolPairCommitReceipt retain_bool_pair(NativeBoolPairCommit&,const Job&,const std::array<const char*,2>&,
    const std::array<NativeBoolChange,2>&,std::uint64_t) noexcept {unexpected_native_call();return {};}
NativeClipPoseResult sample_clip(NativeClipPoseSampler&,const Job&,Submission&,const char*,
    const NativeClipPoseRequest&,const char*) noexcept {unexpected_native_call();return {};}
ReflectedClipResult sample_clip_from_reflected_original(NativeClipPoseSampler&,NativePoseLiveReflection&,
    const Job&,Submission&,const char*,const NativeClipPoseRequest&,const char*,const NativePropertyGuid&,NativePoseParentPolicy) noexcept {unexpected_native_call();return {};}
NativePoseLiveReflectionResult reflect_original(NativePoseLiveReflection&,const Job&,Submission&,
    const char*,const NativePropertyGuid&,std::uint16_t,NativePoseParentPolicy) noexcept {unexpected_native_call();return {};}
bool observe_graphs(std::uintptr_t,GraphObserver) noexcept{return false;}
}
namespace fixture {
namespace native_contacts=dingosdk::native_contacts;
unsigned checks{},calls{};
bool owner_available=true;
dingosdk::NoBailSkater owner;
std::uintptr_t expected_secondary{},expected_model{};
std::uint8_t cell{},requested{};
unsigned factory_calls{},factory_effect{},blend_calls{},blend_effect{},tag_calls{},stateflow_calls{};
std::uintptr_t tag_asset{},tag_snapshot{},graph_controller{},graph_context{},graph_output{};
std::uintptr_t blend_controller{},blend_output{},blend_context{},blend_master{};
std::uintptr_t factory_secondary{},factory_output{},factory_context{},factory_actor{};
void check(bool valid,const char* message) {
    ++checks;if(!valid){std::cerr<<message<<'\n';std::exit(1);}
}
void physical_source_checks() {
    using namespace dingosdk::arcade_mode;
    using namespace dingosdk::arcade_mode::native_stance;
    namespace state=dingosdk::game::build::v20260929::skater_state;
    namespace body=dingosdk::game::build::v20260929::skater_body;
    const auto saved_owner=owner;const auto saved_drive_reader=drive_reader;const auto saved_image=image;
    for(unsigned mode:{0u,1u}) {
    std::vector<unsigned char> core_bytes(0x1600),
        rig_bytes(dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target+sizeof(dingosdk::NativeRidingPose::Transform)),
        rig_physics(0x30),
        context_bytes(0x1900),packet(0x20),state_root(0x80),exported(0xb0),
        rig_bodies(26*state::physics_body_size),holder(0x20),board_physics(0x30),board_bodies(9*state::physics_body_size);
    const auto address=[](auto& bytes){return reinterpret_cast<std::uintptr_t>(bytes.data());};
    const auto put=[](auto& bytes,std::size_t at,const auto& value){std::memcpy(bytes.data()+at,&value,sizeof(value));};
    namespace push=dingosdk::game::build::v20260929::push_frame;
    namespace actions=dingosdk::game::build::v20260929::riding_actions;
    namespace steering=dingosdk::game::build::v20260929::riding_steering;
    // Own every checked byte window rather than borrowing addresses outside
    // the fixture when the actual production reader authenticates its inputs.
    constexpr auto image_begin=steering::contracts.front().rva;
    std::uintptr_t image_end=push::update+push::update_prefix.size();
    for(const auto& pin:steering::contracts)image_end=std::max(image_end,pin.rva+pin.bytes.size());
    std::vector<unsigned char> push_image(image_end-image_begin);
    const auto image_base=address(push_image)-image_begin;
    put(push_image,push::increment-image_begin,push::increment_prefix);
    put(push_image,push::update-image_begin,push::update_prefix);
    for(const auto& pin:actions::contracts)put(push_image,pin.rva-image_begin,pin.bytes);
    for(const auto& pin:steering::contracts)put(push_image,pin.rva-image_begin,pin.bytes);
    owner={image_base,0x20000,address(core_bytes),address(context_bytes),address(rig_bytes)};
    image=image_base; // This fixture owns both code fingerprints and native body allocations.
    put(context_bytes,push::board_axis,std::array<float,3>{0,0,1});
    put(context_bytes,push::push_axis,std::array<float,3>{0,0,1});
    put(context_bytes,push::direction_sign,1.f);
    put(context_bytes,push::requested_speed,6.98f);
    put(context_bytes,push::fallback_speed,4.f);
    put(context_bytes,push::forward_speed,4.f);
    namespace a=dingosdk::game::build::v20260929::animation_values;
    std::vector<unsigned char> action_provider(0x40),action_model(0x80),action_config(0x450),
        push_property(0xb0),trick_property(0xb0),push_values(0x740),trick_values(0x740);
    const auto configuration=address(action_config)+actions::guid_prefix;
    put(core_bytes,a::provider,address(action_provider));put(core_bytes,a::model,address(action_model));
    put(action_provider,a::input,configuration);
    put(action_config,0,actions::config_guid);
    namespace effects=dingosdk::game::build::v20260929::effects;
    for(unsigned i=0;i<2;++i) {
        auto& property=i?trick_property:push_property;
        auto& values=i?trick_values:push_values;
        const auto descriptor=address(property)+actions::guid_prefix;
        put(action_config,actions::guid_prefix+(i?actions::doing_trick:actions::generally_pushing),descriptor);
        put(property,0,actions::action_guids[i]);
        put(property,actions::guid_prefix+effects::asset_compartment,std::uint16_t{5});
        put(property,actions::guid_prefix+a::type,image_base+a::bool_type);
        put(property,actions::guid_prefix+a::secondary_type,image_base+a::bool_secondary);
        put(property,actions::guid_prefix+a::key,std::uint32_t{0x01008000u+i});
        put(action_model,a::pages+i*sizeof(std::uintptr_t),address(values));
        put(values,a::occupied,std::uint32_t{1}<<8);
    }
    std::array<std::vector<unsigned char>,4> steering_properties;
    for(unsigned i=0;i<steering_properties.size();++i) {
        auto& property=steering_properties[i];property.resize(0xb0);
        const auto descriptor=address(property)+steering::guid_prefix;
        put(action_config,steering::guid_prefix+steering::config_fields[i],descriptor);
        put(property,0,steering::property_guids[i]);
        put(property,steering::guid_prefix+effects::asset_compartment,std::uint16_t{5});
        put(property,steering::guid_prefix+a::type,image_base+(i==3?a::bool_type:a::float_type));
        put(property,steering::guid_prefix+a::secondary_type,image_base+(i==3?a::bool_secondary:a::float_secondary));
    }
    put(context_bytes,steering::turning,-.75f);put(context_bytes,steering::damping,.25f);
    put(context_bytes,steering::hard_turn,.5f);put(context_bytes,steering::kickturn_override,-.125f);
    steering_fixture::watched=owner.context+steering::turning;
    steering_fixture::reads=0;steering_fixture::torn=false;
    put(core_bytes,a::frame_source,address(packet));put(core_bytes,a::state_root,address(state_root));
    put(state_root,a::export_state,address(exported));
    put(packet,a::frame_flags,std::array<std::uint8_t,5>{0,0,0,1,0});
    put(exported,a::exported_flags,std::array<std::uint8_t,3>{0,0,1});
    put(context_bytes,a::preferred_mirroring_context,a::preferred_mirroring_mask);
    put(rig_bytes,state::rig_physics_offset,address(rig_physics));
    put(rig_physics,0,owner.base+state::rig_physics_vtable);put(rig_physics,state::physics_bodies_offset,address(rig_bodies));
    put(rig_bodies,0,state::rig_body_count);put(core_bytes,state::board_holder_offset,address(holder));
    put(holder,state::board_physics_offset,address(board_physics));put(board_physics,0,owner.base+state::board_physics_vtable);
    put(board_physics,state::physics_bodies_offset,address(board_bodies));put(board_bodies,0,state::board_body_count);
    const auto pose=[&](auto& pool,std::uintptr_t physical_owner,unsigned index,float z) {
        dingosdk::NativeRidingPose::Transform transform{};transform[0]=transform[5]=transform[10]=transform[15]=1;transform[14]=z;
        put(pool,index*state::physics_body_size+state::body_owner_offset,physical_owner);
        put(pool,index*state::physics_body_size+body::body_transform_offset,transform);
    };
    pose(rig_bodies,address(rig_physics),16,.3f);pose(rig_bodies,address(rig_physics),20,-.3f);
    pose(rig_bodies,address(rig_physics),23,0);pose(board_bodies,address(board_physics),8,.7f);
    put(board_bodies,state::body_owner_offset,address(board_physics));
    put(board_bodies,state::body_velocity_offset,std::array<float,3>{0,0,4});
    if(mode==0) {
        dingosdk::NativeRidingPose::Transform target{};target[0]=target[5]=target[10]=target[15]=1;
        put(rig_bytes,dingosdk::game::build::v20260929::client_source_spawn::rig_world_motion_target,target);
    }
    namespace drive=dingosdk::game::build::v20260929::riding_drives;
    namespace solver=dingosdk::game::build::v20260929::body_drive;
    namespace rigid=dingosdk::game::build::v20260929::rigid_bodies;
    namespace physics=dingosdk::game::build::v20260929::physics_bodies;
    using Handle=dingosdk::NativeRidingDrives::Handle;
    std::vector<unsigned char> world(0x700),store(0xa00),joint_gen(32),body_gen(128),
        allocated(4),retiring(4),joint_enabled(4),endpoints(64);
    put(core_bytes,rigid::core_context,owner.context);put(core_bytes,rigid::core_rig,owner.rig);
    put(core_bytes,drive::bodies_ready,std::uint8_t{1});
    put(core_bytes,drive::controller+drive::owner,owner.core);
    put(core_bytes,drive::controller+drive::world,address(world));
    put(world,physics::store_offset,address(store));put(world,solver::joint_capacity,std::uint32_t{8});
    put(world,drive::generations,address(joint_gen));put(world,rigid::world_body_generations,address(body_gen));
    put(store,rigid::body_capacity,std::uint32_t{32});put(store,rigid::allocated_bits,address(allocated));
    put(world,solver::body_retirement_bits,address(retiring));
    put(store,drive::enabled,address(joint_enabled));put(store,drive::endpoints,address(endpoints));
    put(allocated,1,std::uint8_t{0x7c});put(allocated,2,std::uint8_t{0x10});
    put(joint_enabled,0,std::uint8_t{31});put(body_gen,20*4,std::uint32_t{71});
    put(core_bytes,drive::controller+drive::anchor,Handle{address(world),20,71});
    for(unsigned i=0;i<5;++i) {
        put(core_bytes,drive::controller+drive::joints[i],Handle{address(world),i,41+i});
        put(core_bytes,drive::driven[i],Handle{address(world),10+i,51+i});
        put(joint_gen,i*4,41+i);put(body_gen,(10+i)*4,51+i);
        const auto packed=i+(i&~3u);
        put(endpoints,packed*4,10+i);put(endpoints,(packed+4)*4,std::uint32_t{20});
    }
    drive_reader=dingosdk::NativeRidingDriveReader{};
    check(drive_reader.bind([&](auto at,auto& out) {
        for(const auto& pin:drive::contracts)if(at==owner.base+pin.rva){out=pin.bytes;return true;}
        if(at==owner.base+solver::joint_valid.rva){out=solver::joint_valid.bytes;return true;}
        return false;
    },owner.base),"actual adapter fixture authenticates its solver reader without calling native functions");
    InputNativeContext native{true,true,{1,1,1},1,100};native.flip={true,-1,0xa0000,100,mode,0,1};
    tick(owner.base,true);
    check(contact_subscription && contact_owner==owner,"actual port acquires one owner-scoped native contact subscription");
    const auto acquired=native_contacts::acquisitions;tick(owner.base,true);
    check(native_contacts::acquisitions==acquired,"repeated client ticks reuse the existing native subscription");
    const auto original_subscription=contact_subscription;
    const auto original_entity=owner.entity;
    const auto released=native_contacts::releases;
    ++owner.entity;tick(owner.base,true);
    check(native_contacts::releases==released+1 && contact_subscription!=original_subscription && contact_owner==owner,
          "owner replacement retires the old subscription before acquiring another");
    owner.entity=original_entity;tick(owner.base,true);
    auto& contact=native_contacts::test_snapshot;contact={};
    contact.owner=owner;contact.source=native_contacts::Source::board;contact.valid=contact.after_valid=true;
    contact.state=contact.state_after=100;contact.serial=contact.source_serial=7;
    contact.sampled_at=99;contact.seconds=1.f/60;contact.count=1;
    contact.contacts[0].bone=1;contact.contacts[0].identity_valid=contact.contacts[0].static_body=contact.contacts[0].categories_known=true;
    {
        // Model a coordinator waiting for native work: the actual original
        // physics callback must publish without acquiring that waiting lock.
        std::lock_guard coordinator_lock(mutex);
        auto observed=std::async(std::launch::async,[&]{observe_physics(owner,native,true,1.f/60);});
        check(observed.wait_for(std::chrono::seconds(2))==std::future_status::ready,
              "original physics can publish while the coordinator waits for native submission");
        observed.get();
    }
    {
        std::lock_guard native_worker_lock(native_port.animation_mutex);
        auto poll=std::async(std::launch::async,[&] {
            const auto observed=native_port.frame(owner,native,100);
            const StanceTransactionPlan empty;
            check(!native_port.request(empty) && native_port.cancel(empty,StanceStop::off)==StanceCleanup::unavailable,
                  "busy native worker cannot admit or cancel an unknown request");
            return observed;
        });
        check(poll.wait_for(std::chrono::seconds(2))==std::future_status::ready,
              "controller receipt reads never wait for the animation worker that may need original physics");
        check(poll.get().owner.board==address(board_physics),"nonblocking controller reads retain independently measured bodies");
        // A queued action cancellation may be promoted by OFF while the same
        // native worker is occupied. Preserve its original request and clock.
        StanceTransactionPlan queued;queued.serial=91;
        queued.owner={owner.entity,owner.core,address(board_physics),0x123000,1};
        const auto saved_publication=native_port.published;
        native_port.published.owner=queued.owner;native_port.published.serial=queued.serial;
        auto cancel_poll=std::async(std::launch::async,[&] {
            check(native_port.cancel(queued,StanceStop::manual_or_action)==StanceCleanup::pending,
                  "busy native worker queues known action cancellation");
            const auto began=native_port.pending_cancel->at;
            check(native_port.cancel(queued,StanceStop::off)==StanceCleanup::pending &&
                  native_port.pending_cancel->reason==StanceStop::off &&
                  native_port.pending_cancel->at==began &&
                  native_port.pending_cancel->plan.serial==queued.serial,
                  "queued OFF promotes the same request without extending cleanup");
            check(native_port.cancel(queued,StanceStop::manual_or_action)==StanceCleanup::pending &&
                  native_port.pending_cancel->reason==StanceStop::off,
                  "later action cancellation cannot downgrade queued OFF");
            check(began>10 && native_port.cancel(queued,StanceStop::off,began-10)==StanceCleanup::pending &&
                  native_port.pending_cancel->at==began-10,
                  "coordinator expiry queues its original cleanup time while the worker is occupied");
            check(native_port.cancel(queued,StanceStop::off,began+1000)==StanceCleanup::pending &&
                  native_port.pending_cancel->at==began-10 && native_port.pending_cancel->reason==StanceStop::off,
                  "later OFF cannot renew the queued first cleanup bound");
        });
        check(cancel_poll.wait_for(std::chrono::seconds(2))==std::future_status::ready,
              "OFF promotion never waits on the native worker");
        cancel_poll.get();native_port.pending_cancel.reset();native_port.published=saved_publication;
    }
    auto frame=native_port.frame(owner,native,100);
    check(frame.board_contact && frame.board_contact->source_serial==7 && frame.board_contact->sampled_at==99 &&
          !frame.physical.native_support,"actual physics adapter retains board contacts without inventing foot support");
    const auto* cached=physical_source.current({owner.base,owner.entity,owner.core,owner.context,owner.rig},native,100);
    check(cached && cached->drives && cached->drives->core==owner.core &&
          cached->drives->joints[0].enabled && cached->drives->anchor.world==address(world),
          "actual original-physics callback retains the native solver links in the same pose cache");

    check(cached && !cached->foot_targets,
          "unavailable evaluated targets cannot replace original rigid feet or erase their source");

    check(frame.owner.board==address(board_physics) && frame.physical.physics_step==1 &&
          frame.physical.left_foot[2]==.3f && frame.physical.right_foot[2]==-.3f && frame.physical.travel_velocity[2]==4,
          "actual port consumes owned native body data from the original physics callback");
    check(frame.publication && frame.publication->packet==address(packet) && frame.publication->matches(false,false,false,false),
          "actual port retains original-step native input propagation without granting stance authority");
    check(frame.push_frame && frame.push_frame->follows(frame.physical.travel_velocity) &&
          frame.push_frame->requested_speed==6.98f && !frame.interpretation_authoritative && !frame.verified_consumers,
          "actual original-physics adapter retains push inputs without granting consumer acceptance");
    check(frame.steering && cached && cached->steering==frame.steering &&
          frame.steering->core==owner.core && frame.steering->context==owner.context &&
          frame.steering->config==configuration && frame.steering->turning==-.75f &&
          frame.steering->damping==.25f && frame.steering->hard_turn==.5f &&
          frame.steering->kickturn_override==-.125f && steering_fixture::reads==2,
          "one original physics callback reads steering once with its repeated-snapshot guard");
    const auto cached_steering=frame.steering;
    put(context_bytes,steering::turning,.875f);
    for(unsigned poll=0;poll<3;++poll) {
        const auto duplicate=native_port.frame(owner,native,100+poll);
        check(duplicate.steering==cached_steering && duplicate.native==native &&
              duplicate.owner==frame.owner && steering_fixture::reads==2 &&
              !duplicate.interpretation_authoritative && !duplicate.verified_consumers &&
              !native_port.operations().interpretation && !available(),
              "input polls preserve steering owner/time/value without reading memory or granting RT");
    }
    put(context_bytes,steering::turning,-.75f);
    check(!native_port.frame(owner,native,100+InputTiming::native_sample_lease_ms+1).steering,
          "steering expires with its original physical sample");
    auto foreign_steering_owner=owner;++foreign_steering_owner.entity;
    check(!native_port.frame(foreign_steering_owner,native,100).steering,
          "steering cannot cross the cached local owner identity");
    check(frame.physical.rigid_body_pose_known && frame.physical.board_reference_known &&
          frame.physical.hips_axis_z==std::array<float,3>{0,0,1} &&
          frame.physical.board_up==std::array<float,3>{0,1,0} &&
          frame.physical.board_center==std::array<float,3>{0,0,.7f},
          "actual port retains the authenticated physical reference and hips basis without naming anatomical forward");
    check(frame.physical.motion_target_known==(mode==0) &&
          (mode!=0 || frame.physical.motion_target_axis==std::array<float,3>{0,0,1}),
          "actual port keeps the original native motion target distinct from the physical board");
    check(!frame.physical.valid() && !frame.physical.native_support &&
          !frame.physical.nose_tail_known && !frame.stance_authoritative && !frame.interpretation_authoritative &&
          !available(),"raw native bodies cannot synthesize support, nose/tail identity, stance or consumer commitment");
    check(!native_port.frame(owner,native,100+InputTiming::native_sample_lease_ms+1).owner.board,
          "actual adapter rejects expired physics without a polling refresh");
    auto next=native;++next.physics_step;++next.sampled_at;next.flip.step=next.physics_step;
    check(!native_port.frame(owner,next,next.sampled_at).owner.board,"actual adapter cannot borrow another physics step");
    for(unsigned fault=0;fault<8;++fault) {
        observe_physics(owner,native,true);auto interrupted=native;
        if(fault==0)interrupted.airborne=true;
        if(fault==1)interrupted.rail_family=true;
        if(fault==2)interrupted.flip.mode=2;
        if(fault==3)interrupted.flip.state=602;
        if(fault==4)owner_available=false;
        if(fault==5)tick(owner.base,false);
        if(fault==6)cancel();
        if(fault<=5 || fault==7)observe_physics(owner,interrupted,fault!=7);
        check(!native_port.frame(owner,native,100).owner.board,"actual cancellation/unreadable/owner-change path clears the source");
        owner_available=true;tick(owner.base,true);
    }
    observe_physics(owner,native,true,1.f/60);
    auto epoch=native;++epoch.generations.owner;++epoch.physics_step;++epoch.sampled_at;epoch.flip.step=epoch.physics_step;
    observe_physics(owner,epoch,true,1.f/60);
    check(!contact_subscription && !native_port.frame(owner,epoch,epoch.sampled_at).board_contact,
          "input owner epoch revokes contacts even if every native owner pointer is reused");
    tick(owner.base,true);++contact.serial;++contact.source_serial;
    observe_physics(owner,epoch,true,1.f/60);
    check(!native_port.frame(owner,epoch,epoch.sampled_at).board_contact,
          "reacquisition cannot replace the same original physics snapshot");
    ++epoch.physics_step;++epoch.sampled_at;epoch.flip.step=epoch.physics_step;observe_physics(owner,epoch,true,1.f/60);
    check(native_port.frame(owner,epoch,epoch.sampled_at).board_contact.has_value(),
          "new owner epoch requires a new subscription and later original physics observation");
    auto airborne=epoch;++airborne.physics_step;++airborne.sampled_at;
    airborne.airborne=true;airborne.flip.state=200;airborne.flip.step=airborne.physics_step;
    observe_physics(owner,airborne,true,1.f/60);
    const NativeInputOwner clock_owner{owner.base,owner.entity,owner.core,owner.context,owner.rig};
    check(physical_source.owner_observation(clock_owner,airborne.generations.owner,airborne.sampled_at)==airborne,
          "actual original callback retains the exact owner clock through a native airborne action");
    const auto airborne_frame=native_port.frame(owner,airborne,airborne.sampled_at);
    check(!airborne_frame.owner.board && !airborne_frame.board_contact && !airborne_frame.physical.native_support,
          "retained airborne ownership cannot populate a ground transaction frame");
    check(physical_source.owner_board(clock_owner,airborne,airborne.sampled_at)==address(board_physics),
          "native actions retain a freshly read physical board identity independently of ground eligibility");
    auto wrong_step=airborne;++wrong_step.physics_step;
    check(!physical_source.owner_board(clock_owner,wrong_step,airborne.sampled_at) &&
          !physical_source.owner_board(clock_owner,airborne,airborne.sampled_at+InputTiming::native_sample_lease_ms+1),
          "cached board identity cannot renew another step or outlive original physics");
    check(!physical_source.owner_observation(clock_owner,airborne.generations.owner,
          airborne.sampled_at+InputTiming::native_sample_lease_ms+1),
          "actual owner receipt expires without another native step");
    auto landing=airborne;++landing.physics_step;++landing.sampled_at;
    landing.airborne=false;landing.flip.state=100;landing.flip.step=landing.physics_step;
    observe_physics(owner,landing,true,1.f/60);
    check(native_port.frame(owner,landing,landing.sampled_at).owner.board==address(board_physics),
          "new original landing restores separately measured grounded evidence");
    const auto retained_subscription=contact_subscription;
    cancel_pending();
    check(physical_source.owner_observation(clock_owner,landing.generations.owner,landing.sampled_at)==landing &&
          contact_subscription==retained_subscription &&
          native_port.frame(owner,landing,landing.sampled_at).owner.board==address(board_physics),
          "a competing input request preserves completed stance observation and contact ownership");
    NativeInputFrame cleanup;
    cleanup.valid=cleanup.flip_known=true;cleanup.owner=clock_owner;
    cleanup.owner_generation=9;cleanup.contact_generation=cleanup.action_generation=1;
    cleanup.physics_step=1000;cleanup.sampled_at=landing.sampled_at;
    cleanup.state=landing.flip.state;cleanup.mode=landing.flip.mode;
    cleanup.stance_and_push=landing.flip.stance;cleanup.selection_object=landing.flip.object;
    cleanup.flip_id=landing.flip.id;
    // First cleanup publication changes the subscription's clock identity;
    // the later callback supplies fresh contact evidence in that identity.
    observe_physics(owner,landing,true,1.f/60,MotionCleanupProof{cleanup});
    tick(owner.base,true);
    ++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;
    ++cleanup.physics_step;cleanup.sampled_at=landing.sampled_at;
    const auto paired_steering_reads=steering_fixture::reads;
    observe_physics(owner,landing,true,1.f/60,MotionCleanupProof{cleanup});
    const auto paired=native_port.frame(owner,landing,landing.sampled_at);
    check(paired.pose_clock==StancePoseClock{9,1001,landing.sampled_at} &&
          paired.owner.generation==landing.generations.owner &&
          paired.physical.physics_step==landing.physics_step,
          "same callback publishes distinct input and cleanup clocks without renaming physics");
    const auto cleanup_native=InputNativeContext::from_frame(cleanup);
    const auto clean_frame=native_port.physical_frame(owner,cleanup_native,cleanup.sampled_at,true);
    check(clean_frame.owner.generation==9 && clean_frame.physical.physics_step==1001 &&
          clean_frame.owner.board==paired.owner.board && !clean_frame.enabled && !clean_frame.gameplay &&
          clean_frame.board_contact && clean_frame.board_contact->observed_step==1001,
          "cleanup frame keeps its own actual contact and body observation without input authority");
    check(paired.steering && clean_frame.steering==paired.steering &&
          steering_fixture::reads==paired_steering_reads+2 &&
          paired.native.physics_step==landing.physics_step && clean_frame.native.physics_step==cleanup.physics_step &&
          paired.native.sampled_at==clean_frame.native.sampled_at,
          "one original steering read feeds both owned caches without renaming their independent clocks");
    const auto paired_subscription=contact_subscription;
    ++landing.generations.owner;++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;
    ++cleanup.physics_step;cleanup.sampled_at=landing.sampled_at;
    observe_physics(owner,landing,true,1.f/60,MotionCleanupProof{cleanup});
    check(contact_subscription==paired_subscription &&
          native_port.physical_frame(owner,InputNativeContext::from_frame(cleanup),cleanup.sampled_at,true).board_contact.has_value(),
          "OFF input invalidation does not replace the continuing cleanup contact owner");
    auto mixed=cleanup;++mixed.sampled_at;
    observe_physics(owner,landing,true,1.f/60,MotionCleanupProof{mixed});
    check(!native_port.frame(owner,landing,landing.sampled_at).pose_clock.generation &&
          !cleanup_source.owner_observation(clock_owner,cleanup.sampled_at),
          "a cleanup receipt from another callback cannot authorize native pose renewal");
    tick(owner.base,true);
    contact.contacts[0].normal={0,1,0};
    ++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;
    contact.sampled_at=landing.sampled_at;
    observe_physics(owner,landing,true,1.f/60);
    const auto supported=native_port.frame(owner,landing,landing.sampled_at);
    check(supported.physical.native_support && supported.physical.valid() &&
          !supported.stance_authoritative && !supported.interpretation_authoritative && !available(),
          "actual port joins native board contact and current body ownership without fabricating stance or trick acceptance");
    // Both contacts are current native wheel records. Enumeration order must
    // not hide the ground normal behind a simultaneous side contact.
    const auto saved_contact=contact;
    auto ground=saved_contact.contacts[0];ground.normal={0,1,0};ground.bone=2;ground.shape.index=102;
    auto side=ground;side.normal={1,0,0};side.bone=1;side.shape.index=101;
    for(bool ground_first:{true,false}) {
        contact.count=2;contact.contacts[0]=ground_first?ground:side;contact.contacts[1]=ground_first?side:ground;
        ++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;contact.sampled_at=landing.sampled_at;
        observe_physics(owner,landing,true,1.f/60);
        const auto observed=native_port.frame(owner,landing,landing.sampled_at);
        check(observed.physical.native_support && observed.board_contact &&
              observed.board_contact->contact==ground && observed.board_contact->native_count==2 &&
              observed.board_contact->surface_count==2 && observed.board_contact->observed_step==landing.physics_step &&
              observed.board_contact->sampled_at==contact.sampled_at &&
              observed.board_contact->contact_serial==contact.serial &&
              observed.board_contact->source_serial==contact.source_serial &&
              !observed.interpretation_authoritative && !observed.verified_consumers && !available(),
              "support selects the actual aligned native contact in either order without granting RT");
        auto raw=contact;raw.physics_thread=GetCurrentThreadId();
        const auto diagnostic=observe_stance_board_contact(raw,owner,landing,1.f/60,GetCurrentThreadId());
        check(diagnostic && diagnostic->contact==raw.contacts[0] && diagnostic->surface_count==2,
              "diagnostic observation without a physical board frame retains native enumeration order");
        const auto selected=observed.board_contact;
        contact.contacts[0]=contact.contacts[1]=side;
        for(unsigned duplicate=0;duplicate<3;++duplicate)
            check(native_port.frame(owner,landing,landing.sampled_at).board_contact==selected,
                  "polling cannot reselect a supporting contact from changed native memory");

    }
    for(unsigned fault=0;fault<7;++fault) {
        contact=saved_contact;contact.count=2;contact.contacts[0]=side;contact.contacts[1]=ground;
        ++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;contact.sampled_at=landing.sampled_at;
        if(fault==0)contact.contacts[1]=side;
        if(fault==1)contact.contacts[1].normal={0,std::numeric_limits<float>::quiet_NaN(),0};
        if(fault==2)++contact.owner.entity;
        if(fault==3)contact.sampled_at=landing.sampled_at-101;
        if(fault==4)put(rig_bodies,0,std::uint32_t{0});
        if(fault==5)contact.contacts[1].identity_valid=false;
        if(fault==6)contact.sampled_at=landing.sampled_at+1;
        observe_physics(owner,landing,true,1.f/60);
        const auto refused=native_port.frame(owner,landing,landing.sampled_at);
        check(!refused.physical.native_support && !refused.interpretation_authoritative &&
              !refused.verified_consumers && !available(),
              "side-only invalid foreign stale future or missing-pose evidence cannot grant native support");
        if(fault==0 || fault==1 || fault==5)
            check(refused.board_contact && refused.board_contact->contact==side,
                  "a non-supporting contact remains an observation without becoming support");
        if(fault==2 || fault==6)
            check(!refused.board_contact,"foreign or future contact clocks cannot be reattributed by normal selection");
        if(fault==3)check(!refused.board_contact || refused.board_contact->sampled_at==contact.sampled_at,
            "normal selection cannot renew an expired support observation");
        if(fault==4) {
            check(!refused.owner.board && !refused.board_contact,"a missing physical pose cannot supply cached support");
            put(rig_bodies,0,state::rig_body_count);
        }
    }
    contact=saved_contact;
    for(unsigned mask=0;mask<32;++mask) {
        put(joint_enabled,0,static_cast<std::uint8_t>(mask));
        ++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;contact.sampled_at=landing.sampled_at;
        observe_physics(owner,landing,true,1.f/60);
        const auto observed=native_port.frame(owner,landing,landing.sampled_at);
        const auto* supported_pose=physical_source.current(clock_owner,landing,landing.sampled_at);
        unsigned measured{};
        if(supported_pose && supported_pose->drives)for(unsigned joint=0;joint<5;++joint)
            if(supported_pose->drives->joints[joint].enabled)measured|=1u<<joint;
        check(observed.physical.native_support && supported_pose && supported_pose->drives && measured==mask &&
              !observed.stance_authoritative && !observed.interpretation_authoritative && !available(),
              "S30 stock-disabled anchor joints remain observable without overriding board support or qualifying consumers");
    }
    for(unsigned joint=0;joint<5;++joint) {
        put(joint_gen,joint*4,std::uint32_t{99});
        ++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;contact.sampled_at=landing.sampled_at;
        observe_physics(owner,landing,true,1.f/60);
        check(!native_port.frame(owner,landing,landing.sampled_at).physical.native_support,
              "stock-disabled joints still require every current generation and body owner");
        put(joint_gen,joint*4,41+joint);
    }
    put(joint_enabled,0,std::uint8_t{31});
    for(const auto normal:std::array<std::array<float,3>,4>{{{1,0,0},{0,-1,0},{0,0,0},{0,10,0}}}) {
        contact.contacts[0].normal=normal;
        ++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;contact.sampled_at=landing.sampled_at;
        observe_physics(owner,landing,true,1.f/60);
        check(!native_port.frame(owner,landing,landing.sampled_at).physical.native_support,
              "side, inverted, missing and invalid normals cannot substitute board-surface support");
    }
    const auto advance_actions=[&] {
        ++landing.physics_step;++landing.sampled_at;landing.flip.step=landing.physics_step;
        contact.sampled_at=landing.sampled_at;
        observe_physics(owner,landing,true,1.f/60);
        return native_port.frame(owner,landing,landing.sampled_at);
    };
    // Run each steering refusal through the actual original-physics producer.
    // Repairing memory or polling cannot fill a missing cached observation.
    for(unsigned fault=0;fault<4;++fault) {
        steering_fixture::reads=0;steering_fixture::torn=fault==2;
        if(fault==0)put(action_config,steering::guid_prefix+steering::config_fields[0],std::uintptr_t{});
        if(fault==1)put(steering_properties[0],0,steering::property_guids[1]);
        if(fault==3)put(context_bytes,steering::turning,std::numeric_limits<float>::infinity());
        const auto unavailable=advance_actions();
        check(!unavailable.steering && unavailable.physical.rigid_body_pose_known &&
              !unavailable.interpretation_authoritative && !unavailable.verified_consumers &&
              !native_port.operations().interpretation && !available(),
              "missing foreign torn or nonfinite steering refuses only its observation and grants no authority");
        if(fault==2)check(steering_fixture::reads==2,
                         "actual original callback rejects unequal repeated steering reads");
        steering_fixture::torn=false;
        put(action_config,steering::guid_prefix+steering::config_fields[0],
            address(steering_properties[0])+steering::guid_prefix);
        put(steering_properties[0],0,steering::property_guids[0]);
        put(context_bytes,steering::turning,-.75f);
        const auto reads=steering_fixture::reads;
        check(!native_port.frame(owner,landing,landing.sampled_at).steering && steering_fixture::reads==reads,
              "repaired native memory cannot replace unavailable steering during input polling");
        observe_physics(owner,landing,true,1.f/60);
        check(!native_port.frame(owner,landing,landing.sampled_at).steering,
              "duplicate original callback cannot replace unavailable steering for the same physics token");
        check(advance_actions().steering.has_value(),
              "only a fresh original successor can publish repaired steering");
    }
    check(!advance_actions().competing_action,
          "actual port admits only an observed idle native action state");
    put(push_values,8,std::uint8_t{1});
    check(!native_port.frame(owner,landing,landing.sampled_at).competing_action,
          "duplicate input polling cannot replace the original action snapshot");
    check(advance_actions().competing_action,
          "whole native push ownership blocks Switch even without a short IsPushing event");
    put(push_values,8,std::uint8_t{0});
    observe_physics(owner,landing,true,1.f/60);
    check(native_port.frame(owner,landing,landing.sampled_at).competing_action,
          "duplicate original callback cannot replace already published action ownership");
    put(trick_values,8,std::uint8_t{1});
    check(advance_actions().competing_action,
          "native trick ownership independently blocks Switch");
    put(trick_values,8,std::uint8_t{0});put(push_property,0,dingosdk::NativePropertyGuid{});
    check(advance_actions().competing_action,
          "unknown native action identity cannot become idle admission");
    put(push_property,0,actions::action_guids[0]);
    check(native_port.frame(owner,landing,landing.sampled_at).competing_action,
          "a repaired descriptor cannot renew an unavailable original observation");
    check(!advance_actions().competing_action,
          "fresh authenticated idle actions clear only the competing-action gate");
    check(native_port.frame(owner,landing,landing.sampled_at+InputTiming::native_sample_lease_ms+1).competing_action,
          "expired physical observation cannot authorize idle action admission");
    // Exercise the actual frame join using this fixture's authenticated
    // cached physics readers, not a fabricated consumer-success mask.
    {
        const auto saved_source=native_port.published.source;
        const auto saved_ready=native_port.ready.load(),saved_support=native_port.support_ready.load();
        native_port.ready.store(true);native_port.support_ready.store(true);
        contact.contacts[0].normal={0,1,0};
        const auto routing=[&](PreferredRidingStance preferred,RelativeRidingStance relative,
                               bool mirrored,bool backwards,StanceVector axis=StanceVector{0,0,1}) {
            const RidingStance stance{preferred,relative};
            const bool basis=backwards!=mirrored;
            const bool preferred_mirror=preferred==PreferredRidingStance::goofy?mirrored:!mirrored;
            put(packet,a::frame_flags,std::array<std::uint8_t,5>{
                static_cast<std::uint8_t>(basis),0,static_cast<std::uint8_t>(mirrored),
                static_cast<std::uint8_t>(preferred_mirror),0});
            put(exported,a::exported_flags,std::array<std::uint8_t,3>{
                0,static_cast<std::uint8_t>(mirrored),static_cast<std::uint8_t>(preferred_mirror)});
            put(context_bytes,a::basis_context,basis?a::basis_mask:0u);
            put(context_bytes,a::mirrored_context,mirrored?a::mirrored_mask:0u);
            put(context_bytes,a::preferred_mirroring_context,preferred_mirror?a::preferred_mirroring_mask:0u);
            put(context_bytes,push::board_axis,axis);
            const float sign=basis?-1.f:1.f;
            for(auto& component:axis)component*=sign;
            put(context_bytes,push::push_axis,axis);put(context_bytes,push::direction_sign,sign);
            const float lead=stance.leading()==RidingFoot::left?.3f:-.3f;
            pose(rig_bodies,address(rig_physics),16,lead);pose(rig_bodies,address(rig_physics),20,-lead);
            const auto view=address(action_model)+a::model_state;
            StanceProperties properties;
            const std::array<bool,5> values{preferred==PreferredRidingStance::goofy,mirrored,backwards,false,
                relative==RelativeRidingStance::switch_stance};
            for(unsigned i=0;i<values.size();++i)properties[i]=dingosdk::NativeBoolObservation{values[i],view};
            const auto profile=StancePoseProfile::capture(properties,view,stance.leading());
            check(profile.has_value(),"routing fixture captures the existing local property profile");
            (void)advance_actions();
            native_port.published.source=NativeStancePort::Source{owner,*profile,address(board_physics),
                landing.generations.owner,landing.physics_step,landing.sampled_at};
            return native_port.frame(owner,landing,landing.sampled_at);
        };
        for(auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
        for(auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance}) {
            for(bool mirrored:{false,true}) {
                const auto observed=routing(preferred,relative,mirrored,mirrored);
                const auto& receipt=observed.push_routing;
                check(receipt.direction==StancePushDirection::forward &&
                      receipt.coverage()==StanceRoutingCoverage::native_push_input &&
                      receipt.stance==RidingStance{preferred,relative} && receipt.owner==observed.owner &&
                      receipt.physics_step==landing.physics_step && receipt.physics_at==landing.sampled_at &&
                      receipt.profile_step==landing.physics_step && receipt.profile_at==landing.sampled_at &&
                      receipt.provider==address(action_provider) && receipt.model==address(action_model) &&
                      receipt.config==configuration && receipt.view==address(action_model)+a::model_state &&
                      receipt.publication.packet==address(packet) && receipt.mirrored==mirrored &&
                      receipt.board_backwards==mirrored,
                      "paired commitment retains forward native push routing and exact owner/profile/view provenance");
                check(observed.stance_authoritative && !observed.interpretation_authoritative &&
                      !observed.interpretation.known() && !observed.verified_consumers &&
                      !native_port.operations().interpretation && !native_port.operations().complete() && !available(),
                      "partial push-input coverage never grants interpretation, action success or production RT");
            }
            const auto reversed=routing(preferred,relative,true,false);
            check(reversed.push_routing.direction==StancePushDirection::opposed &&
                  reversed.push_routing.coverage()==StanceRoutingCoverage::native_push_input,
                  "a Mirrored-only profile exposes its opposed authenticated push input without hiding the observation");
            const auto sideways=routing(preferred,relative,false,false,{1,0,0});
            check(sideways.push_routing.direction==StancePushDirection::sideways &&
                  sideways.push_routing.coverage()==StanceRoutingCoverage::native_push_input,
                  "an authenticated cached sideways push axis is distinct from an unavailable observation");
        }
        (void)routing(PreferredRidingStance::regular,RelativeRidingStance::natural,false,false);
        const auto coherent_source=*native_port.published.source;
        for(unsigned fault=0;fault<16;++fault) {
            native_port.published.source=coherent_source;
            auto& source=*native_port.published.source;
            if(fault==0)native_port.published.source.reset();
            if(fault==1)++source.skater.entity;
            if(fault==2)++source.skater.context;
            if(fault==3)++source.skater.rig;
            if(fault==4)++source.board;
            if(fault==5)++source.generation;
            if(fault==6)++source.step;
            if(fault==7)source.step=0;
            if(fault==8)++source.at;
            if(fault==9)source.at=0;
            if(fault==10)++source.profile.view;
            if(fault==11)source.profile.source_mirrored=true;
            if(fault==12)source.profile.board_backwards=true;
            if(fault==13)source.profile.source={PreferredRidingStance::goofy,RelativeRidingStance::natural};
            if(fault==15)--source.at;
            const auto at=landing.sampled_at+(fault==14?InputTiming::native_sample_lease_ms+1:0);
            const auto rejected=native_port.frame(owner,landing,at);
            check(rejected.push_routing.direction==StancePushDirection::unavailable &&
                  rejected.push_routing.coverage()==StanceRoutingCoverage::unavailable &&
                  !rejected.interpretation_authoritative && !rejected.verified_consumers && !available(),
                  "missing, mismatched, stale or foreign profile sources cannot qualify partial routing");
        }
        native_port.published.source=coherent_source;
        --native_port.published.source->step;--native_port.published.source->at;
        const auto historical=native_port.frame(owner,landing,landing.sampled_at);
        check(historical.push_routing.direction==StancePushDirection::forward &&
              historical.push_routing.profile_step==coherent_source.step-1 &&
              historical.push_routing.physics_step==coherent_source.step &&
              historical.push_routing.profile_at==coherent_source.at-1,
              "a fresh matching historical profile keeps its own clock instead of borrowing the current physics step");
        native_port.published.source->at=coherent_source.at;
        const auto shared_millisecond=native_port.frame(owner,landing,landing.sampled_at);
        check(shared_millisecond.push_routing.direction==StancePushDirection::forward &&
              shared_millisecond.push_routing.profile_step==coherent_source.step-1 &&
              shared_millisecond.push_routing.physics_step==coherent_source.step &&
              shared_millisecond.push_routing.profile_at==coherent_source.at &&
              shared_millisecond.push_routing.physics_at==coherent_source.at,
              "an older source step may share the current millisecond without losing either original clock");
        for(unsigned fault=0;fault<4;++fault) {
            (void)routing(PreferredRidingStance::regular,RelativeRidingStance::natural,false,false);
            if(fault==0)put(exported,a::exported_flags,std::array<std::uint8_t,3>{1,0,1});
            if(fault==1)put(push_values,8,std::uint8_t{1});
            if(fault==2)put(context_bytes,push::direction_sign,-1.f);
            if(fault==3)contact.contacts[0].normal={1,0,0};
            const auto rejected=advance_actions();
            check(rejected.push_routing.direction==StancePushDirection::unavailable &&
                  rejected.push_routing.coverage()==StanceRoutingCoverage::unavailable,
                  "unavailable publication, active action, invalid push producer or missing support cannot qualify neutral routing");
            put(push_values,8,std::uint8_t{0});contact.contacts[0].normal={0,1,0};
        }
        native_port.published.source=saved_source;
        native_port.ready.store(saved_ready);native_port.support_ready.store(saved_support);
    }
    cancel();check(!contact_subscription && !contact_owner_generation && !native_contacts::token &&
                   !physical_source.owner_observation(clock_owner,landing.generations.owner,landing.sampled_at) &&
                   !cleanup_source.owner_observation(clock_owner,cleanup.sampled_at),
                   "unowned OFF releases contacts and both original observer caches");
    steering_fixture::watched=0;steering_fixture::torn=false;
    native_contacts::test_snapshot={};owner=saved_owner;drive_reader=saved_drive_reader;image=saved_image;
    }
}
void commit_route_checks() {
    using namespace dingosdk::arcade_mode::native_stance;
    constexpr std::uintptr_t base=0x140000000;
    const auto saved_epoch=producer.epoch;producer.epoch=17;
    for(unsigned fault=0;fault<13;++fault) {
        producer.commit_route_attempts=0;ProducerRow row;
        row.local_view=row.owner_current=true;row.tag.epoch=producer.epoch;
        row.tag.mode=2;row.tag.source=0;row.before=0;row.after=row.requested=1;
        if(fault==1)row.property=1;
        if(fault==2)row.local_view=false;
        if(fault==3)row.owner_current=false;
        if(fault==4)row.tag.epoch=0;
        if(fault==5)--row.tag.epoch;
        if(fault==6)row.tag.mode=1;
        if(fault==7)row.tag.source=-1;
        if(fault==8)row.before=-1;
        if(fault==9)row.before=1;
        if(fault==10)row.after=0;
        if(fault==11)row.tag.source=1;
        if(fault==12)producer.commit_route_attempts=4;
        unsigned route_calls{};
        capture_commit_route(row,base,[&](void** frames,unsigned capacity) {
            ++route_calls;check(capacity==24,"commit route has a fixed unwind bound");
            frames[0]=reinterpret_cast<void*>(base+16);frames[1]=reinterpret_cast<void*>(base-1);
            frames[2]=reinterpret_cast<void*>(base+dingosdk::supported_build::game_image_size);
            frames[3]=reinterpret_cast<void*>(base+32);return 4u;
        });
        check((route_calls==1)==(fault==0),"only a current local mode2 inversion acquires a call route");
        check(row.commit_route_attempted==(fault==0),"unattempted route stays explicit");
        if(!fault)check(row.commit_route_depth==4 && row.commit_route_rvas[0]==16 &&
            row.commit_route_rvas[1]==0 && row.commit_route_rvas[2]==0 && row.commit_route_rvas[3]==32,
            "non-game frames retain their positions without false native attribution");
    }
    producer.commit_route_attempts=0;unsigned route_calls{};
    for(unsigned i=0;i<6;++i) {
        ProducerRow row;row.local_view=row.owner_current=true;row.tag.epoch=producer.epoch;
        row.tag.mode=2;row.tag.source=0;row.before=0;row.after=row.requested=1;
        capture_commit_route(row,base,[&](void**,unsigned) {++route_calls;return 0u;});
        check(row.commit_route_attempted==(i<4) && !row.commit_route_depth,
            "failed unwinds remain explicit and consume the finite event budget");
    }
    check(route_calls==4,"no capture can unwind more than four commitment events");
    producer.commit_route_attempts=0;producer.epoch=saved_epoch;
}
std::uintptr_t original(std::uintptr_t secondary,std::uintptr_t model,std::uint8_t value) {
    ++calls;check(GetLastError()==123,"native caller last-error preserved on entry");
    check(secondary==expected_secondary && model==expected_model,"native arguments preserved");
    requested=cell=value;SetLastError(345);return 0x12345678;
}
std::uintptr_t factory(std::uintptr_t secondary,std::uintptr_t output,std::uintptr_t context) {
    ++factory_calls;check(GetLastError()==123,"factory native entry last-error preserved");
    check(secondary==factory_secondary && output==factory_output && context==factory_context,
          "factory forwards all native arguments");
    std::memcpy(reinterpret_cast<void*>(output),&factory_actor,sizeof(factory_actor));
    if(factory_effect==1)owner_available=false;
    if(factory_effect==2)++dingosdk::arcade_mode::native_stance::producer.epoch;
    SetLastError(345);return factory_effect==3?0:output;
}
std::uintptr_t blend(std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    using namespace dingosdk::arcade_mode::native_stance;
    ++blend_calls;check(GetLastError()==123,"blendspace original last-error preserved on entry");
    check(controller==blend_controller && output==blend_output && context==blend_context && delta==1.0f,
          "blendspace native arguments and floating point delta preserved");
    (void)observe_bool_setter(expected_secondary,expected_model,1);
    float tick{};std::memcpy(&tick,reinterpret_cast<const void*>(blend_master+0x1c),sizeof(tick));++tick;
    std::memcpy(reinterpret_cast<void*>(blend_master+0x1c),&tick,sizeof(tick));
    if(blend_effect==1)owner_available=false;
    if(blend_effect==2)++producer.epoch;
    SetLastError(345);return 0x12345678;
}

std::uintptr_t tag(std::uintptr_t asset,std::uintptr_t unused2,std::uintptr_t unused3,std::uintptr_t model,std::uintptr_t snapshot) {
    using namespace dingosdk::arcade_mode::native_stance;
    ++tag_calls;check(GetLastError()==123,"tag preserves caller last-error");
    check(asset==tag_asset && unused2==23 && unused3==37 && model==producer.model && snapshot==tag_snapshot,
          "tag forwards all consumed arguments and opaque unused integer slots");
    check(executing_bool_tag.tag==asset && executing_bool_tag.snapshot==snapshot && executing_bool_tag.mode==2,
          "tag source view and mode are scoped to this original evaluation");
    (void)observe_bool_setter(expected_secondary,expected_model,1);
    SetLastError(345);return 0x12345678;
}
std::uintptr_t stateflow(std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    using namespace dingosdk::arcade_mode::native_stance;
    ++stateflow_calls;check(GetLastError()==123,"StateFlow preserves caller last-error");
    check(controller==graph_controller && output==graph_output && delta==1.0f && context==graph_context,
          "StateFlow forwards controller, output, floating delta and context");
    check(executing_stateflow.sample.controller==controller && executing_stateflow.sample.mirrored==1,
          "native parent scope retains inherited mirroring");
    return observe_blendspace_evaluate(blend_controller,blend_output,delta,blend_context);
}

unsigned onboard_effect{},onboard_calls{};
std::uintptr_t onboard_controller{},onboard_context{},onboard_node{},onboard_other_node{},onboard_other_child{},onboard_model_cell{};
std::uintptr_t onboard_original(std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    using namespace dingosdk::arcade_mode::native_stance;
    namespace a=dingosdk::game::build::v20260929::stateflow_mirroring;
    namespace n=dingosdk::game::build::v20260929::native_actor;
    ++onboard_calls;
    check(GetLastError()==123 && controller==onboard_controller && output==0x50000 &&
          delta==1.f && context==onboard_context,"onboard wrapper preserves original call and caller error");
    const auto put=[](std::uintptr_t address,const auto& value){std::memcpy(reinterpret_cast<void*>(address),&value,sizeof(value));};
    if(onboard_effect==1)put(onboard_node+a::node_controller,onboard_other_child);
    if(onboard_effect==2)put(onboard_controller+n::stateflow_child,onboard_other_node);
    if(onboard_effect==3)put(onboard_node+a::node_evaluation_mirrored,std::uint8_t{1});
    if(onboard_effect==4)put(onboard_node+a::node_suppressed,std::uint8_t{1});
    if(onboard_effect==5)owner_available=false;
    if(onboard_effect==6)++producer.epoch;
    if(onboard_effect==7)producer.until=GetTickCount64();
    if(onboard_effect==8)++cleanup_proof.observed.owner_generation;
    if(onboard_effect==9)producer.pending=false;
    if(onboard_effect==10) {
        ++cleanup_proof.observed.physics_step;
        cleanup_proof.observed.airborne=true;cleanup_proof.observed.state=200;
    }
    SetLastError(345);return 0x11223344;
}
void onboard_checks() {
    using namespace dingosdk;
    using namespace dingosdk::arcade_mode;
    using namespace dingosdk::arcade_mode::native_stance;
    namespace a=game::build::v20260929::stateflow_mirroring;
    namespace n=game::build::v20260929::native_actor;
    namespace values=game::build::v20260929::animation_values;
    const auto saved_owner=owner;const auto saved_proof=cleanup_proof;
    const auto address=[](auto& bytes){return reinterpret_cast<std::uintptr_t>(bytes.data());};
    const auto put=[](auto& bytes,std::size_t offset,const auto& value){std::memcpy(bytes.data()+offset,&value,sizeof(value));};
    std::vector<unsigned char> image_bytes(a::graph_interface_type+a::setter_slot+8-a::node_type);
    std::array<unsigned char,values::model+sizeof(std::uintptr_t)> core_bytes{};
    std::array<unsigned char,0x80> model_bytes{},context_bytes{},evaluation{},child{},other_child{};
    std::array<unsigned char,0xc0> graph{},asset{},node{},other_node{};
    const auto base=address(image_bytes)-a::node_type;
    owner={base,0x20000,address(core_bytes),address(context_bytes),0x30000};
    put(core_bytes,values::model,address(model_bytes));
    put(image_bytes,a::graph_interface_type+a::setter_slot-a::node_type,base+a::graph_setter);
    put(image_bytes,a::node_interface_type+a::setter_slot-a::node_type,base+a::node_setter);
    put(graph,0,base+n::stateflow_type);put(graph,n::stateflow_asset,address(asset)+16);
    put(graph,a::interface_offset,base+a::graph_interface_type);
    put(graph,n::stateflow_mirrored,std::uint8_t{1});
    put(asset,16,base+n::stateflow_asset_type);put(asset,0,stance_graph_guid);
    put(child,0,base+0x100);put(other_child,0,base+0x200);
    onboard_controller=address(graph);onboard_context=address(evaluation);
    onboard_node=address(node);onboard_other_node=address(other_node);onboard_other_child=address(other_child);
    onboard_model_cell=owner.core+values::model;
    const auto reset=[&] {
        onboard_clock_fixture::offset=0;
        owner_available=true;producer.owner=owner;producer.model=address(model_bytes);
        put(core_bytes,values::model,address(model_bytes));
        producer.pending=true;producer.until=GetTickCount64()+5000;++producer.epoch;
        producer.onboard_count=producer.onboard_drained=0;
        producer.onboard_started=producer.onboard_paired=producer.onboard_unattributed=0;
        producer.dropped=0;onboard_effect=0;
        onboard_read_fixture::watched=onboard_read_fixture::alternate=0;
        onboard_read_fixture::reads=0;onboard_read_fixture::aba=false;onboard_read_fixture::after_read=nullptr;
        put(asset,0,stance_graph_guid);
        put(graph,n::stateflow_child,address(node));
        for(auto* target:{&node,&other_node}) {
            target->fill(0);put(*target,0,base+a::node_type);
            put(*target,a::interface_offset,base+a::node_interface_type);
            put(*target,a::node_controller,address(child));
            put(*target,a::node_mirrored,std::uint8_t{1});
        }
        put(evaluation,n::evaluation_view,address(model_bytes)+values::model_state);
        NativeInputFrame frame;frame.valid=true;frame.owner={owner.base,owner.entity,owner.core,owner.context,owner.rig};
        frame.owner_generation=7;frame.physics_step=19;frame.sampled_at=GetTickCount64();frame.state=100;
        cleanup_proof=MotionCleanupProof{frame};
    };
    const auto invoke=[&] {
        const auto calls_before_onboard=onboard_calls;const auto outer=executing_stateflow;
        SetLastError(123);
        check(observe_stateflow_evaluate(&onboard_original,onboard_controller,0x50000,1.f,onboard_context)==0x11223344 &&
              GetLastError()==345 && onboard_calls==calls_before_onboard+1 &&
              executing_stateflow.epoch==outer.epoch && executing_stateflow.invocation==outer.invocation,
              "onboard capture forwards one native call/result/error and restores TLS scope");
    };
    reset();invoke();
    check(producer.onboard_count==1 && producer.onboard_started==1 && producer.onboard_paired==1,
          "matching onboard callback has one bounded paired row");
    const auto& stable=producer.onboard[0];
    check(stable.before.binding && stable.after.binding && stable.binding_unchanged &&
          stable.before.local_view && stable.after.local_view && stable.within_window &&
          stable.physics_continuous && stable.before.physics.physics_step==19 &&
          stable.native_result==0x11223344,"stable onboard binding retains actual original physics and native return");
    for(unsigned effect:{1u,2u,3u,4u}) {
        reset();onboard_effect=effect;invoke();
        check(producer.onboard_count==1 && !producer.onboard[0].binding_unchanged &&
              producer.onboard[0].after.graph.has_value(),"replaced child/node/evaluation basis or unavailable binding remains a raw paired row");
        if(effect==4)check(!producer.onboard[0].after.binding,"suppressed native node is unavailable, never substituted");
    }
    reset();onboard_read_fixture::watched=address(graph)+n::stateflow_child;
    onboard_read_fixture::alternate=address(other_node);onboard_read_fixture::aba=true;invoke();
    check(producer.onboard_count==1 && producer.onboard[0].before.graph_stable &&
          producer.onboard[0].before.binding && producer.onboard[0].before.binding->node==address(other_node) &&
          producer.onboard[0].before.graph->child==address(node) &&
          !producer.onboard[0].before.binding_stable && !producer.onboard[0].binding_unchanged,
          "ABA graph and binding reads retain raw mismatch without claiming stable correspondence");
    reset();onboard_read_fixture::watched=address(graph)+n::stateflow_child;
    onboard_read_fixture::after_read=[]{owner_available=false;};invoke();
    check(producer.onboard_count==1 && !producer.onboard[0].before.owner_current &&
          !producer.onboard[0].before.local_view && !producer.onboard[0].before.physics.valid,
          "owner lost during boundary reads clears local and physics attribution");
    reset();onboard_read_fixture::watched=address(graph)+n::stateflow_child;
    onboard_read_fixture::after_read=[] {
        const std::uintptr_t missing{};
        std::memcpy(reinterpret_cast<void*>(onboard_model_cell),&missing,sizeof(missing));
    };invoke();
    check(!producer.onboard[0].before.owner_current && !producer.onboard[0].before.local_view &&
          !producer.onboard[0].before.physics.valid && producer.onboard_unattributed==1,
          "model changed during reads cannot preserve local or original-physics attribution");
    reset();put(evaluation,n::evaluation_view,address(model_bytes)+values::model_state+8);invoke();
    check(producer.onboard_count==1 && producer.onboard_unattributed==1 &&
          !producer.onboard[0].before.local_view && producer.onboard[0].before.binding &&
          producer.onboard[0].binding_unchanged,"foreign matching graph stays explicitly foreign even with stable binding");
    reset();put(node,a::node_suppressed,std::uint8_t{1});invoke();
    check(producer.onboard_count==1 && !producer.onboard[0].before.binding &&
          producer.onboard[0].before.graph && !producer.onboard[0].binding_unchanged,
          "unknown matching binding retains its original raw graph");
    reset();onboard_effect=5;invoke();
    check(producer.onboard_count==1 && !producer.onboard[0].after.owner_current &&
          !producer.onboard[0].after.physics.valid && producer.onboard[0].after.graph,
          "owner change retains raw callback without attributing physics");
    reset();onboard_effect=8;invoke();
    check(producer.onboard_count==1 && !producer.onboard[0].physics_continuous &&
          producer.onboard[0].after.physics.owner_generation==8,"cleanup generation change is preserved, not joined");
    reset();onboard_effect=10;invoke();
    check(producer.onboard[0].physics_continuous && producer.onboard[0].after.physics.airborne &&
          producer.onboard[0].after.physics.physics_step==20,"ground-to-air proof preserves its own original cleanup clock");
    reset();onboard_read_fixture::watched=onboard_model_cell;
    onboard_read_fixture::after_read=[]{onboard_clock_fixture::offset=151;};invoke();
    const auto& aged=producer.onboard[0];
    check(aged.before.physics.valid && !aged.after.physics.valid && !aged.physics_continuous &&
          aged.after.physics.physics_step==19 && aged.after.binding && aged.binding_unchanged &&
          aged.within_window && aged.after.read_completed_ms>=aged.after.physics.sampled_at+151 &&
          aged.after.read_completed_ms>aged.after_ms,
          "copied original-physics proof aging past 150ms stays raw but unavailable at read completion");
    reset();producer.until=GetTickCount64()+25;
    const auto fixed_until=producer.until.load();
    onboard_read_fixture::watched=onboard_model_cell;
    onboard_read_fixture::after_read=[]{onboard_clock_fixture::offset=50;};invoke();
    const auto& expired=producer.onboard[0];
    check(expired.before_ms<=expired.before.read_completed_ms &&
          expired.before.read_completed_ms<=expired.after_ms &&
          expired.after_ms<fixed_until && expired.after.read_completed_ms>=fixed_until &&
          !expired.within_window && expired.after.physics.valid && expired.after.binding &&
          producer.onboard_paired==1,
          "boundary completion crossing fixed window remains explicit despite fresh copied physics");
    reset();onboard_effect=7;invoke();
    check(producer.onboard_count==1 && !producer.onboard[0].within_window &&
          producer.onboard_paired==1,"late return stays explicit and cannot qualify current continuity");
    for(unsigned effect:{6u,9u}) {
        reset();onboard_effect=effect;invoke();
        check(!producer.onboard_count && producer.onboard_started==1 && !producer.onboard_paired,
              "replaced or closed epoch leaves entry unpaired without cross-capture attribution");
    }
    reset();cleanup_proof={};invoke();
    check(producer.onboard_count==1 && !producer.onboard[0].before.physics.valid &&
          !producer.onboard[0].physics_continuous,"missing original physics does not discard graph or invent a clock");
    reset();producer.onboard_count=producer.onboard.size();invoke();
    check(producer.onboard_count==producer.onboard.size() && producer.dropped==1 &&
          producer.onboard_paired==1,"onboard fixed buffer loss is explicit and bounded");
    reset();put(asset,0,std::array<std::uint32_t,4>{1,2,3,4});invoke();
    check(!producer.onboard_count && !producer.onboard_started,"unselected graph creates no onboard claim");
    reset();
    for(unsigned i=0;i<18;++i)invoke();
    producer.until=0;producer.drained=producer.count;producer.actors_drained=producer.actor_count;
    producer.factories_drained=producer.factory_count;producer.blendspaces_drained=producer.blendspace_count;
    producer.launches_drained=producer.launch_count;
    drain_producers();
    check(producer.pending && producer.onboard_drained==16 && producer.onboard_count==18,
          "capture cannot end before its bounded onboard drain is complete");
    drain_producers();
    check(!producer.pending && producer.onboard_drained==18 && producer.onboard_started==producer.onboard_paired &&
          producer.dropped==0,"final onboard drain preserves paired and loss counts before end");
    onboard_read_fixture::watched=0;onboard_read_fixture::after_read=nullptr;
    onboard_clock_fixture::offset=0;
    std::cout<<"OnboardRow host bytes="<<sizeof(OnboardRow)<<"; drain rows use heap storage\n";
    owner=saved_owner;owner_available=true;cleanup_proof=saved_proof;
    producer.pending=false;producer.until=0;producer.onboard_count=producer.onboard_drained=0;
}

}
namespace dingosdk {
bool no_bail_skater(NoBailSkater& value) noexcept {value=fixture::owner;return fixture::owner_available;}
HookStatus WINAPI hook_prepare(void*,void*,void**) {return HookNotInitialized;}
HookStatus WINAPI hook_enable(void*) {return HookNotInitialized;}
HookStatus WINAPI hook_disable(void*) {return HookNotInitialized;}
HookStatus WINAPI hook_remove(void*) {return HookNotInitialized;}
HookStatus WINAPI hook_queue_enable(void*) {return HookNotInitialized;}
HookStatus WINAPI hook_apply_queued() {return HookNotInitialized;}
HookBatch::HookBatch() noexcept=default;
HookBatch::~HookBatch()=default;
}
namespace dingosdk::supported_build {bool running_image_matches(std::uintptr_t) noexcept{return true;}}
namespace dingosdk::profile_runtime {thread_local std::uintptr_t executing_expression{};}
namespace dingosdk::logging {
bool enabled(Level) noexcept{return false;}
void write(Level,Context,Channel,std::string_view) noexcept{}
void write(Level,Channel,std::string_view) noexcept{}
}
#include "arcade_launch_observation_tests.h"
int main() {
    using namespace dingosdk::arcade_mode::native_stance;
    using fixture::check;
    alignas(8) std::array<std::uint8_t,0x700> core{};
    alignas(8) std::array<std::uint8_t,0x100> model{},descriptor{};
    const auto address=[](auto& bytes){return reinterpret_cast<std::uintptr_t>(bytes.data());};
    const auto put=[](auto& bytes,std::size_t at,auto value){std::memcpy(bytes.data()+at,&value,sizeof(value));};
    fixture::owner={0x140000000,0x20000,address(core),0,0};
    put(core,animation::model,address(model));
    fixture::expected_secondary=address(descriptor)+animation::secondary_type;
    fixture::expected_model=address(model)+animation::model_state;
    original_bool_setter=&fixture::original;
    fixture::commit_route_checks();
    const auto invoke=[&](std::uint8_t value) {
        const auto before=fixture::calls;SetLastError(123);
        const auto result=observe_bool_setter(fixture::expected_secondary,fixture::expected_model,value);
        check(fixture::calls==before+1 && result==0x12345678 && fixture::requested==value && GetLastError()==345,
              "original called exactly once; result, requested byte and native last-error retained");
    };
    invoke(0);check(producer.count==0,"disabled observer forwards without a row");
    producer.owner=fixture::owner;producer.model=address(model);producer.pending=true;
    producer.descriptors[0]=address(descriptor);producer.until=GetTickCount64()+5000;
    invoke(1);
    check(producer.count==1 && producer.rows[0].property==0 && producer.rows[0].requested==1 &&
          producer.rows[0].owner_current && producer.rows[0].before==-1 && producer.rows[0].after==-1,
          "missing model values stay unknown while the real setter receipt is retained");
    producer.descriptors[0]=0;invoke(0);check(producer.count==1,"unselected descriptor is not captured");
    producer.descriptors[0]=address(descriptor);++fixture::expected_model;
    invoke(1);check(producer.count==2 && !producer.rows[1].local_view && producer.rows[1].view==fixture::expected_model,
        "foreign setter view is retained explicitly without ownership attribution");--fixture::expected_model;
    producer.count=1;
    producer.until=GetTickCount64()-1;invoke(0);check(producer.count==1,"expired observer forwards without a row");
    producer.until=GetTickCount64()+5000;fixture::owner_available=false;
    invoke(1);check(!producer.until.load() && producer.count==1,"owner loss stops observation without suppressing native execution");
    fixture::owner_available=true;producer.until=GetTickCount64()+5000;
    producer.count=producer.rows.size();const auto dropped=producer.dropped.load();
    invoke(0);check(producer.dropped.load()==dropped+1,"full buffer reports loss and still forwards the setter");
    // Exercise the real finite actor capture using the same local model view.
    namespace actor_layout=dingosdk::game::build::v20260929::arcade_held_flip;
    alignas(8) std::array<std::uint8_t,0x100> actor{},actor_asset{},parameters{};
    alignas(8) std::array<std::uint8_t,0x20> evaluation{};
    const auto asset=address(actor_asset)+16;
    put(actor,actor_layout::actor_asset,asset);
    put(actor,actor_layout::actor_time,0.0f);put(actor,actor_layout::actor_duration,108.0f);
    put(actor_asset,16,fixture::owner.base+actor_layout::actor_type);
    put(actor_asset,0,std::array<std::uint32_t,4>{1,2,3,4});
    put(evaluation,actor_layout::evaluation_view,fixture::expected_model);
    namespace initialization=dingosdk::game::build::v20260929::native_actor;
    put(parameters,0,fixture::owner.base+initialization::parameters_type);
    put(parameters,initialization::parameters_interface,fixture::owner.base+initialization::parameters_interface_type);
    put(parameters,initialization::scale,1.0f);
    put(parameters,initialization::mirrored,std::uint8_t{1});
    put(actor,initialization::actor_mirrored,std::uint8_t{1});
    put(actor_asset,16+initialization::asset_content_flags,std::uint32_t{2114});
    producer.epoch=1;producer.until=GetTickCount64()+5000;
    SetLastError(123);
    observed_actor_initialized(address(actor),0.0f,fixture::expected_model,address(parameters));
    check(producer.actor_count==1 && producer.actors[0].initialized &&
          producer.actors[0].parameters==address(parameters) && GetLastError()==123,
          "native actor initialization is observed with original parameters and last-error");
    check(producer.actors[0].initialization.status==dingosdk::NativeActorParameterStatus::valid &&
          producer.actors[0].initialization.mirrored==1 && producer.actors[0].actor_mirrored==1 &&
          producer.actors[0].content_flags_known && producer.actors[0].content_flags==2114,
          "native initialization fields are decoded separately from persistent stance");
    const auto ticket=before_actor_evaluate(address(actor),address(evaluation),1.0f);
    check(ticket.epoch==1 && ticket.before.tick==0,"evaluation ticket retains the actual before tick");
    put(actor,actor_layout::actor_time,1.0f);
    after_actor_evaluate(ticket,address(evaluation));
    check(producer.actor_count==2 && !producer.actors[1].initialized &&
          producer.actors[1].before_tick==0 && producer.actors[1].sample.tick==1 && GetLastError()==123,
          "same original actor evaluation retains positive advancement without declaring completion");
    put(evaluation,actor_layout::evaluation_view,fixture::expected_model+8);
    check(!before_actor_evaluate(address(actor),address(evaluation),1.0f).epoch,
          "foreign animation model cannot issue a capture ticket");
    check(producer.actor_foreign_view==1,"foreign-view exclusion is reported rather than hidden by zero rejects");
    put(evaluation,actor_layout::evaluation_view,fixture::expected_model);
    const auto changed=before_actor_evaluate(address(actor),address(evaluation),1.0f);
    put(actor_asset,0,std::array<std::uint32_t,4>{9,2,3,4});
    const auto rejected=producer.actor_rejected;
    after_actor_evaluate(changed,address(evaluation));
    check(producer.actor_count==2 && producer.actor_rejected==rejected+1,
          "replaced asset identity rejects an outstanding actor evaluation");
    ++producer.epoch;after_actor_evaluate(ticket,address(evaluation));
    check(producer.actor_count==2,"old capture ticket cannot attach to a new capture");
    producer.actor_count=producer.actors.size();
    const auto actor_dropped=producer.dropped.load();
    observed_actor_initialized(address(actor),0.0f,fixture::expected_model,0);
    check(producer.dropped.load()==actor_dropped+1,"actor capacity loss is explicit");
    // The actual factory wrapper observes the creator before either the ordinary
    // actor or optimized clip-controller branch; it never chooses that branch.
    alignas(8) std::array<std::uint8_t,0x30> construction{};
    std::uintptr_t output{};
    const std::array<std::uintptr_t,3> construction_words{0x22000000,0x23000000,0x24000000};
    const std::array<std::uintptr_t,3> retained_words{0x22000000,0x25000000,0x26000000};
    put(construction,0,construction_words);put(actor,initialization::controller_owner,retained_words);
    put(construction,initialization::construction_parameters,address(parameters));
    put(construction,initialization::construction_view,fixture::expected_model);
    put(actor_asset,16+initialization::factory_interface,fixture::owner.base+initialization::factory_interface_type);
    put(actor_asset,16+initialization::asset_loop_point,-1.0f);
    put(actor,0,fixture::owner.base+0x61b9ea0);
    fixture::factory_secondary=asset+initialization::factory_interface;
    fixture::factory_output=reinterpret_cast<std::uintptr_t>(&output);
    fixture::factory_context=address(construction);fixture::factory_actor=address(actor);
    original_actor_factory=&fixture::factory;
    const auto factory_invoke=[&] {
        const auto calls=fixture::factory_calls;SetLastError(123);
        const auto result=observe_actor_factory(fixture::factory_secondary,fixture::factory_output,fixture::factory_context);
        check(fixture::factory_calls==calls+1 && result==(fixture::factory_effect==3?0:fixture::factory_output) &&
              output==fixture::factory_actor && GetLastError()==345,
              "factory called exactly once with original output slot, result and last-error");
    };
    producer.until=0;factory_invoke();check(!producer.factory_count,"OFF observer adds no factory rows");
    producer.until=GetTickCount64()+5000;factory_invoke();
    check(producer.factory_count==1 && producer.factories[0].local_view &&
          producer.factories[0].asset==asset && producer.factories[0].actor==address(actor) &&
          producer.factories[0].runtime_type==0x61b9ea0 && producer.factories[0].result_readable &&
          producer.factories[0].parameter_status==dingosdk::NativeActorParameterStatus::valid &&
          producer.factories[0].content_flags==2114 && producer.factories[0].loop_point==-1.0f,
          "factory retains exact asset, native path result and concrete initialization status");
    check(producer.factories[0].construction_readable && producer.factories[0].construction_stable &&
          producer.factories[0].construction==construction_words && producer.factories[0].retained_readable &&
          producer.factories[0].retained==retained_words && !producer.factories[0].local_before &&
          !producer.factories[0].local_after,
          "actual factory wrapper preserves both provider words without inventing unavailable physical source ownership");
    // A returned controller of another native type remains observation, not a
    // claim that ordinary actor hooks covered it or that stance was committed.
    put(actor,0,fixture::owner.base+0x619b4f0);
    put(construction,initialization::construction_view,fixture::expected_model+8);
    factory_invoke();
    check(producer.factory_count==2 && !producer.factories[1].local_view &&
          producer.factories[1].runtime_type==0x619b4f0 && !producer.factories[1].retained_readable,
          "foreign view and alternate returned runtime type remain explicitly distinct");
    put(construction,initialization::construction_view,fixture::expected_model);
    fixture::factory_actor=0;factory_invoke();
    check(producer.factory_count==3 && producer.factories[2].result_readable && !producer.factories[2].actor,
          "native null result is retained without inventing a controller");
    fixture::factory_actor=address(actor);fixture::factory_effect=3;factory_invoke();
    check(producer.factory_count==4 && !producer.factories[3].result_readable,
          "unexpected native return slot is not dereferenced or treated as a controller");
    fixture::factory_effect=1;const auto factory_rejected=producer.factory_rejected;factory_invoke();
    check(producer.factory_count==4 && producer.factory_rejected==factory_rejected+1,
          "owner replacement rejects the factory pair without suppressing original execution");
    fixture::owner_available=true;fixture::factory_effect=2;factory_invoke();
    check(producer.factory_count==4,"factory result cannot attach to a later capture epoch");
    fixture::factory_effect=0;
    put(actor_asset,16+initialization::factory_interface,std::uintptr_t{});factory_invoke();
    check(producer.factory_count==4,"unauthenticated factory interface is forwarded but not captured");
    put(actor_asset,16+initialization::factory_interface,fixture::owner.base+initialization::factory_interface_type);
    producer.until=GetTickCount64()-1;factory_invoke();
    check(producer.factory_count==4,"expired factory capture still forwards native execution");
    producer.until=GetTickCount64()+5000;producer.factory_count=producer.factories.size();
    const auto factory_dropped=producer.dropped.load();factory_invoke();
    check(producer.dropped.load()==factory_dropped+1,"factory capacity loss is explicit");
    producer.factories_drained=producer.factory_count;
    alignas(8) std::array<std::uint8_t,0x100> blendspace{},blend_asset{},subject{};
    put(blendspace,0,fixture::owner.base+initialization::blendspace_type);
    put(blendspace,initialization::blendspace_asset,address(blend_asset)+16);
    put(blendspace,initialization::blendspace_master,address(actor));
    put(blendspace,initialization::blendspace_subject,address(subject));
    put(blend_asset,16,fixture::owner.base+initialization::blendspace_asset_type);
    put(blend_asset,0,contract::shuffle_blendspace_guid_words);
    put(subject,0,fixture::owner.base+0x1234);
    put(actor,0,fixture::owner.base+initialization::actor_runtime_types[0]);
    fixture::blend_controller=address(blendspace);fixture::blend_output=0x50000;
    fixture::blend_context=address(evaluation);fixture::blend_master=address(actor);
    original_blendspace_evaluate=&fixture::blend;
    producer.count=producer.drained=0;producer.until=GetTickCount64()+5000;
    const auto blend_invoke=[&] {
        const auto calls=fixture::blend_calls;SetLastError(123);
        const auto result=observe_blendspace_evaluate(fixture::blend_controller,fixture::blend_output,1.0f,fixture::blend_context);
        check(fixture::blend_calls==calls+1 && result==0x12345678 && GetLastError()==345,
              "blendspace original result and last-error preserved exactly once");
    };
    executing_blendspace={999,1,2,3,4};blend_invoke();
    check(executing_blendspace.epoch==999 && executing_blendspace.controller==1,
          "nested scope restores the previous thread-local correlation");
    check(producer.blendspace_count==1 && producer.blendspaces[0].local_view &&
          producer.blendspaces[0].after.master_tick==producer.blendspaces[0].before.master_tick+1,
          "native master advancement is paired through the owning blendspace");
    check(producer.count==1 && producer.rows[0].blendspace.controller==address(blendspace) &&
          producer.rows[0].blendspace.master==address(actor) && producer.rows[0].blendspace.subject==address(subject),
          "original setter is correlated with its active master and pose subject");
    put(evaluation,actor_layout::evaluation_view,fixture::expected_model+8);blend_invoke();
    check(producer.blendspace_count==2 && !producer.blendspaces[1].local_view &&
          producer.rows[1].blendspace.view==fixture::expected_model+8,
          "foreign graph view stays explicit even when its event reaches the local property");
    put(evaluation,actor_layout::evaluation_view,fixture::expected_model);
    put(blend_asset,0,std::array<std::uint32_t,4>{1,2,3,4});blend_invoke();
    check(producer.blendspace_count==2 && !producer.rows[2].blendspace.controller,
          "unselected nested graph cannot inherit another graph correlation");
    put(blend_asset,0,contract::shuffle_blendspace_guid_words);
    fixture::blend_effect=1;blend_invoke();
    check(producer.blendspace_count==2 && !producer.until.load(),"owner loss rejects graph completion and closes capture");
    fixture::owner_available=true;producer.until=GetTickCount64()+5000;fixture::blend_effect=2;blend_invoke();
    check(producer.blendspace_count==2,"graph pair cannot attach to a later capture epoch");
    fixture::blend_effect=0;executing_blendspace={};producer.blendspace_count=producer.blendspaces.size();
    const auto blend_dropped=producer.dropped.load();blend_invoke();
    check(producer.dropped.load()==blend_dropped+1,"graph buffer overflow remains explicit");
    // Exercise both scoped wrappers through the actual production entry points.
    producer.blendspace_count=0;producer.count=0;producer.until=GetTickCount64()+5000;
    alignas(8) std::array<std::uint8_t,0xc0> graph{},graph_asset{},tag_asset{};
    put(graph,0,fixture::owner.base+initialization::stateflow_type);
    put(graph,initialization::stateflow_asset,address(graph_asset)+16);
    put(graph,initialization::stateflow_child,address(blendspace));
    put(graph,initialization::stateflow_mirrored,std::uint8_t{1});
    put(graph_asset,16,fixture::owner.base+initialization::stateflow_asset_type);
    put(graph_asset,0,std::array<std::uint32_t,4>{9,8,7,6});
    fixture::graph_controller=address(graph);fixture::graph_context=address(evaluation);fixture::graph_output=fixture::blend_output;
    SetLastError(123);
    check(observe_stateflow_evaluate(&fixture::stateflow,fixture::graph_controller,fixture::graph_output,1.0f,fixture::graph_context)==0x12345678 &&
          GetLastError()==345 && fixture::stateflow_calls==1 && !executing_stateflow.epoch,
          "StateFlow original result, last-error and outer scope survive exactly one call");
    check(producer.blendspaces[0].parent.sample.controller==address(graph) &&
          producer.blendspaces[0].parent.sample.guid[0]==9,"shuffle evaluation retains actual enclosing parent graph");
    check(producer.rows[0].parent.sample.controller==address(graph) &&
          producer.rows[0].parent.sample.guid[0]==9,"commitment producer retains parent without actor identity inference");
    put(blend_asset,0,std::array<std::uint32_t,4>{1,2,3,4});
    put(evaluation,actor_layout::evaluation_view,fixture::expected_model+8);
    const auto parent_row=producer.count;SetLastError(123);
    (void)observe_stateflow_evaluate(&fixture::stateflow,fixture::graph_controller,fixture::graph_output,1.0f,fixture::graph_context);
    check(!producer.rows[parent_row].blendspace.controller &&
          producer.rows[parent_row].parent.sample.controller==address(graph) &&
          producer.rows[parent_row].parent.sample.view==fixture::expected_model+8 && producer.rows[parent_row].local_view,
          "unselected blendspace cannot hide the actual parent; foreign graph view stays distinct from local setter");
    executing_stateflow={producer.epoch-1,{}};executing_stateflow.sample.controller=address(graph);
    const auto stale_parent_row=producer.count;invoke(1);
    check(!producer.rows[stale_parent_row].parent.epoch,"a previous capture parent cannot attach to the current producer");
    executing_stateflow={};put(evaluation,actor_layout::evaluation_view,fixture::expected_model);
    put(blend_asset,0,contract::shuffle_blendspace_guid_words);
    put(tag_asset,initialization::bool_tag_descriptor,address(descriptor)|4);
    put(tag_asset,initialization::bool_tag_mode,std::uint32_t{2});
    fixture::tag_asset=address(tag_asset);fixture::tag_snapshot=fixture::expected_model+8;
    original_bool_tag_evaluate=&fixture::tag;
    SetLastError(123);const auto tag_row=producer.count;
    check(observe_bool_tag_evaluate(fixture::tag_asset,23,37,producer.model,fixture::tag_snapshot)==0x12345678 &&
          GetLastError()==345 && fixture::tag_calls==1 && !executing_bool_tag.epoch,
          "tag original result, last-error and outer scope survive exactly one call");
    check(producer.rows[tag_row].tag.tag==fixture::tag_asset && producer.rows[tag_row].tag.snapshot==fixture::tag_snapshot &&
          producer.rows[tag_row].tag.mode==2 && producer.rows[tag_row].tag.source==-1,
          "local write is correlated with actual tag source, preserving unknown saved value");
    check(!producer.rows[tag_row].tag.dispatch,"an unrelated saved view is retained without attributing a native collection");
    alignas(8) std::array<std::uint8_t,0x910> tag_collection{};
    alignas(8) std::array<std::uint8_t,0x80> collection_asset{},tag_entries{},tag_flags{},tag_queue{};
    put(tag_collection,0,fixture::owner.base+initialization::tag_collection_type);
    put(tag_collection,initialization::tag_collection_asset,address(collection_asset));
    put(collection_asset,0,fixture::owner.base+initialization::tag_collection_asset_type);
    put(tag_collection,initialization::tag_collection_queue,address(tag_queue));
    put(tag_collection,initialization::tag_collection_entries,address(tag_entries));
    put(tag_collection,initialization::tag_collection_flags,address(tag_flags)+1);
    put(tag_collection,initialization::tag_collection_count,std::uint32_t{1});
    put(tag_entries,initialization::tag_entry_object,fixture::tag_asset);
    put(tag_flags,1,std::uint8_t{2});
    put(tag_asset,0,fixture::owner.base+initialization::bool_tag_type);
    fixture::tag_snapshot=address(tag_collection)+initialization::tag_collection_saved_view;
    SetLastError(123);const auto dispatch_row=producer.count;
    check(observe_bool_tag_evaluate(fixture::tag_asset,23,37,producer.model,fixture::tag_snapshot)==0x12345678 &&
          GetLastError()==345 && !executing_bool_tag.epoch,"native dispatch binding preserves original callback and scope");
    check(producer.rows[dispatch_row].tag.dispatch &&
          producer.rows[dispatch_row].tag.dispatch->collection==address(tag_collection) &&
          producer.rows[dispatch_row].tag.dispatch->asset==address(collection_asset) &&
          producer.rows[dispatch_row].tag.dispatch->queue==address(tag_queue),
          "actual producer adapter retains the deferred event's collection, asset and queue");
    producer.blendspaces_drained=producer.blendspace_count;
    producer.actors_drained=producer.actor_count;
    check(!capture_producers(5001),"oversized capture rejected");
    check(capture_producers(0) && !producer.until.load(),"explicit stop closes observation gate");
    producer.drained=producer.count;drain_producers();
    check(!producer.pending && !capture_producers(0),"end drain permits a later capture and rejects an idle stop");
    tick(fixture::owner.base,true);
    check(!available(),"production Switch remains unavailable while any native operation is unbound");
    check(!native_port.operations().complete() && transaction.phase()==dingosdk::arcade_mode::StanceTransactionPhase::idle,
          "production port does not fabricate native capabilities or completion");
    const auto probe_cancellations=dingosdk::arcade_mode::stance_pose_probe::cancellations;
    cancel();
    check(dingosdk::arcade_mode::stance_pose_probe::cancellations==probe_cancellations,
          "production controller withdrawal cannot cancel an independently owned OFF-only physical probe");
    fixture::onboard_checks();
    launch_fixture::checks();
    fixture::physical_source_checks();
    std::cout<<fixture::checks<<" native producer adapter checks passed\n";
}
