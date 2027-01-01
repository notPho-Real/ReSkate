#include "native_grab.h"
#include "Engine/Game/Skater/native_assets.h"
#include "grab_actor.h"
#include "native_fingerflip.h"
#include "Engine/Game/Skater/finger_setting_scope.h"
#include "Engine/Game/Skater/grab_blank_read.h"
#include "Engine/Game/Skater/animation_values.h"
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Core/Platform/memory.h"
#include "later_logging.h"
#include "Engine/Core/Log/logging.h"
#include "Engine/Game/Abi/native_data.h"
#include "Engine/Game/Input/gameplay_options.h"
#include "Engine/Game/Settings/native_boolean_read.h"
#include "Engine/Game/Skater/physics_state_read.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Extension/Progression/local_entitlement_trigger_runtime.h"
#include "Engine/Game/Build/image_identity.h"
#include "Engine/Game/Build/20260929/grab_transition.h"
#include "Engine/Game/Build/addresses.h"
#include "Engine/Game/Build/20260929/arcade_fingerflip.h"
#include "Engine/Game/Build/20260929/arcade_held_flip.h"
#include <atomic>
#include <bit>
#include <mutex>
#include <type_traits>
#include <Windows.h>

namespace dingosdk::skater_actions::grabs {
namespace {
namespace contract=addr::grab_transition;
using skater_control::native_assets_current;
Observers observers{};
std::mutex session_mutex;
std::atomic<std::uint64_t> active_session{};
std::uint64_t next_session{};
namespace actor_contract=game::build::v20260929::arcade_held_flip;
namespace finger_contract=game::build::v20260929::arcade_fingerflip;
using Guid=std::array<std::uint8_t,16>;
std::uintptr_t image{};
contract::Initialize original_initialize{};
contract::Evaluate original_evaluate{};
std::atomic<bool> hooks_ready{},assets_ready{},gameplay_allowed{},active{};
std::mutex mutex;
struct Asset {const char* name; Guid guid; std::uintptr_t object{};};
std::array<Asset,17> assets{{
    {"Animation/Dingo/Bool.Intent.LeftHandGrab",contract::left},
    {"Animation/Dingo/Bool.Intent.RightHandGrab",contract::right},
    {"Animation/Dingo/Float.Intent.TweakLeftRight",contract::tweak_x},
    {"Animation/Dingo/Float.Intent.TweakFrontBack",contract::tweak_y},
    {"Animation/Dingo/Bool.Anim.IsGrabbing",contract::grabbing},
    {"Animation/Dingo/Enum.GS.DetailedGrabType",contract::detail},
    {"Animation/Dingo/EnumGS.GrabType",contract::family},
    {"Animation/Dingo/Bool.GP.CanGrab",contract::can_grab},
    {"Animation/Dingo/EnumGS.OneFooterType",contract::one_footer},
    {"Animation/Dingo/Bool.State.Is.FingerFlip",finger_contract::state},
    {"Animation/Dingo/Enum.GS.FingerFlipType",finger_contract::identity},
    {"Animation/Dingo/Bool.Intent.GrabNose",contract::nose},
    {"Animation/Dingo/Bool.Intent.GrabTail",contract::tail},
    {"Animation/Dingo/Bool.Intent.GrabStale",contract::stale},
    {"Animation/Dingo/Bool.Intent.GrabWeddle",contract::weddle},
    {"Animation/Dingo/Bool.State.Is.OneFootAir",contract::one_foot_air},
    {"Animation/dingo/Bool.Anim.Is.OneFootExit",contract::one_foot_exit}
}};
static_assert(std::size(profiles)==contract::actor_assets.size());
static_assert(std::size(fingerflips)==finger_contract::actors.size());
constexpr auto footer_actor_end=contract::actor_assets.size()+contract::footer_entry_actors.size();
constexpr auto pose_actor_end=footer_actor_end+contract::grab_entry_actors.size();
constexpr auto grab_actor_count=pose_actor_end+contract::family_entry_actors.size();
const Profile* actor_profile(unsigned index) noexcept {
    if(index<contract::actor_assets.size())return &profiles[index];
    if(index>=pose_actor_end)return nullptr;
    if(index>=footer_actor_end) {
        const auto detail=contract::grab_entry_actors[index-footer_actor_end].detail;
        for(const auto& profile:profiles)if(!profile.one_footer && profile.detail==detail)return &profile;
        return nullptr;
    }
    const auto foot=contract::footer_entry_actors[index-contract::actor_assets.size()].one_footer;
    for(const auto& profile:profiles)if(profile.one_footer==foot)return &profile;
    return nullptr;
}
const contract::GrabActorAsset& grab_actor_asset(unsigned index) noexcept {
    if(index>=pose_actor_end)return contract::family_entry_actors[index-pose_actor_end].actor;
    if(index>=footer_actor_end)return contract::grab_entry_actors[index-footer_actor_end].actor;
    return index<contract::actor_assets.size()?contract::actor_assets[index]:
        contract::footer_entry_actors[index-contract::actor_assets.size()].actor;
}
struct Written {std::uintptr_t at{};std::uint32_t previous{},value{};unsigned size{};};
// Observation only: distinguish a failed owner proof from a native landing.
// Missing reads remain unknown; these fields never grant permission.
struct OwnershipObservation {
    std::uint64_t ms{};
    unsigned owner_failure{}; // 1=no request, 2=resolver, 3=identity, 4=state block
    unsigned validity_failure{}; // 1=gameplay, 2=assets, 3=owner, 4=air state
    bool owner_verified{},state_read{};
    std::uint32_t state{};
    bool state_rechecked{},recheck_owner_verified{};
};
struct Session {
    unsigned logged_grab{};
    bool keep_left_over{};
    std::int32_t cleared_family{}; // What the last landing left, once it is gone.
    unsigned cleared_steps{},logged_steps{};
    std::uint64_t refused_press{};
    Lease lease{};GrabReentry reentry{};NoBailSkater owner{};std::uintptr_t block{};
    std::uint64_t episode{},serial{},input_sequence{};
    unsigned caller_identity{};
    Lineage lineage{};Flight air{};
    std::array<Written,4> writes{};
    std::array<GrabActor,grab_actor_count+finger_contract::actors.size()> actors{};
    FingerflipInput finger{};
    std::uint64_t finger_settings_since{};
    unsigned finger_settings_evidence{},finger_settings_reports{};
    unsigned finger_native_setting_evidence{},finger_native_setting_reports{};
    bool reported{};
    std::uint64_t foot_settings_since{};
    OwnershipObservation last_invalid{};
    unsigned other_actor_reports{};
    unsigned state_recheck_reports{};
    bool can_pause{},live_zero{},live_201{};
    std::uint64_t paused_step{};
    BlankStateRead blank{};
    unsigned footer_observation{0xffu};
} session;
Delivery evaluated_grab{};
std::uint64_t evaluated_service{};
// Exit actors start after the input lease has withdrawn. This separate,
// read-only receipt retains correlation, never permission to hold an input.
struct ExitObservation {
    NoBailSkater owner{};
    std::uintptr_t block{},actor{};
    std::uint64_t serial{},episode{},expires_at{},reported_at{};
    std::int32_t footer{};
    unsigned reports{};
    bool entered{},initialized{};
    // Above 1 when he let go near a landing: how much faster the foot comes back.
    float rate{1};
    bool foot_back{},grab_over{};
} exit_observation;
std::atomic<bool> observing_exit{};
std::uint64_t serial{},retry_at{};
unsigned other_actor_reports{};
constexpr auto foot_settings_owner="native-grab-foot-input";
constexpr auto finger_settings_owner="native-grab-finger-input";
constexpr auto finger_setting="egf_enablefingerflips";
void refresh_finger_settings(std::uint64_t now) noexcept {
    if(!session.finger.active())return;
    try {
        auto& options=input::gameplay_options();
        const auto failure=options.hold(finger_settings_owner,finger_setting,true,now);
        if(failure.empty() && !session.finger_settings_since)
            session.finger_settings_since=now+1;
        // A request can be admitted while its gameplay-setting producer never
        // runs. Record that boundary without relaxing the native entry gate.
        const auto original=options.get(finger_setting);
        const auto applied=options.sampled(finger_setting,session.finger_settings_since,now);
        const unsigned evidence=1u | (failure.empty()?2u:0u) | (original?4u:0u) |
            (original.value_or(false)?8u:0u) | (applied?16u:0u) | (applied.value_or(false)?32u:0u);
        if(evidence!=session.finger_settings_evidence && session.finger_settings_reports<8) {
            session.finger_settings_evidence=evidence;++session.finger_settings_reports;
            logging::later(logging::Level::info,logging::Channel::skater,
                "ARCADE NATIVE FINGERFLIP SETTING: serial={} ms={} since={} original_known={} original={} hold_acquired={} sampled={} effective={} failure={} animation_acknowledged=false.",
                session.serial,now,session.finger_settings_since,original.has_value(),original.value_or(false),
                failure.empty(),applied.has_value(),applied.value_or(false),failure);
        }
    } catch(...) { }
}
bool finger_settings_applied(std::uint64_t now) noexcept {
    try {
        auto& options=input::gameplay_options();
        const auto original=options.get(finger_setting);
        return finger_setting_ready(original,session.finger_settings_since?
            options.sampled(finger_setting,session.finger_settings_since,now):std::nullopt);
    } catch(...) {return false;}
}
constexpr std::array foot_settings{"egf_invertxaonboard","egf_frontbackfoot"};
bool foot_settings_applied(std::uint64_t now) noexcept {
    if (!session.foot_settings_since) return false;
    try {
        for (const auto key:foot_settings) {
            const auto value=input::gameplay_options().sampled(key,session.foot_settings_since,now);
            if (!value || *value) return false;
        }
        return true;
    } catch (...) {return false;}
}
void refresh_foot_settings(std::uint64_t now) noexcept {
    const auto* p=session.lease.selected();
    if (!p || !p->one_footer) return;
    try {
        for (const auto key:foot_settings)
            if (!input::gameplay_options().hold(foot_settings_owner,key,false,now).empty()) return;
        if (!session.foot_settings_since) session.foot_settings_since=now+1;
    } catch (...) { }
}
// Input producers only copy bounded evidence; the client tick formats logs.
struct Event {
    bool ending{},held{},acknowledged{},airborne{};
    std::uint64_t serial{},episode{};
    unsigned trick{};std::int32_t detail{};Request physical{};
    bool input_trace{},extra{},native_adapter{},retired{},native_owner{};
    bool state_recheck{},state_recheck_readable{},state_recheck_owner{};
    std::uint32_t state_recheck_value{};
    std::uint64_t ms{},origin_action{},current_action{};
    unsigned failed_proofs{},gate{},disposition{},result{};
    const char* ending_reason{};
    OwnershipObservation ending_owner{},last_invalid{};
};
std::array<Event,32> events{};
unsigned event_count{},lost_events{};
void enqueue(Event event) noexcept {
    if (event_count<events.size()) events[event_count++]=event;
    else ++lost_events;
}
#if defined(DINGOSDK_DEV_TOOLS)
// Observation only, under the same mutex as the lease. Each accepted
// basic-B repeat can emit at most six rows. Never infer a clear from END.
enum class RepeatStage : unsigned { authorize, neutral, hand, init, advance, eval, withdrawn };
// Counts only while the second physical press is held. An observation
// with a missing field cannot be classified as clear or occupied.
struct RepeatSamples {
    unsigned unknown{},occupied{},neutral{};
    void add(const RetargetObservation& value) noexcept {
        if(!value.valid)++unknown;
        else if(GrabReentry::neutral(value))++neutral;
        else ++occupied;
    }
};
struct RepeatRow {
    RepeatStage stage{};
    std::uint64_t ordinal{},ms{},serial_id{},owner_generation{},episode{},departure{},sequence{},prior{},pressed_at{};
    std::uint64_t neutral_at{},advanced_at{};
    std::uintptr_t actor{};
    unsigned hands{};
    RepeatSamples transition{},producer{};
};
struct RepeatWatch {
    std::uint64_t serial_id{},sequence{},prior{},pressed_at{},neutral_at{};
    unsigned seen{};
    RepeatSamples transition{},producer{};
} repeat_watch;
void observe_repeat(RepeatSamples& counts,const RetargetObservation& value,std::uint64_t now) noexcept {
    if (session.reentry.waiting && repeat_watch.serial_id==session.serial &&
        repeat_watch.sequence==session.input_sequence && session.lease.physical_hold(now))counts.add(value);
}
std::array<RepeatRow,32> repeat_rows{};
std::uint64_t repeat_ordinal{};
unsigned repeat_count{},repeat_lost{};
void trace_repeat(RepeatStage stage,std::uint64_t now,unsigned hands=0,
                  std::uintptr_t actor=0,std::uint64_t advanced_at=0) noexcept {
    auto& watch=repeat_watch;
    if(!watch.serial_id || watch.serial_id!=session.serial || watch.sequence!=session.input_sequence)return;
    if(stage==RepeatStage::neutral)watch.neutral_at=now;
    const unsigned bit=1u<<static_cast<unsigned>(stage);
    if((watch.seen & bit)!=0)return;
    watch.seen|=bit;
    ++repeat_ordinal;
    if(repeat_count==repeat_rows.size()){++repeat_lost;return;}
    repeat_rows[repeat_count++]={stage,repeat_ordinal,now,session.serial,session.lineage.owner,session.episode,session.air.departure,
        session.input_sequence,watch.prior,watch.pressed_at,watch.neutral_at,advanced_at,actor,hands,watch.transition,watch.producer};
}
void flush_repeats() noexcept {
    std::array<RepeatRow,32> pending{};
    unsigned count{},lost{};
    {
        logging::Locked lock(mutex);
        pending=repeat_rows;count=repeat_count;lost=repeat_lost;repeat_count=repeat_lost=0;
    }
    constexpr std::array names{"authorize","neutral","hand","init","advance","eval","withdrawn"};
    for(unsigned i=0;i<count;++i) {
        const auto& row=pending[i];
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB REPEAT: stage={} n={} ms={} serial={} owner={} episode={} departure={} seq={} prior={} pressed_at={} neutral_at={} native_hands={} actor={} advanced_at={} held_transition_unknown={} held_transition_occupied={} held_transition_neutral={} held_producer_unknown={} held_producer_occupied={} held_producer_neutral={}",
            names[static_cast<unsigned>(row.stage)],row.ordinal,row.ms,row.serial_id,row.owner_generation,row.episode,row.departure,
            row.sequence,row.prior,row.pressed_at,row.neutral_at,row.hands,row.actor,row.advanced_at,
            row.transition.unknown,row.transition.occupied,row.transition.neutral,
            row.producer.unknown,row.producer.occupied,row.producer.neutral);
    }
    if(lost)logging::later(logging::Level::warning,logging::Channel::skater,"ARCADE NATIVE GRAB EVIDENCE LOST: count={} trace=repeat.",lost);
}
#endif
void flush_events() noexcept {
    std::array<Event,32> pending{};unsigned count{},lost{};
    {logging::Locked lock(mutex);pending=events;count=event_count;lost=lost_events;event_count=lost_events=0;}
    for (unsigned i=0;i<count;++i) {
        const auto& e=pending[i];
        if (e.state_recheck) logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB STATE RECHECK: serial={} episode={} first=0 readable={} state={} owner_verified={} cached_state_used=false acceptance=false.",
            e.serial,e.episode,e.state_recheck_readable,e.state_recheck_value,e.state_recheck_owner);
        else if (e.input_trace) logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE GRAB INPUT: ms={} recognized_at={} pressed_at={} direction={} presses={} form={} semantic={} request_action={} origin_action={} current_action={} extra={} native_adapter={} retired={} failed_proofs={} native_owner={} gate={} disposition={} result={} animation_acknowledged=false.",
            e.ms,e.physical.recognized_at,e.physical.physical_pressed_at,e.physical.direction,e.physical.presses,
            static_cast<unsigned>(e.physical.form),static_cast<unsigned>(e.physical.semantic),e.physical.generations.action,
            e.origin_action,e.current_action,e.extra,e.native_adapter,e.retired,e.failed_proofs,e.native_owner,e.gate,e.disposition,e.result);
        else if (e.ending) logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB END: serial={} episode={} acknowledged={} airborne={} intent_withdrawn=true landing_scoring_acceptance=unverified reason={} observed_at={} owner_verified={} owner_failure={} state_read={} state={} last_invalid_at={} validity_failure={} invalid_owner_failure={} invalid_state_read={} invalid_state={} invalid_state_rechecked={} invalid_recheck_owner_verified={}.",
            e.serial,e.episode,e.acknowledged,e.airborne,e.ending_reason,e.ending_owner.ms,
            e.ending_owner.owner_verified,e.ending_owner.owner_failure,e.ending_owner.state_read,e.ending_owner.state,
            e.last_invalid.ms,e.last_invalid.validity_failure,e.last_invalid.owner_failure,
            e.last_invalid.state_read,e.last_invalid.state,e.last_invalid.state_rechecked,e.last_invalid.recheck_owner_verified);
        else logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB REQUEST: serial={} episode={} semantic={} expected_detail={} held={} pressed_at={} released_at={} recognized_at={} direction={} presses={} acknowledged=false.",
            e.serial,e.episode,static_cast<unsigned>(e.trick),e.detail,e.held,e.physical.physical_pressed_at,
            e.physical.physical_released_at,e.physical.recognized_at,e.physical.direction,e.physical.presses);
    }
    if (lost) logging::later(logging::Level::warning,logging::Channel::skater,"ARCADE NATIVE GRAB EVIDENCE LOST: count={}.",lost);
}
template<class T> bool read(std::uintptr_t at,T& value) noexcept {return memory::peek(at,value);}
std::uintptr_t pointer(std::uintptr_t at) noexcept {std::uintptr_t p{};return read(at,p)?p:0;}
bool guid_is(std::uintptr_t object,const Guid& expected) noexcept {
    Guid value{};return object>=contract::minimum_asset && read(object-contract::asset_guid_before,value) && value==expected;
}
// Same qualified local component path as the verified flip bridge. No shared
// flip lease or flip state is used by this separate grab owner.
std::uintptr_t state_block(const NoBailSkater& owner) noexcept {
    const auto collection=pointer(owner.entity+contract::entity_components);std::uint8_t count{};
    if (!collection || pointer(collection)!=owner.entity || !read(collection+contract::collection_count,count) || count>contract::maximum_components) return 0;
    for (unsigned i=0;i<count;++i) {
        const auto component=pointer(collection+contract::collection_entries+i*contract::component_stride);
        if (component && pointer(component)==image+contract::animation_component_vtable) {
            const auto block=pointer(pointer(pointer(component+contract::component_animatable)+contract::animatable_holder)+contract::holder_block);
            return pointer(block)==image+contract::block_vtable?block:0;
        }
    }
    return 0;
}
bool same_owner(OwnershipObservation* observation=nullptr) noexcept {
    NoBailSkater owner{};
    unsigned failure{};
    if (!session.serial) failure=1;
    else if (!no_bail_skater(owner)) failure=2;
    else if (owner!=session.owner) failure=3;
    else if (state_block(owner)!=session.block) failure=4;
    if (observation) {observation->owner_failure=failure;observation->owner_verified=!failure;}
    return !failure;
}
bool airborne(OwnershipObservation* observation=nullptr) noexcept {
    namespace state_contract=game::build::v20260929::skater_state;
    const auto current=game::skater::read_current_physics_state(
        [](std::uint32_t& state) noexcept {
            return read(session.owner.context+state_contract::physics_state_offset,state);
        },[]() noexcept {return same_owner();});
    if (observation) {
        observation->state_read=current.readable;observation->state=current.state;
        observation->state_rechecked=current.rechecked;
        observation->recheck_owner_verified=current.owner_verified;
    }
    session.live_zero=current.rechecked && current.readable && current.owner_verified && !current.state;
    session.live_201=current.known() && current.state==201;
    if(current.rechecked && session.state_recheck_reports<8) {
        ++session.state_recheck_reports;
        Event event{};event.serial=session.serial;event.episode=session.episode;
        event.state_recheck=true;event.state_recheck_readable=current.readable;
        event.state_recheck_value=current.state;event.state_recheck_owner=current.owner_verified;
        enqueue(event);
    }
    return current.known() && (current.state==state_contract::board_air_states[0] ||
                              current.state==state_contract::board_air_states[1]);
}
bool exit_owner_current() noexcept {
    NoBailSkater owner{};
    return no_bail_skater(owner) && owner==exit_observation.owner &&
        state_block(owner)==exit_observation.block;
}
bool exit_current() noexcept {
    if(!gameplay_allowed.load() || !exit_observation.serial ||
        GetTickCount64()>exit_observation.expires_at || !exit_owner_current())return false;
    const auto state=game::skater::read_current_physics_state(
        [](std::uint32_t& value) noexcept {
            return read(exit_observation.owner.context+actor_contract::physics_state,value);
        },exit_owner_current);
    return state.known() && (state.state==200 || state.state==201);
}
bool exit_actor_is(std::uintptr_t actor) noexcept {
    const auto footer=exit_observation.footer;
    if(footer<1 || static_cast<std::size_t>(footer)>contract::footer_exit_actors.size())return false;
    const auto asset=pointer(actor+actor_contract::actor_asset);
    return pointer(asset)==image+actor_contract::actor_type &&
        guid_is(asset,contract::footer_exit_actors[static_cast<std::size_t>(footer-1)].actor.guid);
}
std::optional<bool> finger_setting_read(unsigned location,std::string_view name,bool original) noexcept {
    if(location!=2 || name!=finger_setting || !active.load() || !gameplay_allowed.load())return {};
    // The settings reader also serves menus and other skaters. Only the two
    // original EAT conditions belonging to this airborne owner may see a hold.
    logging::Later later;std::unique_lock lock(mutex,std::try_to_lock);
    // A held grab reads it too, so that the first fingerflip already knows it.
    const auto* grab=lock.owns_lock()?session.lease.selected():nullptr;
    if(!grab || (!session.finger.active() && grab->one_footer) || !same_owner() || !airborne())return {};
    const bool scoped=finger_setting_scope([](auto at,auto& value){return read(at,value);},image,
        profile_runtime::executing_expression,session.owner.entity);
    const unsigned evidence=1u | (scoped?2u:0u) | (original?4u:0u);
    if(session.finger.active() && evidence!=session.finger_native_setting_evidence && session.finger_native_setting_reports<4) {
        session.finger_native_setting_evidence=evidence;++session.finger_native_setting_reports;
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE FINGERFLIP PROFILE READ: serial={} scoped={} original={} animation_acknowledged=false.",
            session.serial,scoped,original);
    }
    if(!scoped)return {};
    try {return input::gameplay_options().observe(name,original,GetTickCount64(),false);}
    catch(...) {return {};}
}
std::uintptr_t address_at(std::uintptr_t block,unsigned index) noexcept {
    const auto& a=assets[index];std::uint32_t handle{},valid{};
    if (!guid_is(a.object,a.guid) || !read(a.object+contract::asset_handle,handle) ||
        !(handle>>contract::handle_live_shift) || (handle&contract::page_mask)>=contract::page_count) return 0;
    const auto page=pointer(block+contract::block_pages+contract::pointer_stride*(handle&contract::page_mask));const auto offset=(handle>>contract::page_shift)&contract::offset_mask;
    if (!page || !read(page+contract::page_occupied+contract::occupied_stride*(offset>>contract::occupied_shift),valid) || !(valid&(1u<<(offset&contract::occupied_mask)))) return 0;
    return page+offset;
}
std::uintptr_t address(unsigned index) noexcept {return address_at(session.block,index);}
bool write(std::uintptr_t at,std::uint32_t value,unsigned size) noexcept {
    if (!at || (size==4 && at%4)) return false;
    __try {
        if (size==1) *reinterpret_cast<std::uint8_t*>(at)=static_cast<std::uint8_t>(value);
        else *reinterpret_cast<std::uint32_t*>(at)=value;
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}
bool bits(std::uintptr_t at,unsigned size,std::uint32_t& value) noexcept {
    if (size==4) return read(at,value);
    std::uint8_t b{};if (!read(at,b)) return false;value=b;return true;
}
void restore() noexcept {
    if (same_owner()) for (unsigned i=0;i<session.writes.size();++i) {
        auto& w=session.writes[i];std::uint32_t value{};
        if (w.at && address(i)==w.at && bits(w.at,w.size,value) && value==w.value) write(w.at,w.previous,w.size);
    }
    session.writes={};
}
void retire(const char* reason) noexcept {
    if (session.serial) {
        Event event{true,false,session.reported,false,session.serial,session.episode};
        event.ending_reason=reason;event.ending_owner.ms=GetTickCount64();
        event.airborne=same_owner(&event.ending_owner) && airborne(&event.ending_owner);
        event.last_invalid=session.last_invalid;enqueue(event);
    }
    input::gameplay_options().release(foot_settings_owner);
    input::gameplay_options().release(finger_settings_owner);
    restore();session={};active.store(false);
}
// A plain BS Grab that the game has not taken yet has its own rule for this in
// refresh_impl: it lets go for a step. Any other held grab, and a fingerflip,
// would be lost by letting go.
bool forgives_blank_read(std::uint64_t now) noexcept {
    const bool lets_go=!session.finger.active() && !session.reported && !session.lease.acknowledged() &&
        session.lease.selected()==find("basic_bs_grab");
    return !lets_go && session.blank.forgives(now,session.live_zero && session.lease.physical_hold(now));
}
bool valid_owner_state() noexcept {
    OwnershipObservation observation{};
    if (!gameplay_allowed.load()) observation.validity_failure=1;
    else if (!assets_ready.load()) observation.validity_failure=2;
    else if (!same_owner(&observation)) observation.validity_failure=3;
    else if (airborne(&observation)) session.blank.read_again();
    else if (!forgives_blank_read(GetTickCount64())) observation.validity_failure=4;
    if (!observation.validity_failure) return true;
    observation.ms=GetTickCount64();session.last_invalid=observation;return false;
}
bool valid() noexcept {
    return !session.paused_step && valid_owner_state();
}
// While input is suspended, callbacks may revoke ownership but cannot
// drive a hand, acknowledge an actor or renew the lease. Only refresh_impl
// can resume it with the original press and an adjacent physics step.
bool observe_paused_repeat() noexcept {
    if (!session.paused_step) return false;
    if (!session.lease.physical_hold(GetTickCount64()) || !valid_owner_state() || !session.live_201)
        retire("repeat_pause_invalid");
    return true;
}
RetargetObservation retarget_observation() noexcept {
    RetargetObservation out{};
    const auto left=address(0),right=address(1),grabbing=address(4),family=address(6),can_grab=address(7);
    out.valid=left && right && grabbing && family && can_grab &&
        read(left,out.left) && read(right,out.right) && read(grabbing,out.grabbing) &&
        read(family,out.family) && read(can_grab,out.can_grab);
    if (const auto* selected=session.lease.selected()) {
        const auto index=selected->selector_y<0?11u:selected->selector_y>0?12u:
            selected->selector_x!=0?(selected->hands==1?13u:14u):0u;
        if (index) {
            const auto selector=address(index);
            out.selector_ready=selector && read(selector,out.selector_ready) && out.selector_ready;
        }
    }
    return out;
}
FingerflipObservation finger_observation() noexcept {
    return sample_fingerflip_state([](unsigned index,auto& value) noexcept {
        const auto at=address(index);
        return at && read(at,value);
    });
}
// The game's own countdown to the landing, from the values its animation graph
// lists. It reads zero when no landing is planned, which is no answer.
std::optional<float> seconds_to_land() noexcept {
    try {
        const auto values=dingosdk::animation_values::read(session.owner.base,session.owner.core);
        const auto found=values.find(std::string_view{"Animation/Dingo/Float.Physics.TimeToLand"});
        if(found==values.end())return {};
        return static_cast<float>(found->second.number);
    } catch(...) {return {};}
}
void observe_footer_release(std::uint64_t now) noexcept {
    const auto* selected=session.lease.selected();
    if(!selected || !session.lease.observes_footer() || session.finger.active())return;
    const auto observed=sample_footer_state([](unsigned index,bool& value) noexcept {
        const auto at=address(index);
        return at && read(at,value);
    });
    const auto bits=(observed.air_known?1u:0u)|(observed.air?2u:0u)|
        (observed.exit_known?4u:0u)|(observed.exit?8u:0u);
    if(session.lease.acknowledged() && bits!=session.footer_observation) {
        session.footer_observation=bits;
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE FOOTER STATE: ms={} serial={} footer={} air_known={} air={} exit_known={} exit={} active={}.",
            now,session.serial,selected->one_footer,observed.air_known,observed.air,
            observed.exit_known,observed.exit,observed.active());
    }
    const auto landing=session.lease.awaits_footer()?seconds_to_land():std::nullopt;
    session.lease.observe_footer(now,observed.known(),
        observed.air_known && observed.air,observed.exit_known && observed.exit,landing);
    if(landing && Lease::lands_soon(landing) && !session.lease.selected()) {
        if(exit_observation.serial==session.serial)exit_observation.rate=Lease::foot_rate(landing,selected->one_footer);
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB LET GO EARLY: ms={} serial={} footer={} lands_in={:.3f} foot_still_out={} foot_rate={:.2f}.",
            now,session.serial,selected->one_footer,*landing,observed.active(),exit_observation.rate);
    }
}
// After an early release nothing else reads the grab any more. Two lines say
// when the foot is back and when the game's grab is over, to hold against the landing.
void observe_foot_return() noexcept {
    auto& e=exit_observation;
    if(e.rate<=1 || !e.initialized || e.grab_over)return;
    const auto flag=[&](unsigned index,bool& value) {
        const auto at=address_at(e.block,index);
        return at && read(at,value);
    };
    bool air{},grabbing{};
    if(!e.foot_back && flag(15u,air) && !air) {
        e.foot_back=true;
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB FOOT BACK: ms={} serial={} footer={} foot_rate={:.2f}.",
            GetTickCount64(),e.serial,e.footer,e.rate);
    }
    if(flag(4u,grabbing) && !grabbing) {
        e.grab_over=true;
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB OVER: ms={} serial={} footer={} foot_back={}.",
            GetTickCount64(),e.serial,e.footer,e.foot_back);
    }
}
int actor_index(std::uintptr_t actor) noexcept {
    const auto asset=pointer(actor+contract::actor_asset);
    if (pointer(asset)!=image+contract::actor_type) return -1;
    for (unsigned i=0;i<grab_actor_count;++i) if (guid_is(asset,grab_actor_asset(i).guid)) return static_cast<int>(i);
    for(unsigned i=0;i<finger_contract::actors.size();++i)
        if(guid_is(asset,finger_contract::actors[i]))return static_cast<int>(grab_actor_count+i);
    return -1;
}
int family_entry_index(const Profile& parent,const RetargetObservation& observed,std::uint64_t now) noexcept {
    for(unsigned i=0;i<contract::family_entry_actors.size();++i) {
        const auto index=pose_actor_end+i;const auto& a=session.actors[index];
        const GrabFamilyEntryObservation entry{contract::family_entry_actors[i].family,
            a.initialized,a.object && actor_index(a.object)==static_cast<int>(index),
            a.delta,a.before,a.after,a.advanced_at};
        if(entry.eligible(parent,observed,now))return static_cast<int>(index);
    }
    return -1;
}
void acknowledge(std::uint64_t now) noexcept {
    if(session.reentry.waiting)return;
    if(session.finger.active() && (session.reported || !session.finger.keeps_parent())) {
        // A started fingerflip has taken the grab's place: this press has no grab to report.
        if(!session.reported)session.input_sequence=0;
        const auto native=finger_observation();
        if(!native.valid || session.finger.acknowledged())return;
        for(unsigned i=0;i<finger_contract::actors.size();++i) {
            const auto index=grab_actor_count+i;const auto& a=session.actors[index];
            if(&fingerflips[i]!=session.finger.row() || now<a.advanced_at || now-a.advanced_at>Lease::heartbeat_ms)continue;
            if(session.finger.acknowledge(native,a.initialized,a.object && actor_index(a.object)==static_cast<int>(index),a.delta,a.before,a.after))
                logging::later(logging::Level::info,logging::Channel::skater,
                    "ARCADE NATIVE FINGERFLIP: serial={} episode={} identity={} actor={} before={} after={} delta={} initialized=true destination={} scoring_acceptance=unverified.",
                    session.serial,session.episode,native.identity,a.object,a.before,a.after,a.delta,session.finger.row()->destination);
        }
        return;
    }
    // Into admission already releases a short physical tap. A later Loop still
    // needs its own initialization/advancement receipt while B remains held;
    // the first actor's acknowledgment is not evidence for that second actor.
    const auto* selected=session.lease.selected();if (!selected) return;
    // A newly advanced actor cannot revive an expired, unconfirmed request.
    if(session.input_sequence && !session.reported && !session.lease.intent(now))return;
    bool grabbing{};
    const auto grabbing_at=address(4);
    if (!grabbing_at || !read(grabbing_at,grabbing)) return;
    const auto identity=observe_identity(*selected,[](bool footer,std::int32_t& value) noexcept {
        const auto at=address(footer?8:5);
        return at && read(at,value);
    });
    if (!identity.valid) return;
    const auto detail=identity.detail,one_footer=identity.one_footer;
    for (unsigned i=0;i<grab_actor_count;++i) {
        auto& a=session.actors[i];
        const auto* profile=actor_profile(i);
        if (!profile || profile->actor_index!=selected->actor_index || now<a.advanced_at || now-a.advanced_at>Lease::heartbeat_ms) continue;
        if (a.report(session.lease,session.serial,session.input_sequence,detail,one_footer,
                     a.object && actor_index(a.object)==static_cast<int>(i),grabbing)) {
            session.reported=true;
            // Keep the acknowledgment after a tap releases its lease. A
            // reused loop from a previous request cannot prove a new grab.
            if(session.input_sequence && a.initialized_serial==session.serial &&
               session.air.number==session.episode && !evaluated_grab.sequence) {
                evaluated_service=active_session.load();
                evaluated_grab={session.owner,session.lineage,session.air,session.input_sequence,now,profile->actor_index+1};
#if defined(DINGOSDK_DEV_TOOLS)
                trace_repeat(RepeatStage::eval,now,0,a.object,a.advanced_at);
#endif
            }
            if(exit_observation.serial==session.serial && one_footer==exit_observation.footer)
                exit_observation.entered=true;
            const auto board=pointer(pointer(session.owner.core+contract::core_board_holder)+contract::board_holder_physics);
            const auto bodies=pointer(board+contract::board_bodies);std::uint32_t count{};float vy{};
            const bool velocity_known=pointer(board)==image+contract::board_physics_vtable && pointer(bodies+contract::body_owner)==board &&
                read(bodies,count) && count==contract::board_body_count && read(bodies+contract::body_velocity_y,vy) && std::isfinite(vy);
            logging::later(logging::Level::info,logging::Channel::skater,
                "ARCADE NATIVE GRAB: serial={} episode={} detail={} one_footer={} actor={} actor_asset={} before={} after={} delta={} initialized=true native_evaluation=true velocity_known={} vertical_velocity={} phase={}.",
                session.serial,session.episode,detail,one_footer,a.object,grab_actor_asset(i).name,a.before,a.after,a.delta,velocity_known,vy,
                i<contract::actor_assets.size()?"loop":"into");
        }
    }
}
void initialize(std::uintptr_t actor,float start_tick,std::uintptr_t context,std::uintptr_t parameters) {
    std::uint64_t occurrence{};int index=-1;
    if (active.load()) {
        logging::Locked lock(mutex);
        if (!session.reentry.waiting && valid() && context==session.block+contract::block_view) {occurrence=session.serial;index=actor_index(actor);}
    }
    original_initialize(actor,start_tick,context,parameters);
    for(const auto& observer:observers)observer.initialized(actor,context);
    if(observing_exit.load()) {
        logging::Locked lock(mutex);float duration{};
        if(exit_observation.entered && exit_actor_is(actor) && exit_current() &&
            context==exit_observation.block+actor_contract::state_view &&
            read(actor+actor_contract::actor_duration,duration) &&
            std::isfinite(duration) && duration>0 && duration<10000) {
            exit_observation.actor=actor;exit_observation.initialized=true;
            if(exit_observation.reports<16) {
                ++exit_observation.reports;
                logging::later(logging::Level::info,logging::Channel::skater,
                    "ARCADE NATIVE GRAB EXIT INIT: serial={} episode={} one_footer={} actor={} actor_asset={} duration={} input_ownership=false landing_scoring_acceptance=unverified.",
                    exit_observation.serial,exit_observation.episode,exit_observation.footer,actor,
                    contract::footer_exit_actors[static_cast<std::size_t>(exit_observation.footer-1)].actor.name,duration);
            }
        }
    }
    if (occurrence && index<0) {
        logging::Locked lock(mutex);
        const auto* selected=session.lease.selected();
        // Rocket can reach its native identity through Into reselection while
        // neither expected actor is observed. Record the selected original
        // asset under the same bounded owner checks; never acknowledge it here.
        if(session.serial==occurrence && selected &&
            (selected->one_footer || selected->enters_from_nose) && valid() &&
            context==session.block+actor_contract::state_view &&
            session.other_actor_reports<8 && other_actor_reports<32) {
            const auto asset=pointer(actor+actor_contract::actor_asset);
            std::array<std::uint32_t,4> words{};
            if(asset>=contract::minimum_asset &&
                pointer(asset)==image+actor_contract::actor_type && read(asset-actor_contract::asset_guid_prefix,words)) {
                ++session.other_actor_reports;++other_actor_reports;
                logging::later(logging::Level::info,logging::Channel::skater,
                    "ARCADE NATIVE GRAB OTHER ACTOR: serial={} semantic={} expected_detail={} expected_footer={} guid_words_le={:08x},{:08x},{:08x},{:08x} acceptance=false.",
                    occurrence,session.caller_identity,selected->detail,
                    selected->one_footer,words[0],words[1],words[2],words[3]);
            }
        }
    }
    if (index>=0) {
        logging::Locked lock(mutex);float duration{};
        if (session.serial==occurrence && valid() && actor_index(actor)==index &&
            read(actor+contract::actor_duration,duration) && std::isfinite(duration) && duration>0 && duration<10000) {
            const bool reported=session.actors[index].reported;
            session.actors[index]={actor,0,0,0,0,true,false,reported,occurrence};
#if defined(DINGOSDK_DEV_TOOLS)
            if(occurrence==repeat_watch.serial_id && actor_profile(static_cast<unsigned>(index))==find("basic_bs_grab"))
                trace_repeat(RepeatStage::init,GetTickCount64(),0,actor);
#endif
            if(const auto* profile=actor_profile(static_cast<unsigned>(index)))logging::later(logging::Level::info,logging::Channel::skater,
                "ARCADE NATIVE GRAB INIT: serial={} episode={} detail={} actor={} actor_asset={} duration={}.",
                occurrence,session.episode,profile->detail,actor,grab_actor_asset(static_cast<unsigned>(index)).name,duration);
        }
    }
}
static_assert(std::is_same_v<decltype(&initialize),contract::Initialize>);
std::uintptr_t evaluate(std::uintptr_t actor,std::uintptr_t output,float delta,std::uintptr_t context) {
    std::uint64_t exit_serial{};float exit_before{};
    if(observing_exit.load() && std::isfinite(delta) && delta>0) {
        logging::Locked lock(mutex);
        if(exit_observation.entered && exit_observation.initialized &&
            exit_observation.actor==actor && exit_actor_is(actor) && exit_current() &&
            pointer(context+actor_contract::evaluation_view)==exit_observation.block+actor_contract::state_view &&
            read(actor+actor_contract::actor_time,exit_before) && std::isfinite(exit_before)) {
            exit_serial=exit_observation.serial;
            delta=Lease::foot_ticks(exit_before,delta,exit_observation.rate);
        }
    }
    std::array<Evaluation,3> observed{};
    for(std::size_t i=0;i<observers.size();++i)observed[i]=observers[i].before(actor,context,delta);
    std::uint64_t occurrence{};int index=-1;float before{};
    if (active.load() && std::isfinite(delta) && delta>0) {
        logging::Locked lock(mutex);
        if (!session.reentry.waiting && valid() && pointer(context+contract::evaluation_view)==session.block+contract::block_view && read(actor+contract::actor_time,before)) {
            occurrence=session.serial;index=actor_index(actor);
        }
    }
    const auto result=original_evaluate(actor,output,delta,context);
    for(std::size_t i=0;i<observers.size();++i)observers[i].after(observed[i],context,delta);
    if(exit_serial) {
        logging::Locked lock(mutex);float after{};
        const auto now=GetTickCount64();
        if(exit_current() && exit_observation.serial==exit_serial &&
            exit_observation.actor==actor && exit_actor_is(actor) &&
            pointer(context+actor_contract::evaluation_view)==exit_observation.block+actor_contract::state_view &&
            read(actor+actor_contract::actor_time,after) && std::isfinite(after) && after>exit_before &&
            exit_observation.reports<16 && (!exit_observation.reported_at ||
                (now>=exit_observation.reported_at && now-exit_observation.reported_at>=200))) {
            exit_observation.reported_at=now;++exit_observation.reports;
            logging::later(logging::Level::info,logging::Channel::skater,
                "ARCADE NATIVE GRAB EXIT: ms={} serial={} episode={} one_footer={} actor_asset={} before={} after={} delta={} initialized=true native_evaluation=true input_ownership=false landing_scoring_acceptance=unverified.",
                now,exit_serial,exit_observation.episode,exit_observation.footer,
                contract::footer_exit_actors[static_cast<std::size_t>(exit_observation.footer-1)].actor.name,exit_before,after,delta);
        }
    }
    if (index>=0) {
        logging::Locked lock(mutex);float after{};
        if (session.serial==occurrence && valid() && read(actor+contract::actor_time,after)) {
            auto& a=session.actors[index];
            if (a.initialized && a.object==actor) {
                a.before=before;a.after=after;a.delta=delta;a.advanced_at=GetTickCount64();
#if defined(DINGOSDK_DEV_TOOLS)
                if(occurrence==repeat_watch.serial_id && a.initialized_serial==occurrence &&
                   std::isfinite(before) && std::isfinite(after) && after>before &&
                   actor_profile(static_cast<unsigned>(index))==find("basic_bs_grab"))
                    trace_repeat(RepeatStage::advance,a.advanced_at,0,actor,a.advanced_at);
#endif
                if (!a.reported) acknowledge(a.advanced_at);
            } else if (!a.missing_initialization_reported) {
                // A reused native actor may advance without an initialization
                // observed in this lease. Record that gap, never acknowledge it.
                a.missing_initialization_reported=true;
                logging::later(logging::Level::info,logging::Channel::skater,
                    "ARCADE NATIVE GRAB UNTRACKED ADVANCE: serial={} actor_index={} before={} after={} delta={} initialized={} same_actor={} acceptance=false.",
                    occurrence,index,before,after,delta,a.initialized,a.object==actor);
            }
        }
    }
    return result;
}
}
static void cancel_impl() noexcept {
    logging::Locked lock(mutex);retire("cancel");
    exit_observation={};observing_exit.store(false);
}
static bool available_impl() noexcept {return hooks_ready.load() && assets_ready.load() && gameplay_allowed.load();}
bool blocks_flip(const NoBailSkater& owner) noexcept {
    if (!available_impl()) return false;
    logging::Locked lock(mutex);
    if (session.serial && session.owner==owner) return true;
    const auto block=state_block(owner);if (!block) return false;
    const auto at=address_at(block,4);bool grabbing{};
    return at && read(at,grabbing) && grabbing;
}
static void maintain(bool gameplay) noexcept {
    flush_events();
#if defined(DINGOSDK_DEV_TOOLS)
    flush_repeats();
#endif
    gameplay_allowed.store(gameplay);
    if (!gameplay) {cancel_impl();return;}
    if (!hooks_ready.load()) return;
    if (assets_ready.load() && !native_assets_current(std::span{assets}.first<8>(),guid_is)) {
        assets_ready.store(false);
        cancel_impl();
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE ASSET CACHE: family=grab invalidated=true.");
    }
    const bool missing_assets=!assets_ready.load() ||
        !native_assets_current(std::span{assets}.subspan<8>(),guid_is);
    if (missing_assets && GetTickCount64()>=retry_at) {
        retry_at=GetTickCount64()+1000;const auto find_asset=game::native_data().find_asset;
        if (find_asset) {
            bool complete=true;
            for (auto& a:assets) {
                if (guid_is(a.object,a.guid)) continue;
                a.object=0;
                for (std::uint16_t domain=0;domain<contract::domain_count;++domain) {
                    if (!pointer(image+contract::domain_owners+contract::pointer_stride*domain)) continue;
                    const auto object=find_asset(domain,a.name);
                    if (guid_is(object,a.guid)) {a.object=object;break;}
                }
                if (&a<&assets[8]) complete=complete && a.object;
            }
            assets_ready.store(complete);
        }
    }
    if (active.load()) {
        logging::Locked lock(mutex);
        if (!observe_paused_repeat()) {
            const bool current=valid();
            if(current)observe_footer_release(GetTickCount64());
            if(exit_observation.serial==session.serial && current)
                exit_observation.expires_at=GetTickCount64()+5000;
            if (!current || !session.lease.intent(GetTickCount64())) retire("tick");
        }
    }
    if(observing_exit.load()) {
        logging::Locked lock(mutex);
        if(!exit_current()) {exit_observation={};observing_exit.store(false);}
        else observe_foot_return();
    }
}
static void refresh_impl(const NoBailSkater& owner,std::uint64_t episode,bool held,bool permitted,
                         const RefreshStep& proof={}) noexcept {
    if (!active.load()) return;
    logging::Locked lock(mutex);
    const auto paused=session.paused_step;
    session.paused_step=0;
    session.live_zero=session.live_201=false;
    const bool current=permitted && owner==session.owner && episode && episode==session.episode && valid();
    const auto now=GetTickCount64();
    const bool held_repeat=held && proof.step && proof.sequence && proof.sequence==session.input_sequence &&
        !session.reported && !session.lease.acknowledged() &&
        session.lease.physical_hold(now) && !session.finger.active() && session.lease.selected()==find("basic_bs_grab");
    if(paused) {
        if(!current || !session.live_201 || !held_repeat || proof.previous!=paused || proof.step!=paused+1) {
            retire("repeat_discontinuity");return;
        }
    } else if(!current && session.live_zero && session.can_pause && held_repeat) {
        // Stop the existing output. No renewal or acceptance until the next
        // poll has both a fresh 201 read and the adjacent physics publication.
        // An ordinary press or a waiting repeat may survive this single discontinuity.
        // Require two fresh neutral observations after it. A partial
        // transition from before suspension cannot authorize the hand.
        session.reentry.cleared=false;
        restore();session.paused_step=proof.step;session.can_pause=false;return;
    }
    session.lease.refresh(now,held,current);
    observe_footer_release(GetTickCount64());
    if(session.lease.selected()) {
        // What the game calls the grab, each time that changes. The asked
        // one and the one it took were only known from the loop until now.
        const auto n=retarget_observation();
        if(session.cleared_steps!=session.logged_steps && session.logged_steps<4) {
            session.logged_steps=session.cleared_steps;
            logging::later(logging::Level::info,logging::Channel::skater,
                "ARCADE NATIVE GRAB LEFTOVER: ms={} serial={} asked={} cleared_family={} steps={} family={}.",
                now,session.serial,session.lease.selected()->name,session.cleared_family,session.cleared_steps,n.family);
        }
        const unsigned state=n.valid?1u|(n.grabbing?2u:0u)|(n.can_grab?4u:0u)|(n.left?8u:0u)|(n.right?16u:0u)|
            (n.selector_ready?32u:0u)|((static_cast<unsigned>(n.family)&0xffu)<<8u):64u;
        if(state!=session.logged_grab) {
            session.logged_grab=state;
            logging::later(logging::Level::info,logging::Channel::skater,
                "ARCADE NATIVE GRAB STATE: ms={} serial={} asked={} asked_family={} valid={} family={} grabbing={} can_grab={} left={} right={} selector={} held={} acknowledged={}.",
                now,session.serial,session.lease.selected()->name,session.lease.selected()->family,n.valid,n.family,
                n.grabbing,n.can_grab,n.left,n.right,n.selector_ready,held,session.lease.acknowledged());
        }
    }
    if (!session.lease.selected()) retire("refresh");
    else {refresh_foot_settings(GetTickCount64());refresh_finger_settings(GetTickCount64());}
}
static bool request_impl(const NoBailSkater& owner,std::uint64_t episode,const Request& physical,const Profile* profile,bool held) noexcept {
    if (!available_impl() || !episode || !profile || find(profile->name)!=profile) return false;
    const auto block=state_block(owner);if (!block) return false;
    // OneFooterType is an output of original native entry. Its state page can
    // be unallocated on the first flight; requiring that output here prevents
    // the hand/foot input that would create it. Require the original asset,
    // then let acknowledge() demand its actual value and advancing actor.
    if (profile->one_footer && !guid_is(assets[8].object,assets[8].guid)) return false;
    logging::Locked lock(mutex);
    if(session.finger.active())return false;
    if (session.serial && (owner!=session.owner || episode!=session.episode)) retire("request_owner_episode");
    // Until the hand producer confirms neutral, the previous animation
    // cannot establish eligibility for a third request. Preserve the
    // pending press and its original deadline across any action change.
    if (session.reentry.waiting || session.paused_step) return false;
    const auto now=GetTickCount64();
    const bool repeat=physical.released_sequence!=0;
    // A deferred repeat owns one physical clock. Publication and dispatch
    // corroborate the predecessor but neither restarts the input deadline.
    if(physical.published_prior_at || physical.released_publication_at) {
        if(!repeat || !held || physical.physical_released_at || !physical.published_prior_at ||
           physical.published_prior_at!=evaluated_grab.evaluated_at ||
           physical.published_prior_at>physical.released_publication_at ||
           physical.physical_pressed_at>physical.released_publication_at ||
           physical.released_publication_at>physical.recognized_at || physical.recognized_at>now ||
           now-physical.physical_pressed_at>=::dingosdk::input::PadOutputs::lifetime_ms)return false;
    }
    if(repeat && (profile!=find("basic_bs_grab") || physical.released_sequence>=physical.input_sequence ||
       physical.air_episode.number!=episode || evaluated_service!=active_session.load() ||
       evaluated_grab.owner!=owner || evaluated_grab.sequence!=physical.released_sequence ||
       evaluated_grab.lineage!=Lineage{physical.generations.owner,physical.generations.contact,physical.released_action} ||
       evaluated_grab.air!=physical.air_episode ||
       evaluated_grab.profile!=profile->actor_index+1 ||
       (evaluated_grab.evaluated_at>physical.physical_pressed_at && !physical.published_prior_at) ||
       now<physical.physical_pressed_at || now-physical.physical_pressed_at>Lease::heartbeat_ms))return false;
    // END can trail the next B edge. Only retire that exact released
    // predecessor, before the ordinary retarget check sees the new action.
    if(session.serial && repeat) {
        if(!session.reported || session.block!=block || session.input_sequence!=physical.released_sequence ||
           session.lineage!=evaluated_grab.lineage || session.air!=evaluated_grab.air ||
           session.lease.selected()!=profile || !session.lease.awaiting_retirement(now) ||
           session.lease.intent(now) || !valid())return false;
        retire("repeat_release");
    }
    // Taking the board starts a new native action. A second press may follow it
    // when that grab is the one asked for, or replace it when it is not.
    bool wrong_grab{};
    RetargetObservation held_grab{};
    if(session.serial && physical.generations!=session.lineage) {
        if(!valid() || !session.lease.intent(now))return false;
        held_grab=retarget_observation();
        wrong_grab=session.lease.corrects(held_grab,now) && physical.air_episode==session.air &&
            physical.generations.owner==session.lineage.owner && physical.generations.contact==session.lineage.contact;
        if(!wrong_grab && !held_grab.eligible(session.lease.selected())) {
            if(session.refused_press!=physical.input_sequence) {
                session.refused_press=physical.input_sequence;
                logging::later(logging::Level::info,logging::Channel::skater,
                    "ARCADE NATIVE GRAB WAITS: ms={} serial={} press={} asked={} family={} grabbing={} can_grab={} left={} right={}.",
                    now,session.serial,physical.input_sequence,profile->name,held_grab.family,held_grab.grabbing,
                    held_grab.can_grab,held_grab.left,held_grab.right);
            }
            return false;
        }
    }
    if (!session.serial) {session.owner=owner;session.block=block;session.episode=episode;}
    session.reentry={repeat,false};
    // An ordinary press meets the same transient zero as a repeat. A Deck
    // capture had 201 on both neighboring steps and lost its second grab.
    // One pause per request, under the same held-B and adjacent-step proof.
    session.can_pause=true;session.blank={};
    if(repeat){restore();session.actors={};}
    session.serial=++serial;session.reported=false;session.caller_identity=physical.semantic;
    session.input_sequence=physical.input_sequence;evaluated_grab={};
    session.keep_left_over=physical.keep_left_over;
    for (auto& actor:session.actors) actor.reported=false;
    // A previous requested pose cannot lend its Into receipt to this request.
    for(std::size_t i=pose_actor_end;i<grab_actor_count;++i)session.actors[i]={};
    if (!valid() || !session.lease.request(profile,repeat?physical.physical_pressed_at:now,held,physical.full_exit)) {retire("request");return false;}
    if(wrong_grab)session.lease.correct(held_grab);
    exit_observation={};observing_exit.store(false);
    if(const auto* selected=session.lease.selected();selected && selected->one_footer) {
        exit_observation.owner=owner;exit_observation.block=block;
        exit_observation.serial=session.serial;exit_observation.episode=episode;
        exit_observation.footer=selected->one_footer;
        exit_observation.expires_at=GetTickCount64()+5000;
        observing_exit.store(true);
    }
    input::gameplay_options().release(foot_settings_owner);session.foot_settings_since=0;
    refresh_foot_settings(GetTickCount64());
    session.lineage=physical.generations;session.air=physical.air_episode;
#if defined(DINGOSDK_DEV_TOOLS)
    if(repeat) {
        repeat_watch={session.serial,session.input_sequence,physical.released_sequence,physical.physical_pressed_at};
        trace_repeat(RepeatStage::authorize,GetTickCount64());
    }
#endif
    active.store(true);
    enqueue({false,held,false,false,session.serial,episode,physical.semantic,profile->detail,physical});
    return true;
}
static Control controls_impl(const NoBailSkater& owner,std::uint64_t episode,std::uint64_t tick) noexcept {
    if (!active.load()) return {};
    logging::Locked lock(mutex);
    auto now=GetTickCount64();
    if (owner!=session.owner || episode!=session.episode) return {};
    if (!valid()) {
        // A lost owner or air observation breaks the neutral pair. A
        // later valid poll must not use the pre-interruption transition.
        session.reentry.cleared=false;
        return {};
    }
    observe_footer_release(now);
    if(!session.lease.intent(now))return {};
    if(session.finger.active()) {
        if(!tick)return session.finger.control(); // Legacy hand-only reads cannot advance a gesture.
        auto result=session.finger.poll(now,tick,finger_settings_applied(now),finger_observation());
        if(!session.finger.active()) {retire("fingerflip_timeout_or_owner");return {};}
        if(session.finger.completed()) {
            const auto destination=session.finger.row()->destination;
            logging::later(logging::Level::info,logging::Channel::skater,
                "ARCADE NATIVE FINGERFLIP RETURN: serial={} identity={} destination={} native_grabbing=true scoring_acceptance=unverified.",
                session.serial,session.finger.row()->identity,destination);
            session.lease.request(family_profile(destination),now,true);session.reported=false;session.input_sequence=0;
            for (auto& actor:session.actors) actor.reported=false;
            session.finger.cancel();session.finger_settings_since=0;
            session.finger_settings_evidence=session.finger_settings_reports=0;
            session.finger_native_setting_evidence=session.finger_native_setting_reports=0;
            input::gameplay_options().release(finger_settings_owner);
        }
        return result;
    }
    const auto observed=retarget_observation();
    if (session.reentry.waiting && session.reentry.cleared && GrabReentry::neutral(observed)) {
        // The producer's state reads can cross the last heartbeat or
        // lose the airborne owner. Never renew the original press here.
        const bool current=valid();
        const auto checked=GetTickCount64();
        if (!current || checked<now || !session.lease.intent(checked)) {
            session.reentry.cleared=false;
            return {};
        }
        now=checked;
    }
#if defined(DINGOSDK_DEV_TOOLS)
    observe_repeat(repeat_watch.producer,observed,now);
#endif
    const auto admission=session.reentry.resume(observed,session.lease,now);
    if(admission==GrabReentry::Admission::released_before_start) {
#if defined(DINGOSDK_DEV_TOOLS)
        trace_repeat(RepeatStage::withdrawn,now);
#endif
        retire("released_before_repeat_hand");return {};
    }
    if(admission!=GrabReentry::Admission::deliver)return {};
    const bool changing=session.lease.changing_family();
    const auto result=session.lease.controls(observed,foot_settings_applied(now));
#if defined(DINGOSDK_DEV_TOOLS)
    // Producer's logical hand before the stance-dependent pad mapping.
    if(result.hands)trace_repeat(RepeatStage::hand,now,result.hands);
#endif
    if(changing && !session.lease.changing_family())
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB FAMILY CLEAR: serial={} episode={} family={} grabbing={} can_grab={} valid={} native_actor_acceptance=false.",
            session.serial,session.episode,observed.family,observed.grabbing,observed.can_grab,observed.valid);
    return result;
}
static bool fingerflip_impl(const NoBailSkater& owner,std::uint64_t episode,std::uint8_t id,
               std::span<const StickStep> steps,std::uint64_t tick,bool mirror) noexcept {
    if(!active.load())return false;
    logging::Locked lock(mutex);const auto now=GetTickCount64();
    if(!valid() || owner!=session.owner || episode!=session.episode || !session.lease.physical_hold(now) ||
        !session.lease.selected() || !guid_is(assets[9].object,assets[9].guid) ||
        !guid_is(assets[10].object,assets[10].guid))return false;
    const auto observed=finger_observation();
    if(session.reentry.waiting)return false;
    const auto source=retarget_observation();
    const auto source_into=family_entry_index(*session.lease.selected(),source,now);
    if(!observed.valid || (observed.state_known && observed.in_fingerflip) || !session.finger.start(*session.lease.selected(),
        session.lease.acknowledged() || source_into>=0,source,id,steps,now,tick,mirror))return false;
    session.lease.begin_transition();session.blank={};
    // A grab still coming in keeps its press and its serial: see keeps_parent().
    if(session.reported) {session.serial=++serial;session.input_sequence=0;}
    for(std::size_t i=grab_actor_count;i<session.actors.size();++i)session.actors[i]={};
    restore();refresh_finger_settings(now);
    if(source_into>=0) {
        const auto index=static_cast<unsigned>(source_into);const auto& a=session.actors[index];
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE GRAB FAMILY ENTRY: serial={} family={} actor={} actor_asset={} before={} after={} delta={} initialized=true detailed_pose_acceptance=false.",
            session.serial,source.family,a.object,grab_actor_asset(index).name,a.before,a.after,a.delta);
    }
    logging::later(logging::Level::info,logging::Channel::skater,
        "ARCADE NATIVE FINGERFLIP REQUEST: serial={} episode={} gesture={} expected_identity={} source_family={} destination={} source_into_verified={} animation_acknowledged=false.",
        session.serial,episode,id,session.finger.row()->identity,session.finger.row()->family,session.finger.row()->destination,source_into>=0);
    return true;
}
static bool continues_impl(const NoBailSkater& owner,std::uint64_t episode,Lineage origin,Flight air) noexcept {
    if (!active.load()) return false;
    logging::Locked lock(mutex);
    return !session.reentry.waiting && valid() && owner==session.owner && episode && episode==session.episode &&
        air.number==episode && air==session.air && origin==session.lineage &&
        session.lease.intent(GetTickCount64()) && retarget_observation().eligible(session.lease.selected()) && valid();
}
void trace_input(const InputTrace& trace) noexcept {
    Event e{};e.input_trace=true;e.ms=trace.ms;e.physical=trace.physical;
    e.extra=trace.extra;e.native_adapter=trace.native_adapter;e.retired=trace.retired;e.native_owner=trace.native_owner;
    e.origin_action=trace.origin_action;e.current_action=trace.current_action;e.failed_proofs=trace.failed_proofs;
    e.gate=trace.gate;e.disposition=trace.disposition;e.result=trace.result;
    logging::Locked lock(mutex);enqueue(e);
}
void before_transition(std::uintptr_t view,float delta) noexcept {
    if (!active.load() || !std::isfinite(delta) || delta<=0) return;
    logging::Locked lock(mutex);
    if (observe_paused_repeat()) return;
    if (!valid()) {retire("transition_owner");return;}
    if (view!=session.block+contract::block_view) return;
    const auto now=GetTickCount64();
    if(session.reentry.waiting) {
        if(!session.lease.intent(now)){retire("repeat_lease");return;}
        restore();
        const auto observed=retarget_observation();
        session.reentry.transition(observed);
#if defined(DINGOSDK_DEV_TOOLS)
        observe_repeat(repeat_watch.transition,observed,now);
        if(session.reentry.cleared)trace_repeat(RepeatStage::neutral,now);
#endif
        return;
    }
    acknowledge(now);
    observe_footer_release(now);
    // Native fingerflip entry temporarily leaves IsGrabbing. Its actor and
    // destination own this handoff; the old pose must not be reasserted here.
    if(session.finger.active()) {restore();return;}
    if(!session.keep_left_over) {
        // Do what the game does when a grab ends in the air, for one that a
        // landing cut short. Only with no grab, no hand and no foot involved.
        const auto observed=retarget_observation();
        const auto feet=sample_footer_state([](unsigned index,bool& value) noexcept {
            const auto at=address(index);
            return at && read(at,value);
        });
        if(session.lease.left_over(observed,feet.active()) && write(address(6),0,4)) {
            session.cleared_family=observed.family;++session.cleared_steps;
        }
    }
    if(session.lease.changing_family()) {restore();return;}
    if(session.lease.releasing_footer()) {restore();return;}
    if (session.lease.acknowledged()) {
        bool grabbing{};const auto at=address(4);
        if (!at || !read(at,grabbing) || !grabbing) {retire("native_exit");return;}
    }
    if (!session.lease.intent(now)) {retire("transition_lease");return;}
    const auto& p=*session.lease.selected();
    const std::array<std::uint32_t,4> values{0,1,std::bit_cast<std::uint32_t>(p.x),std::bit_cast<std::uint32_t>(p.y)};
    // The original trigger-input path owns hand intent and CanGrab. HIL proved
    // hand-state writes alone bypass that eligibility producer. Only the two
    // inspected pose-request signals are supplied here; native eligibility,
    // identities, animation clocks, blending and physics remain game-owned.
    for (unsigned i=2;i<4;++i) {
        const auto at=address(i);const unsigned size=i<2?1:4;auto& w=session.writes[i];
        if (!at || (w.at && w.at!=at)) {retire("signal_address");return;}
        if (!w.at) {
            std::uint32_t previous{};if (!bits(at,size,previous)) {retire("signal_read");return;}
            w={at,previous,values[i],size};
        }
        w.value=values[i];if (!write(at,w.value,size)) {retire("signal_write");return;}
    }
}
bool start(std::uintptr_t base,Observers required) noexcept {
    if (hooks_ready.load()) return required==observers;
    for(const auto& observer:required)
        if(!observer.initialized || !observer.before || !observer.after)return false;
    if (!supported_build::running_image_matches(base)) return false;
    for (const auto& fp:contract::functions) {std::array<unsigned char,32> bytes{};if (!read(base+fp.rva,bytes) || bytes!=fp.bytes) return false;}
    image=base;observers=required;std::array<void*,2> targets{},originals{};
    const std::array<void*,2> replacements{reinterpret_cast<void*>(&initialize),reinterpret_cast<void*>(&evaluate)};
    auto rollback=[&]{for (auto target:targets) if(target){hook_disable(target);hook_remove(target);}};
    for (unsigned i=0;i<2;++i) {
        targets[i]=reinterpret_cast<void*>(base+contract::functions[i].rva);
        if (hook_prepare(targets[i],replacements[i],&originals[i])!=HookOk) {rollback();return false;}
    }
    original_initialize=reinterpret_cast<contract::Initialize>(originals[0]);
    original_evaluate=reinterpret_cast<contract::Evaluate>(originals[1]);
    for (auto target:targets) if (hook_queue_enable(target)!=HookOk) {rollback();return false;}
    if (hook_apply_queued()!=HookOk) {rollback();return false;}
    if(!settings::native_boolean_read().attach(&finger_setting_read)) {rollback();return false;}
    hooks_ready.store(true);return true;
}
static bool initializing_impl(std::uint64_t sequence) noexcept {
    logging::Locked lock(mutex);
    if(!active.load() || !session.serial || !sequence || session.input_sequence!=sequence ||
       session.reentry.waiting || session.finger.active() || session.reported || session.lease.acknowledged() ||
       session.lease.selected()!=find("basic_bs_grab") || !session.episode || session.air.number!=session.episode ||
       !session.lease.intent(GetTickCount64()) || !valid())return false;
    for(unsigned i=0;i<pose_actor_end;++i) {
        const auto& a=session.actors[i];
        if(a.initialized && a.initialized_serial==session.serial && actor_profile(i)==session.lease.selected() &&
           a.object && actor_index(a.object)==static_cast<int>(i))return true;
    }
    return false;
}
bool fingerflip_started() noexcept {
    logging::Locked lock(mutex);
    return session.finger.active() && session.finger.acknowledged();
}
static Delivery delivery_impl(std::uint64_t service) noexcept {
    logging::Locked lock(mutex);
    return evaluated_service==service && gameplay_allowed.load() && assets_ready.load()?evaluated_grab:Delivery{};
}
std::uint64_t acquire_session() noexcept {
    std::lock_guard lock(session_mutex);
    if(active_session.load() || next_session==UINT64_MAX)return 0;
    const auto service=++next_session;active_session.store(service);return service;
}
void release_session(std::uint64_t service) noexcept {
    std::lock_guard lock(session_mutex);
    if(!service || service!=active_session.load())return;
    maintain(false);active_session.store(0);
}
void tick(std::uint64_t service,bool permitted) noexcept {
    std::lock_guard lock(session_mutex);
    if(service && service==active_session.load())maintain(permitted);
}
bool available(std::uint64_t service) noexcept {
    return service && service==active_session.load() && available_impl();
}
void cancel(std::uint64_t service) noexcept {
    std::lock_guard lock(session_mutex);
    if(service && service==active_session.load())cancel_impl();
}
void refresh(std::uint64_t service,const NoBailSkater& owner,std::uint64_t episode,bool held,bool permitted,
             const RefreshStep& proof) noexcept {
    std::lock_guard lock(session_mutex);
    if(service && service==active_session.load())refresh_impl(owner,episode,held,permitted,proof);
}
bool request(std::uint64_t service,const NoBailSkater& owner,std::uint64_t episode,
        const Request& physical,const Profile* profile,bool held) noexcept {
    std::lock_guard lock(session_mutex);
    return service && service==active_session.load() && request_impl(owner,episode,physical,profile,held);
}
bool fingerflip(std::uint64_t service,const NoBailSkater& owner,std::uint64_t episode,std::uint8_t id,
        std::span<const StickStep> steps,std::uint64_t tick,bool mirror) noexcept {
    std::lock_guard lock(session_mutex);
    return service && service==active_session.load() && fingerflip_impl(owner,episode,id,steps,tick,mirror);
}
Control controls(std::uint64_t service,const NoBailSkater& owner,std::uint64_t episode,std::uint64_t tick) noexcept {
    std::lock_guard lock(session_mutex);
    return service && service==active_session.load()?controls_impl(owner,episode,tick):Control{};
}
bool initializing(std::uint64_t service,std::uint64_t sequence) noexcept {
    std::lock_guard lock(session_mutex);
    return service && service==active_session.load() && initializing_impl(sequence);
}
Delivery delivery(std::uint64_t service) noexcept {
    std::lock_guard lock(session_mutex);
    return service && service==active_session.load()?delivery_impl(service):Delivery{};
}
bool continues(std::uint64_t service,const NoBailSkater& owner,std::uint64_t episode,Lineage origin,Flight air) noexcept {
    std::lock_guard lock(session_mutex);
    return service && service==active_session.load() && continues_impl(owner,episode,origin,air);
}
}
