#include "native_flip.h"
#include "Engine/Game/Skater/flip_motion_entry.h"
#include "Engine/Game/Skater/launch_ways.h"
#include "Engine/Game/Skater/native_assets.h"
#include "Engine/Game/Skater/native_bool_default.h"
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Game/Build/addresses.h"
#include "later_logging.h"
#include "Engine/Core/Log/logging.h"
#include "Engine/Game/Abi/native_data.h"
#include "Engine/Game/Build/image_identity.h"
#include "Engine/Game/Build/20260929/flip_transition.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Engine/Game/Build/20260929/action_properties.h"
#include <algorithm>
#include <atomic>
#include <format>
#include <mutex>
#include <string>
#include <type_traits>
#include <Windows.h>

namespace dingosdk::skater_actions::flip {
namespace {
namespace contract=addr::flip_transition;
namespace launch_ways=skater_control::launch_ways;
using skater_control::flip_motion::Guid;
using skater_control::flip_motion::sample_airborne;
using skater_control::flip_motion::post_pop_entry;
using skater_control::flip_motion::ordinary_flip;
using skater_control::native_assets_current;
Interlock interlock;
using Candidate=contract::Candidate;
using Evaluate=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,float,std::uintptr_t);
using Commit=bool(*)(std::uintptr_t,std::uintptr_t,std::uintptr_t,bool);
Candidate original_candidate{}; Evaluate original_evaluate{}; Commit original_commit{};
std::uintptr_t image{};
std::atomic<bool> hooks_ready{}, assets_ready{}, gameplay_allowed{};
std::mutex mutex;
// Client admission is serialized separately from native actor callbacks. Never
// take session_mutex while holding mutex: tick/release retire the actor below.
std::mutex session_mutex;
std::atomic<std::uint64_t> active_session{};
std::uint64_t next_session{};
struct Lease {
    NoBailSkater owner{};
    std::uintptr_t block{};
    std::uint64_t serial{}, expires{};
    std::int32_t requested{};
    bool airborne{}, delivered{}, from_rail{};
    float slowest{still_rising};
    std::uintptr_t initialized_ptm{};
#if defined(DINGOSDK_DEV_TOOLS)
    std::uint64_t advancing_evaluations{};
    std::uint32_t advancing_commit_steps{},prediction_commit_steps{};
#endif
};
Lease lease;
struct LaunchHold {
    NoBailSkater owner{};
    std::uintptr_t block{};
    std::uint64_t until{};
    float slowest{still_rising};
};
LaunchHold launch_hold;
skater_control::ActionDelivery delivery_state;
NoBailSkater delivery_owner{};
std::uint64_t next_serial{}, retry_at{};
struct StateAsset { const char* name; Guid guid; std::uintptr_t object{}; };
std::array<StateAsset,5> assets{{
    {"Animation/Dingo/EnumGS.Anim.CurrentFlipTrick",contract::current},
    {"Animation/Dingo/EnumGS.Intent.FlipTrick",contract::intent},
    {"Animation/Dingo/Bool.Anim.Stateflow.IsFlipTrickChanged",contract::changed},
    {"Animation/Dingo/Bool.Intent.AllowFlipTrickReselection",contract::allow},
    {"Animation/Dingo/Bool.Anim.IsGrabbing",addr::action_properties::grabbing}
}};
template<class T> bool read(std::uintptr_t at,T& value) noexcept { return memory::peek(at,value); }
std::uintptr_t pointer(std::uintptr_t at) noexcept { std::uintptr_t p{};return read(at,p)?p:0; }
bool guid_is(std::uintptr_t object,const Guid& expected) noexcept {
    Guid value{};return object>=contract::minimum_asset && read(object-contract::asset_guid_before,value) && value==expected;
}
std::uintptr_t state_block(const NoBailSkater& owner) noexcept {
    const auto collection=pointer(owner.entity+contract::entity_components);
    std::uint8_t count{};
    if (!collection || pointer(collection)!=owner.entity || !read(collection+contract::collection_count,count) || count>contract::maximum_components) return 0;
    for (unsigned i=0;i<count;++i) {
        const auto component=pointer(collection+contract::collection_entries+i*contract::component_stride);
        if (component && pointer(component)==image+contract::animation_component_vtable) {
            const auto animatable=pointer(component+contract::component_animatable);
            const auto holder=pointer(animatable+contract::animatable_holder);
            const auto block=pointer(holder+contract::holder_block);
            return pointer(block)==image+contract::block_vtable?block:0;
        }
    }
    return 0;
}
std::uintptr_t state_address(const Lease& l,unsigned index) noexcept {
    const auto& asset=assets[index]; std::uint32_t handle{},valid{};
    if (!guid_is(asset.object,asset.guid) || !read(asset.object+contract::asset_handle,handle) || !(handle>>24)) return 0;
    const auto page=pointer(l.block+contract::block_pages+contract::pointer_stride*(handle&contract::page_mask));
    const auto offset=(handle>>contract::page_shift)&contract::offset_mask;
    if (!page || !read(page+contract::page_occupied+contract::occupied_stride*(offset>>contract::occupied_shift),valid) || !(valid&(1u<<(offset&contract::occupied_mask)))) return 0;
    return page+offset;
}
template<class T> bool state(const Lease& l,unsigned index,T& value) noexcept {
    const auto at=state_address(l,index); return at && read(at,value);
}
bool state(const Lease& l,unsigned index,bool& value) noexcept {
    const auto& asset=assets[index];
    if (!guid_is(asset.object,asset.guid)) return false;
    // These exact native action descriptors are authenticated by GUID. The
    // native Boolean getter uses its asset default before allocating a model
    // cell. AC08 retained a zero key for IsGrabbing during supported riding.
    // An allocated but absent cell remains unknown; never guess false or write
    // the default into the rider. Owner/block checks remain with the caller.
    const auto inherited=read_native_bool_default(
        [](auto at,auto& out) noexcept { return read(at,out); },image,asset.object);
    if (inherited) { value=*inherited;return true; }
    std::uint8_t raw{};
    const auto at=state_address(l,index);
    if (!at || !read(at,raw) || raw>1) return false;
    value=raw!=0;
    return true;
}
bool write_intent(const Lease& l,std::int32_t value) noexcept {
    const auto at=state_address(l,1); if (!at || at%alignof(std::int32_t)) return false;
    __try { *reinterpret_cast<std::int32_t*>(at)=value;return true; }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool valid(const Lease& l) noexcept {
    if (!l.serial || !gameplay_allowed.load() || !assets_ready.load() || GetTickCount64()>l.expires) return false;
    NoBailSkater owner{};
    return no_bail_skater(owner) && owner==l.owner && state_block(owner)==l.block;
}
bool in_air(const Lease& l) noexcept {
    return sample_airborne([&](std::uint32_t& value) noexcept {
        return read(l.owner.context+addr::skater_state::physics_state_offset,value);
    },[&]() noexcept {
        NoBailSkater owner{};
        return no_bail_skater(owner) && owner==l.owner && state_block(owner)==l.block;
    });
}
bool rising(const Lease& l) noexcept {
    const auto board=pointer(pointer(l.owner.core+contract::core_board_holder)+contract::board_holder_physics);
    const auto bodies=pointer(board+contract::board_bodies); std::uint32_t count{};float vy{};
    return pointer(board)==image+contract::board_physics_vtable && pointer(bodies+contract::body_owner)==board && read(bodies,count) && count==contract::board_body_count &&
        read(bodies+contract::body_velocity_y,vy) && std::isfinite(vy) && vy>l.slowest;
}
Lease snapshot() noexcept { logging::Locked lock(mutex);return lease; }
// Called under mutex, never across a native callback. As in retire_locked,
// read the published skater without taking the session or grab locks.
bool current_air_locked(const Lease& seen) noexcept {
    return seen.serial && lease.serial==seen.serial && lease.requested==seen.requested &&
        lease.delivered==seen.delivered && lease.from_rail==seen.from_rail &&
        lease.owner==seen.owner && lease.block==seen.block && lease.expires==seen.expires &&
        valid(lease) && in_air(lease) && GetTickCount64()<=lease.expires;
}
// A jump out of a Manual leaves its launch another way than one from the ground, and
// so may one in fakie. launch_ways.h says which ways are kept shut, and when.
bool launch_exit(std::uintptr_t context,std::uint32_t index,launch_ways::Wait wait) noexcept {
    const auto way=launch_ways::way_at([](auto at,auto& out) noexcept { return read(at,out); },context,index);
    return way && launch_ways::held(*way,wait);
}
// A rail pop leaves TrickLaunch through EarlyInAir before the flip window
// closes. The actor still reports the Ollie after that exit, but a new intent
// can no longer start a clip. Hold only a plain jump's exits, only while rising.
bool holds_launch(std::uintptr_t context,std::uint32_t index,std::uintptr_t view) noexcept {
    LaunchHold hold;
    { logging::Locked lock(mutex);if (lease.serial) return false;hold=launch_hold; }
    if (!hold.until || view!=hold.block+contract::block_view || GetTickCount64()>hold.until ||
        !gameplay_allowed.load() || !assets_ready.load() || !launch_exit(context,index,launch_ways::Wait::may_come)) return false;
    NoBailSkater owner{};
    if (!no_bail_skater(owner) || owner!=hold.owner || state_block(owner)!=hold.block) return false;
    Lease seen{hold.owner,hold.block};
    seen.slowest=hold.slowest;
    std::int32_t current{};bool grabbing{};
    return in_air(seen) && rising(seen) && state(seen,0,current) &&
        (current==1 || current==16 || current==31) && state(seen,4,grabbing) && !grabbing &&
        !interlock.blocks_flip(hold.owner);
}
#if defined(DINGOSDK_DEV_TOOLS)
// Names the way the game takes out of a launch that is held or has a flip asked
// of it. Out of a Manual the launch ends 0.2 s after the takeoff, held or not (64
// of 64 in the Deck logs to AC392, none of 42 from both trucks), so some other
// transition than the two held here must lead out. It also lists what each such
// node offers, once. Read only.
struct LaunchExits {
    std::mutex guard;
    std::array<std::uintptr_t,12> nodes{};
    std::size_t known{};
    std::uint64_t jump{};
    std::array<std::uint64_t,10> said{};
    std::size_t lines{};
};
LaunchExits launch_exits;
std::string transition_name(std::uintptr_t entries,std::uint32_t index) {
    Guid g{};
    const auto at=pointer(entries+contract::entry_stride*index+contract::entry_transition)&~contract::transition_tag;
    if (at<contract::minimum_asset || !read(at-contract::asset_guid_before,g)) return "unread";
    return std::format("{:02x}{:02x}{:02x}{:02x}-{:02x}{:02x}-{:02x}{:02x}",g[3],g[2],g[1],g[0],g[5],g[4],g[7],g[6]);
}
void note_launch_exit(const Lease& l,std::uintptr_t context,std::uint32_t index,std::uintptr_t view,float delta,std::uint32_t result) {
    LaunchHold hold;
    { logging::Locked lock(mutex);hold=launch_hold; }
    const bool leased=l.serial && view==l.block+contract::block_view && valid(l);
    const bool held=hold.until && view==hold.block+contract::block_view && GetTickCount64()<=hold.until;
    if (!leased && !held) return;
    Lease seen{hold.owner,hold.block};
    if (leased) seen=l;
    if (!in_air(seen)) return;
    const auto node=pointer(context+contract::context_node),entries=pointer(node+contract::node_entries);
    std::uint32_t count{};
    if (!entries || !read(entries-contract::entries_count_before,count)) return;
    count=std::min<std::uint32_t>(count&contract::entries_count_mask,32);
    std::lock_guard lock(launch_exits.guard);
    auto& seen_nodes=launch_exits.nodes;
    const auto last=seen_nodes.begin()+static_cast<std::ptrdiff_t>(launch_exits.known);
    if (launch_exits.known<seen_nodes.size() && std::find(seen_nodes.begin(),last,entries)==last) {
        seen_nodes[launch_exits.known++]=entries;
        std::string list;
        for (std::uint32_t i=0;i<count;++i) list+=std::format(" {}:{}",i,transition_name(entries,i));
        logging::later(logging::Level::info,logging::Channel::skater,"NATIVE LAUNCH NODE: node={:x} ways={}{}.",entries&0xffffffu,count,list);
    }
    if (result==contract::invalid_candidate || index>=count) return;
    const auto jump=hold.until?hold.until:l.expires;
    if (launch_exits.jump!=jump) { launch_exits.jump=jump;launch_exits.lines=0; }
    // The air trick exit answers two ticks after the takeoff already, without ending the
    // launch. Seen again in the window where it does, it is worth a second line.
    constexpr float window_ticks=20;
    const auto key=(static_cast<std::uint64_t>(entries)<<9)|(static_cast<std::uint64_t>(delta>=window_ticks)<<8)|index;
    const auto end=launch_exits.said.begin()+static_cast<std::ptrdiff_t>(launch_exits.lines);
    if (launch_exits.lines==launch_exits.said.size() || std::find(launch_exits.said.begin(),end,key)!=end) return;
    launch_exits.said[launch_exits.lines++]=key;
    std::int32_t current{},intent{};
    bool changed{},allowed{};
    const bool known=state(seen,0,current) && state(seen,1,intent) && state(seen,2,changed) && state(seen,3,allowed);
    logging::later(logging::Level::info,logging::Channel::skater,
        "NATIVE LAUNCH WAY OUT: node={:x} way={}:{} result={} held={} serial={} known={} current={} intent={} changed={} allowed={} rising={} delta={}.",
        entries&0xffffffu,index,transition_name(entries,index),result,held,l.serial,known,current,intent,changed,allowed,rising(seen),delta);
}
#endif
std::uint32_t candidate(std::uintptr_t context,std::uint32_t index,std::uintptr_t view,float delta,std::uint32_t flags,float limit) {
    interlock.before_transition(view,delta);
    auto l=snapshot();
    if (valid(l) && view==l.block+contract::block_view && in_air(l)) {
        std::int32_t current{}, intent{}; bool changed{},allowed{};
        if (state(l,0,current) && state(l,1,intent) && state(l,2,changed) && state(l,3,allowed)) {
            const bool ollie=current==1 || current==16 || (l.from_rail && current==31);
            if (ollie && l.requested && !l.delivered && allowed && rising(l) && (intent==0 || intent==current)) {
                logging::Locked lock(mutex);
                std::int32_t actor_now{},intent_now{};
                bool allowed_now{};
                if (current_air_locked(l) && state(l,0,actor_now) && actor_now==current &&
                    state(l,1,intent_now) && intent_now==intent && state(l,3,allowed_now) && allowed_now &&
                    rising(l) && GetTickCount64()<=lease.expires && write_intent(l,l.requested)) {
                    lease.delivered=l.delivered=true;
                    (void)delivery_state.intent(l.serial,GetTickCount64());
#if defined(DINGOSDK_DEV_TOOLS)
                    logging::later(logging::Level::info,logging::Channel::skater,
                        "NATIVE FLIP INTENT: serial={} current={} previous_intent={} requested={} changed={} allowed={}.",
                        l.serial,current,intent,l.requested,changed,allowed);
#endif
                }
            }
            // Keep the existing launch node available for its native IsChanged
            // self-transition. Pending selection must survive its evaluation;
            // ID changes alone are not animation acknowledgments.
            if ((ollie && rising(l)) || (l.delivered && current==l.requested && changed)) {
                if (launch_exit(context,index,l.requested?launch_ways::Wait::asked:launch_ways::Wait::may_come)) {
                    logging::Locked lock(mutex);
                    std::int32_t actor_now{};
                    bool changed_now{};
                    if (current_air_locked(l) && state(l,0,actor_now) && actor_now==current &&
                        ((ollie && rising(l)) || (l.delivered && actor_now==l.requested &&
                         state(l,2,changed_now) && changed_now)) && GetTickCount64()<=lease.expires)
                        return contract::invalid_candidate;
                }
            }
        }
    }
    if (!l.serial && holds_launch(context,index,view)) return contract::invalid_candidate;
    // Native reads argument five at entry RSP+0x28 and argument six at
    // RSP+0x30. Both are required even when no Arcade lease is active.
    const auto result=original_candidate(context,index,view,delta,flags,limit);
#if defined(DINGOSDK_DEV_TOOLS)
    note_launch_exit(l,context,index,view,delta,result);
#endif
    return result;
}
static_assert(std::is_same_v<decltype(&candidate), contract::Candidate>);
struct Evaluation {
    Lease lease{};
    std::uintptr_t ptm{};
#if defined(DINGOSDK_DEV_TOOLS)
    std::uint32_t commit_steps{};
#endif
    // Debug observations only. Each reached milestone includes all preceding
    // checks on that call. Never consult these flags for gameplay decisions.
    enum Step : std::uint32_t {
        called=1, matching_path=2, live_air=4, new_motion=8,
        matching_selection=16, matched_entry=32, native_success=64
    };
    void record(Step step) noexcept {
#if defined(DINGOSDK_DEV_TOOLS)
        commit_steps|=step;
#else
        (void)step;
#endif
    }
};
thread_local Evaluation* evaluating{};
bool commit(std::uintptr_t path,std::uintptr_t result,std::uintptr_t parameters,bool update) {
    auto* const e=evaluating;
    // A rejected selection must not qualify any other call on this evaluation.
    const auto select_entry=[&]() noexcept {
        if (!e) return false;
        e->record(Evaluation::called);
        if (path!=e->ptm+contract::ptm_path) return false;
        e->record(Evaluation::matching_path);
        if (!valid(e->lease) || !in_air(e->lease)) return false;
        e->record(Evaluation::live_air);
        float duration{};
        if (!read(e->ptm+contract::ptm_duration,duration) || !(duration>1e30f)) return false;
        e->record(Evaluation::new_motion);
        std::int32_t selected{};
        if (!state(e->lease,0,selected) || selected!=e->lease.requested) return false;
        e->record(Evaluation::matching_selection);
        const auto entry=post_pop_entry([](auto at,auto& out){return read(at,out);},image,result);
        if (!entry) return false;
        // Metadata lookup may overlap cancellation or a replacement ticket.
        logging::Locked lock(mutex);
        if (!current_air_locked(e->lease) ||
            !read(e->ptm+contract::ptm_duration,duration) || !(duration>1e30f) ||
            !state(e->lease,0,selected) || selected!=e->lease.requested ||
            GetTickCount64()>lease.expires) return false;
        // The native selection owns its path and actor. Change only the post-pop sample.
        *reinterpret_cast<std::uint32_t*>(result)=entry->key;
        e->record(Evaluation::matched_entry);
        return true;
    };
    const bool selected_entry=select_entry();
    const bool committed=original_commit(path,result,parameters,update);
    if (committed && selected_entry && e) {
        e->record(Evaluation::native_success);
        logging::Locked lock(mutex);
        std::int32_t selected{};
        if (current_air_locked(e->lease) && state(e->lease,0,selected) && selected==e->lease.requested) {
            const auto now=GetTickCount64();
            if (now<=lease.expires && delivery_state.commit(e->lease.serial,now))
                lease.initialized_ptm=e->ptm;
        }
    }
    return committed;
}
std::uintptr_t evaluate(std::uintptr_t ptm,std::uintptr_t output,float delta,std::uintptr_t context) {
    const auto l=snapshot();
    Evaluation e{l,ptm};
    auto* previous=evaluating;
    const bool eligible=valid(l) && l.delivered && ordinary_flip(l.requested) &&
        pointer(context+contract::context_node)==l.block+contract::block_view && pointer(ptm)==image+contract::ptm_vtable &&
        guid_is(pointer(ptm+contract::ptm_asset),contract::launch_ptm);
    evaluating=eligible?&e:nullptr;
    const auto result=original_evaluate(ptm,output,delta,context);
    evaluating=previous;
    // Zero-delta prediction creates disposable controllers. Only the real
    // advancing evaluation can complete delivery; do not retire on prediction.
#if defined(DINGOSDK_DEV_TOOLS)
    if (eligible && delta==0 && e.commit_steps) {
        logging::Locked lock(mutex);
        if(lease.serial==l.serial)lease.prediction_commit_steps|=e.commit_steps;
    }
#endif
    if (eligible && delta>0 && valid(l)) {
#if defined(DINGOSDK_DEV_TOOLS)
        {
            logging::Locked lock(mutex);
            if(lease.serial==l.serial) {
                ++lease.advancing_evaluations;
                lease.advancing_commit_steps|=e.commit_steps;
            }
        }
#endif
        float duration{},ticks{};std::int32_t selected{};
        if (state(l,0,selected) && selected==l.requested && read(ptm+contract::ptm_duration,duration) &&
            duration>0 && duration<10000 && read(ptm+contract::ptm_ticks,ticks) && ticks>0 && pointer(ptm+contract::ptm_controller)) {
            logging::Locked lock(mutex);
            // Only this advancing evaluation confirms the selected actor.
            if (lease.initialized_ptm!=ptm || !current_air_locked(l) ||
                !state(l,0,selected) || selected!=l.requested ||
                pointer(context+contract::context_node)!=l.block+contract::block_view ||
                pointer(ptm)!=image+contract::ptm_vtable ||
                !guid_is(pointer(ptm+contract::ptm_asset),contract::launch_ptm) ||
                !read(ptm+contract::ptm_duration,duration) || !(duration>0 && duration<10000) ||
                !read(ptm+contract::ptm_ticks,ticks) || !(ticks>0) ||
                !pointer(ptm+contract::ptm_controller))return result;
            const auto now=GetTickCount64();
            if (now<=lease.expires &&
                delivery_state.initialize(l.serial,now)) {
                std::int32_t intent{};
                if (state(l,1,intent) && intent==l.requested && current_air_locked(l)) write_intent(l,0);
                logging::later(logging::Level::info,logging::Channel::skater,
                    "ARCADE NATIVE FLIP: serial={} selected={} ticks={} duration={} native_evaluation=true.",l.serial,selected,ticks,duration);
                lease={};
            }
        }
    }
    return result;
}
}
namespace {
void retire_locked() noexcept {
    const auto now=GetTickCount64();
    (void)delivery_state.cancel(lease.serial,now,lease.serial && now>lease.expires);
#if defined(DINGOSDK_DEV_TOOLS)
    if(lease.serial && lease.requested)
        logging::later(logging::Level::info,logging::Channel::skater,
            "NATIVE FLIP RETIRED: serial={} requested={} delivered={} advancing_evaluations={} committed={} expired={}.",
            lease.serial,lease.requested,lease.delivered,lease.advancing_evaluations,
            lease.initialized_ptm!=0,now>lease.expires);
    if(lease.serial && lease.delivered && !lease.initialized_ptm)
        logging::later(logging::Level::info,logging::Channel::skater,
            "NATIVE FLIP COMMIT CHECK: serial={} advancing_steps={} prediction_steps={}.",
            lease.serial,lease.advancing_commit_steps,lease.prediction_commit_steps);
#endif
    NoBailSkater owner{};std::int32_t intent{};
    if (lease.delivered && no_bail_skater(owner) && owner==lease.owner && state_block(owner)==lease.block &&
        state(lease,1,intent) && intent==lease.requested) write_intent(lease,0);
    lease={};
}
}
static void cancel() noexcept {
    logging::Locked lock(mutex);
    retire_locked();
}
void cancel(std::uint64_t ticket) noexcept {
    logging::Locked lock(mutex);
    if (ticket && ticket==lease.serial) retire_locked();
}
std::optional<int> observed_trick(const NoBailSkater& expected) noexcept {
    if (!gameplay_allowed.load() || !assets_ready.load()) return std::nullopt;
    NoBailSkater before{}, after{};
    if (!no_bail_skater(before) || before != expected) return std::nullopt;
    const auto block = state_block(before);
    std::int32_t selected{};
    const Lease observation{before, block};
    if (!block || !in_air(observation) || !state(observation, 0, selected) || selected < 0 || selected > 58 ||
        !no_bail_skater(after) || after != before || state_block(after) != block || !in_air(observation))
        return std::nullopt;
    return selected;
}
static bool available() noexcept;
skater_control::ActionDelivery::Snapshot delivery(const NoBailSkater& expected,std::uint64_t ticket) noexcept {
    if (!available()) return {};
    logging::Locked lock(mutex);
    NoBailSkater current{};
    if (!no_bail_skater(current) || current!=expected || current!=delivery_owner) return {};
    return delivery_state.snapshot(ticket);
}
static bool available() noexcept { return hooks_ready.load() && assets_ready.load() && gameplay_allowed.load(); }
static void maintain(bool gameplay) noexcept {
    gameplay_allowed.store(gameplay);
    if (!gameplay) {
        { logging::Locked lock(mutex);launch_hold={}; }
        cancel();return;
    }
    if (!hooks_ready.load()) return;
    if (assets_ready.load() && !native_assets_current(std::span{assets},guid_is)) {
        assets_ready.store(false);
        cancel();
        logging::later(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE ASSET CACHE: family=flip invalidated=true.");
    }
    if (!assets_ready.load() && GetTickCount64()>=retry_at) {
        retry_at=GetTickCount64()+1000;
        const auto find=game::native_data().find_asset;
        if (find) {
            bool complete=true;
            for (auto& asset:assets) {
                if (guid_is(asset.object,asset.guid)) continue;
                asset.object=0;
                for (std::uint16_t domain=0;domain<contract::domain_count;++domain) {
                    if (!pointer(image+contract::domain_owners+contract::pointer_stride*domain)) continue;
                    const auto object=find(domain,asset.name);
                    if (guid_is(object,asset.guid)) { asset.object=object;break; }
                }
                complete=complete && asset.object;
            }
            assets_ready.store(complete);
        }
    }
    const auto l=snapshot();
    if (!l.serial) return;
    const bool air=in_air(l);
    if (!valid(l) || (l.airborne && !air)) { cancel(l.serial);return; }
    if (air) { logging::Locked lock(mutex);if (lease.serial==l.serial) lease.airborne=true; }
}
std::uint64_t acquire_session() noexcept {
    std::lock_guard lock(session_mutex);
    if (active_session.load() || next_session==UINT64_MAX) return 0;
    const auto session=++next_session;
    active_session.store(session);
    return session;
}
void release_session(std::uint64_t session) noexcept {
    std::lock_guard lock(session_mutex);
    if (!session || session!=active_session.load()) return;
    // Withdraw before publishing a vacant slot. No caller can inherit an armed
    // actor, owned intent or a permitted service from the previous session.
    maintain(false);
    active_session.store(0);
}
void tick(std::uint64_t session,bool permitted) noexcept {
    std::lock_guard lock(session_mutex);
    if (session && session==active_session.load()) maintain(permitted);
}
bool available(std::uint64_t session) noexcept {
    return session && session==active_session.load() && available();
}
bool permits_gesture(std::uint64_t session,const NoBailSkater& owner) noexcept {
    if(!available(session) || interlock.blocks_flip(owner))return false;
    NoBailSkater current{},after{};
    if(!no_bail_skater(current) || current!=owner || snapshot().serial)return false;
    const auto block=state_block(owner);
    bool grabbing{};
    // The compatibility grab interlock observes its own action lease. Its
    // OFF path does not read stock grabbing, so independently authenticate the
    // existing native property for this generic input execution service.
    const Lease observation{owner,block};
    return block && state(observation,4,grabbing) && !grabbing &&
        no_bail_skater(after) && after==owner;
}
bool permits_air_steering(std::uint64_t session,const NoBailSkater& owner,
        std::uint64_t owned_ticket,bool owned_grab) noexcept {
    if(!available(session) || (!owned_grab && interlock.blocks_flip(owner)))return false;
    NoBailSkater current{},after{};
    if(!no_bail_skater(current) || current!=owner)return false;
    const auto pending=snapshot();
    if(pending.serial && (!owned_ticket || pending.serial!=owned_ticket ||
       pending.owner!=owner || !valid(pending)))return false;
    const auto block=state_block(owner);
    bool grabbing{};
    const Lease observation{owner,block};
    return block && (!pending.serial || pending.block==block) &&
        state(observation,4,grabbing) && (!grabbing || owned_grab) &&
        no_bail_skater(after) && after==owner && available(session) &&
        snapshot().serial==pending.serial;
}
// How slowly the board may climb while a flip still starts, held launch or not.
static float held_slowest_locked(const NoBailSkater& owner,std::uintptr_t block,std::uint64_t now) noexcept {
    const bool held=launch_hold.until && owner==launch_hold.owner && block==launch_hold.block && now<=launch_hold.until;
    return held?launch_hold.slowest:still_rising;
}
std::uint64_t arm(std::uint64_t session,const NoBailSkater& owner,bool from_rail) noexcept {
    if (!available(session)) return 0;
    const auto block=state_block(owner);
    if (!block) return 0;
    logging::Locked lock(mutex);
    if (!available(session)) return 0;
    const auto now=GetTickCount64();
    lease={owner,block,++next_serial,now+2500};
    lease.from_rail=from_rail;
    lease.slowest=held_slowest_locked(owner,block,now);
    delivery_owner=owner;
    delivery_state.begin(lease.serial,now);
    return lease.serial;
}
void retain_launch(std::uint64_t session,const NoBailSkater& owner,std::uint64_t until,float slowest) noexcept {
    if (!available(session)) return;
    const auto block=state_block(owner);
    logging::Locked lock(mutex);
    if (available(session) && block) launch_hold={owner,block,until,slowest};
}
void release_launch(std::uint64_t session) noexcept {
    logging::Locked lock(mutex);
    if (session && session==active_session.load()) launch_hold={};
}
bool launching(const NoBailSkater& owner) noexcept {
    if (!available()) return false;
    Lease seen{owner,state_block(owner)};
    {
        logging::Locked lock(mutex);
        seen.slowest=held_slowest_locked(owner,seen.block,GetTickCount64());
    }
    return seen.block && in_air(seen) && rising(seen);
}
bool request(const NoBailSkater& owner,std::uint64_t ticket,std::int32_t id) noexcept {
    if (!ticket || !available() || !ordinary_flip(id)) return false;
    if (interlock.blocks_flip(owner)) return false;
    auto l=snapshot();
    if (ticket!=l.serial || !valid(l) || owner!=l.owner || !in_air(l) || !rising(l)) return false;
    logging::Locked lock(mutex);
    if (lease.serial!=l.serial || lease.requested) return false;
    lease.requested=id;
    (void)delivery_state.request(lease.serial,id,GetTickCount64());
    return true;
}
bool start(std::uintptr_t base, Interlock required) noexcept {
    if (hooks_ready.load()) return base==image && required==interlock;
    if (!required.before_transition || !required.blocks_flip) return false;
    if (!supported_build::running_image_matches(base)) return false;
    for (const auto& fp:contract::functions) {
        std::array<unsigned char,32> bytes{};
        if (!read(base+fp.rva,bytes) || bytes!=fp.bytes) return false;
    }
    image=base;
    interlock=required;
    std::array<void*,3> targets{};
    const std::array<void*,3> replacements{reinterpret_cast<void*>(&candidate),reinterpret_cast<void*>(&evaluate),reinterpret_cast<void*>(&commit)};
    std::array<void*,3> originals{};
    auto rollback=[&] { for (auto target:targets) if (target) { hook_disable(target);hook_remove(target); } };
    for (unsigned i=0;i<3;++i) {
        targets[i]=reinterpret_cast<void*>(base+contract::functions[i].rva);
        if (hook_prepare(targets[i],replacements[i],&originals[i])!=HookOk) { rollback();return false; }
    }
    original_candidate=reinterpret_cast<Candidate>(originals[0]);
    original_evaluate=reinterpret_cast<Evaluate>(originals[1]);
    original_commit=reinterpret_cast<Commit>(originals[2]);
    for (auto target:targets) if (hook_queue_enable(target)!=HookOk) { rollback();return false; }
    if (hook_apply_queued()!=HookOk) {
        rollback();
        return false;
    }
    hooks_ready.store(true);return true;
}
}
