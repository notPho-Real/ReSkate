#include "control_program.h"
#include "later_log.h"
#include "rail_entry.h"
#include "ground_transfer.h"
#include "grind_target.h"
#include "landing_rollout.h"
#include "ground_motion.h"
#include "wall_brace.h"
#include "step_up.h"
#include "landing_redirect.h"
#include "landing_lane.h"
#include "missed_step.h"
#include "control_observer.h"
#include "contact_motion_receipt.h"
#include "native_fingerflip.h"
#include "native_flip.h"
#include "native_grab.h"
#include "native_held_flip.h"
#include "native_moves.h"
#include "trick_gestures.h"
#include "skater_physics.h"
#include "native_contacts.h"
#include "Engine/Game/Build/20260929/control_observation.h"
#include "Engine/Game/Build/20260929/crouch_observation.h"
#include "Engine/Game/Skater/jump_continuity.h"
#include "Engine/Game/Skater/push_contact.h"
#include "Engine/Game/Skater/rail_input.h"
#include "Engine/Game/Skater/rail_observation.h"
#include "Engine/Game/Skater/rail_pop.h"
#include "Engine/Game/Settings/simulation_time.h"
#include "Engine/Game/Input/control_edges.h"
#include "Engine/Game/Input/event_journal.h"
#include "Engine/Game/Input/press_claims.h"
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdlib>
#if defined(DINGOSDK_DEV_TOOLS)
#include <cstdio>
#endif
#include <memory>
#include <mutex>
#include <thread>

namespace dingosdk::control_program {
namespace {
namespace actor=skater_actions::flip;
namespace grabs=skater_actions::grabs;
namespace held=skater_actions::held_flips;
constexpr unsigned no_controller=~0u;
struct Compiled {
    Definition definition;
    input::ControlEdges edges;
    input::SequenceProgram rules;
    std::shared_ptr<const skater_actions::NativeGestureCatalog> gestures;
};
// During a supported turn the truck bits may publish just after a stick
// throw. Keep the original invalid. Only an opposed Manual pair may use
// this record, after a separate correlated poll of the same held throw.
struct TurnThrow {
    std::uint64_t parent{},step{};
    unsigned contacts{};
    std::uint64_t poll_at{};
};
struct Event {
    input::ControlToken token{};
    std::uint64_t at{},sequence{};
    std::uint32_t owners{};
    skater_control::Frame origin{};
    input::DirectionQualification projection{};
    std::int16_t direction{};
    std::uint64_t balance_episode{}; // Original independently supported episode, never retagged.
    std::uint16_t buttons{}; // Sampled with the edge, even if execution awaits the rail pop.
    std::int32_t retired_pop{-1}; // Independently observed native actor at this physical edge.
    std::uint64_t landing_step{}; // RT only. Never a valid journal origin.
    TurnThrow turn_throw{};
    unsigned landing_contacts{}; // Live truck mask at the contact-only RT edge.
};
// Bits 0 to 3 are the phase, 8 to 17 the direction and 18 to 29 the held buttons.
constexpr std::uint32_t pressed_again_tag=1u<<4;
struct PressRecord {
    Event press{},release{};
    std::uint32_t owner{};
    std::uint64_t deadline{};
    bool released{};
};
constexpr auto press_channels() noexcept {
    std::array<input::ControlToken,18> channels{};
    for(unsigned control=0;control<channels.size();++control)
        channels[control]={control<16?input::ControlSource::buttons:input::ControlSource::triggers,
            static_cast<std::int16_t>(control<16?control:control-16),input::ControlEdge::press};
    return channels;
}
input::PressClaims<PressRecord,18> presses{press_channels(),0,2};
// The RT that was still down when the wheels left, and became the flight's.
std::uint64_t held_trigger{};
// RT went down while riding, and this is the one flight since. The old games look
// for the far ramp at every step while the button is down, however long that is.
bool held_over_edge(const Event& edge,const skater_control::Frame& current) noexcept {
    const auto& origin=edge.origin;
    return origin.valid && !origin.airborne && !origin.rail_family && !edge.balance_episode &&
        origin.state>=100 && origin.state<=103 && origin.owner==current.owner &&
        origin.owner_generation==current.owner_generation && origin.air_departure==current.air_departure &&
        current.valid && current.airborne && !current.rail_family &&
        origin.airborne_episode!=UINT64_MAX && current.airborne_episode==origin.airborne_episode+1 &&
        current.airborne_started_known && edge.at<=current.airborne_started_at;
}
std::mutex mutex;
std::atomic<unsigned> selected{no_controller};
std::shared_ptr<const Compiled> program;
std::string plugin,revoked_plugin;
const char* revocation{};
std::uint64_t reservation{},session{},ticket{},grab_service{},held_service{},contact_subscription{};
NoBailSkater rider{};
std::uint64_t rider_generation{};
class PhysicalHistory : public input::EventJournal<Event> {
public:
    // Journal sequence IDs survive clear/reset. Only a later first throw
    // can start another rail Manual after an untrusted poll or raw conflict.
    std::uint64_t rail_balance_barrier{};
    // The same for a pair which the launch proof carries over an untrusted poll.
    std::uint64_t pop_balance_barrier{};
    // A poll between publications can be overwritten before the physics
    // recorder sees it. Invalidate an outstanding witness on such conflicts.
    TurnThrow* pending_throw() noexcept {
        if(!size_)return nullptr;
        auto* edge=&at(size_-1);
        if(size_>1 && edge->token.source==input::ControlSource::direction &&
           edge->token.edge==input::ControlEdge::release)edge=&at(size_-2);
        return edge->turn_throw.parent?&edge->turn_throw:nullptr;
    }
    void qualify(std::int16_t code,std::int16_t sign,std::uint64_t now) noexcept {
        if(!code || !sign)return;
        for(std::size_t i=size_;i>0;--i) {
            auto& event=at(i-1);
            if(event.token.source!=input::ControlSource::direction || event.token.code!=code)continue;
            (void)input::qualify_direction(event,event.projection,sign,now);return;
        }
    }
};
PhysicalHistory journal;
struct PendingBalance {
    input::SequenceProgram::Match<100> match{};
    skater_control::Frame origin{};
    std::uint64_t at{},rail_release_sequence{};
    bool after_pop{};
} pending_balance;
struct PendingRailLaunch {
    input::SequenceProgram::Match<100> match{};
    skater_control::Frame origin{},previous{};
    unsigned control{};
} pending_rail_launch;
std::uint64_t rail_launch_cursor{};
input::EventJournal<PhysicsStep,256> physics_history;
WalkCounts previous_walk_counts{};
input::PhysicalControls previous{};
std::int16_t direction{};
bool baselined{};
Status progress{};
std::atomic<bool> air_motion_pending{};
AirMotionExecution air_motion{};
PreparedMotionParameters prepared_parameters{};
enum class MotionBoundary { velocity,preparation,rollout,ground };
bool rollout_available{},redirect_armed{},redirect_pitch_ready{};
const char* redirect_status="inactive";
landing_redirect::Brake redirect_brake{};
bool lane_armed{};
constexpr std::uint32_t redirect_yaw=0x0300u;
MotionBoundary motion_boundary{};
AirMotionReceipt air_receipt{};
// Queueing Y replaces the public motion receipt. Retain the prior LT
// submission solely for the Y sequence that used it, under the same mutex.
struct LipLT { AirMotionReceipt submitted{}; std::uint64_t y{}; };
LipLT lip_lt{};
std::atomic<std::uintptr_t> pitch_rig{};
bool spin_used{};int spin_side{};std::uint64_t spin_since{}; // The held left stick of a guided flight.
AirMotionReceipt ride_start{}; // The submitted ride that still steers, also while its successor is queued.
std::atomic_bool pitch_guided{}; // Set before pitch_rig, read only beside it.
AirMotionRequest pitch_request{};
std::uint64_t pitch_step{};
skater_control::Frame pitch_prepared{};
bool pitch_pending{};
// What the next step of a guided flight needs when another writer owns the
// program. Lock order: the program first, then this. Only the physics callback
// takes it while it writes, so it is never waited for.
struct PitchCarry {
    std::mutex mutex;
    std::uintptr_t rig{},context{};
    std::uint64_t sequence{},since{},step{},checked{},coasted{};
    landing_pitch::Face face{};
    skater_control::Frame start{},prepared{};
    bool pending{},used{},spun{},grab{};
    float spin{};
} pitch_carry;
void drop_pitch_carry() noexcept {std::lock_guard lock(pitch_carry.mutex);pitch_carry.sequence=0;pitch_carry.used=false;}
std::uint64_t last_air_motion_sequence{};
unsigned guided_tries{}; // Starts queued from the last sequence.
// The session is revoked on owner changes. A later press on the same
// launch may still select a grind, but must not steer the trajectory twice.
std::uint64_t rail_motion_episode{};
// The press whose way to a rail was refused before anything was written, and its tries.
std::uint64_t late_refused{};
unsigned late_tries{};
std::atomic<bool> resistance_active{};
ResistanceExecution resistance_lease{};
skater_control::ResistanceBudget resistance_budget;
skater_control::Frame resistance_previous{};
std::uint64_t resistance_material{};
void reset_resistance() noexcept {
    resistance_active.store(false,std::memory_order_release);
    resistance_lease={};resistance_budget.reset();resistance_previous={};resistance_material=0;
}
Capture captured{};
GroundTransfer transfer_trial{};
skater_control::Frame captured_binding{};
// Same original capture as the output packet; never repoll older native history in mask().
bool captured_push_contact{},captured_switch_contact{};
unsigned captured_return_contacts{};
// A rail can alternate between one truck and both while a button stays
// down. Keep the physical edge separate from action and claim authority.
// All polls must agree, even those overwritten before the next publication.
#if defined(DINGOSDK_DEV_TOOLS)
PhysicsStep::RailInputProbe rail_sample{};
// First uncorrelated poll to interrupt a delivered push. Keep one copy
// until its matching publication. Rail and Manual evidence has priority.
struct PushGapProbe {
    PhysicsStep::RailInputProbe first{};
    std::uint64_t owner_generation{};
    void publish(PhysicsStep& row) noexcept {
        if(!first.at || row.frame.physics_step==first.step)return;
        if(!row.rail_input_probe.at && row.frame.owner_generation==owner_generation &&
           row.frame.physics_step>first.step && row.frame.physics_step-first.step==1 &&
           row.frame.sampled_at>=first.at && row.frame.sampled_at-first.at<=150)
            row.rail_input_probe=first;
        *this={};
    }
} push_gap_probe{};
#endif
struct RailButtonObservation {
    std::uint64_t sequence{},step{};
    unsigned control{},expected_contacts{};
    // A follow rule without a launch can retire this event before the next
    // controller poll. It cannot launch anything or grant a new claim.
    bool retired_follow{};
    std::uint64_t neutral_step{},neutral_at{};
    bool same_step_press{},departing{},unload_edge{};

    // A 403 can remain attached after the wheels unload. This exception
    // observes only pure X on an owned selector. It grants no rail action.
    static bool unloaded_x(const skater_control::Frame& f) noexcept {
        return f.valid && f.rail_family && !f.airborne && f.state==403 && f.mode==1 &&
            !f.contacts && (f.stance_and_push==0 || f.stance_and_push==game::build::v20260929::launches::stance_switch_mask) && f.owner.valid() && f.owner_generation &&
            f.selection_generation && f.selection_object && f.flip_known && f.flip_id==-1;
    }
    static bool on_rail(const skater_control::Frame& f) noexcept {
        return f.valid && f.rail_family && !f.airborne && f.state>=400 && f.state<500 &&
            f.contacts && f.selection_generation && f.selection_object && f.flip_known;
    }
    void reset() noexcept {
        *this={};
#if defined(DINGOSDK_DEV_TOOLS)
        rail_sample={};push_gap_probe={};
#endif
    }
    void reject([[maybe_unused]] const char* reason) noexcept {
#if defined(DINGOSDK_DEV_TOOLS)
        if(rail_sample.at && !rail_sample.reason)rail_sample.reason=reason;
#endif
        *this={};
    }
    bool unclaimed() noexcept {
        const auto& key=presses.get(control);
        const auto events=journal.events();
        if(events.empty() || events.back().sequence!=sequence || key.press.sequence!=sequence)
            reject("edge_changed");
        else if(events.back().owners!=(retired_follow?2u:0u) || key.owner || key.released)
            reject("claimed_or_released");
        else if(!actor::permits_gesture(session,rider))reject("actor_interlock");
        else return true;
        return false;
    }
    void poll(const control_observer::ControlFrames& seen,bool from_neutral,bool clean_x) noexcept {
        const auto buttons=captured.pad.buttons;
        const auto& f=seen.binding;
#if defined(DINGOSDK_DEV_TOOLS)
        // Keep the first failure even if a later controller poll replaces
        // captured before dispatch. A new physical edge starts a new record.
        if(program->definition.rail_entry && ((f.rail_family && buttons) || sequence) &&
           (!rail_sample.reason || from_neutral)) {
            rail_sample={nullptr,captured.at,f.physics_step,0,0,buttons,captured.controls.triggers,
                seen.correlation.mismatches,seen.live.words[1]&0xc000u,from_neutral};
            const auto bit=sequence && !from_neutral ? control : static_cast<unsigned>(std::countr_zero(buttons));
            if(bit<16) {
                const auto& edge=presses.get(bit).press;
                if((sequence && sequence==edge.sequence) || edge.at==captured.at) {
                    rail_sample.press_at=edge.at;
                    rail_sample.sequence=edge.sequence;
                }
            }
        }
#endif
        if(!program->definition.rail_entry || !buttons) {
            reject("released");
            if(!buttons && captured.known && captured.controls.available && !captured.controls.triggers &&
               on_rail(f) && f.state==403 && seen.action==f && captured.at>=f.sampled_at) {
                neutral_step=f.physics_step;
                neutral_at=captured.at;
            }
            return;
        }
        if((buttons&(buttons-1)) || !(buttons&program->definition.capture_buttons) ||
           !captured.controls.available || captured.controls.buttons!=buttons ||
           captured.controls.triggers)return reject("conflict");
        if(!on_rail(f) && !(buttons==0x4000u && clean_x && unloaded_x(f)))return reject("rail_binding");
        if(captured.at<f.sampled_at || captured.at-f.sampled_at>150)return reject("poll_clock");
        if(from_neutral) {
            const bool proven=neutral_step==f.physics_step && neutral_at<captured.at && seen.action==f;
            *this={};
            same_step_press=proven;
            control=static_cast<unsigned>(std::countr_zero(buttons));
            const auto& key=presses.get(control).press;
            if(key.at!=captured.at || key.buttons!=buttons || key.balance_episode)return reject("edge_origin");
            sequence=key.sequence;
        }
        if(!sequence)return reject("no_edge");
        if(!unclaimed())return;
        if((1u<<control)!=buttons || (step && step!=f.physics_step))return reject("poll_changed");
        step=f.physics_step;
        // The first packet must also be the one the next publication confirms.
        if(unload_edge)return reject("unload_poll_changed");
        if(seen.action.valid) {
            if(seen.action!=f || expected_contacts || departing)reject("poll_reversed");
            return;
        }
        // A subsequent poll can already see the native rail departure.
        // Only the state may have changed. Never start an edge this way.
        if(retired_follow && same_step_press && !expected_contacts && seen.live.valid &&
           seen.live.state==701 && seen.correlation.observed==f &&
           seen.correlation.mismatches==skater_control::Correlation::state_changed) {
            departing=true;
            return;
        }
        const auto trucks=seen.live.words[1]&0xc000u;
        // X-down itself may coincide with a 403 truck unload. This is
        // a read-only switch observation, never a corrected action frame.
        if(!trucks && from_neutral && control==14 && f.state==403 && f.contacts &&
           f.mode==1 && f.flip_id==-1 && !captured.controls.direction &&
           seen.live.valid && seen.correlation.observed==f &&
           seen.correlation.mismatches==skater_control::Correlation::contacts_changed) {
            unload_edge=true;
            return;
        }
        if(departing || !trucks || trucks==f.contacts || (expected_contacts && expected_contacts!=trucks) ||
           !seen.live.valid || seen.correlation.observed!=f ||
           seen.correlation.mismatches!=skater_control::Correlation::contacts_changed)return reject("correlation");
        expected_contacts=trucks;
    }
    void confirm(PhysicsStep& row) noexcept {
        const auto history=physics_history.events();
        if(!sequence || !step || history.empty() || !row.input.known)return reject("no_poll");
        if(!unclaimed())return;
        const auto& prior=history.back().frame;
        const auto& next=row.frame;
        const auto at=presses.get(control).press.at;
        if(prior!=captured_binding || prior.physics_step!=step || next.physics_step!=step+1)
            return reject("publication_step");
        if(unload_edge) {
            const auto& neutral=history.back().input;
            if(!unloaded_x(next) || next.contact_generation<=prior.contact_generation ||
               next.contact_generation-prior.contact_generation!=1 ||
               prior.flip_wait_generation!=next.flip_wait_generation || row.input.at!=at ||
               row.input.origin.valid || !neutral.known || !neutral.origin.valid ||
               !neutral.controls.available || neutral.controls.direction || neutral.controls.triggers ||
               neutral.pad.buttons || neutral.controls.buttons || neutral.at>=at || at-neutral.at>150)
                return reject("unload_context");
        }
        // Never extend a pressure witness across the zero-contact boundary
        // or infer a departure from an unloaded press.
        const bool unloaded=!prior.contacts && control==14 && unloaded_x(prior) && unloaded_x(next) &&
            prior.contact_generation==next.contact_generation &&
            prior.flip_wait_generation==next.flip_wait_generation;
        if(!prior.contacts && !unloaded)return reject("unloaded_selector");
        // Preserve the prior 403 edge once. A 701 is never an attachment
        // or a new playable input. A consumer must independently confirm
        // rail support again before using this evidence.
        const bool departure=next.valid && next.state==701 && !next.rail_family && !next.airborne &&
            retired_follow && same_step_press && !expected_contacts && prior.state==403 && prior.mode==1 &&
            presses.get(control).press.origin==prior && at>=prior.sampled_at &&
            next.contacts==prior.contacts && next.flip_known && prior.flip_id==-1 &&
            next.contact_generation>prior.contact_generation && next.contact_generation-prior.contact_generation==1 &&
            next.action_generation>prior.action_generation && next.action_generation-prior.action_generation==1 &&
            next.flip_wait_generation>prior.flip_wait_generation && next.flip_wait_generation-prior.flip_wait_generation==1;
        if((!departure && (departing || (!unloaded && !unload_edge && !on_rail(next)) || next.state!=prior.state ||
                           next.action_generation!=prior.action_generation)) ||
           next.owner!=prior.owner || next.owner_generation!=prior.owner_generation ||
           next.mode!=prior.mode || next.stance_and_push!=prior.stance_and_push ||
           next.mode_generation!=prior.mode_generation ||
           next.selection_generation!=prior.selection_generation || next.selection_object!=prior.selection_object ||
           next.flip_id!=prior.flip_id || next.airborne_episode!=prior.airborne_episode ||
           next.air_departure!=prior.air_departure)return reject("publication_context");
        if(next.sampled_at<row.input.at || next.sampled_at-prior.sampled_at>150 ||
           row.input.at<at || next.sampled_at-at>150)return reject("publication_clock");
        if(expected_contacts && (next.contacts!=expected_contacts ||
           next.contact_generation!=prior.contact_generation+1))return reject("publication_contacts");
        row.rail_input_at=at;
        if(expected_contacts || departure || unload_edge)row.rail_input_context=prior;
        if(departure || unload_edge) {
#if defined(DINGOSDK_DEV_TOOLS)
            rail_sample.reason=unload_edge?"unload_confirmed":"rail_departure";
#endif
            *this={};
            return;
        }
        step=0;
        same_step_press=false;
        expected_contacts=0;
    }
    void publish(PhysicsStep& row) noexcept {
        confirm(row);
#if defined(DINGOSDK_DEV_TOOLS)
        if(rail_sample.at) {
            if(!rail_sample.reason)rail_sample.reason=row.rail_input_context.valid?"contact_confirmed":"correlated";
            row.rail_input_probe=rail_sample;
        }
        rail_sample={};push_gap_probe.publish(row);
#endif
    }
} rail_button;

// A snapshot cannot distinguish X-up-X from an uninterrupted hold. Preserve
// only original X edges between adjacent, stable rail publications. Claims
// still belong to the physical journal. A bad poll poisons this interval.
struct RailXWindow {
    static constexpr unsigned x=0x4000u;
    std::uint64_t first{},last_at{},step{};
    unsigned count{},retired{};
    bool rejected{},prior_retired{};
    void poll(const control_observer::ControlFrames& seen,unsigned before) noexcept {
        if(rejected || !program->definition.rail_entry)return;
        const auto& f=seen.binding;
        const auto buttons=captured.pad.buttons;
        const auto& raw=captured.controls;
        if((!RailButtonObservation::on_rail(f) && !RailButtonObservation::unloaded_x(f)) ||
           seen.action!=f || !captured.known ||
           !(program->definition.capture_buttons&x) || !raw.available || raw.triggers || raw.direction ||
           raw.buttons!=buttons || (buttons && buttons!=x) || (before && before!=x) ||
           captured.at<f.sampled_at || captured.at-f.sampled_at>150 || (count && f.physics_step!=step) ||
           ((!f.contacts || count || buttons || before) && !actor::permits_gesture(session,rider))) {
            rejected=true;
            return;
        }
        if(before==buttons)return;
        const auto& key=presses.get(14);
        const auto& edge=buttons?key.press:key.release;
        if(count>=4 || !edge.sequence || edge.sequence!=journal.tail_cursor().after ||
           (count && edge.sequence!=first+count) || edge.at!=captured.at || edge.at<=last_at ||
           edge.origin!=f || edge.balance_episode || edge.buttons!=buttons || key.owner ||
           key.released!=(buttons==0) || (!buttons && (!rail_button.sequence ||
           key.press.sequence!=rail_button.sequence || rail_button.control!=14 ||
           rail_button.departing || rail_button.expected_contacts))) {
            rejected=true;
            return;
        }
        if(!count) {
            first=edge.sequence;
            prior_retired=!buttons && rail_button.retired_follow;
        }
        if(!buttons && count && rail_button.retired_follow)retired|=1u<<(count-1);
        step=f.physics_step;
        last_at=edge.at;
        ++count;
    }
    void confirm(PhysicsStep& row) const noexcept {
        if(rejected || count<2 || count>row.rail_x_edges.size() || !row.input.known ||
           !actor::permits_gesture(session,rider))return;
        const auto history=physics_history.events();
        const auto events=journal.events();
        if(history.empty() || events.size()<count)return;
        const auto& prev=history.back();
        const auto& a=prev.frame;
        const auto& b=row.frame;
        if(!prev.input.known || a!=captured_binding || row.input.origin!=a || a.physics_step!=step ||
           b.physics_step!=step+1 || (!RailButtonObservation::on_rail(b) && !RailButtonObservation::unloaded_x(b)) ||
           b.owner!=a.owner ||
           b.owner_generation!=a.owner_generation || b.state!=a.state || b.mode!=a.mode ||
           b.mode_generation!=a.mode_generation || b.action_generation!=a.action_generation ||
           b.contacts!=a.contacts || b.contact_generation!=a.contact_generation ||
           b.selection_object!=a.selection_object || b.selection_generation!=a.selection_generation ||
           b.stance_and_push!=a.stance_and_push || b.flip_id!=a.flip_id ||
           b.flip_wait_generation!=a.flip_wait_generation || b.airborne_episode!=a.airborne_episode ||
           b.air_departure!=a.air_departure || b.sampled_at<a.sampled_at || b.sampled_at-a.sampled_at>150 ||
           last_at>row.input.at || row.input.at>b.sampled_at || presses.get(14).owner)return;
        const auto initial=prev.input.pad.buttons;
        if(initial) {
            if(initial!=x || !prev.rail_input_at || events.size()<=count || prev.rail_input_context.valid)return;
            // A later consumer can still claim the previous completed press.
            const auto& prior=events[events.size()-count-1];
            if(prior.sequence+1!=first || prior.at!=prev.rail_input_at || prior.buttons!=x ||
               prior.token.source!=input::ControlSource::buttons || prior.token.code!=14 ||
               prior.token.edge!=input::ControlEdge::press || prior.owners!=(prior_retired?2u:0u))return;
        }
        unsigned mask=initial;
        auto flags=retired;
        if(row.input.pad.buttons) {
            if(row.rail_input_at!=last_at || rail_button.sequence!=first+count-1)return;
            if(rail_button.retired_follow)flags|=1u<<(count-1);
        }
        std::array<std::uint64_t,4> times{};
        for(unsigned i=0;i<count;++i) {
            const auto& e=events[events.size()-count+i];
            mask^=x;
            if(e.sequence!=first+i || e.token.source!=input::ControlSource::buttons || e.token.code!=14 ||
               e.token.edge!=(mask?input::ControlEdge::press:input::ControlEdge::release) ||
               e.origin!=a || e.buttons!=mask || e.direction || e.balance_episode ||
               e.owners!=((flags&(1u<<i))?2u:0u) || e.at<a.sampled_at ||
               e.at<=(i?times[i-1]:prev.input.at))return;
            times[i]=e.at;
        }
        if(mask==row.input.pad.buttons && times[count-1]==last_at)row.rail_x_edges=times;
    }
} rail_x_window;

// Keep physical provenance independent of projection. In particular, a held
// mount, jump or shoulder must never gain a second meaning across a transition.
constexpr auto offboard=game::build::v20260929::control_observation::offboard_state;
struct WalkInput {
    static constexpr unsigned a=0x1000,y=0x8000,shoulders=0x300;
    std::uint32_t state{};
    unsigned held{};
    std::uint64_t settle_until{},pulse_until{},contact_at{},contact_step{};
    bool dismounting() const noexcept {return settle_until || pulse_until;}
    void check(const skater_control::Frame& frame) noexcept {
        if(!frame.valid || frame.state!=state || frame.airborne || (dismounting() && frame.mode!=1)) *this={};
    }
    // During putdown the live wheel bits can lead the original physics
    // callback. Retain only the neutral wait, never emit from a mismatch.
    bool contact_gap(const control_observer::ControlFrames& observed,std::uint64_t now) const noexcept {
        return settle_until && now<settle_until && !observed.action.valid &&
            observed.correlation.mismatches==skater_control::Correlation::contacts_changed &&
            observed.binding.state==100 && observed.binding.mode==1 &&
            (observed.live.words[1]&0xc000u)==0xc000u;
    }
    void observe(const control_observer::ControlFrames& observed,unsigned buttons,unsigned previous_buttons,std::uint64_t now) noexcept {
        if(contact_gap(observed,now) && !(buttons&0xf000u))return;
        const auto& frame=observed.action;
        check(frame);
        if(!frame.valid || frame.airborne)return;
        const bool riding=frame.state==100 || frame.state==103 ||
            (frame.rail_family && frame.state>=400 && frame.state<500);
        if(!riding && frame.state!=offboard)return;
        state=frame.state;
        const bool chord=held==shoulders;
        held=(held | (buttons & ~previous_buttons)) & buttons & (riding?shoulders:a|y);
        // Mount takes precedence over the jump used to reach it. Releasing
        // Y while A is still held cannot synthesize another native A edge.
        if(held&y)held&=~a;
        // Skate ignores the Y edge during a Manual, even if the button
        // stays held through putdown. Buffer one short chord for both trucks.
        if(dismounting()) {
            if((buttons & 0xf000u) || (settle_until && now>=settle_until) ||
               (pulse_until && (now>=pulse_until || frame.contacts!=0xc000u))) {
                *this={};return;
            }
            // The first two-truck frame can still be in the Manual exit.
            // Require a later physics step and send one sustained press.
            if(settle_until) {
                if(frame.contacts!=0xc000u)contact_at=0;
                else if(!contact_at) {contact_at=now;contact_step=frame.physics_step;}
                else if(frame.physics_step>contact_step && now-contact_at>=50) {
                    settle_until=0;pulse_until=now+200;
                }
            }
        } else if(!chord && held==shoulders && state==100 && frame.mode==1 &&
                  (frame.contacts==0x4000u || frame.contacts==0x8000u)) {
            settle_until=now+450;
        }
    }
    unsigned output() const noexcept {
        if(state==offboard)return held&(a|y);
        if(dismounting())return pulse_until?y:0;
        return held==shoulders?y:0;
    }
} walk;
struct AirStickHold {
    std::uint64_t sequence{},prepared_at{},flight{};
    skater_control::Frame origin{};
    bool active{},prepared{},pending_mode{};
};
void check_pending_sticks(const skater_control::Frame&,std::uint64_t,bool original_dispatch=false) noexcept;
void check_pending_observation(const control_observer::ControlFrames&,std::uint64_t) noexcept;
void check_pending_rail_launch(const skater_control::Frame&,std::uint64_t,bool original_dispatch=false) noexcept;
std::array<AirStickHold,8> air_sticks;
#if defined(DINGOSDK_DEV_TOOLS)
unsigned rejected_input_edges{},rt_edge_reports{};
std::uint64_t rt_report_session{};
void report_rejected_edge(unsigned control,std::uint64_t sequence,std::uint64_t at,
        const control_observer::ControlFrames& observed,const char* rt_result,bool turn_axis=false) noexcept {
    if(observed.action.valid)return;
    const bool rt=control==17 && program->definition.observe_motion && (program->definition.capture_triggers&2u);
    if(rt) {
        if(rt_report_session!=session){rt_report_session=session;rt_edge_reports=0;}
        if(rt_edge_reports>=4)return;
        ++rt_edge_reports;
    } else if(rejected_input_edges>=4)return;
    const bool shoulder=(control==8 || control==9) &&
        std::any_of(program->definition.air_sticks.begin(),program->definition.air_sticks.end(),
            [&](const auto& value){return value.control==control;});
    // The existing plugin compiler maps context="rail" to required_tags=4.
    // Either original rail evidence or the same locked live rail sample can
    // identify a publication gap; neither grants action admission.
    const bool rail_pop=control==12 &&
        ((observed.correlation.observed.valid && observed.correlation.observed.rail_family) ||
         (observed.live.valid && skater_control::rail_pop_physics_state(observed.live.state))) &&
        std::any_of(program->definition.rules.begin(),program->definition.rules.end(),[](const auto& rule) {
            const auto& pattern=rule.pattern;
            return (rule.action==Action::ollie || rule.action==Action::nollie) &&
                pattern.required_tags==4 && pattern.count==1 && !rule.after_release &&
                pattern.steps[0].source==input::ControlSource::buttons && pattern.steps[0].code==12 &&
                pattern.steps[0].edge==input::ControlEdge::press;
        });
    if(!rt && !shoulder && !rail_pop && !turn_axis)return;
    if(!rt)++rejected_input_edges;
    const auto& origin=observed.correlation.observed;
    const auto& live=observed.live;
    // No raw owners or selection objects: generations and predicate operands
    // distinguish a forward state gap from future/zero/other mismatches.
    char message[1600]{};
    const auto length=std::snprintf(message,sizeof(message),
        "%s: control=%u sequence=%llu at=%llu checked_at=%llu mismatches=%u "
        "binding_valid=%u original_valid=%u original_at=%llu original_step=%llu future=%u age_ms=%llu "
        "owner_generation=%llu contact_generation=%llu action_generation=%llu mode_generation=%llu selection_generation=%llu "
        "state=%u mode=%u contacts=%u stance=%u flip_known=%u flip=%d airborne=%u episode=%llu departure=%llu "
        "start_known=%u start_at=%llu rail=%u live_valid=%u live_state=%u live_mode=%u live_contacts=%u live_stance=%u.",
        rt?rt_result:turn_axis?"ARCADE TURN AXIS":shoulder?"ARCADE SHOULDER EDGE":"ARCADE RAIL POP EDGE",
        control,static_cast<unsigned long long>(sequence),static_cast<unsigned long long>(at),
        static_cast<unsigned long long>(observed.checked_at),observed.correlation.mismatches,
        unsigned(observed.binding.valid),unsigned(origin.valid),static_cast<unsigned long long>(origin.sampled_at),
        static_cast<unsigned long long>(origin.physics_step),unsigned(origin.sampled_at>at),
        static_cast<unsigned long long>(at>=origin.sampled_at?at-origin.sampled_at:0),
        static_cast<unsigned long long>(origin.owner_generation),static_cast<unsigned long long>(origin.contact_generation),
        static_cast<unsigned long long>(origin.action_generation),static_cast<unsigned long long>(origin.mode_generation),
        static_cast<unsigned long long>(origin.selection_generation),unsigned(origin.state),unsigned(origin.mode),
        unsigned(origin.contacts),unsigned(origin.stance_and_push),unsigned(origin.flip_known),int(origin.flip_id),
        unsigned(origin.airborne),static_cast<unsigned long long>(origin.airborne_episode),
        static_cast<unsigned long long>(origin.air_departure),unsigned(origin.airborne_started_known),
        static_cast<unsigned long long>(origin.airborne_started_at),unsigned(origin.rail_family),unsigned(live.valid),
        unsigned(live.state),unsigned(live.crouch_mode),unsigned(live.words[1]&0xc000u),unsigned(live.words[0]&0x60u));
    if(length>0 && static_cast<std::size_t>(length)<sizeof(message))
        control_observer::report_shoulder_edge({message,static_cast<std::size_t>(length)});
}
#endif
#if defined(DINGOSDK_DEV_TOOLS)
// Whether a packet really is delivered after a newer physics step than the one
// it was read with. Every such packet that carries a Manual is written down, up
// to a limit, with the number of packets that were level in between.
struct PacketOrder {
    unsigned level{},behind{};
} packet_order;
void report_late_packet(const skater_control::Frame& carried,std::uint64_t read_at) noexcept {
    const auto rows=physics_history.events();
    if(rows.empty() || !carried.valid)return;
    const auto& last=rows.back().frame;
    if(last.owner_generation!=carried.owner_generation || last.physics_step<=carried.physics_step) {
        ++packet_order.level;
        return;
    }
    if(++packet_order.behind>200)return;
    char message[320]{};
    const auto length=std::snprintf(message,sizeof(message),
        "ARCADE LATE PACKET: count=%u level_before=%u steps=%llu read_at=%llu carried_at=%llu published_at=%llu "
        "state=%u to %u contacts=%u to %u airborne=%u to %u.",packet_order.behind,packet_order.level,
        static_cast<unsigned long long>(last.physics_step-carried.physics_step),static_cast<unsigned long long>(read_at),
        static_cast<unsigned long long>(carried.sampled_at),static_cast<unsigned long long>(last.sampled_at),
        unsigned(carried.state),unsigned(last.state),unsigned(carried.contacts),unsigned(last.contacts),
        unsigned(carried.airborne),unsigned(last.airborne));
    packet_order.level=0;
    if(length>0 && static_cast<std::size_t>(length)<sizeof(message))
        control_observer::report_shoulder_edge({message,static_cast<std::size_t>(length)});
}
#endif
std::optional<skater_control::BalanceExecution> balance;
std::uint64_t balance_until{},balance_bail_serial{},support_turn_until{},support_turn_sequence{};
unsigned support_turn_control{18};
SupportTurnRequest reserved_turn{};
SupportTurnRequest conflicted_turn{}; // Reason only. Cannot reserve, claim or execute.
// An opposed pair has exactly two original events. Its only ownership while
// waiting is the consumed footprint. No pressure or move reservation follows.
struct TurnWait {
    unsigned control{};
    std::uint64_t parent{},first{},terminal{},at{};
    int direction{};
    std::uint16_t priority{};
    bool reserved{};
    skater_control::Frame origin{};
} turn_wait;
std::array<std::uint64_t,18> declined_turn{};
TurnJournal turn_journal;
void record_turn(const TurnWait& link,const char* reason,std::uint64_t now) noexcept {
    const auto& f=link.origin;
    progress.successor={progress.successor.revision+1,link.parent,link.first,
        link.terminal,link.at,f.physics_step,f.owner_generation,f.airborne_episode,
        now,session,link.direction,reason};
    if(turn_journal.count==turn_journal.rows.size()) {
        std::move(turn_journal.rows.begin()+1,turn_journal.rows.end(),turn_journal.rows.begin());
        --turn_journal.count;++turn_journal.lost;
    }
    turn_journal.rows[turn_journal.count++]=progress.successor;
}
void note_turn(const char* reason,std::uint64_t now,bool retire=true) noexcept {
    record_turn(turn_wait,reason,now);
    if(retire)turn_wait={};
}
TurnThrow turn_throw(const control_observer::ControlFrames& seen,std::uint64_t now) noexcept {
    const auto& f=seen.correlation.observed;
    const auto mask=seen.live.words[1]&0xc000u;
    if(seen.action.valid || seen.correlation.mismatches!=skater_control::Correlation::contacts_changed ||
       !balance || !balance->support_turn_active() || support_turn_control!=17 || !support_turn_sequence ||
       !program->definition.observe_motion || !actor::permits_gesture(session,rider) ||
       !f.valid || f!=seen.binding || !seen.live.valid || f.state!=101 || seen.live.state!=101 ||
       f.mode!=1 || seen.live.crouch_mode!=1 || f.airborne || f.rail_family || !(f.contacts&mask) ||
       !f.flip_known || f.flip_id!=-1 || !f.selection_object || !f.selection_generation ||
       f.sampled_at>now || now-f.sampled_at>100)return {};
    return {support_turn_sequence,f.physics_step,mask,now};
}

// A poll can catch the wheels changing before their step is published, both
// as the board lands and during the turn. A throw first seen there has no
// origin, so the opposed pair was lost with it. Leave the throw unread and let
// the next matched poll of the same held stick record it, with its own origin
// and time. Nothing is admitted here, and no other input is delayed.
struct UnreadThrow {
    std::uint64_t since{};
    int direction{};
} unread_throw;
bool followed_pop() noexcept;
bool wait_for_origin(const control_observer::ControlFrames& seen,int prior,int next,
        unsigned buttons,unsigned triggers,std::uint64_t now) noexcept {
    using C=skater_control::Correlation;
    constexpr std::uint64_t limit_ms=100;
    constexpr auto moving=C::state_changed|C::mode_changed|C::contacts_changed|C::stance_changed;
    const auto& f=seen.correlation.observed;
    const auto changed=seen.correlation.mismatches;
    const bool turning=balance && (balance->support_turn_active()?
        support_turn_control==17 && !balance->busy():
        reserved_turn.sequence && reserved_turn.control==17 && now<reserved_turn.valid_until);
    // The first throw of a Manual can fall beside the takeoff of our own jump.
    // A program that lets presses wait judges it later, from the edge itself.
    const bool popped=balance && !program->definition.press_wait && followed_pop() && (f.airborne || seen.live.state==200 || seen.live.state==201);
    if(!next || next==prior || buttons || (triggers&~2u) || (!turning && !popped) || seen.action.valid ||
       !changed || (changed&~moving) || !f.valid || f!=seen.binding || !seen.live.valid || f.rail_family ||
       (seen.live.state!=0 && seen.live.state!=100 && seen.live.state!=101 && seen.live.state!=201 && (!popped || seen.live.state!=200)) ||
       !actor::permits_gesture(session,rider)) {
        unread_throw={};return false;
    }
    // The first throw of a turn already has its own held proof.
    if(balance->support_turn_active() && !prior && turn_throw(seen,now).parent) {
        const Event* last{};
        for(const auto& event:journal.events())
            if(event.sequence>support_turn_sequence && event.token.source==input::ControlSource::direction &&
               event.token.edge==input::ControlEdge::press)last=&event;
        if(!last || last->owners) {unread_throw={};return false;}
    }
    if(unread_throw.direction!=next)unread_throw={now,next};
    if(now<unread_throw.since || now-unread_throw.since>limit_ms) {
        // Spent. Record the edge as it is, once, instead of waiting again.
        unread_throw={};return false;
    }
    return true;
}

// The same gap swallowed a flip or grab. A poll beside a takeoff step often
// reads the next phase before its step is published, and a press first seen
// there had no origin, so no rule could match it. Leave the button unread and
// let the next matched poll of the same hold record it. Nothing is admitted
// here. Rail pops keep their own proofs. A program that lets presses wait
// records the edge at once and judges it later instead.
struct UnreadPress {
    std::uint64_t since{};
    std::uint16_t buttons{};
} unread_press;
bool held_action(Action action) noexcept;
// Zero turns a kind of waiting off. That kind is then handled as if the
// program had not asked for waiting presses at all.
bool jumps_wait() noexcept {return program->definition.press_wait && program->definition.press_wait->jump_ms;}
bool tricks_wait() noexcept {return program->definition.press_wait && program->definition.press_wait->air_ms;}
std::uint16_t wait_for_press(const control_observer::ControlFrames& seen,unsigned prior,unsigned buttons,
        std::uint64_t now) noexcept {
    const bool jumps=!jumps_wait(),tricks=!tricks_wait();
    if(!jumps && !tricks)return 0;
    using C=skater_control::Correlation;
    constexpr std::uint64_t limit_ms=100;
    auto moving=C::state_changed|C::mode_changed|C::contacts_changed;
    const auto known=[](unsigned state) {
        return state==100 || state==101 || state==103 || state==200 || state==201;
    };
    const auto& f=seen.correlation.observed;
    const auto changed=seen.correlation.mismatches;
    // A push starts or ends in the same way under a rider on the ground.
    if(!f.airborne && ((seen.live.words[0]&0x60u)^f.stance_and_push)==0x40u)moving|=C::stance_changed;
    unsigned waiting{};
    if(!seen.action.valid && changed && !(changed&~moving) && f.valid && f==seen.binding && !f.rail_family &&
       seen.live.valid && known(f.state) && (!seen.live.state || known(seen.live.state)) &&
       actor::permits_gesture(session,rider)) {
        for(const auto& rule:program->definition.rules) {
            const auto& step=rule.pattern.steps[0];
            if((((rule.action==Action::grab || flip_identity(rule.action)) && tricks) ||
                (held_action(rule.action) && jumps)) && rule.pattern.count==1 &&
               step.source==input::ControlSource::buttons && step.edge==input::ControlEdge::press &&
               step.code>=0 && step.code<16)waiting|=1u<<step.code;
        }
        waiting&=buttons&~prior;
        // A free flight's mode change already has its own proof for a grab.
        if(f.state==201 && f.mode==1 && f.flip_id==-1)waiting&=~(1u<<13);
    }
    if(!waiting) {unread_press={};return 0;}
    if(!unread_press.buttons)unread_press={now,static_cast<std::uint16_t>(waiting)};
    // Spent. Record the edge as it is, once, instead of waiting again.
    if(now<unread_press.since || now-unread_press.since>limit_ms) {unread_press={};return 0;}
    unread_press.buttons=static_cast<std::uint16_t>(waiting);
    return unread_press.buttons;
}

// Physics can consume a returning-truck poll before mask() runs. Once
// consumed, this packet cannot rewind preparation or emit stick authority.
// Require the original binding and every intervening publication in the
// journal. A fresh, correlated later poll still has to prove the hold.
bool superseded_throw_poll() noexcept {
    if(!balance || !balance->support_turn_active() || balance->busy() ||
       captured.origin.valid || !captured.known || captured.pad.buttons ||
       captured.controls.triggers || !captured.controls.direction)return false;
    const auto* gap=journal.pending_throw();
    if(!gap || gap->parent!=support_turn_sequence || gap->poll_at!=captured.at ||
       gap->step!=captured_binding.physics_step)return false;
    const auto rows=physics_history.events();
    if(rows.empty() || rows.back().frame.physics_step<=gap->step)return false;
    const auto count=rows.back().frame.physics_step-gap->step;
    if(count>=rows.size())return false;
    const auto start=rows.size()-1-static_cast<std::size_t>(count);
    if(rows[start].frame!=captured_binding)return false;
    auto prior_publication_at=captured.at;
    for(std::size_t i=start+1;i<rows.size();++i) {
        const auto& f=rows[i].frame;
        const auto& pad=rows[i].input;
        if(!pad.known || pad.at!=captured.at || pad.origin.valid || pad.pad.buttons ||
           pad.controls.triggers || pad.controls.direction!=captured.controls.direction ||
           !f.valid || f.owner!=captured_binding.owner || f.owner_generation!=captured_binding.owner_generation ||
           f.physics_step!=rows[i-1].frame.physics_step+1 || f.sampled_at<prior_publication_at ||
           f.sampled_at-captured.at>100 || f.state!=101 || f.mode!=1 || f.contacts!=gap->contacts ||
           f.airborne || f.rail_family || !f.flip_known || f.flip_id!=-1 ||
           f.stance_and_push!=captured_binding.stance_and_push ||
           f.selection_generation!=captured_binding.selection_generation ||
           f.selection_object!=captured_binding.selection_object ||
           f.action_generation!=captured_binding.action_generation ||
           f.mode_generation!=captured_binding.mode_generation ||
           f.airborne_episode!=captured_binding.airborne_episode ||
           f.air_departure!=captured_binding.air_departure)return false;
        prior_publication_at=f.sampled_at;
    }
    return true;
}

bool confirmed_throw(const Event& first,const Event& last,const skater_control::Frame& current) noexcept {
    const auto& gap=first.turn_throw;
    if(!gap.parent || gap.parent!=support_turn_sequence || !balance || !balance->support_turn_active() ||
       first.sequence<=gap.parent || first.at>=last.at || last.origin!=current ||
       last.token.source!=input::ControlSource::direction || last.token.edge!=input::ControlEdge::press ||
       last.buttons || captured.controls.triggers || current.state!=101)return false;
    // No competing edge or second throw between the prefix and terminal.
    auto release=last.at;
    for(const auto& edge:journal.events()) {
        if(edge.sequence<=first.sequence || edge.sequence>=last.sequence)continue;
        if(edge.token.source!=first.token.source || edge.token.code!=first.token.code ||
           edge.token.edge!=input::ControlEdge::release)return false;
        release=edge.at;
    }
    const auto rows=physics_history.events();
    if(rows.empty() || rows[rows.size()-1].frame!=current)return false;
    const skater_control::Frame* prev=nullptr;
    bool held=false;
    for(const auto& row:rows) {
        const auto& f=row.frame;
        if(f.physics_step<gap.step)continue;
        if(!f.valid || f.owner!=current.owner || f.owner_generation!=current.owner_generation ||
           f.selection_generation!=current.selection_generation || f.selection_object!=current.selection_object ||
           f.mode_generation!=current.mode_generation || f.action_generation!=current.action_generation ||
           f.flip_wait_generation!=current.flip_wait_generation || f.stance_and_push!=current.stance_and_push ||
           f.airborne_episode!=current.airborne_episode || f.air_departure!=current.air_departure ||
           f.state!=101 || f.airborne || f.rail_family || !f.contacts || !f.flip_known || f.flip_id!=-1)return false;
        if(!prev) {
            if(f.physics_step!=gap.step || f.sampled_at>first.at)return false;
        } else {
            if(!(f.contacts&prev->contacts) || f.physics_step!=prev->physics_step+1 || f.sampled_at<prev->sampled_at ||
               f.sampled_at-prev->sampled_at>150)return false;
            const auto& pad=row.input;
            if(!pad.known || pad.pad.buttons || pad.controls.triggers)return false;
            if(prev->physics_step==gap.step && (f.contacts!=gap.contacts || f.sampled_at<first.at ||
               pad.at!=gap.poll_at || pad.at<first.at || pad.at-first.at>100 || pad.at>=release ||
               pad.origin.valid || pad.controls.direction!=first.direction))return false;
            // Charge the publication gap once, from the original edge.
            // Further contact mismatches cannot renew its 100 ms budget.
            if(pad.at>first.at && pad.at-first.at<=100 && pad.at<release &&
               pad.controls.direction==first.direction &&
               pad.origin.valid && pad.origin==*prev)held=true;
        }
        prev=&f;
    }
    return held;
}

// Bind the race to the original AIR departure. The edge can coincide
// with the first truck change or the immediate return to full support.
// This never creates a valid journal action or permission to turn.
std::uint64_t rt_landing_race(const control_observer::ControlFrames& seen,std::uint64_t at) noexcept {
    const auto& prior=seen.correlation.observed;
    const auto live=seen.live.words[1]&0xc000u;
    const auto single=[](unsigned mask){return mask==0x4000u || mask==0x8000u;};
    if(!((single(prior.contacts) && live==0xc000u) ||
         (prior.contacts==0xc000u && single(live))))return 0;
    if(seen.action.valid || seen.correlation.mismatches!=skater_control::Correlation::contacts_changed ||
       !program->definition.support_turn || program->definition.support_turn->direct_control!=17 ||
       !balance || balance->busy() || !prior.valid || prior!=seen.binding || prior.airborne || prior.rail_family ||
       prior.state!=100 || prior.mode!=1 ||
       !prior.airborne_episode || !prior.air_departure || !prior.flip_known || prior.flip_id!=-1 ||
       !prior.selection_generation || !prior.selection_object || (prior.stance_and_push&0x40u) ||
       !seen.live.valid || seen.live.state!=100 || seen.live.crouch_mode!=1)return 0;
    const auto rows=physics_history.events();
    if(rows.empty() || rows[rows.size()-1].frame!=prior)return 0;
    if(rows.size()<2 || prior.sampled_at>at || at-prior.sampled_at>150)return 0;
    auto start=rows.size()-1;
    if(single(prior.contacts) && rows[start-1].frame.contacts==0xc000u) {
        if(start<2)return 0;
        --start;
    }
    const auto& first=rows[start].frame;
    const auto& air=rows[start-1].frame;
    if(!first.valid || first.airborne || first.rail_family || first.state!=100 || first.mode!=1 ||
       first.sampled_at>at || at-first.sampled_at>100)return 0;
    if(!air.valid || !air.airborne || air.state!=201 || air.contacts || air.rail_family ||
       air.owner!=first.owner || air.owner_generation!=first.owner_generation ||
       air.airborne_episode!=first.airborne_episode || air.air_departure+1!=first.air_departure ||
       air.physics_step+1!=first.physics_step || air.sampled_at>first.sampled_at ||
       first.sampled_at-air.sampled_at>150 || air.stance_and_push!=first.stance_and_push)return 0;
    return first.physics_step;
}

// First touchdown may lose a truck briefly. Require the exact unclaimable
// RT edge in the next original interval, continuous support on that same
// truck and an independent held sample before accepting restored support.
// The ordinary one-to-two case still requires the immediate successor.
skater_control::Frame landing_truck(const Event& edge,const skater_control::Frame& next,
        std::uint64_t now) noexcept {
    const auto rows=physics_history.events();
    if(!edge.landing_step || edge.origin.valid || rows.size()<2 || !next.valid ||
       next.physics_step<=edge.landing_step || next!=rows[rows.size()-1].frame ||
       next.contacts!=0xc000u || now<edge.at || now-edge.at>=150 || next.sampled_at>now)return {};
    const auto count=next.physics_step-edge.landing_step;
    if(count>=rows.size())return {};
    const auto start=rows.size()-static_cast<std::size_t>(count)-1;
    const auto& first=rows[start].frame;
    const bool unloading=first.contacts==0xc000u;
    if(!first.valid || first.physics_step!=edge.landing_step || first.sampled_at>edge.at ||
       (unloading ? count<2 : count!=1))return {};
    if(unloading && journal.tail_cursor().after!=edge.sequence)return {};
    // The RT press can instead coincide with the FIRST restoration. Its
    // previous single-truck row must still carry the unpressed full origin.
    // Confirm held RT independently on the restored row, never a later one.
    const bool restoring=unloading && edge.landing_contacts==0xc000u;
    if(restoring && (count!=2 || edge.at-first.sampled_at>100 ||
       !captured.known || captured.at<=edge.at || captured.at>now || captured.at<next.sampled_at ||
       captured.origin!=next || captured.pad.buttons || captured.controls.triggers!=2))return {};
    bool held=false;
    for(std::size_t i=start+1;i<rows.size();++i) {
        const auto& prev=rows[i-1].frame;
        const auto& f=rows[i].frame;
        const auto& pad=rows[i].input;
        if(!f.valid || f.physics_step!=prev.physics_step+1 || f.sampled_at<prev.sampled_at ||
           f.sampled_at-prev.sampled_at>150 ||
           f.owner!=first.owner || f.owner_generation!=first.owner_generation ||
           f.airborne || f.rail_family || f.state!=100 || f.mode!=1 ||
           f.stance_and_push!=first.stance_and_push || f.airborne_episode!=first.airborne_episode ||
           f.air_departure!=first.air_departure || f.airborne_started_at!=first.airborne_started_at ||
           f.airborne_started_known!=first.airborne_started_known ||
           !f.flip_known || f.flip_id!=-1 || f.selection_object!=first.selection_object ||
           f.selection_generation!=first.selection_generation || f.action_generation!=first.action_generation ||
           f.flip_wait_generation!=first.flip_wait_generation || f.mode_generation!=first.mode_generation ||
           f.contact_generation!=prev.contact_generation+(f.contacts!=prev.contacts) ||
           !pad.known || pad.pad.buttons || pad.at>f.sampled_at)return {};
        if(restoring && i==start+1) {
            if((f.contacts!=0x4000u && f.contacts!=0x8000u) || f.sampled_at>edge.at ||
               pad.origin!=first || pad.at<first.sampled_at || pad.at>=edge.at ||
               pad.controls.triggers || pad.controls.direction)return {};
            continue;
        }
        if(f.sampled_at<edge.at || pad.controls.triggers!=2)return {};
        if(i==start+1 || restoring) {
            if(f.contacts!=edge.landing_contacts || pad.at!=edge.at || pad.origin.valid)return {};
        } else {
            if(i+1<rows.size() && (f.contacts!=edge.landing_contacts || !pad.origin.valid))return {};
            if(pad.at<rows[i-1].input.at)return {};
            if(pad.origin.valid) {
                if(pad.origin!=prev || pad.at<prev.sampled_at)return {};
                if(pad.at>edge.at)held=true;
            }
        }
    }
    if(unloading && !restoring && !held)return {};
    return first;
}
bool direct_candidate(unsigned control,const PressRecord& record) noexcept {
    if(!program->definition.support_turn || !balance || control<16 || control>=18 ||
       !(program->definition.capture_triggers&(1u<<(control-16))) ||
       record.owner || !record.press.sequence || record.press.balance_episode ||
       declined_turn[control]==record.press.sequence)return false;
    const auto configured=program->definition.support_turn->direct_control;
    const auto& f=record.press.origin;
    return (configured==18 || configured==control) && f.valid && !f.airborne && !f.rail_family &&
        f.state==100 && f.mode==1 && f.contacts==0xc000u && f.flip_known &&
        f.flip_id==-1 && f.selection_object && !(f.stance_and_push&0x40u);
}
bool follows_turn_origin(const skater_control::Frame& from,const skater_control::Frame& to) noexcept {
    if(!from.valid || !to.valid || from.owner!=to.owner || from.owner_generation!=to.owner_generation ||
       from.rail_family || to.rail_family || from.airborne_episode!=to.airborne_episode ||
       from.physics_step>to.physics_step || from.sampled_at>to.sampled_at)return false;
    if(from.airborne)return to.airborne?from.air_departure==to.air_departure:
        from.air_departure+1==to.air_departure && to.state==100 && to.mode==1;
    return !to.airborne && from.air_departure==to.air_departure &&
        from.action_generation==to.action_generation && from.stance_and_push==to.stance_and_push &&
        from.contact_generation==to.contact_generation && from.mode_generation==to.mode_generation &&
        from.selection_generation==to.selection_generation && to.state==100 && to.mode==1;
}

// A turn belongs to the action its press was made in. Two steps hand over to
// the next one without a new action: the jump's last (103), and the step that
// lands while a grab let go of late still hides the game's trick. That step
// reads the air's mode, and the next one reads no trick at all (AC361).
bool keeps_turn_action(const skater_control::Frame& origin,const skater_control::Frame& current) noexcept {
    if(current.action_generation<origin.action_generation)return false;
    const bool unread=origin.state==100 && origin.mode==2 && !origin.flip_known &&
        current.state==100 && current.flip_known && current.flip_id==-1 &&
        current.stance_and_push==origin.stance_and_push;
    return current.action_generation-origin.action_generation<=(origin.state==103 || unread?1u:0u);
}

// What a throw behind a reserved turn may see between its press and the turn.
// The step that lands still reads the air's mode, and the second truck can
// touch down later than the first. Neither is a new landing or a new action.
bool waits_through_landing(const skater_control::Frame& from,const skater_control::Frame& to) noexcept {
    if(!from.valid || !to.valid || to.airborne)return false;
    auto next=to;
    if(from.airborne) {
        if(from.mode==2 && to.mode==2)next.mode=1;
    } else if(from.state==100 && from.mode==1 && from.contacts && to.contacts)
        next.contact_generation=from.contact_generation;
    return follows_turn_origin(from,next);
}

struct BalanceInputReservation {
    std::uint64_t until{},sequence{},prefix{},episode{},at{},retired{};
    skater_control::Frame origin{};
    bool accepted{};
    void retire() noexcept {
        retired=std::max(retired,sequence);
        sequence=prefix=episode=at=0;origin={};accepted=false;
    }
} balance_input;
void expire_turn_reservation(std::uint64_t now) noexcept {
    if(reserved_turn.sequence && (now>=reserved_turn.valid_until ||
       presses.get(reserved_turn.control).press.sequence!=reserved_turn.sequence))
        reserved_turn={};
}
void cancel_owned_balance_bail() noexcept {
    cancel_balance_bail(balance_bail_serial);
    balance_bail_serial=0;
}
std::uint64_t grab_mode_sequence{};
struct GrabInput {
    skater_control::Frame origin{};
    input::ControlToken control{};
    std::uint64_t sequence{},pressed_at{},released_at{};
    std::uint32_t cancel_controls{};
    bool active{},released{},release_verified{},reentry{};
    std::uint64_t evaluated_action{},evaluated_at{},published_at{};
    // Exactly one already-consumed second B can wait for its predecessor's
    // native evaluator to reach a physics publication. No new input or timer.
    input::SequenceProgram::Match<100> pending{};
} grab_input;
bool same_grab_flight(const skater_control::Frame& a,const skater_control::Frame& b) noexcept {
    return a.valid && b.valid && a.airborne && b.airborne && !a.rail_family && !b.rail_family &&
        a.owner==b.owner && a.owner_generation==b.owner_generation && a.airborne_episode &&
        a.airborne_episode==b.airborne_episode && a.air_departure==b.air_departure &&
        a.stance_and_push==b.stance_and_push;
}
// The first press usually belongs to another rule by now, so a two-step pattern
// cannot see it. This looks at the original presses and takes nothing from them.
std::uint32_t second_press_tag(const Event& press,const skater_control::Frame& flight) noexcept {
    const std::uint64_t limit=program->definition.double_press_ms;
    if(!limit || !flight.airborne || press.token.source!=input::ControlSource::buttons ||
       press.token.edge!=input::ControlEdge::press)return 0;
    const Event* first{};
    for(const auto& event:journal.events())
        if(event.sequence<press.sequence && event.token==press.token)first=&event;
    if(!first || press.at<first->at || press.at-first->at>limit)return 0;
    // A press the game had no answer for yet still counts by its time alone.
    return !first->origin.valid || (first->origin.airborne && first->origin.owner_generation==flight.owner_generation &&
        first->origin.airborne_episode==flight.airborne_episode) ? pressed_again_tag : 0;
}
bool same_grab_contact(const skater_control::Frame& a,const skater_control::Frame& b) noexcept {
    return same_grab_flight(a,b) && a.state==201 && b.state==201 && !a.contacts && !b.contacts &&
        a.mode_generation==b.mode_generation && a.contact_generation==b.contact_generation &&
        a.physics_step<=b.physics_step;
}
bool continuing_second_grab(const skater_control::Frame& original,const skater_control::Frame& now) noexcept {
    return same_grab_contact(original,now) && original.action_generation==now.action_generation &&
        original.selection_generation==now.selection_generation && original.selection_object==now.selection_object &&
        original.flip_wait_generation==now.flip_wait_generation && original.mode==now.mode;
}
// A zero state can only suspend a held basic grab, first press or repeat. Only a fully correlated,
// adjacent publication can restore it. The binding alone never enables output.
grabs::RefreshStep repeat_step(const control_observer::ControlFrames& observed,std::uint64_t now) noexcept {
    const auto& f=observed.binding;
    if(grab_input.released || !same_grab_contact(grab_input.origin,f) ||
       !f.physics_step || !f.sampled_at || now<f.sampled_at || now-f.sampled_at>=input::PadOutputs::lifetime_ms ||
       !observed.live.valid || observed.action!=f || observed.correlation.mismatches)return {};
    const auto rows=physics_history.events();
    if(rows.empty() || rows.back().frame!=f)return {};
    grabs::RefreshStep proof{grab_input.sequence,f.physics_step};
    if(rows.size()<2)return proof;
    const auto& prior=rows[rows.size()-2].frame;
    if(same_grab_contact(prior,f) && prior.physics_step+1==f.physics_step &&
       prior.action_generation==f.action_generation && prior.mode==f.mode &&
       prior.flip_wait_generation==f.flip_wait_generation && prior.airborne_started_known &&
       f.airborne_started_known && prior.airborne_started_at==f.airborne_started_at &&
       prior.selection_generation==f.selection_generation && prior.selection_object==f.selection_object &&
       prior.flip_known==f.flip_known && prior.flip_id==f.flip_id && prior.physics_seconds==f.physics_seconds &&
       prior.sampled_at<f.sampled_at && now-prior.sampled_at<input::PadOutputs::lifetime_ms)
        proof.previous=prior.physics_step;
    return proof;
}
// Bind the native evaluation to the exact actor requested in this flight.
// An initialized ticket can outlive contact, so the ticket alone is insufficient.
struct FlipReceipt {
    skater_control::Frame origin{};
    std::uint64_t serial{};
    int selection{-1};
    bool matches(const skater_control::Frame& current) const noexcept {
        // A grab that follows gives the ticket up. The flip the game took stands.
        return serial && (serial==ticket || !ticket) && same_grab_flight(origin,current) &&
            current.flip_known && origin.selection_object && current.selection_object==origin.selection_object &&
            current.physics_step>=origin.physics_step && current.sampled_at>=origin.sampled_at &&
            current.sampled_at-origin.sampled_at<=1500;
    }
    int initialized(const skater_control::Frame& current) const noexcept {
        if(!matches(current))return -1;
        const auto receipt=actor::delivery(rider,serial);
        if(receipt.ticket!=serial || receipt.selection!=selection ||
           receipt.phase!=skater_control::ActionDelivery::Phase::initialized ||
           receipt.initialized_at<origin.sampled_at || receipt.initialized_at>current.sampled_at)return -1;
        return selection;
    }
} rail_exit,air_flip;
std::uint32_t retired_rail_controls{};
bool retired_rail_live() noexcept;
bool grab_conflict(std::uint32_t mask) noexcept {
    auto held=static_cast<std::uint32_t>(captured.pad.buttons)|(static_cast<std::uint32_t>(captured.controls.triggers)<<16);
    // A previously claimed ground trigger remains that original input through
    // takeoff. It cannot become a new competing flight command just by being held.
    for(unsigned control=16;control<18;++control) {
        const auto& press=presses.get(control);
        if(press.owner==1 && !press.released && press.press.origin.valid && !press.press.origin.airborne &&
           press.press.origin.owner==captured.origin.owner &&
           press.press.origin.owner_generation==captured.origin.owner_generation)
            held&=~(1u<<control);
    }
    if(retired_rail_live())held&=~retired_rail_controls;
    return (held&mask)!=0;
}
bool lip_lt_matches(std::uint64_t sequence,std::uint64_t at,const skater_control::Frame& current) noexcept {
    const bool queued=sequence && lip_lt.y==sequence && air_receipt.sequence==sequence;
    const auto& proof=queued?lip_lt.submitted:air_receipt;
    const auto& lt=presses.get(16);
    return motion_boundary==MotionBoundary::velocity && air_receipt.sequence==last_air_motion_sequence &&
        proof.state==AirMotionReceipt::State::submitted && lt.owner==1 && !lt.released &&
        lt.press.sequence==proof.sequence && proof.sequence<sequence &&
        lt.press.at<=proof.at && proof.at<=at && captured.known && captured.at>=at &&
        captured.at-proof.at<=1500 && same_grab_flight(lt.press.origin,current) &&
        same_grab_flight(proof.frame,current) && proof.frame.physics_step<=current.physics_step &&
        proof.frame.contact_generation==current.contact_generation &&
        proof.frame.action_generation==current.action_generation &&
        proof.frame.mode_generation==current.mode_generation;
}
bool guided_flight(const skater_control::Frame& current) noexcept;
bool same_transfer(const skater_control::Frame& before,const skater_control::Frame& after) noexcept;
bool flight_button_conflict(std::uint32_t mask,input::ControlToken token,
        std::uint64_t sequence,std::uint64_t at,const skater_control::Frame& current) noexcept {
    // Only the original trigger which submitted this flight's velocity
    // can coexist with a later Y. RT keeps its separate grab and rollout
    // rights. Preparation and landing receipts never exempt a held LT.
    if(token.code==15 && token.source==input::ControlSource::buttons &&
       token.edge==input::ControlEdge::press && lip_lt_matches(sequence,at,current))
        return grab_conflict(mask&~(1u<<16));
    constexpr unsigned channel_index=17;
    const auto& trigger=presses.get(channel_index);
    // The same RT may still be down in its guided flight, which outlasts the
    // short rollout window and the mode change of a grab.
    if(token.source==input::ControlSource::buttons && token.code==13 && token.edge==input::ControlEdge::press &&
       guided_flight(current) && trigger.owner==1 && !trigger.released &&
       trigger.press.sequence==air_receipt.sequence && trigger.press.sequence<sequence && air_receipt.at<=at)
        mask&=~(1u<<channel_index);
    if(token.source==input::ControlSource::buttons && (token.code==13 || token.code==15) &&
       token.edge==input::ControlEdge::press && rollout_available &&
       air_receipt.state==AirMotionReceipt::State::submitted &&
       trigger.owner==1 && !trigger.released && trigger.press.sequence==air_receipt.sequence &&
       trigger.press.sequence<sequence && trigger.press.at<=air_receipt.at && air_receipt.at<=at &&
       captured.known && captured.at>=at && captured.at-air_receipt.at<=1500 &&
       same_grab_flight(trigger.press.origin,current) && same_grab_flight(air_receipt.frame,current) &&
       air_receipt.frame.physics_step<=current.physics_step &&
       air_receipt.frame.contact_generation==current.contact_generation &&
       air_receipt.frame.action_generation==current.action_generation &&
       air_receipt.frame.mode_generation==current.mode_generation)
        mask&=~(1u<<channel_index);
    return grab_conflict(mask);
}
bool evaluated_origin(const grabs::Delivery& receipt,std::uint64_t through) noexcept {
    const auto& origin=grab_input.origin;
    return receipt.owner==rider && receipt.sequence && receipt.sequence==grab_input.sequence &&
        receipt.lineage==grabs::Lineage{origin.owner_generation,origin.contact_generation,origin.action_generation} &&
        receipt.air==grabs::Flight{origin.airborne_episode,origin.air_departure} &&
        receipt.evaluated_at>=grab_input.pressed_at && receipt.evaluated_at>=origin.sampled_at &&
        receipt.evaluated_at<=through && receipt.profile && receipt.profile<=grabs::profiles.size();
}
unsigned evaluated_grab(const skater_control::Frame& current,std::uint64_t* sequence=nullptr) noexcept {
    if(!grab_input.active || current.state!=201 || current.contacts)return 0;
    const auto receipt=grabs::delivery(grab_service);
    if(!evaluated_origin(receipt,current.sampled_at))return 0;
    if(sequence) {
        *sequence=receipt.sequence;
        if(!grab_input.evaluated_action) {
            grab_input.evaluated_at=receipt.evaluated_at;
            grab_input.published_at=current.sampled_at;
        }
    }
    return receipt.profile;
}
// A loop may evaluate after the last AIR publication but before ground.
// Correlate its independent receipt while the original press still exists.
// Leave all original cancellation and support behavior intact.
grabs::Delivery landing_evidence(const skater_control::Frame& current) noexcept {
    if(!grab_input.active || grab_input.evaluated_action || !current.valid ||
       current.state!=100 || current.airborne || current.rail_family || current.mode!=1 ||
       (current.contacts!=0x4000u && current.contacts!=0x8000u && current.contacts!=0xc000u))return {};
    const auto rows=physics_history.events();
    if(rows.empty())return {};
    const auto& prior=rows.back().frame;
    if(!same_grab_contact(grab_input.origin,prior) || current.owner!=prior.owner ||
       current.owner_generation!=prior.owner_generation || current.stance_and_push!=prior.stance_and_push ||
       current.airborne_episode!=prior.airborne_episode || current.air_departure!=prior.air_departure+1 ||
       current.contact_generation!=prior.contact_generation+1 || current.physics_step!=prior.physics_step+1 ||
       current.sampled_at<prior.sampled_at ||
       current.sampled_at-prior.sampled_at>=input::PadOutputs::lifetime_ms)return {};
    const auto receipt=grabs::delivery(grab_service);
    if(!evaluated_origin(receipt,current.sampled_at) || receipt.evaluated_at<prior.sampled_at)return {};
    return receipt;
}
// A neutral poll can see a published landing before this program receives
// its callback. Never retain input authority. Consume only the identical
// frame on the next callback and require the service to confirm it again.
struct PendingLanding {
    skater_control::Frame prior{},frame{};
    grabs::Delivery proof{};
    std::uint64_t service{};
} pending_landing;
void collect_landing_grab(const skater_control::Frame& current,PhysicsStep& interval) noexcept {
    auto receipt=landing_evidence(current);
    if(pending_landing.service) {
        const auto saved=pending_landing;
        pending_landing={};
        const auto rows=physics_history.events();
        if(grab_input.active || saved.service!=grab_service || saved.frame!=current ||
           rows.empty() || rows.back().frame!=saved.prior)return;
        receipt=grabs::delivery(grab_service);
        if(receipt.owner!=rider || receipt.owner!=saved.proof.owner ||
           receipt.sequence!=saved.proof.sequence || receipt.lineage!=saved.proof.lineage ||
           receipt.air!=saved.proof.air || receipt.evaluated_at!=saved.proof.evaluated_at ||
           receipt.profile!=saved.proof.profile)return;
    }
    if(!receipt.sequence)return;
    interval.landing_grab=receipt.profile;
    interval.landing_grab_sequence=receipt.sequence;
    interval.landing_grab_at=receipt.evaluated_at;
}
void cancel_grab() noexcept {
    pending_landing={};
    // A guided transfer goes on without the grab. Its own checks end it.
    if(grab_input.active && !pitch_guided.load(std::memory_order_relaxed))pitch_rig.store(0,std::memory_order_release);
    grabs::cancel(grab_service);grab_input={};
}
skater_control::RailInput<skater_control::RailObservation> rail;
struct RailInputOwner {
    input::ControlToken control{};
    std::uint64_t sequence{};
    std::uint32_t cancel_controls{};
    bool active{};
    std::uint64_t pressed_at{};
} rail_input;
bool rail_conflict() noexcept {
    return flight_button_conflict(rail_input.cancel_controls,rail_input.control,rail_input.sequence,
                                  rail_input.pressed_at,captured.origin);
}
bool rail_action(Action value) noexcept {
    return value==Action::rail_align || value==Action::rail_nose || value==Action::rail_tail;
}
void cancel_rail() noexcept {rail.cancel();rail_input={};}
void capture_rail() noexcept {
    if(!rail_input.active)return;
    for(const auto& event:journal.events()) {
        if(event.sequence<=rail_input.sequence || event.token.source!=rail_input.control.source ||
           event.token.code!=rail_input.control.code || event.token.edge!=input::ControlEdge::release)continue;
        const std::array footprint{event.sequence};(void)journal.consume(footprint,2);
        cancel_rail();return;
    }
    if(!rail.active() || rail_conflict())cancel_rail();
}
skater_actions::NeutralStickDelivery neutral_delivery;
struct RepeatInput {
    skater_control::Frame lineage{},origin{};
    input::ControlToken control{};
    skater_control::HeldFlipInput hold;
    skater_actions::StickPlayback playback;
    std::array<Event,2> pending{};
    std::size_t queued{};
    std::uint64_t sequence{},pressed_at{},window{};
    std::uint32_t cancel_controls{};
    unsigned count{1},recognized{1},limit{1};
    int id{};
    bool live{},used{},prepare_seen{},prepare_retired{};
} repeat_input;
void cancel_repeat() noexcept {repeat_input={};}
void observe_repeat(const skater_control::Frame& current,std::uint64_t now) noexcept {
    if(!repeat_input.live)return;
    if(!skater_control::held_flip_continues(repeat_input.lineage,current,now,repeat_input.id)) {
        cancel_repeat();return;
    }
    repeat_input.lineage=current;
}
void capture_repeat(const skater_control::Frame& current,std::uint64_t now,std::uint64_t tick) noexcept {
    if(!repeat_input.live)return;
    observe_repeat(current,now);
    if(!repeat_input.live)return;
    if(grab_conflict(repeat_input.cancel_controls)) {
        cancel_repeat();return;
    }
    auto& repeat=repeat_input;
    // Claim extra original edges immediately, even while native selection is
    // pending. A two-entry FIFO retains fast double/triple input; it never
    // reuses the consumed parent edge or asks for a second base actor.
    for(const auto& event:journal.events()) {
        if(event.sequence<=repeat.sequence || event.token!=repeat.control)continue;
        if(event.at<=repeat.pressed_at || event.at>now || event.at-repeat.pressed_at>repeat.window)continue;
        const auto& from=event.origin;
        const bool airborne=same_grab_flight(from,current);
        const bool queued_ground=!from.airborne && !repeat.origin.airborne && from.valid && repeat.origin.valid &&
            from.owner==repeat.origin.owner && from.owner_generation==repeat.origin.owner_generation &&
            from.airborne_episode==repeat.origin.airborne_episode && from.air_departure==repeat.origin.air_departure &&
            from.stance_and_push==repeat.origin.stance_and_push && from.state==repeat.origin.state &&
            from.action_generation==repeat.origin.action_generation;
        if(!airborne && !queued_ground)continue;
        const std::array footprint{event.sequence};
        if(!journal.consume(footprint,2))continue;
        repeat.sequence=event.sequence;repeat.pressed_at=event.at;
        if(repeat.recognized<repeat.limit && repeat.queued<repeat.pending.size())
            {repeat.pending[repeat.queued++]=event;++repeat.recognized;}
    }
    const auto native=held::observe(held_service,rider,now);
    if(!repeat.used && native.fresh(now) && native.id==repeat.id) {
        if(native.prepare)repeat.prepare_seen=true;
        else if(repeat.prepare_seen)repeat.prepare_retired=true;
    }
    if(!actor::permits_gesture(session,rider)) {
        const auto receipt=actor::delivery(rider,ticket);
        using Phase=skater_control::ActionDelivery::Phase;
        // Only this submitted parent may wait through its own actor lease.
        // It grants no stick output and cannot borrow a foreign actor.
        if(repeat.count==1 && receipt.ticket==ticket && receipt.selection==repeat.id &&
           (receipt.phase==Phase::requested || receipt.phase==Phase::intent || receipt.phase==Phase::committed))return;
        cancel_repeat();return;
    }
    if(repeat.hold.active() && !repeat.hold.hold(now,native,true))
        repeat.playback.release(tick); // Original native catch, no flag writes.
    while(repeat.queued) {
        const auto original=repeat.pending[0];
        if(now<original.at || now-original.at>repeat.window) {
            repeat.queued=0;repeat.used=true;return;
        }
        bool accepted{};
        if(repeat.count==1) {
            if(repeat.used || repeat.prepare_seen || repeat.prepare_retired) {repeat.queued=0;return;}
            if(!native.fresh(now) || native.id!=repeat.id)return;
            if(native.holding || native.extra_rotations!=0) {repeat.queued=0;repeat.used=true;return;}
            for(const auto& recipe:program->gestures->prepared) {
                if(recipe.native_id!=repeat.id || recipe.nollie ||
                   recipe.context!=skater_actions::NativeGestureContext::ground || recipe.held_air_steps.empty())continue;
                if(!repeat.hold.start(now,repeat.id,native))break;
                const auto& steps=neutral_delivery.ready(now)?recipe.ready_air_steps:recipe.held_air_steps;
                accepted=repeat.playback.start_endpoint_hold(steps,tick,
                    !(current.stance_and_push&game::build::v20260929::launches::stance_switch_mask));
                if(!accepted)repeat.hold.cancel();
                break;
            }
            repeat.used=true;
        } else if(repeat.count==2)accepted=repeat.hold.extend(now,repeat.id,native,true);
        // The FIFO has exactly two slots. Its only possible shift is 1 -> 0.
        static_assert(std::tuple_size_v<decltype(repeat.pending)> == 2);
        if(repeat.queued==2)repeat.pending[0]=repeat.pending[1];
        --repeat.queued;
        if(!accepted){repeat.queued=0;return;}
        ++repeat.count;++progress.requests;
    }
}
std::int16_t balance_entry_direction{};
bool balance_handoff{};
bool balance_action(Action action) noexcept {return action==Action::balance_rear || action==Action::balance_front;}
bool balance_turn(Action action) noexcept {
    return action==Action::balance_turn_frontside || action==Action::balance_turn_backside;
}
bool refresh_balance_input(const skater_control::Frame& action,std::uint64_t now) noexcept {
    if(!program->definition.balance_input)return false;
    // Preserve only an already accepted original pair during live publication
    // gaps. Existing support/claim/lease checks still revoke it, and this path
    // neither recognizes another pair nor renews either native hold lease.
    const auto& current=action.valid || !balance_input.accepted?action:captured_binding;
    const auto& policy=*program->definition.balance_input;
    const auto& terminal=presses.get(policy.control);
    const auto reject=[&] {
        balance_input.retire();
        balance_input.retired=std::max(balance_input.retired,terminal.press.sequence);
        return false;
    };
    const auto held=static_cast<std::uint32_t>(captured.pad.buttons) |
        (static_cast<std::uint32_t>(captured.controls.triggers)<<16);
    if(!balance || !balance->supported(current,now) || !balance_until || now>=balance_until ||
       !balance_input.until || now>=balance_input.until || !captured.known ||
       now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms ||
       !current.valid || current.state!=100 || current.mode!=1 || current.airborne || current.rail_family ||
       (current.stance_and_push&0x40u) || (held&policy.cancel_controls) ||
       !(held&(1u<<policy.control)) || !terminal.press.sequence || terminal.released)
        return reject();
    const auto episode=balance->receipt(now).episode;
    const auto same=[&](const Event& event) {
        const auto& origin=event.origin;
        return event.balance_episode==episode && origin.valid && origin.owner==current.owner &&
            origin.owner_generation==current.owner_generation && origin.contact_generation==current.contact_generation &&
            origin.action_generation==current.action_generation && origin.stance_and_push==current.stance_and_push &&
            origin.contacts==current.contacts && origin.state==100 && origin.mode==1 &&
            !origin.airborne && !origin.rail_family && event.at<=now;
    };
    if(!same(terminal.press) || terminal.owner>1)return reject();
    if(balance_input.sequence) {
        if(balance_input.sequence!=terminal.press.sequence || balance_input.episode!=episode ||
           balance_input.origin.owner!=current.owner ||
           balance_input.origin.owner_generation!=current.owner_generation ||
           balance_input.origin.contact_generation!=current.contact_generation ||
           balance_input.origin.action_generation!=current.action_generation ||
           balance_input.origin.stance_and_push!=current.stance_and_push)return reject();
        if(!balance_input.accepted) {
            if(now<balance_input.at || now-balance_input.at>=input::PadOutputs::lifetime_ms)return reject();
            bool first_claimed{},last_claimed{};
            for(const auto& event:journal.events()) {
                if(event.sequence==balance_input.prefix)first_claimed=event.owners==1;
                if(event.sequence==balance_input.sequence)last_claimed=event.owners==1;
            }
            balance_input.accepted=first_claimed && last_claimed;
        }
        return true;
    }
    // A lease renewed after a rejected edge cannot resurrect that held input.
    if(terminal.press.sequence<=balance_input.retired || terminal.owner)return reject();
    const std::array pattern{press_channels()[policy.prefix],press_channels()[policy.control]};
    const auto match=input::match_sequence(journal.events(),
        input::EventPattern<input::ControlToken>{pattern,policy.window_ms},now);
    if(!match || match.events[1]!=terminal.press.sequence)return reject();
    const Event* first{};
    for(const auto& event:journal.events())if(event.sequence==match.events[0])first=&event;
    if(!first || !same(*first))return reject();
    balance_input.sequence=terminal.press.sequence;balance_input.prefix=first->sequence;
    balance_input.episode=episode;balance_input.at=now;balance_input.origin=current;
    return true;
}
bool pending_manual_hold(std::uint64_t now) noexcept;
// Preserve only the existing stick output for an authorized unclaimed rail
// approach. This never authorizes a balance request or a rail attachment.
bool supported_approach(std::uint64_t now,bool pressure_only=false) noexcept {
    const auto& definition=program->definition;
    // A proven approach may span a contact-only publication race or
    // the ordinary two-truck rebound. Output still uses the original
    // action and never admits support from the binding or a held button.
    const auto& frame=captured_binding;
    if(!definition.rail_entry || !captured.known || !frame.valid ||
       !balance->established() || balance->support_turn_active() || balance->balance_turn_active() ||
       balance->switching() || frame.mode!=1 || frame.airborne || frame.rail_family ||
       (frame.stance_and_push&0x40u))return false;
    const auto receipt=balance->receipt(now);
    // A square-end hit can unload both trucks in state 100. This only
    // preserves output on the exact owned physics frame. A returning
    // truck may be visible in the live sample before publication.
    // Support credit and candidate authorization are checked independently.
    if(frame.contacts==0) {
        if(!balance->retains_pressure(frame,now))return false;
        if(captured.origin!=frame) {
            const int direction_now=receipt.direction;
            if(!direction_now || (captured_return_contacts!=0xc000u &&
               captured_return_contacts!=(direction_now<0?0x4000u:0x8000u)))return false;
        }
    } else if(frame.contacts!=0xc000u && !balance->supported(frame,now))return false;
    const auto control=definition.rail_entry->control;
    const auto& terminal=presses.get(control);
    const auto& edge=terminal.press;
    if(terminal.owner || terminal.released || !edge.sequence || !edge.balance_episode ||
       edge.balance_episode!=receipt.episode || !receipt.holding || receipt.releasing ||
       edge.origin.owner!=frame.owner || edge.origin.owner_generation!=frame.owner_generation ||
       edge.origin.stance_and_push!=frame.stance_and_push)return false;
    // Keep existing branch refusal semantics for an in-episode X prefix.
    if(definition.balance_input && definition.balance_input->control==control) {
        const auto& first=presses.get(definition.balance_input->prefix);
        if(first.press.balance_episode==receipt.episode && first.press.at<=edge.at &&
           (first.owner || edge.at-first.press.at<=definition.balance_input->window_ms))return false;
    }
    const auto intent=rail_entry(rider,now);
    const bool pending=pressure_only && intent.decision==RailEntryDecision::unknown && pending_manual_hold(now);
    return (intent.decision==RailEntryDecision::allow || pending) && intent.sequence==edge.sequence &&
        intent.at==captured.at && intent.step==frame.physics_step && intent.state==100 &&
        intent.controller==definition.controller && intent.session==session &&
        intent.owner_generation==rider_generation;
}
bool ground_transfer_now(std::uint64_t poll_at) noexcept {
    if(!transfer_trial.offer.sequence || !program || !program->definition.rail_entry ||
       program->definition.rail_entry->control!=15)return false;
    const auto rows=physics_history.events();
    const auto& f=captured_binding;
    if(rows.size()<2 || !f.valid || f!=captured.origin || rows.back().frame!=f ||
       !captured.controls.available || captured.pad.buttons!=0x8000u ||
       captured.controls.buttons!=captured.pad.buttons || captured.controls.triggers ||
       captured.controls.direction || !supported_approach(poll_at))return false;
    const auto& before=rows[rows.size()-2].frame;
    const auto& row=rows.back();
    if(!before.valid || before.physics_step!=transfer_trial.offer.step ||
       before.owner!=f.owner || before.owner_generation!=f.owner_generation ||
       before.mode_generation!=f.mode_generation || before.action_generation!=f.action_generation ||
       before.state!=100 || before.airborne || before.rail_family || !row.motion.known ||
       !row.contacts.known || row.contacts.publication==rows[rows.size()-2].contacts.publication)return false;
    return transfer_trial.pulse(rail_entry(rider,poll_at),poll_at,before.sampled_at,
        f.sampled_at,row.contacts,row.motion.velocity);
}
// The jump buttons which went down after the Manual that is waiting or held.
// They are its way out, so they do not end it before they are let go.
std::uint16_t jumps_after_balance() noexcept {
    if(!balance || !balance->busy() || !jumps_wait() || !program->definition.press_wait->keep_balance)return 0;
    const auto entered=balance->receipt(captured.at).input_sequence;
    std::uint16_t mask=0;
    for(const auto& rule:program->definition.rules) {
        const auto& token=rule.pattern.steps[0];
        if(!held_action(rule.action) || rule.pattern.count!=1 || token.source!=input::ControlSource::buttons || token.code<0 || token.code>15)continue;
        const auto& record=presses.get(static_cast<unsigned>(token.code));
        if(entered && record.press.sequence>entered && !record.released)mask=static_cast<std::uint16_t>(mask|(1u<<token.code));
    }
    return mask;
}
bool balance_conflict(std::uint64_t deliver=0) noexcept {
    if(!balance || !program->definition.balance)return false;
    const auto& policy=*program->definition.balance;
    const auto buttons=balance->established()?policy.cancel_buttons:policy.entry_cancel_buttons;
    const auto triggers=balance->established()?policy.cancel_triggers:policy.entry_cancel_triggers;
    // The owned native balance hold replaces RS, while original RS remains
    // available to the camera consumer. It is not a competing native actor.
    auto held_buttons=captured.pad.buttons;
    auto held_triggers=captured.controls.triggers;
    held_buttons=static_cast<std::uint16_t>(held_buttons&~jumps_after_balance());
    const auto& original=presses.get(support_turn_control);
    // Only this exact consumed press may remain held through its successor.
    // Release/repress is a fresh conflict, even on the same physical channel.
    if(support_turn_sequence && original.owner==2 && !original.released &&
       original.press.sequence==support_turn_sequence) {
        if(support_turn_control<16)held_buttons=static_cast<std::uint16_t>(held_buttons&~(1u<<support_turn_control));
        else if(support_turn_control<18)held_triggers=static_cast<std::uint8_t>(held_triggers&~(1u<<(support_turn_control-16)));
    }
    if(refresh_balance_input(captured.origin,captured.at) && program->definition.balance_input)
        held_buttons=static_cast<std::uint16_t>(held_buttons&~(1u<<program->definition.balance_input->control));
    else if(deliver && (held_buttons&buttons) && supported_approach(deliver,true))
        held_buttons=static_cast<std::uint16_t>(held_buttons&~(1u<<program->definition.rail_entry->control));
    return (held_buttons&buttons) || (held_triggers&triggers);
}
skater_control::NativePushContact push_contact;
// A plugin's hold on steering, one on the stick's down, and whether the board
// still rides for them.
std::uint64_t steer_until{},pull_until{},rest_until{},lip_until{};
AirTurn air_turn{};
int air_turn_side{};
std::array<int,2> air_turn_sent{};
std::uint64_t air_turn_step{};
bool steer_support(const skater_control::Frame& f) noexcept {
    return f.valid && !f.airborne && !f.rail_family && f.state==100;
}
// The game brakes a fast board at the lip (603) before it stalls there, and
// a pull that only arrives then would still be a new one.
bool pull_support(const skater_control::Frame& f) noexcept {
    return steer_support(f) || (f.valid && !f.airborne && !f.rail_family && f.state==603);
}
// Down starts the turn on a steep face (101), which goes on into the brake at
// the lip. Past that the board is caught, or it has left.
bool lip_support(const skater_control::Frame& f) noexcept {
    return pull_support(f) || (f.valid && !f.airborne && !f.rail_family && f.state==101);
}
// A stalled board (400 to 404) drops back in on the stick's down.
bool rest_support(const skater_control::Frame& f) noexcept {
    return lip_support(f) || (f.valid && !f.airborne && f.rail_family && f.state>=400 && f.state<=404);
}
struct StickHold {std::uint64_t* until;bool (*support)(const skater_control::Frame&) noexcept;const char* refusal;};
StickHold stick_hold(Hold action) noexcept {
    switch(action) {
    case Hold::steer:return {&steer_until,steer_support,"steering is not available"};
    case Hold::pull:return {&pull_until,pull_support,"the board is not riding"};
    case Hold::rest:return {&rest_until,rest_support,"the board is not riding or stalled"};
    case Hold::lip:return {&lip_until,lip_support,"the board is not riding"};
    default:return {};
    }
}
std::uint64_t push_until{},push_delivered_at{},push_native_at{},push_handoff_at{};
// Which push has the feet: when its X was first delivered, and when the game began it.
std::uint64_t push_asked_at{},push_began_at{};
bool push_in_game{};
// A push keeps the feet long after its own bit has gone, and a second push runs on
// from the first. This other bit of the same word shows all of it: 1.0 to 1.5 s for
// one push, and then the feet are free (AC375, 43 of them).
std::uint64_t push_feet_since{};
constexpr std::uint32_t push_feet_bit=0x10u;
bool push_delivered{},push_handoff{},push_started{},push_cleared{};
// From a standstill the game starts the push 400 to 550 ms after its X (AC279,
// five of five). Until then the delivered push is still due, once.
constexpr std::uint64_t push_onset_ms=700;
std::uint64_t push_feet_left(std::uint64_t now) noexcept {
    const auto left=[now](std::uint64_t from,std::uint64_t length) {
        const auto since=now-std::min(now,from);return length-std::min(since,length);
    };
    if(push_began_at && push_began_at>=push_asked_at)return left(push_began_at,moves::PlantInput::push_run_ms);
    // Asked, and not begun: it is still to come, or the game wanted none.
    const auto before=push_began_at?left(push_began_at,moves::PlantInput::push_run_ms):0;
    const bool due=push_asked_at && now-std::min(now,push_asked_at)<=push_onset_ms;
    return due?std::max(before,left(push_asked_at,moves::PlantInput::push_ms)):before;
}
bool push_due(std::uint64_t now) noexcept {
    return push_delivered_at && push_native_at<=push_delivered_at && now>=push_delivered_at &&
        now-push_delivered_at<=push_onset_ms;
}
bool owned_push_recent(std::uint64_t now) noexcept {
    const auto at=std::max(push_delivered_at,push_native_at);
    return push_delivered && now>=at && (push_due(now) || now-at<=skater_control::NativePushContact::recovery_ms);
}
// Opt in only for programs which drive push from left-stick movement.
// Mirror Push:poll at both the latest physical poll and actual delivery.
// The stick can revoke a lease here. It never starts or renews one.
bool push_stick_released(const input::PadOutput& pad) noexcept {
    return program->definition.stick_push && pad.left_y<13000 &&
        (std::abs(static_cast<int>(pad.left_x))<13000 || pad.left_y<=-9000);
}
bool push_conflict(const input::PadOutput& pad) noexcept {
    return pad.buttons || pad.left_trigger || pad.right_trigger ||
        std::abs(static_cast<int>(pad.right_x))>=9000 || std::abs(static_cast<int>(pad.right_y))>=9000;
}
std::uint64_t push_recovery() noexcept {
    using Contact=skater_control::NativePushContact;
    return program && program->definition.push_keep_ms?Contact::longest_recovery_ms:Contact::recovery_ms;
}
bool push_support(const skater_control::Frame& value) noexcept {
    // An unavailable live correlation is not a native push observation.
    // Original owner/physics failure still clears the program; a fresh phase
    // still resets or expires the existing bounded recovery proof below.
    if(!value.valid)return false;
    return push_contact.poll(value.sampled_at,value.valid && !value.airborne && !value.rail_family,
        value.state,value.mode,value.contacts,(value.stance_and_push&0x40u)!=0,false,push_recovery());
}
// Keep only an already delivered X when a live push transition arrives
// before its publication. Never turn a mismatch into an action or a renewal.
struct PushTransition {
    bool masked{},waiting{};
    unsigned expected_contacts{};
    // A blank is never support. One interrupted delivery can suspend
    // an existing lease. Only the next original physics
    // publication AND next matching physical poll can resume it, once.
    enum class Pause { none, observed, supported, blank, published, resumed };
    Pause pause{};
    std::uint64_t delivery_from{};
    static constexpr unsigned poll_ms=8; // One interruption, no more than 8 ms to its successor.
    bool pending() const noexcept {return pause!=Pause::none && pause!=Pause::resumed;}
    static bool clean_pad(const control_observer::ControlFrames& seen,const input::PadOutput& pad,
                          std::uint64_t now) noexcept {
        return push_delivered && captured.known && now>captured.at && now-captured.at<=poll_ms &&
            seen.checked_at>=now && seen.checked_at<push_until && seen.checked_at-captured.at<=poll_ms &&
            !push_conflict(pad) && pad==captured.pad && !pad.left_x && pad.left_y>=13000 &&
            captured.controls.available && (captured.controls.stick_buttons&1u) && actor::permits_gesture(session,rider);
    }
    static bool blank(const control_observer::ControlFrames& seen) noexcept {
        using C=skater_control::Correlation;
        return !seen.live.state && !(seen.live.words[1]&0xc000u) && seen.live.crouch_mode==1 &&
            !(seen.live.words[0]&0x60u) && seen.correlation.mismatches==
                (C::state_changed|C::contacts_changed|(seen.binding.stance_and_push?C::stance_changed:0u));
    }
    // A script tick that lands on a blank reads nothing about the rider. It
    // keeps the X that the last poll delivered, under its original deadline.
    // The next poll still judges the live state before it delivers another.
    bool unread(const control_observer::ControlFrames& seen) const noexcept {
        const auto& f=seen.binding;
        return masked && !waiting && pause==Pause::none && captured.push_permitted &&
            push_delivered_at==captured.at && seen.checked_at-captured.at<input::PadOutputs::lifetime_ms &&
            !push_conflict(captured.pad) && !push_stick_released(captured.pad) &&
            seen.live.valid && blank(seen) && f.valid && f==captured.origin && f==captured_binding &&
            f==seen.correlation.observed && f.state==100 && f.mode==1 && !f.airborne && !f.rail_family &&
            f.sampled_at<=seen.checked_at && seen.checked_at-f.sampled_at<input::PadOutputs::lifetime_ms &&
            actor::permits_gesture(session,rider);
    }
    bool suspend(const control_observer::ControlFrames& seen,const input::PadOutput& pad,
                 std::uint64_t now) const noexcept {
        using C=skater_control::Correlation;
        const auto& f=seen.binding;
        const auto wheels=seen.live.words[1]&0xc000u;
        const bool blank_read=blank(seen);
        // AC159 run2 8139. A single live push-bit loss can precede an
        // unchanged full-support push publication. Both observed contact
        // samples must independently qualify, with the same rearm proof as
        // a blank. A real falling edge cannot corroborate the old hold.
        const bool lost_push=seen.live.state==100 && wheels==0xc000u &&
            f.stance_and_push==0x40u && push_native_at && push_native_at==f.sampled_at &&
            skater_control::native_push_allowed(f.valid,f.state,f.mode,f.contacts,true,false) &&
            skater_control::native_push_allowed(seen.live.valid,seen.live.state,seen.live.crouch_mode,wheels,false,false) &&
            seen.correlation.mismatches==C::stance_changed;
        return masked && !waiting && pause==Pause::none && captured.push_permitted &&
            push_delivered_at==captured.at && !seen.action.valid && seen.live.valid &&
            (blank_read || lost_push) && seen.live.crouch_mode==1 && !(seen.live.words[0]&0x60u) &&
            f.valid && f==captured.origin && f==captured_binding &&
            f==seen.correlation.observed && f.state==100 && f.mode==1 && f.contacts==0xc000u &&
            f.flip_known && f.flip_id==-1 && f.selection_object && f.selection_generation &&
            f.flip_wait_generation && !f.airborne && !f.rail_family &&
            (f.stance_and_push==0 || f.stance_and_push==0x40u) &&
            f.physics_step && f.sampled_at<=captured.at && now>=f.sampled_at && now-f.sampled_at<=40 &&
            clean_pad(seen,pad,now);
    }
    static bool resumes(const skater_control::Frame& f) noexcept {
        const auto& prior=captured_binding;
        const unsigned onset=prior.stance_and_push?0u:1u;
        return f.valid && f.owner==prior.owner && f.owner_generation==prior.owner_generation &&
            f.physics_step>prior.physics_step && f.physics_step-prior.physics_step==1 &&
            f.sampled_at>=captured.at && f.sampled_at-captured.at<=poll_ms && f.sampled_at<push_until &&
            f.mode_generation==prior.mode_generation && f.contact_generation==prior.contact_generation &&
            f.state==100 && f.mode==1 && f.contacts==0xc000u && !f.airborne && !f.rail_family &&
            f.stance_and_push==0x40u && f.flip_known && f.flip_id==-1 &&
            f.selection_object==prior.selection_object && f.selection_generation==prior.selection_generation &&
            f.action_generation>=prior.action_generation && f.action_generation-prior.action_generation==onset &&
            f.flip_wait_generation>=prior.flip_wait_generation && f.flip_wait_generation-prior.flip_wait_generation==onset &&
            actor::permits_gesture(session,rider);
    }
    bool matches(const control_observer::ControlFrames& seen) const noexcept {
        using C=skater_control::Correlation;
        const auto& f=seen.binding;
        const auto contacts=seen.live.words[1]&0xc000u;
        const auto stance=seen.live.words[0]&0x60u;
        if(waiting && expected_contacts!=contacts)return false;
        const bool pushing=(f.stance_and_push&0x40u)!=0;
        const bool both=f.contacts==0xc000u;
        const bool changes_push=seen.correlation.mismatches==C::stance_changed &&
            stance==(f.stance_and_push^0x40u) && contacts==f.contacts;
        if(both && !pushing)return changes_push;
        // Only the original physics callback records acceptance of our push.
        // A contact change never supplies that proof. Check recovery on a
        // copy so speculative reads cannot advance or renew native support.
        if(!f.flip_known || f.flip_id!=-1 || !push_native_at || push_native_at>f.sampled_at ||
           (pushing && push_native_at!=f.sampled_at) ||
           seen.checked_at-push_native_at>skater_control::NativePushContact::recovery_ms)return false;
        const bool changes_contact=seen.correlation.mismatches==C::contacts_changed && stance==f.stance_and_push;
        if(both) // A native push lifts exactly one wheel.
            return changes_contact && skater_control::native_push_allowed(
                true,f.state,f.mode,contacts,pushing,false);
        auto support=push_contact;
        if(f.contacts!=0x4000u && f.contacts!=0x8000u)return false;
        // Pushing stops on the same wheel. Its partner can subsequently
        // return only within the existing single-wheel recovery interval.
        return support.poll(seen.checked_at,true,f.state,f.mode,f.contacts,false,false) &&
            (pushing ? changes_push : changes_contact && contacts==0xc000u);
    }
    bool continuous(const control_observer::ControlFrames& seen,const input::PadOutput& pad,
                    std::uint64_t now,bool reading=false) const noexcept {
        const auto& f=seen.binding;
        // A read may fall between observe and mask. Only a prior physical
        // delivery may bridge another physical poll.
        return (masked || (reading && waiting)) && push_delivered && push_until && now<push_until &&
            seen.checked_at>=now && seen.checked_at<push_until &&
            now>=push_delivered_at && now-push_delivered_at<input::PadOutputs::lifetime_ms &&
            captured.known && now>=captured.at && (captured.controls.stick_buttons&1u) &&
            pad.left_y==captured.pad.left_y && !push_conflict(pad) &&
            (waiting || (captured.push_permitted && captured.origin==f && push_delivered_at==captured.at)) &&
            !seen.action.valid && seen.live.valid &&
            f.valid && f==seen.correlation.observed && f==captured_binding &&
            f.physics_step && f.sampled_at<=now && now-f.sampled_at<input::PadOutputs::lifetime_ms &&
            !f.airborne && !f.rail_family && f.state==100 && f.mode==1 &&
            matches(seen) && actor::permits_gesture(session,rider);
    }
    bool confirmed(const skater_control::Frame& f) const noexcept {
        const auto& prior=captured_binding;
        const bool contact_change=expected_contacts!=prior.contacts;
        // Returning contact cannot outlive the previous wheel's recovery.
        if(expected_contacts==0xc000u && contact_change &&
           (!push_native_at || f.sampled_at<push_native_at ||
            f.sampled_at-push_native_at>skater_control::NativePushContact::recovery_ms))return false;
        return f.valid && f.owner==prior.owner && f.owner_generation==prior.owner_generation &&
            f.physics_step>prior.physics_step && f.physics_step-prior.physics_step==1 &&
            f.sampled_at>=prior.sampled_at && f.sampled_at<push_until &&
            f.mode_generation==prior.mode_generation && f.contacts==expected_contacts &&
            f.contact_generation>=prior.contact_generation &&
            f.contact_generation-prior.contact_generation==(contact_change?1u:0u) &&
            f.action_generation>=prior.action_generation &&
            f.action_generation-prior.action_generation==(contact_change?0u:1u) &&
            f.state==100 && f.mode==1 && !f.airborne && !f.rail_family &&
            f.stance_and_push==(prior.stance_and_push^(contact_change?0u:0x40u)) && f.flip_known==prior.flip_known &&
            f.flip_id==prior.flip_id && f.selection_generation==prior.selection_generation &&
            f.selection_object==prior.selection_object && actor::permits_gesture(session,rider);
    }
    // A program_press read can follow the corroborating publication but
    // precede the next pad. This is a read-only witness of the original
    // lease. Neither hold() nor mask() may use it as a new capture.
    bool published_read(const control_observer::ControlFrames& seen,std::uint64_t now) const noexcept {
        if(pause!=Pause::published || masked || waiting || !captured.known || captured.origin.valid ||
           captured.push_permitted || !push_delivered || !push_until || now<captured.at ||
           seen.checked_at<now || seen.checked_at>=push_until || seen.checked_at-captured.at>poll_ms ||
           !seen.live.valid || !seen.action.valid || seen.action!=seen.binding ||
           seen.correlation.mismatches || seen.correlation.observed!=seen.action ||
           seen.action.sampled_at>now || !resumes(seen.action))return false;
        const auto history=physics_history.events();
        return !history.empty() && history.back().frame==seen.action;
    }
    bool retaining(const control_observer::ControlFrames& seen,std::uint64_t now) const noexcept {
        if(!push_until || !push_delivered || !captured.known || now<captured.at ||
           now>=push_until || seen.checked_at<now || seen.checked_at>=push_until)return false;
        if(!seen.action.valid)return continuous(seen,captured.pad,now,true) || unread(seen);
        // The first matching physics step can precede the next pad poll.
        // Its publication does not make the earlier capture actionable.
        return waiting && !captured.origin.valid && confirmed(seen.action);
    }
} push_transition;
// The exceptions above each know one way in which a reading can miss the push
// it belongs to, and X went out through the next one: AC327 lost it to a state
// that was cleared in part, and to a push bit that went out before its physics
// step. With push_keep_ms a delivered X stays down until something real ends
// the push: the player, the script, a trick of ours, a physics step off the
// ground, or a live state that shows another phase. A part that reads zero
// shows nothing. The next physics step settles it, 33 ms later at most.
struct KeptPush {
    std::uint64_t until{},owner_generation{};
    bool shows_push(const control_observer::ControlFrames& seen) const noexcept {
        const auto& f=seen.binding;
        if(!f.valid || f.owner_generation!=owner_generation || f.airborne || f.rail_family)return false;
        auto support=push_contact;
        if(!support.poll(seen.checked_at,true,f.state,f.mode,f.contacts,(f.stance_and_push&0x40u)!=0,false,push_recovery()))return false;
        const auto& live=seen.live;
        const auto wheels=live.words[1]&0xc000u;
        const bool pushes=((f.stance_and_push|live.words[0])&0x40u) || (push_native_at && seen.checked_at>=push_native_at &&
            seen.checked_at-push_native_at<=push_recovery());
        return live.valid && (!live.state || live.state==100) && live.crouch_mode==1 &&
            (!wheels || wheels==0xc000u || wheels==f.contacts || pushes);
    }
} kept_push;
void reset_push() noexcept {
    push_transition={};kept_push={};
    push_contact.reset();push_until=push_delivered_at=push_native_at=push_handoff_at=0;
    push_asked_at=push_began_at=push_feet_since=0;push_in_game=false;
    push_delivered=push_handoff=push_started=push_cleared=false;
}
skater_actions::StickTickClock gesture_clock;
skater_actions::StickPlayback gesture_playback;
std::uint64_t gesture_tick{},gesture_step{},gesture_setup_step{},physical_at{};
bool gesture_setup_delivered{},gesture_observation_current{};
// The stick showing a crouch is not the game taking it. Right after a landing
// that can be 260 ms later, and a flick before then is lost: AC286 lost six
// quick taps of fifteen. So the flick waits for the game's own sign.
struct CrouchTaken {
    // The shortest crouch that jumped lasted three steps. A crouch taken at once
    // has had those by the time the setup's own steps are over.
    static constexpr unsigned enough=3;
    // From the setup, the release or the last step that showed it. No jump came
    // without it, so the press then ends: a pop much later is not wanted.
    static constexpr std::uint64_t limit_ms=450;
    // Five steps of 33 ms give a weaker Ollie, whose launch the game itself ends
    // 0.27 s after the takeoff; six give the full one (60 recorded jumps with A
    // held about 0.2 s, half of them weak). A crouch let go just short of that
    // gets the rest. A quick tap keeps its low hop.
    static constexpr float full_seconds=.19f,near_seconds=.125f;
    bool readable{},near_full{};
    unsigned steps{};
    float seconds{},lasted{}; // Now, and what the last one came to.
    std::uint64_t since{},flicked_at{};
} crouch_taken;
// The board's own height, for the time an Ollie has left.
struct OwnAir {
    bool ground_known{},known{};
    float ground{},height{},rise{};
} own_air_height;
// The game's flick in the air turns the board within about 0.65 s of the press.
// AC329 pack5 and AC331 pack8 had 0.59 s left and fell. Below the ground it left
// the board is on a longer way down, whose end is not known here.
bool air_flick_lands(float spare=0) noexcept {
    constexpr float flick=.7f,gravity=9.81f,below=-.3f;
    const auto& air=own_air_height;
    if(!air.ground_known || !air.known)return true;
    const float above=air.height-air.ground;
    if(above<below)return true;
    return air.rise+std::sqrt(std::max(0.f,air.rise*air.rise+2*gravity*above))>=(flick+spare)*gravity;
}
// A short crouch gives 0.5 m and 0.62 s of air. A full Ollie has 0.65 m or more.
bool low_jump() noexcept {
    constexpr float highest=.58f,gravity=9.81f,below=-.3f;
    const auto& air=own_air_height;
    if(!air.ground_known || !air.known)return false;
    const float above=air.height-air.ground,risen=std::max(0.f,air.rise);
    return above>=below && above+risen*risen/(2*gravity)<highest;
}
// A flip its launch takes is done about 0.3 s after the press. A full Ollie has that
// much air for as long as its launch is held. In a low one a press near the top
// would still be turning at the landing.
bool launch_flip_lands() noexcept {
    constexpr float needed=.25f,gravity=9.81f; // The landing comes 0.05 s later than this reckons.
    if(!low_jump())return true;
    const auto& air=own_air_height;
    const float above=air.height-air.ground;
    return air.rise+std::sqrt(std::max(0.f,air.rise*air.rise+2*gravity*above))>=needed*gravity;
}
struct PendingDecision {
    bool active{},acknowledged{},release_delivered{};
    std::uint32_t controls{};
    std::uint64_t dependency{},through{},valid_until{};
    std::uint64_t asked_at{}; // A press that waited is asked about later than it was made.
} pending_decision;
std::array<std::uint64_t,18> control_versions{};
skater_control::Owner key(const NoBailSkater& value) noexcept;
// The press that last planted the rider on a wall, and what became of that hold.
// A trick pressed in those 160 ms is for the flight after them. Before, its button
// alone ended the hold half way, and the rider fell (AC358 and AC359, 3 of 3).
struct ContactHold {
    static constexpr std::uint64_t settle_ms=150; // For the finished plant to be read.
    std::uint64_t sequence{};
    prepared_contact_motion::Receipt read() const noexcept {
        if(!sequence || !program)return {};
        return prepared_contact_motion::receipt({session,physics_history.tail_cursor().epoch,rider_generation,
            program->definition.controller,key(rider)},sequence);
    }
    bool holding() const noexcept {return read().state==prepared_contact_motion::Receipt::State::holding;}
    // When the wait of a press made during the hold begins. 0 for any other press.
    std::uint64_t ended_over(std::uint64_t at) const noexcept {
        const auto seen=read();
        return seen.state==prepared_contact_motion::Receipt::State::released && seen.started_at<=at && at<=seen.finished_at?
            seen.finished_at:0;
    }
} contact_hold;
// A press is one request. The read which first sees it can fall between two
// published steps, or a moment before the game can take the trick. It used to
// be judged once, there, and was gone. Keep the newest press of each kind and
// judge it again on every matched read, by the same checks as a new press,
// until it is accepted, too old, or something newer has replaced it. The
// program says how long; see PressWaitPolicy.
struct WaitingPress {
    enum Kind : unsigned { jump, flip, grab, manual, kinds };
    Event press{};
    Event first{}; // The throw before it, for a Manual.
    std::uint64_t flight{},owner_generation{}; // The flight a flip or grab is for.
    std::uint64_t ground_ms{}; // How long it may wait for that flight to begin.
    bool balanced{}; // A jump held in a Manual. It counts from its release.
};
std::array<WaitingPress,WaitingPress::kinds> waiting_presses{};
// A Manual flicked during a Revert belongs to that turn. When the board leaves the
// ground before the turn is over, the flick goes along as one made in the air, but
// only for 0.7 s: after a long flight nobody expects it any more.
struct TurnFlick {
    static constexpr std::uint64_t limit_ms=700;
    WaitingPress manual{};
    bool asked{}; // In the air, for the landing.
} turn_flick;
// A Revert taken at a landing, and a bump throws the board up before the game has begun
// to turn it. AC491: RT was in time, and there was no Revert. The same press turns him
// when the wheels are back, also after a second hop, for 0.7 s from the press.
struct KnockedTurn {
    static constexpr std::uint64_t limit_ms=700;
    SupportTurnRequest request{};
    std::uint64_t at{},owner_generation{},episode{},step{};
} knocked_turn;
std::uint64_t waiting_cursor{},accepted_press{};
// The last published step when an unmatched press was read. It becomes the
// origin of that press once a later read matches the same rider and flight.
struct LateOrigin {
    static constexpr std::uint64_t limit_ms=150;
    std::uint64_t sequence{};
    skater_control::Frame frame{};
};
std::array<LateOrigin,18> late_origins{};
// A kick of the push can start in the very step that a jump is let go. The
// game drops the jump then, so the same press asks once more after the kick.
struct PushedJump {
    static constexpr std::uint64_t limit_ms=700; // From the release. A kick takes about 300.
    // The kick has to start with the release. A later one is a push of its own.
    static constexpr std::uint64_t onset_steps=3;
    Event press{};
    std::uint64_t release_step{};
    bool pushed{},again{};
} pushed_jump;
// A flip asked of the jump's launch. The launch can end before it takes it.
struct LaunchFlip {
    static constexpr std::uint64_t answer_ms=100; // Three steps. It answers in one or two.
    Event press{};
    int id{};
    bool nollie{};
    std::uint32_t conflicts{};
    std::uint64_t asked_at{};
    bool written{};
} launch_flip;
// The flight whose launch was last asked for a flip, and by which ticket.
struct AskedFlip {
    std::uint64_t serial{},episode{},owner_generation{};
} asked_flip;
// In some Ollies the game drops the launch itself, held or not. It shows trick 0
// for one step then, before any flip was asked for. In six of six Deck flips
// after that the launch never answered, and it was in none of the ten jumps whose
// launch took one, so the flip goes to the gesture in the air at once.
skater_control::Frame launch_dropped{};
std::uint64_t launch_ticket{}; // The last request before this jump.
bool selected_launch(Action action) noexcept {return action==Action::select_held;}
bool held_action(Action action) noexcept {return selected_launch(action) || action==Action::ollie || action==Action::nollie;}
unsigned channel(input::ControlToken token) noexcept {
    if(token.source==input::ControlSource::buttons && token.code>=0 && token.code<16)return static_cast<unsigned>(token.code);
    if(token.source==input::ControlSource::triggers && token.code>=0 && token.code<2)return static_cast<unsigned>(token.code+16);
    return 18;
}
bool decision_current(std::uint64_t now) noexcept {
    if(!pending_decision.active)return true;
    const auto at=progress.gesture.release_sequence?progress.gesture.released_at:now;
    return pending_decision.acknowledged && pending_decision.through>=pending_decision.dependency &&
        (!pending_decision.valid_until || at<pending_decision.valid_until);
}
input::ControlToken gesture_control{};
skater_control::Frame gesture_origin{},launch_frame{};
bool launch_live{},launch_release_sent{},launch_jump_observed{},air_gesture{};
std::uint32_t air_gesture_conflicts{};
skater_control::RailPopReleaseProof<skater_control::RailObservation> rail_release;
bool rail_ready(const skater_control::Frame& value) noexcept {
    return skater_control::rail_pop_input_ready(skater_control::RailObservation::from_frame(value),value.sampled_at);
}
bool rail_continues(const skater_control::Frame& before,const skater_control::Frame& current) noexcept {
    return current.owner==before.owner && skater_control::rail_pop_followup_continues(
        skater_control::RailObservation::from_frame(current),
        skater_control::RailObservation::from_frame(before),current.sampled_at);
}
bool retired_rail_live() noexcept {
    const auto& current=captured.origin;
    if(!retired_rail_controls || !progress.gesture.release_sequence || !current.valid || !current.airborne ||
       current.rail_family || current.owner!=gesture_origin.owner ||
       current.owner_generation!=gesture_origin.owner_generation || !gesture_origin.rail_family ||
       current.airborne_episode!=gesture_origin.airborne_episode+1 || current.air_departure!=gesture_origin.air_departure)return false;
    return (launch_live && launch_release_sent && launch_jump_observed && current.physics_step==launch_frame.physics_step) ||
        (grab_input.active && same_grab_flight(grab_input.origin,current));
}
bool launch_action(Action action) noexcept {return action==Action::ollie || action==Action::nollie;}
bool ground_setup(const skater_control::Frame& value) noexcept {
    return value.valid && !value.airborne && !value.rail_family &&
        (value.state==100 || value.state==103) && value.mode<=1 &&
        value.contacts==0xc000u && !(value.stance_and_push&0x40u);
}
bool held_stance(const skater_control::Frame& value,bool historical=false) noexcept {
    if(value.stance_and_push==gesture_origin.stance_and_push)
        return historical || !push_handoff || !push_cleared || !(value.stance_and_push&0x40u);
    if(!push_handoff || (value.stance_and_push^gesture_origin.stance_and_push)!=0x40u)return false;
    if(gesture_origin.stance_and_push&0x40u)return true;
    // The push sent just before this press can start after it. It is still that
    // one push: it starts on the ground, soon after the press, and ends once.
    if(push_started)return historical || !push_cleared;
    return !value.airborne && value.sampled_at>=push_handoff_at && (push_due(value.sampled_at) ||
        value.sampled_at-push_handoff_at<=skater_control::NativePushContact::recovery_ms);
}
// The board is being lifted over a low step, or has just come over one (step_up.h).
// A jump held on the way goes on: the wheels are free only because of the lift, and
// the game may call that its own hop (605) or a flight. Its release waits for them.
std::uint64_t step_over_until{};
bool step_lifting{}; // From its first write to its last.
constexpr std::uint64_t step_over_ms=150;
bool over_step(const skater_control::Frame& value) noexcept {
    return step_over_until && value.valid && value.sampled_at<=step_over_until && !value.rail_family &&
        !gesture_origin.rail_family && !air_gesture && !launch_release_sent && value.mode<=2 &&
        value.owner==gesture_origin.owner && value.owner_generation==gesture_origin.owner_generation &&
        (!value.flip_known || value.flip_id==-1) &&
        (value.state==100 || value.state==103 || value.state==605 || value.state==200 || value.state==201);
}
bool held_ground(const skater_control::Frame& value) noexcept {
    if(over_step(value))return true;
    if(gesture_origin.rail_family && rail_ready(value))return true;
    if(ground_setup(value))return true;
    if(balance_handoff && value.valid && !value.airborne && !value.rail_family &&
       (value.state==100 || value.state==103) && value.mode<=1 && !(value.stance_and_push&0x40u) &&
       value.contacts==gesture_origin.contacts)return true;
    return push_handoff && value.valid && !value.airborne && !value.rail_family &&
        (value.state==100 || value.state==103) && value.mode<=1 &&
        value.sampled_at>=push_handoff_at && value.sampled_at-push_handoff_at<=skater_control::NativePushContact::recovery_ms &&
        (value.contacts==0xc000u || value.contacts==0x4000u || value.contacts==0x8000u);
}
// A bump lifts a truck for a step or two. The jump being held is still set up.
bool held_truck(const skater_control::Frame& value) noexcept {
    return jumps_wait() && !gesture_origin.rail_family && value.valid && !value.airborne && !value.rail_family &&
        (value.state==100 || value.state==101 || value.state==103) && value.mode<=1 && !(value.stance_and_push&0x40u) &&
        (value.contacts==0x4000u || value.contacts==0x8000u) && value.airborne_episode==gesture_origin.airborne_episode;
}
// The game can turn the stance bit round while it takes the crouch, for one after
// a landing out of a turn. AC326 did 28 to 61 ms after two presses: letting go of
// the stick there left a small hop with the button still down. The crouch is the
// same one, so the held gesture goes on, mirrored for the other stance. In four
// older recordings the turn came 26 to 166 ms after the button was let go. Each of
// those flicks was lost and the board just rolled on, so the setup and the flick
// are then given once more for the new stance.
void follow_stance(const skater_control::Frame& value) noexcept {
    constexpr std::uint32_t turned=game::build::v20260929::launches::stance_switch_mask;
    if(!((value.stance_and_push^gesture_origin.stance_and_push)&turned) || !jumps_wait() || !program->gestures ||
       !launch_live || air_gesture || gesture_origin.rail_family || gesture_origin.airborne ||
       value.owner!=gesture_origin.owner || value.owner_generation!=gesture_origin.owner_generation ||
       value.airborne_episode!=gesture_origin.airborne_episode || (!held_ground(value) && !held_truck(value)))return;
    const bool again=launch_release_sent;
    if(again?launch_jump_observed || !value.flip_known || value.flip_id!=-1 || value.state!=100 ||
             value.sampled_at<progress.gesture.released_at || value.sampled_at-progress.gesture.released_at>250 :
             !gesture_playback.busy())return;
    for(const auto& recipe:program->gestures->prepared) {
        if(recipe.native_id!=progress.gesture.native_id || recipe.nollie!=(recipe.native_id==16) ||
           recipe.context!=skater_actions::NativeGestureContext::ground)continue;
        skater_actions::StickPlayback replacement;
        if(!replacement.start(recipe.steps,gesture_tick,true,!(value.stance_and_push&turned)))continue;
        gesture_playback=replacement;gesture_origin.stance_and_push^=turned;
        if(again) {
            launch_frame=value;launch_release_sent=gesture_setup_delivered=false;crouch_taken={};
            if(pending_decision.active)pending_decision.release_delivered=false;
            progress.gesture.phase=GestureDelivery::Phase::releasing;
        } else {
            // The game starts its crouch over for the new stance. A flick two steps
            // after the turn was lost twice (AC495), so it waits as for a new crouch.
            // The time already crouched still counts towards a full Ollie.
            crouch_taken.steps=0;
        }
        return;
    }
}
// A jump out of a Manual or off a rail never shows the sign, and what a Nollie
// shows is not known. Those keep the counted steps.
bool crouch_awaited(bool pushing) noexcept {
    if(!jumps_wait() || progress.gesture.native_id!=1 || gesture_origin.rail_family || balance_handoff || !crouch_taken.readable ||
       captured_binding.contacts!=0xc000u)return false;
    if(pushing)crouch_taken.since=physical_at;
    if(crouch_taken.steps<CrouchTaken::enough)return true;
    // Only while the game still shows the crouch: at the end of a ramp it goes at once.
    if(!program->definition.press_wait->launch_ms)return false;
    if(progress.gesture.release_sequence && !crouch_taken.near_full)
        crouch_taken.near_full=crouch_taken.seconds>=CrouchTaken::near_seconds;
    return crouch_taken.near_full && crouch_taken.seconds<CrouchTaken::full_seconds;
}
// The rail has run out from under a jump set up on it. The game still pops
// while the board rolls off its end, for about 100 ms: AC282 let the stick go
// up to 48 ms in and rose as high as from the rail. Once the board is in the
// air it plays the trick without leaving the ground.
bool ended_rail(const skater_control::Frame& value) noexcept {
    return jumps_wait() && gesture_origin.rail_family && gesture_setup_delivered &&
        value.valid && value.state==701 && !value.rail_family && !value.airborne && value.mode<=1 &&
        value.flip_known && value.flip_id==-1 && value.owner==gesture_origin.owner &&
        value.owner_generation==gesture_origin.owner_generation &&
        value.airborne_episode==gesture_origin.airborne_episode;
}
bool same_air_action(const skater_control::Frame& origin,const skater_control::Frame& current,
        bool retired_selection=false) noexcept {
    return origin.valid && current.valid && origin.airborne && current.airborne && origin.owner==current.owner &&
        origin.owner_generation==current.owner_generation && origin.airborne_episode &&
        origin.airborne_episode==current.airborne_episode && origin.air_departure==current.air_departure &&
        origin.action_generation==current.action_generation && origin.mode_generation==current.mode_generation &&
        origin.stance_and_push==current.stance_and_push && origin.flip_id==current.flip_id &&
        origin.selection_object==current.selection_object && current.flip_known &&
        (current.flip_id==1 || current.flip_id==16 || (retired_selection && current.flip_id==-1));
}
// A flip may still be recognised until the longest declared flip window after
// the release. Allow a few more polls for that request to reach the actor.
std::uint64_t rail_launch_until() noexcept {
    std::uint64_t window{};
    for(const auto& rule:program->definition.rules)
        if(!rule.after_release && flip_identity(rule.action))window=std::max<std::uint64_t>(window,rule.pattern.window_ms);
    return window?progress.gesture.released_at+std::min<std::uint64_t>(window,500)+50:0;
}
// The game ends an Ollie's launch about 0.11 s after the takeoff, long before
// the board stops rising. A flip pressed in between was asked for and never came
// (AC325, 2 of 5 Kickflips). The game's gesture in the air is no way out there:
// it needs 0.55 s, and an Ollie has less left. A flip of the launch turns in
// 0.3 s, so the hold goes on past the top until about that long before a flat
// landing. AC326 pressed X at the top, got the gesture and fell on the landing.
// A move that steers this flight starts where the launch has ended, so it ends
// the hold.
constexpr float launch_slowest=-1.5f;
std::uint64_t ground_launch_until(const skater_control::Frame& current) noexcept {
    const auto& wait=program->definition.press_wait;
    const auto id=progress.gesture.native_id;
    if(!wait || !wait->launch_ms || (id!=1 && id!=16) ||
       (air_receipt.state==AirMotionReceipt::State::submitted && same_transfer(air_receipt.frame,current)))return 0;
    const auto& rules=program->definition.rules;
    return std::any_of(rules.begin(),rules.end(),[](const Rule& rule){return !rule.after_release && flip_identity(rule.action);})?
        progress.gesture.released_at+wait->launch_ms:0;
}
// The ground or rail went away under a held jump button before it was let go.
// The skater stays ready, so the same press sets up again on the next ground.
void carry_jump(const skater_control::Frame& current) noexcept {
    if(!jumps_wait() || !current.valid ||
       !current.airborne || air_gesture || progress.gesture.release_sequence || !progress.gesture.press_sequence ||
       (current.flip_known && current.flip_id!=-1))return;
    const auto control=channel(gesture_control);
    if(control>=16)return;
    const auto& held=presses.get(control);
    if(held.press.sequence!=progress.gesture.press_sequence || held.released)return;
    waiting_presses[WaitingPress::jump]={held.press,{},current.airborne_episode,current.owner_generation,
        program->definition.press_wait->jump_ms};
    accepted_press=0; // It is to be accepted once more.
}
void cancel_gesture() noexcept {
    actor::release_launch(session);
    push_handoff=push_started=push_cleared=balance_handoff=false;
    rail_release.reset();
    gesture_playback.cancel();pending_decision={};launch_live=launch_release_sent=launch_jump_observed=air_gesture=false;air_gesture_conflicts=0;
    if(progress.gesture.phase==GestureDelivery::Phase::holding ||
       progress.gesture.phase==GestureDelivery::Phase::releasing ||
       progress.gesture.phase==GestureDelivery::Phase::awaiting ||
       progress.gesture.phase==GestureDelivery::Phase::unsupported)
        progress.gesture.phase=GestureDelivery::Phase::cancelled;
}

skater_control::Owner key(const NoBailSkater& value) noexcept {
    return {value.base,value.entity,value.core,value.context,value.rig};
}
control_observer::ControlFrames frame(std::uint64_t now,NoBailSkater& owner) noexcept {
    const char* refusal{};
    const auto sample=control_observer::sample(owner,&refusal);
    auto result=control_observer::control_frames(now,owner,sample);
    if(!sample.valid && refusal)result.refusal=refusal;
    return result;
}
std::int32_t retired_native_pop(const skater_control::Frame& original,
        const NoBailSkater& owner,std::uint64_t now) noexcept {
    if(!original.valid || !original.airborne || !original.flip_known || original.flip_id!=-1)return -1;
    const auto native=actor::observed_trick(owner);
    if(!native || (*native!=1 && *native!=16))return -1;
    NoBailSkater after{};
    const auto checked=frame(now,after);
    // Selection retirement is not proof of a jump. Bind the authenticated
    // native actor read to the unchanged original physics/action publication.
    if(after!=owner || checked.action!=original)return -1;
    return *native;
}
// Correlation can lag a controller packet by one or more reads. Preserve
// packet identity separately from the last fully corroborated Y sample.
bool fresh_authorization(std::uint64_t trusted_at,std::uint64_t now) noexcept {
    return trusted_at && now>=trusted_at && now-trusted_at<input::PadOutputs::lifetime_ms;
}
// Serialized writers publish into the inactive slot. Physics never waits
// on the input or pad mutex. Atomic fields keep a lapped reader race-free,
// and the revision checks keep one owner's edge out of another's result.
struct RailEntryPublication {
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    static_assert(std::atomic<RailEntryDecision>::is_always_lock_free);
    struct Slot {
        std::atomic<std::uint64_t> lease{},sampled_at{},base{},entity{},core{},context{},rig{};
        std::atomic<std::uint64_t> controller{},program_id{},generation{},sequence{},poll{},trusted{},step{},state{};
        std::atomic<RailEntryDecision> decision{RailEntryDecision::stock};
        std::atomic<std::uint64_t> unassisted_epoch{};
    };
    std::array<Slot,2> slots{};
    std::atomic<std::uint64_t> revision{};

    void publish(const RailEntrySnapshot& value,const NoBailSkater& owner,
                 std::uint64_t lease,std::uint64_t sampled_at,std::uint64_t trusted_at) noexcept {
        const auto next=revision.load()+1;
        auto& s=slots[next&1u];
        s.lease=lease;s.sampled_at=sampled_at;s.trusted=trusted_at;
        s.base=owner.base;s.entity=owner.entity;s.core=owner.core;s.context=owner.context;s.rig=owner.rig;
        s.controller=value.controller;s.program_id=value.session;s.generation=value.owner_generation;
        s.sequence=value.sequence;s.poll=value.at;s.step=value.step;s.state=value.state;s.decision=value.decision;
        s.unassisted_epoch=value.unassisted_launch ? value.unassisted_epoch : 0;
        revision=next;
    }
    RailEntrySnapshot read(const NoBailSkater& owner,std::uint64_t now) const noexcept {
        for(unsigned attempt=0;attempt<2;++attempt) {
            const auto start=revision.load();
            const auto& s=slots[start&1u];
            RailEntrySnapshot result{s.decision.load(),static_cast<unsigned>(s.controller.load()),
                s.program_id.load(),s.generation.load(),s.sequence.load(),s.poll.load(),s.step.load(),
                static_cast<unsigned>(s.state.load()),false,s.unassisted_epoch.load()};
            const NoBailSkater actual{s.base.load(),s.entity.load(),s.core.load(),s.context.load(),s.rig.load()};
            const auto lease=s.lease.load(),sampled_at=s.sampled_at.load(),trusted_at=s.trusted.load();
            if(start!=revision.load())continue;
            if(result.decision==RailEntryDecision::stock)return {RailEntryDecision::stock};
            if(owner!=actual || !result.owner_generation || !result.session ||
               !input::pad_outputs().current_reservation(result.controller,lease))return {};
            if(!result.step || !sampled_at || now<sampled_at || now-sampled_at>150)return {};
            if(!result.at || now<result.at || now-result.at>=input::PadOutputs::lifetime_ms ||
               (result.decision==RailEntryDecision::allow && !fresh_authorization(trusted_at,now)))
                result.decision=RailEntryDecision::unknown;
            if(result.decision!=RailEntryDecision::deny || !fresh_authorization(trusted_at,now))
                result.unassisted_epoch=0;
            result.unassisted_launch=result.unassisted_epoch!=0;
            return result;
        }
        return {};
    }
} entry_publication;
struct RailEntryIntent {
    // This input remains untrusted during an import. Only a fully correlated
    // poll on the immediately following supported step can restore the press.
    skater_control::Frame landing_from{};
    skater_control::Frame trusted_frame{},suspended_air{},suspended_manual{},paused_air{};
    // A poll during takeoff often reads the next native phase before its
    // step is published. Follow every published step from the last matched
    // one, so the held press can wait with permission unknown.
    skater_control::Frame departing{};
    std::uint64_t departing_step{}; // Step of the last early read, zero while permitted.
    skater_control::Frame pressed{}; // Published step of a press made on an early read.
    std::uint64_t spent{}; // The press that already caught a rail or was used on a Manual.
    bool tapped{}; // The published press is one that was let go a moment ago.
    std::uint64_t aimed{}; // The press that has him on his way to a rail. Let go, it lasts until he is there.
    static bool riding(unsigned state) noexcept {return state==100 || state==101;}
    // Most takeoffs pass through 200 before 201. Both are off the ground.
    static bool rising(unsigned state) noexcept {return state==200 || state==201;}
    // A flip may start or be under way. It is part of the same takeoff.
    static bool departs(const skater_control::Frame& f) noexcept {
        return f.valid && !f.rail_family && f.flip_known &&
            f.selection_generation && f.selection_object && !(f.stance_and_push&0x40u) &&
            ((!f.airborne && (riding(f.state) || f.state==103) && f.mode<2) ||
             (f.airborne && !f.contacts && (f.state==200?f.mode<3:f.state==201 && f.mode<2)));
    }
    static bool next_departure(const skater_control::Frame& a,const skater_control::Frame& f) noexcept {
        const auto phase=[](const skater_control::Frame& v){return riding(v.state)?0:v.state==103?1:v.state==200?2:3;};
        if(!a.valid || !a.flip_known || !f.valid || f.rail_family || f.airborne!=rising(f.state) || (f.airborne && f.contacts) ||
           (!riding(f.state) && f.state!=103 && !rising(f.state)) || phase(f)<phase(a) || f.mode>2 ||
           (f.mode==2 && !f.airborne) || !f.flip_known)return false;
        const bool state=f.state!=a.state,mode=f.mode!=a.mode,flip=f.flip_id!=a.flip_id;
        return f.owner==a.owner && f.owner_generation==a.owner_generation && f.stance_and_push==a.stance_and_push &&
            f.selection_generation==a.selection_generation && f.selection_object==a.selection_object &&
            f.physics_step>a.physics_step && f.physics_step-a.physics_step==1 && f.sampled_at>=a.sampled_at &&
            f.action_generation==a.action_generation+(state || flip) &&
            f.mode_generation==a.mode_generation+mode &&
            f.contact_generation==a.contact_generation+(state || mode || f.contacts!=a.contacts) &&
            // An idle flight keeps its wait from 200/2 into 201/2.
            f.flip_wait_generation==a.flip_wait_generation+((state || mode || flip) && !(a.airborne && a.mode==2 && f.mode==2)) &&
            f.airborne_episode==a.airborne_episode+(f.airborne && !a.airborne) && f.air_departure==a.air_departure;
    }
    // The live read may only differ by takeoff phase. It never grants entry.
    static bool leads_departure(const control_observer::ControlFrames& seen,std::uint64_t trusted,std::uint64_t now) noexcept {
        using C=skater_control::Correlation;
        const auto& live=seen.live;
        constexpr unsigned permitted=C::state_changed|C::mode_changed|C::contacts_changed;
        return !seen.action.valid && live.valid && seen.correlation.observed==seen.binding &&
            seen.correlation.mismatches && !(seen.correlation.mismatches&~permitted) &&
            (!live.state || riding(live.state) || live.state==103 || rising(live.state)) && live.crouch_mode<3 &&
            seen.checked_at>=now && fresh_authorization(trusted,seen.checked_at);
    }
    // An already supported Manual may keep its existing pressure when the
    // live selector alone reads zero. Never publish an allow from this read.
    static bool blank_selector(const control_observer::ControlFrames& seen) noexcept {
        using C=skater_control::Correlation;
        const auto& live=seen.live;
        return !seen.action.valid && live.valid && seen.correlation.observed==seen.binding &&
            ((live.state==0 && seen.correlation.mismatches==C::state_changed) ||
             (live.crouch_mode==0 && seen.correlation.mismatches==C::mode_changed));
    }
    bool next_manual(const skater_control::Frame& f) const noexcept {
        auto prior=suspended_manual;
        if(!prior.valid || f.physics_step<=prior.physics_step || f.physics_step-prior.physics_step!=1 ||
           f.sampled_at<prior.sampled_at)return false;
        // All identities, revisions, selectors, support and flight must match.
        prior.physics_step=f.physics_step;prior.sampled_at=f.sampled_at;prior.physics_seconds=f.physics_seconds;
        return prior==f;
    }
    static bool supported_y(const skater_control::Frame& f,std::uint64_t now) noexcept {
        if(!balance || !balance_until || now>=balance_until || !balance->supported(f,now) ||
           !actor::permits_gesture(session,rider) || !balance->established() ||
           f.contacts!=0x4000u || !f.flip_known || f.flip_id!=-1 ||
           !f.selection_generation || balance->switching() || !captured.known || captured.pad.buttons!=0x8000u ||
           captured.pad.left_trigger || captured.pad.right_trigger || !captured.controls.available ||
           captured.controls.direction || captured.controls.triggers || captured.controls.buttons!=0x8000u)return false;
        const auto receipt=balance->receipt(now);
        const auto& terminal=presses.get(15);
        return !terminal.owner && !terminal.released && terminal.press.balance_episode &&
            terminal.press.balance_episode==receipt.episode && receipt.holding && !receipt.releasing;
    }
    // A transient selector or wheel import can invalidate an action even
    // though the next original physics step still reports the same flight.
    // Keep the physical hold separate from permission to acquire a rail.
    static bool adjacent_air(const skater_control::Frame& a,const skater_control::Frame& b) noexcept {
        return same_grab_flight(a,b) && a.state==201 && b.state==201 && a.mode==2 && b.mode==2 &&
            !a.contacts && !b.contacts && b.physics_step>a.physics_step && b.physics_step-a.physics_step==1 &&
            b.sampled_at>=a.sampled_at && a.contact_generation==b.contact_generation &&
            a.mode_generation==b.mode_generation && a.action_generation==b.action_generation &&
            a.selection_generation==b.selection_generation && a.selection_object==b.selection_object;
    }
    // Any other unmatched read in the air only pauses the held press. AC279
    // spinelink3 lost its Y for good halfway through the jump. Grant nothing
    // until a read matches again, still in the flight of the last matched one.
    static bool same_air(const skater_control::Frame& a,const skater_control::Frame& f) noexcept {
        return a.valid && f.valid && same_grab_flight(a,f) && a.state==201 && f.state==201 && a.mode==2 && f.mode==2 &&
            !a.contacts && !f.contacts && !a.rail_family && !f.rail_family && a.contact_generation==f.contact_generation &&
            a.mode_generation==f.mode_generation && a.action_generation==f.action_generation &&
            a.selection_generation==f.selection_generation && a.selection_object==f.selection_object &&
            f.physics_step>=a.physics_step && f.sampled_at>=a.sampled_at;
    }
    static bool transient_air(const control_observer::ControlFrames& seen) noexcept {
        using C=skater_control::Correlation;
        const auto& f=seen.binding;
        const auto& live=seen.live;
        constexpr unsigned permitted=C::state_changed|C::mode_changed|C::contacts_changed;
        return !seen.action.valid && f.valid && f.airborne && f.state==201 && f.mode==2 && !f.contacts &&
            live.valid && (live.state==0 || live.state==100 || live.state==201) &&
            (live.crouch_mode==1 || live.crouch_mode==2) && seen.correlation.observed==f &&
            seen.correlation.mismatches && !(seen.correlation.mismatches&~permitted);
    }
    std::uint64_t trusted_at{};
    static bool importing(const control_observer::ControlFrames& seen) noexcept {
        using C=skater_control::Correlation;
        const auto& f=seen.binding;
        const auto& live=seen.live;
        const auto changed=C::mode_changed|C::contacts_changed;
        return !seen.action.valid && live.valid && seen.correlation.observed==f &&
            f.state==201 && f.airborne && f.mode==2 && !f.contacts && live.crouch_mode==1 &&
            (live.words[1]&0xc000u)!=0 &&
            ((live.state==201 && seen.correlation.mismatches==changed) ||
             (live.state==100 && seen.correlation.mismatches==(changed|C::state_changed)));
    }
    bool landed(const skater_control::Frame& f) const noexcept {
        const auto& prior=landing_from;
        return prior.valid && f.valid && prior.owner==f.owner && prior.owner_generation==f.owner_generation &&
            f.physics_step>prior.physics_step && f.physics_step-prior.physics_step==1 &&
            !f.airborne && f.state==100 && f.mode==1 && f.contacts && f.stance_and_push==prior.stance_and_push &&
            f.contact_generation>prior.contact_generation && f.contact_generation-prior.contact_generation==1 &&
            f.mode_generation>prior.mode_generation && f.mode_generation-prior.mode_generation==1 &&
            f.action_generation>prior.action_generation && f.action_generation-prior.action_generation==1;
    }
    RailEntrySnapshot value;
    std::uint64_t frame_at{};
    std::uint64_t launch_up_at{};
    void publish() const noexcept {
        // Publish the age of the evidence for this decision, independently
        // of the latest physical packet. Never feed Y-up evidence into allow.
        const bool up=value.decision==RailEntryDecision::deny && value.unassisted_launch;
        entry_publication.publish(value,rider,reservation,frame_at,up?launch_up_at:trusted_at);
    }
    void reset() noexcept {
        *this={};
        entry_publication.publish({RailEntryDecision::stock},{},0,0,0);
    }
    void start(const skater_control::Frame& f) noexcept {
        if(!program->definition.rail_entry){reset();return;}
        landing_from={};trusted_frame={};suspended_air={};suspended_manual={};paused_air={};departing={};departing_step=0;pressed={};trusted_at=0;
        value={RailEntryDecision::unknown,program->definition.controller,session,rider_generation,0,0,f.physics_step,f.state};
        frame_at=f.sampled_at;publish();
    }
    static bool approach(const skater_control::Frame& f) noexcept {
        if(!f.valid || f.rail_family || reserved_turn.sequence ||
           (balance && (balance->support_turn_active() || balance->balance_turn_active())))return false;
        return f.airborne ? f.state==200 || f.state==201 : f.state==100 || f.state==101 || f.state==103;
    }
    void observe(const skater_control::Frame& f) noexcept {
        if(!program->definition.rail_entry || f.physics_step<value.step)return;
        if(value.step!=f.physics_step || value.state!=f.state || frame_at!=f.sampled_at)
            value.unassisted_launch=false;
        // Once attached, this held press is spent. Its release cannot
        // detach a grind, and a later pop out cannot recycle it.
        const bool departed=departing.valid && next_departure(departing,f);
        if(f.valid && f.rail_family && value.sequence)spent=value.sequence;
        if(!approach(f) || (departing_step && f!=departing && !departed) ||
           (suspended_manual.valid && f!=suspended_manual && !next_manual(f)) ||
           ((landing_from.valid || suspended_air.valid) &&
           f!=landing_from && f!=suspended_air && !landed(f) && !adjacent_air(suspended_air,f) &&
           // Several steps can pass between two polls. None may be missing.
           !(same_air(paused_air,f) && f.physics_step-value.step<=1))) {
            landing_from={};suspended_air={};suspended_manual={};paused_air={};departing={};departing_step=0;
            value.unassisted_launch=false;
            value.decision=RailEntryDecision::deny;
            if(tapped){value.sequence=0;tapped=false;}
        } else if(departed)departing=f;
        else if(f!=departing)departing={};
        value.step=f.physics_step;value.state=f.state;frame_at=f.sampled_at;publish();
    }
    // A tap in the flight towards a rail. It has to belong to this flight, be
    // unused and have nothing else held or pressed since.
    bool tap(const PressRecord& press,const RailEntryPolicy& policy,const skater_control::Frame& f,
             std::uint64_t now) const noexcept {
        const auto& edge=press.press;const auto& from=edge.origin;
        return policy.tap_ms && press.released && edge.sequence && edge.sequence!=spent && !press.owner &&
            !edge.balance_episode && now>=press.release.at &&
            now-press.release.at<=(aimed==edge.sequence?longest_aim:policy.tap_ms) &&
            f.airborne && !f.contacts && approach(f) && from.valid && !from.rail_family &&
            from.owner==f.owner && from.owner_generation==f.owner_generation &&
            from.air_departure==f.air_departure && from.airborne && from.airborne_episode==f.airborne_episode &&
            !captured.pad.buttons && !captured.controls.triggers && !walk.dismounting() && !walk.output() &&
            !grab_input.active && alone_since(policy.control,edge.at) && latest_press()==edge.sequence && actor::available(session);
    }
    // Two buttons in one read are both the latest.
    static bool alone_since(unsigned own,std::uint64_t at) noexcept {
        for(unsigned control=0;control<18;++control)
            if(control!=own && presses.get(control).press.sequence && presses.get(control).press.at>=at)return false;
        return true;
    }
    static constexpr std::uint64_t longest_aim=1500; // As long as the press itself may steer.
    static std::uint64_t latest_press() noexcept {
        std::uint64_t latest=0;
        for(unsigned control=0;control<18;++control)latest=(std::max)(latest,presses.get(control).press.sequence);
        return latest;
    }
    void capture(const control_observer::ControlFrames& seen,std::uint64_t now,
                 bool first,bool reserved) noexcept {
        const auto& definition=program->definition;
        if(!definition.rail_entry)return;
        const auto& policy=*definition.rail_entry;
        const auto& f=seen.binding;
        const auto& press=presses.get(policy.control);
        const auto& edge=press.press;
        const bool held=!first && edge.sequence==value.sequence && now>=value.at &&
            fresh_authorization(trusted_at,now);
        const bool continuing=held && value.decision==RailEntryDecision::allow;
        const bool correlated=seen.action.valid && seen.action==f;
        const bool manual=held && policy.control==15 && (suspended_manual.valid ||
            (continuing && trusted_frame==f && blank_selector(seen))) && supported_y(f,now);
        const bool pause_manual=manual && trusted_frame==f && (correlated || blank_selector(seen));
        // Only an already permitted press can wait through a takeoff. The
        // deadline stays at its last matched poll. A match on the ambiguous
        // step itself still waits for the next publication.
        const bool leaving=held && !edge.balance_episode && departing.valid &&
            (departing==f || next_departure(departing,f));
        const bool pause_launch=leaving && (
            (departing_step && correlated && f.physics_step==departing_step) ||
            ((departing_step || (continuing &&
              seen.correlation.mismatches!=skater_control::Correlation::contacts_changed)) &&
             leads_departure(seen,trusted_at,now)));
        // The press itself can land on an early read. It gets no permission
        // there and has its own deadline to match the takeoff.
        const bool early_press=first && !correlated && !edge.balance_episode && edge.at==now && !press.owner &&
            departs(f) && leads_departure(seen,now,now);
        if(first)pressed=early_press?f:skater_control::Frame{};
        const auto& origin=edge.origin.valid?edge.origin:pressed;
        const bool confirmed=held && correlated && (
            (leaving && departing_step && f.physics_step>departing_step && f.sampled_at<=now &&
             seen.checked_at>=now && fresh_authorization(trusted_at,seen.checked_at)) ||
            landed(f) || adjacent_air(suspended_air,f) || same_air(paused_air,f) ||
            (manual && next_manual(f)));
        // The button is a hold. While it stays down it may count again once
        // nothing else is held and the reads match, unless it was already used.
        const bool regained=definition.press_wait && !first && correlated && !confirmed && !continuing &&
            edge.sequence && edge.sequence!=spent && !edge.balance_episode && !press.owner && !press.released &&
            now>=edge.at && f.sampled_at<=now;
        // A second poll on the ambiguous step cannot grant permission or
        // advance the clock. An exact launch import still needs a live confirmation.
        const bool pending_air=held && suspended_air.valid && suspended_air==f;
        const bool suspend=(pending_air && (correlated || transient_air(seen))) ||
            (continuing && (trusted_frame==f || adjacent_air(trusted_frame,f)) && transient_air(seen));
        const bool importing_now=held && (continuing || (landing_from.valid && f==landing_from)) &&
            importing(seen);
        const auto air_before=continuing?trusted_frame:paused_air;
        const bool pause_air=held && !correlated && same_air(air_before,f) && seen.live.valid &&
            (!seen.live.state || riding(seen.live.state) || rising(seen.live.state)); // Never past a live rail.
        landing_from={};suspended_air={};suspended_manual={};paused_air={};departing_step=0;
        // Never splice a new correlated packet onto an expired witness. The
        // last physical poll can be newer than the last valid correlation.
        const bool uninterrupted=value.unassisted_launch && fresh_authorization(launch_up_at,now) &&
            value.step==f.physics_step &&
            frame_at==f.sampled_at && value.state==f.state && now>=value.at;
        value.at=now;value.step=f.physics_step;value.state=f.state;frame_at=f.sampled_at;value.sequence=edge.sequence;
        value.decision=RailEntryDecision::deny;
        // The live contact can unload just before the original takeoff
        // publishes. Only retain an already established no-assist decision
        // for the same step. Do not create an action, grant Y or carry it
        // over a down/up edge, a new publication or another mismatch.
        const bool unloading=uninterrupted && fresh_authorization(launch_up_at,now) && !seen.action.valid && seen.live.valid &&
            seen.checked_at==now && seen.correlation.observed==f &&
            seen.correlation.mismatches==skater_control::Correlation::contacts_changed &&
            (f.contacts==0x4000u || f.contacts==0x8000u) && !(seen.live.words[1]&0xc000u) &&
            seen.live.state==103 && seen.live.crouch_mode==f.mode;
        value.unassisted_launch=policy.require_launch_input && !first && !reserved && (correlated || unloading) &&
            captured.known && captured.at==now && !captured.controls.triggers &&
            !(captured.pad.buttons&(1u<<policy.control)) &&
            f.state==103 && approach(f);
        // Repeated up polls are harmless. A down/up pair, even in a single
        // millisecond, cannot be mistaken for an uninterrupted release.
        if(!value.unassisted_launch)launch_up_at=0;
        else if(correlated)launch_up_at=now;
        if(value.unassisted_launch && !uninterrupted)
            value.unassisted_epoch=entry_publication.revision.load()+1;
        // A live truck change cannot invent a button edge or extend a
        // released one. It need not retire a still-held proven approach.
        const bool contact_only=continuing && !seen.action.valid && seen.live.valid &&
            seen.correlation.mismatches==skater_control::Correlation::contacts_changed &&
            seen.correlation.observed==f;
        tapped=false;
        if(!(captured.pad.buttons&(1u<<policy.control))) {
            value.sequence=0;
            // Without a matched read this one says nothing. The next may.
            if(correlated && !reserved && captured.known && captured.at==now && tap(press,policy,f,now)) {
                tapped=true;value.sequence=edge.sequence;trusted_at=now;
                value.decision=RailEntryDecision::allow;
            }
        } else if(!correlated && !contact_only && !importing_now && !suspend && !pause_manual && !pause_launch && !early_press) {
            value.decision=RailEntryDecision::unknown;
            if(pause_air)paused_air=air_before;
        } else if((first || continuing || confirmed || regained || importing_now || suspend || pause_manual || pause_launch) && !reserved && edge.sequence && !press.released && approach(f) &&
           ((origin.valid && origin.owner==f.owner && origin.owner_generation==f.owner_generation) ||
            (regained && !origin.valid)) &&
           (!first || (edge.at==now && origin==f && !press.owner)) &&
           !walk.dismounting() && !walk.output() && !grab_input.active &&
           !flight_button_conflict(policy.cancel_controls,edge.token,edge.sequence,edge.at,f) &&
           actor::available(session)) {
            if(early_press) {
                departing=f;departing_step=f.physics_step;trusted_at=now;trusted_frame={};
                value.decision=RailEntryDecision::unknown;
            } else if(pause_launch || pause_manual || importing_now || (suspend && !contact_only)) {
                if(pause_launch){departing=f;departing_step=f.physics_step;}
                if(pause_manual)suspended_manual=f;
                if(importing_now)landing_from=f;
                if(suspend)suspended_air=f;
                if(pause_air)paused_air=air_before;
                value.decision=RailEntryDecision::unknown;
            } else {
                // A contact-only packet can retain pressure and existing
                // permission, but cannot extend the authorization deadline.
                if(!contact_only){trusted_at=now;trusted_frame=f;departing=departs(f)?f:skater_control::Frame{};}
                value.decision=RailEntryDecision::allow;
            }
        }
#if defined(DINGOSDK_DEV_TOOLS)
        // Attribute the first lost action to this poll even if another read
        // replaces captured before publication. Never overwrite a switch.
        if(!rail_sample.at && continuing && !correlated && f.state==100 &&
           policy.control==15 && edge.balance_episode && (captured.pad.buttons&0x8000u)) {
            const char* reason="manual_y_uncorrelated";
            if(suspended_manual.valid)
                reason=seen.live.state==0?"manual_y_pending_state":"manual_y_pending_mode";
            else if(blank_selector(seen))reason="manual_y_rejected_blank";
            else if(contact_only)reason="manual_y_contact";
            rail_sample={reason,captured.at,f.physics_step,edge.at,edge.sequence,
                captured.pad.buttons,captured.controls.triggers,seen.correlation.mismatches,
                seen.live.words[1]&0xc000u,false};
        }
#endif
        if(value.decision!=RailEntryDecision::allow && !departing_step)departing={};
        publish();
    }
} entry_intent;
bool pending_manual_hold(std::uint64_t now) noexcept {
    return entry_intent.suspended_manual.valid && entry_intent.suspended_manual==captured_binding &&
        fresh_authorization(entry_intent.trusted_at,now) && RailEntryIntent::supported_y(captured_binding,now);
}

// One of the game's own moves, asked for by name: see Engine/Game/Skater/moves.h.
struct MoveInput {
    input::ControlToken control{};
    std::uint64_t options_since{};
    moves::PlantInput plant;
    moves::SlideInput slide;
    moves::BodyFlipInput turn;
    std::uint64_t turn_flight{};
    std::uint8_t left_trigger{},right_trigger{}; // The hands that hold the board through a body flip.
    std::uint64_t finger_flight{}; // A fingerflip is the grab service's to finish.
    Event press{}; // The press of a plant, which is a jump if the game does not answer.
    bool active() const noexcept {return plant.active() || slide.active() || turn.active();}
} move_input;
// A move the game did not do. Presses made until then do not ask for it again,
// and the one that asked for a plant is still a jump.
struct RefusedMove {
    static constexpr std::uint64_t jump_ms=150; // To find the skater readable again.
    moves::Id move{};
    std::uint64_t at{};
    Event press{};
} refused_move;
void note_move(moves::Phase phase,std::uint64_t now) noexcept {
    if(progress.move.phase==phase)return;
    progress.move.phase=phase;progress.move.at=now;
}
void cancel_move(std::uint64_t now) noexcept {
    if(!move_input.active() && !move_input.finger_flight)return;
    if(move_input.plant.active())native_moves::release_options();
    const bool sliding=move_input.slide.active() && move_input.slide.phase()==moves::Phase::entered;
    const bool flipped=move_input.finger_flight && progress.move.phase==moves::Phase::entered;
    move_input={};
    if(flipped)return;
    note_move(sliding?moves::Phase::ended:moves::Phase::refused,now);
}
const skater_actions::PreparedNativeGesture* fingerflip_gesture(int flip) noexcept {
    if(program->gestures)for(const auto& recipe:program->gestures->prepared)
        if(recipe.native_id==flip && !recipe.nollie && recipe.context==skater_actions::NativeGestureContext::ground)return &recipe;
    return nullptr;
}
const char* start_move(const moves::Move& move,input::ControlToken control,std::uint64_t sequence,
        const skater_control::Frame& current,std::uint64_t now,std::uint64_t wait=0) noexcept {
    if(!current.valid)return "native action publication pending";
    if(move_input.active() || move_input.finger_flight)return "another move is under way";
    if(gesture_playback.busy() || pending_decision.active || repeat_input.live || rail.active() ||
       pending_rail_launch.match || (balance && (balance->busy() || balance->support_turn_active())))
        return "another trick has the controls";
    const bool mirror=!(current.stance_and_push&game::build::v20260929::launches::stance_switch_mask);
    MoveInput next;next.control=control;
    if(move.kind==moves::Kind::fingerflip) {
        const auto* gesture=fingerflip_gesture(move.flip);
        if(!gesture || !grab_input.active || grab_input.released || !same_grab_flight(grab_input.origin,current))
            return "a fingerflip starts from a held grab";
        if(!grabs::fingerflip(grab_service,rider,grab_input.origin.airborne_episode,move.flip,
                neutral_delivery.ready(physical_at)?gesture->ready_air_steps:gesture->air_steps,gesture_tick,mirror))
            return "this grab cannot give a fingerflip now";
        next.finger_flight=grab_input.origin.airborne_episode;
    } else if(move.kind==moves::Kind::body_flip) {
        if(!grab_input.active || grab_input.released || !same_grab_flight(grab_input.origin,current))
            return "a body flip starts from a held grab";
        if(!next.turn.start(move,mirror,now,native_moves::body(rider)))return "this flight cannot give a body flip, or already gave one";
        next.turn_flight=grab_input.origin.airborne_episode;
    } else {
        if(current.airborne || current.rail_family || current.state!=moves::riding_state || current.mode!=1 || !current.contacts ||
           grab_input.active || reserved_turn.sequence || !actor::permits_gesture(session,rider))return "the skater is not riding freely";
        if(move.kind==moves::Kind::slide) {
            if(!next.slide.start(move,mirror,now))return "unsupported move";
        } else {
            if(!native_moves::available())return "the game's state for this move is not loaded";
            if(!wait)wait=moves::PlantInput::wait_ms;
            if(move.id==moves::Id::no_comply) {
                // Early in a push the press is a jump at once. Near its end the
                // feet are free soon enough to wait for: AC325 lost one there.
                const auto left=push_feet_left(now);
                if(left>std::max(wait,moves::PlantInput::push_tail_ms))return "a push has the feet";
                if(left)wait=std::max(wait,left+moves::PlantInput::feet_ms);
            } else if(push_feet_since && now>=push_feet_since+moves::PlantInput::push_run_ms-moves::PlantInput::push_tail_ms) {
                // The hand waits for the feet too. Near the end of a push that is soon enough (AC375).
                wait=std::max(wait,moves::PlantInput::push_tail_ms+moves::PlantInput::feet_ms);
            }
            if(!next.plant.start(move,now,native_moves::observe(rider,now,gesture_step),wait))return "the game is not ready for this move";
            next.options_since=now+1;
            (void)native_moves::hold_options(next.plant.options(),next.options_since,now);
        }
        push_until=0;push_delivered=false;push_transition={};
    }
    move_input=next;refused_move={};accepted_press=sequence;++progress.requests;
    progress.move={move.id,moves::Phase::preparing,sequence,now};
    return nullptr;
}
// Once a controller read, last: a move has the whole pad while it starts.
void deliver_move(input::PadOutput& output) noexcept {
    if(!move_input.active())return;
    const auto now=physical_at;
    if(balance && (balance->busy() || balance->support_turn_active())) {cancel_move(now);return;}
    moves::Output out;
    auto phase=moves::Phase::refused;
    if(move_input.plant.active()) {
        const bool read=native_moves::hold_options(move_input.plant.options(),move_input.options_since,now);
        out=move_input.plant.poll(now,native_moves::observe(rider,now,gesture_step),read);
        phase=move_input.plant.phase();
        if(!out.owned)native_moves::release_options();
    } else if(move_input.turn.active()) {
        const bool same=captured_binding.valid && captured_binding.airborne && captured_binding.airborne_episode==move_input.turn_flight;
        const bool held=grab_input.active && !grab_input.released;
        if(held && (output.left_trigger || output.right_trigger)) {
            move_input.left_trigger=output.left_trigger;move_input.right_trigger=output.right_trigger;
        }
        out=move_input.turn.poll(now,same,held,native_moves::body(rider));
        note_move(move_input.turn.phase(),now);
        if(!out.owned) {move_input={};return;}
        // The grab goes on as it was. A shoulder can still turn a straight flip.
        if(out.left_x)output.left_x=out.left_x;
        output.left_y=out.left_y;
        // Round and falling: the hands come off for the landing, B held or not.
        if(!out.hands)output.left_trigger=output.right_trigger=0;
        else if(!held) {output.left_trigger=move_input.left_trigger;output.right_trigger=move_input.right_trigger;}
        return;
    } else {
        const auto code=move_input.control.code;
        const bool down=move_input.control.source==input::ControlSource::buttons && (captured.pad.buttons&(1u<<code));
        const auto state=captured_binding.valid?captured_binding.state:moves::riding_state;
        out=move_input.slide.poll(now,state,down);
        phase=move_input.slide.phase();
    }
    note_move(phase,now);
    if(!out.owned) {
        if(phase==moves::Phase::refused)refused_move={progress.move.move,now,move_input.press};
        move_input={};return;
    }
    output.buttons=static_cast<std::uint16_t>((output.buttons&0x0030u)|out.buttons);
    output.left_trigger=out.left_trigger;output.right_trigger=out.right_trigger;
    output.left_x=out.left_x;output.left_y=out.left_y;
    output.right_x=0;output.right_y=out.right_y;
}
// The grab service answers for a fingerflip. It counts once the game has started
// it: off the flat the board lands before the hand can take it again (AC330).
void follow_fingerflip(const grabs::Control& native) noexcept {
    if(!move_input.finger_flight)return;
    if(grabs::fingerflip_started())note_move(moves::Phase::entered,physical_at);
    if(native.transition)return;
    move_input={};
    if(progress.move.phase!=moves::Phase::entered)
        note_move(native.hands?moves::Phase::entered:moves::Phase::refused,physical_at);
}
// Two presses of one button. The first flips at once. The second gives its own
// flip instead while the game has not taken the first, and behind it after that.
struct DoubleTap {
    std::uint64_t sequence{},at{},second{};
    input::ControlToken control{};
    Action action{};
} double_tap;
bool pressed_for_jump(const Event& event) noexcept;
void clear_locked(const char* why="native input was released") noexcept {
    cancel_move(physical_at);native_moves::tick(0,false);double_tap={};refused_move={};
    steer_until=pull_until=rest_until=lip_until=0;air_turn={};air_turn_side=0;waiting_presses={};turn_flick={};knocked_turn={};waiting_cursor=accepted_press=0;launch_flip={};asked_flip={};launch_dropped={};own_air_height={};late_origins={};pushed_jump={};
    entry_intent.reset();
    if(turn_wait.parent)note_turn("released",physical_at);
#if defined(DINGOSDK_DEV_TOOLS)
    rejected_input_edges=0;
#endif
    selected.store(no_controller);
    native_contacts::release(contact_subscription);contact_subscription=0;
    actor::release_session(session);
    grabs::release_session(grab_service);grab_service=0;grab_input={};pending_landing={};
    held::release_session(held_service);held_service=0;cancel_repeat();cancel_rail();rail.reset();neutral_delivery={};
    if(program)input::pad_outputs().release_reservation(plugin,program->definition.controller,reservation);
    cancel_owned_balance_bail();
    balance.reset();balance_until=0;balance_entry_direction=0;balance_handoff=false;pending_balance={};
    support_turn_until=support_turn_sequence=0;support_turn_control=18;reserved_turn={};conflicted_turn={};balance_input={};
    declined_turn={};
    air_motion_pending.store(false,std::memory_order_release);
    pitch_rig.store(0,std::memory_order_release);
    air_motion={};air_receipt={};contact_hold={};lip_lt={};rollout_available=false;last_air_motion_sequence=rail_motion_episode=late_refused=0;air_sticks={};pending_rail_launch={};rail_launch_cursor=0;reset_resistance();
    // Retain the first causal loss for this plugin after releasing all live
    // authority. Repeated cleanup must not overwrite it with a generic release.
    if(program){revoked_plugin=std::move(plugin);revocation=why;}
    transfer_trial={};
    program.reset();plugin.clear();reservation=session=ticket=0;rail_exit={};air_flip={};rider={};rider_generation=0;
    grab_mode_sequence=0;
    rail_button.reset();rail_x_window={};
    journal.reset();physics_history.reset();presses.reset();held_trigger=0;previous={};direction=0;unread_throw={};unread_press={};baselined=false;progress={};captured={};captured_binding={};captured_push_contact=captured_switch_contact=false;captured_return_contacts=0;reset_push();walk={};
#if defined(DINGOSDK_DEV_TOOLS)
    packet_order={};
#endif
    gesture_playback.cancel();gesture_clock={};gesture_tick=gesture_step=gesture_setup_step=physical_at=0;
    gesture_setup_delivered=gesture_observation_current=false;gesture_control={};gesture_origin={};pending_decision={};control_versions={};
    step_over_until=0;step_lifting=false;
    launch_frame={};launch_live=launch_release_sent=launch_jump_observed=air_gesture=false;air_gesture_conflicts=0;rail_release.reset();retired_rail_controls=0;
}
bool current_locked() noexcept {
    return program && input::pad_outputs().owns(plugin,program->definition.controller,reservation);
}
const char* reservation_loss_locked() noexcept {
    return input::pad_outputs().was_blocked(program->definition.controller,reservation)
        ? "original controller input is no longer permitted" : "native controller output reservation was lost";
}
const char* rider_refusal(const skater_control::Frame& observed,const NoBailSkater& owner,
        const char* unavailable=nullptr) noexcept {
    if(!observed.valid)return unavailable?unavailable:"native owner observation is unavailable";
    if(owner!=rider)return "native player ownership changed";
    if(observed.owner!=key(rider))return "native published owner identity changed";
    if(observed.owner_generation!=rider_generation)return "native owner episode changed";
    return nullptr;
}
bool same_rider(const skater_control::Frame& observed,const NoBailSkater& owner) noexcept {
    return !rider_refusal(observed,owner);
}
// Only attribute a canceled grounded RT to an input conflict while its
// original owner and action remain intact. No generic refusal is downgraded.
bool conflict_context(const Event& edge,const control_observer::ControlFrames& seen,std::uint64_t now) noexcept {
    const auto& prior=edge.origin;
    const auto& f=seen.binding;
    const bool matched=seen.action.valid?seen.action==f:
        (seen.correlation.mismatches==skater_control::Correlation::contacts_changed &&
        seen.correlation.observed==f && seen.live.valid && (seen.live.words[1]&0xc000u));
    return matched && prior.valid && f.valid && !prior.airborne && !f.airborne &&
        !prior.rail_family && !f.rail_family && prior.state==100 && f.state==100 &&
        prior.mode==1 && f.mode==1 && f.contacts && f.owner==prior.owner &&
        f.owner_generation==prior.owner_generation && f.airborne_episode==prior.airborne_episode &&
        f.air_departure==prior.air_departure && f.action_generation==prior.action_generation &&
        f.selection_generation==prior.selection_generation && f.selection_object==prior.selection_object &&
        f.flip_known && f.flip_id==-1 && f.mode_generation==prior.mode_generation &&
        f.stance_and_push==prior.stance_and_push && f.sampled_at<=now && now-f.sampled_at<=100 &&
        actor::permits_gesture(session,rider) && balance && !balance->busy() &&
        !gesture_playback.busy() && !pending_decision.active && !repeat_input.live &&
        !grab_input.active && !rail_input.active && !pending_balance.match;
}
void refresh_turn_reservation(const control_observer::ControlFrames& seen,std::uint64_t now) noexcept {
    const auto& current=seen.action;
    if(conflicted_turn.sequence) {
        const auto& prior=presses.get(conflicted_turn.control);
        if(now>=conflicted_turn.valid_until || prior.press.sequence!=conflicted_turn.sequence ||
           prior.owner!=2 || !conflict_context(prior.press,seen,now))conflicted_turn={};
    }
    expire_turn_reservation(now);
    if(!reserved_turn.sequence)return;
    const auto& edge=presses.get(reserved_turn.control).press;
    if(reserved_turn.landing_step && !landing_truck(edge,current,now).valid){reserved_turn={};return;}
    const auto& origin=reserved_turn.landing_step?current:edge.origin;
    const auto& policy=*program->definition.balance;
    const auto held=static_cast<std::uint32_t>(captured.pad.buttons)|
        (static_cast<std::uint32_t>(captured.controls.triggers)<<16);
    const auto conflicts=static_cast<std::uint32_t>(policy.entry_cancel_buttons)|
        (static_cast<std::uint32_t>(policy.entry_cancel_triggers)<<16);
    const bool changed=current.valid && (current.owner!=origin.owner ||
        current.owner_generation!=origin.owner_generation || current.rail_family ||
        current.airborne_episode!=origin.airborne_episode ||
        (origin.airborne?(current.airborne?current.air_departure!=origin.air_departure:
            current.air_departure!=origin.air_departure+1):
            (current.air_departure!=origin.air_departure ||
             !keeps_turn_action(origin,current))));
    const auto conflict=held&conflicts&~(1u<<reserved_turn.control);
    if(changed || conflict || !actor::permits_gesture(session,rider) || (balance && balance->busy()) ||
       gesture_playback.busy() || pending_decision.active || repeat_input.live ||
       grab_input.active || rail_input.active || pending_balance.match) {
        // A menu key may never enter the game journal. An opposing trigger
        // may lose its origin during a contact race. Neither can replay RT.
        if(!changed && reserved_turn.control==17 && !reserved_turn.landing_step &&
           !reserved_turn.balance_episode && (conflict==0x10u || conflict==0x20u || conflict==0x10000u) &&
           conflict_context(edge,seen,now))conflicted_turn=reserved_turn;
        reserved_turn={}; // The journal claim remains consumed after cancellation.
    }
}
void check_turn_wait(const skater_control::Frame& current,std::uint64_t now) noexcept {
    if(!turn_wait.parent)return;
    const auto& old=presses.get(turn_wait.control);
    const auto& policy=*program->definition.balance;
    const auto held=static_cast<std::uint32_t>(captured.pad.buttons)|
        (static_cast<std::uint32_t>(captured.controls.triggers)<<16);
    const auto conflicts=static_cast<std::uint32_t>(policy.entry_cancel_buttons)|
        (static_cast<std::uint32_t>(policy.entry_cancel_triggers)<<16);
    if(old.press.sequence!=turn_wait.parent)return note_turn("new_press",now);
    if(now<turn_wait.at || now-old.press.at>policy.air_request_ms ||
       now-turn_wait.at>policy.air_request_ms)return note_turn("expired",now);
    if(turn_wait.reserved && (reserved_turn.sequence!=turn_wait.parent ||
       now>=reserved_turn.valid_until))return note_turn("reservation_ended",now);
    if(!turn_wait.reserved && old.owner)return note_turn("parent_claimed",now);
    if(!turn_wait.reserved && program->definition.support_turn->direct_control==turn_wait.control &&
       now-old.press.at>=150) {
        // A delayed client cannot extend the packaged rolling policy.
        // Resolve to an independent gesture at the next eligible input poll.
        declined_turn[turn_wait.control]=turn_wait.parent;
    }
    if(held&conflicts&~(1u<<turn_wait.control))return note_turn("input_conflict",now);
    if(current.valid && !follows_turn_origin(turn_wait.origin,current) &&
       !(turn_wait.reserved && waits_through_landing(turn_wait.origin,current)))
        return note_turn("phase_changed",now);
    const auto events=journal.events();
    for(auto id:{turn_wait.first,turn_wait.terminal}) {
        bool found=false;
        for(const auto& event:events)if(event.sequence==id && event.owners==2)found=true;
        if(!found)return note_turn("footprint_lost",now);
    }
}
void deliver_turn_wait(const skater_control::Frame& current,std::uint64_t now,bool standalone) noexcept {
    if(!turn_wait.parent)return;
    if(!current.valid || (!follows_turn_origin(turn_wait.origin,current) &&
           !(turn_wait.reserved && current.mode==1 && waits_through_landing(turn_wait.origin,current))) ||
       !captured.known || now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms ||
       balance_conflict() || !actor::permits_gesture(session,rider) || repeat_input.live ||
       gesture_playback.busy() || pending_decision.active || pending_balance.match ||
       rail_input.active || grab_input.active || balance->support_turn_active()==standalone)
        return note_turn("delivery_conflict",now);
    if(!balance->request(current,turn_wait.direction,turn_wait.at,turn_wait.terminal,now,turn_wait.first))
        return note_turn("balance_refused",now);
    balance_until=now+input::PadOutputs::lifetime_ms;
    balance_entry_direction=captured.controls.direction;
    push_until=0;push_delivered=false;++progress.requests;
    note_turn(standalone?"standalone":"admitted",now);
}
bool start_recipe(Action action,const skater_control::Frame& current) noexcept {
    if(!program->gestures || !launch_action(action))return false;
    const auto id=action==Action::nollie?16:1;
    for(const auto& recipe:program->gestures->prepared) {
        if(recipe.native_id!=id || recipe.nollie!=(id==16) ||
           recipe.context!=(gesture_origin.rail_family?skater_actions::NativeGestureContext::from_grind:
               skater_actions::NativeGestureContext::ground))continue;
        skater_actions::StickPlayback replacement;
        if(!replacement.start(recipe.steps,gesture_tick,true,
            !(current.stance_and_push&game::build::v20260929::launches::stance_switch_mask)))continue;
        gesture_playback=replacement;gesture_setup_delivered=false;crouch_taken={};air_gesture=false;air_gesture_conflicts=0;
        launch_frame=current;launch_live=true;launch_release_sent=false;launch_dropped={};launch_ticket=ticket;
        launch_jump_observed=current.flip_known && current.flip_id==id;
        progress.gesture.native_id=id;
        progress.gesture.phase=progress.gesture.release_sequence?GestureDelivery::Phase::releasing:GestureDelivery::Phase::holding;
        ++progress.requests;return true;
    }
    return false;
}
bool start_air_recipe(int id,bool nollie,const Event& original,
        const skater_control::Frame& current,std::uint32_t conflicts) noexcept {
    if(!program->gestures || !actor::permits_gesture(session,rider) ||
       pending_decision.active || (grab_input.active && !(grab_input.released && tricks_wait())) ||
       repeat_input.live || (balance && balance->busy()) || grab_conflict(conflicts))return false;
    for(const auto& recipe:program->gestures->prepared) {
        if(recipe.native_id!=id || recipe.nollie!=nollie ||
           recipe.context!=skater_actions::NativeGestureContext::ground)continue;
        skater_actions::StickPlayback replacement;
        const auto& steps=neutral_delivery.ready(physical_at)?recipe.ready_air_steps:recipe.air_steps;
        if(!replacement.start(steps,gesture_tick,false,
            !(current.stance_and_push&game::build::v20260929::launches::stance_switch_mask),true))continue;
        cancel_gesture();
        gesture_playback=replacement;air_gesture=true;air_gesture_conflicts=conflicts;
        gesture_control=original.token;gesture_origin=current;gesture_setup_delivered=false;
        // Releasing denotes automatic input playback, not physical release or
        // native actor acceptance. Keep the original edge and actual release.
        progress.gesture={GestureDelivery::Phase::releasing,original.sequence,0,original.at,0,id};
        accepted_press=original.sequence;
        ++progress.requests;return true;
    }
    return false;
}
std::optional<skater_physics::Step> read_physics(const control_observer::Observation& observation) noexcept {
    if(!observation.frame.valid || !skater_physics::available())return std::nullopt;
    auto physical=skater_physics::read_step(observation.owner,observation.seconds,observation.wipeout);
    NoBailSkater after{};
    if(!no_bail_skater(after) || observation.owner!=after || !physical.state ||
       physical.wipeout)return std::nullopt;
    return physical;
}
skater_control::BalanceEpisode::PivotMotion balance_motion(const control_observer::Observation& observation,
        const std::optional<skater_physics::Step>& physical) noexcept {
    if(!balance || !balance->needs_motion() || !physical)return {};
    const auto& frame=observation.frame;
    const auto& hips=physical->poses[skater_body::index(skater_body::Bone::hips)];
    if(!physical->board_reference || !hips)return {};
    const auto& board=physical->board_reference->transform;
    const auto& body=hips->transform;
    return {true,frame.owner,frame.owner_generation,frame.physics_step,frame.sampled_at,
        {board[8],board[9],board[10]},{body[8],body[9],body[10]},
        physical->state==frame.state && physical->velocity?*physical->velocity:std::array<float,3>{}};
}
MotionSample board_motion(const std::optional<skater_physics::Step>& physical) noexcept {
    if(!physical || !physical->board_reference || !physical->velocity)return {};
    const auto& board=physical->board_reference->transform;
    MotionSample result{true,{board[12],board[13],board[14]},
        {board[4],board[5],board[6]},{board[8],board[9],board[10]},*physical->velocity};
    for(const auto& vector:{result.board_position,result.board_up,result.board_forward,result.velocity})
        for(float component:vector)if(!std::isfinite(component))return {};
    if(physical->board_root) {
        const auto& root=physical->board_root->transform;
        const std::array<float,3> position{root[12],root[13],root[14]};
        if(std::all_of(position.begin(),position.end(),[](float v){return std::isfinite(v);})) {
            result.root_known=true;result.root_position=position;
        }
    }
    return result;
}
PublicationSample read_publication(const control_observer::Observation& observation,
        const std::optional<skater_physics::Step>& physical) noexcept {
    if(!physical || !physical->state)return {};
    const auto first=control_observer::current();
    if(!first.value.valid || first.owner!=observation.owner || first.value.state!=*physical->state)return {};
    skater_control::Correlation correlation;
    (void)control_observer::correlate(first.at,first.owner,first.value,&correlation);
    using C=skater_control::Correlation;
    constexpr auto unavailable=C::invalid_frame|C::invalid_sample|C::owner_changed|C::future_frame|C::expired_frame;
    if(correlation.observed!=observation.frame || (correlation.mismatches&unavailable))return {};
    const auto motion=board_motion(physical);
    if(!motion.known || !motion.root_known)return {};
    const auto after=control_observer::current();
    if(!after.value.valid || after.owner!=first.owner || after.value!=first.value || after.at<first.at)return {};
    skater_control::Correlation checked;
    (void)control_observer::correlate(after.at,after.owner,after.value,&checked);
    if(checked.observed!=observation.frame || checked.mismatches!=correlation.mismatches)return {};
    return {true,after.at,first.value.state,first.value.crouch_mode,
        first.value.words[1]&0xc000u,first.value.words[0]&0x60u,checked.mismatches,motion,{}};
}
// The push already sent may start here, when its button went out just before the
// jump's press. Judge the jump as if that push were already down. Its start is an
// action change of its own only when the state and the trick stay the same.
bool jump_continues(const skater_control::Frame& from,const skater_control::Frame& to,bool push_starts) noexcept {
    auto before=skater_control::jump_observation(from);
    const auto after=skater_control::jump_observation(to);
    if(push_starts && !before.airborne && !after.airborne && !(before.stance&0x40u) && after.stance==(before.stance|0x40u)) {
        before.stance=after.stance;
        if(after.state==before.state && after.id==before.id)++before.action;
    }
    return skater_control::released_jump_continues(before,after,push_handoff);
}
void physics_step(const control_observer::Observation& observation) noexcept {
    if(selected.load()==no_controller)return;
    // Sample on this original callback before waiting on a client reader.
    // Never assign a live client counter retrospectively to earlier rows.
    const auto& current=observation.frame;
    const auto counts=current.valid && current.state==offboard && !observation.wipeout
        ? watched_walk_counts(observation.owner) : WalkCounts{};
    logging::Locked lock(mutex);
    if(!program)return;
    if(observation.wipeout){clear_locked("native physics reported a wipeout");return;}
    if(const auto why=rider_refusal(current,observation.owner)){clear_locked(why);return;}
    if(!current.physics_step || current.physics_step<gesture_step) {
        clear_locked("native physics step ordering changed");return;
    }
    // Configuration may bind the frame after the observer publishes it but
    // before its listener dispatch completes. That same frame neither revokes
    // a new owner nor advances playback for a second time.
    check_pending_sticks(current,current.sampled_at,true);
    check_pending_rail_launch(current,current.sampled_at,true);
    walk.check(current);
    entry_intent.observe(current);
    if(current.physics_step==gesture_step)return;
    const auto rate=simulation_time::rate_of(observation.seconds);
    if(rate<10 || rate>1000) {clear_locked("native physics cadence is unavailable");return;}
    if(turn_wait.parent && current.valid && !follows_turn_origin(turn_wait.origin,current) &&
       !(turn_wait.reserved && waits_through_landing(turn_wait.origin,current)))
        note_turn("physics_changed",current.sampled_at);
    if(pending_balance.match && !same_grab_flight(pending_balance.origin,current))pending_balance={};
    if(grab_input.pending && (journal.events().empty() ||
       !continuing_second_grab(journal.events().back().origin,current)))grab_input.pending={};
    if(rail_release.pressed_at)rail_release.observe(skater_control::RailObservation::from_frame(current));
    rail.observe(current);
    if(rail_input.active && !rail.active())cancel_rail();
    observe_repeat(current,current.sampled_at);
    PhysicsStep interval;interval.frame=current;interval.seconds=observation.seconds;
    collect_landing_grab(current,interval);
    if(grab_input.active && (!same_grab_flight(grab_input.origin,current) ||
       (grab_input.reentry && !same_grab_contact(grab_input.origin,current))))cancel_grab();
    // The original callback owns this read. Balance and script observation
    // share it; client polling neither rereads motion nor manufactures a step.
    std::optional<skater_physics::Step> physical;
    if(program->definition.observe_motion || (balance && balance->needs_motion()))
        physical=read_physics(observation);
    if(program->definition.observe_motion)interval.publication=read_publication(observation,physical);
    // Inconsistent body state stays excluded from authoritative balance/motion.
    // The separate publication record above is observation only.
    if(physical && *physical->state!=current.state)physical.reset();
    if(balance)balance->observe(current,balance_motion(observation,physical));
    if(program->definition.observe_motion)interval.motion=board_motion(physical);
    own_air_height.known=interval.motion.root_known;
    if(interval.motion.root_known) {
        own_air_height.height=interval.motion.root_position[1];own_air_height.rise=interval.motion.velocity[1];
        if(!current.airborne) {own_air_height.ground=own_air_height.height;own_air_height.ground_known=true;}
    }
#if defined(DINGOSDK_DEV_TOOLS)
    if(physical && interval.motion.root_known)interval.rates=physical->rates;
    if(interval.motion.root_known && current.state==201)
        skater_physics::phase_trace::mark(current.owner.core,"history",interval.motion.velocity,interval.motion.root_position);
#endif
    if(program->definition.observe_contacts) {
        const auto contacts=native_contacts::sample(contact_subscription,observation.owner,
            interval.publication.known?interval.publication.at:current.sampled_at);
        // Preserve publication age and identity, rather than retagging a prior
        // completed contact transaction as if it happened in this callback.
        if(contacts.known && contacts.sampled_at<=current.sampled_at &&
           contacts.state==current.state && contacts.state_after==current.state &&
           simulation_time::same_step(contacts.seconds,observation.seconds))interval.contacts=contacts;
        if(interval.publication.known && contacts.known && contacts.sampled_at<=interval.publication.at &&
           contacts.state==interval.publication.state && contacts.state_after==interval.publication.state &&
           simulation_time::same_step(contacts.seconds,observation.seconds))interval.publication.support=contacts;
    }
    if(balance)interval.balance=balance->receipt(current.sampled_at);
    if(rail_exit.serial) {
        if(!rail_exit.matches(current))rail_exit={};
        else if(current.state==201 && !current.contacts)interval.rail_flip=rail_exit.initialized(current);
    }
    if(air_flip.serial) {
        if(!air_flip.matches(current))air_flip={};
        else if(current.state==201 && !current.contacts)interval.air_flip=air_flip.initialized(current);
    }
    interval.air_grab=evaluated_grab(current,&interval.air_grab_sequence);
    // Entering the first grab may itself replace the launch action.
    // Keep the first evaluated publication, never a later exit selector.
    if(interval.air_grab_sequence && !grab_input.evaluated_action)
        grab_input.evaluated_action=current.action_generation;
    interval.input=captured;
    // A controller read can race publication/dispatch. Never attach an input
    // from the future to an earlier physics interval or manufacture its age.
    if(!captured.known || captured.at>current.sampled_at)interval.input={};
    if(redirect_armed && (!current.airborne || current.rail_family || current.contacts ||
       current.airborne_episode!=air_receipt.frame.airborne_episode ||
       (interval.contacts.known && interval.contacts.count) ||
       (interval.publication.support.known && interval.publication.support.count)))
        redirect_armed=false;
    rail_button.publish(interval);
    rail_x_window.confirm(interval);
    rail_x_window={};
    if(program->definition.walk_controls && counts.known && previous_walk_counts.known) {
        const auto history=physics_history.events();
        if(!history.empty()) {
            const auto& prior=history.back().frame;
            if(prior.valid && prior.state==offboard && prior.owner==current.owner &&
               prior.owner_generation==current.owner_generation && current.physics_step>prior.physics_step &&
               current.physics_step-prior.physics_step==1 && current.sampled_at>=prior.sampled_at &&
               current.sampled_at-prior.sampled_at<=150 && counts.runouts>=previous_walk_counts.runouts &&
               counts.wipeouts>=previous_walk_counts.wipeouts) {
                interval.walk_runout=counts.runouts>previous_walk_counts.runouts;
                interval.walk_wipeout=counts.wipeouts>previous_walk_counts.wipeouts;
            }
        }
    }
    // An empty history (new session), a gap or an unknown watch only rebases.
    previous_walk_counts=counts;
    physics_history.record(interval,current.sampled_at);
    gesture_step=current.physics_step;
    gesture_tick=gesture_clock.advance(rate);
    {
        namespace native=game::build::v20260929::control_observation;
        crouch_taken.readable=observation.sample.valid;
        const bool taken=observation.sample.valid && (observation.sample.words[native::crouch_taken_word]&native::crouch_taken);
        crouch_taken.steps=gesture_setup_delivered && taken?crouch_taken.steps+1:0;
        crouch_taken.seconds=crouch_taken.steps?crouch_taken.seconds+observation.seconds:0;
        if(crouch_taken.steps)crouch_taken.lasted=crouch_taken.seconds;
        if(crouch_taken.steps)crouch_taken.since=std::max(crouch_taken.since,current.sampled_at);
    }
    if(push_transition.pending()) {
        if(push_transition.pause==PushTransition::Pause::blank && PushTransition::resumes(current))
            push_transition.pause=PushTransition::Pause::published;
        else {push_until=0;push_transition={};}
    }
    if(push_transition.waiting && !push_transition.confirmed(current)) {push_until=0;push_transition={};}
    if(!push_support(current)) {push_until=0;push_delivered=false;push_native_at=0;}
    // The 100 ms pad lease limits emitted X, not the push that native physics
    // already accepted. Only contiguous original pushing observations may carry
    // that delivered ownership through the existing contact-recovery bound.
    else if((current.stance_and_push&0x40u) && owned_push_recent(current.sampled_at))
        push_native_at=current.sampled_at;
    if(current.valid) {
        const bool pushing=current.state==moves::riding_state && (current.stance_and_push&0x40u);
        if(pushing && !push_in_game)push_began_at=current.sampled_at;
        push_in_game=pushing;
        // The frame keeps only the stance and the push itself, so ask the reading.
        const auto& read=observation.sample;
        if(current.state!=moves::riding_state || (read.valid && !(read.words[0]&push_feet_bit)))push_feet_since=0;
        else if(read.valid && !push_feet_since)push_feet_since=current.sampled_at;
    }
    const bool push_starts=push_handoff && !push_started && (current.stance_and_push&0x40u) && held_stance(current);
    // The game runs this push for as long as any other, counted from its start.
    if(push_starts) {push_started=true;push_handoff_at=current.sampled_at;}
    // A first push runs up to 280 ms. Truck recovery counts from its last step.
    else if(push_handoff && push_started && !push_cleared && (current.stance_and_push&0x40u) &&
            current.sampled_at-push_handoff_at<=skater_control::NativePushContact::recovery_ms)
        push_handoff_at=current.sampled_at;
    if(push_started && !(current.stance_and_push&0x40u))push_cleared=true;
    check_pending_sticks(current,current.sampled_at,true);
    check_pending_rail_launch(current,current.sampled_at,true);
    if(!gesture_playback.busy() && !pending_decision.active && !launch_live)return;
    if(!actor::permits_gesture(session,rider)){cancel_gesture();return;}
    if(air_gesture) {
        if(!same_grab_flight(gesture_origin,current) || grab_conflict(air_gesture_conflicts))cancel_gesture();
        return;
    }
    if(gesture_origin.rail_family && !progress.gesture.release_sequence && !current.rail_family && !ended_rail(current)) {
        // Native Nollie/Quick Ollie can depart before the physical release.
        // End the stick owner now. Retain only the bounded read-only proof;
        // it cannot issue another pop or let a held button create a new edge.
        carry_jump(current);
        gesture_playback.cancel();pending_decision={};launch_live=false;
        progress.gesture.phase=GestureDelivery::Phase::delivered;
        if(!rail_release.pressed_at)cancel_gesture();
        return;
    }
    if(over_step(current)) {
        // The jump is still to come, from the ground behind the step.
        gesture_origin.airborne_episode=current.airborne_episode;gesture_origin.air_departure=current.air_departure;
    }
    follow_stance(current);
    if(launch_live) {
        if(launch_release_sent && launch_jump_observed && !gesture_origin.rail_family && current.airborne &&
           current.flip_known && !current.flip_id && (!ticket || ticket==launch_ticket))launch_dropped=current;
        if(launch_release_sent && (!launch_frame.valid || current.sampled_at<launch_frame.sampled_at ||
           current.sampled_at-launch_frame.sampled_at>150 ||
           !(gesture_origin.rail_family?rail_continues(launch_frame,current):
               jump_continues(launch_frame,current,push_starts)))) {cancel_gesture();return;}
        launch_frame=current;
        launch_jump_observed=launch_jump_observed || (current.flip_known && (gesture_origin.rail_family?
            skater_control::rail_pop_jump(current.flip_id):current.flip_id==progress.gesture.native_id));
        if(gesture_origin.rail_family && current.flip_known && skater_control::rail_pop_jump(current.flip_id))
            progress.gesture.native_id=current.flip_id;
    }
    // A held setup cannot follow the rider into an unrelated flight. Once its
    // physical release is retained, native AIR may consume the delivered pop.
    const bool released=progress.gesture.release_sequence && launch_release_sent;
    const bool own_air=released && current.airborne &&
        current.airborne_episode==gesture_origin.airborne_episode+1 &&
        current.air_departure==gesture_origin.air_departure;
    const bool own_ground_pop=launch_live && launch_release_sent && !current.airborne &&
        (gesture_origin.rail_family?(current.rail_family || current.state==701):
            (current.state==100 || current.state==103));
    if(!held_stance(current) ||
       (!held_ground(current) && !held_truck(current) && !ended_rail(current) && !own_air && !own_ground_pop)) {carry_jump(current);cancel_gesture();return;}
    if(own_air && launch_live && launch_jump_observed) {
        const auto until=!gesture_origin.rail_family?ground_launch_until(current):
            skater_control::rail_pop_jump(progress.gesture.native_id)?rail_launch_until():0;
        if(current.sampled_at<until)actor::retain_launch(session,rider,until,gesture_origin.rail_family?actor::still_rising:launch_slowest);
        else if(!gesture_origin.rail_family)actor::release_launch(session);
    }
}
}
std::string configure(std::string_view owner,Definition definition,std::uint64_t now) {
    if(owner.empty() || owner.size()>128 || definition.controller>3)return "invalid input program owner or controller";
    if(definition.walk_controls) {
        for(const unsigned control:{8u,9u,12u,14u,15u}) {
            if(!(definition.capture_buttons&(1u<<control)) ||
               std::find(definition.control_order.begin(),definition.control_order.end(),control)==definition.control_order.end())
                return "walking requires captured LB, RB, A, X and Y";
        }
    }
    if(definition.balance && !definition.balance->valid())return "invalid balance execution policy";
    if(definition.press_wait && !definition.press_wait->valid())return "invalid press wait policy";
    if(definition.double_press_ms>Definition::longest_double_press_ms)return "invalid time between two presses";
    if(definition.push_keep_ms>Definition::longest_push_keep_ms || (definition.push_keep_ms && !definition.stick_push))
        return "a kept push follows the stick and has a bounded time";
    if(definition.support_turn && (!definition.balance || !definition.support_turn->valid()))
        return "supported turns require bounded turn and balance policies";
    if(definition.rail_entry) {
        const auto& policy=*definition.rail_entry;
        if(!policy.valid() || !(definition.capture_buttons&(1u<<policy.control)) ||
           std::find(definition.control_order.begin(),definition.control_order.end(),policy.control)==definition.control_order.end())
            return "rail entry requires a declared captured button and separate conflicting controls";
    }
    if(definition.balance_input) {
        const auto& policy=*definition.balance_input;
        const auto declared=[&](unsigned control) {
            return control<16 && (definition.capture_buttons&(1u<<control)) &&
                std::find(definition.control_order.begin(),definition.control_order.end(),control)!=definition.control_order.end();
        };
        if(!definition.balance || !policy.valid() || !declared(policy.prefix) || !declared(policy.control) ||
           !(definition.balance->cancel_buttons&(1u<<policy.control)))
            return "balanced input reservation requires captured buttons and an existing support conflict";
    }
    if(!definition.gates.valid() || definition.capture_triggers>3 || definition.capture_axes>15)return "invalid physical input gates or capture mask";
    if(definition.axis_projection && !definition.axis_projection->valid())return "invalid physical axis projection";
    const auto edges=input::ControlEdges::make(definition.control_order,definition.direction_order,definition.gates.trigger);
    if(!edges)return "invalid physical edge ordering";
    for(auto control:definition.control_order)if(control<4)return "direction input uses the canonical direction channel";
    if(definition.rules.empty() || definition.rules.size()>input::SequenceProgram::maximum_rules)return "invalid input rule count";
    std::array<input::SequenceProgram::Rule,input::SequenceProgram::maximum_rules> rules{};
    bool needs_gestures{},needs_grab{},needs_repeats{};
    for(std::size_t index=0;index<definition.rules.size();++index) {
        const auto& rule=definition.rules[index];
        if(rule.pattern.opposed_axis && definition.axis_projection) {
            const auto code=rule.pattern.steps[0].code;
            if(code!=definition.axis_projection->positive_code() && code!=definition.axis_projection->negative_code())
                return "opposed throws must use the configured projection axis";
        }
        if(rule.direction && (*rule.direction<0 || *rule.direction>9 || *rule.direction==5))
            return "invalid terminal direction";
        if(rule.action==Action::grab) {
            if(!grabs::find(rule.grab) || (rule.pattern.required_tags!=1 && !rule.after_release) ||
               rule.cancel_controls&~0x3ffffu || !rule.pattern.count ||
               rule.pattern.count>input::SequenceProgram::maximum_steps)
                return "invalid native grab rule";
            const auto terminal=rule.pattern.steps[rule.pattern.count-1];
            if(terminal.source!=input::ControlSource::buttons || terminal.edge!=input::ControlEdge::press ||
               terminal.code<4 || terminal.code>15 || !(definition.capture_buttons&(1u<<terminal.code)) ||
               (rule.cancel_controls&(1u<<terminal.code)) || definition.capture_triggers!=3)
                return "a grab requires a captured terminal press and both native hand channels";
            needs_grab=true;
        } else if(!rule.grab.empty() || (rule.cancel_controls && rule.repeat_limit==1 && !rail_action(rule.action)))
            return "cancel controls require a native grab, repeat or rail action";
        if(rail_action(rule.action)) {
            if(rule.pattern.count!=1 || rule.pattern.steps[0].source!=input::ControlSource::buttons ||
               rule.pattern.steps[0].edge!=input::ControlEdge::press || rule.pattern.steps[0].code<4 ||
               rule.pattern.steps[0].code>15 || !(definition.capture_buttons&(1u<<rule.pattern.steps[0].code)) ||
               (rule.cancel_controls&(1u<<rule.pattern.steps[0].code)) ||
               (rule.pattern.required_tags!=1 && rule.pattern.required_tags!=4 && !rule.after_release))
                return "rail input requires its captured original press";
            const auto control=channel(rule.pattern.steps[0]);
            if(std::find(definition.control_order.begin(),definition.control_order.end(),control)==definition.control_order.end())
                return "rail input requires an observed original control";
        }
        if(rule.action==Action::move) {
            const auto* move=moves::find(rule.move);
            const bool finger=move && move->kind==moves::Kind::fingerflip,air=move && moves::from_grab(move->kind);
            const bool turns=move && move->kind==moves::Kind::body_flip;
            if(!move || !rule.pattern.count || rule.pattern.count>input::SequenceProgram::maximum_steps || rule.after_release ||
               rule.pattern.opposed_axis || rule.repeat_limit!=1 || rule.pattern.required_tags!=(air?1u:2u))return "invalid move rule";
            const auto terminal=rule.pattern.steps[rule.pattern.count-1];
            const bool thrown=turns && terminal.source==input::ControlSource::direction && terminal.edge==input::ControlEdge::press;
            if(!thrown && (terminal.source!=input::ControlSource::buttons || terminal.edge!=input::ControlEdge::press ||
               terminal.code<4 || terminal.code>15 || !(definition.capture_buttons&(1u<<terminal.code)) ||
               std::find(definition.control_order.begin(),definition.control_order.end(),static_cast<unsigned>(terminal.code))==definition.control_order.end()))
                return "a move requires a captured terminal button press";
            if(air && definition.capture_triggers!=3)return "a move from a grab requires both native hand channels";
            if(air)needs_grab=true;
            if(finger)needs_gestures=true;
        } else if(rule.move!=moves::Id::none)return "only a move rule names a move";
        if(rule.wait_ms && (rule.wait_ms>moves::PlantInput::longest_wait_ms || rule.action!=Action::move ||
           moves::find(rule.move)->kind!=moves::Kind::plant))return "only a plant waits for the game, and two seconds at most";
        if(rule.upgrade) {
            if(!flip_identity(rule.action) || !flip_identity(*rule.upgrade) || rule.repeat_limit!=1 || rule.pattern.count!=1 ||
               rule.pattern.steps[0].source!=input::ControlSource::buttons || rule.pattern.steps[0].edge!=input::ControlEdge::press ||
               !rule.upgrade_ms || rule.upgrade_ms>500 || !definition.press_wait || definition.press_wait->air_ms<rule.upgrade_ms)
                return "a second press needs two flips, a short time and waiting presses";
        } else if(rule.upgrade_ms)return "a second press needs its flip";
        if(!rule.repeat_limit || rule.repeat_limit>3 || rule.cancel_controls&~0x3ffffu ||
           (rule.repeat_limit==1 && rule.repeat_ms))return "invalid native repeat policy";
        if(rule.repeat_limit>1) {
            if((rule.action!=Action::kickflip && rule.action!=Action::heelflip) || !rule.repeat_ms ||
               rule.repeat_ms>input::SequenceProgram::maximum_window_ms || rule.pattern.count!=1 ||
               rule.pattern.steps[0].edge!=input::ControlEdge::press || channel(rule.pattern.steps[0])>=18 ||
               (rule.pattern.required_tags!=1 && !rule.after_release))return "unsupported native repeat policy";
            const auto control=channel(rule.pattern.steps[0]);
            if((control<16?!(definition.capture_buttons&(1u<<control)):!(definition.capture_triggers&(1u<<(control-16)))) ||
               (rule.cancel_controls&(1u<<control)) ||
               std::find(definition.control_order.begin(),definition.control_order.end(),control)==definition.control_order.end())
                return "native repeat needs its captured original control";
            needs_repeats=needs_gestures=true;
        }
        if(balance_turn(rule.action)) {
            if(!definition.balance || rule.pattern.required_tags!=8 || !rule.pattern.count ||
               rule.pattern.count>input::SequenceProgram::maximum_steps || rule.pattern.opposed_axis)
                return "a balance turn requires a declared policy and original supported balance press";
            const auto terminal=rule.pattern.steps[rule.pattern.count-1];
            const auto control=channel(terminal);
            if(terminal.edge!=input::ControlEdge::press || control>=18 ||
               (control<16?!(definition.capture_buttons&(1u<<control)):!(definition.capture_triggers&(1u<<(control-16)))))
                return "a balance turn requires a captured terminal press";
        }
        if(balance_action(rule.action) && (!definition.balance || !rule.pattern.opposed_axis ||
           (rule.pattern.required_tags!=1 && rule.pattern.required_tags!=2)))
            return "balance requires a declared policy and original opposing throws";
        if(rule.action!=Action::grab && rule.action!=Action::move && !rail_action(rule.action) && !flip_identity(rule.action) && !held_action(rule.action) && !balance_action(rule.action) && !balance_turn(rule.action))
            return "unsupported native action";
        if(rule.after_release && (held_action(rule.action) || balance_action(rule.action) || balance_turn(rule.action) || (rule.pattern.required_tags!=2 && rule.pattern.required_tags!=4)))
            return "a released-pop follow-up requires an original ground or rail action";
        if(rule.decision_controls&~0x3ffffu || (rule.decision_controls && !selected_launch(rule.action)))
            return "invalid decision dependency controls";
        if(selected_launch(rule.action) && rule.pattern.required_tags!=2)
            return "script-selected setup requires original ground input";
        if(held_action(rule.action)) {
            // The terminal physical press owns this hold and its exact release.
            if(!rule.pattern.count || rule.pattern.count>input::SequenceProgram::maximum_steps)
                return "invalid held gesture sequence";
            const auto terminal=rule.pattern.steps[rule.pattern.count-1];
            if(terminal.source!=input::ControlSource::buttons || terminal.edge!=input::ControlEdge::press ||
               terminal.code<4 || terminal.code>15 || !(definition.capture_buttons&(1u<<terminal.code)))
                return "a held gesture requires a captured terminal button press";
            for(unsigned control=0;control<18;++control)if(rule.decision_controls&(1u<<control)) {
                if(std::find(definition.control_order.begin(),definition.control_order.end(),control)==definition.control_order.end() ||
                   (control<16?!(definition.capture_buttons&(1u<<control)):!(definition.capture_triggers&(1u<<(control-16)))))
                    return "decision dependencies must be observed and captured";
            }
            needs_gestures=true;
        }
        rules[index]=rule.pattern;rules[index].command=static_cast<std::uint32_t>(index+1);
        if(rule.pressed_again) {
            if(!definition.double_press_ms || rule.pattern.count!=1 || rule.pattern.required_tags!=1 ||
               rule.pattern.steps[0].source!=input::ControlSource::buttons ||
               rule.pattern.steps[0].edge!=input::ControlEdge::press)
                return "a second press needs one airborne button press and a time between the two";
            rules[index].required_tags|=pressed_again_tag;
        }
        if(rule.modifier) {
            const auto code=*rule.modifier;
            const auto* turn=rule.action==Action::move?moves::find(rule.move):nullptr;
            const bool thrown=turn && turn->kind==moves::Kind::body_flip && rule.pattern.count;
            if((!flip_identity(rule.action) && rule.action!=Action::move) || code<4 || code>15 || !(definition.capture_buttons&(1u<<code)) ||
               (!thrown && (rule.pattern.count!=1 || rule.pattern.steps[0].source!=input::ControlSource::buttons ||
               rule.pattern.steps[0].code==static_cast<std::int16_t>(code) ||
               rule.pattern.steps[0].edge!=input::ControlEdge::press)))
                return "a flip modifier requires a distinct captured button";
            rules[index].required_tags|=1u<<(18+code-4);
        }
        if(rule.direction)rules[index].required_tags|=1u<<(8+*rule.direction);
    }
    if(definition.air_sticks.size()>air_sticks.size())return "too many held stick bindings";
    std::uint32_t stick_controls{};
    for(const auto& stick:definition.air_sticks) {
        if(!stick.valid() || !(definition.capture_buttons&(1u<<stick.control)) ||
           (stick_controls&(1u<<stick.control)) ||
           std::find(definition.control_order.begin(),definition.control_order.end(),stick.control)==definition.control_order.end())
            return "held stick input requires one captured original button";
        stick_controls|=1u<<stick.control;
        if(stick.prepare_control && (!(definition.capture_buttons&(1u<<*stick.prepare_control)) ||
           std::find(definition.control_order.begin(),definition.control_order.end(),*stick.prepare_control)==definition.control_order.end()))
            return "held stick preparation requires a captured original button";
        // A held stick turns a flight, so a move on the ground can share its button.
        for(const auto& rule:definition.rules)
            for(std::size_t i=0;i<rule.pattern.count;++i)
                if(!(rule.action==Action::move && rule.pattern.required_tags==2) && channel(rule.pattern.steps[i])==stick.control)
                    return "a held stick source cannot also select another action";
    }
    const auto compiled=input::SequenceProgram::make(std::span(rules).first(definition.rules.size()));
    if(!compiled)return "invalid input sequence rule";
    std::shared_ptr<const skater_actions::NativeGestureCatalog> catalog;
    if(needs_gestures) {
        tricks::prepare_trick_gestures();
        catalog=tricks::native_gesture_catalog();
        if(!catalog)return "installed native gesture catalog is unavailable";
        for(const auto& rule:definition.rules) {
            if(!held_action(rule.action))continue;
            for(const int id:{1,16}) {
                if(!selected_launch(rule.action) && id!=(rule.action==Action::nollie?16:1))continue;
                bool found{};
                for(const auto& recipe:catalog->prepared) {
                    if(recipe.native_id!=id || recipe.nollie!=(id==16) ||
                       recipe.context!=(rule.pattern.required_tags==4?skater_actions::NativeGestureContext::from_grind:
                           skater_actions::NativeGestureContext::ground))continue;
                    skater_actions::StickPlayback validation;
                    if(validation.start(recipe.steps,0,true)){found=true;break;}
                }
                if(!found)return "the requested installed native gesture is unavailable";
            }
        }
    }
    if(needs_repeats)for(const auto& rule:definition.rules) {
        if(rule.repeat_limit==1)continue;
        const auto id=flip_identity(rule.action)->ordinary;
        bool found{};
        for(const auto& recipe:catalog->prepared) {
            if(recipe.native_id!=id || recipe.nollie || recipe.context!=skater_actions::NativeGestureContext::ground)continue;
            skater_actions::StickPlayback validation;
            if(validation.start_endpoint_hold(recipe.held_air_steps,0)){found=true;break;}
        }
        if(!found)return "the requested installed held gesture is unavailable";
    }
    if(!control_observer::add_listener(physics_step))return "native physics observation unavailable";
    auto next=std::make_shared<Compiled>(Compiled{std::move(definition),*edges,*compiled,std::move(catalog)});
    NoBailSkater owner_now{};
    const auto observed=frame(now,owner_now);
    if(!observed.binding.valid || !observed.binding.owner_generation)return "original native control observation unavailable";
    logging::Locked lock(mutex);
    if(program && plugin!=owner)return "another plugin owns native input";
    // Retire invalid ownership, but preserve a working program if the requested
    // destination is occupied. Reserve that output before cancelling its actor.
    if(program && (!same_rider(observed.binding,owner_now) || !current_locked() ||
                   !actor::available(session)))clear_locked();
    const bool replacing=static_cast<bool>(program);
    const auto acquired=replacing?session:actor::acquire_session();
    if(!acquired)return "another native action session is active";
    actor::tick(acquired,true);
    if(!actor::available(acquired)) {
        if(replacing)clear_locked();else actor::release_session(acquired);
        return "native action service is unavailable";
    }
    const auto acquired_grab=needs_grab?(grab_service?grab_service:grabs::acquire_session()):0;
    if(needs_grab) {
        grabs::tick(acquired_grab,true);
        if(!grabs::available(acquired_grab)) {
            if(acquired_grab!=grab_service)grabs::release_session(acquired_grab);
            if(!replacing)actor::release_session(acquired);
            return "native grab service is unavailable or owned";
        }
    }
    const auto acquired_held=needs_repeats?(held_service?held_service:held::acquire_session()):0;
    if(needs_repeats && !acquired_held) {
        if(acquired_grab!=grab_service)grabs::release_session(acquired_grab);
        if(!replacing)actor::release_session(acquired);
        return "native held-flip observation is owned";
    }
    const auto acquired_contacts=next->definition.observe_contacts && native_contacts::start(owner_now.base)?
        native_contacts::acquire():0;
    if(next->definition.observe_contacts && !acquired_contacts) {
        if(acquired_held!=held_service)held::release_session(acquired_held);
        if(acquired_grab!=grab_service)grabs::release_session(acquired_grab);
        if(!replacing)actor::release_session(acquired);
        return "native contact observation unavailable";
    }
    auto [output_owner,error]=input::pad_outputs().reserve(owner,next->definition.controller,now);
    if(!output_owner) {
        native_contacts::release(acquired_contacts);
        if(acquired_held!=held_service)held::release_session(acquired_held);
        if(acquired_grab!=grab_service)grabs::release_session(acquired_grab);
        if(!replacing)actor::release_session(acquired);
        return error;
    }
    if(replacing) {
        actor::cancel(ticket);
        if(program->definition.controller!=next->definition.controller)
            input::pad_outputs().release_reservation(plugin,program->definition.controller,reservation);
    }
    cancel_grab();
    if(grab_service!=acquired_grab)grabs::release_session(grab_service);
    grab_service=acquired_grab;
    if(held_service!=acquired_held)held::release_session(held_service);
    held_service=acquired_held;cancel_repeat();cancel_rail();rail.reset();
    rail.observe(observed.binding);neutral_delivery={};
    if(held_service)held::tick(held_service,owner_now.base,true);
    native_contacts::release(contact_subscription);contact_subscription=acquired_contacts;
    if(turn_wait.parent)note_turn("reconfigured",now);
    plugin=owner;revoked_plugin.clear();revocation=nullptr;
    program=std::move(next);session=acquired;reservation=output_owner;
    cancel_owned_balance_bail();
    balance.reset();balance_until=0;balance_entry_direction=0;balance_handoff=false;pending_balance={};
    support_turn_until=support_turn_sequence=0;support_turn_control=18;reserved_turn={};conflicted_turn={};balance_input={};
    declined_turn={};
    air_motion_pending.store(false,std::memory_order_release);
    pitch_rig.store(0,std::memory_order_release);
    air_motion={};air_receipt={};contact_hold={};lip_lt={};rollout_available=false;last_air_motion_sequence=rail_motion_episode=late_refused=0;air_sticks={};pending_rail_launch={};rail_launch_cursor=0;reset_resistance();
    if(program->definition.balance)balance.emplace(*program->definition.balance,
        program->definition.support_turn.value_or(skater_control::SupportTurnPolicy{}));
    cancel_move(now);double_tap={};
    rider=owner_now;rider_generation=observed.binding.owner_generation;progress={};progress.enabled=true;progress.session=session;
    grab_mode_sequence=0;
    rail_button.reset();rail_x_window={};
    journal.reset();physics_history.reset();presses.reset();held_trigger=0;previous={};direction=0;unread_throw={};unread_press={};baselined=false;ticket=0;rail_exit={};air_flip={};captured={};captured_binding={};captured_push_contact=captured_switch_contact=false;captured_return_contacts=0;reset_push();walk={};
#if defined(DINGOSDK_DEV_TOOLS)
    packet_order={};
#endif
    gesture_playback.cancel();gesture_clock={};gesture_tick=0;gesture_step=observed.binding.physics_step;
    gesture_setup_delivered=gesture_observation_current=false;gesture_origin={};physical_at=now;pending_decision={};control_versions={};
    launch_frame={};launch_live=launch_release_sent=launch_jump_observed=air_gesture=false;air_gesture_conflicts=0;rail_release.reset();retired_rail_controls=0;
    progress.walk_controls=program->definition.walk_controls;
    progress.activation_cursor=journal.tail_cursor().after;
    const auto physics=physics_history.tail_cursor();
    progress.physics_cursor={session,physics.epoch,physics.after};

#if defined(DINGOSDK_DEV_TOOLS)
    rejected_input_edges=0;
#endif
    entry_intent.start(observed.binding);
    selected.store(program->definition.controller);
    return {};
}
TurnJournal drain_turn_journal() noexcept {
    logging::Locked lock(mutex);
    auto rows=turn_journal;turn_journal={};return rows;
}
void release(std::string_view owner) noexcept {
    logging::Locked lock(mutex);
    if(program && plugin==owner)clear_locked();
}
void cancel_all() noexcept {logging::Locked lock(mutex);clear_locked("native input lifecycle ended");}
void tick(std::uint64_t now,bool permitted) noexcept {
    if(selected.load()==no_controller)return;
    logging::Locked lock(mutex);
    if(!program)return;
    if(!permitted){clear_locked("native gameplay input is no longer permitted");return;}
    if(!current_locked()){clear_locked(reservation_loss_locked());return;}
    NoBailSkater owner_now{};const auto observed=frame(now,owner_now);
    if(const auto why=rider_refusal(observed.binding,owner_now,observed.refusal)){clear_locked(why);return;}
    check_pending_observation(observed,now);
    // Report expiry even while physics is paused; a client tick never executes
    // the queued write or restores the physical input claim.
    if(air_motion_pending.load(std::memory_order_relaxed) && now>=air_motion.request.valid_until) {
        air_motion_pending.store(false,std::memory_order_release);air_motion={};
        air_receipt.state=AirMotionReceipt::State::refused;air_receipt.at=now;
        air_receipt.reason="deadline";
    }
    (void)refresh_balance_input(observed.action,now);
    refresh_turn_reservation(observed,now);
    check_turn_wait(observed.action,now);
    actor::tick(session,true); // Asset discovery stays on the client thread.
    if(grab_service)grabs::tick(grab_service,true);
    if(held_service)held::tick(held_service,rider.base,true);
    native_moves::tick(rider.base,true);
    if(!actor::available(session))clear_locked("native action service became unavailable");
    else if(grab_service && !grabs::available(grab_service))clear_locked("native grab service became unavailable");
}
std::optional<Binding> binding(std::string_view owner,std::uint64_t now) noexcept {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !current_locked() || !captured.known ||
       now<captured.at || now-captured.at>150)return std::nullopt;
    NoBailSkater current_owner{};
    const auto observed=frame(now,current_owner);
    if(!same_rider(observed.binding,current_owner))return std::nullopt;
    return Binding{session,physics_history.tail_cursor().epoch,rider_generation,
        program->definition.controller,key(rider)};
}
std::optional<Status> status(std::string_view owner,std::string* why) noexcept {
    logging::Locked lock(mutex);
    if(why)why->clear();
    if(!program || plugin!=owner) {
        if(why && !program && revoked_plugin==owner && revocation)*why=revocation;
        return std::nullopt;
    }
    if(!current_locked()) {
        if(why)*why=reservation_loss_locked();
        return std::nullopt;
    }
    auto result=progress;
    result.decision_dependency=pending_decision.dependency;
    result.delivery=actor::delivery(rider,ticket);
    if(balance)result.balance=balance->receipt(physical_at);
    return result;
}
std::optional<StepPage> steps(std::string_view owner,std::optional<StepCursor> cursor,std::uint64_t now) noexcept {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !current_locked())return std::nullopt;
    NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
    if(!same_rider(observed.binding,current_owner))return std::nullopt;
    StepPage page;
    const auto tail=physics_history.tail_cursor();
    page.cursor={session,tail.epoch,tail.after};
    if(!cursor)return page; // Subscribe at the current tail, without implicit replay.
    if(cursor->session!=session){page.state=StepPage::State::reset;return page;}
    const auto read=physics_history.read({cursor->epoch,cursor->after},page.rows);
    using State=decltype(physics_history)::ReadStatus;
    if(read.status==State::invalidated){page.state=StepPage::State::reset;return page;}
    if(read.status==State::ahead){page.state=StepPage::State::ahead;return page;}
    page.state=StepPage::State::ready;page.cursor={session,read.next.epoch,read.next.after};
    page.count=read.count;page.lost=read.lost;
    if(!page.lost && balance && balance->switching())
        for(std::size_t i=0;i<page.count;++i)balance->read_switch(page.rows[i].frame,page.rows[i].balance);
    return page;
}
std::uint64_t flight_press_at(const Press& press) noexcept {
    const auto& from=press.origin;const auto& now=press.current;
    return press.control.source==input::ControlSource::triggers && press.control.code==1 && !press.balance_episode &&
        from.valid && !from.airborne && now.valid && now.airborne && now.airborne_started_known &&
        from.owner==now.owner && from.owner_generation==now.owner_generation && from.air_departure==now.air_departure &&
        from.airborne_episode!=UINT64_MAX && now.airborne_episode==from.airborne_episode+1?
        std::max(press.at,now.airborne_started_at):press.at;
}
std::optional<Press> press(std::string_view owner,unsigned control,std::uint64_t sequence,
        bool claim,std::uint64_t now,bool next) noexcept {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || control>=18 || !current_locked() || (next && claim))return std::nullopt;
    NoBailSkater owner_now{};const auto observed=frame(now,owner_now);
    if(!same_rider(observed.binding,owner_now))return std::nullopt;
    const auto lease_owner=[&]() -> std::uint64_t {
        if(control!=12 || sequence || claim || next || (captured.origin.valid && observed.action.valid) ||
           gesture_playback.busy() || pending_decision.active || (balance && balance->reserve_vertical()) ||
           (reserved_turn.sequence && now<reserved_turn.valid_until))return 0;
        if(push_transition.published_read(observed,now))return observed.binding.owner_generation;
        return push_transition.retaining(observed,now)?observed.binding.owner_generation:0;
    };
    const auto baseline=[&](bool lost=false) {
        Press value;value.capture=captured;value.observed_at=now;value.current=observed.action;
        value.push_lease_owner=lease_owner();
        value.cursor=journal.tail_cursor().after;value.tail=value.cursor;value.lost=lost;return value;
    };
    const auto events=journal.events();
    if(next && !events.empty() && sequence<events[0].sequence-1)return baseline(true);
    if(next && sequence>journal.tail_cursor().after)return baseline(true);
    const auto& latest=presses.get(control);
    PressRecord retained{};
    if(!next && (!sequence || sequence==latest.press.sequence))retained=latest;
    else {
        const auto channel=press_channels()[control];
        for(const auto& event:events) {
            if(event.token.source!=channel.source || event.token.code!=channel.code)continue;
            if(!retained.press.sequence) {
                if(event.token.edge!=input::ControlEdge::press ||
                   (next?event.sequence<=sequence:event.sequence!=sequence))continue;
                retained.press=event;retained.owner=event.owners;
            } else if(event.token.edge==input::ControlEdge::release) {
                retained.release=event;retained.released=true;break;
            } else break;
        }
        if(retained.press.sequence==latest.press.sequence)retained=latest;
    }
    if(!retained.press.sequence) {
        if(claim || sequence || next)return std::nullopt;
        return baseline(); // Current observation, never a startup-held edge.
    }
    if((claim && (!sequence || !retained.press.origin.valid)) || now<retained.press.at)return std::nullopt;
    // Nor is one made for a jump out of a Manual a move of that Manual.
    if(claim && retained.owner!=1 && program->definition.press_wait && retained.press.balance_episode &&
       (control==13 || control==14) && pressed_for_jump(retained.press))return std::nullopt;
    if(retained.press.origin.valid && (retained.press.origin.owner!=observed.binding.owner ||
       retained.press.origin.owner_generation!=observed.binding.owner_generation))return std::nullopt;
    // An uncorrelated edge remains readable so ordered consumers can advance.
    // It can never be claimed or gain authority from the current observation.
    // RT still down since before the edge now belongs to the flight, also when it
    // turned the board on the way there. A turn that goes on keeps it.
    const auto& flight=observed.action;
    if(claim && control==17 && retained.press.sequence==latest.press.sequence && !retained.released &&
       held_over_edge(retained.press,flight) && now>=flight.airborne_started_at &&
       now-flight.airborne_started_at<=transfer_guide::blocked_press_ms) {
        const auto edge=flight.airborne_started_at;
        const bool turned=retained.owner==2 && retained.press.sequence==support_turn_sequence &&
            !reserved_turn.sequence && (!balance || !balance->support_turn_active());
        const bool old=!retained.owner && edge-retained.press.at>transfer_guide::early_press_ms;
        if((turned && presses.pass(17,retained.press.sequence,2,1,edge)) ||
           (old && presses.claim(17,1,edge,now,
               [](std::span<const std::uint64_t> footprint){return journal.consume(footprint,1);}))) {
            retained.owner=1;held_trigger=retained.press.sequence;
        }
    }
    if(claim && retained.owner!=1) {
        if(now-retained.press.at>input::SequenceProgram::maximum_window_ms)return std::nullopt;
        const auto consume=[&](std::span<const std::uint64_t> footprint){return journal.consume(footprint,1);};
        if(retained.press.sequence==latest.press.sequence) {
            if(!presses.claim(control,1,retained.press.at,now,consume))return std::nullopt;
        } else {
            // A completed older press remains claimable in the same journal.
            // Never create a second held owner or reconstruct a missing release.
            if(!retained.released)return std::nullopt;
            const std::array footprint{retained.press.sequence,retained.release.sequence};
            if(!consume(footprint))return std::nullopt;
        }
        retained.owner=1;
    }
    Press result;
    result.control=retained.press.token;result.sequence=retained.press.sequence;result.at=retained.press.at;
    result.direction=retained.press.direction;
    result.release_sequence=retained.release.sequence;result.release_at=retained.release.at;result.observed_at=now;
    result.cursor=retained.press.sequence;result.tail=journal.tail_cursor().after;result.origin=retained.press.origin;result.current=observed.action;
    result.release_origin=retained.release.origin;result.capture=captured;
    if(control==17 && retained.press.landing_step && !retained.owner && !retained.released &&
       retained.press.sequence==latest.press.sequence)
        result.landing_truck=landing_truck(retained.press,observed.action,now);
    result.balance_episode=retained.press.balance_episode;
    result.push_lease_owner=lease_owner();
    result.direct_candidate=retained.press.sequence==latest.press.sequence && direct_candidate(control,retained);
    result.released=retained.released;result.claimed=retained.owner==1;result.turned=retained.owner==2;return result;
}
std::string decide(std::string_view owner,Decision decision,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !current_locked() || !pending_decision.active)
        return "no owned held command awaits selection";
    auto& pending=pending_decision;
    const auto& gesture=progress.gesture;
    if(!decision.press || decision.press!=gesture.press_sequence || decision.release!=gesture.release_sequence ||
       decision.through<pending.dependency || decision.through<pending.through ||
       decision.through>journal.tail_cursor().after)return "physical selection evidence changed";
    if(pending.release_delivered)return "native release is already delivered";
    if(now<gesture.pressed_at || (!pending.acknowledged && now-pending.asked_at>150)) {
        cancel_gesture();return "initial action selection expired";
    }
    const auto at=gesture.release_sequence?gesture.released_at:now;
    if(decision.valid_until && (decision.valid_until<=at ||
       (decision.valid_until>now && decision.valid_until-now>input::SequenceProgram::maximum_window_ms)))
        return "selection validity is outside its original input window";
    NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
    if(same_rider(observed.binding,current_owner) && !observed.action.valid && actor::permits_gesture(session,rider))
        return "native action publication pending";
    if(same_rider(observed.binding,current_owner) && observed.action.valid)follow_stance(observed.action);
    if(!same_rider(observed.binding,current_owner) || (!held_ground(observed.action) && !held_truck(observed.action)) ||
       !held_stance(observed.action) ||
       !actor::permits_gesture(session,rider)){cancel_gesture();return "native held action ownership changed";}
    if(decision.action && !launch_action(*decision.action))return "unsupported held action selection";
    if(decision.action) {
        const auto id=*decision.action==Action::nollie?16:1;
        if((!gesture_playback.busy() || gesture.native_id!=id) && !start_recipe(*decision.action,observed.action))
            return "installed native gesture unavailable";
    } else {
        gesture_playback.cancel();launch_live=launch_release_sent=launch_jump_observed=air_gesture=false;air_gesture_conflicts=0;
        progress.gesture.native_id=0;
        progress.gesture.phase=GestureDelivery::Phase::unsupported;
    }
    pending.acknowledged=true;pending.through=decision.through;pending.valid_until=decision.valid_until;
    if(!decision.action && gesture.release_sequence)pending.active=false;
    return {};
}
namespace {
bool unselected_air(const skater_control::Frame& value) noexcept {
    return value.valid && value.airborne && value.state==201 && !value.contacts &&
        value.mode<=2 && !value.rail_family && value.flip_known && value.flip_id==-1;
}
// Only the RT velocity path can use a confirmed rail exit. A selected
// flip, an ordinary Ollie and a contact/preparation request stay excluded.
bool velocity_air(const skater_control::Frame& value,bool rail_drop) noexcept {
    if(unselected_air(value))return true;
    return rail_drop && value.state==201 && !value.contacts && value.mode<=2 &&
        skater_control::rail_pop_jump(value.flip_id) && value.flip_id==rail_exit.origin.flip_id &&
        rail_exit.initialized(value)>=0;
}
bool same_air_motion(const skater_control::Frame& before,const skater_control::Frame& after,
        bool rail_drop=false) noexcept {
    return velocity_air(before,rail_drop) && velocity_air(after,rail_drop) && before.flip_id==after.flip_id && before.owner==after.owner &&
        before.owner_generation==after.owner_generation && before.contact_generation==after.contact_generation &&
        before.action_generation==after.action_generation && before.mode_generation==after.mode_generation &&
        before.airborne_episode==after.airborne_episode && before.air_departure==after.air_departure &&
        before.selection_object==after.selection_object && after.physics_step>=before.physics_step &&
        after.sampled_at>=before.sampled_at;
}
// The launch's own pop is left to finish by itself before the guide steers: it
// lasts 180 ms. The quick jump a tap gives on a rail (31) stays selected for 440
// to 770 ms, most of a drop (AC322), so the guide works under it as under a flip.
bool launch_pop(std::int32_t id) noexcept {return id==1 || id==16;}
// A guided transfer may also start under a flip of ours.
bool guided_air(const skater_control::Frame& value) noexcept {
    return value.valid && value.airborne && value.state==201 && !value.contacts && value.mode<=2 &&
        !value.rail_family && value.flip_known && !launch_pop(value.flip_id);
}
// The press began this flight, or came on the ground just before it. A board
// caught in the air starts its flight from the walking state.
bool guided_press(const Event& edge,const skater_control::Frame& current) noexcept {
    const auto& origin=edge.origin;
    if(origin.air_departure!=current.air_departure)return false;
    if(origin.airborne)return origin.airborne_episode==current.airborne_episode;
    const bool foot=origin.state==offboard;
    return origin.airborne_episode!=UINT64_MAX && current.airborne_episode==origin.airborne_episode+1 &&
        (foot || (origin.state>=100 && origin.state<=103)) && current.airborne_started_known &&
        edge.at<=current.airborne_started_at &&
        current.airborne_started_at-edge.at<=(foot?transfer_guide::foot_press_ms:transfer_guide::early_press_ms);
}
// One continuous flight, whatever trick is selected during it.
bool same_transfer(const skater_control::Frame& before,const skater_control::Frame& after) noexcept {
    return before.valid && after.valid && before.owner==after.owner &&
        before.owner_generation==after.owner_generation && before.airborne && after.airborne &&
        !after.contacts && !after.rail_family && (after.state==200 || after.state==201) &&
        before.airborne_episode==after.airborne_episode && before.air_departure==after.air_departure &&
        after.physics_step>=before.physics_step && after.sampled_at>=before.sampled_at;
}
// The submitted Spine Transfer or Acid Drop still steers this flight.
bool guided_flight(const skater_control::Frame& current) noexcept {
    return pitch_rig.load(std::memory_order_relaxed) && pitch_request.face.guide.on &&
        air_receipt.state==AirMotionReceipt::State::submitted &&
        air_receipt.sequence==pitch_request.sequence && same_transfer(air_receipt.frame,current);
}
// A grab leaves the board's path to the guide: a held one lasts past the lip,
// and its input record lasts to the ground. Only our own grab in this flight.
bool guided_grab(const skater_control::Frame& current) noexcept {
    return grab_input.active && same_grab_flight(grab_input.origin,current) &&
        grab_service && grabs::available(grab_service);
}
bool gesture_owns_motion() noexcept {
    return gesture_playback.busy() || pending_decision.active;
}
bool handoff_pop(const AirMotionRequest& request,const skater_control::Frame& current,
        std::uint64_t now,bool neutral_only) noexcept {
    // The launch button may have been pressed again. Use the delivered release
    // and continuous physics proof, never the latest button slot as the launch.
    const auto& gesture=progress.gesture;
    if(!launch_live || !launch_release_sent || !launch_jump_observed || air_gesture ||
       !gesture_origin.valid || gesture_origin.airborne || gesture_origin.rail_family ||
       (gesture.native_id!=1 && gesture.native_id!=16) || gesture.phase!=GestureDelivery::Phase::releasing ||
       !gesture.release_sequence || request.sequence<=gesture.release_sequence ||
       !decision_current(now) || (pending_decision.active && !pending_decision.release_delivered) ||
       current.owner!=gesture_origin.owner || current.owner_generation!=gesture_origin.owner_generation ||
       gesture_origin.airborne_episode==UINT64_MAX || current.airborne_episode!=gesture_origin.airborne_episode+1 ||
       current.air_departure!=gesture_origin.air_departure || !held_stance(current) ||
       !same_air_motion(launch_frame,current) || launch_frame.physics_step!=current.physics_step ||
       !(neutral_only?gesture_playback.finish_neutral_tail():
         gesture_playback.handoff_delivered_pop(gesture_tick,now)))return false;
    progress.gesture.phase=GestureDelivery::Phase::delivered;
    pending_decision={};
    return true;
}
enum class MotionCheck { exclusive,pop_submission,post_grab_pitch,rail_approach,guided_transfer,rail_ride,held_at_wall,left_wall,late_launch };
// A rail rule already consumed this exact press. Only that same held
// method may use a cleared horizontal approach, never an unrelated
// motion or a second input claim. Repeat at the native writer.
// How the rest of a jump is asked to lead to a rail.
struct RailSteer {
    std::array<float,3> velocity{};
    float seconds{}; // Until he is down at the rail.
    float kept{};    // How much longer that is than without.
    // A flip leaves the board up to 0.25 m beside him, and it is back under him about 0.45 s
    // after the game has the new path. With less of the jump left he came down beside the
    // rail and fell (AC485, six of six). So he then goes on from about the top of his jump,
    // as the plain jumps there did, all caught. Only as much as is needed.
    static constexpr float settles=.45f,lift=1.2f,top=-.13f;
    // The board's own place and speed say little about his path while it turns.
    static constexpr float swing=.6f,swing_speed=3.f;
    static constexpr std::uint64_t turning=300;
    static constexpr float off_path=1.5f;    // Steered by something else since the takeoff.
    static constexpr float change=2.5f;      // Most the board's measured speed is off the request.
    // After a flip he also comes down sooner and further beside the rail than his path does.
    // The game bends the path itself so that his body would meet the rail at the rail's own
    // height, whatever speed is asked for sideways (45 of 50 rides, AC485 to AC497). The board
    // hangs this far under him then, so it is down when part of the way is still missing.
    static constexpr float hangs=.84f;
    static constexpr float catches=.31f;    // So far beside the rail it still took him, .33 was a fall.
    static constexpr float a_step=.06f;     // And it takes him a step before he is down.
    static constexpr float highest=.60f,longest=.20f; // More would show: 2 cm up, and time in the air.
    bool reaches=true; // Otherwise he comes down just beside the rail, which is a fall.
    // How far beside him the board still is so long after the request.
    static float swung(float after) noexcept {return std::clamp(.29f-.45f*after,0.f,.27f);}
    static float falls(float up,float drop) noexcept {
        constexpr float g=transfer_guide::path_gravity;
        return (up+std::sqrt((std::max)(0.f,up*up+2*g*drop)))/g;
    }
    // `beside` is the way to the rail after a flip, or nothing without one. `sooner` is how
    // much higher than at the end of `left` he is when the board meets the rail.
    RailSteer(const std::array<float,3>& path,float left,std::optional<float> beside={},float sooner=0) noexcept:
        velocity(path),seconds(left) {
        constexpr float g=transfer_guide::path_gravity;
        if(!(left>0))return;
        const float drop=.5f*g*left*left-velocity[1]*left;
        if(velocity[1]<top && left<settles) {
            const float wanted=(std::min)({.5f*g*settles-drop/settles,velocity[1]+lift,top});
            if(wanted>velocity[1]){velocity[1]=wanted;seconds=falls(wanted,drop);}
        }
        if(beside) {
            const float board=drop-sooner;
            const auto gets_there=[&](float up) noexcept {
                const float met=falls(up,board)-a_step;
                return met>0 && *beside*(1-met/falls(up,board+hangs))+swung(met)<=catches;
            };
            float up=velocity[1];
            while(!gets_there(up) && up<highest)up=(std::min)(up+.05f,highest);
            reaches=gets_there(up) && falls(up,drop)-left<=longest;
            if(reaches && up>velocity[1]){velocity[1]=up;seconds=falls(up,drop);}
        }
        kept=seconds-left;
    }
};
bool owns_rail_approach(const AirMotionRequest& request,const skater_control::Frame& current,
                       const NoBailSkater& owner,std::uint64_t now) noexcept {
    // A held trigger is eligible only if it submitted Level Out before
    // the Y edge. The writer requires that exact LT to remain down.
    if(captured.controls.triggers) {
        if(request.control!=15 || captured.controls.triggers!=1 ||
           !lip_lt_matches(request.sequence,rail_input.pressed_at,current))return false;
    } else if(lip_lt.y && lip_lt.y==request.sequence)return false;
    // A quick tap steers him as a held button does, as long as it still counts.
    const bool tapped=request.late_launch && entry_intent.tapped;
    // The rail rule refuses a press under the jump's own stick playback or a flip. The
    // held back drift is the game's own and goes with both, so the press is enough for it.
    if((!request.late_launch && (!rail_input.active || !rail.active() || !rail_input.sequence ||
       rail_input.sequence!=request.sequence || rail_input.control.source!=input::ControlSource::buttons ||
       static_cast<unsigned>(rail_input.control.code)!=request.control)) || !captured.known ||
       captured.pad.buttons!=(tapped?0u:1u<<request.control) || !same_air_motion(captured.origin,current) ||
       request.face.lip || request.redirect_clear || request.limits.elapsed>.05f || request.limits.cadence>.00001f ||
       request.limits.position>(request.late_launch?RailSteer::swing:.25f) ||
       request.limits.velocity>(request.late_launch?RailSteer::swing_speed:.60f))
        return false;
    const auto& key_press=presses.get(request.control);
    // A press for a held back takeoff can come while the jump's own trick still shows,
    // or in the jump's last steps on the ground.
    if(key_press.owner || key_press.released!=tapped || key_press.press.sequence!=request.sequence ||
       !(request.late_launch?guided_press(key_press.press,current):
         same_air_motion(key_press.press.origin,current)))return false;
    const auto intent=rail_entry(owner,now);
    if(intent.decision!=RailEntryDecision::allow || intent.sequence!=request.sequence ||
       intent.at!=captured.at || intent.step!=current.physics_step || intent.session!=session ||
       intent.owner_generation!=current.owner_generation)return false;
    // Holding back the drift leaves the game's own aim at the rail in place, for the
    // whole flight (AC477, ten of ten). Nothing steers him there any more.
    const auto target=grind_target::read();
    return target && target->available && (request.late_launch || !target->targeting);
}
// Takeoff assistance that was held back, until the button asks for it.
struct UnaidedLaunch {
    NoBailSkater owner{};
    std::uint64_t session{},generation{},at{},episode{},departure{};
    std::array<float,3> shift{};
    float seconds{};
    std::array<float,3> velocity{}; // His own at the takeoff. Nothing when it is not known.
    static constexpr float fastest=1.70f,shortest=.12f; // Metres a second sideways, seconds left.
    static constexpr float catches=.10f; // So far beside the rail the game still took it in AC455.
    static constexpr unsigned most_tries=3;
    explicit operator bool() const noexcept {return at!=0;}
};
std::mutex unaided_mutex; // Held for a copy only.
UnaidedLaunch unaided_note{};
UnaidedLaunch unaided{}; // The program's own, under its lock.
UnaidedLaunch unaided_asked{}; // The one on its way to the write. It comes back when that is refused.
// A rail beside the spot where he would land. The game aims at one only when the plain
// jump ends within about 0.4 m of it (21 of 21 takeoffs at one kerb, AC359 to AC479).
struct RailReach {
    static constexpr float over=.10f;         // The board over an edge it stands on.
    static constexpr float settled=.45f;      // A launch still swings the measured speed.
    static constexpr float walking=2.f;       // Slower than this he goes nowhere.
    static constexpr float steep=2.f;         // Up against along at the takeoff. The lip has the button there.
    static constexpr float exact=.05f;
    static constexpr std::uint64_t answer_ms=250;
    std::uint64_t episode{},asked_at{},edges_at{},sight_at{},sight_id{};
    std::array<float,3> sight_to{};
    std::array<RailEdge,RailSearch::most_edges> edges{};
    std::size_t count{};
    bool asked{},seen{},clear{};
};
RailReach reach{}; // The program's own, under its lock.
struct ReachMail {
    NoBailSkater owner{};
    RailSearch search{};
    bool wanted{},answered{};
    std::array<RailEdge,RailSearch::most_edges> edges{};
    std::size_t count{};
    std::optional<RailSight> sight;
    std::uint64_t looked{};
    bool clear{};
} reach_mail{}; // Under unaided_mutex.
std::uint64_t reach_ids{}; // Under the program's lock.
#if defined(DINGOSDK_DEV_TOOLS)
LateLaunch late_launch_row{}; // Under unaided_mutex. Written out by the physics step, outside every lock.
void note_late_launch(std::string_view why,std::uint64_t sequence,std::uint64_t step,float left=0,float x=0,float z=0,
        const std::array<float,3>* way=nullptr,float kept=0) noexcept {
    std::lock_guard lock(unaided_mutex);
    auto& row=late_launch_row;
    if(row.sequence==sequence && row.reason==why)return;
    try {row={std::string(why),sequence,step,way?*way:unaided.shift,{x,z},left,kept,true};} catch(...) {}
}
#else
void note_late_launch(std::string_view,std::uint64_t,std::uint64_t,float=0,float=0,float=0,const std::array<float,3>* =nullptr,float=0) noexcept {}
#endif
const char* motion_authority_refusal(const Binding& expected,std::uint32_t cancel_controls,
        const skater_control::Frame& transport,const NoBailSkater& owner,std::uint64_t now,MotionCheck check,
        std::uint64_t landing_reservation=0) noexcept {
    // As guided_transfer, by the very press with which the rail rule is still searching.
    const bool own_rail=check==MotionCheck::rail_ride;
    if(own_rail)check=MotionCheck::guided_transfer;
    if(!program || !program->definition.observe_motion || !current_locked())
        return "motion program ownership is unavailable";
    if(cancel_controls>0x3ffffu || !same_rider(transport,owner) ||
       expected!=Binding{session,physics_history.tail_cursor().epoch,rider_generation,
           program->definition.controller,key(rider)})
        return "motion program binding changed";
    if(!captured.known || now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms)
        return "original motion controller capture expired";
    // Nothing conflicting was down as the hold began, and what is pressed since waits
    // for its end. Right after it that trick begins, and the plant is still read once.
    if(check==MotionCheck::left_wall)return nullptr;
    if(check==MotionCheck::held_at_wall) {
        cancel_controls=0;
        landing_reservation=reserved_turn.sequence; // A turn for the landing takes nothing from the wall.
    }
    // A guided transfer looks at the selected trick itself. A flip keeps its
    // stick playback and its double tap window long after the board is free, so
    // neither may end the guide (AC202 acidcombo1 and 2) or refuse its start.
    const bool late=check==MotionCheck::late_launch;
    if(check!=MotionCheck::guided_transfer && !late && (repeat_input.live ||
       (check!=MotionCheck::pop_submission && gesture_owns_motion())))
        return "native gesture still owns motion";
    const bool carried=check==MotionCheck::guided_transfer && guided_grab(transport);
    if((rail_input.active && check!=MotionCheck::rail_approach && !late && !own_rail) ||
       (grab_input.active && check!=MotionCheck::post_grab_pitch && !carried))
        return "native grab or rail still owns motion";
    // A Manual thrown in a guided flight waits for the ground. Ending the
    // guide for it dropped the board half way through its turn (AC259
    // spineearlycombo4).
    const bool landing=check==MotionCheck::guided_transfer;
    if((pending_balance.match && !(landing && pending_balance.origin.airborne)) ||
       reserved_turn.sequence!=landing_reservation ||
       (balance && balance->busy() && !(landing && balance->prepares_landing())))
        return "native balance or turn still owns motion";
    // A guide turns the rider, and the game plays our own flip on top of it.
    if(!(check==MotionCheck::guided_transfer || late?actor::permits_air_steering(session,rider,ticket,carried):
         actor::permits_gesture(session,rider)))
        return "native action service refused motion";
    const auto controls=static_cast<std::uint32_t>(captured.pad.buttons)|
        (static_cast<std::uint32_t>(captured.controls.triggers)<<16);
    return controls&cancel_controls?"conflicting original motion control is held":nullptr;
}
bool motion_authority_locked(const Binding& expected,std::uint32_t cancel_controls,
        const skater_control::Frame& transport,const NoBailSkater& owner,std::uint64_t now) noexcept {
    return !motion_authority_refusal(expected,cancel_controls,transport,owner,now,MotionCheck::exclusive);
}
const char* air_motion_refusal(const AirMotionRequest& request,const skater_control::Frame& current,
        const NoBailSkater& owner,std::uint64_t now,MotionCheck check=MotionCheck::exclusive) noexcept {
    if(request.control>=18)return "invalid original motion control";
    if(now>=request.valid_until)return "original motion input expired";
    const bool ride=request.face.ride.on;
    const bool guided=(request.control==17 && request.face.guide.on) || ride;
    if(!(guided && check==MotionCheck::guided_transfer?guided_air(current):
         velocity_air(current,request.control==17 && check==MotionCheck::exclusive)))return "native motion requires unselected flight";
    const bool approach=!ride && program && program->definition.rail_entry &&
        request.control==program->definition.rail_entry->control;
    if(approach && (check!=MotionCheck::exclusive || !owns_rail_approach(request,current,owner,now)))
        return "no held rail approach for this flight";
    auto conflicts=request.cancel_controls&~(1u<<request.control);
    if(approach && captured.controls.triggers==1)conflicts&=~(1u<<16);
    if(const auto why=motion_authority_refusal(request.binding,conflicts,
            current,owner,now,approach?(request.late_launch?MotionCheck::late_launch:MotionCheck::rail_approach):
            ride && check==MotionCheck::guided_transfer && rail_input.active && rail_input.sequence==request.sequence?
            MotionCheck::rail_ride:check))return why;
    const auto& original=presses.get(request.control);
    // The rail rule consumes its button's press before any wall is known. A ride may
    // still use that one press, while nobody has claimed it. Queueing claims it.
    const bool rail_press=ride && program && program->definition.rail_entry &&
        request.control==program->definition.rail_entry->control && !original.owner;
    if((!approach && !rail_press && original.owner!=1) || original.press.sequence!=request.sequence)
        return "original motion input claim changed";
    if(original.press.balance_episode || !original.press.origin.valid ||
       original.press.origin.rail_family ||
       original.press.origin.owner!=current.owner ||
       original.press.origin.owner_generation!=current.owner_generation ||
       !((guided && request.control==17 && original.press.sequence==held_trigger)?held_over_edge(original.press,current):
         guided || request.late_launch?guided_press(original.press,current):
            original.press.origin.airborne &&
            original.press.origin.airborne_episode==current.airborne_episode &&
            original.press.origin.air_departure==current.air_departure))
        return "original motion input belongs to another native episode";
    if(original.press.origin.sampled_at>original.press.at ||
       original.press.at-original.press.origin.sampled_at>150 ||
       now<original.press.at || request.valid_until<original.press.at ||
       request.valid_until-(guided && request.control==17 && original.press.sequence==held_trigger?
            current.airborne_started_at:original.press.at)>
           (request.face.steered()?transfer_guide::blocked_press_ms:
            request.contact?PreparedMotionRequest::longest_press_ms:
            request.late_launch?std::uint64_t{1500}:std::uint64_t{150}))
        return "original motion input has invalid observation timing";
    return nullptr;
}
bool air_motion_owner(const AirMotionRequest& request,const skater_control::Frame& current,
        const NoBailSkater& owner,std::uint64_t now) noexcept {
    return !air_motion_refusal(request,current,owner,now,
        request.face.steered()?MotionCheck::guided_transfer:MotionCheck::exclusive);
}
}
std::optional<MotionAuthority> motion_authority(const Binding& expected,
        std::uint32_t cancel_controls,std::uint64_t now) noexcept {
    if(selected.load(std::memory_order_acquire)==no_controller)return std::nullopt;
    logging::Locked lock(mutex);
    if(!program || expected!=Binding{session,physics_history.tail_cursor().epoch,rider_generation,
        program->definition.controller,key(rider)})return std::nullopt;
    NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
    using Phase=prepared_contact_motion::Receipt::State;
    const auto contact=contact_hold.read();
    const auto check=contact.state==Phase::holding?MotionCheck::held_at_wall:
        contact.state==Phase::released && now>=contact.finished_at && now-contact.finished_at<=ContactHold::settle_ms?
        MotionCheck::left_wall:MotionCheck::exclusive;
    if(motion_authority_refusal(expected,cancel_controls,observed.binding,current_owner,now,check))
        return std::nullopt;
    // Preserve the action observation's validity. A coherent transport owner
    // during native publication gaps is not permission to execute an action.
    return MotionAuthority{expected,captured,observed.binding,observed.action};
}
namespace {
// A released ground Ollie finishes its authored flick before the 32-tick
// neutral tail expires. Only RT to a proven deck lip may retire that tail.
// Validate the original A release, selector history and independent launch
// proof before changing playback. Execution repeats the launch proof.
bool checked_ollie_drop(const AirMotionRequest& request,const PhysicsStep& source,
        const skater_control::Frame& current) noexcept {
    const auto& jump=progress.gesture;
    const auto& a=presses.get(12);
    const auto& trigger=presses.get(17).press.origin;
    if(!contact_subscription || channel(gesture_control)!=12 || jump.native_id!=1 ||
       !jump.press_sequence || a.press.sequence!=jump.press_sequence || !a.released ||
       a.release.sequence!=jump.release_sequence || a.release.at>trigger.sampled_at ||
       (captured.pad.buttons&0x1000u) || trigger.state!=201 || trigger.contacts || !trigger.flip_known ||
       (trigger.flip_id!=1 && trigger.flip_id!=-1) || !current.selection_generation ||
       trigger.selection_generation!=current.selection_generation || !unselected_air(source.frame))return false;
    const auto rows=physics_history.events();
    bool pop=false,selected_jump=false;
    for(std::size_t j=rows.size();j>0;--j) {
        const auto& row=rows[j-1];const auto& f=row.frame;
        if(!f.flip_known || f.selection_generation!=current.selection_generation || row.air_flip>=0 ||
           (f.flip_id!=1 && (f.flip_id!=-1 || selected_jump)))return false;
        selected_jump=selected_jump || f.flip_id==1;
        if(!f.airborne){pop=f.state==103 && f.flip_id==1;break;}
    }
    return pop && landing_redirect::dropped(rows,current,source.frame,request,source.motion.root_position,
        request.velocity,false)==landing_redirect::Drop::static_deck;
}
std::string queue_motion_locked(std::string_view owner,const AirMotionRequest& request,
        MotionBoundary boundary,std::uint64_t now) {
    // A guided start refused before any write may try a later step. Anything
    // else still spends its press on the first attempt.
    const bool again=request.face.steered() && request.sequence==last_air_motion_sequence &&
        air_receipt.sequence==request.sequence && air_receipt.state==AirMotionReceipt::State::refused &&
        transfer_guide::retryable(air_receipt.reason) && guided_tries<transfer_guide::longest_tries;
    // So may the way to a rail. Its request holds for one step, and a step that begins
    // between the controller's read and the write took one of nine on AC497.
    const bool rail_again=request.late_launch && late_refused==request.sequence && late_tries<UnaidedLaunch::most_tries;
    if(!program || plugin!=owner || request.control>=18 || !request.sequence || !request.step ||
       (request.sequence<=last_air_motion_sequence && !again && !rail_again) || air_motion_pending.load(std::memory_order_relaxed) ||
       request.cancel_controls>0x3ffffu)return "no available owned motion request";
    if(contact_hold.holding())return "a wall still holds the rider";
    const auto& definition=program->definition;
    if(std::find(definition.control_order.begin(),definition.control_order.end(),request.control)==definition.control_order.end() ||
       (request.control<16?!(definition.capture_buttons&(1u<<request.control)):
            !(definition.capture_triggers&(1u<<(request.control-16)))))
        return "motion input is not captured";
    NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
    // A guide steers from the live pose, under a flip or while the launch's own
    // pop still plays. It needs this flight and a checked wall, no launch profile.
    const bool guided=request.face.steered() && guided_air(observed.action);
    const bool drop=boundary==MotionBoundary::velocity && gesture_owns_motion() && !guided &&
        request.control==17 && request.face.lip && request.redirect_clear;
    const auto check=(boundary==MotionBoundary::preparation || drop)?MotionCheck::pop_submission:
        request.face.steered()?MotionCheck::guided_transfer:MotionCheck::exclusive;
    const auto& ride=request.face.ride;
    if(const auto why=air_motion_refusal(request,observed.action,current_owner,now,check))return why;
    const PhysicsStep* source{};
    for(const auto& candidate:physics_history.events())
        if(candidate.frame.physics_step==request.step) {source=&candidate;break;}
    if(!source || !source->motion.known || !source->motion.root_known ||
       !(guided?guided_air(source->frame) && same_transfer(source->frame,observed.action):
         same_air_motion(source->frame,observed.action,boundary==MotionBoundary::velocity && request.control==17)) || now<source->at ||
       request.valid_until<source->at ||
       // A contact motion measures the skater again at every step, so only the
       // age of this sample now matters. Its press limits the deadline.
       (request.contact?now-source->at:request.valid_until-source->at)>150)
        return "original motion observation is unavailable";
    const body_motion::Sample copied{source->motion.root_position,source->motion.velocity,
        source->seconds,source->frame.physics_step};
    const bool rail_correction=!ride.on && definition.rail_entry && request.control==definition.rail_entry->control;
    if(rail_correction) {
        if(!source->frame.airborne_episode || (source->frame.airborne_episode==rail_motion_episode && !rail_again))
            return "rail approach already used for this flight";
        const auto dx=request.velocity[0]-copied.velocity[0],dz=request.velocity[2]-copied.velocity[2];
        const float most=request.late_launch?RailSteer::change:1.70f,dy=request.velocity[1]-copied.velocity[1];
        if(!(copied.velocity[1]<0 || (request.late_launch && request.rail_reach)) ||
           (request.late_launch?!(std::abs(dy)<=RailSteer::change):dy!=0) || !(dx*dx+dz*dz<=most*most) || !(request.gravity>=3 && request.gravity<=60))
            return "rail approach requires bounded horizontal motion on descent";
    }
    // Bounds limit the native request format; the plugin selects its tighter
    // gameplay tolerances and the original deadline.
    if(boundary==MotionBoundary::velocity && (request.gravity>60 || request.limits.elapsed>.15f || request.limits.cadence>.1f ||
       request.limits.velocity>100 || request.limits.position>10 ||
       !std::all_of(request.velocity.begin(),request.velocity.end(),
           [](float v){return std::isfinite(v) && std::abs(v)<1000;}) ||
       !body_motion::rebase(copied,copied,request.velocity,request.gravity,request.limits)))
        return "invalid bounded motion request";
    const auto& guide=request.face.guide;
    if(guide.on && !(guide.valid() && boundary==MotionBoundary::velocity && request.control==17 &&
        request.face.lip && request.redirect_clear))return "guided transfer needs a verified lip";
    if(ride.on && !(ride.valid() && !guide.on && boundary==MotionBoundary::velocity && request.control<16 &&
        !request.face.lip && request.face.owner.value && request.face.shape.world &&
        surface_ride::startable(request.face,copied.position)))return "a surface ride needs a verified wall beside the rider";
    // A zero-interval plan is tied to the exact pose that was swept.
    // Reject expiry before retiring a gesture. The writer checks again.
    if(boundary==MotionBoundary::velocity && request.limits.elapsed==0 &&
       copied.step!=observed.action.physics_step)return "same-step motion source expired";
    // A claim, authority read or unchecked velocity request never retires a pop.
    // Retire a finished one for a guide as well, so that a flip may follow, but
    // never refuse the guide for it (AC227 acid2: five steps, then a fall).
    // The held back drift only bends the path. The jump's sticks and a flip play on.
    if(gesture_owns_motion() && !request.late_launch) {
        const bool retired=(guided || (check==MotionCheck::pop_submission &&
            (!drop || checked_ollie_drop(request,*source,observed.action)))) &&
            handoff_pop(request,observed.action,now,guided || drop);
        if(!retired && !guided)return "native gesture still owns motion";
    }
    // The caller picked the wall, so this press no longer searches for a rail.
    if(ride.on) {
        if(rail_input.active)cancel_rail();
        const auto& press=presses.get(request.control);
        if(!press.owner && !presses.claim(request.control,1,press.press.at,now,
               [](std::span<const std::uint64_t>) noexcept {return true;}))return "original motion input claim changed";
    }
    // A jump off the wall takes over from the ride. Until its write the ride goes on.
    if(!(ride.on && pitch_request.face.ride.on))pitch_rig.store(0,std::memory_order_release);
    air_motion={source->frame,copied,request};motion_boundary=boundary;rollout_available=false;
#if defined(DINGOSDK_DEV_TOOLS)
    air_motion.source_rates=source->rates;
    if(boundary==MotionBoundary::velocity && request.control==17 && request.face.lip)
        air_motion.queue_ordinal=skater_physics::phase_trace::mark(source->frame.owner.core,
            "queued_source",copied.velocity,copied.position);
#endif
    if(rail_correction)rail_motion_episode=source->frame.airborne_episode;
    air_motion.rail_trajectory=rail_correction && request.control==15 && boundary==MotionBoundary::velocity;
    lip_lt=air_motion.rail_trajectory && captured.controls.triggers==1?
        LipLT{air_receipt,request.sequence}:LipLT{};
    guided_tries=again?guided_tries+1:1;
    if(request.late_launch)late_tries=rail_again?late_tries+1:1;
    late_refused=0;
    last_air_motion_sequence=request.sequence;
    air_receipt={AirMotionReceipt::State::pending,request.sequence,now,source->frame,{}};
    air_motion_pending.store(true,std::memory_order_release);
    return {};
}
}
namespace {
// Whether this button flips the board in the running layout. A grab or a direction does not turn it.
bool flips(unsigned control) noexcept {
    for(const auto& rule:program->definition.rules) {
        if(!flip_identity(rule.action) || !rule.pattern.count)continue;
        const auto& last=rule.pattern.steps[rule.pattern.count-1];
        if(last.source==input::ControlSource::buttons && last.code>=0 && static_cast<unsigned>(last.code)==control)return true;
    }
    return false;
}
// The board turns for about 0.3 s after a flip's button. Until then nothing may keep him up
// for it: a flip that is not done when he meets the rail is a fall.
bool still_turning(const skater_control::Frame& f,unsigned own,std::uint64_t now) noexcept {
    if(!f.airborne_started_known)return true;
    for(unsigned control=0;control<18;++control) {
        const auto& press=presses.get(control).press;
        if(control!=own && press.sequence && press.at>=f.airborne_started_at && now-press.at<RailSteer::turning && flips(control))return true;
    }
    return false;
}
// A flip in this flight leaves the board beside him.
bool turned(const skater_control::Frame& f,unsigned own) noexcept {
    for(unsigned control=0;control<18;++control) {
        const auto& press=presses.get(control).press;
        if(control!=own && press.sequence && press.at>=f.airborne_started_at && flips(control))return true;
    }
    return false;
}
// The game plans at takeoff how far to drift to a rail. Without the button that
// was held back, so the rider flies past. On the way down, with the button held,
// what is left of the flight makes up for it. The end is the one the game chose.
void make_up_launch(const control_observer::ControlFrames& seen,std::uint64_t now) noexcept {
    if(!program || !program->definition.rail_entry || !program->definition.rail_entry->late_launch_input)return;
    const auto& policy=*program->definition.rail_entry;
    {
        std::lock_guard lock(unaided_mutex);
        if(unaided_note){unaided=std::exchange(unaided_note,{});unaided_asked={};}
    }
    if(!unaided && unaided_asked && late_refused && late_refused==entry_intent.value.sequence)unaided=unaided_asked;
    if(!unaided)return;
    const auto& f=seen.action;
    const auto until=unaided.at+static_cast<std::uint64_t>(unaided.seconds*1000.f);
    if(unaided.owner!=rider || unaided.session!=session || unaided.generation!=rider_generation || now>=until) {
        unaided={};return;
    }
    if(!f.valid)return;
    if(!unaided.episode) {
        if(!f.airborne) {if(now-unaided.at>250)unaided={};return;}
        unaided.episode=f.airborne_episode;unaided.departure=f.air_departure;
    }
    if(!f.airborne || f.rail_family || f.airborne_episode!=unaided.episode || f.air_departure!=unaided.departure) {
        unaided={};return;
    }
    const auto& intent=entry_intent.value;
    const auto rows=physics_history.events();
    if(intent.decision!=RailEntryDecision::allow || !intent.sequence || rows.empty())return;
    const auto& row=rows.back();
    if(!same_transfer(row.frame,f) || f.physics_step-row.frame.physics_step>1 || !row.motion.known || !row.motion.root_known) {
        note_late_launch("no measured step",intent.sequence,f.physics_step);return;
    }
    if(!(row.motion.velocity[1]<0))return;
    // His path is the one from the takeoff. The board swings beside it, most of all in a flip.
    auto path=row.motion.velocity;
    const auto& own=unaided.velocity;
    if(own[1]>0 && std::hypot(own[0]-path[0],own[2]-path[2])<RailSteer::off_path)
        path={own[0],own[1]-transfer_guide::path_gravity*static_cast<float>(now-unaided.at)*.001f,own[2]};
    const bool flipped=turned(f,policy.control);
    // The plan ends on the ground, about this much under the height where the board meets a rail.
    const RailSteer steer(path,static_cast<float>(until-now)*.001f,
        flipped?std::optional(std::hypot(unaided.shift[0],unaided.shift[2])):std::nullopt,.12f);
    if((steer.kept>0 || !steer.reaches) && still_turning(f,policy.control,now)) {
        note_late_launch("the board still turns",intent.sequence,f.physics_step);return;
    }
    // Left alone he comes down well beside the rail and rides on.
    if(!steer.reaches) {
        note_late_launch("he would come down beside it",intent.sequence,f.physics_step,steer.seconds);
        unaided={};return;
    }
    const float left=steer.seconds;
    float x=unaided.shift[0]/left,z=unaided.shift[2]/left;
    const float speed=std::sqrt(x*x+z*z);
    // A little short of the rail still reaches it.
    if(left<UnaidedLaunch::shortest || (speed-UnaidedLaunch::fastest)*left>UnaidedLaunch::catches) {
        note_late_launch("too late for the way left",intent.sequence,f.physics_step,left,x,z);
        unaided={};return;
    }
    constexpr float most=UnaidedLaunch::fastest-.001f; // The request's own check is exact.
    if(speed>most) {x*=most/speed;z*=most/speed;}
    auto velocity=steer.velocity;
    velocity[0]+=x;velocity[2]+=z;
    AirMotionRequest request{{session,physics_history.tail_cursor().epoch,rider_generation,
        program->definition.controller,key(rider)},policy.control,intent.sequence,row.frame.physics_step,now+50,
        velocity,transfer_guide::path_gravity,{.05f,.00001f,RailSteer::swing_speed,RailSteer::swing},policy.cancel_controls};
    request.late_launch=true;request.kept=steer.kept;
    try {
        const auto why=queue_motion_locked(plugin,request,MotionBoundary::velocity,now);
        note_late_launch(why.empty()?std::string_view{"asked"}:std::string_view{why},intent.sequence,f.physics_step,left,x,z);
        if(!why.empty())return; // Nothing was used. The next read may do.
        entry_intent.aimed=intent.sequence;
        unaided_asked=unaided;
    } catch(...) {}
    unaided={};
}
struct Fall {
    std::array<float,3> position{},velocity{};
    float gravity{};
    // Seconds until the board comes down to this height, or nothing when it never gets there.
    std::optional<float> until(float height) const noexcept {
        const float root=velocity[1]*velocity[1]+2*gravity*(position[1]-height);
        if(!(root>=0))return std::nullopt;
        const float seconds=(velocity[1]+std::sqrt(root))/gravity;
        return std::isfinite(seconds) && seconds>0 && seconds<4?std::optional(seconds):std::nullopt;
    }
};
// One step's speed swings as the board turns, so take it from the way he made in the last
// quarter of a second, and his fall from how that changed.
std::optional<Fall> measured_fall(const skater_control::Frame& f) noexcept {
    const auto rows=physics_history.events();
    std::array<const PhysicsStep*,24> flight{};
    std::size_t count=0;
    float seconds=0;
    for(std::size_t i=rows.size();i>0 && count<flight.size();--i) {
        const auto& row=rows[i-1];
        if(!row.motion.known || !row.motion.root_known || !(row.seconds>0) || !same_transfer(row.frame,f) ||
           (count && flight[count-1]->frame.physics_step!=row.frame.physics_step+1))break;
        if(count)seconds+=flight[count-1]->seconds;
        flight[count++]=&row;
        if(seconds>=.25f)break;
    }
    if(count<4 || seconds<.09f)return std::nullopt;
    const auto& last=*flight[0];
    const auto& first=*flight[count-1];
    const auto& middle=*flight[count/2];
    float late=0;
    for(std::size_t i=0;i<count/2;++i)late+=flight[i]->seconds;
    const float early=seconds-late;
    Fall fall;fall.position=last.motion.board_position;
    const auto rise=[](const PhysicsStep& a,const PhysicsStep& b){return b.motion.board_position[1]-a.motion.board_position[1];};
    fall.gravity=11.f; // A short look says too little about it.
    if(seconds>=.16f)fall.gravity=std::clamp((rise(first,middle)/early-rise(middle,last)/late)/(seconds*.5f),8.f,16.f);
    for(std::size_t i=0;i<3;++i)
        fall.velocity[i]=(last.motion.board_position[i]-first.motion.board_position[i])/seconds;
    fall.velocity[1]-=fall.gravity*seconds*.5f;
    // The launch throws the board ahead for its first steps, up to 1 m/s more than he goes
    // (AC495). The last step has his speed by then, and the way made still has his direction.
    const float made=std::hypot(fall.velocity[0],fall.velocity[2]),now=std::hypot(last.motion.velocity[0],last.motion.velocity[2]);
    if(made>now && now>made*.8f)for(const unsigned i:{0u,2u})fall.velocity[i]*=now/made;
    return std::all_of(fall.velocity.begin(),fall.velocity.end(),[](float v){return std::isfinite(v) && std::abs(v)<60;})?
        std::optional(fall):std::nullopt;
}
struct RailWay {std::array<float,3> point{},shift{};float seconds{};};
// Of two rails the one nearest to his way takes him.
std::optional<RailWay> nearest_rail(const Fall& fall,std::span<const RailEdge> edges,float most) noexcept {
    std::optional<RailWay> best;
    float least=most;
    for(const auto& edge:edges) {
        const float x=edge.to[0]-edge.from[0],y=edge.to[1]-edge.from[1],z=edge.to[2]-edge.from[2];
        const float length=x*x+z*z;
        if(!(length>.04f) || y*y>length)continue;
        float along=.5f;
        std::optional<RailWay> way;
        // A sloped rail is met at a height that depends on where.
        for(unsigned turn=0;turn<4;++turn) {
            const auto seconds=fall.until(edge.from[1]+y*std::clamp(along,0.f,1.f)+RailReach::over);
            if(!seconds){way.reset();break;}
            const float px=fall.position[0]+fall.velocity[0]**seconds,pz=fall.position[2]+fall.velocity[2]**seconds;
            along=((px-edge.from[0])*x+(pz-edge.from[2])*z)/length;
            const std::array<float,3> point{edge.from[0]+x*along,edge.from[1]+y*along,edge.from[2]+z*along};
            way=RailWay{point,{point[0]-px,0,point[2]-pz},*seconds};
            if(y==0)break;
        }
        // He has to come down beside it, not before it begins or after it ends.
        if(!way || along<0 || along>1)continue;
        const float beside=std::hypot(way->shift[0],way->shift[2]);
        if(beside<=least){least=beside;best=way;}
    }
    return best;
}
void stop_reach() noexcept {
    reach={};
    std::lock_guard lock(unaided_mutex);reach_mail={};
}
// With the button held he takes a rail the game does not aim at, in any part of the jump.
void reach_rail(const control_observer::ControlFrames& seen,std::uint64_t now) noexcept {
    const auto& f=seen.action;
    if(!program || !program->definition.rail_entry || !program->definition.rail_entry->reach_cm) {
        if(reach.episode)stop_reach();
        return;
    }
    if(!f.valid)return;
    const auto& policy=*program->definition.rail_entry;
    const auto& intent=entry_intent.value;
    // The game's own held back plan comes first, and there is one correction in a flight.
    if(!f.airborne || f.rail_family || !f.airborne_episode || unaided || (rail_motion_episode==f.airborne_episode && late_refused!=intent.sequence) ||
       intent.decision!=RailEntryDecision::allow || !intent.sequence) {
        if(reach.episode)stop_reach();
        return;
    }
    if(reach.episode!=f.airborne_episode) {stop_reach();reach.episode=f.airborne_episode;}
    const auto rows=physics_history.events();
    if(rows.empty() || !same_transfer(rows.back().frame,f) || f.physics_step-rows.back().frame.physics_step>1)return;
    const auto& row=rows.back();
    const auto fall=measured_fall(f);
    if(!fall)return;
    float ground=fall->position[1],flown=0;
    for(std::size_t i=rows.size();i>0;--i) {
        const auto& old=rows[i-1];
        if(!old.motion.known)break;
        ground=old.motion.board_position[1];
        if(!same_transfer(old.frame,f))break;
        flown+=old.seconds;
    }
    const float along=std::hypot(fall->velocity[0],fall->velocity[2]);
    if(along<RailReach::walking || fall->velocity[1]+fall->gravity*flown>RailReach::steep*along)return;
    bool answered=false;
    {
        std::lock_guard lock(unaided_mutex);
        if(reach.asked && reach_mail.answered) {
            answered=true;reach.edges=reach_mail.edges;reach.count=reach_mail.count;
            reach_mail.wanted=reach_mail.answered=false;
        }
        if(reach.sight_id && reach_mail.looked==reach.sight_id) {
            reach.seen=true;reach.clear=reach_mail.clear;reach_mail.looked=0;reach_mail.sight.reset();
        }
    }
    if(answered){reach.asked=false;reach.edges_at=now;}
    const auto ask=[&] {
        // Street level as at the takeoff, one floor up, and two down for a drop.
        RailSearch search;search.id=++reach_ids;
        std::size_t place=0;
        for(const float level:{0.f,1.6f,-1.8f,-3.6f}) {
            const float height=ground+level;
            const auto seconds=fall->until(height).value_or(std::max(0.f,fall->velocity[1]/fall->gravity));
            search.centers[place++]={fall->position[0]+fall->velocity[0]*seconds,height,fall->position[2]+fall->velocity[2]*seconds};
        }
        reach.asked=true;reach.asked_at=now;
        std::lock_guard lock(unaided_mutex);
        reach_mail.owner=rider;reach_mail.search=search;reach_mail.wanted=true;reach_mail.answered=false;
    };
    if(!reach.asked && (!reach.edges_at || now-reach.edges_at>100))ask();
    if(!reach.edges_at || now-reach.edges_at>RailReach::answer_ms)return;
    const auto way=nearest_rail(*fall,{reach.edges.data(),reach.count},static_cast<float>(policy.reach_cm)*.01f);
    if(!way)return;
    const float beside=std::hypot(way->shift[0],way->shift[2]);
    if(beside<=RailReach::exact) {entry_intent.aimed=intent.sequence;return;} // He comes down on it.
    const auto reachable=[beside](float left) {
        return left>=UnaidedLaunch::shortest && beside-UnaidedLaunch::fastest*left<=UnaidedLaunch::catches;
    };
    const RailSteer steer(fall->velocity,way->seconds,turned(f,policy.control)?std::optional(beside):std::nullopt);
    if((steer.kept>0 || !steer.reaches) && still_turning(f,policy.control,now)) {
        note_late_launch("reach: the board still turns",intent.sequence,f.physics_step,0,0,0,&way->shift);return;
    }
    if(!steer.reaches) {
        note_late_launch("reach: he would come down beside it",intent.sequence,f.physics_step,steer.seconds,0,0,&way->shift);return;
    }
    if(!reachable(steer.seconds)) {
        note_late_launch("reach: too late for the way left",intent.sequence,f.physics_step,steer.seconds,0,0,&way->shift);return;
    }
    // A rail he can still get to on the way down waits for it, as the held back plan does.
    // Not when it would be close: waiting for it cost one of seven on AC495, by 0.05 s.
    if(fall->velocity[1]>=0 && reachable((way->seconds-fall->velocity[1]/fall->gravity)*.7f))return;
    // Only a swing towards the rail or away from it says he may land elsewhere.
    if(std::abs((row.motion.velocity[0]-fall->velocity[0])*way->shift[0]+
                (row.motion.velocity[2]-fall->velocity[2])*way->shift[2])>RailReach::settled*beside) {
        note_late_launch("reach: the launch still swings him",intent.sequence,f.physics_step,way->seconds,0,0,&way->shift);return;
    }
    // One look from him to the spot, again for another spot or after a while.
    const auto apart=[](const std::array<float,3>& a,const std::array<float,3>& b) {
        return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
    };
    if(!reach.sight_id || now-reach.sight_at>(reach.seen && !reach.clear?30u:100u) || apart(reach.sight_to,way->point)>.5f) {
        if(reach.sight_id && !reach.seen && now-reach.sight_at<=RailReach::answer_ms)return;
        reach.sight_id=++reach_ids;reach.sight_at=now;reach.sight_to=way->point;reach.seen=reach.clear=false;
        std::lock_guard lock(unaided_mutex);
        reach_mail.sight=RailSight{reach.sight_id,row.motion.board_position,way->point};
        return;
    }
    if(!reach.seen)return;
    if(!reach.clear) {
        note_late_launch("reach: something stands between",intent.sequence,f.physics_step,way->seconds,0,0,&way->shift);return;
    }
    auto velocity=steer.velocity;
    float x=way->shift[0]/steer.seconds,z=way->shift[2]/steer.seconds;
    constexpr float most=UnaidedLaunch::fastest-.001f;
    if(const float speed=std::hypot(x,z);speed>most){x*=most/speed;z*=most/speed;}
    velocity[0]+=x;velocity[2]+=z;
    AirMotionRequest request{{session,physics_history.tail_cursor().epoch,rider_generation,
        program->definition.controller,key(rider)},policy.control,intent.sequence,row.frame.physics_step,now+50,
        velocity,transfer_guide::path_gravity,{.05f,.00001f,RailSteer::swing_speed,RailSteer::swing},policy.cancel_controls};
    request.late_launch=request.rail_reach=true;request.kept=steer.kept;
    try {
        const auto why=queue_motion_locked(plugin,request,MotionBoundary::velocity,now);
        note_late_launch(why.empty()?std::string{"reach: asked"}:"reach: "+why,intent.sequence,f.physics_step,steer.seconds,x,z,&way->shift);
        if(why.empty())entry_intent.aimed=intent.sequence;
    } catch(...) {}
}
}
std::optional<RailSearch> rail_search(const NoBailSkater& owner) noexcept {
    std::lock_guard lock(unaided_mutex);
    return reach_mail.wanted && !reach_mail.answered && reach_mail.owner==owner?std::optional(reach_mail.search):std::nullopt;
}
void note_rail_edges(const NoBailSkater& owner,std::uint64_t id,std::span<const RailEdge> edges) noexcept {
    std::lock_guard lock(unaided_mutex);
    if(!reach_mail.wanted || reach_mail.owner!=owner || reach_mail.search.id!=id)return;
    reach_mail.count=0;
    for(const auto& edge:edges) {
        if(reach_mail.count==reach_mail.edges.size())break;
        bool finite=true;
        for(const auto& end:{edge.from,edge.to})for(const float v:end)finite=finite && std::isfinite(v) && std::abs(v)<1e5f;
        if(finite)reach_mail.edges[reach_mail.count++]=edge;
    }
    reach_mail.answered=true;
}
std::optional<RailSight> rail_sight() noexcept {
    std::lock_guard lock(unaided_mutex);
    return std::exchange(reach_mail.sight,std::nullopt);
}
void note_rail_sight(std::uint64_t id,bool clear) noexcept {
    std::lock_guard lock(unaided_mutex);
    reach_mail.looked=id;reach_mail.clear=clear;
}
#if defined(DINGOSDK_DEV_TOOLS)
bool take_late_launch(LateLaunch& row) noexcept {
    std::lock_guard lock(unaided_mutex);
    if(!late_launch_row.fresh)return false;
    late_launch_row.fresh=false;
    try {row=late_launch_row;return true;} catch(...) {return false;}
}
#endif
void note_unaided_launch(const NoBailSkater& owner,const RailEntrySnapshot& intent,std::uint64_t now,
                         std::array<float,3> shift,float seconds,std::array<float,3> velocity) noexcept {
    if(!intent.session || !now || !(seconds>0 && seconds<5) ||
       !std::all_of(shift.begin(),shift.end(),[](float v){return std::isfinite(v) && std::abs(v)<10;}))return;
    if(!std::all_of(velocity.begin(),velocity.end(),[](float v){return std::isfinite(v) && std::abs(v)<60;}))velocity={};
    std::lock_guard lock(unaided_mutex);
    unaided_note={owner,intent.session,intent.owner_generation,now,0,0,shift,seconds,velocity};
}
std::string queue_air_motion(std::string_view owner,const AirMotionRequest& request,std::uint64_t now) {
    logging::Locked lock(mutex);
    return queue_motion_locked(owner,request,MotionBoundary::velocity,now);
}
std::string queue_rollout(std::string_view owner,const Binding& binding,std::uint64_t sequence,
        std::uint64_t landing,const std::array<float,3>& normal,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !contact_subscription || !rollout_available ||
       air_motion_pending.load(std::memory_order_relaxed) || !sequence || air_receipt.sequence!=sequence ||
       air_receipt.state!=AirMotionReceipt::State::submitted || now<air_receipt.at ||
       now-air_receipt.at>8000 || now>UINT64_MAX-landing_rollout::duration(normal))return "no submitted flight";
    NoBailSkater current_owner{};
    const auto observed=frame(now,current_owner);
    const auto rows=physics_history.events();
    constexpr std::uint32_t conflicts=0xf330u;
    if(!motion_authority_locked(binding,conflicts,observed.action,current_owner,now) ||
       rows.empty() || rows.back().frame!=observed.action)return "flight owner changed";
    // Contact publication may follow the first truck observation. The actual
    // writer below must still witness the static face before adding speed.
    if(!landing_rollout::plan(rows,air_receipt.frame,landing,normal,now,false))
        return "unverified landing or approach";
    rollout_available=false;
    motion_boundary=MotionBoundary::rollout;
    air_motion={};
    air_motion.frame=air_receipt.frame;
    air_motion.request={binding,17,sequence,landing,now+landing_rollout::duration(normal),{},0,{},conflicts};
    air_motion.rollout.axis=normal;
    air_receipt={AirMotionReceipt::State::pending,sequence,now,observed.action,{}};
    air_motion_pending.store(true,std::memory_order_release);
    return {};
}
namespace {wall_brace::State wall_touch{};}
std::string brace_wall(std::string_view owner,const WallBrace& request,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !request.controls || request.controls>0xffffu)return "no available owned motion request";
    if(request.controls&~static_cast<std::uint32_t>(program->definition.capture_buttons))return "motion input is not captured";
    if(request.binding!=Binding{session,physics_history.tail_cursor().epoch,rider_generation,
        program->definition.controller,key(rider)})return "the wall belongs to another program";
    if(now>=request.valid_until || request.valid_until-now>wall_brace::longest_arm_ms)return "the measured wall expired";
    if(!wall_brace::valid(request.point,request.out))return "a level direction away from the wall is needed";
    // A press from before another button meant this wall is not a press for it.
    if(wall_touch.request.binding.session!=session)wall_touch={};
    else if(wall_touch.request.controls!=request.controls)wall_touch.pressed_at=0;
    wall_touch.request=request;
    return {};
}
namespace {
// On every controller read, so that a press is answered before the next physics step.
void hold_wall_touch(const control_observer::ControlFrames& observed,std::uint16_t buttons,std::uint16_t before,
        std::uint64_t now) noexcept {
    auto& touch=wall_touch;
    if(!touch.request.valid_until || touch.request.binding.session!=session)return;
    const auto bits=static_cast<std::uint16_t>(touch.request.controls);
    if(buttons&~before&bits)touch.pressed_at=now;
    const auto& current=observed.action.valid?observed.action:observed.binding;
    if(current.valid && !current.airborne && current.state!=103) {
        // How the landing goes is the game's business again.
        if(touch.raised && transfer_guide::landing_shield().covers(rider.core,now)==touch.raised)
            transfer_guide::landing_shield().drop();
        touch.raised=touch.beside_from=0;
        return;
    }
    // Once the ride has the board it looks after itself.
    if(pitch_rig.load(std::memory_order_relaxed) || !same_rider(current,rider))return;
    const auto rows=physics_history.events();
    if(rows.empty() || !rows.back().motion.known || !rows.back().motion.root_known)return;
    const auto sequence=touch.covers(current,rows.back().motion.root_position,(buttons&bits)!=0,now);
    if(!sequence)return;
    touch.raised=sequence;
    transfer_guide::landing_shield().raise(rider.core,sequence,now);
}
}
namespace {
step_up::State step_lift{};
std::atomic<bool> step_lift_armed{};
// The step being watched, and the last one that is over (StepStory).
StepStory step_story{},step_told{};
std::atomic<bool> step_told_ready{};
void tell_step(const char* why,std::uint64_t now) noexcept {
    if(step_story.on) {
        step_told=step_story;step_told.why=why?why:"";
        step_told.after=now>step_story.at?now-step_story.at:0;
        step_told_ready.store(true,std::memory_order_release);
    }
    step_story={};
}
bool lift_over_step(std::uintptr_t core,std::uint64_t now,AirMotionWriter writer) noexcept {
    if(!step_lift_armed.load(std::memory_order_acquire))return false;
    logging::Locked lock(mutex);
    auto& lift=step_lift;
    // The game moves every skater of the level through here. Another one's turn says nothing
    // about this rider's step: taking it for the end of the program threw the step away.
    if(program && core!=rider.core){++step_story.others;return false;}
    ++step_story.asked;
    const auto done=[&](const char* why) {tell_step(why,now);lift.drop();lift.why="not reached yet";step_lifting=false;step_lift_armed.store(false,std::memory_order_release);return false;};
    if(!writer || !program || !current_locked() || lift.request.binding.session!=session)return done("the program is gone");
    const auto wait=[&](const char* why) {
        if(lift.active?now-lift.started>step_up::longest_lift_ms:now>=lift.request.valid_until)return done(why);
        lift.why=why;step_story.note(why);return false;
    };
    if(air_motion_pending.load(std::memory_order_relaxed))return wait("another motion is pending");
    NoBailSkater current_owner{};const auto seen=frame(now,current_owner);const auto& current=seen.binding;
    const auto rows=physics_history.events();
    if(const auto why=rider_refusal(current,current_owner,seen.refusal))return wait(why);
    if(!step_up::follows(seen.live))return wait("the game has begun something else");
    if(rows.empty() || rows.back().frame!=current)return wait("the last step is not the current one");
    const bool known=captured.known && now>=captured.at && now-captured.at<input::PadOutputs::lifetime_ms;
    // A rail rule that is searching, a grab and a flip own the board themselves. So does
    // a jump that was let go. One still held is only a crouch: it goes over like any ride.
    const bool crouched=gesture_owns_motion() && !air_gesture && !launch_release_sent &&
        (lift.active || !progress.gesture.release_sequence);
    const bool held=!known || (captured.pad.buttons&lift.request.controls) || rail_input.active || grab_input.active ||
        (gesture_owns_motion() && !crouched);
    const auto before=lift;
    const auto plan=step_up::plan(lift,rows.back(),held,gesture_owns_motion() || current.state==103,now);
    if(!plan) {
        if(!lift.active)step_lifting=false;
        if(!lift.request.valid_until)done(lift.why);
        else step_story.note(lift.why);
        return false;
    }
    const auto& latest=rows.back();
    AirMotionExecution execution{};
    execution.lift=true;execution.frame=current;
    execution.source={latest.motion.root_position,latest.motion.velocity,latest.seconds,current.physics_step};
    execution.request.binding=lift.request.binding;execution.request.step=current.physics_step;
    execution.request.valid_until=now+25;execution.request.velocity=plan->velocity;
    std::array<float,3> result{};
    if(!writer(execution,result)) {
        // Nothing was written. A lift that has not begun may begin on the next step.
        if(!before.active)lift=before;
        lift.why=execution.refusal;step_story.note(lift.why);
        return false;
    }
    step_over_until=now+step_over_ms;step_lifting=true;++step_story.writes;
    if(plan->last)done("the back wheels are past it");
    return true;
}
}
bool take_step_story(StepStory& story) noexcept {
    if(!step_told_ready.load(std::memory_order_acquire))return false;
    std::lock_guard lock(mutex);
    step_told_ready.store(false,std::memory_order_release);
    if(!step_told.on)return false;
    story=step_told;step_told={};return true;
}
std::string step_up(std::string_view owner,const StepUp& request,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || request.controls>0xffffu)return "no available owned motion request";
    if(request.controls&~static_cast<std::uint32_t>(program->definition.capture_buttons))return "motion input is not captured";
    if(!program->definition.observe_motion)return "the program does not observe motion";
    if(request.binding!=Binding{session,physics_history.tail_cursor().epoch,rider_generation,
        program->definition.controller,key(rider)})return "the step belongs to another program";
    if(now>=request.valid_until || request.valid_until-now>step_up::longest_arm_ms)return "the measured step expired";
    if(!step_up::valid(request))return "a low step and a level direction away from it are needed";
    if(step_lift.active)return "a step is being crossed";
    // Measured again on the way: only a step that nothing looked at, or that was refused
    // for more than its distance, is worth a line.
    if(step_story.on && (!step_story.asked || step_lift.why!=step_up::too_far))
        tell_step(step_story.asked?step_lift.why:"the game's move never came",now);
    step_lift={};step_lift.request=request;
    step_story={};step_story.on=true;step_story.rise=request.rise;step_story.at=now;
    step_lift_armed.store(true,std::memory_order_release);
    return {};
}
std::string turn_in_air(std::string_view owner,std::optional<AirTurn> request,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner)return "no owned program";
    if(!request) {air_turn={};air_turn_side=0;return {};}
    if(request->binding!=Binding{session,physics_history.tail_cursor().epoch,rider_generation,
        program->definition.controller,key(rider)})return "the turn belongs to another program";
    if(now>=request->valid_until || request->valid_until-now>AirTurn::longest_ms)return "the turn's time is out of range";
    if(!wall_brace::valid({},request->toward))return "a level direction is needed";
    NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
    const auto& current=observed.action;
    if(!same_rider(current,current_owner) || !current.valid || !current.airborne || current.rail_family ||
       (current.state!=200 && current.state!=201) || !request->episode || current.airborne_episode!=request->episode)
        return "the turn needs its own flight";
    air_turn=*request;air_turn_side=0;air_turn_sent={};air_turn_step=0;
    return {};
}
std::string queue_ground_motion(std::string_view owner,const GroundMotionRequest& request,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || request.control>=16 || !request.sequence || !request.step ||
       request.sequence<=last_air_motion_sequence || air_motion_pending.load(std::memory_order_relaxed) ||
       request.cancel_controls>0x3ffffu)return "no available owned motion request";
    const auto& definition=program->definition;
    if(std::find(definition.control_order.begin(),definition.control_order.end(),request.control)==definition.control_order.end() ||
       !(definition.capture_buttons&(1u<<request.control)))return "motion input is not captured";
    NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
    const auto& current=observed.action;
    if(!ground_motion::rolling(current))return "ground motion requires both trucks down";
    if(now>=request.valid_until || request.valid_until-now>ground_motion::longest_wait)return "original motion input expired";
    const auto& original=presses.get(request.control);
    // As for a ride: the rail rule consumed this press, but nobody has used it.
    const bool rail_press=definition.rail_entry && request.control==definition.rail_entry->control && !original.owner;
    if((!rail_press && original.owner!=1) || original.press.sequence!=request.sequence || original.released)
        return "original motion input claim changed";
    if(original.press.balance_episode || !original.press.origin.valid || original.press.origin.owner!=current.owner ||
       original.press.origin.owner_generation!=current.owner_generation || now<original.press.at ||
       now-original.press.at>ground_motion::longest_press)return "original motion input has invalid observation timing";
    if(const auto why=motion_authority_refusal(request.binding,request.cancel_controls&~(1u<<request.control),current,
            current_owner,now,rail_input.active && rail_input.sequence==request.sequence?MotionCheck::rail_ride:
            MotionCheck::exclusive))return why;
    const PhysicsStep* source{};
    for(const auto& candidate:physics_history.events())
        if(candidate.frame.physics_step==request.step) {source=&candidate;break;}
    if(!source || !source->motion.known || !source->motion.root_known || !ground_motion::rolling(source->frame) ||
       !landing_rollout::same(source->frame,current) || now<source->at || now-source->at>ground_motion::longest_wait)
        return "original motion observation is unavailable";
    if(!ground_motion::allowed(request.velocity,source->motion.velocity))return "ground motion never adds speed";
    if(rail_input.active)cancel_rail();
    if(!original.owner && !presses.claim(request.control,1,original.press.at,now,
           [](std::span<const std::uint64_t>) noexcept {return true;}))return "original motion input claim changed";
    pitch_rig.store(0,std::memory_order_release);
    rollout_available=false;motion_boundary=MotionBoundary::ground;
    air_motion={};air_motion.frame=source->frame;air_motion.ground=true;air_motion.keep_spin=request.keep_spin;
    air_motion.request.binding=request.binding;air_motion.request.control=request.control;
    air_motion.request.sequence=request.sequence;air_motion.request.step=request.step;
    air_motion.request.valid_until=request.valid_until;air_motion.request.velocity=request.velocity;
    air_motion.request.cancel_controls=request.cancel_controls&~(1u<<request.control);
    last_air_motion_sequence=request.sequence;
    air_receipt={AirMotionReceipt::State::pending,request.sequence,now,source->frame,{}};
    air_motion_pending.store(true,std::memory_order_release);
    return {};
}
std::string queue_prepared_motion(std::string_view owner,const PreparedMotionRequest& request,
        const PreparedMotionParameters& parameters,std::uint64_t now) {
    logging::Locked lock(mutex);
    AirMotionRequest input{};
    input.binding=request.binding;input.control=request.control;input.sequence=request.sequence;
    input.step=request.step;input.valid_until=request.valid_until;input.cancel_controls=request.cancel_controls;
    input.contact=true;
    if(!parameters.valid())return "invalid bounded contact parameters";
    auto error=queue_motion_locked(owner,input,MotionBoundary::preparation,now);
    if(error.empty())prepared_parameters=parameters;
    return error;
}
std::optional<AirMotionReceipt> air_motion_receipt(std::string_view owner) noexcept {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !current_locked())return std::nullopt;
    return air_receipt;
}
void cancel_air_motion(std::string_view owner,std::uint64_t now,std::uint64_t expected_sequence) noexcept {
    logging::Locked lock(mutex);
    if(expected_sequence && air_receipt.sequence!=expected_sequence)return;
    if(!program || plugin!=owner || !air_motion_pending.load(std::memory_order_relaxed))return;
    air_motion_pending.store(false,std::memory_order_release);air_motion={};
    air_receipt.state=AirMotionReceipt::State::refused;air_receipt.at=now;
    air_receipt.reason="cancelled";
}
namespace {
// Never delay normal simulation or reuse the input ticket. A conflicting
// action or a new flight retires the opportunity before any physical write.
// The input slot now describes the second press. A reservation only
// claims that edge. It cannot redirect a new flight or drive the pad.
// Let the already-authorized writer finish its checked terminal step.
enum class PitchEdge { original,landing,unresolved,refused };
PitchEdge pitch_edge(const skater_control::Frame& current,std::uint64_t now) noexcept {
    const auto& rt=presses.get(17);
    if(rt.owner==1 && rt.press.sequence==pitch_request.sequence)return PitchEdge::original;
    const auto& face=pitch_request.face;
    if(!redirect_armed || !contact_subscription || !pitch_request.redirect_clear || !face.lip ||
       !program->definition.support_turn || rt.press.sequence<=pitch_request.sequence ||
       rt.press.at<air_receipt.at || now<rt.press.at || rt.press.balance_episode ||
       !same_air_motion(air_receipt.frame,rt.press.origin,face.stall) ||
       !same_air_motion(rt.press.origin,current,face.stall) || current.contacts ||
       current.rail_family || !current.airborne || current.state!=201)return PitchEdge::refused;
    const auto rows=physics_history.events();
    if(rows.empty() || rows.back().frame!=current)return PitchEdge::refused;
    const auto& last=rows.back();const auto& motion=last.motion;
    if(!motion.known || !motion.root_known || now<last.at || now-last.at>60 ||
       (last.contacts.known && last.contacts.count) ||
       (last.publication.support.known && last.publication.support.count))return PitchEdge::refused;
    // A reservation cannot create the terminal opportunity. Reuse the
    // original measured lead, spin-independent pose, velocity and budget.
    // A duplicate callback on the brake tick sees pre-write velocity.
    // The caller's step check excludes a second operation on that tick.
    if((!redirect_brake.step || current.physics_step!=redirect_brake.step) &&
       !landing_redirect::change(face,motion.root_position,motion.velocity,motion.board_up,redirect_brake.spent) &&
       (redirect_brake.step || !landing_redirect::brake(face,motion.root_position,motion.velocity,
           motion.board_up,last.seconds)))return PitchEdge::refused;
    // Verify the original consumed edge, its consumed release and exactly
    // one subsequent RT press. Missing journal history cannot authorize.
    bool original=false,released=false;
    for(const auto& e:journal.events()) {
        if(e.sequence<pitch_request.sequence || e.token.source!=input::ControlSource::triggers ||
           e.token.code!=1)continue;
        // The turn on the ground keeps its mark on a press that was held over the edge.
        if(e.sequence==pitch_request.sequence)original=(e.owners==1 || e.sequence==held_trigger) && e.token.edge==input::ControlEdge::press;
        else if(e.sequence==rt.press.sequence) {
            if(!original || !released || e.owners!=rt.owner)return PitchEdge::refused;
            if(!rt.owner && !reserved_turn.sequence &&
               current.physics_step-rt.press.origin.physics_step<=1)return PitchEdge::unresolved;
            return rt.owner==2 && reserved_turn.control==17 && reserved_turn.sequence==e.sequence &&
                reserved_turn.reserve && reserved_turn.valid_until>now && rt.deadline==reserved_turn.valid_until?
                PitchEdge::landing:PitchEdge::refused;
        } else if(e.token.edge==input::ControlEdge::release && e.owners==1 && !released)released=true;
        else return PitchEdge::refused;
    }
    return PitchEdge::refused;
}
void try_redirect(std::uintptr_t core,std::uint64_t now,AirMotionWriter writer) noexcept {
    if(!writer || !pitch_rig.load(std::memory_order_acquire))return;
    logging::Later later;std::unique_lock lock(mutex,std::try_to_lock);
    if(!lock.owns_lock() || !redirect_armed || core!=rider.core ||
       !pitch_rig.load(std::memory_order_relaxed))return;
    const auto stop=[] {redirect_armed=false;redirect_status="expired";};
    if(air_motion_pending.load(std::memory_order_relaxed) ||
       air_receipt.state!=AirMotionReceipt::State::submitted || air_receipt.sequence!=pitch_request.sequence ||
       now<air_receipt.at || now-air_receipt.at>1500 || now>UINT64_MAX-25)return stop();
    NoBailSkater owner{};
    const auto current=frame(now,owner).action;
    if(!current.valid)return;
    const bool stationary=pitch_request.face.lip && pitch_request.face.stall;
    if((stationary && rail_exit.initialized(current)<0) ||
       !same_air_motion(air_receipt.frame,current,stationary))return stop();
    const auto input_edge=pitch_edge(current,now);
    if(input_edge==PitchEdge::refused)return stop();
    if(input_edge==PitchEdge::unresolved){redirect_status="await_landing";return;}
    const auto landing_reservation=input_edge==PitchEdge::landing?reserved_turn.sequence:0;
    if(landing_reservation)lane_armed=false;
    if(lane_armed && (!landing_lane::neutral(captured,now) || grab_input.active ||
       now-air_receipt.at>350))lane_armed=false;
    redirect_status="await_pitch";
    // Confirm a fresh native pitch drive. Its original authorization already
    // suspended during any B grab. A released grab still needs a new check.
    if(!pitch_step || pitch_step>current.physics_step || current.physics_step-pitch_step>1)return;
    constexpr std::uint32_t conflicts=0xf030u;
    auto check=MotionCheck::exclusive;
    if(grab_input.active) {
        if(grab_input.control.source!=input::ControlSource::buttons || grab_input.control.code!=13 ||
           grab_input.sequence<=pitch_request.sequence || grab_input.pressed_at<air_receipt.at ||
           !same_grab_flight(grab_input.origin,current) || !grabs::available(grab_service))return stop();
        if(!grab_input.released || current.sampled_at<grab_input.released_at ||
           !evaluated_grab(current) || grabs::blocks_flip(rider))return;
        check=MotionCheck::post_grab_pitch;
    }
    if(motion_authority_refusal(pitch_request.binding,
           conflicts|(pitch_request.cancel_controls&~(1u<<17)),current,owner,now,check,landing_reservation))return stop();
    // Shoulder yaw may finish after a grab. Keep the original deadline and
    // owner, but never redirect with yaw held or reuse a pre-release pitch.
    redirect_status="await_yaw";
    if(!redirect_pitch_ready || (captured.pad.buttons&redirect_yaw))return;
    const auto rows=physics_history.events();
    if(rows.empty() || rows.back().frame!=current)return;
    const auto& last=rows.back();
    const auto& motion=last.motion;
    if((last.contacts.known && last.contacts.count) ||
       (last.publication.support.known && last.publication.support.count))return stop();
    if(!motion.known || !motion.root_known || now<last.at || now-last.at>60)return;
    const auto& face=pitch_request.face;
    if(redirect_brake.step) {
        if(current.physics_step==redirect_brake.step)return;
        if(current.physics_step-redirect_brake.step!=1 || now<redirect_brake.at ||
           now-redirect_brake.at>80 || !redirect_brake.follows(motion.root_position,
               motion.velocity,last.seconds,face.gravity))return stop();
        if(pitch_step<=redirect_brake.pitch)return;
    }
    AirMotionExecution execution{};
    execution.redirect_spent=redirect_brake.spent;
    const auto& p=motion.root_position;
    const auto& v=motion.velocity;
    // Only a rising launch with a straight command and an observed pitch
    // drive may damp a proven early side skid. Publish at most once, with
    // the same actor, ticket, static geometry and contact interlocks as
    // the terminal redirect. This never supplies downhill momentum.
    if(lane_armed && !redirect_brake.step && rows.size()>=2) {
        const float trim=landing_lane::trim(pitch_request,air_receipt,rows[rows.size()-2],last);
        if(trim!=0) {
            lane_armed=false;
            execution.frame=current;execution.request=pitch_request;execution.request.valid_until=now+25;
            execution.source={p,v,last.seconds,current.physics_step};
            execution.redirect=true;execution.lane_delta=trim;
            std::array<float,3> applied{};
            const auto axis=landing_redirect::direction(face);
            redirect_status="lane_refused";
            if(!axis || !writer(execution,applied))return;
            const auto change=landing_redirect::subtract(applied,v);
            if(!landing_pitch::known(applied) || std::abs(change[1])>.004f ||
               std::abs(landing_redirect::lateral(change,*axis)-trim)>.004f ||
               std::abs(landing_redirect::along(change,*axis))>.004f)return stop();
            redirect_status="lane_trim";
            return;
        }
    }
    redirect_status="outside_window";
    if(!landing_redirect::change(face,p,v,motion.board_up,execution.redirect_spent)) {
        if(redirect_brake.step)return stop();
        if(!landing_redirect::brake(face,p,v,motion.board_up,last.seconds))return;
        execution.redirect_brake=true;
    }
    execution.frame=current;execution.request=pitch_request;execution.request.valid_until=now+25;
    execution.source={p,v,last.seconds,current.physics_step};
    execution.redirect=true;
    stop();
    std::array<float,3> applied{};
    redirect_status="writer_refused";
    if(!writer(execution,applied))return;
    redirect_status=execution.redirect_brake?"braked":"redirected";
    if(!execution.redirect_brake)return;
    const auto axis=landing_redirect::direction(face);
    if(!axis || !landing_pitch::known(applied))return;
    const auto removed=landing_redirect::subtract(v,applied);
    // The brake writer checks the live velocity to 1 mm/s per axis.
    // Round the recorded cost up to cover both horizontal components.
    const float spent=std::hypot(removed[0],removed[2])+.002f;
    if(!(spent>.05f && spent<4 && std::abs(removed[1])<.002f &&
         std::abs(landing_redirect::lateral(removed,*axis))<.002f &&
         landing_redirect::along(removed,*axis)>0 && landing_redirect::along(applied,*axis)>.75f))return;
    redirect_brake={now,current.physics_step,pitch_step,p,applied,last.seconds,spent};
    redirect_armed=true;
}
}
void execute_air_motion(std::uintptr_t core,std::uint64_t now,AirMotionWriter writer) noexcept {
    if(lift_over_step(core,now,writer))return;
    if(!air_motion_pending.load(std::memory_order_acquire))return try_redirect(core,now,writer);
    logging::Locked lock(mutex);
    if(!air_motion_pending.load(std::memory_order_relaxed) || core!=rider.core ||
       motion_boundary==MotionBoundary::preparation)return;
    if(motion_boundary==MotionBoundary::ground) {
        NoBailSkater observed_owner{};
        const auto current=frame(now,observed_owner).action;
        const auto rows=physics_history.events();
        const auto queued=air_motion;
        auto execution=queued;
        air_motion_pending.store(false,std::memory_order_release);air_motion={};
        air_receipt.state=AirMotionReceipt::State::refused;air_receipt.at=now;air_receipt.reason="ground changed";
        const auto& request=execution.request;
        if(!writer || now>=request.valid_until || rows.empty() || rows.back().frame!=current ||
           !ground_motion::rolling(current) || !landing_rollout::same(execution.frame,current))return;
        if(const auto why=motion_authority_refusal(request.binding,request.cancel_controls,current,observed_owner,now,
                MotionCheck::exclusive)) {air_receipt.reason=why;return;}
        const auto& latest=rows.back();
        if(!latest.motion.known || !latest.motion.root_known || !ground_motion::allowed(request.velocity,latest.motion.velocity))return;
        execution.frame=current;
        execution.source={latest.motion.root_position,latest.motion.velocity,latest.seconds,current.physics_step};
        std::array<float,3> result{};
        if(!writer(execution,result)) {
            air_receipt.reason=execution.refusal;
            if(queued.second_step || !ground_motion::passing(execution.refusal))return;
            // The same request, its deadline and every check above hold for the next step too.
            air_motion=queued;air_motion.second_step=true;
            air_receipt.state=AirMotionReceipt::State::pending;
            air_motion_pending.store(true,std::memory_order_release);
            return;
        }
        air_receipt.reason="unknown_result";
        if(!landing_pitch::known(result))return;
        air_receipt={AirMotionReceipt::State::submitted,request.sequence,now,current,result};
        return;
    }
    if(motion_boundary==MotionBoundary::rollout) {
        const auto& request=air_motion.request;
        NoBailSkater observed_owner{};
        const auto current=frame(now,observed_owner).action;
        const auto rows=physics_history.events();
        const auto retire=[&] {
            air_motion_pending.store(false,std::memory_order_release);
            air_receipt.state=AirMotionReceipt::State::refused;air_receipt.at=now;
            air_motion={};
        };
        if(!writer || now>=request.valid_until || rows.empty() || rows.back().frame!=current ||
           !motion_authority_locked(request.binding,request.cancel_controls,current,observed_owner,now) ||
           !landing_rollout::riding(current)) {retire();return;}
        const auto& latest=rows.back();
        const auto& motion=latest.motion;
        const auto& normal=air_motion.rollout.axis;
        const bool dropping=landing_rollout::lip(normal) &&
            landing_rollout::dropping(motion.velocity,normal);
        if(!motion.known || !motion.root_known || (!dropping && !landing_rollout::aligned(motion.velocity,
             normal,.90f*landing_rollout::horizontal(normal)))) {retire();return;}
        if(current.contacts!=0xc000 || motion.board_up[1]<.98f || std::abs(motion.velocity[1])>.55f)return;
        const auto plan=landing_rollout::plan(rows,air_motion.frame,request.step,
            air_motion.rollout.axis,now);
        if(!plan)return;
        AirMotionExecution execution=air_motion;
        execution.frame=current;execution.rollout=*plan;
        execution.source={motion.root_position,motion.velocity,latest.seconds,current.physics_step};
        retire(); // One physical attempt, even if writing fails.
        std::array<float,3> result{};
        if(!landing_rollout::delta(*plan,motion.velocity) || !writer(execution,result) ||
           !std::all_of(result.begin(),result.end(),[](float v){return std::isfinite(v) && std::abs(v)<1000;}))return;
        air_receipt={AirMotionReceipt::State::submitted,execution.request.sequence,now,current,result};
        return;
    }
    const auto pending=air_motion;
    NoBailSkater owner{};const auto observed=frame(now,owner);
#if defined(DINGOSDK_DEV_TOOLS)
    phase_trace::Attempt attempt{pending,air_receipt,observed.action.physics_step,
        observed.correlation.observed.physics_step,now,observed.checked_at,observed.correlation.mismatches};
#endif
    const char* rejected=nullptr;
    if(!writer)rejected="no_writer";
    else if(now>=pending.request.valid_until)rejected="deadline";
    else if(!air_motion_owner(pending.request,observed.action,owner,now))rejected="ownership";
    // A flip pressed with RT, or one that ends here, is no other flight.
    else if(!(pending.request.face.steered()?guided_air(observed.action) && same_transfer(pending.frame,observed.action):
              same_air_motion(pending.frame,observed.action,pending.request.control==17)))rejected="flight_changed";
    // The first swept leg of a released deck Ollie is at incoming
    // velocity. The source-step callback precedes that leg, even when
    // stock animation has already reconstructed a different wheel rate.
    // Wait for the endpoint without starting a write or changing the ticket.
    // At that callback require the original owner and all launch evidence
    // again. A missing interval, cancellation or expiry still fails closed.
    const auto& request=pending.request;
    if(!rejected && !request.face.steered() && request.control==17 && request.redirect_clear && request.face.lip &&
       request.limits.velocity>.30f && request.limits.position<=.05f &&
       request.limits.elapsed>0 && pending.source.step==observed.action.physics_step)return;
    // One attempt only. Failure and partial native publication never rearm the
    // original input, and a later caller cannot reuse its geometry deadline.
    air_motion_pending.store(false,std::memory_order_release);air_motion={};
    air_receipt.state=AirMotionReceipt::State::refused;air_receipt.at=now;
    if(rejected) {
        air_receipt.reason=rejected;
        if(request.late_launch) {
            const auto why=air_motion_refusal(request,observed.action,owner,now);
            note_late_launch(why?why:rejected,request.sequence,observed.action.physics_step);
            late_refused=request.sequence;
        }
        return;
    }
    AirMotionExecution execution=pending;execution.frame=observed.action;
    // A checked upper approach needs its own complete launch witness.
    // A missing lease cannot leave the skater on an outward-only arc.
    const auto history=physics_history.events();
    const bool retained=rail_exit.initialized(observed.action)>=0;
    const bool redirect=contact_subscription && pending.request.redirect_clear;
    // A guided transfer steers every following step from the live pose. It
    // needs this owner's flight and a checked wall, not a launch profile.
    const bool guided=pending.request.redirect_clear && pending.request.face.guide.on;
    const auto drop=redirect && !guided?
        landing_redirect::dropped(history,observed.action,pending.frame,pending.request,
            pending.source.position,pending.request.velocity,retained,&execution.released_ollie):landing_redirect::Drop::none;
    const bool authorized=guided || (redirect && (drop!=landing_redirect::Drop::none ||
        landing_redirect::launched(history,observed.action,pending.request,
            pending.source.position,pending.request.velocity)));
    // The short, higher-drift release sweep requires the actual 103
    // unload and two adjacent static-wheel witnesses. A missing face or
    // a different launch family cannot authorize its relaxed component.
    const auto& limits=pending.request.limits;
    if(!guided && pending.request.control==17 && limits.velocity>.30f &&
       (limits.position<=.05f || drop==landing_redirect::Drop::static_deck) &&
       (!authorized || !execution.released_ollie)) {
        air_receipt.reason="release_witness";return;
    }
    if(guided && !landing_pitch::approaching(pending.request.face,pending.source.position,pending.request.velocity,true)) {
        air_receipt.reason="guide_approach";return;
    }
    if(pending.request.face.lip && !authorized) {
        air_receipt.reason=redirect?"launch_witness":"missing_corridor";return;
    }
    std::array<float,3> applied{};
    const bool written=writer(execution,applied);
    if(pending.request.late_launch)
        note_late_launch(written?"submitted":execution.refusal,pending.request.sequence,observed.action.physics_step,0,applied[0],applied[2],nullptr,pending.request.kept);
    if(!written){air_receipt.reason=execution.refusal;return;}
    air_receipt.reason="invalid_output";
    if(!std::all_of(applied.begin(),applied.end(),
        [](float v){return std::isfinite(v) && std::abs(v)<1000;}))return;
    const auto delivery=execution.rail_trajectory?AirMotionReceipt::State::trajectory_submitted:
        AirMotionReceipt::State::submitted;
    air_receipt={delivery,pending.request.sequence,now,observed.action,applied};
    rollout_available=pending.request.control==17;
    if(pending.request.face.ride.on) {
        redirect_armed=lane_armed=false;redirect_status="ride";
        drop_pitch_carry();
        pitch_prepared={};pitch_pending=false;pitch_request=pending.request;
        pitch_request.face.gravity=pending.request.gravity;
        pitch_step=0;redirect_pitch_ready=false;redirect_brake={};
        ride_start=air_receipt;spin_used=false;spin_side=0;
        // A free ride ends any ride before it and leaves the board to the game.
        const bool steer=!pending.request.face.ride.free;
        pitch_guided.store(steer,std::memory_order_release);
        pitch_rig.store(steer?observed.action.owner.rig:0,std::memory_order_release);
        return;
    }
    if(pending.request.control==17 &&
       landing_pitch::approaching(pending.request.face,pending.source.position,applied,true)) {
        redirect_armed=authorized && !guided;
        lane_armed=redirect_armed && pending.request.face.lip && drop==landing_redirect::Drop::none &&
            landing_lane::neutral(captured,now);
        redirect_status=guided?"guided":!authorized?"no_launch":drop==landing_redirect::Drop::static_deck?"deck":
            drop==landing_redirect::Drop::stationary?"rail":"rising";
        drop_pitch_carry();
        pitch_prepared={};pitch_pending=false;
        pitch_request=pending.request;pitch_step=0;redirect_pitch_ready=false;redirect_brake={};
        if(pitch_request.face.lip && pending.request.gravity>=3 && pending.request.gravity<=60)
            pitch_request.face.gravity=pending.request.gravity;
        pitch_request.face.stall=drop==landing_redirect::Drop::stationary ||
            (!pending.request.redirect_clear && retained &&
            landing_rollout::stall_pitch(history,pending.frame,pending.request.face));
        pitch_guided.store(pitch_request.face.guide.on,std::memory_order_release);
        spin_used=false;spin_side=0;
        pitch_rig.store(observed.action.owner.rig,std::memory_order_release);
    }
}
namespace {
// The same buttons and stick that spin an ordinary flight. The stick also picks
// tricks, so it turns the board only once it has been held to one side.
// Landing with the grab still held is a wipeout, by choice. The game
// keeps its own grab flag up for a few steps after B is let go, so the button
// decides, and the flag only tells a grab from a press that did nothing.
bool guided_grab(std::uint64_t now) noexcept {
    return captured.known && now>=captured.at && now-captured.at<input::PadOutputs::lifetime_ms &&
        (captured.pad.buttons&0x2000u) && grabs::blocks_flip(rider);
}
float guided_spin(std::uint64_t now) noexcept {
    if(!captured.known || now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms) {
        spin_side=0;return 0;
    }
    constexpr unsigned left=0x100,right=0x200;
    const auto shoulder=captured.pad.buttons&(left|right);
    const float stick=-static_cast<float>(captured.pad.left_x)/32767.f;
    const int side=stick>transfer_guide::spin_dead?1:stick<-transfer_guide::spin_dead?-1:0;
    if(side!=spin_side){spin_side=side;spin_since=now;}
    if(shoulder)return shoulder==left?1.f:shoulder==right?-1.f:0.f;
    return side && now-spin_since>=transfer_guide::spin_hold_ms?std::clamp(stick,-1.f,1.f):0.f;
}
}
bool landing_pitch_armed(std::uintptr_t rig) noexcept {
    return rig && pitch_rig.load(std::memory_order_acquire)==rig;
}
namespace {
// One step of a guided flight without the program: its path, its press and its
// rider are those of the step before. Whoever owns the program may be ending the
// flight, so this lasts a few steps at most, and the writer checks the world again.
bool carry_landing_pitch(std::uintptr_t rig,std::uintptr_t context,std::uint64_t now,
        PitchPass pass,PitchWriter writer,void* user,PitchTrace& trace) noexcept {
    std::lock_guard lock(pitch_carry.mutex);
    auto& carry=pitch_carry;
    trace.busy=true;
    if(!writer || !carry.sequence || carry.rig!=rig || carry.context!=context ||
       pitch_rig.load(std::memory_order_acquire)!=rig || now<carry.since ||
       now-carry.since>transfer_guide::longest_flight_ms)return false;
    trace.sequence=carry.sequence;trace.reason="program_busy";
    NoBailSkater owner{};
    const auto current=frame(now,owner).action;
    if(!current.valid || !same_transfer(carry.start,current) || launch_pop(current.flip_id) ||
       current.physics_step<=carry.step || current.physics_step<carry.checked ||
       current.physics_step-carry.checked>missed_step::longest)return false;
    trace.step=trace.observed_step=current.physics_step;
    trace.observed_owner=current.owner_generation;
    trace.spin=carry.spin;trace.spun=carry.spun;trace.grab=carry.grab;
    trace.flip=current.flip_id!=-1;
    if(pass==PitchPass::prepare) {
        if(current.physics_step<=carry.prepared.physics_step || !writer(current,carry.face,user))return false;
        carry.prepared=current;carry.pending=true;
    } else {
        if(!carry.pending || current!=carry.prepared)return false;
        carry.pending=false;
        if(!writer(current,carry.face,user))return false;
        carry.step=current.physics_step;
    }
    carry.used=trace.carried=true;trace.busy=false;
    return true;
}
}
bool execute_landing_pitch(std::uintptr_t rig,std::uintptr_t context,std::uint64_t now,
        PitchPass pass,PitchWriter writer,void* user,PitchTrace* trace) noexcept {
    if(!rig || pitch_rig.load(std::memory_order_acquire)!=rig)return false;
    // Native motion can be called while another writer owns the program.
    // Never wait on that writer from a physics callback.
    logging::Later later;std::unique_lock lock(mutex,std::try_to_lock);
    // One skipped step lets AIR201 snap a transferring board level. The other
    // holders only copy state, so give them a moment, never an open wait.
    if(!lock.owns_lock() && pitch_guided.load(std::memory_order_acquire)) {
        const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(2);
        do std::this_thread::yield();
        while(!lock.try_lock() && std::chrono::steady_clock::now()<until);
    }
    // It is still busy. A skipped reference sends the board to the game's own
    // path, into the rider (AC431, AC433, AC439).
    if(!lock.owns_lock() && trace && pitch_guided.load(std::memory_order_acquire))
        return carry_landing_pitch(rig,context,now,pass,writer,user,*trace);
    if(!lock.owns_lock() || pitch_rig.load(std::memory_order_relaxed)!=rig || !writer ||
       pitch_request.binding.owner.context!=context)return false;
    if(trace){trace->sequence=pitch_request.sequence;trace->redirect=redirect_status;}
    const auto retire=[] {pitch_rig.store(0,std::memory_order_release);return false;};
    const bool ride=pitch_request.face.ride.on;
    const bool guided=pitch_request.face.guide.on || ride;
    const auto& submitted=ride?ride_start:air_receipt;
    if(submitted.state!=AirMotionReceipt::State::submitted || submitted.sequence!=pitch_request.sequence ||
       now<submitted.at || now-submitted.at>(guided?transfer_guide::longest_flight_ms:std::uint64_t{1500}) ||
       (air_motion_pending.load(std::memory_order_relaxed) && !(ride && air_motion.request.face.ride.on)))
        return retire();
    NoBailSkater owner{};
    const auto observation=frame(now,owner);
    const auto& current=observation.action;
    if(trace) {
        trace->step=current.physics_step;
        const auto& published=observation.correlation.observed;
        trace->observed_step=published.physics_step;
        trace->observed_owner=published.owner_generation;
        trace->live_known=observation.live.valid;
        trace->live_state=observation.live.state;
        trace->published_known=published.valid;
        trace->published_state=published.state;
        trace->mismatches=observation.correlation.mismatches;
    }
    if(!current.valid) {
        if(trace)trace->reason="no_current_frame";
        return false;
    }
    if(guided) {
        // The original press already launched this flight. Later buttons are
        // tricks or a Revert for the landing, so they never end the crossing.
        // A flip turns the board under the rider and a grab holds it: under both
        // the rider still has to cross the lip and turn for the landing. Only
        // the launch's own pop is left to finish by itself.
        if(!same_transfer(submitted.frame,current))return retire();
        if(trace)trace->reason="trick";
        const float spin=guided_spin(now);
        if(spin!=0)spin_used=true;
        if(trace){trace->spin=spin;trace->spun=spin_used;}
        const bool flipping=current.flip_id!=-1;
        if(flipping && launch_pop(current.flip_id))return false;
        if(trace){trace->flip=flipping;trace->grab=guided_grab(now);}
        if(const auto reason=motion_authority_refusal(pitch_request.binding,0,current,owner,now,
               MotionCheck::guided_transfer,reserved_turn.sequence)) {
            if(trace)trace->reason=reason;
            return false;
        }
        std::lock_guard carry_lock(pitch_carry.mutex);
        auto& carry=pitch_carry;
        if(carry.used && carry.sequence==pitch_request.sequence) {
            pitch_step=std::max(pitch_step,carry.step);
            if(carry.prepared.physics_step>pitch_prepared.physics_step) {
                pitch_prepared=carry.prepared;pitch_pending=carry.pending;
            } else if(!carry.pending && carry.prepared==pitch_prepared)pitch_pending=false;
        }
        carry.used=false;
        const auto keep=[&] {
            carry.rig=rig;carry.context=context;carry.sequence=pitch_request.sequence;carry.since=submitted.at;
            carry.step=pitch_step;carry.checked=current.physics_step;carry.face=pitch_request.face;
            carry.start=submitted.frame;carry.prepared=pitch_prepared;carry.pending=pitch_pending;
            carry.spin=spin;carry.spun=spin_used;carry.grab=guided_grab(now);
        };
        if(current.physics_step<=pitch_step)return false;
        if(trace)trace->reason="publication_order";
        if(pass==PitchPass::prepare) {
            if(current.physics_step<=pitch_prepared.physics_step)return false;
            if(!writer(current,pitch_request.face,user)) {
                if(ride && trace && trace->finished){carry.sequence=0;return retire();}
                keep();
                return false;
            }
            pitch_prepared=current;pitch_pending=true;keep();
            return true;
        }
        if(pass!=PitchPass::drive)return false;
        if(current!=pitch_prepared) {
            // Whatever the reason, this step has no reference of ours. The board
            // still must not go to the game's own path for it.
            keep();
            if(!trace || current.physics_step<pitch_prepared.physics_step || !pitch_prepared.physics_step ||
               current.physics_step-pitch_prepared.physics_step>missed_step::longest ||
               carry.coasted==current.physics_step)return false;
            carry.coasted=current.physics_step;trace->coast=true;trace->reason="not_prepared";
            return writer(current,pitch_request.face,user);
        }
        if(!pitch_pending)return false;
        pitch_pending=false;
        const bool written=writer(current,pitch_request.face,user);
        if(written)pitch_step=current.physics_step;
        keep();
        return written;
    }
    if(!same_air_motion(air_receipt.frame,current,true))return retire();
    const auto input_edge=pitch_edge(current,now);
    if(input_edge==PitchEdge::refused)return retire();
    if(input_edge==PitchEdge::unresolved){if(trace)trace->reason="await_landing";return false;}
    const auto landing_reservation=input_edge==PitchEdge::landing?reserved_turn.sequence:0;
    const auto conflicts=pitch_request.cancel_controls&~(1u<<17);
    auto check=MotionCheck::exclusive;
    if(grab_input.active) {
        // The input journal retains the evaluated grab through touchdown.
        // Suspend only for our own subsequent B on this exact flight. Never
        // extend the RT deadline, reclaim the button or steer a held actor.
        if(grab_input.control.source!=input::ControlSource::buttons || grab_input.control.code!=13 ||
           grab_input.sequence<=pitch_request.sequence || grab_input.pressed_at<air_receipt.at ||
           !same_grab_flight(grab_input.origin,current) || !grabs::available(grab_service) ||
           !captured.known || now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms ||
           grab_conflict(conflicts&~0x2000u))return retire();
        if(!grab_input.released || current.sampled_at<grab_input.released_at ||
           !evaluated_grab(current) || grabs::blocks_flip(rider)) {
            if(trace)trace->reason="grab";
            return false;
        }
        check=MotionCheck::post_grab_pitch;
    }
    if(const auto reason=motion_authority_refusal(pitch_request.binding,conflicts,current,owner,now,check,landing_reservation)) {
        if(trace)trace->reason=reason;
        return retire();
    }
    // AIR201 publishes the reference between these two callbacks. Only
    // its same-frame drive may consume that publication, exactly once.
    if(current.physics_step<=pitch_step)return false;
    if(trace)trace->reason="publication_order";
    if(pass==PitchPass::prepare) {
        if(current.physics_step<=pitch_prepared.physics_step)return false;
        if(!writer(current,pitch_request.face,user))return false;
        pitch_prepared=current;pitch_pending=true;redirect_pitch_ready=false;
        return true;
    }
    if(pass!=PitchPass::drive || !pitch_pending || current!=pitch_prepared)return false;
    pitch_pending=false;
    if(!writer(current,pitch_request.face,user))return false;
    pitch_step=current.physics_step;
    redirect_pitch_ready=(captured.pad.buttons&redirect_yaw)==0;
    return true;
}
namespace {
// The fastest recorded step of the same flight in the last approach_ms: before a
// touch the present one, and after it the approach the touch ended.
body_motion::Sample recorded_approach(const skater_control::Frame& current,std::uint64_t now) noexcept {
    body_motion::Sample result{};float fastest=-1;
    for(const auto& step:physics_history.events()) {
        const auto& v=step.motion.velocity;const float speed=v[0]*v[0]+v[2]*v[2];
        if(!step.motion.known || !step.motion.root_known || now<step.at ||
           now-step.at>PreparedMotionExecution::approach_ms || !same_transfer(step.frame,current) ||
           !std::isfinite(speed) || speed<fastest)continue;
        fastest=speed;result={step.motion.root_position,v,step.seconds,step.frame.physics_step};
    }
    return result;
}
}
void execute_prepared_motion(std::uintptr_t core,std::uintptr_t rig,std::uintptr_t caller,
        std::uint64_t now,PreparedMotionWriter writer,void* user) noexcept {
    if(!air_motion_pending.load(std::memory_order_acquire))return;
    logging::Locked lock(mutex);
    if(!air_motion_pending.load(std::memory_order_relaxed) || core!=rider.core ||
       rig!=rider.rig || !caller || motion_boundary!=MotionBoundary::preparation)return;
    const auto pending=air_motion;
    air_motion_pending.store(false,std::memory_order_release);air_motion={};
    air_receipt.state=AirMotionReceipt::State::refused;air_receipt.at=now;
    NoBailSkater owner{};const auto observed=frame(now,owner);
    air_receipt.reason="native contact writer unavailable";
    if(!writer)return;
    const auto wait=[&](const char* why) {
        air_motion=pending;
        air_receipt={AirMotionReceipt::State::pending,pending.request.sequence,now,pending.frame,{}};
        air_receipt.reason=why;
        air_motion_pending.store(true,std::memory_order_release);
    };
    // The game can show flip 0 for one step while it settles on no trick at all. AC327
    // pack21 pressed A one step before that, and lost a plant that eight later steps had
    // room for. It is the same flight, so the press keeps its place until its own deadline.
    if(const auto& f=observed.action;f.flip_known && f.flip_id==0 && now<pending.request.valid_until &&
       same_transfer(pending.frame,f)) {wait("the game's own selection is settling");return;}
    if(const auto why=air_motion_refusal(pending.request,observed.action,owner,now)) {
        air_receipt.reason=why;return;
    }
    air_receipt.reason="original contact observation changed";
    // The crouch and the selected action may change on the way to the wall.
    // It must be the same flight, and nothing may be selected now.
    if(!unselected_air(observed.action) || !same_transfer(pending.frame,observed.action))return;
    air_receipt.reason="native contact preparation refused";
    const auto& request=pending.request;
    const auto& original=presses.get(request.control).press;
    const PreparedMotionExecution execution{observed.action,pending.source,
        {request.binding,request.control,request.sequence,request.step,request.valid_until,request.cancel_controls},
        original.origin,original.at,captured,prepared_parameters,recorded_approach(observed.action,now)};
    // Keep the program reservation serialized through the fixed native
    // transaction. The writer must not call back into control_program.
    const auto result=writer(execution,rig,caller,user);
    if(result==PreparedMotionResult::waiting) {
        // No physical operation was attempted. Preserve the original source,
        // input and deadline; a later preparation rechecks every owner again.
        wait("native contact geometry is not ready");
    } else if(result==PreparedMotionResult::submitted) {
        air_receipt={AirMotionReceipt::State::submitted,request.sequence,now,observed.action,{}};
        contact_hold={request.sequence};
    }
}
namespace {
bool resistance_owner(const ResistanceRequest& request,const skater_control::Frame& current,
        const NoBailSkater& owner,std::uint64_t now) noexcept {
    if(!program || !current_locked() || !same_rider(current,owner) || !balance ||
       !balance_until || now>=balance_until || !balance->supported(current,now) ||
       !current.valid || current.state!=100 || current.mode!=1 || current.airborne || current.rail_family ||
       (current.contacts!=0x4000u && current.contacts!=0x8000u) || (current.stance_and_push&0x40u) ||
       !captured.known || now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms ||
       gesture_playback.busy() || pending_decision.active || repeat_input.live || grab_input.active ||
       rail_input.active || pending_balance.match || reserved_turn.sequence ||
       air_motion_pending.load(std::memory_order_relaxed) || !actor::permits_gesture(session,rider))return false;
    const auto receipt=balance->receipt(now);
    return receipt.holding && !receipt.releasing && receipt.input_sequence==request.input_sequence &&
        receipt.episode==request.balance_episode;
}
bool same_resistance_support(const skater_control::Frame& a,const skater_control::Frame& b) noexcept {
    return a.valid && b.valid && a.owner==b.owner && a.owner_generation==b.owner_generation &&
        a.contact_generation==b.contact_generation && a.action_generation==b.action_generation &&
        a.mode_generation==b.mode_generation && a.contacts==b.contacts &&
        a.stance_and_push==b.stance_and_push;
}
}
std::string resistance(std::string_view owner,std::optional<ResistanceRequest> request,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner)return "no owned resistance program";
    if(!request) {reset_resistance();return {};}
    if(!request->valid() || (request->material_count && (!program->definition.observe_contacts || !contact_subscription)))
        return "invalid bounded resistance request or unavailable contact subscription";
    NoBailSkater native{};const auto observed=frame(now,native);
    if(!resistance_owner(*request,observed.action,native,now)) {
        reset_resistance();return "supported resistance ownership changed";
    }
    if(!resistance_active.load(std::memory_order_relaxed) || now>=resistance_lease.valid_until ||
       resistance_lease.request.input_sequence!=request->input_sequence ||
       resistance_lease.request.balance_episode!=request->balance_episode ||
       resistance_lease.request.animation_ticket!=request->animation_ticket ||
       !same_resistance_support(resistance_lease.frame,observed.action)) {
        resistance_budget.reset();resistance_previous={};resistance_material=0;
    }
    // Changing the selected coefficient must not erase native loss accounting.
    resistance_lease={observed.action,*request,now+input::PadOutputs::lifetime_ms};
    resistance_active.store(true,std::memory_order_release);
    return {};
}
void execute_resistance(std::uintptr_t core,std::uint64_t now,ResistanceWriter writer) noexcept {
    if(!resistance_active.load(std::memory_order_acquire))return;
    logging::Locked lock(mutex);
    if(!resistance_active.load(std::memory_order_relaxed) || core!=rider.core)return;
    NoBailSkater native{};const auto observed=frame(now,native);
    const auto current=observed.action;
    if(!writer || now>=resistance_lease.valid_until ||
       !resistance_owner(resistance_lease.request,current,native,now) ||
       !same_resistance_support(resistance_lease.frame,current)) {reset_resistance();return;}
    if(resistance_previous.valid && current.physics_step==resistance_previous.physics_step) {
        if(current!=resistance_previous)reset_resistance();
        return;
    }
    if(resistance_previous.valid && (current.physics_step<resistance_previous.physics_step ||
       current.sampled_at<resistance_previous.sampled_at)) {reset_resistance();return;}
    if(resistance_previous.valid &&
       (!same_resistance_support(resistance_previous,current) ||
        current.physics_step!=resistance_previous.physics_step+1 ||
        current.sampled_at<resistance_previous.sampled_at ||
        current.sampled_at-resistance_previous.sampled_at>150))resistance_budget.reset();
    // A refused writer cannot leave a speculative post-write speed in the budget.
    auto next=resistance_budget;
    auto execution=resistance_lease;execution.frame=current;execution.previous=resistance_previous;
    execution.contact_subscription=contact_subscription;execution.previous_material=resistance_material;
    std::uint64_t material{};
    if(!writer(execution,next,material)) {reset_resistance();return;}
    resistance_budget=next;resistance_previous=current;resistance_material=material;
}
// A native grab can leave its stock grabbing property high for several
// wheels-down samples after B was released. Report a temporary refusal
// only on the exact flight that published its evaluated grab. This never
// claims the trigger, extends its deadline or permits a turn while busy.
bool released_grab_settling(const SupportTurnRequest& request,const skater_control::Frame& current,
        std::uint64_t now) noexcept {
    if(!request.reserve || request.balance_episode || request.control<16 || !grabs::available(grab_service) ||
       (captured.pad.buttons&0x2000u))return false;
    const auto& button=presses.get(13);
    const auto& trigger=presses.get(request.control).press;
    if(!button.press.sequence || !button.released || !button.release.sequence ||
       button.release.sequence>=trigger.sequence || button.release.at>trigger.at ||
       now<button.release.at || now-button.release.at>1000 || !button.press.origin.airborne ||
       button.press.origin.owner!=current.owner || button.press.origin.owner_generation!=current.owner_generation ||
       !current.airborne_episode || button.press.origin.airborne_episode!=current.airborne_episode ||
       button.press.origin.air_departure+(current.airborne?0u:1u)!=current.air_departure ||
       !grabs::blocks_flip(rider))return false;
    const auto rows=physics_history.events();
    for(std::size_t i=rows.size();i>0;--i) {
        const auto& row=rows[i-1];
        if(row.at<button.press.at || row.at>now || now-row.at>1000)break;
        if(row.air_grab && row.at<=trigger.at && same_grab_flight(button.press.origin,row.frame))return true;
    }
    return false;
}
std::string support_turn(std::string_view owner,SupportTurnRequest request,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !current_locked() || !balance || !program->definition.support_turn ||
       request.control<4 || request.control>=18 || !request.sequence ||
       (request.side!=skater_control::RevertSide::frontside && request.side!=skater_control::RevertSide::backside))
        return "no matching supported-turn program";
    const auto& definition=program->definition;
    if(std::find(definition.control_order.begin(),definition.control_order.end(),request.control)==definition.control_order.end() ||
       (request.control<16?!(definition.capture_buttons&(1u<<request.control)):
           !(definition.capture_triggers&(1u<<(request.control-16)))))
        return "turn input is not captured";
    expire_turn_reservation(now);
    const bool reserved=reserved_turn.sequence && reserved_turn.control==request.control &&
        reserved_turn.sequence==request.sequence && reserved_turn.side==request.side &&
        request.valid_until<=reserved_turn.valid_until;
    if(reserved_turn.sequence && !reserved)return "another supported-turn reservation owns the input";
    const auto& original=presses.get(request.control);
    if(request.decline) {
        if(request.reserve || request.balance_episode || reserved_turn.sequence ||
           original.press.sequence!=request.sequence || !direct_candidate(request.control,original))
            return "direct turn is no longer unresolved";
        declined_turn[request.control]=request.sequence;
        // Only the next controller observation can admit standalone pressure.
        return {};
    }
    if(!reserved && declined_turn[request.control]==request.sequence)return "direct turn was declined";
    if(!reserved && !request.reserve && !request.balance_episode && !request.landing_step &&
       conflicted_turn.sequence==request.sequence && conflicted_turn.control==request.control &&
       conflicted_turn.side==request.side && request.valid_until<=conflicted_turn.valid_until &&
       original.owner==2 && original.press.sequence==request.sequence &&
       now>=original.press.at && now<request.valid_until) {
        conflicted_turn={};
        NoBailSkater checked_owner{};
        const auto checked=frame(now,checked_owner);
        if(checked.action.valid && same_rider(checked.binding,checked_owner) &&
           conflict_context(original.press,checked,now))
            return "another original control conflicts with the turn";
    }
    const auto configured=definition.support_turn->direct_control;
    if(!request.reserve && !reserved && !request.balance_episode && configured<18 &&
       !original.press.origin.airborne && (request.control!=configured || now<original.press.at ||
       now-original.press.at>=150 || request.valid_until<original.press.at ||
       request.valid_until-original.press.at>150))
        return "direct turn does not match the configured trigger or deadline";
    const bool landing=request.control==17 && original.press.landing_step &&
        request.landing_step==original.press.landing_step && !original.press.origin.valid &&
        !request.balance_episode && (request.reserve || (reserved && request.landing_step==reserved_turn.landing_step));
    if(request.landing_step && !landing)return "landing witness changed";
    if(original.press.sequence!=request.sequence || (reserved?original.owner!=2:original.owner!=0) ||
       original.press.balance_episode!=request.balance_episode ||
       (!original.press.origin.valid && !landing) || now<original.press.at || request.valid_until<=now ||
       request.valid_until<original.press.at ||
       request.valid_until-original.press.at>definition.balance->air_request_ms)
        return "original turn input is unavailable or expired";
    NoBailSkater owner_now{};const auto observed=frame(now,owner_now);
    const auto& current=observed.action;
    const auto origin=landing?landing_truck(original.press,current,now):original.press.origin;
    if(landing && (!origin.valid || original.released || request.valid_until-origin.sampled_at>250 ||
       captured.controls.triggers!=2 || captured.pad.buttons))
        return "landing contact changed";
    if(!same_rider(observed.binding,owner_now) || !current.valid ||
       origin.owner!=current.owner || origin.owner_generation!=current.owner_generation ||
       origin.rail_family || origin.sampled_at>original.press.at || original.press.at-origin.sampled_at>150 ||
       (!origin.airborne && ((origin.state!=100 && origin.state!=103) ||
           !keeps_turn_action(origin,current))) ||
       origin.airborne_episode!=current.airborne_episode ||
       (origin.airborne?(current.airborne?
            (!request.reserve || origin.air_departure!=current.air_departure):
            origin.air_departure+1!=current.air_departure):origin.air_departure!=current.air_departure) ||
       current.rail_family ||
       !captured.known || now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms ||
       gesture_playback.busy() || pending_decision.active || repeat_input.live || grab_input.active ||
       rail_input.active || pending_balance.match)
        return "native supported-turn ownership changed";
    if(!actor::permits_gesture(session,rider)) {
        if(released_grab_settling(request,current,now))return "native grab settling";
        return "native supported-turn ownership changed";
    }
    if(request.balance_episode) {
        // A script may choose the side/context, but it cannot create balance
        // authority or reuse a landing edge. Start from the current physical
        // pose within the original 150 ms input window, preserving contact,
        // action and stance ownership across intervening ordinary steps.
        if(request.reserve || request.valid_until-original.press.at>150 ||
           balance->receipt(now).episode!=request.balance_episode ||
           !balance_until || now>=balance_until || balance_conflict() ||
           origin.airborne || current.airborne || origin.state!=100 || current.state!=100 ||
           origin.mode!=1 || current.mode!=1 || origin.contacts!=current.contacts ||
           origin.contact_generation!=current.contact_generation ||
           origin.action_generation!=current.action_generation ||
           origin.stance_and_push!=current.stance_and_push ||
           current.physics_step<origin.physics_step)
            return "original supported balance changed";
        auto next=*balance;
        if(!next.start_turn(current,request.side,request.sequence,original.press.at,now))
            return "native balance support is not available";
        const auto consume=[&](std::span<const std::uint64_t> footprint){return journal.consume(footprint,2);};
        if(!presses.claim(request.control,2,request.valid_until,now,consume))
            return "original turn input was already consumed";
        *balance=next;push_until=0;push_delivered=false;++progress.requests;
        return {};
    }
    // Do not suppress any unrelated held command to admit the new action.
    const auto held=static_cast<std::uint32_t>(captured.pad.buttons)|
        (static_cast<std::uint32_t>(captured.controls.triggers)<<16);
    const auto conflicts=static_cast<std::uint32_t>(definition.balance->entry_cancel_buttons)|
        (static_cast<std::uint32_t>(definition.balance->entry_cancel_triggers)<<16);
    if(held&conflicts&~(1u<<request.control))return "another original control conflicts with the turn";
    if(request.reserve) {
        if(balance->busy())return "another balance action owns native support";
        if(reserved)return {}; // Idempotent, never renew the original deadline.
        const auto consume=[&](std::span<const std::uint64_t> footprint){return journal.consume(footprint,2);};
        if(!presses.claim(request.control,2,request.valid_until,now,consume))
            return "original turn input was already consumed";
        reserved_turn=request;conflicted_turn={};push_until=0;push_delivered=false;
        if(turn_wait.parent==request.sequence)turn_wait.reserved=true;
        return {};
    }
    auto next=*balance;
    if(!next.start_support_turn(current,request.side,request.sequence,original.press.at,now))
        return "native support is not available";
    const auto consume=[&](std::span<const std::uint64_t> footprint){return journal.consume(footprint,2);};
    check_turn_wait(current,now);
    if(!reserved && !presses.claim(request.control,2,request.valid_until,now,consume))
        return "original turn input was already consumed";
    reserved_turn={};
    *balance=next;
    support_turn_sequence=request.sequence;support_turn_control=request.control;
    support_turn_until=now+definition.support_turn->waiting_ms;
    // Only a landing's Revert. A turn on the flat ends at the edge, where a held RT looks for a ramp.
    knocked_turn=reserved?KnockedTurn{request,original.press.at,current.owner_generation,current.airborne_episode,
        current.physics_step}:KnockedTurn{};
    if(turn_wait.parent==request.sequence)deliver_turn_wait(current,now,false);
    else if(turn_wait.parent)note_turn("different_turn",now);
    push_until=0;push_delivered=false;++progress.requests;
    return {};
}
std::string end_balance(std::string_view owner,std::uint64_t sequence,bool bail,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !current_locked() || !balance || !sequence ||
       balance->receipt(now).input_sequence!=sequence || !balance->busy())
        return "no matching supported balance input";
    // An endpoint calculated on the prior truck raced the suspended hold.
    // Withdraw that exact lease, as the package does on an unsupported row.
    if(balance->switching()) {
        balance_until=0;balance->stop();
        return "no matching supported balance input";
    }
    if(!balance->supported(now))
        return "no matching supported balance input";
    NoBailSkater current_owner{};
    const auto observed=frame(now,current_owner);
    if(!same_rider(observed.binding,current_owner) || !observed.action.valid ||
       observed.action.owner!=observed.binding.owner || observed.action.state!=100 ||
       observed.action.mode!=1 || (observed.action.contacts!=0x4000u && observed.action.contacts!=0x8000u) ||
       !actor::permits_gesture(session,rider))return "native balance ownership changed";
    if(bail) {
        const auto serial=request_balance_bail(current_owner);
        if(!serial)return "native balance impact was refused";
        balance_bail_serial=serial;
    }
    balance_until=0;
    if(bail)balance->stop();else balance->putdown(observed.action,now);
    return {};
}
std::string request_move(std::string_view owner,MoveRequest request,std::uint64_t now) {
    logging::Locked lock(mutex);
    if(!program || plugin!=owner || !current_locked())return "no owned input program";
    const auto* move=moves::find(request.move);
    if(!move)return "unsupported move";
    const auto refused=[&](const char* why) {
        // One already under way keeps its own receipt.
        if(!move_input.active() && !move_input.finger_flight)progress.move={move->id,moves::Phase::refused,request.sequence,now};
        return std::string(why);
    };
    if(request.control<4 || request.control>15 || !request.sequence)return refused("a move needs an original button press");
    const auto& press=presses.get(request.control);
    if(press.press.sequence!=request.sequence)return refused("this is not the latest press of that button");
    // A body flip can name the press that holds its grab, however old.
    const bool holding=move->kind==moves::Kind::body_flip && grab_input.active && grab_input.sequence==request.sequence;
    if(!holding && press.owner && press.owner!=1)return refused("this press is already used");
    if(request.valid_until<=now || request.valid_until-now>input::SequenceProgram::maximum_window_ms || now<press.press.at ||
       (!holding && now-press.press.at>input::SequenceProgram::maximum_window_ms))return refused("the press is too old");
    NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
    if(!same_rider(observed.binding,current_owner))return refused("native owner observation is unavailable");
    if(!captured.known || now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms)return refused("the controller has not been read");
    // The press is taken only for a move that can start, and given to nobody else.
    if(const auto* why=start_move(*move,press.press.token,request.sequence,observed.action,now))return refused(why);
    if(!holding && !press.owner && !presses.claim(request.control,1,press.press.at,now,
        [&](std::span<const std::uint64_t> footprint){return journal.consume(footprint,1);})) {
        cancel_move(now);return refused("this press is already used");
    }
    return {};
}
std::string hold(std::string_view owner,Hold action,bool active,std::uint64_t now,std::uint64_t sequence) {
    logging::Locked lock(mutex);
    if(action==Hold::balance_input) {
        if(!program || plugin!=owner || !current_locked() || !balance || !program->definition.balance_input ||
           !sequence || balance->receipt(now).input_sequence!=sequence)return "no matching balanced input reservation";
        if(!active) {balance_input.until=0;balance_input.retire();return {};}
        NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
        if(!same_rider(observed.binding,current_owner) || !balance->supported(observed.action,now) ||
           !balance_until || now>=balance_until || !captured.known || now<captured.at ||
           now-captured.at>=input::PadOutputs::lifetime_ms || !actor::permits_gesture(session,rider))
            return "balanced input support is unavailable";
        balance_input.until=now+input::PadOutputs::lifetime_ms;return {};
    }
    if(const auto stick=stick_hold(action);stick.until) {
        if(!program || plugin!=owner)return active?"no owned input program":"";
        if(!active) {*stick.until=0;return {};}
        if(!current_locked())return "no owned input program";
        NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
        if(!same_rider(observed.binding,current_owner) || !captured.known || now<captured.at ||
           now-captured.at>=input::PadOutputs::lifetime_ms || !stick.support(observed.binding))return stick.refusal;
        *stick.until=now+input::PadOutputs::lifetime_ms;return {};
    }
    if(action!=Hold::push && action!=Hold::balance)return "unsupported native hold";
    if(action==Hold::balance) {
        if(program && plugin==owner && balance &&
           (!sequence || sequence!=balance->receipt(now).input_sequence))return "balance input identity changed";
        if(!active) {if(program && plugin==owner && balance){balance_until=0;balance->stop();}return {};}
        if(!program || plugin!=owner || !current_locked() || !balance)return "no owned balance program";
        NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
        if(!same_rider(observed.binding,current_owner) || !balance->busy() || !captured.known ||
           now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms ||
           !actor::permits_gesture(session,rider))return "owned balance input is unavailable";
        balance->renew_switch();
        balance_until=now+input::PadOutputs::lifetime_ms;return {};
    }
    if(!active) {if(program && plugin==owner) {push_until=0;push_transition={};kept_push={};}return {};}
    if(!program || plugin!=owner || !current_locked())return "no owned input program";
    NoBailSkater current_owner{};const auto observed=frame(now,current_owner);
    if(!same_rider(observed.binding,current_owner) || !captured.known ||
       now<captured.at || now-captured.at>=input::PadOutputs::lifetime_ms ||
       (reserved_turn.sequence && now<reserved_turn.valid_until) ||
       push_conflict(captured.pad) || push_stick_released(captured.pad) ||
       gesture_playback.busy() || pending_decision.active || move_input.active() || !actor::permits_gesture(session,rider)) {
        push_until=0;push_transition={};return "native push is not available";
    }
    // A previously correlated read can race a transition before the script
    // submits its renewal. Refuse the renewal, preserving only the old lease.
    if(!captured.origin.valid || push_transition.waiting || !push_support(observed.action)) {
        if((balance && balance->reserve_vertical()) || !push_transition.retaining(observed,now)) {
            push_until=0;push_transition={};
        }
        return "native push is not available";
    }
    // A legitimate script renewal can race the first resumed delivery.
    // It must not turn that undelivered packet into an ordinary mask.
    if(push_transition.pause!=PushTransition::Pause::resumed || push_transition.masked)
        push_transition.pause=PushTransition::Pause::none;
    push_until=now+input::PadOutputs::lifetime_ms;
    // The next poll can miss its frame again. What the script just saw counts.
    if(kept_push.until)kept_push={now+program->definition.push_keep_ms,observed.action.owner_generation};
    return {};
}
namespace {
bool stick_frame(const skater_control::Frame& current,std::uint64_t now) noexcept {
    return current.valid && current.owner.valid() && current.owner_generation &&
        current.contact_generation && current.action_generation && current.physics_step &&
        now>=current.sampled_at && now-current.sampled_at<=150 && !current.rail_family;
}
bool stick_air(const skater_control::Frame& current) noexcept {
    return current.airborne && (current.state==200 || current.state==201) &&
        current.contacts==0 && current.airborne_episode && current.airborne_started_known &&
        current.airborne_started_at<=current.sampled_at;
}
bool stick_ground(const skater_control::Frame& current) noexcept {
    return !current.airborne && (current.state==100 || current.state==103);
}
bool stick_owner(const skater_control::Frame& proof) noexcept {
    bool owned_grab{};
    if(grab_input.active) {
        const auto& origin=grab_input.origin;
        owned_grab=same_grab_flight(origin,proof) &&
            grabs::continues(grab_service,rider,origin.airborne_episode,
                {origin.owner_generation,origin.contact_generation,origin.action_generation},
                {origin.airborne_episode,origin.air_departure});
        if(grab_input.reentry && !owned_grab)return false;
        const auto native=grabs::controls(grab_service,rider,origin.airborne_episode,gesture_tick);
        if(!owned_grab || native.selector() || native.transition)return false;
    }
    return stick_air(proof)?
        actor::permits_air_steering(session,rider,ticket,owned_grab):
        actor::permits_gesture(session,rider);
}
bool mode_edge_proof(const control_observer::ControlFrames& observed,std::uint64_t at) noexcept {
    const auto& origin=observed.correlation.observed;
    const auto& live=observed.live;
    return !observed.action.valid && observed.binding.valid &&
        observed.correlation.mismatches==skater_control::Correlation::mode_changed &&
        stick_frame(origin,at) && stick_air(origin) && origin.state==200 && origin.mode==0 &&
        origin.flip_known && origin.selection_object && origin.selection_generation && origin.mode_generation &&
        !(origin.stance_and_push&0x40u) && observed.binding==origin &&
        live.valid && live.state==200 && live.crouch_mode==2 && !(live.words[1]&0xc000u) &&
        (live.words[0]&0x60u)==origin.stance_and_push;
}
// Only a configured fixed rail launch can retain this original mode-only
// publication gap. The general journal and script receipt stay uncorrelated.
bool rail_launch_edge_proof(const control_observer::ControlFrames& observed,std::uint64_t now) noexcept {
    const auto& origin=observed.correlation.observed;
    return !observed.action.valid && observed.binding.valid && observed.binding==origin &&
        observed.correlation.mismatches==skater_control::Correlation::mode_changed &&
        skater_control::rail_pop_input_ready(skater_control::RailObservation::from_frame(origin),now) &&
        origin.selection_object && origin.selection_generation && origin.mode_generation &&
        origin.flip_known && observed.live.valid && observed.live.crouch_mode<=2;
}
bool rail_launch_permitted() noexcept {
    return program->gestures && !gesture_playback.busy() && !pending_decision.active &&
        !repeat_input.playback.busy() && !grab_input.active && !reserved_turn.sequence && !pending_balance.match &&
        !air_motion_pending.load() && (!balance || !balance->busy()) &&
        actor::permits_gesture(session,rider);
}
void check_pending_rail_launch(const skater_control::Frame& current,std::uint64_t now,bool original_dispatch) noexcept {
    auto& pending=pending_rail_launch;if(!pending.match)return;
    const auto& press=presses.get(pending.control);
    const auto& pattern=program->definition.rules[pending.match.rule].pattern;
    // An original publication can dispatch after its physical edge. This exact
    // duplicate neither advances history nor confirms output, and cannot move
    // the deadline away from the physical press.
    const auto checked_at=original_dispatch && current==pending.origin && now<press.press.at?physical_at:now;
    bool retained=false;
    for(const auto& event:journal.events())if(event.sequence==pending.match.footprint.events[0] && event.owners==2)retained=true;
    if(!retained || press.press.sequence!=pending.match.footprint.events[0] || press.released ||
       !(captured.pad.buttons&(1u<<pending.control)) || checked_at<press.press.at ||
       checked_at-press.press.at>150 ||
       (pattern.inclusive_boundary?checked_at-press.press.at>pattern.window_ms:checked_at-press.press.at>=pattern.window_ms) ||
       !rail_launch_permitted()) {pending={};return;}
    if(!current.valid)return; // The locked observation below must still prove the same mode-only gap.
    if(!skater_control::rail_pop_input_ready(skater_control::RailObservation::from_frame(current),checked_at) ||
       current.state!=pending.origin.state || current.flip_id!=pending.origin.flip_id ||
       current.selection_generation!=pending.origin.selection_generation ||
       !rail_continues(pending.previous,current)) {pending={};return;}
    pending.previous=current;
}
void observe_rail_launch(const control_observer::ControlFrames& observed,std::uint64_t now) noexcept {
    // Run the existing matcher over just this newly received edge, retaining
    // its configured priority/tags/window. Multi-edge and selected launches do
    // not acquire this private witness and no held sample can recreate it.
    for(const auto& event:journal.events()) {
        if(event.sequence<=rail_launch_cursor)continue;
        rail_launch_cursor=event.sequence; // A refused edge cannot retry, even at the same timestamp.
        if(pending_rail_launch.match || !rail_launch_permitted() || !rail_launch_edge_proof(observed,now) ||
           event.token.source!=input::ControlSource::buttons || event.token.edge!=input::ControlEdge::press)continue;
        const auto control=static_cast<unsigned>(event.token.code);
        const auto& press=presses.get(control);
        if(control>=16 || press.press.sequence!=event.sequence || press.press.at!=now ||
           press.press.origin.valid || press.released || !(captured.pad.buttons&(1u<<control)))continue;
        const std::array events{press.press};
        const auto match=program->rules.recognize(events,now,[&](std::uint64_t)->std::optional<std::uint32_t> {
            return 4u | (1u<<(8+press.press.direction));
        });
        if(!match)continue;
        const auto& rule=program->definition.rules[match.rule];
        if(!launch_action(rule.action) || rule.after_release || rule.pattern.required_tags!=4 ||
           rule.pattern.count!=1 || rule.pattern.steps[0].source!=input::ControlSource::buttons ||
           rule.pattern.steps[0].edge!=input::ControlEdge::press)continue;
        if(presses.claim(control,3,press.press.at,now,
           [](std::span<const std::uint64_t> footprint){return journal.consume(footprint,2);})) {
            pending_rail_launch={match,observed.correlation.observed,observed.correlation.observed,control};
        }
    }
}
// A fresh airborne flip can arrive during the released rail stick tail
// after the selector retired. The missing selector grants no authority.
// Require the independent actor at the edge and now, on this exact poll,
// plus the original released rail press and uninterrupted departure.
bool retired_rail_tail(const Event& edge,const skater_control::Frame& current,
                       std::int32_t verified_pop,std::uint64_t now,std::uint64_t window) noexcept {
    const auto& g=progress.gesture;
    if(!launch_live || !launch_release_sent || !launch_jump_observed || air_gesture ||
       !gesture_origin.valid || !gesture_origin.rail_family || gesture_origin.airborne ||
       g.phase!=GestureDelivery::Phase::releasing || !g.press_sequence ||
       g.release_sequence<=g.press_sequence || edge.sequence<=g.release_sequence ||
       g.released_at<g.pressed_at || edge.at!=now || now<g.released_at || now-g.released_at>window ||
       (verified_pop!=1 && verified_pop!=16) || verified_pop!=g.native_id || edge.retired_pop!=verified_pop ||
       !unselected_air(current) || current.mode!=2 || current!=launch_frame ||
       current!=edge.origin || current!=captured.origin || !captured.known || captured.at!=now ||
       current.owner!=gesture_origin.owner || current.owner_generation!=gesture_origin.owner_generation ||
       gesture_origin.airborne_episode==UINT64_MAX || current.airborne_episode!=gesture_origin.airborne_episode+1 ||
       current.air_departure!=gesture_origin.air_departure || !held_stance(current) ||
       pending_decision.active || current.sampled_at<g.released_at || current.sampled_at>now ||
       edge.token.source!=input::ControlSource::buttons || edge.token.edge!=input::ControlEdge::press ||
       edge.token.code>=16 || captured.pad.buttons!=(1u<<edge.token.code) || captured.controls.triggers)return false;
    const auto control=channel(gesture_control);
    if(control>=16 || (captured.pad.buttons&(1u<<control)))return false;
    const auto& released=presses.get(control);
    return released.press.sequence==g.press_sequence && released.released &&
        released.release.sequence==g.release_sequence && released.release.at==g.released_at;
}
// A rail Ollie can retire its native jump selector before its authored
// stick tail finishes. Preserve only a complete airborne Manual pair on
// that exact launch. Neither a held setup nor a later A can inherit it.
bool rail_balance_tail(const Event& first,const Event& last,const skater_control::Frame& current,
                       std::uint64_t now) noexcept {
    const auto& g=progress.gesture;
    if(!launch_live || !launch_release_sent || !launch_jump_observed || air_gesture ||
       !gesture_origin.valid || !gesture_origin.rail_family || gesture_origin.airborne ||
       !skater_control::rail_pop_jump(g.native_id) || !g.press_sequence ||
       g.release_sequence<=g.press_sequence || first.sequence<=g.release_sequence ||
       g.released_at<g.pressed_at || current.sampled_at>now || now-current.sampled_at>150 ||
       first.at<g.released_at || first.sequence>=last.sequence || first.at>=last.at ||
       last.at>now || !program->definition.balance ||
       now-last.at>program->definition.balance->air_request_ms ||
       !unselected_air(current) || current.mode!=2 || current!=launch_frame ||
       current.owner!=gesture_origin.owner || current.owner_generation!=gesture_origin.owner_generation ||
       gesture_origin.airborne_episode==UINT64_MAX ||
       current.airborne_episode!=gesture_origin.airborne_episode+1 ||
       current.air_departure!=gesture_origin.air_departure || !held_stance(current) ||
       !same_air_motion(first.origin,current) || !same_air_motion(last.origin,current) ||
       first.origin.selection_generation!=current.selection_generation ||
       last.origin.selection_generation!=current.selection_generation ||
       !same_grab_flight(first.origin,current) || !same_grab_flight(last.origin,current) ||
       ((first.buttons|last.buttons)&program->definition.balance->entry_cancel_buttons) ||
       (g.phase!=GestureDelivery::Phase::releasing && g.phase!=GestureDelivery::Phase::delivered))return false;
    if(first.sequence<=journal.rail_balance_barrier)return false;
    // A trigger or conflicting button may have been released before
    // the terminal throw. Its original edge still splits this pair.
    const auto& policy=*program->definition.balance;
    const auto cancel=policy.entry_cancel_buttons|(std::uint32_t{policy.entry_cancel_triggers}<<16);
    for(unsigned id=0;id<18;++id)
        if((cancel&(1u<<id)) && control_versions[id]>=first.sequence)return false;
    const auto control=channel(gesture_control);
    if(control>=16 || (captured.pad.buttons&(1u<<control)))return false;
    const auto& released=presses.get(control);
    return released.press.sequence==g.press_sequence && released.released &&
        released.release.sequence==g.release_sequence && released.release.at==g.released_at;
}
bool followed_pop() noexcept {
    return launch_live && launch_release_sent && progress.gesture.release_sequence && !air_gesture;
}
// The pair after any jump of ours, from the ground or a rail, in that jump's
// own flight. The launch proof has followed the jump into this very step.
bool pop_balance_tail(const Event& first,const Event& last,const skater_control::Frame& current,
                      std::uint64_t now) noexcept {
    const auto& g=progress.gesture;
    if(!launch_live || !launch_release_sent || !launch_jump_observed || air_gesture || !program->definition.balance ||
       !gesture_origin.valid || gesture_origin.airborne || !g.press_sequence || g.release_sequence<=g.press_sequence ||
       first.sequence<=g.release_sequence || first.sequence>=last.sequence || first.at>=last.at || last.at>now ||
       now-last.at>program->definition.balance->air_request_ms ||
       !current.valid || !current.airborne || current.contacts || current.sampled_at>now || now-current.sampled_at>150 ||
       !launch_frame.valid || current.physics_step!=launch_frame.physics_step ||
       !current.flip_known || (current.flip_id!=-1 && current.flip_id!=g.native_id) ||
       current.owner!=gesture_origin.owner || current.owner_generation!=gesture_origin.owner_generation ||
       gesture_origin.airborne_episode==UINT64_MAX || current.airborne_episode!=gesture_origin.airborne_episode+1 ||
       current.air_departure!=gesture_origin.air_departure || !held_stance(current) ||
       !same_grab_flight(last.origin,current) || first.sequence<=journal.pop_balance_barrier ||
       // The first throw may fall beside the takeoff step, before it has a
       // frame of its own. It came after the release of the jump followed here.
       (first.origin.valid && (first.origin.owner!=current.owner || first.origin.owner_generation!=current.owner_generation)))return false;
    const auto& policy=*program->definition.balance;
    if((first.buttons|last.buttons)&policy.entry_cancel_buttons)return false;
    const auto cancel=policy.entry_cancel_buttons|(std::uint32_t{policy.entry_cancel_triggers}<<16);
    for(unsigned id=0;id<18;++id)
        if((cancel&(1u<<id)) && control_versions[id]>=first.sequence)return false;
    return true;
}
bool owned_released_pop(const skater_control::Frame& proof) noexcept {
    if(!launch_live || !launch_release_sent || air_gesture || gesture_origin.rail_family ||
       !gesture_origin.valid || gesture_origin.airborne ||
       (gesture_origin.state!=100 && gesture_origin.state!=103) ||
       !progress.gesture.press_sequence || !progress.gesture.release_sequence ||
       progress.gesture.phase!=GestureDelivery::Phase::releasing ||
       (progress.gesture.native_id!=1 && progress.gesture.native_id!=16) ||
       !decision_current(physical_at) || (pending_decision.active && !pending_decision.release_delivered) ||
       !stick_air(proof) || !proof.flip_known || proof.flip_id!=progress.gesture.native_id ||
       proof.owner!=gesture_origin.owner || proof.owner_generation!=gesture_origin.owner_generation ||
       gesture_origin.airborne_episode==UINT64_MAX ||
       proof.airborne_episode!=gesture_origin.airborne_episode+1 ||
       proof.air_departure!=gesture_origin.air_departure || !held_stance(proof,true))return false;
    const auto control=channel(gesture_control);
    if(control>=16 || (captured.pad.buttons&(1u<<control)))return false;
    const auto& released=presses.get(control);
    if(released.press.sequence!=progress.gesture.press_sequence || !released.released ||
       released.release.sequence!=progress.gesture.release_sequence ||
       released.release.at>proof.sampled_at)return false;
    if(!launch_frame.valid || launch_frame.owner!=proof.owner ||
       launch_frame.selection_generation!=proof.selection_generation)return false;
    if(launch_frame.physics_step==proof.physics_step)return launch_frame==proof && launch_jump_observed;
    const auto& before=launch_frame.physics_step<proof.physics_step?launch_frame:proof;
    const auto& after=launch_frame.physics_step<proof.physics_step?proof:launch_frame;
    // A published own jump may precede its launch listener. Validate the same
    // retained release in either callback order without advancing that listener,
    // retiring the RS tail or borrowing a future owner/selection observation.
    return before.physics_step && after.sampled_at>=before.sampled_at &&
        after.sampled_at-before.sampled_at<=150 &&
        skater_control::released_jump_continues(skater_control::jump_observation(before),
            skater_control::jump_observation(after),push_handoff);
}
bool pending_stick_permitted(const AirStickBinding& binding,const AirStickHold& hold) noexcept {
    return !grab_conflict(binding.cancel_controls) &&
        !(captured.pad.buttons&((1u<<8)|(1u<<9))&~(1u<<binding.control)) &&
        (!balance || !balance->busy()) && !rail_input.active && !reserved_turn.sequence &&
        !air_motion_pending.load() &&
        ((!gesture_playback.busy() && !pending_decision.active) || owned_released_pop(hold.origin)) &&
        stick_owner(hold.origin);
}
bool pending_stick_frame(const AirStickHold& hold,const skater_control::Frame& current,
        std::uint64_t now) noexcept {
    const auto& original=hold.origin;
    return stick_frame(current,now) && stick_air(current) && current.mode==2 &&
        current.owner==original.owner && current.selection_generation==original.selection_generation &&
        current.physics_step>original.physics_step && current.sampled_at>=original.sampled_at &&
        current.airborne_started_known && current.airborne_started_at==original.airborne_started_at &&
        skater_control::released_jump_continues(skater_control::jump_observation(original),
            skater_control::jump_observation(current));
}
// Retain only the already claimed mode witness while its same jump publication
// catches up. The synchronized binding is cancellation evidence, never output or
// a repaired original edge. Confirmation still requires the physical poll clock.
bool pending_stick_gap(const AirStickBinding& binding,const AirStickHold& hold,
        const control_observer::ControlFrames& observed,std::uint64_t now) noexcept {
    if(mode_edge_proof(observed,now) && observed.correlation.observed==hold.origin)return true;
    if(!owned_released_pop(hold.origin))return false;
    const auto& current=observed.binding;
    const auto& live=observed.live;
    const auto pressed_at=presses.get(binding.control).press.at;
    using C=skater_control::Correlation;
    constexpr auto allowed=C::future_frame|C::state_changed|C::mode_changed;
    return !observed.action.valid && observed.correlation.mismatches &&
        !(observed.correlation.mismatches&~allowed) &&
        current.valid && current==observed.correlation.observed &&
        observed.checked_at>=now && observed.checked_at>=pressed_at &&
        observed.checked_at-pressed_at<=150 && stick_frame(current,observed.checked_at) &&
        (current==hold.origin || pending_stick_frame(hold,current,observed.checked_at)) &&
        live.valid && (live.state==200 || live.state==201) && live.state>=current.state &&
        live.crouch_mode==2 && !(live.words[1]&0xc000u) &&
        (live.words[0]&0x60u)==hold.origin.stance_and_push;
}
void check_pending_sticks(const skater_control::Frame& current,std::uint64_t now,bool original_dispatch) noexcept {
    for(std::size_t index=0;index<program->definition.air_sticks.size();++index) {
        auto& hold=air_sticks[index];if(!hold.pending_mode)continue;
        const auto& binding=program->definition.air_sticks[index];
        const auto& original=presses.get(binding.control);
        // Publication precedes listener dispatch. The exact frame that proved
        // this edge may reach us after its input, with an older publication clock.
        // Preserve that frame and the original deadline; only use the existing
        // physical input clock for this callback's cancellation checks. This
        // cannot confirm the hold or authorize output without a fresh input read.
        const auto checked_at=original_dispatch && current==hold.origin && now<original.press.at?
            physical_at:now;
        if(!hold.active || original.press.sequence!=hold.sequence || original.released ||
           !(captured.pad.buttons&(1u<<binding.control)) || checked_at<original.press.at ||
           checked_at-original.press.at>150 || !pending_stick_permitted(binding,hold) ||
           (current.valid && current!=hold.origin && !pending_stick_frame(hold,current,checked_at))) {
            hold.active=false;hold.pending_mode=false;
        }
    }
}
void check_pending_observation(const control_observer::ControlFrames& observed,std::uint64_t now) noexcept {
    if(!walk.contact_gap(observed,now))walk.check(observed.action);
    check_pending_sticks(observed.action,now);
    check_pending_rail_launch(observed.action,now);
    if(pending_rail_launch.match && !observed.action.valid &&
       (!rail_launch_edge_proof(observed,now) || observed.correlation.observed!=pending_rail_launch.previous))
        pending_rail_launch={};
    for(std::size_t index=0;index<program->definition.air_sticks.size();++index) {
        auto& hold=air_sticks[index];
        if(hold.pending_mode && (observed.action.valid?!pending_stick_frame(hold,observed.action,now):
           !pending_stick_gap(program->definition.air_sticks[index],hold,observed,now))) {
            hold.active=false;hold.pending_mode=false;
        }
    }
}
void observe_air_sticks(const control_observer::ControlFrames& observed,std::uint64_t now) noexcept {
    const auto& action=observed.action;
    for(std::size_t index=0;index<program->definition.air_sticks.size();++index) {
        const auto& binding=program->definition.air_sticks[index];
        auto& hold=air_sticks[index];
        // A missing live correlation cannot erase an admitted physical hold.
        // The authenticated original frame may only continue or revoke it;
        // new edges and emitted stick output still require live correlation.
        const auto& current=action.valid || !hold.active?action:captured_binding;
        const auto& original=presses.get(binding.control);
        const bool source=original.press.sequence && !original.released &&
            (captured.pad.buttons&(1u<<binding.control));
        if(hold.sequence!=original.press.sequence && !original.press.origin.valid) {
            hold={};hold.sequence=original.press.sequence;
            // Only this original edge can claim a bounded mode-publication witness.
            // The journal stays invalid; later held samples cannot qualify it.
            if(source && original.press.at==now && (binding.control==8 || binding.control==9) &&
               mode_edge_proof(observed,now)) {
                hold.origin=observed.correlation.observed;
                if(pending_stick_permitted(binding,hold) &&
                   presses.claim(binding.control,3,original.press.at,now,
                       [](std::span<const std::uint64_t> footprint){return journal.consume(footprint,2);})) {
                    hold.active=true;hold.pending_mode=true;hold.flight=hold.origin.airborne_episode;
                }
            }
        }
        if(hold.pending_mode) {
            check_pending_sticks(action,now);
            if(!hold.pending_mode)continue;
            if(action.valid) {
                if(!pending_stick_frame(hold,action,now)) {hold.active=false;hold.pending_mode=false;continue;}
                hold.pending_mode=false;
            } else {
                if(!pending_stick_gap(binding,hold,observed,now)) {
                    hold.active=false;hold.pending_mode=false;
                }
                continue;
            }
        }
        const auto& edge_origin=original.press.origin.valid?original.press.origin:hold.origin;
        const bool valid=source && stick_frame(current,now) && edge_origin.valid &&
            edge_origin.owner==current.owner &&
            edge_origin.owner_generation==current.owner_generation &&
            now>=original.press.at;
        if(!valid) {hold.active=false;continue;}
        if(hold.sequence!=original.press.sequence) {
            hold={};hold.sequence=original.press.sequence;
            // Qualification belongs to this physical edge. Removing a conflict
            // later cannot turn the same held button into a new command.
            const auto& origin=original.press.origin;
            const bool same=origin.airborne_episode==current.airborne_episode &&
                origin.air_departure==current.air_departure;
            const bool preparation=binding.prepare_control && stick_ground(origin) &&
                stick_ground(current) && same && (captured.pad.buttons&(1u<<*binding.prepare_control));
            const bool airborne=stick_air(origin) && stick_air(current) && same;
            if((!preparation && !airborne) || grab_conflict(binding.cancel_controls) ||
               (balance && balance->busy()) || rail_input.active || air_motion_pending.load() ||
               !stick_owner(captured.origin))continue;
            if(!presses.claim(binding.control,3,original.press.at,now,
                [](std::span<const std::uint64_t> footprint){return journal.consume(footprint,2);}))continue;
            hold.sequence=original.press.sequence;hold.origin=origin;hold.active=true;
            if(airborne)hold.flight=current.airborne_episode;
        }
        if(!hold.active)continue;
        if(current.owner!=hold.origin.owner || current.owner_generation!=hold.origin.owner_generation ||
           current.air_departure!=hold.origin.air_departure) {hold.active=false;continue;}
        if(stick_air(current)) {
            if(!hold.flight) {
                if(!hold.prepared || now<hold.prepared_at || now-hold.prepared_at>binding.preparation_ms ||
                   hold.origin.airborne_episode==UINT64_MAX ||
                   current.airborne_episode!=hold.origin.airborne_episode+1 ||
                   current.airborne_started_at<hold.prepared_at) {hold.active=false;continue;}
                hold.flight=current.airborne_episode;
            }
            if(current.airborne_episode!=hold.flight)hold.active=false;
        } else if(stick_ground(current) && !hold.flight &&
                  current.airborne_episode==hold.origin.airborne_episode) {
            if(binding.prepare_control && (captured.pad.buttons&(1u<<*binding.prepare_control))) {
                hold.prepared=true;hold.prepared_at=current.sampled_at;
            } else if(!hold.prepared || now<hold.prepared_at ||
                      now-hold.prepared_at>binding.preparation_ms)hold.active=false;
        } else hold.active=false;
    }
}
// The turn a plugin asked for (AirTurn). AC33 measured the game's spin: 5.2 rad/s at full
// stick, reached and lost over about .09 s, and the stick acts about two physics steps
// later. So let go once the board will stop within the slack by itself, counting what was
// already sent, and take the stick again only when it has clearly missed.
constexpr float air_turn_speed=5.2f,air_turn_settle=.09f,air_turn_slack=.10f,air_turn_again=.20f;
void apply_air_turn(input::PadOutput& output) noexcept {
    if(!air_turn.valid_until)return;
    const auto& current=captured.origin;
    constexpr int dead=11468; // As transfer_guide::spin_dead, of the stick's full travel.
    const bool player=(captured.pad.buttons&(0x000fu|0x0300u|0x2000u)) || grab_input.active ||
        std::abs(int{captured.pad.left_x})>dead || std::abs(int{captured.pad.left_y})>dead;
    const auto rows=physics_history.events();
    if(player || physical_at>=air_turn.valid_until || !stick_frame(current,physical_at) || !stick_air(current) ||
       current.airborne_episode!=air_turn.episode || rows.size()<2) {air_turn={};air_turn_side=0;return;}
    if((balance && balance->busy()) || rail_input.active || reserved_turn.sequence ||
       air_motion_pending.load() || !stick_owner(current))return;
    const auto& last=rows[rows.size()-1];const auto& before=rows[rows.size()-2];
    if(!last.motion.known || !before.motion.known || !(last.seconds>=.005f && last.seconds<=.1f) ||
       last.frame.physics_step<=before.frame.physics_step)return;
    constexpr float pi=3.14159265f;
    const auto heading=[](const std::array<float,3>& v) {return std::atan2(v[0],v[2]);};
    const float now_at=heading(last.motion.board_forward);
    const float rate=std::remainder(now_at-heading(before.motion.board_forward),2*pi)/
        (last.seconds*static_cast<float>(last.frame.physics_step-before.frame.physics_step));
    // Let go of, a board can be put back on the game's own heading in one step. No spin does that.
    if(std::abs(rate)>1.5f*air_turn_speed)return;
    float left=std::remainder(heading(air_turn.toward)-now_at,2*pi);
    if(air_turn.either)left=std::remainder(left,pi);
    // Close to half way round, either side is as good: keep to the one already begun.
    const float round=air_turn.either?pi:2*pi;
    if(air_turn_side && left*static_cast<float>(air_turn_side)<0 && std::abs(left)>round*.35f)
        left+=static_cast<float>(air_turn_side)*round;
    if(air_turn_step!=last.frame.physics_step) {
        air_turn_step=last.frame.physics_step;
        air_turn_sent={air_turn_sent[1],air_turn_side};
    }
    float spin=rate,ends=left;
    const float gain=1-std::exp(-last.seconds/air_turn_settle);
    for(const int sent:air_turn_sent) {
        spin+=(static_cast<float>(sent)*air_turn_speed-spin)*gain;ends-=spin*last.seconds;
    }
    ends-=spin*air_turn_settle;
    const float slack=air_turn_side?air_turn_slack:air_turn_again;
    if(std::abs(ends)<=slack || (air_turn_side && ends*static_cast<float>(air_turn_side)<0)) {
        air_turn_side=0;output.left_x=0;return;
    }
    air_turn_side=ends>0?1:-1;
    output.left_x=static_cast<std::int16_t>(ends>0?-31783:31783);output.left_y=0;
}
void apply_air_sticks(input::PadOutput& output) noexcept {
    check_pending_sticks(captured.origin,physical_at);
    if(!stick_frame(captured.origin,physical_at) ||
       (balance && balance->busy()) || rail_input.active || reserved_turn.sequence ||
       air_motion_pending.load())return;
    if(!stick_owner(captured.origin))return;
    const AirStickBinding* selected_binding{};
    for(std::size_t index=0;index<program->definition.air_sticks.size();++index) {
        const auto& binding=program->definition.air_sticks[index];
        const auto& hold=air_sticks[index];
        if(!hold.active || hold.pending_mode || grab_conflict(binding.cancel_controls))continue;
        const auto& original=presses.get(binding.control);
        if(original.released || original.press.sequence!=hold.sequence ||
           !(captured.pad.buttons&(1u<<binding.control)))continue;
        if(selected_binding)return; // Ambiguous simultaneous mappings never pick a winner.
        if((hold.flight && stick_air(captured.origin) && hold.flight==captured.origin.airborne_episode) ||
           (!hold.flight && hold.prepared && stick_ground(captured.origin) &&
            physical_at>=original.press.at && physical_at-original.press.at>binding.neutral_delay_ms))
            selected_binding=&binding;
    }
    if(selected_binding) {
        const bool air=stick_air(captured.origin);
        output.left_x=air?selected_binding->x:0;
        output.left_y=air?selected_binding->y:0;
    }
}
// A physical neutral B can arrive during the 201/1 -> 201/2 takeoff
// publication. State increments contact_generation on that mode change,
// even with no wheel contact. Keep the invalid event invalid. Only the
// next physical poll can confirm it for a one-button airborne grab.
bool free_grab_mode_input() noexcept {
    return captured.known && captured.controls.available && !captured.controls.direction &&
        captured.controls.buttons==captured.pad.buttons && !captured.controls.triggers &&
        captured.pad.buttons==0x2000u && !captured.pad.left_trigger && !captured.pad.right_trigger &&
        grab_service && grabs::available(grab_service) && !grab_input.active && !rail_input.active &&
        !rail.active() && !air_motion_pending.load() && !pending_decision.active &&
        !gesture_playback.busy() && !repeat_input.live && !(balance && balance->busy()) &&
        !pending_balance.match && !pending_rail_launch.match && !reserved_turn.sequence && !turn_wait.parent &&
        actor::permits_gesture(session,rider);
}
bool grab_mode_edge(const control_observer::ControlFrames& seen) noexcept {
    const auto& f=seen.binding;
    const auto rows=physics_history.events();
    return !seen.action.valid && seen.checked_at>=captured.at && seen.correlation.mismatches==skater_control::Correlation::mode_changed &&
        f.valid && f==seen.correlation.observed && f.state==201 && f.mode==1 &&
        seen.live.valid && seen.live.state==201 && seen.live.crouch_mode==2 &&
        !(seen.live.words[1]&0xc000u) && (seen.live.words[0]&0x60u)==f.stance_and_push &&
        f.airborne && !f.contacts && !f.rail_family && f.flip_known && f.flip_id==-1 &&
        !(f.stance_and_push&0x40u) && !previous.buttons && !previous.lt && !previous.rt && !direction &&
        !rows.empty() && rows.back().frame==f && free_grab_mode_input();
}
bool clean_grab_takeoff(const PhysicsStep& row) noexcept {
    const auto& f=row.frame;
    const auto& live=row.publication;
    return f.valid && f.airborne && f.airborne_started_known && !f.contacts && !f.rail_family &&
        f.flip_known && f.flip_id==-1 && f.selection_generation && f.selection_object &&
        live.known && !live.mismatches && live.state==f.state && live.mode==f.mode &&
        !live.contacts && live.request_flags==f.stance_and_push &&
        row.contacts.known && !row.contacts.count && row.contacts.publication &&
        live.support.known && !live.support.count && live.support.publication==row.contacts.publication;
}
// State::observe counts a state change as contact + action, a mode
// change as contact + mode. Both advance flip_wait outside mode 2.
// Follow the actual departure. Neither a specific number of 200 steps
// nor even a 200 step at all is required for an original AIR episode.
bool first_grab_mode_publication() noexcept {
    const auto rows=physics_history.events();
    for(std::size_t i=rows.size();i>=2;--i) {
        const auto& prior=rows[i-2];
        const auto& next=rows[i-1];
        const auto& a=prior.frame;
        const auto& b=next.frame;
        if(!clean_grab_takeoff(next) || !a.valid || a.owner!=b.owner || a.owner_generation!=b.owner_generation ||
           b.physics_step!=a.physics_step+1 || b.sampled_at<a.sampled_at ||
           next.contacts.sampled_at<a.sampled_at || b.air_departure!=a.air_departure)return false;
        if(!a.airborne)
            return !a.rail_family && a.state==100 && a.mode==1 && a.contacts &&
                b.airborne_episode==a.airborne_episode+1 && b.sampled_at==b.airborne_started_at;
        if(!same_grab_flight(a,b) || a.mode!=1 || (a.state!=200 && a.state!=201) || b.state<a.state ||
           b.airborne_started_at!=a.airborne_started_at || b.selection_generation!=a.selection_generation ||
           b.selection_object!=a.selection_object || next.contacts.publication!=prior.contacts.publication+1)
            return false;
        const auto state_delta=unsigned(a.state!=b.state);
        const auto mode_delta=unsigned(a.mode!=b.mode);
        if(b.action_generation!=a.action_generation+state_delta ||
           b.mode_generation!=a.mode_generation+mode_delta ||
           b.contact_generation!=a.contact_generation+state_delta+mode_delta ||
           b.flip_wait_generation!=a.flip_wait_generation+state_delta+mode_delta)return false;
    }
    return false;
}
bool confirmed_grab_mode(std::uint64_t sequence,const control_observer::ControlFrames& seen) noexcept {
    const auto events=journal.events();
    const auto rows=physics_history.events();
    if(events.empty() || rows.size()<3 || !seen.action.valid || seen.action!=seen.binding ||
       seen.correlation.mismatches || seen.checked_at<captured.at || seen.action!=rows.back().frame)return false;
    const auto& edge=events.back();
    const auto& key_press=presses.get(13);
    const auto& prior=rows[rows.size()-2].frame;
    const auto& next=rows.back();
    return edge.sequence==sequence && !edge.origin.valid && !edge.owners && !edge.balance_episode &&
        !key_press.owner && !key_press.released && key_press.press.sequence==sequence &&
        next.input.known && !next.input.origin.valid && next.input.at==edge.at && next.input.pad==captured.pad &&
        edge.at>=prior.sampled_at && edge.at<=next.frame.sampled_at && captured.at>edge.at &&
        seen.checked_at-edge.at<input::PadOutputs::lifetime_ms &&
        prior.state==201 && prior.mode==1 && next.frame.state==201 && next.frame.mode==2 &&
        first_grab_mode_publication() && free_grab_mode_input();
}
// on_step timestamps its observation before publishing it under the observer
// lock. If input races that publication, one synchronous read can see the
// completed original step. Never wait for a step or change the input clock.
bool rt_publication_race(const control_observer::ControlFrames& seen) noexcept {
    using C=skater_control::Correlation;
    const auto& prior=seen.correlation.observed;
    // Rising and neutral traces both sampled 200/1 -> 201/1 -> 201/2.
    // The state and mode can therefore have separate publication edges.
    // The selector also reads zero for a moment while the game changes it
    // (AC259 spinefull2: 201/1, then 0/2 at the press). It names no other state.
    const bool unset=!seen.live.state;
    const auto forward=(prior.state==200 || unset?C::state_changed:0u)|(seen.live.crouch_mode==2?C::mode_changed:0u);
    return !seen.action.valid && forward && seen.correlation.mismatches==forward &&
        prior.valid && prior==seen.binding && prior.airborne && prior.airborne_episode &&
        prior.airborne_started_known && !prior.rail_family && !prior.contacts &&
        (prior.state==200 || prior.state==201) && prior.mode==1 &&
        prior.flip_known && prior.flip_id==-1 && prior.selection_generation && prior.selection_object &&
        !(prior.stance_and_push&0x40u) && seen.live.valid && (seen.live.state==201 || unset) &&
        (seen.live.crouch_mode==1 || seen.live.crouch_mode==2);
}
constexpr std::uint64_t rt_prior_ms=60;
skater_control::Frame reread_rt(unsigned controller,std::uint64_t at,
        const control_observer::ControlFrames& seen) noexcept {
    NoBailSkater verified_owner{};
    const auto verified=frame(at,verified_owner);
    const auto& prior=seen.correlation.observed;
    // A frame stamped just after the press reads as future at the press time.
    const bool ahead=!verified.action.valid && verified.correlation.mismatches==skater_control::Correlation::future_frame;
    const auto& next=ahead?verified.binding:verified.action;
    if(controller!=selected.load() || !current_locked() || verified.checked_at<seen.checked_at)return {};
    // AC198 spine2 and spine4: the mode changed up to 37 ms after the last
    // publication and its own step arrived 1 ms after the press. The press
    // then belongs to the flight step already published before it. That frame
    // is older than the press, so nothing later repairs the edge, and every
    // consumer still needs a current correlated frame of the same flight.
    const bool recent=prior.sampled_at<=at && at-prior.sampled_at<=rt_prior_ms;
    // Nothing read after a zero selector can be the step of this press.
    if(!seen.live.state)
        return recent && same_rider(prior,verified_owner) && verified.binding.valid &&
            verified.binding.airborne_episode==prior.airborne_episode &&
            verified.binding.air_departure==prior.air_departure?prior:skater_control::Frame{};
    if(!ahead && !next.valid && verified.binding==seen.binding && verified.live==seen.live &&
       verified.correlation.mismatches==seen.correlation.mismatches && same_rider(prior,verified_owner))
        return recent?prior:skater_control::Frame{};
    if(!next.valid || (!ahead && verified.correlation.mismatches) || verified.binding!=next || verified.live!=seen.live ||
       !same_rider(next,verified_owner) || next.sampled_at<prior.sampled_at ||
       next.physics_step!=prior.physics_step+1 || next.state!=201 || next.mode!=seen.live.crouch_mode || !next.airborne ||
       next.rail_family || next.contacts || next.stance_and_push!=prior.stance_and_push ||
       next.airborne_episode!=prior.airborne_episode || next.air_departure!=prior.air_departure ||
       !next.airborne_started_known || next.airborne_started_at!=prior.airborne_started_at ||
       !next.flip_known || next.flip_id!=prior.flip_id || next.selection_object!=prior.selection_object ||
       next.selection_generation!=prior.selection_generation ||
       next.action_generation!=prior.action_generation+unsigned(next.state!=prior.state) ||
       next.mode_generation!=prior.mode_generation+unsigned(next.mode!=prior.mode) ||
       next.contact_generation!=prior.contact_generation+1)return {};
    if(ahead || next.sampled_at>at)return recent?prior:skater_control::Frame{};
    return next;
}
// A jump changes its state, mode and trucks one after another as it leaves, each
// up to a step before its own publication. AC274 acidslant2 pressed RT between
// 200/0 and 200/2 and lost the press. It belongs to the step published before it.
// Only a leaving board counts. A landing or a turn has its own witnesses.
skater_control::Frame takeoff_origin(const control_observer::ControlFrames& seen,
        const NoBailSkater& owner,std::uint64_t at) noexcept {
    using C=skater_control::Correlation;
    const auto& prior=seen.correlation.observed;
    const auto& live=seen.live;
    const auto changed=seen.correlation.mismatches;
    if(seen.action.valid || !changed || (changed&~(C::state_changed|C::mode_changed|C::contacts_changed)) ||
       !prior.valid || prior!=seen.binding || prior.rail_family || !prior.flip_known ||
       !prior.selection_generation || !prior.selection_object || (prior.stance_and_push&0x40u) ||
       prior.sampled_at>at || at-prior.sampled_at>rt_prior_ms || !live.valid || !same_rider(prior,owner))return {};
    const bool up=live.state==200 || live.state==201;
    if(prior.airborne) {
        if(!prior.airborne_episode || !prior.airborne_started_known || prior.contacts || (live.words[1]&0xc000u) ||
           !up || (prior.state!=200 && prior.state!=201) || (prior.state==201 && live.state==200) ||
           live.crouch_mode>2)return {};
    } else if(!(prior.state==103 && (live.state==103 || up)) && !(prior.state==100 && live.state==103))return {};
    return prior;
}
// The trucks change contact several times as a board settles on a ramp, each
// time up to one step before the new contact is published. A trigger pressed in
// between belongs to the step published before it, as in reread_rt. AC202
// acidlink1 lost its Revert this way 32 ms after a published step. Only for the
// touchdown itself and its first quarter second, with wheels on the ground.
// The first ground step still carries the crouch mode of the air (AC203
// acidlink2). It is no riding step yet, so the last step in the air stands for it.
constexpr std::uint64_t touchdown_ms=250;
skater_control::Frame touchdown_origin(const control_observer::ControlFrames& seen,std::uint64_t at) noexcept {
    using C=skater_control::Correlation;
    const auto& prior=seen.correlation.observed;
    const auto moved=seen.correlation.mismatches;
    const bool entering=prior.valid && !prior.airborne && prior.state==100 && prior.mode==2;
    if((seen.action.valid && !entering) || (!entering && !(moved&C::contacts_changed)) ||
       (moved&~(C::contacts_changed|C::state_changed|C::mode_changed)) ||
       !prior.valid || prior!=seen.binding || prior.rail_family || !prior.airborne_episode ||
       !prior.flip_known || prior.flip_id!=-1 || !prior.selection_generation || !prior.selection_object ||
       (prior.stance_and_push&0x40u) || prior.sampled_at>at || at-prior.sampled_at>rt_prior_ms ||
       !seen.live.valid || !(seen.live.words[1]&0xc000u) || !balance || balance->busy())return {};
    if(prior.airborne)
        return prior.state==201 && !prior.contacts && (seen.live.state==201 || seen.live.state==100)?prior:skater_control::Frame{};
    // Losing a truck again has its own stricter proof (rt_landing_race).
    const auto rows=physics_history.events();
    if(rows.empty() || rows[rows.size()-1].frame!=prior)return {};
    if(entering) {
        if((moved&C::state_changed) || seen.live.state!=100 || rows.size()<2)return {};
        const auto& before=rows[rows.size()-2].frame;
        return before.valid && before.airborne && before.state==201 && !before.rail_family &&
            before.flip_known && before.flip_id==-1 && before.physics_step+1==prior.physics_step &&
            before.owner==prior.owner && before.owner_generation==prior.owner_generation &&
            before.airborne_episode==prior.airborne_episode && before.air_departure+1==prior.air_departure &&
            at-before.sampled_at<=2*rt_prior_ms?before:skater_control::Frame{};
    }
    if(moved!=C::contacts_changed || prior.state!=100 || prior.mode!=1 ||
       (prior.contacts!=0x4000u && prior.contacts!=0x8000u))return {};
    for(auto i=rows.size();i-->1;) {
        const auto& ground=rows[i].frame;
        const auto& before=rows[i-1].frame;
        if(!ground.valid || ground.airborne || ground.sampled_at>at || at-ground.sampled_at>touchdown_ms ||
           ground.owner!=prior.owner || ground.owner_generation!=prior.owner_generation ||
           ground.airborne_episode!=prior.airborne_episode || ground.air_departure!=prior.air_departure ||
           before.physics_step+1!=ground.physics_step)return {};
        if(before.valid && before.airborne)
            return before.owner_generation==ground.owner_generation && before.airborne_episode==ground.airborne_episode &&
                before.air_departure+1==ground.air_departure?prior:skater_control::Frame{};
    }
    return {};
}
}
void note_ground_edge(const NoBailSkater& owner,const RailEntrySnapshot& offer,std::uint64_t now,
                      std::array<float,3> a,std::array<float,3> b) noexcept {
    logging::Later later;std::unique_lock lock(mutex,std::try_to_lock);
    if(!lock || !program || !balance || rider!=owner || session!=offer.session ||
       rider_generation!=offer.owner_generation || offer.controller!=program->definition.controller ||
       !GroundTransfer::allowed(offer) || !supported_approach(now) ||
       offer.at!=physical_at || offer.step!=captured_binding.physics_step ||
       offer.sequence!=rail_entry(rider,now).sequence)return;
    // A later gather during the spent step must not replace the proof
    // used by repeat reads. Poll identity and release are rechecked in mask.
    if(transfer_trial.spent_session==offer.session && transfer_trial.spent_press==offer.sequence &&
       transfer_trial.spent_step==offer.step)return;
    transfer_trial.offer=offer;transfer_trial.observed=now;
    transfer_trial.a=a;transfer_trial.b=b;
}

RailEntrySnapshot rail_entry(const NoBailSkater& owner,std::uint64_t now) noexcept {
    return entry_publication.read(owner,now);
}

namespace {
// One controller read, as the recognizer and the action checks see it.
struct Poll {
    const control_observer::ControlFrames& observed;
    const NoBailSkater& owner;
    const input::PhysicalControls& raw;
    const decltype(Capture{}.controls)& digital;
    std::uint64_t now{};
    bool supported{};
    const RailInputOwner& rail_input;
    bool rail_active{};
};
struct Attempt {
    input::SequenceProgram::Match<100> match{};
    bool rail_retry{},balance_retry{},grab_retry{},mode_grab{};
    const Event* waiting{}; // A press judged again, with this read as its origin.
};
void act(const Poll& poll,const Attempt& attempt) noexcept;
WaitingPress::Kind waiting_kind(Action action) noexcept;
void remember_presses(const Poll& poll) noexcept;
bool waits_for_direction(WaitingPress::Kind kind,const Event& press,const skater_control::Frame& current,std::uint64_t now) noexcept;
std::uint32_t press_tags(const Event& press,const skater_control::Frame& current) noexcept;
bool pressed_under_jump(const Event& event) noexcept;
void remember_pushed_jump(const Event& press) noexcept;
void retry_presses(const Poll& poll) noexcept;
}
namespace {
// A waiting contact motion must not hold up what the player does next. Another
// of its controls, or the end of its flight, drops it before that input is read.
void yield_contact_motion(const skater_control::Frame& current,std::uint64_t now) noexcept {
    if(!air_motion_pending.load(std::memory_order_relaxed) || motion_boundary!=MotionBoundary::preparation)return;
    const auto& request=air_motion.request;
    const auto controls=static_cast<std::uint32_t>(captured.pad.buttons)|
        (static_cast<std::uint32_t>(captured.controls.triggers)<<16);
    const bool other=(controls&request.cancel_controls&~(1u<<request.control))!=0;
    if(!other && (!current.valid || same_transfer(air_motion.frame,current)))return;
    air_motion_pending.store(false,std::memory_order_release);air_motion={};
    air_receipt.state=AirMotionReceipt::State::refused;air_receipt.at=now;
    air_receipt.reason=other?"conflicting original motion control is held":"original contact observation changed";
}
}
void observe(unsigned controller,const std::optional<input::PadOutput>& physical,
             std::uint64_t now,bool permitted) noexcept {
    if(controller!=selected.load())return;
    logging::Locked lock(mutex);
    if(!program || controller!=program->definition.controller)return;
    pending_landing={};
    if(!permitted){clear_locked("original controller input is no longer permitted");return;}
    if(!physical){clear_locked("original controller input became unavailable");return;}
    if(!current_locked()){clear_locked(reservation_loss_locked());return;}
    NoBailSkater owner_now{};const auto observed=frame(now,owner_now);
    if(const auto why=rider_refusal(observed.binding,owner_now,observed.refusal)){clear_locked(why);return;}
    gesture_observation_current=observed.action.valid;
    const auto held_grab=grab_input.pending;
    grab_input.pending={}; // All interruptions and early returns retire this intent.
    const auto prior_grab_mode=grab_mode_sequence;
    grab_mode_sequence=0;
    const bool supported=push_support(observed.action);
    const bool conflict=push_conflict(*physical);
    if(push_until && push_stick_released(*physical)) {push_until=0;push_transition={};}
    if(conflict || push_stick_released(*physical))kept_push={};
    const bool continuing_push=!supported && push_transition.continuous(observed,*physical,now);
#if defined(DINGOSDK_DEV_TOOLS)
    if(!push_gap_probe.first.at && push_transition.masked && push_delivered && now<push_until &&
       !conflict && !supported && !continuing_push && !observed.action.valid && observed.live.valid &&
       observed.binding.valid && observed.binding==observed.correlation.observed &&
       observed.binding.state==100 && observed.binding.mode==1 && observed.correlation.mismatches) {
        // No extra read or policy re-evaluation. These are the live values
        // that failed correlation, which the empty action cannot describe.
        push_gap_probe.first={"push_uncorrelated",now,observed.binding.physics_step,0,0,0,0,
            observed.correlation.mismatches,observed.live.words[1]&0xc000u,false,true,
            observed.live.state,observed.live.crouch_mode,observed.live.words[0]&0x60u};
        push_gap_probe.owner_generation=observed.binding.owner_generation;
    }
#endif
    if(push_transition.waiting && !continuing_push &&
       (!supported || !push_transition.masked || physical->left_y!=captured.pad.left_y ||
        !push_transition.confirmed(observed.action)))
        push_until=0;
    using Pause=PushTransition::Pause;
    const bool suspend=!supported && !continuing_push && push_transition.suspend(observed,*physical,now);
    const bool resume=push_transition.pause==Pause::published && supported &&
        observed.action==observed.binding && observed.action.sampled_at<=now &&
        PushTransition::resumes(observed.action) && PushTransition::clean_pad(observed,*physical,now);
    const bool resumed=resume || push_transition.pause==Pause::resumed;
    // Keep the first corroborating binding until its controller packet is
    // delivered. A second publication cannot replace the still-unmasked poll.
    const bool superseded=push_transition.pause==Pause::resumed && !push_transition.masked &&
        observed.binding!=captured_binding;
    if(superseded || (push_transition.pending() && !resume) ||
       (resumed && (now<captured.at || !supported || *physical!=captured.pad)) ||
       ((suspend || resumed) && (!actor::permits_gesture(session,rider) ||
          gesture_playback.busy() || pending_decision.active ||
          (balance && balance->reserve_vertical()) || (reserved_turn.sequence && now<reserved_turn.valid_until))))
        push_until=0;
    // Repeated observations without delivery cannot restart the first
    // corroborated packet's 8 ms budget.
    const auto delivery_from=(resume || suspend)?captured.at:
        ((resumed && !push_transition.masked)?push_transition.delivery_from:now);
    push_transition={false,continuing_push,continuing_push?(observed.live.words[1]&0xc000u):0u};
    if(push_until && (suspend || resumed))push_transition.delivery_from=delivery_from;
    if(push_until && suspend)push_transition.pause=observed.live.state==100?Pause::supported:Pause::observed;
    if(push_until && resumed)push_transition.pause=Pause::resumed;
    captured={true,supported && !conflict,now,*physical,observed.action};physical_at=now;
    if(lane_armed && !landing_lane::neutral(captured,now))lane_armed=false;
    if(physical->buttons&redirect_yaw)redirect_pitch_ready=false;
    const bool truck_change=balance && !observed.action.valid &&
        observed.correlation.mismatches==skater_control::Correlation::contacts_changed &&
        observed.binding==observed.correlation.observed && observed.live.valid &&
        observed.live.state==100 && observed.live.crouch_mode==1;
    // Same poll only. This evidence never becomes an action frame.
    captured_return_contacts=truck_change && !observed.binding.contacts ? (observed.live.words[1]&0xc000u) : 0u;
    captured_switch_contact=truck_change &&
        balance->contact_publication(observed.binding,observed.live.words[1]&0xc000u,now);
    captured_binding=observed.binding;
    captured_push_contact=supported;
    if(conflict || (!supported && !continuing_push && !suspend))push_until=0;
    // Right-stick balance preparation cannot inherit a previous push's brief
    // one-truck recovery. A captured launch button is handled below instead.
    if(std::abs(static_cast<int>(physical->right_x))>=9000 || std::abs(static_cast<int>(physical->right_y))>=9000) {
        push_contact.reset();push_delivered=false;push_native_at=0;
    }
    if(push_started && observed.action.valid && !(observed.action.stance_and_push&0x40u))push_cleared=true;
    const input::PhysicalControls raw{physical->buttons,physical->left_x,physical->left_y,
        physical->left_trigger,physical->right_trigger};
    const auto digital=input::normalize_controls(raw,now,true,program->definition.gates);
    captured.controls=digital;
    yield_contact_motion(observed.action,now);
    check_pending_observation(observed,now);
    expire_turn_reservation(now);
    ++progress.samples;
    const bool continuous=journal.advance(now);
    if(!continuous){clear_locked("original controller timestamp ordering changed");return;}
    if(!baselined) {
        previous=raw;direction=digital.direction;baselined=true;
        entry_intent.capture(observed,now,false,true);return;
    }
    hold_wall_touch(observed,raw.buttons,previous.buttons,now);
    const auto& entry=program->definition.rail_entry;
    const bool entry_press=entry && (raw.buttons&~previous.buttons&(1u<<entry->control));
    const bool walking=walk.dismounting() || walk.output();
    if(program->definition.walk_controls) {
        const bool pending=walk.dismounting();
        walk.observe(observed,raw.buttons,previous.buttons,now);
        if(!pending && walk.settle_until && balance && actor::permits_gesture(session,rider)) {
            balance_until=0;
            balance->putdown(observed.action,now);
        }
    }
    if(auto* gap=journal.pending_throw()) {
        const auto retry=turn_throw(observed,now);
        if(raw.buttons || digital.triggers || !balance || !balance->support_turn_active() ||
           support_turn_sequence!=gap->parent || !actor::permits_gesture(session,rider) ||
           (observed.action.valid ? observed.action.state!=101 : !retry.parent))*gap={};
        // Physics records the last poll before publication. Only an identical
        // contact race on the same step may replace that invalid poll. The
        // independent held proof still expires 100 ms from the original edge.
        else if(retry.parent==gap->parent && retry.step==gap->step) {
            if(retry.contacts!=gap->contacts)*gap={};
            else if(digital.direction && digital.direction==direction)gap->poll_at=now;
        }
    }
    const auto projection=program->definition.axis_projection?program->definition.axis_projection->sample(raw):std::int16_t{0};
    const auto emit=[&](input::ControlToken token) noexcept {
        const auto qualified=token.source==input::ControlSource::direction?projection:std::int16_t{0};
        const auto episode=balance && balance->supported(observed.action,now)?
            balance->receipt(now).episode:0;
        const auto pop=retired_native_pop(observed.action,owner_now,now);
        const auto control=channel(token);
        const bool retry_rt=control==17 && token.edge==input::ControlEdge::press && !episode &&
            program->definition.observe_motion && (program->definition.capture_triggers&2u) &&
            rt_publication_race(observed);
        const auto landing=control==17 && token.edge==input::ControlEdge::press && !episode &&
            program->definition.observe_motion && (program->definition.capture_triggers&2u) &&
            !raw.buttons && digital.triggers==2 ? rt_landing_race(observed,now) : 0;
        const bool settling=!landing && !retry_rt && control>=16 && control<18 &&
            token.edge==input::ControlEdge::press && !episode && program->definition.observe_motion &&
            (program->definition.capture_triggers&(1u<<(control-16)));
        const auto touched=settling?touchdown_origin(observed,now):skater_control::Frame{};
        const bool leaving=!landing && !retry_rt && !touched.valid && control==17 &&
            token.edge==input::ControlEdge::press && !episode && program->definition.observe_motion &&
            (program->definition.capture_triggers&2u);
        const auto left=leaving?takeoff_origin(observed,owner_now,now):skater_control::Frame{};
        const auto original_action=retry_rt?reread_rt(controller,now,observed):touched.valid?touched:left.valid?left:observed.action;
        const auto prefix=token.source==input::ControlSource::direction && token.edge==input::ControlEdge::press &&
            !raw.buttons && !digital.triggers && !direction ? turn_throw(observed,now) : TurnThrow{};
        journal.record({token,0,0,0,original_action,{qualified,qualified?now:0},digital.direction,episode,raw.buttons,pop,landing,prefix,
            landing?(observed.live.words[1]&0xc000u):0u},now);
        const auto sequence=journal.tail_cursor().after;
        if(control==13 && token.edge==input::ControlEdge::press && !episode && grab_mode_edge(observed))
            grab_mode_sequence=sequence;
        // Preserve raw edges for read-only observers, but never offer a foot
        // press to grounded rules (including Y rail alignment) or later claims.
        // RT has no grounded rule. It stays free for the flight that begins when
        // this rider catches the board, and only a guided start accepts it there.
        const bool foot_rt=control==17 && program->definition.observe_motion;
        if(program->definition.walk_controls && ((observed.binding.state==offboard && !foot_rt) ||
           (walk.held==WalkInput::shoulders && (control==8 || control==9)))) {
            const std::array footprint{sequence};
            (void)journal.consume(footprint,2);
        }
#if defined(DINGOSDK_DEV_TOOLS)
        if(token.edge==input::ControlEdge::press)report_rejected_edge(control,sequence,now,observed,
            original_action.valid?"ARCADE RT EDGE correlated":!retry_rt?"ARCADE RT EDGE skipped":"ARCADE RT EDGE refused",
            token.source==input::ControlSource::direction && balance && balance->support_turn_active());
#endif
        if(control<18)control_versions[control]=sequence;
        if(pending_decision.active && !progress.gesture.release_sequence) {
            if(control<18 && (pending_decision.controls&(1u<<control)))pending_decision.dependency=sequence;
            if(token.source==gesture_control.source && token.code==gesture_control.code &&
               token.edge==input::ControlEdge::release) {
                const std::array footprint{sequence};
                if(!journal.consume(footprint,2)){cancel_gesture();return;}
                progress.gesture.release_sequence=sequence;progress.gesture.released_at=now;
                if(gesture_playback.busy())progress.gesture.phase=GestureDelivery::Phase::releasing;
                else if(progress.gesture.phase==GestureDelivery::Phase::unsupported && decision_current(now))
                    pending_decision.active=false;
            }
        }
    };
    const bool unread=wait_for_origin(observed,direction,digital.direction,raw.buttons,digital.triggers,now);
    if(!unread) {
        unread_throw={};
        (void)program->edges.direction(direction,digital.direction,emit);
        journal.qualify(digital.direction,projection,now);
    }
    const auto prior_buttons=previous.buttons;
    const bool from_neutral=!prior_buttons;
    auto read=raw;
    read.buttons&=static_cast<std::uint16_t>(~wait_for_press(observed,prior_buttons,raw.buttons,now));
    program->edges.buttons(previous,read,emit);
    // Sample the original mask after both emitters and before matching.
    // Start/Back need not emit an edge, and a trigger can be down before
    // the first directional throw. Never translate either into a command.
    if(const auto& policy=program->definition.balance) {
        const bool conflicted=!digital.available ||
            (raw.buttons&policy->entry_cancel_buttons) || (digital.triggers&policy->entry_cancel_triggers);
        // Around takeoff the live state runs one step ahead of its publication.
        const bool takeoff=followed_pop() && launch_frame.valid && launch_frame.state!=201;
        if(conflicted || (!observed.action.valid && !takeoff))journal.pop_balance_barrier=journal.tail_cursor().after;
        if(conflicted || !observed.action.valid)journal.rail_balance_barrier=journal.tail_cursor().after;
    }
    retired_rail_controls&=raw.buttons&previous.buttons;
    previous=read;physical_at=now;
    if(!unread)direction=digital.direction;
    if(grab_input.active) {
        for(const auto& event:journal.events()) {
            if(event.sequence<=grab_input.sequence || event.token.source!=grab_input.control.source ||
               event.token.code!=grab_input.control.code || event.token.edge!=input::ControlEdge::release)continue;
            if(!grab_input.released) {
                const std::array footprint{event.sequence};
                if(!journal.consume(footprint,2)){cancel_grab();break;}
                grab_input.release_verified=same_grab_contact(grab_input.origin,event.origin);
                grab_input.released=true;grab_input.released_at=event.at;
            }
        }
        if(grab_input.active) {
            if(flight_button_conflict(grab_input.cancel_controls,grab_input.control,grab_input.sequence,grab_input.pressed_at,
                   observed.action.valid?observed.action:grab_input.origin))cancel_grab();
            else if(observed.action.valid && (!same_grab_flight(grab_input.origin,observed.action) ||
                    (grab_input.reentry && !same_grab_contact(grab_input.origin,observed.action)))) {
                PendingLanding saved{};
                if(grab_input.released && grab_input.release_verified &&
                   grab_input.released_at<=observed.action.sampled_at &&
                   observed.action==observed.binding && observed.action.sampled_at<=now &&
                   now-observed.action.sampled_at<=1 && !physical->buttons && !physical->left_trigger && !physical->right_trigger &&
                   !physical->left_x && !physical->right_x &&
                   (physical->left_y==0 || physical->left_y==-1) &&
                   (physical->right_y==0 || physical->right_y==-1) && digital.available &&
                   !digital.direction && !digital.triggers) {
                    const auto proof=landing_evidence(observed.action);
                    if(proof.sequence)saved={physics_history.events().back().frame,observed.action,proof,grab_service};
                }
                cancel_grab();
                pending_landing=saved;
            }
            else grabs::refresh(grab_service,rider,grab_input.origin.airborne_episode,!grab_input.released,true,
                raw.buttons==0x2000u && digital.available && !digital.direction && !digital.triggers ?
                repeat_step(observed,now):grabs::RefreshStep{});
        }
    }
    if(pending_decision.active && !pending_decision.acknowledged &&
       now-pending_decision.asked_at>150)cancel_gesture();
    if(gesture_playback.busy() || pending_decision.active || rail_release.pressed_at) {
        // A valid transport owner may outlive a phase-publication gap. Keep
        // its already admitted hold, but neither select nor release a new
        // native action until correlation returns. Physics can still revoke it.
        if(observed.action.valid)follow_stance(observed.action);
        if(!actor::permits_gesture(session,rider) ||
           (observed.action.valid && (!held_stance(observed.action) ||
               (air_gesture && !same_grab_flight(gesture_origin,observed.action)))) ||
           (air_gesture && grab_conflict(air_gesture_conflicts)))
            cancel_gesture();
        else if(!progress.gesture.release_sequence) {
            for(const auto& event:journal.events()) {
                if(event.sequence<=progress.gesture.press_sequence || event.token.source!=gesture_control.source ||
                   event.token.code!=gesture_control.code || event.token.edge!=input::ControlEdge::release)continue;
                const std::array footprint{event.sequence};
                if(!journal.consume(footprint,2)) {cancel_gesture();break;}
                progress.gesture.release_sequence=event.sequence;progress.gesture.released_at=event.at;
                progress.gesture.phase=GestureDelivery::Phase::releasing;break;
            }
        }
    }
    if(rail_release.pressed_at && progress.gesture.release_sequence) {
        rail_release.release(progress.gesture.released_at,true);
        if(rail_release.confirmed(now)) {
            launch_frame=rail_release.native;launch_live=launch_release_sent=launch_jump_observed=true;
            progress.gesture.native_id=rail_release.native.flip.id;
            progress.gesture.phase=GestureDelivery::Phase::delivered;
            rail_release.reset();
        }
    }
    // The sole observer can publish a frame just before its listener acquires
    // this mutex. Consume that original frame here without advancing its time;
    // the later identical listener delivery is harmless. Skipped frames still
    // revoke the rail actuator through the same continuity check.
    if(observed.action.valid)rail.observe(observed.action);
    // Original physics can continue or revoke an already selected rail method
    // while live action correlation is absent; it cannot admit another input.
    else if(rail_input.active)rail.observe(observed.binding);
    const auto preceding_rail_input=rail_input;
    const bool preceding_rail_active=rail.active();
    capture_rail();
    capture_repeat(observed.action,now,gesture_tick);
    presses.observe(journal.events(),[](const Event& event,std::uint32_t owner){
        return PressRecord{event,{},owner};
    },[](std::span<const std::uint64_t> footprint){return journal.consume(footprint,1);});
    rail_x_window.poll(observed,prior_buttons);
    rail_button.poll(observed,from_neutral,!rail_x_window.rejected);
    const bool reserved_input=refresh_balance_input(observed.action,now);
    // Use the original physical journal, including direction, before
    // mask(). An ordinary Manual owns pressure but need not own Y.
    entry_intent.capture(observed,now,entry_press,walking || reserved_input);
    const Poll poll{observed,owner_now,raw,digital,now,supported,preceding_rail_input,preceding_rail_active};
    remember_presses(poll);
    if(reserved_input)return;
    refresh_turn_reservation(observed,now);
    observe_air_sticks(observed,now);
    observe_rail_launch(observed,now);
    make_up_launch(observed,now);
    reach_rail(observed,now);
    auto match=program->rules.recognize(journal.events(),now,[&](std::uint64_t sequence)->std::optional<std::uint32_t>{
        for(const auto& event:journal.events())if(event.sequence==sequence) {
            if(!event.origin.valid)return std::nullopt;
            // Original phase/direction tags only. Neither is named-trick or physical
            // balance/landing acceptance; action admission below is independent.
            return (event.origin.rail_family?4u:event.origin.airborne?1u:2u) |
                (event.balance_episode?8u:0u) | second_press_tag(event,event.origin) | (1u<<(8+event.direction)) |
                ((static_cast<std::uint32_t>(event.buttons)>>4)<<18);
        }
        return std::nullopt;
    },[](const Event& event){return event.projection;});
    bool mode_grab{};
    if(!match && prior_grab_mode && confirmed_grab_mode(prior_grab_mode,observed)) {
        // No general journal repair or reclassification. The live edge,
        // original transport and confirmed poll all independently prove AIR.
        const auto& edge=journal.events().back();
        match=program->rules.recognize(std::span(&edge,1),now,[&](std::uint64_t)->std::optional<std::uint32_t>{
            return 1u | (1u<<(8+edge.direction)) | ((static_cast<std::uint32_t>(edge.buttons)>>4)<<18);
        });
        if(!match || program->definition.rules[match.rule].action!=Action::grab ||
           program->definition.rules[match.rule].after_release || match.footprint.count!=1)return;
        mode_grab=true;
    }
    check_turn_wait(observed.action,now);
    if(turn_wait.parent && match &&
       program->definition.rules[match.rule].pattern.priority<=turn_wait.priority)
        note_turn("superseded",now);
    if(turn_wait.parent && observed.action.valid && declined_turn[turn_wait.control]==turn_wait.parent)
        deliver_turn_wait(observed.action,now,true);
    bool rail_retry{};
    if(pending_rail_launch.match && observed.action.valid &&
       observed.action.physics_step>pending_rail_launch.origin.physics_step) {
        const auto& pending_rule=program->definition.rules[pending_rail_launch.match.rule];
        if(!match || pending_rule.pattern.priority<program->definition.rules[match.rule].pattern.priority) {
            match=pending_rail_launch.match;rail_retry=true;
        } else pending_rail_launch={};
    }
    bool balance_retry{};
    if(pending_balance.match) {
        bool retained=true;
        for(std::size_t i=0;i<pending_balance.match.footprint.count;++i) {
            bool found{};
            for(const auto& event:journal.events())if(event.sequence==pending_balance.match.footprint.events[i] && event.owners==2)found=true;
            retained=retained && found;
        }
        const auto& pending_rule=program->definition.rules[pending_balance.match.rule];
        if(!retained || !program->definition.balance || now<pending_balance.at ||
           now-pending_balance.at>program->definition.balance->air_request_ms ||
           !same_grab_flight(pending_balance.origin,observed.action))pending_balance={};
        else if(!match || pending_rule.pattern.priority<program->definition.rules[match.rule].pattern.priority) {
            match=pending_balance.match;balance_retry=true;
        } else pending_balance={}; // A fresh higher/equal-priority command supersedes this intent.
    }
    bool grab_retry{};
    if(!match && held_grab && grab_input.active && grab_input.released && grab_input.release_verified &&
       !journal.events().empty()) {
        const auto& second=journal.events().back();
        const auto& frame_now=observed.action;
        const auto& button=presses.get(13);
        const auto& pattern=program->definition.rules[held_grab.rule].pattern;
        if(second.owners!=2 || second.sequence!=held_grab.footprint.events[0] ||
           button.press.sequence!=second.sequence || button.owner || button.released ||
           now<second.at || now-second.at>=input::PadOutputs::lifetime_ms ||
           (pattern.inclusive_boundary?now-second.at>pattern.window_ms:now-second.at>=pattern.window_ms) ||
           !continuing_second_grab(second.origin,frame_now) ||
           !digital.available || raw.buttons!=0x2000 || digital.direction || digital.triggers ||
           gesture_playback.busy() || pending_decision.active || repeat_input.live || rail.active() ||
           pending_balance.match || pending_rail_launch.match || (balance && balance->busy()))return;
        if(!grab_input.evaluated_action) {
            const bool entering=grabs::initializing(grab_service,grab_input.sequence);
            const auto prior=grabs::delivery(grab_service);
            if(entering || (evaluated_origin(prior,now) &&
               prior.profile==grabs::find("basic_bs_grab")->actor_index+1))grab_input.pending=held_grab;
            return;
        }
        match=held_grab;
        grab_retry=true;
    }
    // Every press keeps its place until the wall lets go.
    if(contact_hold.holding())return;
    if(match)act(poll,{match,rail_retry,balance_retry,grab_retry,mode_grab,nullptr});
    retry_presses(poll);
}
namespace {
// A move that could not start leaves its press to the jump on that button.
void jump_instead(const Poll& poll,const Event& press,bool waiting) noexcept {
    auto one=press;one.owners=0;
    const std::array events{one};
    const auto& current=poll.observed.action;
    const auto match=program->rules.recognize(events,press.at,[&](std::uint64_t)->std::optional<std::uint32_t> {
        return press_tags(press,current) | (press.balance_episode?8u:0u);
    });
    if(match && held_action(program->definition.rules[match.rule].action))
        act(poll,{match,false,false,false,false,waiting?&press:nullptr});
}
// The jump has the first flip but the game has not started on it, and could still take another.
bool flip_replaceable(const Event& press) noexcept {
    return double_tap.second==press.sequence && double_tap.sequence==accepted_press && ticket &&
        actor::delivery(rider,ticket).phase==skater_control::ActionDelivery::Phase::requested && actor::launching(rider);
}
// The jump's launch gives one flip. Its actor goes on showing the jump for 0.25 s
// while the board turns, and no trick after that, so only the ticket tells. Asked
// again, the launch never answers, and the flick sent in its place turned the board
// a second time, too late to land (AC475, 3 of 6).
bool launch_gave_flip(const skater_control::Frame& current) noexcept {
    if(!asked_flip.serial || asked_flip.serial!=ticket || asked_flip.episode!=current.airborne_episode ||
       asked_flip.owner_generation!=current.owner_generation)return false;
    const auto receipt=actor::delivery(rider,ticket);
    using Phase=skater_control::ActionDelivery::Phase;
    return receipt.ticket==ticket && (receipt.phase==Phase::committed || receipt.phase==Phase::initialized);
}
// A jump button pressed in a gap can still be the end of a move.
input::SequenceProgram::Match<100> waiting_move(const Event& press,const skater_control::Frame& current) noexcept {
    const auto match=program->rules.recognize(journal.events(),press.at,[&](std::uint64_t sequence)->std::optional<std::uint32_t> {
        if(sequence!=press.sequence)return std::nullopt;
        return press_tags(press,current);
    },[](const Event& edge){return edge.projection;});
    return match && program->definition.rules[match.rule].action==Action::move && match.footprint.count>1?match:
        input::SequenceProgram::Match<100>{};
}
void act(const Poll& poll,const Attempt& attempt) noexcept {
    const auto& [observed,owner_now,raw,digital,now,supported,preceding_rail_input,preceding_rail_active]=poll;
    const auto& [match,rail_retry,balance_retry,grab_retry,mode_grab,waiting]=attempt;
    if(!balance_retry && !grab_retry && !waiting)++progress.matches;
    const auto terminal=match.footprint.events[match.footprint.count-1];
    const Event* original=waiting;
    if(!original)for(const auto& event:journal.events())if(event.sequence==terminal)original=&event;
    if(!original)return;
    progress.last_sequence=terminal;progress.last_input_at=original->at;
    const auto& origin=original->origin;
    const auto& current=observed.action;
    const auto& rule=program->definition.rules[match.rule];
    const auto action=rule.action;
    // A move that is starting has the pad. Later presses keep their own time.
    if(move_input.active())return;
    if(action==Action::move) {
        const auto* move=moves::find(rule.move);
        if(move && refused_move.move==move->id && original->at<=refused_move.at) {
            (void)journal.consume(std::span(match.footprint.events).first(match.footprint.count),2);
            return;
        }
        if(!move || start_move(*move,original->token,terminal,current,now,rule.wait_ms)) {
            if(match.footprint.count>1)jump_instead(poll,*original,waiting!=nullptr);
            return;
        }
        if(move_input.plant.active())move_input.press=*original;
        (void)journal.consume(std::span(match.footprint.events).first(match.footprint.count),2);
        return;
    }
    if((action==Action::grab || flip_identity(action)) && pressed_under_jump(*original)) {
        (void)journal.consume(std::span(match.footprint.events).first(match.footprint.count),2);
        return;
    }
    // The press stays in its slot, and is judged again once its direction has come.
    if(!waiting && !grab_retry && waits_for_direction(waiting_kind(action),*original,current,now)) {
        (void)journal.consume(std::span(match.footprint.events).first(match.footprint.count),2);
        return;
    }
    bool doubled{};
    if(rule.upgrade && double_tap.second==terminal && double_tap.action==action) {
        doubled=true;
        // A first press that is still waiting for the jump gives way.
        const std::array first{double_tap.sequence};
        if(double_tap.sequence!=accepted_press)(void)journal.consume(first,2);
    }
    // A direction begun on a live truck belongs to that episode. It must
    // not be recycled as standalone entry or deferred behind another turn.
    if(balance_action(action) && match.footprint.count==2 && rule.pattern.opposed_axis) {
        for(const auto& edge:journal.events()) {
            if(edge.sequence!=match.footprint.events[0] || !edge.balance_episode)continue;
            if(edge.balance_episode!=original->balance_episode || !balance ||
               !balance->supported(current,now) || edge.balance_episode!=balance->receipt(now).episode) {
                (void)journal.consume(std::span(match.footprint.events).first(2),2);
                return;
            }
        }
    }
    if(balance_action(action) && !balance_retry && balance && !balance->busy() &&
       !balance->support_turn_active() && !balance->established() && match.footprint.count==2) {
        unsigned channel_id=reserved_turn.sequence?reserved_turn.control:18;
        if(channel_id==18)for(unsigned id:{16u,17u}) {
            const auto& candidate=presses.get(id);
            // A completed unreserved tap entirely before the first throw
            // cannot defer an independent gesture in a program without
            // an explicit direct-turn resolver.
            if(candidate.released && candidate.release.sequence<match.footprint.events[0] &&
               program->definition.support_turn && program->definition.support_turn->direct_control==18)continue;
            if(direct_candidate(id,candidate) && now>=candidate.press.at &&
               (program->definition.support_turn->direct_control!=id || now-candidate.press.at<150) &&
               now-candidate.press.at<=program->definition.balance->air_request_ms &&
               follows_turn_origin(candidate.press.origin,origin) &&
               (channel_id==18 || candidate.press.sequence>presses.get(channel_id).press.sequence))channel_id=id;
        }
        if(channel_id<18) {
            const auto& parent=presses.get(channel_id).press;
            const auto first=match.footprint.events[0];
            const Event* begin{};
            for(const auto& event:journal.events())if(event.sequence==first)begin=&event;
            if(!journal.consume(std::span(match.footprint.events).first(2),2))return;
            const TurnWait incoming{channel_id,parent.sequence,first,terminal,original->at,
                action==Action::balance_rear?-1:1,rule.pattern.priority,reserved_turn.sequence!=0,origin};
            if(turn_wait.parent)return record_turn(incoming,"lower_priority",now);
            turn_wait=incoming;
            const auto follows=[&](const skater_control::Frame& from,const skater_control::Frame& to) {
                return follows_turn_origin(from,to) || (turn_wait.reserved && waits_through_landing(from,to));
            };
            if(!begin || first<=parent.sequence || begin->at<parent.at ||
               !follows(reserved_turn.landing_step?current:parent.origin,begin->origin) ||
               !follows(begin->origin,origin))
                return note_turn("invalid_order_or_phase",now);
            note_turn(turn_wait.reserved?"reserved":"awaiting_policy",now,false);
            check_turn_wait(current,now);
            return;
        }
    }
    const bool follows_release=rule.after_release && (launch_live || pending_decision.active) && progress.gesture.release_sequence &&
        original->sequence>progress.gesture.press_sequence && original->at>=progress.gesture.released_at &&
        original->at-progress.gesture.released_at<=rule.pattern.window_ms &&
        !origin.airborne && (gesture_origin.rail_family?
            ((origin.rail_family && skater_control::rail_pop_physics_state(origin.state)) || origin.state==701):
            (!origin.rail_family && (origin.state==100 || origin.state==103))) &&
        origin.owner==gesture_origin.owner && origin.owner_generation==gesture_origin.owner_generation &&
        held_stance(origin,true) &&
        origin.airborne_episode==gesture_origin.airborne_episode && origin.air_departure==gesture_origin.air_departure;
    // A controller poll may see an original physics publication before this
    // service's listener advances the owned launch. A temporary correlation
    // gap likewise grants no execution. Keep the original unconsumed footprint
    // until that callback validates continuity; never renew its input expiry.
    if(follows_release && (!current.valid ||
       (launch_release_sent && current.physics_step>launch_frame.physics_step)))return;
    const bool release_air=follows_release && launch_release_sent && launch_jump_observed &&
        current.valid && current.airborne && current.owner==gesture_origin.owner &&
        current.owner_generation==gesture_origin.owner_generation && current.physics_step==launch_frame.physics_step &&
        current.action_generation==launch_frame.action_generation &&
        current.mode_generation==launch_frame.mode_generation && current.selection_object==launch_frame.selection_object &&
        current.flip_known && (current.flip_id==progress.gesture.native_id || current.flip_id==-1) &&
        current.airborne_episode==gesture_origin.airborne_episode+1 &&
        current.air_departure==gesture_origin.air_departure;
    if(follows_release && current.valid && !current.airborne &&
       (gesture_origin.rail_family?(current.rail_family || current.state==701):
           (current.state==100 || current.state==103)))return;
    const auto rail_wait=balance_retry?pending_balance.rail_release_sequence:0;
    if(rail_wait || (balance_action(action) && !balance_retry && gesture_playback.busy() &&
       gesture_origin.rail_family && current.flip_id==-1 && rule.pattern.opposed_axis &&
       match.footprint.count==2)) {
        const Event* first{};
        for(const auto& event:journal.events())if(event.sequence==match.footprint.events[0])first=&event;
        const bool valid=first && balance && !balance_conflict() && !pending_decision.active &&
            !repeat_input.playback.busy() && !rail.active() && !grab_input.active &&
            actor::permits_gesture(session,rider) && rail_balance_tail(*first,*original,current,now);
        if(rail_wait && (!valid || rail_wait!=progress.gesture.release_sequence)) {
            pending_balance={};
            return;
        }
        if(valid && gesture_playback.busy()) {
            // Keep the original journal ownership and expiry. Wait for the
            // authored stick output to finish before requesting any balance.
            if(!rail_wait && journal.consume(std::span(match.footprint.events).first(2),2))
                pending_balance={match,origin,original->at,progress.gesture.release_sequence};
            return;
        }
    }
    // The same pair can come while the jump is still selected, or after a jump
    // from the ground. It asks for nothing until the landing, so keep it, with
    // its own time, until our own stick movement has returned to neutral.
    bool after_pop=balance_retry && pending_balance.after_pop;
    if(!program->definition.press_wait && !rail_wait && balance_action(action) && gesture_playback.busy() && rule.pattern.opposed_axis &&
       match.footprint.count==2 && balance && !balance_conflict() && !repeat_input.playback.busy() &&
       !rail.active() && !grab_input.active && actor::permits_gesture(session,rider)) {
        const Event* first{};
        for(const auto& event:journal.events())if(event.sequence==match.footprint.events[0])first=&event;
        if(first && pop_balance_tail(*first,*original,current,now)) {
            if(!gesture_playback.finish_neutral_tail()) {
                if(!balance_retry && journal.consume(std::span(match.footprint.events).first(2),2))
                    pending_balance={match,origin,original->at,0,true};
                return;
            }
            after_pop=true;progress.gesture.phase=GestureDelivery::Phase::delivered;pending_decision={};
        }
    }
    if(!held_action(action) && gesture_playback.busy() && (same_air_action(origin,current) || release_air ||
        (!gesture_origin.rail_family && flip_identity(action) && same_air_action(origin,current,true)) ||
        (gesture_origin.rail_family && launch_live && launch_release_sent && launch_jump_observed &&
            current.physics_step==launch_frame.physics_step && same_grab_flight(origin,current)) ||
        ((action==Action::grab || rail_action(action)) && same_grab_flight(origin,current)))) {
        // The game can retire the jump while its stick tail still plays. The launch
        // proof has followed that same jump into this step, so a press here still
        // follows our own pop. AC277 ollie3 lost its grab in that gap. A rail pop
        // keeps its tail, which has its own hand-off. A press that hand-off could
        // not take is still waiting, and may have it once the pop is retired.
        const bool retired=(!gesture_origin.rail_family || waiting) && current.flip_known && current.flip_id==-1 && launch_live && launch_jump_observed &&
            launch_frame.valid && current.physics_step==launch_frame.physics_step;
        const bool own_pop=launch_release_sent && progress.gesture.release_sequence &&
            (current.flip_id==progress.gesture.native_id || (release_air && current.flip_id==-1) || retired) &&
            current.owner==gesture_origin.owner && current.owner_generation==gesture_origin.owner_generation &&
            current.airborne_episode==gesture_origin.airborne_episode+1 &&
            current.air_departure==gesture_origin.air_departure;
        // Retain a valid original AIR press while our own final pop endpoint is
        // still being delivered. The same journal expiry and native identity
        // checks apply on the next poll; never retag a ground press as AIR.
        if(own_pop && !gesture_playback.handoff_delivered_pop(gesture_tick,now))return;
        if(own_pop){progress.gesture.phase=GestureDelivery::Phase::delivered;pending_decision={};}
    }
    if(rail_action(action) && ticket && !actor::permits_gesture(session,rider) &&
       (rule.after_release?release_air:same_grab_flight(origin,current))) {
        const auto parent=actor::delivery(rider,ticket);
        using Phase=skater_control::ActionDelivery::Phase;
        if(parent.ticket==ticket && (parent.phase==Phase::requested || parent.phase==Phase::intent || parent.phase==Phase::committed))
            return; // Original press expiry remains the rule's existing journal window.
    }
    if(balance_action(action) && balance && !balance_conflict() &&
       !pending_decision.active && !gesture_playback.busy() && same_grab_flight(origin,current)) {
        const auto delivery=actor::delivery(rider,ticket);
        using Phase=skater_control::ActionDelivery::Phase;
        const bool own_pending_flip=ticket && delivery.ticket==ticket &&
            (delivery.phase==Phase::requested || delivery.phase==Phase::intent || delivery.phase==Phase::committed);
        const bool own_released_grab=grab_input.active && grab_input.released &&
            same_grab_flight(grab_input.origin,current);
        // Retain the original bounded journal footprint while our own prior
        // actor catches/initializes. No gesture time is renewed, no landing is
        // retagged and no balance output competes with that native owner.
        // A flip in a guided flight is the game's own gesture, with no request
        // to wait for. The stick must stay free until the board is caught.
        const bool guided_flip=current.flip_known && current.flip_id!=-1 && guided_flight(current);
        if(repeat_input.playback.busy() || guided_flip ||
           (!actor::permits_gesture(session,rider) && (own_pending_flip || own_released_grab))) {
            if(!balance_retry && journal.consume(std::span(match.footprint.events).first(match.footprint.count),2))
                pending_balance={match,origin,original->at,0,after_pop};
            return;
        }
    }
    // Out of a Manual the jump is set up once its button is let go.
    if(held_action(action) && (jumps_after_balance()&(1u<<channel(original->token))))return;
    // Claim once even if native execution refuses. The same physical command
    // must not replay after landing or after a conflicting action ends.
    if(rail_retry)pending_rail_launch={};
    else if(balance_retry)pending_balance={};
    // A press that waited through a busy flight can be older than the journal.
    else if(!grab_retry && !(waiting && (journal.events().empty() || match.footprint.events[0]<journal.events()[0].sequence)) &&
            !journal.consume(std::span(match.footprint.events).first(match.footprint.count),2,
            waiting?~std::uint32_t{2}:~std::uint32_t{0}))return;
    // Rail switch buttons can also bind a flip or grab. Without a pop there
    // is no flight to follow. Keep the normal journal retirement, but do
    // not mistake it for a playable claim in read-only switch evidence.
    if(rule.after_release && (action==Action::grab || flip_identity(action)) && match.footprint.count==1 &&
       !rail_retry && !balance_retry && !follows_release && !launch_live && !pending_decision.active &&
       !rail_release.pressed_at && !gesture_playback.busy() && !repeat_input.playback.busy() &&
       !pending_rail_launch.match && !grab_input.active &&
       rail_button.sequence==terminal && original->at==now && origin==current &&
       (RailButtonObservation::on_rail(origin) || (original->buttons==0x4000u &&
        RailButtonObservation::unloaded_x(origin))))rail_button.retired_follow=true;
    if(repeat_input.playback.busy())return;
    if(rail.active() && !rail_action(action) && !held_action(action))return;
    const bool own_rail_flight=gesture_origin.rail_family && current.valid && current.airborne &&
        current.owner==gesture_origin.owner && current.owner_generation==gesture_origin.owner_generation &&
        current.airborne_episode==gesture_origin.airborne_episode+1 && current.air_departure==gesture_origin.air_departure;
    if(own_rail_flight && (action==Action::grab || flip_identity(action)) &&
       (!launch_live || !launch_release_sent || !launch_jump_observed ||
        current.physics_step!=launch_frame.physics_step))return;
    if(rail_action(action)) {
        const auto control=static_cast<unsigned>(original->token.code);
        const bool held_button=(captured.pad.buttons&(1u<<control))!=0;
        const bool same_rail=origin.valid && current.valid && origin.rail_family && current.rail_family &&
            !origin.airborne && !current.airborne && origin.owner==current.owner &&
            origin.owner_generation==current.owner_generation && origin.physics_step==current.physics_step &&
            origin.action_generation==current.action_generation && origin.contact_generation==current.contact_generation;
        if(!held_button || flight_button_conflict(rule.cancel_controls,original->token,terminal,original->at,current) ||
           gesture_playback.busy() || pending_decision.active ||
           (balance && balance->busy()) || !actor::permits_gesture(session,rider) ||
           (rule.after_release?!release_air:(!same_grab_flight(origin,current) && !same_rail)))return;
        const auto method=action==Action::rail_nose?skater_control::RailInputMethod::nose_pressure:
            action==Action::rail_tail?skater_control::RailInputMethod::tail_pressure:skater_control::RailInputMethod::align;
        if(rail.request(method,now,UINT64_MAX,true,true,false)!=skater_control::RailInputResult::started)return;
        cancel_repeat();cancel_grab();
        rail_input={original->token,terminal,rule.cancel_controls,true,original->at};++progress.requests;return;
    }
    if(action==Action::grab) {
        if(!grab_service || !grabs::available(grab_service) || gesture_playback.busy() || pending_decision.active ||
           flight_button_conflict(rule.cancel_controls,original->token,terminal,original->at,current) ||
           (rule.after_release?!release_air:(!mode_grab && (!same_grab_flight(origin,current) ||
               origin.action_generation!=current.action_generation || origin.contact_generation!=current.contact_generation ||
               origin.mode_generation!=current.mode_generation))))return;
        if(ticket) {
            const auto receipt=actor::delivery(rider,ticket);
            using Phase=skater_control::ActionDelivery::Phase;
            if(receipt.phase!=Phase::unavailable && receipt.phase!=Phase::initialized &&
               receipt.phase!=Phase::cancelled && receipt.phase!=Phase::expired)return;
        }
        bool released{};std::uint64_t released_at{};
        for(const auto& event:journal.events()) {
            if(event.sequence<=terminal || event.token.source!=original->token.source ||
               event.token.code!=original->token.code)continue;
            if(event.token.edge==input::ControlEdge::press)break;
            const std::array footprint{event.sequence};
            if(!journal.consume(footprint,2))return;
            released=true;released_at=event.at;break;
        }
        const auto episode=current.airborne_episode;
        grabs::Request request{{current.owner_generation,current.contact_generation,current.action_generation},
            {episode,current.air_departure},original->at,released_at,mode_grab || waiting?now:original->at,terminal,original->direction,1};
        const auto* profile=grabs::find(rule.grab);
        // A verified release can outlive native END. A repeated basic B on
        // the same action must let the previous chooser exit first. A fresh
        // action, different family or unproven release gets no special path.
        if(profile==grabs::find("basic_bs_grab") && !rule.after_release &&
           original->token.source==input::ControlSource::buttons && original->token.code==13 &&
           grab_input.active && grab_input.released && grab_input.release_verified &&
           grab_input.control.source==original->token.source && grab_input.control.code==13 &&
           grab_input.sequence && grab_input.sequence<terminal &&
           grab_input.pressed_at<grab_input.released_at && grab_input.released_at<original->at &&
           same_grab_contact(grab_input.origin,current)) {
            const bool awaiting=!grab_retry && !grab_input.evaluated_action && !released &&
                !mode_grab && !original->direction && !original->balance_episode &&
                original->at==now && original->origin==current && match.footprint.count==1 &&
                terminal-grab_input.sequence==2 && journal.tail_cursor().after==terminal &&
                digital.available && !digital.triggers && !digital.direction && raw.buttons==0x2000 &&
                !presses.get(13).owner && presses.get(13).press.sequence==terminal;
            // Query initialization before delivery. The first actor can advance
            // between these two reads, but neither result is a scoring receipt.
            const bool entering=awaiting && grabs::initializing(grab_service,grab_input.sequence);
            const auto prior=grabs::delivery(grab_service);
            if(awaiting && (entering || (evaluated_origin(prior,now) && prior.profile==profile->actor_index+1))) {
                grab_input.pending=match;
                return;
            }
            if(grab_input.evaluated_action && grab_input.evaluated_action==current.action_generation &&
               evaluated_origin(prior,grab_retry?current.sampled_at:original->at) && prior.profile==profile->actor_index+1 &&
               (!grab_retry || prior.evaluated_at==grab_input.evaluated_at)) {
                if(grab_retry) {
                    request.recognized_at=now;
                    request.published_prior_at=prior.evaluated_at;
                    request.released_publication_at=grab_input.published_at;
                }
                request.released_sequence=prior.sequence;
                request.released_action=prior.lineage.action;
            }
        }
        if(grab_retry && !request.released_sequence)return;
        request.keep_left_over=program->definition.keep_left_over_grab;
        request.full_exit=program->definition.full_grab_exit;
        if(!grabs::request(grab_service,rider,episode,request,profile,!released))return;
        actor::cancel(ticket);ticket=0;cancel_repeat();
        if(balance)balance->stop();
        // A complete tap can fit between two physics callbacks. Never
        // let the release borrow a pre-grab drive or a pending preparation.
        pitch_pending=false;
        redirect_pitch_ready=false;
        pending_landing={};
        grab_input={current,original->token,terminal,original->at,released_at,rule.cancel_controls,true,released,false,request.released_sequence!=0};
        accepted_press=terminal;
        ++progress.requests;return;
    }
    if(balance_turn(action)) {
        // A ground tag grants no balance authority. Both original press and
        // current observation must identify this same supported native episode.
        if(!balance || !original->balance_episode || original->balance_episode!=balance->receipt(now).episode ||
           !balance_until || now>=balance_until || balance_conflict() || gesture_playback.busy() || pending_decision.active ||
           !actor::permits_gesture(session,rider) || !origin.valid || !current.valid ||
           origin.airborne || current.airborne || origin.rail_family || current.rail_family ||
           origin.owner!=current.owner || origin.owner_generation!=current.owner_generation ||
           origin.physics_step!=current.physics_step || origin.contact_generation!=current.contact_generation ||
           origin.action_generation!=current.action_generation || origin.orientation!=current.orientation)return;
        const auto side=action==Action::balance_turn_backside?skater_control::RevertSide::backside:
            skater_control::RevertSide::frontside;
        if(balance->start_turn(current,side,terminal,original->at,now)) {
            push_until=0;push_delivered=false;++progress.requests;
        }
        return;
    }
    if(balance_action(action)) {
        if(!balance || balance_conflict() || gesture_playback.busy() || pending_decision.active ||
           !actor::permits_gesture(session,rider) || !current.valid || !origin.valid)return;
        const Event* first_throw=nullptr;
        for(std::size_t i=0;i<match.footprint.count;++i) {
            const Event* source{};
            for(const auto& event:journal.events())if(event.sequence==match.footprint.events[i])source=&event;
            if(i==0)first_throw=source;
            if(waiting)continue; // Both throws were matched to this rider as they were remembered.
            if(i==0 && match.footprint.count==2 && rule.pattern.opposed_axis && source &&
               ((after_pop && same_grab_flight(origin,current)) ||
                (!source->origin.valid && confirmed_throw(*source,*original,current))))continue;
            if(!source || !source->origin.valid || source->origin.owner!=current.owner ||
               source->origin.owner_generation!=current.owner_generation)return;
        }
        if(origin.airborne!=current.airborne || origin.airborne_episode!=current.airborne_episode ||
           origin.air_departure!=current.air_departure || origin.stance_and_push!=current.stance_and_push)return;
        const int target=action==Action::balance_rear?-1:1;
        const auto same_support=[&](const Event& edge) {
            const auto& f=edge.origin;
            return edge.balance_episode && edge.balance_episode==balance->receipt(now).episode &&
                !edge.buttons && f.valid && f.state==100 && f.mode==1 && !f.airborne && !f.rail_family &&
                f.contacts==current.contacts && f.contact_generation==current.contact_generation &&
                f.action_generation==current.action_generation && f.stance_and_push==current.stance_and_push;
        };
        const auto clean_pair=[&]() {
            if(!first_throw || first_throw->sequence>=terminal)return false;
            for(const auto& edge:journal.events()) {
                if(edge.sequence<=first_throw->sequence || edge.sequence>=terminal)continue;
                if(edge.token.source!=first_throw->token.source || edge.token.code!=first_throw->token.code ||
                   edge.token.edge!=input::ControlEdge::release)return false;
            }
            return true;
        };
        const bool change=balance_until && now<balance_until && rule.pattern.opposed_axis &&
            match.footprint.count==2 && clean_pair() &&
            !captured.controls.triggers && !captured.pad.buttons && same_support(*first_throw) &&
            same_support(*original) && origin.physics_step==current.physics_step &&
            balance->switch_after_pivot(current,target,first_throw->at,original->at,now);
        if(change || balance->request(current,target,original->at,terminal,now,match.footprint.events[0])) {
            accepted_press=terminal;
            // Flicked in a hop that interrupts a Revert. It comes after that turn.
            if(knocked_turn.request.sequence && !balance->support_turn_active() && first_throw)
                turn_flick={{*original,*first_throw,current.airborne_episode,current.owner_generation,0},true};
            cancel_repeat();push_until=0;push_delivered=false;balance_until=now+input::PadOutputs::lifetime_ms;
            balance_entry_direction=captured.controls.direction;++progress.requests;
        }
        return;
    }
    if(held_action(action)) {
        const bool from_rail=rail_retry || (rail_ready(origin) && rail_ready(current) &&
            origin.physics_step==current.physics_step && origin.selection_object==current.selection_object);
        const bool from_balance=balance && balance->busy() && balance->supported(now) &&
            origin.physics_step==current.physics_step && origin.contacts==current.contacts;
        const bool from_push=owned_push_recent(now) && supported && current.valid &&
            origin.physics_step==current.physics_step;
        if(gesture_playback.busy() || pending_decision.active || !actor::permits_gesture(session,rider) || !program->gestures ||
           ((!ground_setup(origin) || !ground_setup(current)) && !from_push && !from_balance && !from_rail) ||
           (!rail_retry && (origin.owner!=current.owner || origin.owner_generation!=current.owner_generation ||
            origin.contact_generation!=current.contact_generation || origin.action_generation!=current.action_generation ||
            origin.stance_and_push!=current.stance_and_push)) || (!from_rail && current.state!=100))return;
        balance_handoff=from_balance;
        if(balance){balance->stop();balance_until=0;}
        push_until=0;push_handoff=from_push;push_cleared=false;push_handoff_at=current.sampled_at;
        push_started=from_push && (current.stance_and_push&0x40u);
        push_delivered=false;
        gesture_control=original->token;gesture_origin=current;gesture_setup_delivered=false;
        progress.gesture={GestureDelivery::Phase::awaiting,terminal,0,original->at,0,0};
        accepted_press=terminal;
        remember_pushed_jump(*original);
        if(selected_launch(action)) {
            pending_decision={};pending_decision.active=true;pending_decision.asked_at=program->definition.press_wait?now:original->at;
            pending_decision.controls=program->definition.rules[match.rule].decision_controls&~(1u<<channel(original->token));
            pending_decision.dependency=terminal;
            for(unsigned control=0;control<18;++control)if(pending_decision.controls&(1u<<control))
                pending_decision.dependency=std::max(pending_decision.dependency,control_versions[control]);
        } else if(!start_recipe(action,current))cancel_gesture();
        if(from_rail && gesture_playback.busy()) {
            retired_rail_controls=0;
            const auto control=channel(preceding_rail_input.control);
            if(preceding_rail_active && preceding_rail_input.active && control<16 &&
               (captured.pad.buttons&(1u<<control)))
                retired_rail_controls=1u<<control;
            cancel_rail();
            rail_release.begin(skater_control::RailObservation::from_frame(current),original->at,rule.pattern.window_ms);
        }
        return;
    }
    const bool rail_air=gesture_origin.rail_family && launch_live && launch_release_sent && launch_jump_observed &&
        same_grab_flight(origin,current) && current.physics_step==launch_frame.physics_step &&
        origin.action_generation==current.action_generation && origin.mode_generation==current.mode_generation &&
        origin.selection_object==current.selection_object && skater_control::rail_pop_jump(current.flip_id);
    // A later AIR press can follow a still-running native jump after its
    // selection object retires. Require that exact actor both at the original
    // edge and now; never infer Ollie from -1 or reuse a later flight's actor.
    const auto retired_pop=!rule.after_release && original->retired_pop!=-1 &&
        same_air_action(origin,current,true)?retired_native_pop(current,owner_now,now):-1;
    const bool retired_air=retired_pop!=-1 && retired_pop==original->retired_pop;
    if(tricks_wait() && launch_gave_flip(current)) {
        // The second of two quick presses came too late to change the first. Any
        // other press waits until the board is done.
        if(doubled) {
            if(waiting_presses[WaitingPress::flip].press.sequence==terminal)waiting_presses[WaitingPress::flip]={};
            return;
        }
        if(current.flip_known && current.flip_id!=-1)return;
    }
    // An actor read can outlast gesture permission. Check the endpoint
    // without consuming playback, then recheck permission before arming.
    const bool rail_tail=retired_air && gesture_playback.busy() && flip_identity(action) &&
        retired_rail_tail(*original,current,retired_pop,now,rule.pattern.window_ms) &&
        gesture_playback.can_handoff_delivered_pop(gesture_tick,now);
    // A guided flight needs no jump: a spine transfer rides off its ramp, and a
    // late press on an acid drop outlasts the jump's actor (AC203: 1 of 4 flips).
    const bool guided_air=!rule.after_release && flip_identity(action) && origin.flip_known && origin.flip_id==-1 &&
        current.flip_known && current.flip_id==-1 && guided_flight(origin) && same_transfer(origin,current);
    // The same once a jump's launch is over, or has already given its flip.
    const bool free_air=tricks_wait() && !rule.after_release && origin.flip_known && origin.flip_id==-1 &&
        current.flip_known && current.flip_id==-1 && current.state==201 && same_transfer(origin,current);
    if((rule.after_release?!release_air:(!same_air_action(origin,current) && !rail_air && !retired_air && !guided_air && !free_air)) ||
       (gesture_playback.busy() && !rail_tail))return;
    // A ground-origin command retains its own pop identity after native
    // selection retirement. It never borrows a later flight or stance.
    const bool dropped_air=tricks_wait() && !rule.after_release && launch_dropped.valid && current.state==201 &&
        current.flip_known && current.flip_id<=0 && same_transfer(launch_dropped,current) && same_transfer(origin,current);
    const auto pop_id=release_air || (dropped_air && !retired_air)?progress.gesture.native_id:retired_air?retired_pop:current.flip_id;
    const auto* identity=flip_identity(doubled?*rule.upgrade:action);
    if(!identity)return;
    const auto id=pop_id==16?identity->nollie:identity->ordinary;
    // By the time a guided flight starts the jump has left its launch, where an
    // actor request would wait unanswered until touchdown (AC202 acidcombo1 and
    // 2). The game's own airborne gesture still flips the board there.
    // After its hold a launch is over for certain, also while a high jump still rises.
    const bool hold_over=launch_live && !gesture_origin.rail_family && same_transfer(launch_frame,current) &&
        program->definition.press_wait && program->definition.press_wait->launch_ms &&
        now>=progress.gesture.released_at+program->definition.press_wait->launch_ms;
    // The jump can't be recognised in a read that a step overtakes, which says nothing
    // about its launch. The press waits for the next read: the gesture in the air takes
    // twice as long, and fell in AC409 with the launch still open.
    constexpr std::uint64_t recognise_ms=100;
    const auto actor_now=free_air && !retired_air && !dropped_air && launch_live && !hold_over &&
        !gesture_origin.rail_family && same_transfer(launch_frame,current) && now-original->at<recognise_ms?
        actor::observed_trick(owner_now):std::optional<int>{0};
    if(!actor_now || *actor_now==1 || *actor_now==16)return;
    const bool launch_over=dropped_air || (free_air && (!retired_air || hold_over || !actor::launching(rider)));
    // A flip that would still be turning at the landing is left out: a plain Ollie.
    if((dropped_air || (launch_over && !rail_tail && !gesture_origin.rail_family && low_jump())) && !guided_air && !air_flick_lands())return;
    if((guided_air || launch_over) && !rail_tail) {
        (void)start_air_recipe(id,pop_id==16,*original,current,rule.cancel_controls);
        return;
    }
    if(!rule.after_release && motion_boundary==MotionBoundary::preparation &&
       air_receipt.state==AirMotionReceipt::State::submitted &&
       same_grab_flight(air_receipt.frame,origin) && same_grab_flight(origin,current)) {
        if(rail_tail)return; // This handoff requires a separate native request.
        // A completed physical contact operation does not restart the jump's
        // launch evaluator. Reuse the native authored AIR gesture, as the
        // existing contact continuation does, without another pop or actor.
        const Binding bound{session,physics_history.tail_cursor().epoch,rider_generation,
            program->definition.controller,key(rider)};
        const auto contact=prepared_contact_motion::receipt(bound,air_receipt.sequence);
        if(contact.state==prepared_contact_motion::Receipt::State::released &&
           contact.sequence==air_receipt.sequence && contact.contact && contact.started_at &&
           contact.finished_at>=contact.started_at && (contact.finished_at<=original->at || (waiting && contact_hold.ended_over(original->at))) &&
           same_grab_flight(contact.frame,origin))
            (void)start_air_recipe(id,pop_id==16,*original,current,rule.cancel_controls);
        // Pending, cancelled or unrelated physical receipts cannot fall back
        // to the exhausted launch route or replay this claimed input later.
        return;
    }
    if(ticket) {
        const auto state=actor::delivery(rider,ticket);
        using Phase=skater_control::ActionDelivery::Phase;
        if(state.phase!=Phase::unavailable && state.phase!=Phase::initialized &&
           state.phase!=Phase::cancelled && state.phase!=Phase::expired) {
            if(!doubled || !flip_replaceable(*original))return;
            actor::cancel(ticket);ticket=0;launch_flip={};
        }
    }
    const bool rail_followup=gesture_origin.rail_family && launch_live && launch_release_sent && launch_jump_observed &&
        current.physics_step==launch_frame.physics_step && current.owner==gesture_origin.owner &&
        current.owner_generation==gesture_origin.owner_generation &&
        current.airborne_episode==gesture_origin.airborne_episode+1 && current.air_departure==gesture_origin.air_departure;
    if(rail_tail && (!rail_followup || !actor::permits_gesture(session,rider)))return;
    if(!rail_followup && !gesture_origin.rail_family && !guided_flight(current) && !launch_flip_lands())return;
    ticket=actor::arm(session,rider,rail_followup);
    rail_exit={};air_flip={};
    if(ticket && actor::request(rider,ticket,id)) {
        if(rail_tail) {
            // Observe owns this playback until the request succeeds.
            gesture_playback.cancel();
            progress.gesture.phase=GestureDelivery::Phase::delivered;
        }
        if(rail_followup)rail_exit={current,ticket,id};
        else air_flip={current,ticket,id};
        accepted_press=terminal;
        asked_flip={ticket,current.airborne_episode,current.owner_generation};
        if(tricks_wait())launch_flip={*original,id,pop_id==16,rule.cancel_controls,now};
        ++progress.requests;cancel_repeat();
        if(rule.repeat_limit>1 && pop_id==1 && (id==2 || id==3)) {
            repeat_input.lineage=current;repeat_input.origin=origin;repeat_input.control=original->token;
            repeat_input.sequence=terminal;repeat_input.pressed_at=original->at;repeat_input.window=rule.repeat_ms;
            repeat_input.cancel_controls=rule.cancel_controls;repeat_input.limit=rule.repeat_limit;
            repeat_input.id=id;repeat_input.live=true;
            (void)held::observe(held_service,rider,now);
        }
    }
    else {actor::cancel(ticket);ticket=0;}
}
WaitingPress::Kind waiting_kind(Action action) noexcept {
    return held_action(action)?WaitingPress::jump:flip_identity(action)?WaitingPress::flip:
        action==Action::grab?WaitingPress::grab:balance_action(action)?WaitingPress::manual:WaitingPress::kinds;
}
// A jump of ours from the ground or a rail which has not left it yet.
bool jump_under_way() noexcept {
    return !air_gesture && (pending_decision.active || gesture_playback.busy() || launch_live || rail_release.pressed_at);
}
// In a Manual a flip or grab button is for the board on the ground, until the
// jump button goes up. From then on it is for the jump. AC352: the board left the
// ground 240 ms after that, and each of 15 double taps made before then was lost.
bool pressed_for_jump(const Event& event) noexcept {
    const auto& gesture=progress.gesture;
    const bool under_way=jump_under_way();
    const auto jump=under_way?gesture.press_sequence:waiting_presses[WaitingPress::jump].press.sequence;
    if(!jump || event.sequence<=jump)return false;
    if(under_way && gesture.release_sequence)return event.at>=gesture.released_at;
    // One slow read can bring both, before the jump itself has heard of the release.
    for(unsigned control=0;control<late_origins.size();++control)
        if(const auto& record=presses.get(control);record.press.sequence==jump)
            return record.released && event.at>=record.release.at;
    return false;
}
// Whether the player held the jump button as they pressed this flip or grab.
// Holding it sets up a jump, so by default the press is not a trick at all.
bool pressed_under_jump(const Event& event) noexcept {
    if(!tricks_wait() || program->definition.press_wait->during_hold)return false;
    for(const auto& rule:program->definition.rules) {
        const auto& token=rule.pattern.steps[0];
        if(waiting_kind(rule.action)==WaitingPress::jump && rule.pattern.count==1 &&
           token.source==input::ControlSource::buttons && token.code>=0 && token.code<16 &&
           token.code!=event.token.code && (event.buttons&(1u<<token.code)))return true;
    }
    return false;
}
std::uint32_t press_tags(const Event& press,const skater_control::Frame& current) noexcept {
    return (current.rail_family?4u:current.airborne?1u:2u) | (1u<<(8+press.direction)) |
        ((static_cast<std::uint32_t>(press.buttons)>>4)<<18);
}
// Two opposed throws make a Manual, whichever of them a read failed to match.
void remember_manual(const Event& event,const skater_control::Frame& f) noexcept {
    const auto throws=[&](std::uint32_t phase) {
        return program->rules.recognize(journal.events(),event.at,[&](std::uint64_t sequence)->std::optional<std::uint32_t> {
            if(sequence!=event.sequence)return std::nullopt;
            return phase | (1u<<(8+event.direction)) | ((static_cast<std::uint32_t>(event.buttons)>>4)<<18);
        },[](const Event& edge){return edge.projection;});
    };
    for(const auto phase:{1u,2u}) {
        const auto match=throws(phase);
        if(!match)continue;
        const auto& rule=program->definition.rules[match.rule];
        if(!balance_action(rule.action) || !rule.pattern.opposed_axis || match.footprint.count!=2)continue;
        const auto& policy=*program->definition.balance;
        bool clean=!(event.buttons&policy.entry_cancel_buttons) && !(captured.controls.triggers&policy.entry_cancel_triggers);
        for(const auto& edge:journal.events())
            if(edge.sequence>=match.footprint.events[0] && edge.sequence<=event.sequence &&
               (edge.buttons&policy.entry_cancel_buttons || edge.token.source==input::ControlSource::triggers))clean=false;
        // A Manual flicked with a button down belongs to that button.
        if(!clean) {waiting_presses[WaitingPress::manual]={};return;}
        for(const auto& edge:journal.events())if(edge.sequence==match.footprint.events[0] && !edge.balance_episode)
            waiting_presses[WaitingPress::manual]={event,edge,f.airborne_episode,f.owner_generation,LateOrigin::limit_ms};
        return;
    }
}
// Pairs two presses as they come in. Either can still be waiting for the jump then.
void remember_double_tap(const Event& event) noexcept {
    const std::array one{event};
    const auto match=program->rules.recognize(one,event.at,[&](std::uint64_t)->std::optional<std::uint32_t> {
        return 1u | (1u<<(8+event.direction)) | ((static_cast<std::uint32_t>(event.buttons)>>4)<<18);
    });
    const auto* rule=match?&program->definition.rules[match.rule]:nullptr;
    if(!rule || !rule->upgrade) {double_tap={};return;}
    const bool pair=double_tap.sequence && double_tap.control==event.token && double_tap.action==rule->action &&
        event.at-double_tap.at<=rule->upgrade_ms && (!double_tap.second || double_tap.second!=accepted_press);
    // A third press counts from the second, or it would undo the pair.
    if(pair) {double_tap.second=event.sequence;double_tap.at=event.at;}
    else double_tap={event.sequence,event.at,0,event.token,rule->action};
}
void remember_presses(const Poll& poll) noexcept {
    if(!program->definition.press_wait)return;
    const auto& policy=*program->definition.press_wait;
    const auto& f=poll.observed.binding;
    const auto& live=poll.observed.live;
    for(const auto& event:journal.events()) {
        if(event.sequence<=waiting_cursor)continue;
        waiting_cursor=event.sequence;
        if(const auto control=channel(event.token);event.token.edge==input::ControlEdge::press && control<late_origins.size())
            late_origins[control]=!event.origin.valid && !event.landing_step && f.valid && f.sampled_at<=event.at &&
                event.at-f.sampled_at<=LateOrigin::limit_ms?LateOrigin{event.sequence,f}:LateOrigin{};
        if(event.token.source==input::ControlSource::direction && event.token.edge==input::ControlEdge::press && program->definition.balance &&
           !event.owners && !event.balance_episode && f.valid && f.state!=offboard && !walk.dismounting() && !walk.output())
            remember_manual(event,f);
        // The button came first. Its direction still picks the trick.
        if(event.token.source==input::ControlSource::direction && event.token.edge==input::ControlEdge::press && policy.direction_ms)
            for(const auto kind:{WaitingPress::flip,WaitingPress::grab}) {
                auto& press=waiting_presses[kind].press;
                if(!press.sequence || press.direction || press.sequence==accepted_press || event.at<press.at || event.at-press.at>policy.direction_ms)continue;
                press.direction=event.direction;
                if(kind==WaitingPress::flip && double_tap.sequence==press.sequence)remember_double_tap(press);
            }
        if(event.token.source!=input::ControlSource::buttons || event.token.edge!=input::ControlEdge::press ||
           event.owners || walk.dismounting() || walk.output() || !f.valid || f.state==offboard)continue;
        auto kind=WaitingPress::kinds;
        for(const auto& rule:program->definition.rules)
            if(rule.pattern.count==1 && rule.pattern.steps[0]==event.token && waiting_kind(rule.action)!=WaitingPress::kinds)
                kind=waiting_kind(rule.action);
        if(kind==WaitingPress::kinds)continue;
        // A Manual only counts when it is the last thing done before landing.
        auto& manual=waiting_presses[WaitingPress::manual];
        if(kind!=WaitingPress::jump)manual={};
        turn_flick={};knocked_turn={};
        if(kind!=WaitingPress::jump && pressed_under_jump(event)) {waiting_presses[kind]={};continue;}
        const bool leaving=!f.airborne && (jump_under_way() ||
            (live.valid && !event.origin.valid && (live.state==200 || live.state==201)));
        const bool early=leaving && jump_under_way() && !progress.gesture.release_sequence;
        const bool out_of_manual=event.balance_episode && !f.airborne && pressed_for_jump(event);
        // A flip or grab needs a flight. On the ground those buttons mean something else.
        if(kind!=WaitingPress::jump && !out_of_manual && ((!f.airborne && !leaving) || event.balance_episode)) {waiting_presses[kind]={};continue;}
        if(kind!=WaitingPress::jump && (!policy.air_ms || (early && !policy.before_takeoff_ms))) {waiting_presses[kind]={};continue;}
        auto& slot=waiting_presses[kind];
        slot={event,{},f.airborne_episode+(f.airborne?0u:1u),f.owner_generation,early?policy.before_takeoff_ms:policy.air_ms};
        if(kind==WaitingPress::flip)remember_double_tap(event);
    }
}
void complete_origins(const skater_control::Frame& current,std::uint64_t now) noexcept {
    for(unsigned control=0;control<late_origins.size();++control) {
        auto& late=late_origins[control];
        const auto& press=presses.get(control).press;
        if(!late.sequence)continue;
        if(press.sequence!=late.sequence || now<press.at || now-press.at>LateOrigin::limit_ms) {late={};continue;}
        const auto& from=late.frame;
        if(!current.valid)continue;
        if(from.owner==current.owner && from.owner_generation==current.owner_generation &&
           current.physics_step>=from.physics_step && current.airborne_episode>=from.airborne_episode &&
           current.airborne_episode-from.airborne_episode<=1)
            (void)presses.complete(control,late.sequence,[&](PressRecord& record){record.press.origin=from;});
        late={};
    }
}
bool still_waiting(WaitingPress::Kind kind,const WaitingPress& slot,const skater_control::Frame& current,
        std::uint64_t now) noexcept {
    const auto& policy=*program->definition.press_wait;
    const auto& press=slot.press;
    if(!press.sequence || slot.owner_generation!=current.owner_generation || now<press.at ||
       (current.state>=300 && current.state<400) || current.state==offboard)return false;
    if(kind==WaitingPress::manual) {
        // A turn or a trick has its own say over a throw made around it.
        if(!balance || balance->established() || balance->support_turn_active() || reserved_turn.sequence ||
           turn_wait.parent || current.rail_family || current.airborne_episode<slot.flight ||
           balance->busy())return false;
        if( balance_conflict() || pending_balance.match)return false;
        const auto limit=current.airborne?program->definition.balance->in_flight():slot.ground_ms;
        return current.airborne_episode-slot.flight<=1 && now-press.at<=limit &&
            (current.airborne_episode==slot.flight || now-press.at<=slot.ground_ms || followed_pop());
    }
    const auto& record=presses.get(channel(press.token));
    if(record.press.sequence!=press.sequence || record.owner==1 || record.owner==3)return false;
    if(kind==WaitingPress::jump) {
        // A newer Manual, or a turn on the ground, is what this landing is for.
        const auto later=[&](std::uint64_t sequence){return sequence>press.sequence;};
        if(later(support_turn_sequence) || later(reserved_turn.sequence) || later(turn_wait.parent) ||
           (balance && balance->busy() && later(balance->receipt(now).input_sequence)))return false;
        if(policy.keep_balance && balance && balance->busy() && !record.released)waiting_presses[kind].balanced=true;
        const auto since=slot.balanced && record.released?std::max(press.at,record.release.at):press.at;
        return policy.jump_ms && (!record.released || now<since || now-since<=policy.jump_ms);
    }
    if(current.rail_family || current.airborne_episode>slot.flight)return false;
    if(!current.airborne) {
        // A trick pressed behind a jump is for that jump. Its time on the ground
        // counts from the pop, which can wait for the game's crouch.
        const bool follows=launch_live && !air_gesture && progress.gesture.release_sequence &&
            press.sequence>progress.gesture.press_sequence;
        const auto since=!follows?press.at:launch_release_sent?std::max(press.at,crouch_taken.flicked_at):now;
        return current.airborne_episode<slot.flight && now-since<=slot.ground_ms;
    }
    const auto since=std::max(contact_hold.ended_over(press.at),
        current.airborne_started_known?std::max(press.at,current.airborne_started_at):press.at);
    return current.airborne_episode==slot.flight && now-std::min(since,now)<=policy.air_ms;
}
void remember_pushed_jump(const Event& press) noexcept {
    if(!jumps_wait())return;
    if(pushed_jump.press.sequence!=press.sequence)pushed_jump={press};
}
void jump_again(const Poll& poll,Event press,std::uint64_t release,std::uint64_t released_at) noexcept;
// A plant the game never took: its press jumps, as it would have at once.
void answer_refused_plant(const Poll& poll) noexcept {
    auto& press=refused_move.press;
    if(!press.sequence || move_input.active())return;
    const auto& current=poll.observed.action;
    const auto& record=presses.get(channel(press.token));
    if(poll.now-refused_move.at>RefusedMove::jump_ms || record.press.sequence<press.sequence ||
       (current.valid && !ground_setup(current))) {press={};return;}
    if(!current.valid)return;
    // One pressed again meanwhile is the same jump, asked for later.
    press={};
    jump_again(poll,record.press,record.released?record.release.sequence:0,record.release.at);
}
void answer_pushed_jump(const Poll& poll) noexcept {
    const auto& current=poll.observed.action;
    const auto now=poll.now;
    auto& jump=pushed_jump;
    const auto& g=progress.gesture;
    if(!jump.press.sequence)return;
    if(g.press_sequence!=jump.press.sequence || launch_jump_observed || jump.again ||
       (current.valid && (current.airborne || current.rail_family || current.state==103))) {jump={};return;}
    if(!g.release_sequence)return;
    if(now-g.released_at>PushedJump::limit_ms || presses.get(channel(jump.press.token)).press.sequence!=jump.press.sequence) {jump={};return;}
    if(!current.valid)return;
    // Until the release is sent the jump itself waits for a push to end.
    if(!launch_release_sent && g.phase!=GestureDelivery::Phase::cancelled)return;
    if(!jump.release_step)jump.release_step=current.physics_step;
    if(!jump.pushed && current.physics_step>jump.release_step+PushedJump::onset_steps) {jump={};return;}
    if(current.stance_and_push&0x40u) {jump.pushed=true;return;}
    if(!jump.pushed || !ground_setup(current) || (balance && balance->busy()))return;
    jump.again=true;
    const auto release=g.release_sequence,released_at=g.released_at;
    cancel_gesture();
    jump_again(poll,jump.press,release,released_at);
}
void jump_again(const Poll& poll,Event press,std::uint64_t release,std::uint64_t released_at) noexcept {
    const auto& current=poll.observed.action;
    press.origin=current;press.owners=0;press.balance_episode=0;press.retired_pop=-1;
    const std::array one{press};
    const auto match=program->rules.recognize(one,press.at,
        [&](std::uint64_t)->std::optional<std::uint32_t>{return press_tags(press,current);});
    if(!match || !held_action(program->definition.rules[match.rule].action))return;
    act(poll,{match,false,false,false,false,&press});
    if(!release || progress.gesture.press_sequence!=press.sequence || (progress.gesture.phase!=GestureDelivery::Phase::awaiting &&
       progress.gesture.phase!=GestureDelivery::Phase::holding))return;
    progress.gesture.release_sequence=release;progress.gesture.released_at=released_at;
    progress.gesture.phase=GestureDelivery::Phase::releasing;
}
void answer_launch_flip(const skater_control::Frame& current,std::uint64_t now) noexcept {
    if(!launch_flip.asked_at)return;
    const auto receipt=actor::delivery(rider,ticket);
    using Phase=skater_control::ActionDelivery::Phase;
    // The intent is written after the launch too, where nothing reads it. Only a
    // commit shows that the launch took the flip. In 87 Deck flips it came within
    // 64 ms of the intent, so the wait starts again there.
    if(!ticket || receipt.ticket!=ticket || (receipt.phase!=Phase::requested && receipt.phase!=Phase::intent) ||
       (current.valid && !current.airborne)) {launch_flip={};return;}
    if(receipt.phase==Phase::intent && !std::exchange(launch_flip.written,true))launch_flip.asked_at=now;
    if(!current.valid || now-launch_flip.asked_at<LaunchFlip::answer_ms)return;
    const auto flip=std::exchange(launch_flip,{});
    actor::cancel(ticket);ticket=0;air_flip=rail_exit={};cancel_repeat();
    if(guided_flight(current) || air_flick_lands())
        (void)start_air_recipe(flip.id,flip.nollie,flip.press,current,flip.conflicts);
}
// The button and the direction may come in either order. The game starts a flip
// within 0.07 s of the press, too soon for a direction that is a moment late, so a
// press with none waits that long for it. Not when the board would then still be
// turning at the landing, nor behind a jump off a rail or a grab, whose presses
// are handed on by their exact time.
bool waits_for_direction(WaitingPress::Kind kind,const Event& press,const skater_control::Frame& current,
        std::uint64_t now) noexcept {
    const auto wait=program->definition.press_wait?program->definition.press_wait->direction_ms:0u;
    if(!wait || (kind!=WaitingPress::flip && kind!=WaitingPress::grab) || press.direction ||
       waiting_presses[kind].press.sequence!=press.sequence || now<press.at || now-press.at>=wait ||
       current.rail_family || (gesture_origin.rail_family && launch_live) || grab_input.active)return false;
    if(waiting_presses[kind].press.direction)return true; // Judged with it on this same read, from its slot.
    if(kind==WaitingPress::grab)return true;
    const float spare=static_cast<float>(wait)*.001f;
    if(guided_flight(current) && own_air_height.known)
        return transfer_guide::remaining(pitch_request.face,own_air_height.height-pitch_request.face.point[1],own_air_height.rise)>=.7f+spare;
    if(!launch_live || !launch_release_sent)return launch_live || air_flick_lands(spare);
    // A launch takes its flip in half the time, but ends by itself: a low hop's 0.27 s
    // after the pop, which shows as in the air about 0.12 s late. The flip has to be
    // asked for a step before the end.
    constexpr std::uint64_t low_ms=150,step_ms=40;
    const auto ends=crouch_taken.lasted>=CrouchTaken::full_seconds || !crouch_taken.readable?progress.gesture.released_at+program->definition.press_wait->launch_ms:
        (current.airborne && current.airborne_started_known?current.airborne_started_at:now)+low_ms;
    if(press.at>=ends)return air_flick_lands(spare);
    return now+step_ms<ends && air_flick_lands(spare-.35f);
}
void answer_turn_flick(const Poll& poll) noexcept {
    auto& flick=turn_flick;
    auto& press=flick.manual.press;
    if(!press.sequence)return;
    const auto& current=poll.observed.action;
    const auto now=poll.now;
    const bool late=now<press.at || now-press.at>TurnFlick::limit_ms;
    if(!balance || balance->established() || late || current.rail_family || (current.state>=300 && current.state<400) ||
       current.state==offboard || flick.manual.owner_generation!=current.owner_generation ||
       current.airborne_episode>flick.manual.flight+1) {
        // Asked for, and still in the air: this flight is too long for it.
        if(late && flick.asked && current.airborne && balance && balance->busy() && balance->receipt(now).input_sequence==press.sequence)balance->stop();
        flick={};return;
    }
    if(flick.asked || !current.airborne || balance->support_turn_active() || balance->busy() || balance_conflict() ||
       pending_balance.match)return;
    auto again=press,first=flick.manual.first;
    again.origin=current;again.owners=first.owners=0;again.balance_episode=0;again.retired_pop=-1;
    const std::array both{first,again};
    const auto match=program->rules.recognize(both,again.at,
        [&](std::uint64_t)->std::optional<std::uint32_t>{return press_tags(again,current);},[](const Event& edge){return edge.projection;});
    if(!match || !balance_action(program->definition.rules[match.rule].action))return;
    act(poll,{match,false,false,false,false,&again});
    flick.asked=balance->busy();
}
void answer_knocked_turn(const Poll& poll) noexcept {
    auto& knocked=knocked_turn;
    const auto& request=knocked.request;
    if(!request.sequence)return;
    const auto& current=poll.observed.action;
    const auto now=poll.now;
    const bool turning=balance && balance->support_turn_active();
    if(turning && current.state!=101) {knocked.step=current.physics_step;return;} // Not begun yet.
    const auto& press=presses.get(request.control).press;
    const bool hopped=current.airborne_episode>knocked.episode;
    if(!balance || turning || now<knocked.at || now-knocked.at>KnockedTurn::limit_ms || current.rail_family ||
       current.owner_generation!=knocked.owner_generation || press.sequence!=request.sequence || reserved_turn.sequence ||
       (current.state!=100 && current.state!=103 && current.state!=200 && current.state!=201) ||
       guided_flight(current) || balance->established() || balance_conflict() ||
       // It ended on the ground, so something else ended it. A read can be one step late.
       (!hopped && !current.airborne && current.physics_step>knocked.step+1)) {
        knocked={};return;
    }
    if(!hopped || current.airborne || current.state!=100 || current.mode!=1 || current.contacts!=0xc000u)return;
    if(gesture_playback.busy() || pending_decision.active || repeat_input.live || grab_input.active || rail_input.active ||
       pending_balance.match || !actor::permits_gesture(session,rider)) {knocked={};return;}
    // A Manual flicked in the hop comes after the Revert, as one flicked during it does.
    auto& flick=turn_flick;
    const bool flicked=balance->busy();
    if(flicked) {
        if(!flick.manual.press.sequence || flick.manual.press.sequence!=balance->receipt(now).input_sequence ||
           flick.manual.first.sequence<=request.sequence) {knocked={};return;}
        balance->stop();balance_until=0;
    }
    if(!balance->start_support_turn(current,request.side,request.sequence,knocked.at,now)) {
        knocked={};
    } else {
        support_turn_sequence=request.sequence;support_turn_control=request.control;
        support_turn_until=now+program->definition.support_turn->waiting_ms;
        knocked.step=current.physics_step;knocked.episode=current.airborne_episode;
        push_until=0;push_delivered=false;
    }
    if(!flicked)return;
    auto again=flick.manual.press,first=flick.manual.first;
    again.origin=current;again.owners=first.owners=0;again.balance_episode=0;again.retired_pop=-1;
    const std::array both{first,again};
    const auto match=program->rules.recognize(both,again.at,
        [&](std::uint64_t)->std::optional<std::uint32_t>{return press_tags(again,current);},[](const Event& edge){return edge.projection;});
    flick.asked=false;flick.manual.flight=current.airborne_episode;
    if(match && balance_action(program->definition.rules[match.rule].action))act(poll,{match,false,false,false,false,&again});
}
void retry_presses(const Poll& poll) noexcept {
    if(!program->definition.press_wait)return;
    const auto& current=poll.observed.action;
    answer_launch_flip(current,poll.now);
    if(balance && balance_handoff && launch_jump_observed && current.valid && current.airborne)balance->depart();
    complete_origins(current,poll.now);
    answer_pushed_jump(poll);
    answer_refused_plant(poll);
    // One trick per read. What was accepted settles the older presses it replaces.
    const auto settle=[&]() noexcept {
        for(unsigned kind=0;kind<WaitingPress::kinds;++kind) {
            auto& slot=waiting_presses[kind];
            if(kind==WaitingPress::manual && slot.press.sequence && slot.press.sequence==accepted_press && balance && balance->support_turn_active())
                turn_flick={slot};
            if(slot.press.sequence==accepted_press || ((kind==WaitingPress::flip || kind==WaitingPress::grab) && slot.press.sequence<accepted_press &&
               waiting_presses[kind==WaitingPress::flip?WaitingPress::grab:WaitingPress::flip].press.sequence==accepted_press))slot={};
        }
    };
    settle();
    if(!current.valid)return;
    answer_knocked_turn(poll);
    answer_turn_flick(poll);
    for(unsigned kind=0;kind<WaitingPress::kinds;++kind)
        if(!still_waiting(static_cast<WaitingPress::Kind>(kind),waiting_presses[kind],current,poll.now))waiting_presses[kind]={};
    std::uint64_t after{};
    for(unsigned turn=0;turn<WaitingPress::kinds;++turn) {
        // The oldest first, so that tricks come out in the order they were pressed.
        const WaitingPress* next{};
        for(const auto& slot:waiting_presses)
            if(slot.press.sequence>after && (!next || slot.press.sequence<next->press.sequence))next=&slot;
        if(!next)return;
        auto press=next->press;
        after=press.sequence;
        if(waits_for_direction(static_cast<WaitingPress::Kind>(next-waiting_presses.data()),press,current,poll.now))continue;
        if(press.at==poll.now && press.origin==current)continue; // Judged by this very read.
        const bool is_jump=next==&waiting_presses[WaitingPress::jump];
        if(is_jump && (current.airborne || (balance && (balance->busy() && !balance->established())) || reserved_turn.sequence))continue;
        if(next==&waiting_presses[WaitingPress::manual] &&
           (balance->busy() || balance_conflict() || pending_balance.match || (grab_input.active && !grab_input.released)))continue;
        press.origin=current;press.owners=0;press.balance_episode=0;press.retired_pop=-1;
        if(!is_jump)press.retired_pop=retired_native_pop(current,poll.owner,poll.now);
        auto first=next->first;
        first.owners=0;
        if(is_jump)if(const auto named=waiting_move(press,current)) {
            act(poll,{named,false,false,false,false,&press});
            if(accepted_press==press.sequence){settle();return;}
            continue;
        }
        const std::array both{first,press};
        // Its age is judged above. The rule's own window is for the first look.
        const auto match=program->rules.recognize(std::span(both).subspan(first.sequence?0:1),press.at,
            [&](std::uint64_t)->std::optional<std::uint32_t>{return press_tags(press,current) | second_press_tag(press,current);},
            [](const Event& edge){return edge.projection;});
        if(!match || program->definition.rules[match.rule].after_release)continue;
        act(poll,{match,false,false,false,false,&press});
        if(accepted_press==press.sequence){settle();return;}
    }
}
}
namespace {
// A read that never matched the live action and was then overtaken by a step
// emits nothing. It still cannot end the turn that the newer step confirmed.
bool uncorrelated_turn_poll() noexcept {
    return balance && captured.known && !captured.origin.valid && balance->overtaken(captured_binding,physical_at);
}
// Observe and delivery take separate locks. Validate the actual packet
// before remapping, then recheck current support and expiry at delivery.
bool interrupted_push_delivery(bool same_packet) noexcept {
    using C=skater_control::Correlation;
    if(!same_packet || push_transition.masked || !push_until || !push_delivered ||
       !captured.known || physical_at!=captured.at || !push_transition.delivery_from ||
       physical_at<push_transition.delivery_from || !actor::permits_gesture(session,rider))return false;
    NoBailSkater owner_now{};
    const auto seen=frame(physical_at,owner_now);
    if(seen.checked_at<physical_at || seen.checked_at>=push_until ||
       seen.checked_at-push_transition.delivery_from>PushTransition::poll_ms ||
       !same_rider(seen.binding,owner_now) || seen.binding!=captured_binding ||
       !seen.live.valid || seen.correlation.observed!=seen.binding)return false;
    const bool exact=seen.action.valid && seen.action==seen.binding && !seen.correlation.mismatches;
    if(push_transition.pause!=PushTransition::Pause::supported)
        return exact && captured.push_permitted && captured.origin==seen.action;
    const auto& f=seen.binding;
    const auto& live=seen.live;
    if(f.stance_and_push!=0x40u || !push_native_at || push_native_at!=f.sampled_at ||
       f.sampled_at>physical_at || seen.checked_at-f.sampled_at>40 ||
       live.state!=100 || live.crouch_mode!=1 || (live.words[1]&0xc000u)!=0xc000u)return false;
    return exact || (!seen.action.valid && seen.correlation.mismatches==C::stance_changed &&
        !(live.words[0]&0x60u));
}
bool keep_push() noexcept {
    if(!push_delivered || physical_at>=kept_push.until || !captured.known || physical_at!=captured.at ||
       gesture_playback.busy() || pending_decision.active || move_input.active() || (balance && balance->reserve_vertical()) ||
       (reserved_turn.sequence && physical_at<reserved_turn.valid_until) || !actor::permits_gesture(session,rider))return false;
    NoBailSkater owner_now{};
    const auto seen=frame(physical_at,owner_now);
    return same_rider(seen.binding,owner_now) && owner_now==rider && kept_push.shows_push(seen);
}
}
bool mask(unsigned controller,input::PadOutput& output) noexcept {
    if(controller!=selected.load())return false;
    logging::Locked lock(mutex);
    if(!program || controller!=program->definition.controller || !current_locked())return false;
    if(push_conflict(output) || push_stick_released(output))kept_push={};
    if(push_until && program->definition.stick_push &&
       (push_stick_released(output) || output!=captured.pad)) {push_until=0;push_transition={};}
    const bool verify_interruption=push_transition.pause==PushTransition::Pause::supported ||
        push_transition.pause==PushTransition::Pause::resumed ||
        (push_transition.pause==PushTransition::Pause::none && push_transition.delivery_from!=0);
    const bool same_packet=verify_interruption && output==captured.pad;
    output.buttons=static_cast<std::uint16_t>(output.buttons&~program->definition.capture_buttons);
    if(program->definition.capture_triggers&1u)output.left_trigger=0;
    if(program->definition.capture_triggers&2u)output.right_trigger=0;
    // The board left the ground, or the plugin stopped asking: the stick steers again.
    for(const auto action:{Hold::steer,Hold::pull,Hold::rest,Hold::lip}) {
        const auto stick=stick_hold(action);
        if(*stick.until && (physical_at>=*stick.until || !stick.support(captured_binding)))*stick.until=0;
    }
    if((program->definition.capture_axes&1u) || steer_until || rest_until)output.left_x=0;
    if((program->definition.capture_axes&2u) || rest_until || (pull_until && output.left_y<0))output.left_y=0;
    if(program->definition.capture_axes&4u)output.right_x=0;
    if(program->definition.capture_axes&8u)output.right_y=0;
    if(program->definition.walk_controls && (captured_binding.state==offboard || walk.dismounting() || walk.output())) {
        if((walk.dismounting() || walk.output()) && !actor::permits_gesture(session,rider))walk={};
        output.buttons=static_cast<std::uint16_t>(output.buttons|walk.output());
        return true;
    }
    apply_air_turn(output);
    apply_air_sticks(output);
    // A throw held behind a waiting turn is for the Manual. Its pull would
    // start a native turn as the board lands, before the waiting one can.
    if(turn_wait.parent || (reserved_turn.sequence && reserved_turn.control==17 &&
       physical_at<reserved_turn.valid_until))output.left_y=0;
    check_pending_rail_launch(captured.origin,physical_at);
    if(verify_interruption && !interrupted_push_delivery(same_packet)) {
        push_until=0;push_transition={};
    }
    if(push_until && physical_at<push_until && (captured.push_permitted || push_transition.waiting) &&
       (!balance || !balance->reserve_vertical()) && !gesture_playback.busy() && !pending_decision.active && actor::permits_gesture(session,rider)) {
        output.buttons|=0x4000;
        push_transition.masked=true;
        if(!push_transition.waiting) {
            if(!push_delivered)push_native_at=0;
            if(!push_delivered_at || physical_at-std::min(physical_at,push_delivered_at)>input::PadOutputs::lifetime_ms)push_asked_at=physical_at;
            push_delivered=true;push_delivered_at=physical_at;
            if(program->definition.push_keep_ms)
                kept_push={physical_at+program->definition.push_keep_ms,captured_binding.owner_generation};
        }
    } else if((push_transition.pause==PushTransition::Pause::observed ||
               push_transition.pause==PushTransition::Pause::supported) && push_until &&
              physical_at<push_until &&
              !gesture_playback.busy() && !pending_decision.active && (!balance || !balance->reserve_vertical()) &&
              actor::permits_gesture(session,rider)) {
        // Preserve one delivered X on two matching full-support samples.
        // Never emit on a blank, refresh delivery, or grant a valid action.
        if(push_transition.pause==PushTransition::Pause::supported)output.buttons|=0x4000;
        push_transition.pause=PushTransition::Pause::blank;
    } else if(push_transition.waiting || push_transition.pause!=PushTransition::Pause::none) {
        push_until=0;push_transition={};
    }
    if(kept_push.until && !(output.buttons&0x4000u)) {
        if(keep_push()) {output.buttons|=0x4000;push_delivered_at=physical_at;}
        else kept_push={};
    }
    skater_control::BalanceInput::Output balance_delivery{};
    if(balance && !gesture_playback.busy() && !pending_decision.active) {
        if(!balance->support_turn_active() || physical_at>=support_turn_until)support_turn_until=0;
        if((!balance_until || physical_at>=balance_until) && !support_turn_until)balance->stop();
    }
    if(balance && !gesture_playback.busy() && !pending_decision.active &&
       !((superseded_throw_poll() || uncorrelated_turn_poll()) && !balance_conflict() &&
         actor::permits_gesture(session,rider))) {
        const auto receipt=balance->receipt(physical_at);
        const bool held=captured.controls.direction &&
            program->definition.axis_projection &&
            program->definition.axis_projection->sample({captured.pad.buttons,captured.pad.left_x,
                captured.pad.left_y,captured.pad.left_trigger,captured.pad.right_trigger})==receipt.direction;
        // An admitted turn owns a bounded trajectory through native action
        // publication changes. Keep its unchanged original physics frame while
        // the live action is uncorrelated; the transport proof still validates
        // the same rider and original freshness. This cannot admit a new turn,
        // claim successor support, or acknowledge delivery from missing action
        // evidence. Original physics, conflicts, expiry and OFF still cancel.
        const auto& balance_frame=!captured.origin.valid &&
            (balance->balance_turn_active() || balance->support_turn_active() ||
                (balance->switching() && captured_switch_contact))
            ?captured_binding:captured.origin;
        const auto value=balance->output(balance_frame,physical_at,
            actor::permits_gesture(session,rider),balance_conflict(physical_at) ||
                (balance->switching() && (captured.controls.triggers || captured.pad.buttons)),held,captured_push_contact);
        if(balance->reserve_vertical()) {
            output.left_y=0;
            if(balance_entry_direction && captured.controls.direction==balance_entry_direction)output.left_x=0;
            else balance_entry_direction=0;
        }
        if(value.owns_stick) {
            output.right_x=0;output.right_y=value.y;
            if(value.y==-20000 && ground_transfer_now(physical_at))output.right_y=0;
            balance_delivery=value;
        }
        const auto turn=balance->turn_output(balance_frame,physical_at,actor::permits_gesture(session,rider));
        if(turn.owns_sticks) {
            output.left_x=turn.left_x;output.left_y=turn.left_y;
            output.right_x=turn.right_x;output.right_y=turn.right_y;
            output.left_trigger=turn.left_trigger;output.right_trigger=turn.right_trigger;
        }
    }
    if(gesture_playback.busy()) {
        // Even a tap completed between native deliveries must deliver setup on
        // a prior physics step. Input polls cannot advance the native clock.
        // The game needs the setup for two of its steps, and takes none of it
        // during a push. AC279 lost quick taps which gave it a single step.
        // A truck off the ground for a moment is the same, unless it is a Manual.
        const bool lifted=jumps_wait() && !balance_handoff && captured_binding.contacts!=0xc000u &&
            captured_binding.contacts && physical_at-(progress.gesture.release_sequence?progress.gesture.released_at:physical_at)<=150;
        const bool in_push=!gesture_origin.rail_family && captured_binding.valid && !captured_binding.airborne &&
            ((captured_binding.stance_and_push&0x40u) || lifted);
        const bool off_wheels=over_step(captured_binding) && (step_lifting || captured_binding.contacts!=0xc000u);
        if(!air_gesture && gesture_setup_delivered && !launch_release_sent && (in_push || off_wheels))gesture_setup_step=gesture_step+1;
        // The game can read the stick just before or just after a step is seen
        // here, so the first and last of these may not count. AC281 lost a tap
        // which gave the game one crouched step.
        const unsigned setup_steps=(gesture_origin.rail_family?1u:2u)+(jumps_wait()?1u:0u);
        if(!air_gesture && gesture_observation_current && progress.gesture.release_sequence && gesture_setup_delivered &&
           gesture_step>=gesture_setup_step+setup_steps && !crouch_awaited(in_push || off_wheels) &&
           decision_current(physical_at)) {
            gesture_playback.release(gesture_tick);launch_release_sent=true;crouch_taken.flicked_at=physical_at;
            if(pending_decision.active)pending_decision.release_delivered=true;
        }
        else if(!air_gesture && progress.gesture.release_sequence && gesture_setup_delivered && !launch_release_sent &&
                crouch_awaited(in_push || off_wheels)) {
            const auto since=std::max(crouch_taken.since,progress.gesture.released_at);
            if(physical_at>since && physical_at-since>=CrouchTaken::limit_ms)cancel_gesture();
        }
        const auto value=gesture_playback.sample(gesture_tick,physical_at);
        if(value.owns_stick) {
            output.right_x=value.x;output.right_y=value.y;
            if(!gesture_setup_delivered) {gesture_setup_delivered=true;gesture_setup_step=gesture_step+(in_push?1u:0u);crouch_taken.since=physical_at;}
        } else if(!gesture_playback.busy() && progress.gesture.phase==GestureDelivery::Phase::releasing) {
            progress.gesture.phase=GestureDelivery::Phase::delivered;pending_decision={};air_gesture=false;air_gesture_conflicts=0;
        }
    }
    if(repeat_input.live && repeat_input.playback.busy()) {
        const auto value=repeat_input.playback.sample(gesture_tick,physical_at);
        if(value.owns_stick) {output.right_x=value.x;output.right_y=value.y;}
    }
    if(grab_input.active && !gesture_playback.busy() && !pending_decision.active &&
       same_grab_flight(grab_input.origin,captured.origin) &&
       (!grab_input.reentry || same_grab_contact(grab_input.origin,captured.origin)) &&
       !flight_button_conflict(grab_input.cancel_controls,grab_input.control,grab_input.sequence,grab_input.pressed_at,captured.origin)) {
        const auto native=grabs::controls(grab_service,rider,grab_input.origin.airborne_episode,gesture_tick);
        follow_fingerflip(native);
        const auto controls=grabs::physical_control(native,
            !(captured.origin.stance_and_push&game::build::v20260929::launches::stance_switch_mask));
        if(controls.hands<=3 && (controls.hands || controls.selector())) {
            output.left_trigger=(controls.hands&1u)?255:0;
            output.right_trigger=(controls.hands&2u)?255:0;
            if(controls.feet==0x1000 || controls.feet==0x2000 || controls.feet==0x4000)
                output.buttons=static_cast<std::uint16_t>((output.buttons&~0xf000u)|controls.feet);
            if(controls.selector() || controls.transition) {
                output.right_x=controls.x;output.right_y=controls.y;
            }
        }
    }
    if(rail_input.active) {
        // Keep the existing expiry/conflict checks during a publication gap,
        // but do not emit native pressure until live correlation returns.
        const auto value=rail.sample(physical_at,true,true,
            actor::permits_gesture(session,rider),gesture_playback.busy() || pending_decision.active ||
            repeat_input.playback.busy() || (balance && balance->busy()) || rail_conflict());
        if(captured.origin.valid && value.owns_right_stick && !rest_until) {output.right_x=value.right_x;output.right_y=value.right_y;}
        if(!rail.active())cancel_rail();
    }
#if defined(DINGOSDK_DEV_TOOLS)
    if(balance && balance_delivery.owns_stick)report_late_packet(captured.origin,physical_at);
#endif
    if(balance && balance_delivery.owns_stick)
        balance->delivered(captured.origin,physical_at,balance_delivery,output.right_x,output.right_y);
    if(move_input.finger_flight && !grab_input.active)cancel_move(physical_at);
    // Straight down, whatever the player holds: a sideways part carries the
    // board along the lip into an ordinary grind (AC343).
    if(lip_until) {output.left_x=0;output.left_y=-32768;}
    deliver_move(output);
    neutral_delivery.observe(physical_at,gesture_tick,captured.known && captured.origin.valid,
        output.right_x,output.right_y);
    return true;
}
}
