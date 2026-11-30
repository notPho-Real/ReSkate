#pragma once
#include "arcade_input_dispatch.h"
#include "arcade_input_types.h"
#include "arcade_classic_input.h"
#include "arcade_push.h"
#include "arcade_board.h"
#include "arcade_native_flip_entry.h"
#include "arcade_native_grab_lease.h"
#include "arcade_rail_pop.h"
#include "arcade_held_flip.h"

namespace dingosdk::arcade_mode {
struct InputAdmission {
    bool gameplay{}, may_start{}, may_push{}, may_toggle_board{}, authored{};
    bool nollie{}, mirror_x{}, manual_safe{}, manual_prepare{}, offboard{}, external_owner{};
    bool flip_ready{true}, neutral_ready{}, action_fresh{}, inspected_stance{};
    SkatePose pose{SkatePose::unknown};
    ActionExperiment action_mode{ActionExperiment::off};
    float speed{};
    std::uint64_t tick{};
    std::span<const PreparedGesture> catalog{};
    unsigned observed_balance_branch{};
    bool observed_lip{}; // Correlated native context veto; never actor/balance/exit admission.
    bool manual_balance_admitted{}; // Independent identity plus active nonfailed balance.
    InputPolicy input_policy{InputPolicy::production()};
    bool branch_ready{true};
    InputRailState rail{};
    InputAdapter extensions{};
    InputSurfaceState surface{};
    bool named_grab_bindings{};
    InputBalanceControls balance_controls{};
    InputBoardBinding board_binding{};
    InputNativeContext native_context{};
    InputGenerations balance_generations{};
    bool export_rail_requests{};
    LaunchDescriptor launch{LaunchDescriptor::ordinary()};
    NativeFlipRequest normal_flip{};
    NativeGrabRequest normal_grab{};
    bool manual_contact_only{}; // Physical admission without matching native history.
    HeldFlipObservation held_flip{};
    NativeFootplantRequest footplant{};
    NativeGroundGrabRequest ground_grab{};
    // Opt-in visual flatland adapter, never native trick/result admission.
    // The dev runtime supplies a leased presentation capability.
    bool custom_flatland{};
    bool custom_flatland_triggers{};
    unsigned custom_flatland_branch{}; // Leased presentation context, never native identity.
    TriggerRouting triggers{};
    InputAdapter stance_change{};
};
// Retirement provenance only: no actor or physics authority is returned.
// The authenticated entry brake already consumed the original AIR press
// within its lease. A later input callback checks that historical consumption
// time and a separately fresh current frame; neither timestamp is renewed.
inline bool wallplant_entry_lineage(const InputNativeContext& origin,
        const InputNativeContext& current,std::uint64_t now,std::uint64_t consumed_at) noexcept {
    if(!consumed_at || consumed_at>now || !origin.required || !current.required ||
       !origin.fresh(consumed_at) || !current.fresh(now) ||
       !origin.airborne || (origin.flip.state!=200 && origin.flip.state!=201) || !origin.airborne_episode ||
       origin.rail_family || current.rail_family ||
       origin.generations.owner!=current.generations.owner || !current.follows(origin) ||
       origin.flip.stance!=current.flip.stance || origin.flip.valid!=current.flip.valid ||
       origin.flip.id!=current.flip.id || origin.flip.object!=current.flip.object ||
       current.generations.action<origin.generations.action)return false;
    const auto actions=current.generations.action-origin.generations.action;
    if(current.air_episode()==origin.air_episode() && current.airborne)
        return (current.flip.state==origin.flip.state && actions==0) ||
            (origin.flip.state==200 && current.flip.state==201 && actions==1);
    if(origin.flip.state!=201 || origin.air_departure==UINT64_MAX ||
       current.air_departure!=origin.air_departure+1)return false;
    if(!current.airborne && current.flip.state==100)
        return current.airborne_episode==origin.airborne_episode && actions==1;
    return origin.airborne_episode!=UINT64_MAX && current.airborne &&
        current.airborne_episode==origin.airborne_episode+1 &&
        ((current.flip.state==200 && actions==2) ||
         (current.flip.state==201 && (actions==2 || actions==3)));
}
// One per-controller journal and one dispatch path. Native playback objects have
// no physical edge buffers; their only inputs are admitted semantic requests.
class InputSession {
public:
    void reset() noexcept {
        input_.reset(); authored_.cancel(); manual_.cancel(); auxiliary_.cancel();
        held_flip_.cancel();held_flip_used_=false;held_flip_lineage_={};
        held_request_sequence_=held_request_pressed_at_=0;
        held_prepare_seen_=held_prepare_retired_=false;
        footplant_=ground_grab_=false;
        push_.reset(); board_.reset(); board_active_ = false; board_consumed_ = 0; rail_ = holding_ = air_action_ = false; air_followup_id_=0;
        clocked_ = false; extension_started_ = false; wallplant_started_input_=0; grab_hold_button_ = 0; current_ = nullptr; jump_launch_ = {};
        air_actor_episode_ = grab_actor_episode_ = manual_air_episode_ = {}; grab_actor_ = false; rail_request_ = {};
        ground_turn_ = {}; // Keep the serial watermark across resets.
        rail_release_.reset(); takeoff_release_at_=0; takeoff_native_={}; takeoff_jump_observed_=false; takeoff_from_rail_=false;
        revert_link_={}; revert_trigger_owned_=false; landing_manual_.cancel();landing_manual_ready_=false;
        landing_manual_throw_={};
        jump_manual_=false;held_setup_request_={};suspended_setup_={};suspended_native_={};suspended_launch_={};
        flatland_y_held_=flatland_y_accepted_=false;retired_rail_y_={};
    }
    // A requested RT from verified manual ownership, followed by original native
    // 101->100 observations and a native fakie change permit renewed ownership.
    // The original manual pressure remains: native Manual/Nose each own their
    // fakie pose. Changing pressure would select the other native manual.
    // 0x20 identifies the leading foot, not rotation into fakie: it need not
    // change during a native180 (see grind_exit.h). No score/FS/BS is inferred.
    void observe_manual_transition(const InputNativeContext& frame) noexcept {
        auto& link=revert_link_;
        if(!link.direction || link.confirmed_at)return;
        if(!frame.required || !frame.valid || frame.generations.owner!=link.owner ||
            manual_revert_expired(frame.sampled_at) ||
            frame.airborne || frame.rail_family || frame.flip.mode!=1 ||
            (frame.flip.stance&0x40u) || (frame.flip.state!=100 && frame.flip.state!=101)) {
            link.transition_step=0;return;
        }
        if(frame.physics_step<=link.step || frame.physics_step<=link.observed_step)return;
        if(link.observed_step && (frame.physics_step!=link.observed_step+1 ||
            frame.sampled_at<link.observed_at || frame.sampled_at-link.observed_at>150))link.transition_step=0;
        link.observed_step=frame.physics_step;link.observed_at=frame.sampled_at;
        if(frame.flip.state==101){link.native_started=true;link.transition_step=frame.physics_step;return;}
        if(link.transition_step && frame.physics_step>link.transition_step) {
            if(!link.returned_at)link.returned_at=frame.sampled_at;
            if(link.orientation.valid && frame.orientation.valid &&
                link.orientation.fakie!=frame.orientation.fakie)link.confirmed_at=frame.sampled_at;
        }
        else if(link.native_started)
            link={}; // A return across an observation gap cannot fabricate acknowledgment.
    }
    // This is an admitted transition lease, not a revert success or score event.
    std::uint64_t pending_manual_revert(std::uint64_t now,const InputNativeContext& frame) const noexcept {
        const bool pending=revert_link_.direction && frame.required && frame.fresh(now) &&
            frame.generations.owner==revert_link_.owner && !manual_revert_expired(now) && !frame.airborne && !frame.rail_family &&
            (frame.flip.state==100 || frame.flip.state==101) && frame.flip.mode<=1 && !(frame.flip.stance&0x40u);
        // The admitted request clock identifies this link. A later RT can
        // replace a completed link before any native step observes no link.
        return pending ? revert_link_.started : 0;
    }
    std::int32_t authored_air_followup(std::uint64_t now,const InputNativeContext& frame) const noexcept {
        return air_action_ && frame.required && frame.fresh(now) && frame.airborne &&
            frame.air_episode()==air_actor_episode_ && (native_followup_ ? native_flip::ordinary_flip(air_followup_id_) : ordinary_ollie_followup(air_followup_id_)) ? air_followup_id_ : 0;
    }
    // Called only for the authenticated successful entry brake. This retires
    // consumed input lineage even if the later hold is cancelled; it does not
    // certify a release, create a jump, renew a frame or manufacture trick credit.
    bool acknowledge_wallplant_entry(std::uint64_t now,const InputNativeContext& proof,
                               const InputNativeContext& current,std::uint64_t input_sequence,std::uint64_t consumed_at) noexcept {
        if (!input_sequence || !clocked_ || !proof.required || !proof.fresh(consumed_at) ||
            !native_.required || !native_.fresh(now) || !wallplant_entry_lineage(proof,current,now,consumed_at) ||
            proof.generations.owner!=native_.generations.owner || !current.follows(native_) ||
            (wallplant_owner_==proof.generations.owner && input_sequence<=wallplant_sequence_) ||
            footplant_ || ground_grab_ || rail_ || holding_ || board_active_ || manual_.busy()) return false;
        bool physical_press=false;
        for (const auto& event:input_.history().events())
            if (event.sequence==input_sequence && event.token==InputToken{InputSource::buttons,12,InputEdge::press} &&
                consumed_at>=event.at && consumed_at-event.at<=InputTiming::native_sample_lease_ms) physical_press=true;
        if (!physical_press) return false;
        wallplant_owner_=proof.generations.owner;wallplant_sequence_=input_sequence;
        input_.retire_air_actions();authored_.cancel();auxiliary_.cancel();held_flip_.cancel();
        held_flip_used_=false;held_flip_lineage_={};air_action_=native_followup_=false;
        held_request_sequence_=held_request_pressed_at_=0;
        air_followup_id_=0;air_actor_episode_={};grab_actor_=false;grab_actor_episode_={};grab_hold_button_=0;
        rail_release_.reset();takeoff_release_at_=0;takeoff_native_={};takeoff_jump_observed_=takeoff_from_rail_=false;
        retired_rail_y_={};
        return true;
    }
    void resume_manual_episode(const ManualInputDiagnostic& command,const InputNativeContext& native) noexcept {
        if(authored_.busy() || auxiliary_.busy() || rail_ || holding_ || board_active_)return;
        native_=native;native_required_=native.required;
        manual_.resume(command);
    }
    void cancel_manual() noexcept { manual_.cancel(); input_.reset_manual_continuity();landing_manual_.cancel();landing_manual_ready_=false;landing_manual_throw_={}; }
    void observe_rail_followup(const InputNativeContext& frame) noexcept {
        rail_release_.observe(frame);
        if (!takeoff_from_rail_ || !takeoff_release_at_) return;
        if (!rail_pop_followup_continues(frame,takeoff_native_,frame.sampled_at)) takeoff_release_at_=0;
        else { takeoff_native_=frame; takeoff_jump_observed_=takeoff_jump_observed_ || rail_pop_jump(frame.flip.id); }
    }
    bool released_pop_active(std::uint64_t now,const InputNativeContext& frame) const noexcept {
        return takeoff_release_at_ && now>=takeoff_release_at_ && now-takeoff_release_at_<=2500 &&
            (takeoff_from_rail_ ? rail_pop_followup_continues(frame,takeoff_native_,now) :
             frame.released_jump_continues(takeoff_native_,now));
    }
    bool rail_followup_active(std::uint64_t now,const InputNativeContext& frame) const noexcept {
        return takeoff_from_rail_ && frame.required && frame.fresh(now) &&
            frame.generations.owner==takeoff_native_.generations.owner &&
            ((takeoff_release_at_ && now>=takeoff_release_at_ && now-takeoff_release_at_<=2500) ||
             (native_followup_ && air_action_ && frame.airborne && frame.air_episode()==air_actor_episode_));
    }
    // Only the Y level consumed by this actual rail setup may accompany its
    // grab. A release/repress is a fresh rail command. After native grab entry
    // retires the pop selector, the original grab lease must prove continuity.
    bool retired_rail_y(std::uint64_t now,const InputNativeContext& frame,std::uint16_t buttons,
            void* grab_context=nullptr,
            bool (*grab_continues)(void*,InputGenerations,InputAirEpisode) noexcept=nullptr) const noexcept {
        const auto& retired=retired_rail_y_;
        if(!retired.held || !retired.release || !(buttons&0x8000u) || (buttons&classic_a) ||
            !frame.required || !frame.fresh(now) || !frame.airborne || frame.rail_family || rail_ ||
            now<retired.release || now-retired.release>2500 ||
            frame.generations.owner!=takeoff_native_.generations.owner)return false;
        return (takeoff_from_rail_ && released_pop_active(now,frame)) ||
            (retired.grab.owner && frame.air_episode()==retired.air && grab_continues &&
             grab_continues(grab_context,retired.grab,retired.air));
    }
    bool initial_ground_acquisition(std::uint64_t now,const InputNativeContext& current) const noexcept {
        return native_.required && current.required && native_.fresh(now) && current.fresh(now) &&
            native_.generations.owner == current.generations.owner &&
            native_.generations.action == current.generations.action && manual_.initial_ground_acquisition(now);
    }
    // The facade calls this only while the existing rail adapter is inactive.
    // First-issue expiry retires input intent; it cannot time out an active
    // native method or turn a held physical control into another press.
    InputRequest expire_inactive_rail(std::uint64_t now) noexcept {
        if (!export_rail_ || !rail_ || rail_request_.action != InputAction::rail_request ||
            rail_request_.unbounded || now < rail_request_.recognized_at ||
            (rail_request_.inclusive_deadline ? now <= rail_request_.deadline : now < rail_request_.deadline)) return {};
        const auto expired = rail_request_;
        rail_ = false; rail_request_ = {};
        return expired;
    }
    void set_schedule(AuthoredPlaybackSchedule schedule) noexcept {
        if (authored_.schedule() == schedule) return;
        reset(); authored_.set_schedule(schedule);
    }
    void set_recognition_capture(bool enabled) noexcept {input_.set_recognition_capture(enabled);}
    bool busy() const noexcept { return footplant_ || ground_grab_ || auxiliary_.busy() || authored_.busy() || manual_.busy() || rail_ || board_active_ || extension_started_; }
    bool wallplant_controls_unowned(std::uint64_t accepted_input=0) const noexcept {
        // A collision may finish the exact wallplant accepted by this poll.
        // Its own extension marker is not a competing actor or another input.
        return !footplant_ && !ground_grab_ && !auxiliary_.busy() && !authored_.busy() &&
            !manual_.busy() && !rail_ && !board_active_ && !holding_ &&
            (!extension_started_ || (accepted_input && accepted_input==wallplant_started_input_));
    }
    InputRequest claim_wallplant_contact(std::uint64_t now,const InputNativeContext& native,
                                        InputSurfaceState surface) noexcept {
        if (!clocked_ || !wallplant_controls_unowned() || !native.follows(native_) ||
            native.generations.owner!=native_.generations.owner) return {};
        InputEnvironment environment{InputContext::air,true};
        environment.ollie_allowed=false;environment.native_context=native;environment.surface=surface;
        return input_.claim_wallplant_contact(now,environment);
    }
    const UnifiedInput::Diagnostic& diagnostic() const noexcept { return input_.diagnostic(); }
    const InputHistory& history() const noexcept { return input_.history(); }
    InputRequest pending_manual() const noexcept { return input_.pending_manual(); }
    InputRequest pending_grab() const noexcept { return input_.pending_grab(); }
    NativeGesture::Output poll(std::uint64_t now, PhysicalInputSample physical,
                              std::int16_t rx, std::int16_t ry, InputAdmission admission) noexcept {
        NativeGesture::Output output{physical.buttons, rx, ry};
        // Recognition below still receives the original physical sample. A
        // gameplay-owned early return must not expose mapped face buttons.
        if (admission.gameplay && !admission.offboard && !(physical.buttons & 0x0030u))
            output.buttons &= static_cast<std::uint16_t>(~0xf00fu);
        const auto native = admission.native_context;
        native_required_ = native_required_ || native.required;
        if (native_required_ && (!native.required || !native.fresh(now) || !native.follows(native_))) {
            reset(); return output;
        }
        if (native.required) {
            if (!native_.valid || native.generations.owner != native_.generations.owner) reset();
            if (air_action_ && (!native.airborne || native.air_episode() != air_actor_episode_)) {
                authored_.cancel(); air_action_ = false; air_actor_episode_ = {};
            }
            if (grab_actor_ && (!native.airborne || native.air_episode() != grab_actor_episode_)) {
                auxiliary_.cancel(); grab_hold_button_ = 0; grab_actor_ = false; grab_actor_episode_ = {};
            }
            native_ = native;
            if (!admission.balance_controls.correlated(native))
                admission.balance_controls.admitted = false;
            if (!native.correlates_action(admission.balance_generations)) admission.manual_balance_admitted = false;
            if (!native.correlates_action(admission.rail.generations)) admission.rail.fresh = admission.rail.ready = false;
            if (!native.correlates_action(admission.surface.generations)) admission.surface.fresh = false;
            if (native.rail_family && !admission.offboard) {
                admission.pose = SkatePose::grind;
                admission.may_start = admission.may_start && rail_pop_input_ready(native,now);
                admission.launch = LaunchDescriptor::rail_pop();
                admission.may_push = admission.manual_safe = admission.manual_prepare = false;
                admission.manual_balance_admitted = false;
            }
        }
        // Only an already-started revert may retain ownership through its own
        // crouch/setup and native slide phases; this does not admit new requests.
        if (auxiliary_.busy() && !grab_actor_ && native.required && native.fresh(now) &&
            revert_context(admission,now))
            admission.action_fresh=true;
        if (clocked_ && (admission.input_policy != policy_ || admission.board_binding != board_binding_ || admission.offboard != offboard_ || admission.export_rail_requests != export_rail_)) reset();
        if(!(physical.buttons&0x8000u) || (retired_rail_y_.release && (physical.buttons&classic_a)) ||
            admission.external_owner || admission.offboard || admission.action_mode!=ActionExperiment::classic)
            retired_rail_y_={};
        offboard_ = admission.offboard; board_binding_ = admission.board_binding; export_rail_ = admission.export_rail_requests;
        policy_ = admission.input_policy;
        if (clocked_ && admission.action_mode != mode_) {
            auxiliary_.cancel(); grab_hold_button_ = 0; input_.cancel_auxiliary(); revert_link_={};
            landing_manual_.cancel();
        }
        mode_ = admission.action_mode;
        if (!admission.gameplay || (physical.buttons & 0x0030u) || admission.pose == SkatePose::bail ||
            (!admission.offboard && admission.pose == SkatePose::unknown && !manual_.busy()) ||
            (clocked_ && (now < last_ || admission.tick < last_tick_))) {
            reset();
            if (admission.gameplay && admission.offboard) output.right_x = output.right_y = 0;
            return output;
        }
        clocked_ = true; last_ = now; last_tick_ = admission.tick;
        if(native.required && admission.pose!=SkatePose::manual && admission.pose!=SkatePose::nose_manual)
            admission.nollie=input_.selected_setup((physical.buttons&classic_a)!=0)==SetupStance::nollie;
        now_ = now; physical_ = physical; admission_ = admission; current_ = &output; extension_started_ = false; wallplant_started_input_=0;
        // Retire the consumed throw on its first physical change. A later
        // return to the same direction is fresh steering, not this reservation.
        const auto physical_stick=InputEvents::normalize(physical,now,true,policy_).stick_buttons;
        if(physical_stick!=landing_manual_throw_.stick || (physical.buttons&0xf33fu) ||
           physical.lt>30 || physical.rt>30 || admission.external_owner || admission.offboard ||
           admission.action_mode!=ActionExperiment::classic || native.airborne)
            landing_manual_throw_.stick=0;
        if(admission.action_mode!=ActionExperiment::classic || admission.external_owner ||
           admission.offboard || (physical.buttons&0xf330u))landing_manual_.cancel();
        landing_manual_ready_=landing_manual_.observe(native,now);
        const auto landing_manual_request=input_.pending_manual();
        if(landing_manual_.returned() &&
           landing_manual_request.action!=InputAction::none &&
           landing_manual_request.context==InputContext::ground &&
           landing_manual_request.recognized_at>landing_manual_.started_at())
            // Native101 already ended. Client Manual admission may trail this
            // return; it must not keep the completed Revert's lateral input
            // alive. The same queued successor retains partial RS and neutral
            // LS below until the normal Manual adapter can admit it.
            auxiliary_.cancel();
        if(ground_grab_) {
            output.right_x=output.right_y=0;
            input_.poll(now,physical,{InputContext::unknown,true,true},{});
            if(!admission.external_owner && admission.action_mode==ActionExperiment::classic &&
                physical.lt<=30 && physical.rt<=30 && !(physical.buttons&0xd370u) &&
                admission.ground_grab.controls) {
                const auto control=admission.ground_grab.controls(admission.ground_grab.context,(physical.buttons&0x2000u)!=0);
                if(control.owned){apply_ground_grab(output,control);current_=nullptr;return output;}
            }
            ground_grab_=false;current_=nullptr;return output;
        }
        if (footplant_) {
            output.right_x=output.right_y=0;
            // Journal physical edges without recognizing another action or
            // replaying A when the native entry ends.
            input_.poll(now,physical,{InputContext::unknown,true,true},{});
            if (!admission.external_owner && admission.action_mode==ActionExperiment::classic &&
                physical.lt<=30 && physical.rt<=30 && !(physical.buttons&0xe3f0u) &&
                admission.footplant.controls) {
                const auto control=admission.footplant.controls(admission.footplant.context);
                if (control.owned) {apply_footplant(output,control);current_=nullptr;return output;}
            }
            footplant_=false;current_=nullptr;return output;
        }
        if (admission.external_owner || auxiliary_.busy() || admission.offboard ||
            physical.lt>30 || physical.rt>30 || admission.action_mode!=ActionExperiment::classic) rail_release_.reset();
        else {
            rail_release_.release(now,!(physical.buttons&classic_a));
            if (rail_release_.confirmed(now)) {
                takeoff_release_at_=rail_release_.released_at;takeoff_native_=rail_release_.native;
                takeoff_jump_observed_=takeoff_from_rail_=true;
                if(retired_rail_y_.held)retired_rail_y_.release=rail_release_.released_at;
                rail_release_.reset();
            }
        }
        if (takeoff_release_at_) {
            if (admission.external_owner || (physical.buttons & (takeoff_from_rail_?0u:0x8000u)) ||
                (takeoff_from_rail_ && (rail_ || now-takeoff_release_at_>2500)) ||
                (physical.lt>30 && !input_.owns_setup_trigger()) || physical.rt>30 || now<takeoff_release_at_ || (!native.airborne && now-takeoff_release_at_>=InputTiming::direction_ms) ||
                (!takeoff_from_rail_ && native.flip.jump() && native.flip.id!=(jump_nollie_?16:1)) ||
                !(takeoff_from_rail_ ? rail_pop_followup_continues(native,takeoff_native_,now) :
                  native.released_jump_continues(takeoff_native_,now))) takeoff_release_at_=0;
            else {takeoff_native_=native;takeoff_jump_observed_=takeoff_jump_observed_ || (takeoff_from_rail_?rail_pop_jump(native.flip.id):native.flip.jump());}
        }
        if (!admission.offboard) output.buttons &= static_cast<std::uint16_t>(~0xf00fu);
        output.right_x = output.right_y = 0; // Physical right stick belongs to the camera.
        if (!air_action_) {
            held_flip_.cancel();held_flip_used_=false;held_flip_lineage_={};
            held_request_sequence_=held_request_pressed_at_=0;
            held_prepare_seen_=held_prepare_retired_=false;
        }
        else if ((air_followup_id_==2 || air_followup_id_==3) && (!held_flip_used_ || held_flip_.active())) {
            if (!held_flip_continues(held_flip_lineage_,native,now,air_followup_id_)) {
                held_flip_used_=true;
                if (held_flip_.active()) {held_flip_.cancel();authored_.release(admission.tick);output.held_input_released=true;}
            } else held_flip_lineage_=native;
        }
        if (air_action_ && !held_flip_used_ && admission.held_flip.fresh(now) &&
            admission.held_flip.id==air_followup_id_) {
            // A late physical repeat can still match the Arcade 300ms history
            // after the original EAT preparation window has ended. Starting
            // its stick gesture then can rotate without the native held action
            // and catch. Retire only new requests after that observed window;
            // an already prepared gesture retains its existing admission rules.
            if (admission.held_flip.prepare) held_prepare_seen_=true;
            else if (held_prepare_seen_) held_prepare_retired_=true;
        }
        if (held_flip_.active()) {
            const bool same_flight=air_action_ && native.required && native.fresh(now) &&
                native.airborne && native.air_episode()==air_actor_episode_ &&
                admission.pose==SkatePose::air && !admission.external_owner && !auxiliary_.busy() &&
                admission.action_mode==ActionExperiment::classic &&
                !(physical.buttons&0xb030u);
            if (!held_flip_.hold(now,admission.held_flip,same_flight)) {
                authored_.release(admission.tick);output.held_input_released=true;
                output.held_actor_acknowledged=held_flip_.acknowledged();
            }
        }
        authored_.finish_neutral_tail();
        if (air_action_ && admission.pose != SkatePose::air) { authored_.cancel(); air_action_ = false; }
        if (admission.external_owner || auxiliary_.busy()) { authored_.cancel(); holding_ = false; }
        // A rail setup cannot become a ground crouch or pop after owner/contact
        // loss. After release, only the native rail-exit/takeoff corridor may
        // finish the already admitted authored flick. No position/state writes.
        if (native.required && launch_context_==GestureContext::from_grind && authored_.busy() &&
            ((holding_ && !rail_pop_input_continues(native,now)) || (!holding_ &&
             !native.rail_family && native.flip.state!=701 && !native.airborne))) {
            authored_.cancel(); holding_=false; input_.acknowledge_jump_release();
        }
        // Shared intent was withdrawn by the competing owner. Do not retain a
        // held rail ticket that can resume output or block later fresh actions.
        // The journal still observes the physical baseline through this gap.
        if (admission.external_owner) { rail_ = false; rail_request_ = {}; }
        const bool rail_released = rail_ && !(physical.buttons & 0x8000u);
        if (rail_released) rail_request_.physical_released_at = now;
        // A performed-Lip observation retires the generic ticket. It does not
        // fabricate a physical Y release or reset the held-event baseline.
        if (!(physical.buttons & 0x8000u) || admission.observed_lip) rail_ = false;
        if(revert_link_.direction) {
            const bool expired=manual_revert_expired(now);
            if(expired || !native.required || !native.fresh(now) || native.generations.owner!=revert_link_.owner ||
                native.airborne || native.rail_family || admission.external_owner || physical.lt>30 ||
                (physical.buttons & 0x9330u)) {
                revert_link_={};
            }
            // The original manual can remain admitted while native contact
            // settles. That same identity cannot prove the new contact pair;
            // retain this bounded link for ManualEpisode's independent proof.
            else if(revert_link_.issued && !manual_.busy()) revert_link_={};
            else if(!revert_link_.issued && revert_link_.confirmed_at &&
                (!manual_.busy() || manual_.requested()==revert_link_.direction) && admission.manual_safe &&
                native.flip.state==100 && native.flip.mode==1) {
                // Renew attribution without changing the original RS pressure.
                // The native revert keeps its complete LS trajectory and the
                // game's manual graph selects its own fakie loop.
                manual_.cancel();
                if(manual_.request(now,revert_link_.direction,false,true,false,
                    revert_link_.started,revert_link_.recognition)) {
                    revert_link_.issued=true;
                }
            }
        }
        // The original manual remains the RS owner while its RT recipe owns
        // LS. A failed/unacknowledged revert must not release that established
        // hold merely because the finite LS recipe finished. Recompute after
        // dispatch too: RT may start between the two samples in this poll.
        const auto manual_revert_owner=[&] {
            return !grab_actor_ && pending_manual_revert(now,native);
        };
        const auto manual_safe=[&] {
            return admission.manual_safe || (manual_revert_owner() && native.flip.mode==1);
        };
        if (physical.rt<=30) revert_trigger_owned_=false;
        else if(auxiliary_.busy() && !grab_actor_) revert_trigger_owned_=true;
        const bool flatland_triggers=admission.custom_flatland && admission.custom_flatland_triggers &&
            admission.extensions.request &&
            admission.manual_balance_admitted && manual_.busy() && !authored_.busy() &&
            !auxiliary_.busy() && !admission.external_owner && native.required && native.fresh(now) &&
            native.correlates_action(admission.balance_generations) &&
            native.flip.state==100 && native.flip.mode==1 && !(physical.buttons&0x1330u);
        output.flatland_triggers_owned=flatland_triggers;
        if(flatland_triggers)admission.nollie=admission_.nollie=false;
        // LT selects the next setup while balancing; it is not a competing
        // physical stick owner and must not put a sustained Manual down.
        const bool triggers = physical.rt > 30 && !flatland_triggers;
        // Native adapter wiring only: an admitted balance can retain its RS
        // hold when a stance/branch trigger has no competing channel owner.
        // Preparation and actual authored/auxiliary/external conflicts still cancel.
        const bool manual_trigger_only=triggers && !authored_.busy() && !auxiliary_.busy() && !admission.external_owner;
        // Unavailable ground flip/grab buttons have no competing actuator.
        // Keep their physical edges in recognition, but do not release a valid
        // manual hold merely because the old native face-button mask included them.
        const bool ground_balance = admission.pose == SkatePose::manual || admission.pose == SkatePose::nose_manual ||
            (revert_link_.issued && native.required && native.fresh(now) && !native.airborne &&
             native.flip.state==100 && native.flip.mode==1);
        // Query the shared journal before the first actuator sample. Only a
        // live X prefix reserves Y; ordinary Y keeps its immediate behavior.
        const bool flatland_safe=admission.custom_flatland && admission.extensions.request &&
            ground_balance && admission.manual_balance_admitted &&
            native.required && native.fresh(now) && native.correlates_action(admission.balance_generations) &&
            native.flip.state==100 && native.flip.mode==1 && manual_.busy() && !triggers &&
            !authored_.busy() && !auxiliary_.busy() && !admission.external_owner &&
            !(physical.buttons&0x1330u);
        if(!(physical.buttons&0x8000u) || !flatland_safe)flatland_y_held_=false;
        constexpr std::array flatland_prefix{InputToken{InputSource::buttons,14,InputEdge::press}};
        const bool reserve_y=flatland_safe && (physical.buttons&0x8000u) &&
            (flatland_y_held_ || (admission.branch_ready &&
                input_.history().match({flatland_prefix,300,~InputConsumption::manual},now)));
        flatland_y_accepted_=flatland_y_held_;
        auto manual_buttons = static_cast<std::uint16_t>(physical.buttons & (ground_balance ? ~0x6000u : 0xffffu));
        if(reserve_y)manual_buttons&=static_cast<std::uint16_t>(~0x8000u);
        // During the acknowledged handoff the client still publishes the old
        // episode type. The new actuator waits for successor admission, not
        // that old presentation type (which would cancel it as opposite input).
        const auto actuator_pose = revert_link_.issued && native.required && native.fresh(now) &&
            native.flip.state==100 && native.flip.mode==1 ?
            (admission.pose==(revert_link_.direction<0?SkatePose::manual:SkatePose::nose_manual) ?
                (revert_link_.direction<0?SkatePose::manual:SkatePose::nose_manual) : SkatePose::riding) : admission.pose;
        const bool manual_was_active = manual_.busy();
        // Trigger ownership is resolved by the shared journal below. Defer
        // its conflict until the final sample so a same-poll vert claim cannot
        // destroy an already prepared Manual before it can be recognized.
        auto manual = manual_.sample(now, true, manual_safe(), actuator_pose,
            authored_.busy() || (auxiliary_.busy() && !manual_revert_owner()) || admission.external_owner,
            manual_buttons, admission.manual_balance_admitted,manual_trigger_only,admission.manual_contact_only,held_air_manual(),manual_flight_continues(),manual_revert_owner());
        const bool reset_manual = manual_was_active && !manual_.busy() && manual_.hard_reset();
        const bool manual_contact = admission.pose == SkatePose::manual || admission.pose == SkatePose::nose_manual;
        // Landing preparation can establish native balance before the queued
        // Manual adapter acquires its stick. Publishing that matching balance
        // must not cancel its own successor as an unrelated balance-context
        // gesture. Only this verified101->100 reservation may bridge admission.
        const bool awaiting_admission = manual_contact &&
            (!admission.manual_balance_admitted || prepared_landing_balance(landing_manual_request,admission)) && !manual_.busy() &&
            input_.pending_manual().action != InputAction::none;
        const InputContext context = admission.offboard ? InputContext::foot : admission.observed_lip ? InputContext::lip : admission.pose == SkatePose::air ? InputContext::air :
            manual_contact && !awaiting_admission ? InputContext::balance :
            admission.pose == SkatePose::grind ? InputContext::rail : InputContext::ground;
        const bool action_enabled = !admission.offboard && admission.action_mode != ActionExperiment::off;
        if (!admission.action_fresh || !action_enabled) auxiliary_.cancel();
        // Retire prior auxiliary state before admitting this poll's commands.
        // This output is not delivered; the normal sample below still applies
        // all current input ownership and native context guards.
        const ActionContext prior_action_context{admission.action_mode != ActionExperiment::observe,
            admission.action_fresh, context == InputContext::air, context == InputContext::ground ||
            (auxiliary_.busy() && !grab_actor_ && revert_context(admission,now)),
            admission.inspected_stance, admission.external_owner, verified_manual(admission,now)};
        (void) auxiliary_.sample(now,prior_action_context);
        output.action.consume_buttons = action_enabled && admission.action_fresh &&
            (admission.action_mode == ActionExperiment::grabs ||
             (admission.action_mode == ActionExperiment::classic && context == InputContext::air)) ? 0x2000 : 0;
        output.action.consume_rt = action_enabled && ((revert_trigger_owned_ && revert_context(admission,now)) || admission.action_fresh) &&
            (admission.action_mode == ActionExperiment::classic || admission.action_mode == ActionExperiment::revert_frontside ||
             admission.action_mode == ActionExperiment::revert_backside);
        // Ground auxiliary input is RT; its table uses the same experiment
        // permission as physical RT masking, without enabling a hidden actor.
        InputEnvironment environment{context, true, admission.external_owner, admission.nollie,
            admission.custom_flatland ? admission.custom_flatland_branch : admission.observed_balance_branch ? admission.observed_balance_branch : admission.pose == SkatePose::nose_manual ? 13u : 0u,
            admission.manual_safe && !admission.external_owner,
            admission.manual_prepare && !admission.external_owner, manual_.busy() || reset_manual,
            action_enabled && admission.action_fresh && (context != InputContext::ground || output.action.consume_rt),
            admission.may_start && !admission.offboard,
            admission.pose == SkatePose::riding || admission.pose == SkatePose::air || manual_.busy() || awaiting_admission,
            admission.action_mode == ActionExperiment::grabs, admission.input_policy, admission.branch_ready && admission.manual_balance_admitted, admission.rail, admission.surface,
            admission.named_grab_bindings || admission.action_mode == ActionExperiment::grabs, admission.balance_controls,
            admission.may_toggle_board && !board_active_, admission.board_binding, native};
        environment.native_pop_transition=admission.normal_flip.submit!=nullptr;
        environment.named_grabs=environment.named_grabs || admission.normal_grab.submit!=nullptr;
        environment.native_grab_transition=admission.normal_grab.submit!=nullptr;
        environment.native_grab_context=admission.normal_grab.context;
        environment.native_grab_continues=admission.normal_grab.continues;
        environment.native_held_flip=admission.held_flip.available;
        environment.selected_grab=admission.normal_grab.selected;
        environment.native_fingerflips=admission.normal_grab.fingerflip!=nullptr;
        environment.triggers=admission.triggers;
        environment.blocked_triggers=flatland_triggers?3u:0u;
        environment.manual_launch=admission.pose==SkatePose::manual || admission.pose==SkatePose::nose_manual;
        environment.manual_pivot_admitted=verified_manual(admission,now);
        if(context==InputContext::balance && manual.owns_stick && manual_.established_balance() &&
           admission.action_mode==ActionExperiment::classic && !flatland_triggers &&
           !authored_.busy() && !auxiliary_.busy() && !admission.external_owner &&
           !(physical.buttons&0x5330u) &&
           native.required && native.fresh(now) && native.flip.state==100 && native.flip.mode==1 &&
           !(native.flip.stance&0x40u)) {
            environment.manual_revert_request_at=manual_.requested_at();
            environment.manual_revert_direction=manual_.requested();
        }
        // A wall contact cannot steal a live native input lease. The collision
        // provider owns geometry; this session owns physical command admission.
        environment.surface.can_plant = environment.surface.can_plant &&
            admission.pose==SkatePose::air && admission.extensions.request &&
            admission.action_mode==ActionExperiment::classic && !admission.external_owner &&
            wallplant_controls_unowned() && !triggers && !(physical.buttons&0xe030u);
        environment.native_footplants=admission.footplant.submit && admission.footplant.controls &&
            admission.action_mode==ActionExperiment::classic && !authored_.busy() && !auxiliary_.busy() &&
            !manual_.busy() && !rail_ && !board_active_ && !triggers && !(physical.buttons&0xe3f0u);
        environment.native_ground_grabs=admission.ground_grab.submit && admission.ground_grab.controls &&
            admission.action_mode==ActionExperiment::classic && !authored_.busy() && !auxiliary_.busy() &&
            !manual_.busy() && !rail_ && !board_active_ && !triggers && !(physical.buttons&0xd370u);
        environment.takeoff_release_at=takeoff_jump_observed_ ? takeoff_release_at_ : 0;
        // A released owned setup with an independently selected native Ollie
        // may SELECT X in this poll; the actual release below still delivers
        // the pop and execution still requires genuine AIR and delivered arcs.
        if (holding_ && !(physical.buttons&classic_a) &&
            launch_context_==GestureContext::ground && native.required && native.fresh(now) &&
            !native.airborne && native.flip.valid && native.flip.id==(jump_nollie_?16:1) && native.flip.object &&
            (native.flip.state==100 || native.flip.state==103)) environment.takeoff_release_at=now;
        environment.takeoff_actor_busy=authored_.busy() || auxiliary_.busy();
        input_.poll(now, physical, environment, {this, &receive});
        output.trigger_owned=input_.owned_triggers();
        output.vert_trigger_owned=input_.owned_vert_triggers();
        // Qualify the original trigger before treating it as a competing trick
        // modifier. The same journal owns transfers and landing reservations;
        // held state alone supplies no exemption from physical cancellation.
        if(held_flip_.active() && unowned_action_triggers()) {
            (void)held_flip_.hold(now,admission.held_flip,false);
            authored_.release(admission.tick);output.held_input_released=true;
            output.held_actor_acknowledged=held_flip_.acknowledged();
        }
        if(suspended_setup_.action!=InputAction::none) {
            const auto& before=suspended_native_;
            // Withdrawing authored RS does not synchronously retire the native
            // crouch. Retain only that observed selection under the original A;
            // a supported setup can resume after actual native idle returns.
            const bool observed_crouch=before.flip.state==103 && before.flip.valid && before.flip.object &&
                (before.flip.id==1 || before.flip.id==16);
            const bool retiring_crouch=observed_crouch && native.flip.state==103 && native.flip.valid &&
                native.flip.id==before.flip.id &&
                native.flip.mode==before.flip.mode && native.generations.action==before.generations.action;
            // The physics producer increments both generations for103 ->100.
            // Require the actual wheel bits too: a concurrent support change
            // would otherwise have the same generation increments.
            const bool crouch_retired=observed_crouch && native.flip.state==100 && native.flip.valid &&
                (native.flip.id==before.flip.id || native.flip.id==-1) &&
                native.physics_step>before.physics_step && native.follows(before) &&
                native.air_episode()==before.air_episode() &&
                native.generations.contact>before.generations.contact &&
                native.generations.contact-before.generations.contact==1 &&
                native.generations.action>before.generations.action &&
                native.generations.action-before.generations.action==1 &&
                native.flip.mode_generation && before.flip.mode_generation &&
                native.flip.mode_generation>=before.flip.mode_generation &&
                native.flip.mode_generation-before.flip.mode_generation==(native.flip.mode!=before.flip.mode?1u:0u) &&
                native.contacts_known && before.contacts_known && native.contacts==before.contacts;
            const bool current=(physical.buttons&classic_a) && physical.rt<=30 && !admission.offboard &&
                !admission.external_owner && !authored_.busy() && !auxiliary_.busy() && !manual_.busy() &&
                admission.pose==SkatePose::riding && admission.launch==suspended_launch_ &&
                native.required && native.fresh(now) && !native.airborne && !native.rail_family &&
                native.generations.owner==before.generations.owner &&
                (native.generations.contact==before.generations.contact || crouch_retired) &&
                native.flip.object==before.flip.object && native.flip.stance==before.flip.stance &&
                ((native.flip.state==100 && (before.flip.state==100 || crouch_retired)) || retiring_crouch) &&
                native.flip.mode<=1;
            if(!current)suspended_setup_={};
            else {
                if(crouch_retired)suspended_native_=native;
                const auto selected=input_.selected_ground_setup();
                if(native.flip.state==100 && (selected==SetupStance::normal || selected==SetupStance::nollie)) {
                    auto request=suspended_setup_;suspended_setup_={};
                    request.setup=selected;request.nollie=selected==SetupStance::nollie;
                    // Resume the original held A; no new physical edge.
                    if(receive(this,request)==InputDisposition::started)input_.acknowledge_setup();
                }
            }
        }
        if(native.required && holding_ && (physical.buttons&classic_a) && !jump_manual_) {
            const auto selected=input_.selected_setup(true);
            if(selected==SetupStance::pressure || (selected!=SetupStance::unknown &&
               (selected==SetupStance::nollie)!=jump_nollie_ && !retarget_crouch(selected==SetupStance::nollie))) {
                if(selected==SetupStance::pressure && admission.pose==SkatePose::riding) {
                    suspended_setup_=held_setup_request_;suspended_native_=native;suspended_launch_=admission.launch;
                }
                authored_.cancel();holding_=false;output.unsupported=true;
            }
        }
        if(action_enabled && admission.action_fresh && admission.action_mode==ActionExperiment::classic &&
            context==InputContext::air && admission.normal_grab.submit && input_.owns_grab_modifier())
            output.action.consume_buttons|=0x0080u;
        if(action_enabled && admission.action_fresh && admission.action_mode==ActionExperiment::classic &&
            (context==InputContext::air || (admission.normal_flip.submit && takeoff_release_at_ &&
                now>=takeoff_release_at_ && now-takeoff_release_at_<InputTiming::direction_ms)) && input_.owns_flip_modifier())
            output.action.consume_buttons|=0x0080u;
        flatland_y_held_=reserve_y && flatland_y_accepted_;
        // A rejected adapter cannot keep the provisional reservation. No new
        // pending queue or replay of an expired first button is introduced.
        if(reserve_y && !flatland_y_held_)manual_buttons|=physical.buttons&0x8000u;
        if(ground_grab_) {
            const auto control=admission.ground_grab.controls(admission.ground_grab.context,(physical.buttons&0x2000u)!=0);
            ground_grab_=control.owned;
            if(control.owned)apply_ground_grab(output,control);
            current_=nullptr;return output;
        }
        if (footplant_) {
            const auto control=admission.footplant.controls(admission.footplant.context);
            footplant_=control.owned;
            if (control.owned) apply_footplant(output,control);
            current_=nullptr;return output;
        }
        if (reset_manual) input_.reset_manual_continuity();
        // A released A ends native setup even when another request superseded
        // recognition in this poll. No new edge or jump is synthesized here.
        if (holding_ && !(physical.buttons & classic_a)) {
            output.jump = {true,true,jump_nollie_,launch_context_ == GestureContext::from_grind,jump_pressed_at_,now,jump_launch_};
            authored_.release(admission.tick); holding_ = false; input_.acknowledge_jump_release();
        }
        if (output.jump.released && output.jump.setup_admitted && !output.jump.from_rail &&
            native.required && native.fresh(now) && native.flip.valid && (native.flip.id==(jump_nollie_?16:1) || native.flip.id==-1) && native.flip.object &&
            !native.airborne && (native.flip.state==100 || native.flip.state==103)) {
            takeoff_release_at_=output.jump.released_at; takeoff_native_=native;takeoff_jump_observed_=native.flip.jump();takeoff_from_rail_=false;
        }
        if (output.jump.released && output.jump.setup_admitted && output.jump.from_rail && !output.jump.nollie &&
            output.jump.launch.rail_input() && admission.normal_flip.submit && rail_pop_input_continues(native,now) &&
            native.flip.valid && native.flip.object) {
            takeoff_release_at_=output.jump.released_at;takeoff_native_=native;
            takeoff_jump_observed_=rail_pop_jump(native.flip.id);takeoff_from_rail_=true;rail_release_.reset();
            if(retired_rail_y_.held)retired_rail_y_.release=output.jump.released_at;
        }
        const auto authored = authored_.sample(admission.tick, now);
        if (authored.owns_stick) {
            output.right_x = authored.x; output.right_y = authored.y; output.phase = 1;
            output.authored_playback = true;
        }
        const bool manual_setup_context=ground_balance && manual_.established_balance();
        const bool manual_trigger_conflict=(triggers && !(output.vert_trigger_owned&2u)) ||
            (physical.lt>30 && !(output.vert_trigger_owned&1u) && !flatland_triggers && !manual_setup_context);
        const bool manual_conflict=authored_.busy() || auxiliary_.busy() || admission.external_owner || manual_trigger_conflict;
        manual = manual_.sample(now, true, manual_safe(), actuator_pose,
            authored_.busy() || (auxiliary_.busy() && !manual_revert_owner()) || admission.external_owner ||
            (manual_trigger_conflict && !manual_revert_owner()), manual_buttons, admission.manual_balance_admitted,manual_trigger_only,admission.manual_contact_only,held_air_manual(),manual_flight_continues(),manual_revert_owner());
        if (manual.owns_stick) {
            output.right_x = 0;
            output.right_y = manual.y;
            output.phase = 1;
        }
        const auto& diagnostic = input_.diagnostic();
        output.suppress_reverse = !manual_.busy() && diagnostic.suppress_reverse;
        // During AIR preparation/first landing the held final direction is a
        // command modifier owned by the delivered RS actor. Do not also send
        // native LY (Down selects the ordinary ground reverse/revert path).
        // Actual confirmed balance retains its existing correction writer.
        if (manual.owns_stick && manual_.from_air() && (!manual.confirmed || !admission.manual_balance_admitted) &&
            manual_direction_held(manual_.requested()))
            output.suppress_reverse=true;
        output.manual = {diagnostic.stick, diagnostic.pad,
            diagnostic.stick_first, diagnostic.pad_first, manual_.requested(), diagnostic.stick_at,
            diagnostic.pad_at, manual_.requested_at(),
            !admission.manual_safe && !admission.manual_prepare ? 4u : manual_conflict ? 2u : 0u,
            admission.manual_safe, admission.manual_prepare, manual.owns_stick, manual.confirmed,
            manual_.recognized_at(), manual_.from_air(),manual_.recognition_id(),manual_.held_air()};
        output.manual.air_episode_owned=manual_.air_episode_owned();
        if(revert_link_.issued && manual.owns_stick && manual_.requested()==revert_link_.direction)
            output.manual.revert={revert_link_.owner,revert_link_.step,revert_link_.contact,
                revert_link_.confirmed_at,revert_link_.stance};
        output.manual.release_requested=manual_was_active && !manual.owns_stick && manual_.hard_reset() &&
            ((manual_buttons&0x0030u) || (manual_buttons&3u)==3u || (manual_buttons&12u)==12u);
        bool busy = authored_.busy() || manual_.busy() || input_.pending_stick() || extension_started_;
        if (rail_ && !export_rail_ && !busy && !triggers && !auxiliary_.busy() &&
            (context == InputContext::air || context == InputContext::rail)) {
            output.right_x = 0;
            output.right_y = rail_direction_ == TrickDirection::up ? 20000 : rail_direction_ == TrickDirection::down ? -20000 : 0;
            output.phase = 1; busy = true;
        }
        ActionContext action_context{admission.action_mode != ActionExperiment::observe, admission.action_fresh,
            context == InputContext::air, context == InputContext::ground ||
            (auxiliary_.busy() && !grab_actor_ && revert_context(admission,now)), admission.inspected_stance,
            authored_.busy() || input_.pending_stick() || extension_started_ ||
            (manual_.busy() && !manual_revert_owner()) || board_active_ || admission.external_owner || (physical.buttons & (0x5000u | 0x0300u | 0x0010u)) != 0,
            verified_manual(admission,now)};
        if (grab_hold_button_ && !(physical.buttons & grab_hold_button_)) { auxiliary_.release_grab(now); grab_hold_button_ = 0; }
        if (grab_actor_ ? !admission.inspected_stance : !revert_context(admission,now)) auxiliary_.cancel();
        output.action.pad = auxiliary_.sample(now, action_context);
        if(manual_revert_owner() && manual.owns_stick)output.action.pad.owns_right_stick=false;
        const auto pending_manual=input_.pending_manual();
        const int pending_manual_direction=pending_manual.action==InputAction::manual?-1:
            pending_manual.action==InputAction::nose_manual?1:0;
        // P24's recognized Manual waited for state100, then needed264ms to
        // acquire support. Deliver its partial RS preparation during its own
        // original landing Revert instead. Keep the queued recognition and
        // native100/balance admission unchanged; this is not a Manual result.
        // The auxiliary retains LS until its normal end. Afterward only neutral
        // LS is reserved so the consumed direction cannot extend the slide.
        if(landing_manual_ready_ && pending_manual_direction &&
           pending_manual.context==InputContext::ground &&
           pending_manual.recognized_at>landing_manual_.started_at() && pending_manual.recognized_at<=now &&
           (pending_manual.unbounded || (pending_manual.inclusive_deadline ? now<=pending_manual.deadline : now<pending_manual.deadline)) &&
           !manual_.busy() && !authored_.busy() && !input_.pending_stick() &&
           !board_active_ && !holding_ && !rail_ && !grab_actor_ && !extension_started_ &&
           !admission.external_owner && !unowned_action_triggers() &&
           !(physical.buttons&0xf330u)) {
            output.action.pad.owns_right_stick=true;
            output.action.pad.right_x=0;
            output.action.pad.right_y=static_cast<std::int16_t>(pending_manual_direction*20000);
            if(!output.action.pad.owns_left_stick) {
                output.action.pad.owns_left_stick=true;
                output.action.pad.left_x=output.action.pad.left_y=0;
            }
            busy=true;
        }
        // P16 recognized a diagonal Manual during landing Revert. Once the
        // recipe ended, that consumed throw reached native LS for another
        // 780ms, extending the slide before RS balance could be admitted.
        // Reserve only its still-held modifier while the existing request
        // waits. Do not replace an actuator, admit balance or renew the queue.
        if(pending_manual_direction && pending_manual.context==InputContext::ground &&
           context==InputContext::ground && native.manual_ground_wait(now) &&
           !busy && !auxiliary_.busy() && !board_active_ && !holding_ && !admission.external_owner &&
           !(physical.buttons&15u) && manual_direction_held(pending_manual_direction) &&
           !output.action.pad.owns_left_stick && !output.action.pad.owns_right_stick) {
            output.action.pad.owns_left_stick=true;
            output.action.pad.left_x=output.action.pad.left_y=0;
        }
        if(pending_manual_direction && pending_manual.context==InputContext::ground &&
           context==InputContext::ground && native.manual_ground_wait(now) &&
           output.action.pad.owns_left_stick && !admission.external_owner &&
           !(physical.buttons&0xf33fu) && !unowned_action_triggers() &&
           manual_direction_held(pending_manual_direction) &&
           pending_manual.recognized_at==now &&
           landing_manual_throw_.recognized_at!=pending_manual.recognized_at)
            landing_manual_throw_={pending_manual.recognized_at,pending_manual_direction,physical_stick};
        // P37 returned the still-held entry diagonal to native steering on the
        // second state100 poll (178 packets), while RS acquired Manual support.
        // Admission consumes the same gesture; it must not resurrect its LS
        // steering component. Keep only that original footprint until release
        // or a new direction. Do not acquire balance or replace its RS writer.
        if(landing_manual_throw_.stick && manual.owns_stick &&
           manual_.recognized_at()==landing_manual_throw_.recognized_at &&
           manual_.requested()==landing_manual_throw_.direction && !manual_.from_air() &&
           !output.action.pad.owns_left_stick) {
            output.manual_entry_stick_reserved=true;
            output.action.pad.owns_left_stick=true;
            output.action.pad.left_x=output.action.pad.left_y=0;
        }
        if(!manual.owns_stick && pending_manual.action==InputAction::none)
            landing_manual_throw_.stick=0;
        // Use the original grab input producer, not a fixed-duration recipe.
        // The native lease retains taps until exact actor acknowledgment and
        // withdraws on release/exit; this never requests another pop or stick flick.
        if (admission.action_mode==ActionExperiment::classic && (admission.normal_grab.controls || admission.normal_grab.hand_inputs || admission.normal_grab.right_hand_input) &&
            context==InputContext::air && admission.action_fresh && admission.inspected_stance &&
            !busy && !board_active_ && !admission.external_owner &&
            !unowned_action_triggers() && !auxiliary_.busy()) {
            const auto controls=admission.normal_grab.controls ? admission.normal_grab.controls(admission.normal_grab.context) :
                native_grab::Control{admission.normal_grab.hand_inputs ? admission.normal_grab.hand_inputs(admission.normal_grab.context) :
                    admission.normal_grab.right_hand_input(admission.normal_grab.context)?2u:0u};
            const auto physical_control=native_grab::physical_control(controls,admission.mirror_x);
            const auto hands=physical_control.hands;
            if(hands<=3 && (hands || controls.selector())) {
                output.action.pad.owns_triggers=true;
                output.action.pad.left_trigger=(hands&1u)?255:0;
                output.action.pad.right_trigger=(hands&2u)?255:0;
                output.action.native_grab_triggers=true;
                if (controls.feet==0x1000 || controls.feet==0x2000 || controls.feet==0x4000) {
                    output.action.pad.owns_face_buttons=true;
                    output.action.pad.face_buttons=controls.feet;
                    output.action.native_grab_feet=true;
                }
                if (controls.selector() || controls.transition) {
                    output.action.pad.owns_right_stick=true;
                    output.action.pad.right_x=physical_control.x;output.action.pad.right_y=physical_control.y;
                    output.action.native_grab_selector=!controls.transition;
                }
            }
        }
        if (!auxiliary_.busy()) { grab_actor_ = false; grab_actor_episode_ = {}; }
        const auto& action = output.action.pad;
        output.action.owned = action.owns_right_stick || action.owns_left_stick || action.owns_triggers || action.owns_face_buttons;
        const bool board_permitted = admission.may_toggle_board && !busy && !output.action.owned && !triggers &&
            !admission.external_owner && !(physical.buttons & static_cast<std::uint16_t>(~board_control_));
        if (!board_permitted || (board_active_ && now - board_at_ >= BoardChord::pulse_ms)) board_active_ = false;
        const auto board = board_.poll(now, board_active_ ? BoardChord::pair : 0, true, board_permitted);
        if (!(physical.buttons & board_consumed_)) board_consumed_ = 0;
        output.buttons &= static_cast<std::uint16_t>(~board_consumed_);
        if (board.pulse) {
            output.buttons = static_cast<std::uint16_t>((output.buttons & ~board_control_) | BoardChord::native_y);
            output.phase = 3; busy = true;
        }
        const bool conflict = (physical.buttons & ~classic_x) || triggers || busy || output.action.owned || admission.external_owner;
        output.automatic_push = push_.poll(now, physical.x, physical.y, admission.speed, true,
            !admission.offboard && admission.pose == SkatePose::riding && admission.may_push && !conflict);
        if (output.automatic_push) output.buttons |= NativeGesture::x;
        output.movement_intent = push_.movement_intent();
        if (export_rail_ && (rail_ || rail_released)) {
            output.rail = {rail_request_,rail_,busy || triggers || auxiliary_.busy() || board.pulse || admission.external_owner,output.action.pad};
            output.rail.occupied.owns_right_stick = output.rail.occupied.owns_right_stick || busy || admission.external_owner;
        }
        if (context != InputContext::ground || admission.pose != SkatePose::riding || admission.offboard ||
            admission.observed_lip || busy || output.action.owned || board.pulse || board_active_ ||
            admission.external_owner || triggers || holding_ || (physical.buttons & classic_a) || !native.required || !native.fresh(now) ||
            !native.correlates_action(ground_turn_.generations)) ground_turn_ = {};
        output.ground_turn = ground_turn_;
        output.command_busy = busy || output.action.owned || board.pulse || (export_rail_ && rail_);
        current_ = nullptr;
        return output;
    }
private:
    bool prepared_landing_balance(const InputRequest& request,const InputAdmission& admission) const noexcept {
        return landing_manual_ready_ && landing_manual_.returned() &&
            request.context==InputContext::ground && request.recognized_at>landing_manual_.started_at() &&
            ((request.action==InputAction::manual && admission.pose==SkatePose::manual) ||
             (request.action==InputAction::nose_manual && admission.pose==SkatePose::nose_manual));
    }
    static void apply_ground_grab(NativeGesture::Output& out,GroundGrabControl control) noexcept {
        out.buttons=static_cast<std::uint16_t>(out.buttons&~0xf08fu);
        out.right_x=out.right_y=0;
        out.action.consume_buttons|=0x2080u;
        out.action.pad.owns_face_buttons=true;out.action.pad.face_buttons=control.buttons;
        out.action.pad.owns_triggers=true;out.action.pad.left_trigger=control.left_trigger;
        out.action.pad.right_trigger=control.right_trigger;
        out.action.pad.owns_right_stick=true;out.action.pad.right_x=out.action.pad.right_y=0;
        out.action.owned=true;out.command_busy=true;out.ground_grab_owned=true;
    }
    static void apply_footplant(NativeGesture::Output& out,FootplantControl control) noexcept {
        out.buttons=static_cast<std::uint16_t>(out.buttons&~0xf00fu);
        out.right_x=out.right_y=0;
        out.action.pad.owns_face_buttons=true;out.action.pad.face_buttons=control.buttons;
        out.action.pad.owns_triggers=true;out.action.pad.left_trigger=control.left_trigger;
        out.action.pad.right_trigger=0;
        out.action.pad.owns_right_stick=true;out.action.pad.right_y=control.right_y;
        out.action.owned=true;out.command_busy=true;out.footplant_owned=true;
    }
    bool manual_revert_expired(std::uint64_t now) const noexcept {
        const auto& link=revert_link_;
        if(now<link.started)return true;
        if(link.confirmed_at)return now<link.confirmed_at || now-link.confirmed_at>1100;
        if(link.returned_at)return now<link.returned_at || now-link.returned_at>1100;
        // The request deadline is retired by ORIGINAL native transition entry.
        // Its ongoing state still needs fresh same-owner observations at every
        // consumer. A long native revert is not an expired manual. Only the
        // observed return starts the separate successor-acquisition deadline.
        return !link.native_started && now-link.started>1500;
    }
    static TrickDirection direction(std::int16_t code) noexcept {
        switch (code) {
        case 1: return TrickDirection::down_left; case 2: return TrickDirection::down; case 3: return TrickDirection::down_right;
        case 4: return TrickDirection::left; case 6: return TrickDirection::right;
        case 7: return TrickDirection::up_left; case 8: return TrickDirection::up; case 9: return TrickDirection::up_right;
        default: return TrickDirection::none;
        }
    }
    static InputDisposition receive(void* self, const InputRequest& request) noexcept {
        return static_cast<InputSession*>(self)->request(request);
    }
    bool native_followup_{},footplant_{},ground_grab_{};
    InputDisposition request(const InputRequest& request) noexcept {
        if (!current_) return InputDisposition::cancelled;
        auto& out = *current_;
        const auto& admission = admission_;
        const bool airborne = admission.pose == SkatePose::air;
        const auto context = admission.pose == SkatePose::grind ? GestureContext::from_grind : launch_context_;
        switch (request.action) {
        case InputAction::ground_grab:
            if(admission.pose!=SkatePose::riding || !admission.may_start || admission.external_owner ||
                busy() || !admission.ground_grab.submit || !admission.ground_grab.controls ||
                request.variant<1 || request.variant>4 || (physical_.buttons&0x2080u)!=0x2080u)
                return InputDisposition::unsupported;
            ground_grab_=admission.ground_grab.submit(admission.ground_grab.context,static_cast<GroundGrab>(request.variant));
            return ground_grab_?InputDisposition::started:InputDisposition::unsupported;
        case InputAction::board_toggle:
            if (!admission.may_toggle_board || authored_.busy() || manual_.busy() || auxiliary_.busy() ||
                admission.external_owner || physical_.lt > 30 || physical_.rt > 30 ||
                (physical_.buttons & static_cast<std::uint16_t>(~request.control))) return InputDisposition::cancelled;
            board_.reset(); board_.poll(now_,0,true,true); board_active_ = true;
            board_at_ = now_; board_control_ = board_consumed_ = request.control; return InputDisposition::started;
        case InputAction::crouch:
            if(request.setup==SetupStance::pressure) {
                // Retain only this held A intent while an unsupported setup
                // owns LT. It can return to a supported setup before release,
                // but cannot launch, synthesize an A edge or bypass admission.
                const auto& native=admission.native_context;
                if(!request.variant && admission.pose==SkatePose::riding && admission.may_start &&
                   admission.launch.ordinary_writer() && !admission.external_owner && !busy() &&
                   native.required && native.fresh(now_) && !native.airborne && !native.rail_family &&
                   native.flip.state==100 && native.flip.mode<=1) {
                    suspended_setup_=request;suspended_native_=native;suspended_launch_=admission.launch;
                }
                out.unsupported=true;return InputDisposition::unsupported;
            }
            if (request.variant) {
                if (admission.pose!=SkatePose::riding || !admission.may_start || admission.nollie ||
                    busy() || !admission.footplant.submit || !admission.footplant.controls ||
                    request.variant>2) return InputDisposition::unsupported;
                footplant_=admission.footplant.submit(admission.footplant.context,
                    request.variant==1?Footplant::no_comply:Footplant::boneless);
                return footplant_?InputDisposition::started:InputDisposition::unsupported;
            }
            // Lip exits require their own admitted actor and release policy.
            if (admission.observed_lip) { out.unsupported = true; return InputDisposition::unsupported; }
            if (admission.pose==SkatePose::grind && admission.native_context.required ?
                (!admission.launch.rail_input() || !rail_pop_input_ready(admission.native_context,now_)) :
                !admission.launch.ordinary_writer()) { out.unsupported = true; return InputDisposition::unsupported; }
            if (airborne || !admission.may_start || authored_.busy() || auxiliary_.busy() || manual_.busy()) return InputDisposition::cancelled;
            launch_context_ = admission.pose == SkatePose::grind ? GestureContext::from_grind : GestureContext::ground;
            holding_ = start(request.nollie ? 16 : 1, request.nollie, true, launch_context_, false);
            if (holding_) {
                held_setup_request_=request;
                // The rail pop replaces the initiating Y pressure command.
                // Retire its semantic owner as well as the adapter channel so
                // a still-held Y cannot block later AIR actions or resume the
                // old rail request. A missing recipe leaves that owner intact.
                retired_rail_y_={};
                if (launch_context_==GestureContext::from_grind) {
                    rail_=false;rail_request_={};retired_rail_y_.held=(physical_.buttons&0x8000u)!=0;
                }
                jump_pressed_at_ = request.physical_pressed_at; jump_nollie_ = request.nollie; jump_launch_ = admission.launch;
                jump_manual_=admission.pose==SkatePose::manual || admission.pose==SkatePose::nose_manual;
                if(launch_context_==GestureContext::from_grind) {
                    jump_launch_.context=LaunchContext::rail;
                    rail_release_.begin(admission.native_context,jump_pressed_at_);
                } else rail_release_.reset();
                out.jump={false,false,jump_nollie_,launch_context_==GestureContext::from_grind,jump_pressed_at_,0,jump_launch_,true};
            }
            return holding_ ? InputDisposition::started : InputDisposition::unsupported;
        case InputAction::ollie_release:
            if(request.setup==SetupStance::pressure || (holding_ && request.nollie!=jump_nollie_ &&
               !retarget_crouch(request.nollie))) {
                authored_.cancel();holding_=false;out.unsupported=true;return InputDisposition::unsupported;
            }
            out.jump = {true,holding_,request.nollie,launch_context_ == GestureContext::from_grind,request.physical_pressed_at,request.physical_released_at,jump_launch_};
            if(!holding_)return InputDisposition::cancelled;
            if (holding_) authored_.release(admission.tick);
            holding_ = false; return InputDisposition::started;
        case InputAction::flip: {
            if(request.setup==SetupStance::pressure && request.selection.table!=InputAirTableKind::pressure) {
                out.unsupported=true;return InputDisposition::unsupported;
            }
            if(request.form==InputForm::grab_transition) {
                if(!airborne || !admission.normal_grab.fingerflip || !admission.native_context.fresh(now_) ||
                    !admission.native_context.airborne || request.nollie || admission.nollie ||
                    admission.action_mode!=ActionExperiment::classic || admission.external_owner ||
                    authored_.busy() || manual_.busy() || auxiliary_.busy() || rail_ || board_active_ ||
                    unowned_action_triggers() || (physical_.buttons&0x9370u) ||
                    !(physical_.buttons&0x2000u))return InputDisposition::cancelled;
                for(const auto& gesture:admission.catalog) {
                    if(gesture.native_id!=request.variant || gesture.nollie || gesture.context!=GestureContext::ground ||
                        gesture.air_steps.empty())continue;
                    return admission.normal_grab.fingerflip(admission.normal_grab.context,request.variant,
                        gesture.air_steps,admission.tick,admission.mirror_x)?InputDisposition::started:InputDisposition::cancelled;
                }
                return InputDisposition::unsupported;
            }
            if (!airborne) return request.pop_release_at ? InputDisposition::waiting : InputDisposition::cancelled;
            if (admission.native_context.required && (!admission.native_context.airborne || !admission.native_context.airborne_episode)) {
                out.unsupported = true; return InputDisposition::unsupported;
            }
            if (request.form==InputForm::held_repeat) {
                const auto id=static_cast<int>(held_flip_base(request.air.trick));
                if(request.presses==3) {
                    // Extend the already delivered held gesture, never replay
                    // the one-shot base bridge or begin another native actor.
                    const bool same_flight=air_action_ && held_flip_used_ &&
                        air_followup_id_==id && launch_context_==GestureContext::ground &&
                        admission.native_context.required && admission.native_context.fresh(now_) &&
                        admission.native_context.air_episode()==air_actor_episode_ &&
                        held_flip_continues(held_flip_lineage_,admission.native_context,now_,id) &&
                        admission.native_context.flip.valid && !admission.external_owner &&
                        admission.action_mode==ActionExperiment::classic && !request.nollie &&
                        !unowned_action_triggers() && !(physical_.buttons&0xb030u) &&
                        !manual_.busy() && !auxiliary_.busy() && authored_.busy();
                    if((request.air.trick!=ArcadeTrick::triple_kickflip && request.air.trick!=ArcadeTrick::triple_heelflip) ||
                        (request.direction!=0 && request.direction!=4 && request.direction!=6) || !held_request_sequence_ ||
                        request.parent_input_sequence!=held_request_sequence_ || request.input_sequence<=held_request_sequence_ ||
                        request.physical_pressed_at<=held_request_pressed_at_ || request.physical_pressed_at>now_ ||
                        !held_flip_.extend(now_,id,admission.held_flip,same_flight)) return InputDisposition::cancelled;
                    out.held_flip_request=id;
                    return InputDisposition::started;
                }
                // The native Prepare window consumes a gesture already in
                // progress. Starting our multi-frame flick inside it missed
                // HeldTrick admission in the 200ms hardware repeat and caused
                // an uncaught rotation. Keep early prepared repeats; a new
                // request after this window opens leaves the single intact.
                if (!id || request.presses!=2 || request.nollie || held_flip_used_ || held_prepare_seen_ ||
                    held_prepare_retired_ || !air_action_ ||
                    air_followup_id_!=id || launch_context_!=GestureContext::ground ||
                    !admission.native_context.required || !admission.native_context.fresh(now_) ||
                    admission.native_context.air_episode()!=air_actor_episode_ || admission.external_owner ||
                    admission.action_mode!=ActionExperiment::classic || unowned_action_triggers() ||
                    (physical_.buttons&0xb030u) || manual_.busy() || auxiliary_.busy()) return InputDisposition::cancelled;
                if (authored_.busy() || !admission.held_flip.fresh(now_) ||
                    admission.held_flip.id!=id) return InputDisposition::waiting;
                // The animation bridge preserves the physics Ollie selection.
                // CurrentFlipTrick above proves the actual native flip; requiring
                // the physics selector to change rejects the working bridge.
                if (!admission.native_context.flip.valid ||
                    admission.held_flip.holding || admission.held_flip.extra_rotations!=0) return InputDisposition::cancelled;
                for (const auto& gesture:admission.catalog) {
                    if (gesture.native_id!=id || gesture.nollie || gesture.context!=GestureContext::ground ||
                        gesture.held_air_steps.empty()) continue;
                    if (!held_flip_.start(now_,id,admission.held_flip)) return InputDisposition::cancelled;
                    // The bridge has normally delivered neutral RS throughout
                    // the first flip. Reuse the existing measured neutral proof
                    // to avoid spending its short native hold window resetting
                    // a stick that was already neutral.
                    const auto& steps=admission.neutral_ready?gesture.ready_air_steps:gesture.held_air_steps;
                    if (!authored_.start_endpoint_hold(steps,admission.tick,admission.mirror_x)) {
                        held_flip_.cancel();return InputDisposition::unsupported;
                    }
                    held_flip_used_=true;
                    held_request_sequence_=request.input_sequence;held_request_pressed_at_=request.physical_pressed_at;
                    out.held_flip_request=id;
                    return InputDisposition::started;
                }
                out.unsupported=true;return InputDisposition::unsupported;
            }
            // A released, independently observed Ollie may hand its
            // completed RS flick to another native gesture during ascent. The
            // selection ID describes the current trick, not a pad-input lock.
            // Keep generic/late requests on their existing idle readiness gate.
            const bool own_ollie = released_ollie_ready();
            if (own_ollie && (takeoff_from_rail_ || jump_nollie_) && !admission.normal_flip.submit) {
                out.unsupported=true; return InputDisposition::unsupported;
            }
            // Recognition already selected this request from the physical X
            // edge. Retire only this released pop's delivered actuator, never
            // a held setup or an airborne flip. Native AIR/Ollie continuity is
            // independent proof; the launch ticket and trajectory are untouched.
            if (own_ollie && !air_action_ && !auxiliary_.busy())
                authored_.handoff_delivered_pop(admission.tick,now_);
            if ((!admission.flip_ready && !own_ollie) || authored_.busy() || auxiliary_.busy()) return InputDisposition::waiting;
            if (request.form != InputForm::ordinary && request.form != InputForm::neutral_release && request.form != InputForm::neutral_press) return request_extension(request);
            {
                if ((request.form == InputForm::neutral_release || request.form == InputForm::neutral_press) &&
                    (request.direction || request.presses != 1 || request.air.family != TrickFamily::flip ||
                     request.air.trick != ArcadeTrick::kickflip || request.air.predicate != AirInputPredicate::face)) {
                    out.unsupported = true; return InputDisposition::unsupported;
                }
                if(request.modifier && (request.modifier!=1 || request.form!=InputForm::ordinary || request.presses!=1))
                    return InputDisposition::unsupported;
                const auto selected=request.modifier==1?extended_flip_binding(request.direction):
                    (request.form == InputForm::neutral_release || request.form == InputForm::neutral_press) ? neutral_flip_trick() :
                    select_named_trick(TrickFamily::flip,direction(request.direction),request.presses);
                if(selected==ArcadeTrick::none)return InputDisposition::unsupported;
                if(request.air.trick!=ArcadeTrick::none && (request.air.family!=TrickFamily::flip || request.air.trick!=selected)){
                    out.unsupported=true;return InputDisposition::unsupported;
                }
                const auto id = native_flip_id(selected,request.nollie);
                if (own_ollie && admission.normal_flip.submit) {
                    if (!admission.normal_flip.submit(admission.normal_flip.context,id)) return InputDisposition::waiting;
                    out.native_flip_request=id;native_followup_=true;
                    air_action_=true;air_actor_episode_=admission.native_context.air_episode();air_followup_id_=id;
                    held_flip_lineage_=admission.native_context;
                    held_prepare_seen_=held_prepare_retired_=false;
                    return InputDisposition::started;
                }
                native_followup_=false;
                air_action_ = start(id, request.nollie, false, context, true);
                if (air_action_) {
                    air_actor_episode_ = admission.native_context.air_episode(); air_followup_id_=id;held_flip_lineage_=admission.native_context;
                    held_prepare_seen_=held_prepare_retired_=false;
                }
                return air_action_ ? InputDisposition::started : InputDisposition::unsupported;
            }
        }
        case InputAction::manual: case InputAction::nose_manual:
            if (admission.external_owner || unowned_action_triggers() ||
                (physical_.buttons & 0xf030u) || (physical_.buttons & 0x0300u) == 0x0300u) return InputDisposition::cancelled;
            if (request.context == InputContext::air && now_ - request.recognized_at > InputTiming::air_request_ms)
                return InputDisposition::expired; // Queue and native adapter share the inclusive preparation deadline.
            if (!admission.manual_safe) return admission.manual_prepare ||
                prepared_landing_balance(request,admission) ||
                (admission.pose == SkatePose::riding && admission.native_context.manual_ground_wait(now_)) ?
                InputDisposition::waiting : InputDisposition::cancelled;
            if (authored_.busy() || auxiliary_.busy()) return InputDisposition::waiting;
            manual_air_episode_ = admission.native_context.air_episode();
            return manual_.request(now_, request.action == InputAction::manual ? -1 : 1, airborne, admission.manual_safe,
                request.context == InputContext::air, request.recognized_at,
                request.recognition ? request.recognition->sequence : 0,
                held_air_manual(request.action == InputAction::manual ? -1 : 1),
                airborne && manual_flight_continues())
                ? InputDisposition::started : InputDisposition::cancelled;
        case InputAction::rail_request:
            if (admission.observed_lip) { out.unsupported = true; return InputDisposition::unsupported; }
            if (!(physical_.buttons & 0x8000u)) return InputDisposition::cancelled;
            rail_direction_ = direction(request.direction);
            if (rail_direction_ != TrickDirection::none && rail_direction_ != TrickDirection::up && rail_direction_ != TrickDirection::down) {
                out.unsupported = true; return InputDisposition::unsupported;
            }
            rail_ = true; rail_request_ = request; return InputDisposition::started;
        case InputAction::switch_stance:
            if(request.trigger.owner!=TriggerOwner::switch_stance || admission.pose!=SkatePose::riding ||
               admission.external_owner || busy() || holding_)return InputDisposition::cancelled;
            if(!admission.stance_change.request)return InputDisposition::unsupported;
            return admission.stance_change.request(admission.stance_change.state,request);
        case InputAction::grab: case InputAction::revert: case InputAction::manual_pivot:
            if(current_->flatland_triggers_owned)return InputDisposition::cancelled;
            return request_auxiliary(request);
        case InputAction::rail_select: case InputAction::rail_change: case InputAction::lip_select: case InputAction::lip_change:
            if (!admission.rail.fresh) return request.action == InputAction::rail_select &&
                (admission.pose == SkatePose::riding || admission.pose == SkatePose::air) ? InputDisposition::waiting : InputDisposition::cancelled;
            if ((request.action != InputAction::rail_select || request.rail_generation != 0) &&
                request.rail_generation != admission.rail.generation) return InputDisposition::cancelled;
            if (request.action == InputAction::lip_select && admission.rail.phase == InputRailPhase::lip_selection) {
                if (admission.rail.gameframe < admission.rail.selection_frame) return InputDisposition::cancelled;
                if (admission.rail.gameframe - admission.rail.selection_frame < 2) return InputDisposition::waiting;
            }
            if (!admission.rail.ready || !admission.rail.geometry_known) return InputDisposition::waiting;
            return request_extension(request);
        case InputAction::wall_command: case InputAction::transfer_command:
            if (!admission.surface.fresh || request.surface_generation != admission.surface.generation) return InputDisposition::cancelled;
            if (request.action == InputAction::wall_command && !(request.variant == 1 ? admission.surface.can_plant : admission.surface.can_push)) return InputDisposition::cancelled;
            if (request.action == InputAction::wall_command && request.variant==1 &&
                (request.context!=InputContext::air || admission.pose!=SkatePose::air ||
                 admission.external_owner || busy() || holding_ || physical_.lt>30 || physical_.rt>30 ||
                 !(physical_.buttons&classic_a) || (physical_.buttons&0xe030u))) return InputDisposition::cancelled;
            if (request.action == InputAction::transfer_command && !admission.surface.can_transfer) return InputDisposition::cancelled;
            return request_extension(request);
        case InputAction::balance_branch_one: case InputAction::balance_branch_two: case InputAction::balance_variant: case InputAction::balance_return: {
            const auto origin = admission.custom_flatland ? admission.custom_flatland_branch : admission.observed_balance_branch ? admission.observed_balance_branch :
                admission.pose == SkatePose::nose_manual ? 13u : 0u;
            if (!admission.manual_balance_admitted || !admission.branch_ready || origin != request.balance_origin)
                return InputDisposition::cancelled;
            if(admission.custom_flatland && !manual_.busy())return InputDisposition::cancelled;
            const auto result=request_extension(request);
            if(admission.custom_flatland && result==InputDisposition::started &&
                (request.variant==2 || request.variant==0))flatland_y_accepted_=true;
            return result;
        }
        case InputAction::lip_request:
            return request_extension(request);
        case InputAction::ground_turn: {
            if (request.variant != 1 || request.context != InputContext::ground ||
                admission.pose != SkatePose::riding || admission.offboard || admission.observed_lip ||
                admission.external_owner || authored_.busy() || manual_.busy() || auxiliary_.busy() || board_active_ ||
                holding_ || (physical_.buttons & classic_a) || physical_.lt > 30 || physical_.rt > 30) return InputDisposition::cancelled;
            const auto& native=admission.native_context;
            if (!native.required || !native.fresh(now_) || native.airborne || native.rail_family ||
                now_ < request.recognized_at || now_-request.recognized_at > 150 ||
                !native.correlates_action(request.generations) || ground_turn_serial_ == UINT64_MAX) {
                out.unsupported = true;
                return InputDisposition::unsupported;
            }
            if (ground_turn_.serial && now_ >= ground_turn_.requested_at && now_-ground_turn_.requested_at < 300)
                return InputDisposition::cancelled;
            ground_turn_={++ground_turn_serial_,request.recognized_at,native.generations,native.physics_step,native.sampled_at};
            return InputDisposition::started;
        }
        default: return InputDisposition::unsupported;
        }
    }
    InputDisposition request_extension(const InputRequest& request) noexcept {
        auto result = InputDisposition::unsupported;
        if (admission_.extensions.request) result = admission_.extensions.request(admission_.extensions.state,request);
        if (result == InputDisposition::started && request.action == InputAction::rail_change) {
            rail_ = false; rail_request_ = {};
        }
        if(result==InputDisposition::started) {
            wallplant_started_input_=!extension_started_ && request.action==InputAction::wall_command &&
                request.variant==1 ? request.input_sequence : 0;
            // A physical transfer owns trajectory, not the trick's pad lease.
            // It must not suppress an already held native grab/flip producer.
            if(request.action!=InputAction::transfer_command)extension_started_=true;
        }
        current_->unsupported = result == InputDisposition::unsupported;
        return result;
    }
    static bool verified_manual(const InputAdmission& a,std::uint64_t now) noexcept {
        return a.manual_balance_admitted && a.branch_ready && a.native_context.required &&
            a.native_context.fresh(now) && a.native_context.correlates_action(a.balance_generations) &&
            a.native_context.flip.state==100 && a.native_context.flip.mode==1 &&
            (a.pose==SkatePose::manual || a.pose==SkatePose::nose_manual);
    }
    static bool revert_context(const InputAdmission& admission,std::uint64_t now) noexcept {
        const auto& n=admission.native_context;
        if(!n.required)return admission.inspected_stance;
        return n.fresh(now) && !n.airborne && !n.rail_family &&
            (n.flip.state==100 || n.flip.state==101 || n.flip.state==103) && n.flip.mode<=1;
    }
    bool released_ollie_ready() const noexcept {
        const auto& admission=admission_;
        return takeoff_release_at_ && takeoff_jump_observed_ &&
            admission.action_fresh && admission.native_context.fresh(now_) &&
            admission.native_context.airborne && admission.native_context.flip.valid &&
            ((takeoff_from_rail_?rail_pop_jump(admission.native_context.flip.id):admission.native_context.flip.id==(jump_nollie_?16:1)) || admission.native_context.flip.id==-1);
    }
    InputDisposition request_auxiliary(const InputRequest& request) noexcept {
        auto& out = current_->action;
        const auto& admission = admission_;
        const bool grab = request.action == InputAction::grab;
        const bool classic = admission.action_mode == ActionExperiment::classic;
        // A first grab can inherit the completed pop exactly as a flip does.
        // The playback owner still requires every nonneutral arc to be delivered.
        if (grab && released_ollie_ready() && !air_action_ && !auxiliary_.busy())
            authored_.handoff_delivered_pop(admission.tick,now_);
        if (grab) out.grab_gate = 1u |
            ((!admission.action_fresh || admission.action_mode == ActionExperiment::off) ? 2u : 0u) |
            (authored_.busy() ? 4u : 0u) | (manual_.busy() ? 8u : 0u) |
            (auxiliary_.busy() ? 16u : 0u) | (rail_ ? 32u : 0u) |
            (request.form != InputForm::ordinary ? 64u : 0u);
        if (admission.action_mode == ActionExperiment::off) return InputDisposition::cancelled;
        if(!grab) {
            if(request.action==InputAction::manual_pivot) {
                if(request.trigger.owner!=TriggerOwner::manual_pivot)return InputDisposition::cancelled;
            } else if(request.action==InputAction::revert) {
                if(request.trigger.owner!=TriggerOwner::landing_revert || !admission.triggers.qualify || manual_.busy())
                    return InputDisposition::cancelled;
                const auto qualified=admission.triggers.qualify(admission.triggers.context,request.trigger,
                    admission.native_context,now_);
                if(qualified.owner!=TriggerOwner::landing_revert)return InputDisposition::cancelled;
                if(!qualified.ready)return InputDisposition::waiting;
            } else return InputDisposition::unsupported;
        }
        if(!admission.action_fresh)return request.trigger.owner==TriggerOwner::landing_revert?
            InputDisposition::waiting:InputDisposition::cancelled;
        if(!grab && request.manual_direction) {
            // A pending Manual RT cannot become an ordinary ground revert or
            // borrow a replacement actuator after the original hold ended.
            if(!manual_.established_balance() || manual_.requested_at()!=request.manual_request_at ||
               manual_.requested()!=request.manual_direction)return InputDisposition::cancelled;
            if(!verified_manual(admission,now_))return InputDisposition::waiting;
        }
        if (authored_.busy() || (manual_.busy() && (grab || !verified_manual(admission,now_))) || auxiliary_.busy() || rail_) return InputDisposition::waiting;
        if (request.form != InputForm::ordinary) return request_extension(request);
        out.requested = true; out.request_kind = grab ? 1u : admission.action_mode == ActionExperiment::revert_backside ? 4u : 3u;
        if (grab && admission.native_context.required && (!admission.native_context.airborne || !admission.native_context.airborne_episode)) {
            current_->unsupported = true; out.result = DispatchResult::unavailable; return InputDisposition::unsupported;
        }
        ActionContext context{admission.action_mode != ActionExperiment::observe, true,
            admission.pose == SkatePose::air, admission.pose == SkatePose::riding, admission.inspected_stance,
            admission.external_owner || (physical_.buttons & (0x5000u | 0x0300u | 0x0010u)) != 0,
            verified_manual(admission,now_)};
        if (grab) {
            out.trick = classic && !request.named_binding && request.presses == 1 ? ArcadeTrick::basic_bs_grab :
                select_named_trick(TrickFamily::grab, direction(request.direction), request.presses);
            if(classic && request.modifier==1)out.trick=request.air.trick;
            if (classic && admission.normal_grab.submit) {
                // Pilot mappings are native intent ports and original actor
                // identities. A callback receipt only acknowledges queuing.
                const auto& native=admission.native_context;
                const auto* profile=native_grab::pilot(out.trick);
                const bool retired_y=retired_rail_y(now_,native,physical_.buttons,
                    admission.normal_grab.context,admission.normal_grab.continues);
                // Nollie records the completed pop; it is not a held trigger
                // or a different grab actor. Actual stance and input ownership
                // below still qualify the native producer.
                if (!profile || ((profile->control().selector() || profile->one_footer) && !admission.normal_grab.controls) ||
                    !native.required || !native.fresh(now_) || !native.correlates_action(request.generations) ||
                    !admission.inspected_stance || admission.external_owner || unowned_action_triggers() ||
                    (physical_.buttons & (classic_a | (retired_y?0u:0x8000u) | 0x0010u))) {
                    out.result=DispatchResult::unavailable;current_->unsupported=true;return InputDisposition::unsupported;
                }
                const bool held=request.control && (physical_.buttons & request.control);
                if (!admission.normal_grab.submit(admission.normal_grab.context,request,out.trick,held)) {
                    out.result=DispatchResult::busy;return InputDisposition::waiting;
                }
                if(retired_y) {
                    retired_rail_y_.grab=request.generations;retired_rail_y_.air=request.air_episode;
                }
                out.result=DispatchResult::started;return InputDisposition::started;
            }
            if (out.trick == ArcadeTrick::basic_bs_grab && request.control && !(physical_.buttons & request.control)) {
                // Recognition survives release. The native adapter must supply its
                // minimum initialization/out stage before a released tap can run.
                out.result = DispatchResult::unavailable; return InputDisposition::waiting;
            }
            out.result = classic && out.trick != ArcadeTrick::basic_bs_grab ? DispatchResult::unavailable :
                admission.action_mode == ActionExperiment::grabs || classic ? auxiliary_.request_grab(out.trick, now_, context, out.trick == ArcadeTrick::basic_bs_grab) : DispatchResult::disabled;
            if (out.result == DispatchResult::started && out.trick == ArcadeTrick::basic_bs_grab) grab_hold_button_ = request.control;
            if (out.result == DispatchResult::started) {
                grab_actor_ = true; grab_actor_episode_ = admission.native_context.air_episode();
            }
        } else {
            const bool backside = admission.action_mode == ActionExperiment::revert_backside ||
                (classic && (request.direction==1 || request.direction==4 || request.direction==7));
            out.request_kind=backside?4u:3u;
            const bool native_start = !admission.native_context.required ||
                (admission.native_context.flip.state==100 && admission.native_context.flip.mode<=1);
            out.result = !native_start || !revert_context(admission,now_) ? DispatchResult::unsafe_context :
                auxiliary_.request_revert(backside ? RevertSide::backside : RevertSide::frontside,
                    {context.verified_manual && admission.pose==SkatePose::nose_manual,
                     admission.mirror_x, false, static_cast<std::int16_t>(context.verified_manual ? (admission.pose==SkatePose::manual?-20000:20000) : 0),
                     request.trigger.owner==TriggerOwner::landing_revert}, now_, context);
            if(out.result==DispatchResult::started) revert_trigger_owned_=physical_.rt>30;
            if(out.result==DispatchResult::started && request.trigger.owner==TriggerOwner::landing_revert)
                landing_manual_.start(admission.native_context,now_);
            if(out.result==DispatchResult::started && context.verified_manual) {
                revert_link_={admission.pose==SkatePose::manual?-1:1,now_,0,
                    admission.native_context.generations.owner,admission.native_context.flip.stance&0x20u,
                    request.recognition?request.recognition->sequence:0,
                    admission.native_context.physics_step,admission.native_context.generations.contact,false};
                revert_link_.orientation=admission.native_context.orientation;
                input_.reset_manual_continuity();
            }
        }
        return out.result == DispatchResult::started ? InputDisposition::started :
            out.result == DispatchResult::busy ? InputDisposition::waiting : InputDisposition::unsupported;
    }
    bool start(std::uint8_t id, bool nollie, bool hold, GestureContext context, bool airborne) noexcept {
        if (!admission_.authored) { current_->unsupported = true; return false; }
        for (const auto& gesture : admission_.catalog) {
            if (!id || gesture.native_id != id || gesture.nollie != nollie || gesture.context != context) continue;
            const auto& steps = airborne ? (admission_.neutral_ready ? gesture.ready_air_steps : gesture.air_steps) : gesture.steps;
            if (authored_.start(steps, admission_.tick, hold, admission_.mirror_x, airborne)) {
                current_->requested_id = id; return true;
            }
        }
        current_->unsupported = true; return false;
    }
    bool retarget_crouch(bool nollie) noexcept {
        if(!holding_ || !admission_.authored || admission_.pose==SkatePose::air ||
           admission_.external_owner || auxiliary_.busy())return false;
        for(const auto& gesture:admission_.catalog) {
            if(gesture.native_id!=(nollie?16:1) || gesture.nollie!=nollie || gesture.context!=launch_context_)continue;
            AuthoredPlayback replacement;
            replacement.set_schedule(authored_.schedule());
            if(!replacement.start(gesture.steps,admission_.tick,true,admission_.mirror_x,false))continue;
            authored_=replacement;jump_nollie_=nollie;current_->requested_id=nollie?16:1;
            return true;
        }
        return false;
    }
    bool unowned_action_triggers() const noexcept {
        const auto owned=input_.owned_vert_triggers();
        return (physical_.lt>30 && !(owned&1u)) || (physical_.rt>30 && !(owned&2u));
    }
    bool manual_flight_continues() const noexcept {
        const auto& native=admission_.native_context;
        // poll() independently rejects stale samples, owner replacement and
        // regressing native generations before this session can publish input.
        if (!native.required || !native.fresh(now_) || !manual_air_episode_.number || native.rail_family ||
            (native.flip.stance&0x40u) || native.airborne_episode!=manual_air_episode_.number) return false;
        const bool same_flight=native.airborne && native.air_episode()==manual_air_episode_ &&
            (native.flip.state==200 || native.flip.state==201) && (native.flip.mode==1 || native.flip.mode==2);
        const bool first_landing=!native.airborne && native.flip.state==100 && native.flip.mode==1 &&
            native.air_departure>manual_air_episode_.departure && native.air_departure-manual_air_episode_.departure==1;
        return same_flight || first_landing;
    }
    bool manual_direction_held(int direction) const noexcept {
        if (!direction) return false;
        // Keep the admitted throw's interpretation through delivery. Requiring
        // an exact cardinal here releases a diagonal that recognition accepted
        // and lets its vertical movement select native reverse on landing.
        if (admission_.input_policy.manual_axis_projection)
            return InputEvents::manual_vertical(physical_)==direction;
        return InputEvents::normalize(physical_,now_,true,admission_.input_policy).direction==(direction<0?2:8);
    }
    bool held_air_manual(int direction=0) const noexcept {
        if (!direction) direction=manual_.requested();
        if (!direction || !manual_flight_continues()) return false;
        return manual_direction_held(direction);
    }
    struct RevertLink {int direction{};std::uint64_t started{},confirmed_at{},owner{};
        std::uint32_t stance{};std::uint64_t recognition{},step{},contact{};bool issued{};
        std::uint64_t transition_step{},observed_step{},observed_at{};
        bool native_started{};NativeOrientation orientation{};std::uint64_t returned_at{};} revert_link_;
    bool revert_trigger_owned_{};
    LandingManualPreparation landing_manual_{};
    bool landing_manual_ready_{};
    struct LandingManualThrow {std::uint64_t recognized_at{};int direction{};std::uint16_t stick{};} landing_manual_throw_;
    UnifiedInput input_{};
    AuthoredPlayback authored_{};
    HeldFlipInput held_flip_{};
    std::uint64_t held_request_sequence_{},held_request_pressed_at_{};
    bool held_flip_used_{};
    bool held_prepare_seen_{},held_prepare_retired_{};
    InputNativeContext held_flip_lineage_{};
    std::uint64_t wallplant_owner_{},wallplant_sequence_{}; // Receipt dedupe survives cancellation.
    ManualActuation manual_{};
    ActionDispatch auxiliary_{};
    AutomaticPush push_{};
    BoardChord board_{};
    bool board_active_{}, offboard_{}, export_rail_{};
    InputRequest rail_request_{};
    std::uint64_t board_at_{};
    std::uint16_t board_control_{BoardChord::pair}, board_consumed_{};
    InputBoardBinding board_binding_{};
    ActionExperiment mode_{ActionExperiment::off};
    InputPolicy policy_{InputPolicy::production()};
    InputNativeContext native_{};
    InputNativeContext takeoff_native_{};
    RailPopReleaseProof rail_release_{};
    std::uint64_t takeoff_release_at_{};
    bool takeoff_jump_observed_{}, takeoff_from_rail_{};
    struct RetiredRailY {bool held{};std::uint64_t release{};InputGenerations grab{};InputAirEpisode air{};};
    RetiredRailY retired_rail_y_{};
    InputAirEpisode air_actor_episode_{}, grab_actor_episode_{}, manual_air_episode_{};
    bool grab_actor_{};
    bool native_required_{};
    InputAdmission admission_{};
    PhysicalInputSample physical_{};
    NativeGesture::Output* current_{};
    GestureContext launch_context_{GestureContext::ground};
    LaunchDescriptor jump_launch_{};
    GroundTurnCommand ground_turn_{};
    std::uint64_t ground_turn_serial_{};
    TrickDirection rail_direction_{};
    std::uint64_t now_{}, last_{}, last_tick_{}, jump_pressed_at_{};
    bool jump_nollie_{}, jump_manual_{}, extension_started_{};
    InputRequest held_setup_request_{}, suspended_setup_{};
    InputNativeContext suspended_native_{};
    LaunchDescriptor suspended_launch_{};
    bool flatland_y_held_{}, flatland_y_accepted_{};
    std::uint64_t wallplant_started_input_{};
    std::int32_t air_followup_id_{};
    bool rail_{}, holding_{}, air_action_{}, clocked_{};
    std::uint16_t grab_hold_button_{};
};
}
