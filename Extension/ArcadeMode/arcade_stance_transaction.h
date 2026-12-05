#pragma once
#include "arcade_trigger_input.h"
#include "arcade_stance_contacts.h"
#include "Engine/Game/Skater/native_riding_publication.h"
#include "Engine/Game/Skater/native_push_frame.h"
#include "Engine/Game/Skater/native_riding_actions.h"
#include "Engine/Game/Skater/native_riding_steering.h"
#include "Engine/Game/Skater/native_animation_root_frame.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace dingosdk::arcade_mode {
enum class PreferredRidingStance { unknown,regular,goofy };
enum class RelativeRidingStance { unknown,natural,switch_stance };
enum class RidingFoot { unknown,left,right };
struct RidingStance {
    PreferredRidingStance preferred{};
    RelativeRidingStance relative{};
    bool known() const noexcept {return preferred!=PreferredRidingStance::unknown && relative!=RelativeRidingStance::unknown;}
    RidingStance opposite() const noexcept {
        return {preferred,relative==RelativeRidingStance::natural?RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
    }
    RidingFoot leading() const noexcept {
        if(!known())return RidingFoot::unknown;
        const bool left=(preferred==PreferredRidingStance::regular)==(relative==RelativeRidingStance::natural);
        return left?RidingFoot::left:RidingFoot::right;
    }
    bool operator==(const RidingStance&) const=default;
};
struct StanceTransactionOwner {
    std::uintptr_t entity{},core{},animation{},board{};
    std::uint64_t generation{};
    bool valid() const noexcept {return entity && core && animation && board && generation;}
    bool operator==(const StanceTransactionOwner&) const=default;
};
using StanceVector=std::array<float,3>;
// All vectors are world-space. Board axis and physical nose/tail identity are
// retained separately; no board-local bone order defines relative stance.
struct StancePhysicalObservation {
    StanceVector travel_velocity{},board_axis{},nose{},tail{},hips_axis_z{},left_foot{},right_foot{},board_up{},board_center{},motion_target_axis{};
    std::uint64_t physics_step{};
    bool native_support{},nose_tail_known{},rigid_body_pose_known{},board_reference_known{},motion_target_known{};
    bool operator==(const StancePhysicalObservation&) const=default;
    static bool finite(const StanceVector& v) noexcept {
        for(auto x:v)if(!std::isfinite(x))return false;
        return true;
    }
    StanceVector nose_direction() const noexcept {
        return {nose[0]-tail[0],nose[1]-tail[1],nose[2]-tail[2]};
    }
    static bool direction_known(const StanceVector& v) noexcept {
        if(!finite(v))return false;
        double length2{};for(float x:v)length2+=static_cast<double>(x)*x;
        return length2>1e-8;
    }
    bool valid() const noexcept {
        return physics_step && native_support && rigid_body_pose_known &&
            (nose_tail_known || board_reference_known) && finite(travel_velocity) && direction_known(board_axis) &&
            (!board_reference_known || (direction_known(board_up) && finite(board_center))) &&
            (!nose_tail_known || (finite(nose) && finite(tail) && direction_known(nose_direction()))) &&
            (!motion_target_known || direction_known(motion_target_axis)) &&
            direction_known(hips_axis_z) && finite(left_foot) && finite(right_foot);
    }
    // Bounded transition acceptance limits, not native provider semantics.
    // These match the physical endpoint gate: five percent speed variation and
    // cosine greater than .99 for the fixed board/travel directions.
    static double length_squared(const StanceVector& v) noexcept {
        double result{};for(float x:v)result+=static_cast<double>(x)*x;return result;
    }
    static bool aligned(const StanceVector& a,const StanceVector& b) noexcept {
        double dot{};for(unsigned i=0;i<3;++i)dot+=static_cast<double>(a[i])*b[i];
        const auto product=length_squared(a)*length_squared(b);
        return product>0 && dot>.99*std::sqrt(product);
    }
    bool same_board_direction(const StancePhysicalObservation& before) const noexcept {
        if(!valid() || !before.valid())return false;
        // Both fixed native axes detect heading reversal and inversion; the
        // longitudinal axis alone misses a roll. Their owner/source must stay
        // the same. Named nose/tail points retain an independent check when
        // that separate observation exists.
        if(board_reference_known!=before.board_reference_known || nose_tail_known!=before.nose_tail_known)return false;
        return (!board_reference_known || (aligned(board_axis,before.board_axis) && aligned(board_up,before.board_up))) &&
            (!nose_tail_known || aligned(nose_direction(),before.nose_direction()));
    }
    // Native fakie classification follows this animation/physics target. A
    // stable board and exchanged ankles do not authorize a rotated target
    // convention. Keep it separate from the skater's physical body orientation.
    bool same_motion_target(const StancePhysicalObservation& before) const noexcept {
        if(!valid() || !before.valid() || motion_target_known!=before.motion_target_known)return false;
        return !motion_target_known || aligned(motion_target_axis,before.motion_target_axis);
    }
    // Physical lead classification does not establish support or native
    // interpretation. Passive graph correlation can retain it independently.
    RidingFoot measured_leading() const noexcept {
        if(!physics_step || !rigid_body_pose_known || !finite(travel_velocity) ||
           !finite(left_foot) || !finite(right_foot))return RidingFoot::unknown;
        float speed2{},projection{};
        for(unsigned i=0;i<3;++i){speed2+=travel_velocity[i]*travel_velocity[i];projection+=(left_foot[i]-right_foot[i])*travel_velocity[i];}
        // Nearly stationary/side-by-side feet cannot establish a riding lead.
        if(!std::isfinite(speed2) || !std::isfinite(projection) || speed2<0.0625f ||
           std::abs(projection)<0.05f*std::sqrt(speed2))return RidingFoot::unknown;
        return projection>0?RidingFoot::left:RidingFoot::right;
    }
    RidingFoot leading() const noexcept {return valid()?measured_leading():RidingFoot::unknown;}
    // The fixed physical board reference supplies a deck-relative height.
    // Compare to the admitted source, not world Y or a guessed sole plane.
    // This preserves the diagnostic's measured endpoint bound; it is not a
    // force/contact detector and does not make native_support available.
    bool same_riding_height(const StancePhysicalObservation& before) const noexcept {
        if(!valid() || !before.valid() || board_reference_known!=before.board_reference_known)return false;
        if(!board_reference_known)return true;
        const auto height=[](const StanceVector& foot,const StancePhysicalObservation& pose) {
            double value{};for(unsigned i=0;i<3;++i)value+=static_cast<double>(foot[i]-pose.board_center[i])*pose.board_up[i];
            return value/std::sqrt(length_squared(pose.board_up));
        };
        const auto a=height(before.left_foot,before),b=height(before.right_foot,before);
        const auto low=(a<b?a:b)-.05,high=(a>b?a:b)+.05;
        const auto left=height(left_foot,*this),right=height(right_foot,*this);
        return std::isfinite(left) && std::isfinite(right) && left>=low && left<=high && right>=low && right<=high;
    }
    // Source-relative endpoint envelope, not deck dimensions or sole support.
    // Both feet share each axis bound: native pose reflection may reverse
    // either sign and exchange assignments without moving the physical board.
    bool same_riding_footprint(const StancePhysicalObservation& before) const noexcept {
        if(!valid() || !before.valid() || !board_reference_known || !before.board_reference_known)return false;
        using Axes=std::array<std::array<double,3>,2>;
        const auto axes=[](const StancePhysicalObservation& pose,Axes& result) {
            const auto along_length=std::sqrt(length_squared(pose.board_axis));
            const auto up_length=std::sqrt(length_squared(pose.board_up));
            std::array<double,3> up{};
            for(unsigned i=0;i<3;++i) {
                result[0][i]=pose.board_axis[i]/along_length;
                up[i]=pose.board_up[i]/up_length;
            }
            for(unsigned i=0;i<3;++i)
                result[1][i]=up[(i+1)%3]*result[0][(i+2)%3]-up[(i+2)%3]*result[0][(i+1)%3];
            double lateral_squared{};
            for(double value:result[1])lateral_squared+=value*value;
            if(!std::isfinite(lateral_squared) || lateral_squared<=1e-8)return false;
            const auto lateral_length=std::sqrt(lateral_squared);
            for(double& value:result[1])value/=lateral_length;
            return true;
        };
        Axes original{},current{};
        if(!axes(before,original) || !axes(*this,current))return false;
        const auto projection=[](const StanceVector& foot,const StancePhysicalObservation& pose,
                                 const std::array<double,3>& axis) {
            double result{};
            for(unsigned i=0;i<3;++i)result+=(static_cast<double>(foot[i])-pose.board_center[i])*axis[i];
            return std::abs(result);
        };
        for(unsigned i=0;i<2;++i) {
            const auto a=projection(before.left_foot,before,original[i]);
            const auto b=projection(before.right_foot,before,original[i]);
            const auto limit=(a>b?a:b)+.05;
            const auto left=projection(left_foot,*this,current[i]);
            const auto right=projection(right_foot,*this,current[i]);
            if(!std::isfinite(limit) || !std::isfinite(left) || !std::isfinite(right) ||
               left>limit || right>limit)return false;
        }
        return true;
    }
    bool same_travel_direction(const StancePhysicalObservation& before) const noexcept {
        if(!valid() || !before.valid())return false;
        const auto source_speed2=length_squared(before.travel_velocity);
        const auto speed2=length_squared(travel_velocity);
        return source_speed2>0 && speed2>=source_speed2*.95*.95 &&
            speed2<=source_speed2*1.05*1.05 && aligned(travel_velocity,before.travel_velocity);
    }
};
// A provider must authenticate each consumer against the resulting native
// stance. This mask is evidence, not a request to rewrite trick bindings.
enum StanceConsumer : unsigned { stance_steering=1,stance_push=2,stance_ollie=4,stance_nollie=8,
    stance_flip=16,stance_grab=32,stance_manual=64,stance_all_consumers=127 };
// Existing cleanup-physics clock, joined to this input frame by its original
// producer. It only renews native pose ownership; it grants no input authority.
struct StancePoseClock {
    std::uint64_t generation{},step{},at{};
    bool operator==(const StancePoseClock&) const=default;
};
// Neutral input routing is observable even when no downstream action has run.
// Coverage here names the authenticated push-input path only; it cannot supply
// StanceConsumer bits or qualify production gameplay.
enum class StancePushDirection { unavailable,opposed,sideways,forward };
enum class StanceRoutingCoverage { unavailable,native_push_input };
struct StancePushRoutingObservation {
    StancePushDirection direction{};
    StanceTransactionOwner owner{};
    RidingStance stance{};
    std::uint64_t physics_step{},physics_at{},profile_step{},profile_at{};
    std::uintptr_t provider{},model{},config{},view{};
    bool mirrored{},board_backwards{};
    NativeRidingPublication publication{};
    NativePushFrame push{};
    StanceRoutingCoverage coverage() const noexcept {
        return direction==StancePushDirection::unavailable?StanceRoutingCoverage::unavailable:
            StanceRoutingCoverage::native_push_input;
    }
};
struct StanceTransactionFrame {
    InputNativeContext native{};
    StanceTransactionOwner owner{};
    RidingStance stance{},interpretation{};
    StancePhysicalObservation physical{};
    unsigned verified_consumers{};
    bool stance_authoritative{},interpretation_authoritative{},ordinary_forward{},competing_action{},gameplay{},enabled{};
    // Original-step propagation readback only; does not grant consumer authority.
    std::optional<NativeRidingPublication> publication{};
    std::optional<NativePushFrame> push_frame{};
    std::optional<NativeRidingActions> actions{};
    // Optional cached inputs share native owner/step/time; no interpretation authority.
    std::optional<NativeRidingSteering> steering{};
    StancePushRoutingObservation push_routing{};
    std::optional<NativeAnimationRootFrame> animation_root_frame{};
    std::optional<StanceBoardContactObservation> board_contact{};
    StancePoseClock pose_clock{};
};
struct StanceTransactionPlan {
    TriggerPress original{};
    StanceTransactionOwner owner{};
    RidingStance source{},target{};
    StancePhysicalObservation physical_source{};
    std::uint64_t serial{},requested_at{},start_step{},deadline{};
};
struct StanceNativeOperations {
    bool request{},cancel{},restore{},animation{},commit{},support{},interpretation{};
    std::uint64_t transaction_limit_ms{},cleanup_limit_ms{};
    bool complete() const noexcept {
        return request && cancel && restore && animation && commit && support && interpretation &&
            transaction_limit_ms && transaction_limit_ms<=5000 && cleanup_limit_ms && cleanup_limit_ms<=1000;
    }
};
struct StanceNativeObservation {
    StanceTransactionOwner owner{};
    // Physics source borrowed by this native receipt, not the consumer polling step.
    std::uint64_t serial{},physics_step{},observed_at{};
    std::uintptr_t graph{},actor{};
    float animation_tick{};
    RidingStance source_snapshot{},committed_stance{};
    bool animation_active{},commit_event{},animation_exited{},cancelled{};
    // For scoped clip sampling these are historical native job receipts, not a
    // persistent controller. A different instance is admissible only after the
    // preceding one retired, within the same graph and exact source asset.
    std::uintptr_t clip_asset{};
    std::uint64_t job_serial{};
    bool instance_retired{};
    // A sampled endpoint retains a previously advanced phase; it cannot prove
    // progress or supply a new phase by initializing another scoped controller.
    bool held_sample{};
    // Exact original-physics source used at the native commitment boundary.
    // A later polling frame cannot retroactively validate a premature write.
    std::optional<StancePhysicalObservation> committed_physical{};
    bool operator==(const StanceNativeObservation&) const=default;
};
// Releasing a completed RT transaction may transfer its pose to the bounded,
// independently renewed native pose owner. That is distinct from releasing all
// native ownership, and cannot acknowledge cancellation/OFF restoration.
enum class StanceCleanup { pending,restored,native_owner_released,owned_pose_retained,source_pose_restored,unavailable };
enum class StanceStop { off,menu,owner_changed,airborne,manual_or_action,grind,bail,stale,expired,
    native_cancelled,invalid_native_evidence,premature_publication,support_lost,board_direction_changed,publication_mismatch,motion_target_changed };
enum class StanceTransactionPhase { idle,requested,animating,committed,settling,cleanup,completed,cancelled,faulted };
// One transaction uses the existing original RT record. The native port owns
// invocation, actor lifetime and restoration; unsupported operations remain off.
class StanceTransaction {
public:
    static constexpr std::uint64_t persistence_ms=50;
    template<class Port>
    bool request(const TriggerPress& trigger,const StanceTransactionFrame& frame,std::uint64_t now,Port& port) noexcept {
        if(busy() || !trigger || trigger.press.sequence<=retired_sequence_)return false;
        retired_sequence_=trigger.press.sequence;
        const auto capabilities=port.operations();
        if(!capabilities.complete() || !admit(trigger,frame,now) || serial_==std::numeric_limits<std::uint64_t>::max() ||
           now>std::numeric_limits<std::uint64_t>::max()-capabilities.transaction_limit_ms)return false;
        const StanceTransactionPlan candidate{trigger,frame.owner,frame.stance,frame.stance.opposite(),frame.physical,++serial_,now,
               frame.native.physics_step,now+capabilities.transaction_limit_ms};
        // A false return acquires no native ownership. Preserve an earlier
        // completed pose's exact plan so OFF can still restore its native owner.
        if(!port.request(candidate))return false;
        plan_=candidate;pose_retained_=false;
        capabilities_=capabilities;phase_=StanceTransactionPhase::requested;
        last_poll_=now;last_step_=frame.native.physics_step;last_sample_=frame.native.sampled_at;
        last_observation_step_=last_observation_at_=0;exit_receipt_={};
        graph_=actor_=clip_asset_=0;job_serial_=0;instance_retired_=held_sample_=false;advanced_=committed_=exited_=false;native_tick_=0;
        commit_step_=exit_step_=settled_at_=settled_step_=stable_steps_=0;
        cleanup_completion_=false;return true;
    }
    template<class Port>
    void update(const StanceTransactionFrame& frame,std::uint64_t now,Port& port) noexcept {
        if(phase_==StanceTransactionPhase::cleanup){poll_cleanup(now,port);return;}
        if(!owns_input())return;
        if(!frame.enabled){cancel(StanceStop::off,now,port);return;}
        if(!frame.gameplay){cancel(StanceStop::menu,now,port);return;}
        if(frame.owner!=plan_.owner || frame.native.generations.owner!=plan_.owner.generation){cancel(StanceStop::owner_changed,now,port);return;}
        if(frame.native.airborne){cancel(StanceStop::airborne,now,port);return;}
        if(frame.native.rail_family){cancel(StanceStop::grind,now,port);return;}
        if(frame.native.flip.state!=100){cancel(StanceStop::bail,now,port);return;}
        if(frame.competing_action){cancel(StanceStop::manual_or_action,now,port);return;}
        if(now<last_poll_ || now-last_poll_>InputTiming::native_sample_lease_ms ||
           !frame.native.required || !frame.native.fresh(now) || frame.native.physics_step<last_step_ ||
           frame.native.sampled_at<last_sample_){cancel(StanceStop::stale,now,port);return;}
        if(now>plan_.deadline || (phase_==StanceTransactionPhase::requested && now>plan_.original.deadline)) {
            cancel(StanceStop::expired,now,port);return;
        }
        last_poll_=now;
        if(frame.native.physics_step==last_step_)return; // Duplicate polls do not advance any boundary.
        last_step_=frame.native.physics_step;last_sample_=frame.native.sampled_at;
        if(!frame.physical.valid() || frame.physical.physics_step!=last_step_ ||
           !frame.physical.same_travel_direction(plan_.physical_source)){cancel(StanceStop::support_lost,now,port);return;}
        if(!frame.physical.same_board_direction(plan_.physical_source)) {
            cancel(StanceStop::board_direction_changed,now,port);return;
        }
        if(!frame.physical.same_motion_target(plan_.physical_source)) {
            cancel(StanceStop::motion_target_changed,now,port);return;
        }
        const auto observation=port.observe(plan_);
        // A previously authenticated exit is a completed fact. Its exact
        // receipt can survive the observation lease while fresh physical and
        // native-state frames prove persistence. No clock or actor is renewed.
        const bool retained_exit=exited_ && observation==exit_receipt_;
        if(observation.serial!=plan_.serial || observation.owner!=plan_.owner ||
           observation.physics_step<plan_.start_step || observation.physics_step>last_step_ ||
           observation.physics_step<last_observation_step_ || observation.observed_at<plan_.requested_at ||
           observation.observed_at<last_observation_at_ || observation.observed_at>now ||
           (!retained_exit && now-observation.observed_at>InputTiming::native_sample_lease_ms) ||
           !std::isfinite(observation.animation_tick)){cancel(StanceStop::invalid_native_evidence,now,port);return;}
        // A real animation job can precede the current physics step. Retain its
        // original source/time; polling cannot manufacture another job or lease.
        last_observation_step_=observation.physics_step;last_observation_at_=observation.observed_at;
        if(observation.cancelled){cancel(StanceStop::native_cancelled,now,port);return;}
        if(observation.animation_active) {
            const bool scoped=observation.job_serial!=0;
            const bool scoped_valid=scoped && observation.clip_asset && observation.instance_retired &&
                (!actor_ || (job_serial_ && instance_retired_ && clip_asset_==observation.clip_asset &&
                    observation.job_serial>=job_serial_ &&
                    (observation.job_serial!=job_serial_ ||
                     (observation.actor==actor_ && observation.animation_tick==native_tick_ &&
                      observation.held_sample==held_sample_))));
            const bool persistent_valid=!scoped && !observation.held_sample && !observation.clip_asset && !observation.instance_retired && !job_serial_ &&
                (!actor_ || actor_==observation.actor);
            const bool hold_valid=!observation.held_sample ||
                (scoped_valid && actor_ && advanced_ && observation.animation_tick==native_tick_);
            if(!hold_valid || !observation.graph || !observation.actor || (!scoped_valid && !persistent_valid) ||
               (actor_ && graph_!=observation.graph) || (actor_ && observation.animation_tick<native_tick_)) {
                cancel(StanceStop::invalid_native_evidence,now,port);return;
            }
            if(!observation.held_sample && actor_ && observation.animation_tick>native_tick_)advanced_=true;
            graph_=observation.graph;actor_=observation.actor;native_tick_=observation.animation_tick;
            clip_asset_=observation.clip_asset;job_serial_=observation.job_serial;instance_retired_=observation.instance_retired;
            held_sample_=observation.held_sample;
            if(phase_==StanceTransactionPhase::requested)phase_=StanceTransactionPhase::animating;
        }
        if((observation.commit_event || observation.animation_exited) &&
           (observation.clip_asset!=clip_asset_ || observation.job_serial!=job_serial_ ||
            observation.instance_retired!=instance_retired_ || observation.held_sample!=held_sample_)) {
            cancel(StanceStop::invalid_native_evidence,now,port);return;
        }
        if(observation.commit_event) {
            if(!advanced_ || !actor_ || observation.actor!=actor_ || observation.graph!=graph_ ||
               observation.source_snapshot!=plan_.source || observation.committed_stance!=plan_.target ||
               !observation.committed_physical ||
               observation.committed_physical->physics_step!=observation.physics_step ||
               observation.committed_physical->physics_step<=plan_.start_step ||
               observation.committed_physical->leading()!=plan_.target.leading() ||
               !observation.committed_physical->same_board_direction(plan_.physical_source) ||
               !observation.committed_physical->same_travel_direction(plan_.physical_source) ||
               !observation.committed_physical->same_riding_height(plan_.physical_source) ||
               !observation.committed_physical->same_riding_footprint(plan_.physical_source) ||
               !observation.committed_physical->same_motion_target(plan_.physical_source) ||
               !frame.physical.same_riding_height(plan_.physical_source) ||
               !frame.physical.same_riding_footprint(plan_.physical_source) ||
               frame.physical.leading()!=plan_.target.leading()) {
                cancel(StanceStop::invalid_native_evidence,now,port);return;
            }
            if(!committed_){committed_=true;commit_step_=last_step_;phase_=StanceTransactionPhase::committed;}
        }
        if(frame.stance_authoritative && frame.stance!=plan_.source && !committed_) {
            cancel(StanceStop::premature_publication,now,port);return;
        }
        if(observation.animation_exited) {
            if(!advanced_ || !committed_ || observation.actor!=actor_ || observation.graph!=graph_) {
                cancel(StanceStop::invalid_native_evidence,now,port);return;
            }
            if(!exited_){exited_=true;exit_receipt_=observation;exit_step_=last_step_;phase_=StanceTransactionPhase::settling;}
        }
        if(!exited_)return;
        if(last_step_<=exit_step_ || last_step_<=commit_step_)return;
        if(!frame.stance_authoritative || frame.stance!=plan_.target ||
           frame.physical.leading()!=plan_.target.leading() || !frame.physical.same_riding_height(plan_.physical_source) ||
           !frame.physical.same_riding_footprint(plan_.physical_source) ||
           !frame.push_frame || !frame.push_frame->follows(frame.physical.travel_velocity) ||
           !frame.interpretation_authoritative ||
           frame.interpretation!=plan_.target || (frame.verified_consumers&stance_all_consumers)!=stance_all_consumers) {
            cancel(StanceStop::publication_mismatch,now,port);return;
        }
        // Persistence belongs to the original physics observations. A delayed
        // consumer poll cannot add supported riding time to their interval.
        if(!stable_steps_){settled_at_=frame.native.sampled_at;settled_step_=last_step_;stable_steps_=1;return;}
        if(last_step_>settled_step_){++stable_steps_;settled_step_=last_step_;}
        if(stable_steps_>=2 && frame.native.sampled_at-settled_at_>=persistence_ms) {
            cleanup_completion_=true;start_cleanup(now,port.release(plan_));
        }
    }
    template<class Port>
    void cancel(StanceStop reason,std::uint64_t now,Port& port) noexcept {
        if(!owns_input())return;
        stop_=reason;cleanup_completion_=false;
        // Restore only this port's overrides. A native committed stance is never
        // undone by copying old bits, and a replacement owner must not be touched.
        // Carry this first clock through a delayed adapter or worker boundary.
        start_cleanup(now,port.cancel(plan_,reason,now));
    }
    // Input conflicts cancel the in-flight RT request only. OFF, menu and
    // owner withdrawal must also reach a pose retained after RT completion.
    // The port performs restoration; this does not copy old native state.
    template<class Port>
    void restore(StanceStop reason,std::uint64_t now,Port& port) noexcept {
        if(owns_input()){cancel(reason,now,port);return;}
        if(phase_==StanceTransactionPhase::cleanup && stop_!=StanceStop::off &&
           stop_!=StanceStop::menu && stop_!=StanceStop::owner_changed) {
            // Escalate the existing cancellation to full owner restoration.
            // Neither the original input nor its cleanup timeout is renewed.
            stop_=reason;cleanup_completion_=false;finish_cleanup(port.cancel(plan_,reason,cleanup_started_));return;
        }
        if(!pose_retained_)return;
        pose_retained_=false;stop_=reason;cleanup_completion_=false;
        start_cleanup(now,port.cancel(plan_,reason,now));
    }
    bool retains_pose() const noexcept {return pose_retained_;}
    bool owns_input() const noexcept {
        return phase_==StanceTransactionPhase::requested || phase_==StanceTransactionPhase::animating ||
            phase_==StanceTransactionPhase::committed || phase_==StanceTransactionPhase::settling;
    }
    bool busy() const noexcept {return owns_input() || phase_==StanceTransactionPhase::cleanup || phase_==StanceTransactionPhase::faulted;}
    StanceTransactionPhase phase() const noexcept {return phase_;}
    StanceStop stop_reason() const noexcept {return stop_;}
    const StanceTransactionPlan& plan() const noexcept {return plan_;}
private:
    static bool admit(const TriggerPress& trigger,const StanceTransactionFrame& frame,std::uint64_t now) noexcept {
        const auto& n=frame.native;
        if(trigger.owner!=TriggerOwner::switch_stance || trigger.context!=InputContext::ground ||
           trigger.press.token!=InputToken{InputSource::triggers,1,InputEdge::press} ||
           now<trigger.press.at || now>trigger.deadline || trigger.deadline<trigger.press.at ||
           trigger.deadline-trigger.press.at>TriggerJournal::context_window_ms ||
           !frame.enabled || !frame.gameplay || frame.competing_action || !frame.ordinary_forward ||
           !frame.owner.valid() || frame.owner.generation!=n.generations.owner ||
           !n.required || !n.fresh(now) || !n.flip.valid || !n.flip.object || n.flip.state!=100 || n.flip.mode>1 ||
           n.airborne || n.rail_family || !trigger.native.required || !trigger.native.fresh(trigger.press.at) ||
           trigger.native.airborne || trigger.native.rail_family || trigger.native.flip.state!=100 ||
           trigger.native.generations!=n.generations || trigger.native.flip.object!=n.flip.object ||
           trigger.native.physics_step>n.physics_step || !frame.stance_authoritative || !frame.stance.known() ||
           !frame.physical.valid() || !frame.physical.same_riding_footprint(frame.physical) ||
           frame.physical.physics_step!=n.physics_step ||
           frame.physical.leading()!=frame.stance.leading())return false;
        return !trigger.released || (trigger.release.token==InputToken{InputSource::triggers,1,InputEdge::release} &&
            trigger.release.sequence>trigger.press.sequence && trigger.release.at>=trigger.press.at && trigger.release.at<=now);
    }
    void start_cleanup(std::uint64_t now,StanceCleanup receipt) noexcept {
        phase_=StanceTransactionPhase::cleanup;cleanup_started_=cleanup_polled_=now;finish_cleanup(receipt);
    }
    void finish_cleanup(StanceCleanup receipt) noexcept {
        if(receipt==StanceCleanup::restored || receipt==StanceCleanup::native_owner_released)
            phase_=cleanup_completion_?StanceTransactionPhase::completed:StanceTransactionPhase::cancelled;
        else if(receipt==StanceCleanup::source_pose_restored) {
            // Cancellation returned to the admitted source while its existing
            // pose owner remains necessary. Keep OFF restoration reachable.
            const bool retained=!cleanup_completion_ && stop_!=StanceStop::off &&
                stop_!=StanceStop::menu && stop_!=StanceStop::owner_changed;
            pose_retained_=retained;
            phase_=retained?StanceTransactionPhase::cancelled:StanceTransactionPhase::faulted;
        }
        else if(receipt==StanceCleanup::owned_pose_retained) {
            pose_retained_=cleanup_completion_;
            phase_=cleanup_completion_?StanceTransactionPhase::completed:StanceTransactionPhase::faulted;
        }
        else if(receipt==StanceCleanup::unavailable)phase_=StanceTransactionPhase::faulted;
    }
    template<class Port> void poll_cleanup(std::uint64_t now,Port& port) noexcept {
        if(now<cleanup_polled_ || now<cleanup_started_ || now-cleanup_started_>capabilities_.cleanup_limit_ms) {
            // The animation worker may have had no callback since OFF. Deliver
            // expiry with the first cleanup time, then fault regardless of the
            // returned receipt. A late restoration cannot turn timeout into success.
            (void)port.cancel(plan_,stop_,cleanup_started_);
            phase_=StanceTransactionPhase::faulted;return;
        }
        if(now==cleanup_polled_)return;
        cleanup_polled_=now;finish_cleanup(port.poll_cleanup(plan_));
    }
    StanceTransactionPlan plan_{};
    StanceNativeObservation exit_receipt_{};
    StanceNativeOperations capabilities_{};
    StanceTransactionPhase phase_{};
    StanceStop stop_{};
    std::uint64_t serial_{},retired_sequence_{},last_poll_{},last_step_{},last_sample_{},commit_step_{},exit_step_{};
    std::uint64_t settled_at_{},settled_step_{},stable_steps_{},cleanup_started_{},cleanup_polled_{};
    std::uint64_t last_observation_step_{},last_observation_at_{};
    std::uintptr_t graph_{},actor_{},clip_asset_{};
    std::uint64_t job_serial_{};
    bool instance_retired_{},held_sample_{};
    float native_tick_{};
    bool advanced_{},committed_{},exited_{},cleanup_completion_{},pose_retained_{};
};
}
