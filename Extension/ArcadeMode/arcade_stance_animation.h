#pragma once
#include "arcade_stance_actuator.h"
#include "arcade_stance_restoration.h"

namespace dingosdk::arcade_mode {
// Animation-worker state for one existing-journal request. This is not an
// input recognizer. The enclosing port supplies original physics snapshots,
// serializes callbacks with cancellation, and owns the one composition client.
template<class Actuator=StanceNativeActuator>
class StanceAnimationTransaction {
public:
    enum class Phase { idle,requested,animating,committed,retained,restoring,handing_back,restored,failed,failed_retained };
    Actuator actuator;
private:
    StanceTransactionPlan plan_{};
    StanceTransactionFrame latest_{};
    RidingStance native_source_{};
    NoBailSkater skater_{};
    std::optional<StancePoseProfile> profile_,previous_profile_;
    std::optional<NativeStateFlowMirrorBinding> binding_;
    StanceNativeObservation observation_{};
    Phase phase_{};
    std::uint64_t level_{},graph_job_{},last_job_{},commit_serial_{},pose_generation_{},cleanup_generation_{},cleanup_start_step_{};
    std::uint64_t endpoint_at_{},endpoint_step_{},stable_at_{},stable_step_{};
    std::uint64_t restore_at_{},restore_step_{},cleanup_deadline_{};
    std::uint64_t handback_step_{},handback_at_{},handback_now_{};
    struct PendingCancellation {std::uint64_t at;bool off;};
    std::optional<PendingCancellation> pending_cancel_;
    std::optional<StancePhysicalObservation> off_settled_source_;
    std::uint64_t off_last_step_{},off_settled_at_{};
    float elapsed_{};
    bool retained_source_{},commit_pending_{},original_returned_{},restoration_transition_{},restored_owned_{},restore_native_after_source_{};
    unsigned foreign_graphs_{};

    static bool same_binding(NativeStateFlowMirrorBinding a,NativeStateFlowMirrorBinding b) noexcept {
        a.context=b.context=0;return a==b;
    }
    bool retaining() const noexcept {return phase_==Phase::retained || phase_==Phase::failed_retained;}
    bool owned(const native_animation_jobs::Job& job) const noexcept {
        return job.owner==skater_ && job.serial && job.level_epoch &&
            (!level_ || job.level_epoch==level_) && job.native.view==plan_.owner.animation;
    }
    bool current(const StanceTransactionFrame& frame,std::uint64_t now,bool ground=true,bool allow_action=false) const noexcept {
        const auto& n=frame.native;
        auto expected=plan_.owner;
        if(cleanup_generation_)expected.generation=cleanup_generation_;
        return frame.owner==expected && n.generations.owner==expected.generation &&
            frame.pose_clock.generation && frame.pose_clock.step &&
            (!pose_generation_ || frame.pose_clock.generation==pose_generation_) &&
            frame.pose_clock.at==n.sampled_at &&
            n.required && n.fresh(now) && n.physics_step>=(cleanup_generation_?cleanup_start_step_:plan_.start_step) &&
            (!ground || (!n.airborne && !n.rail_family && n.flip.valid && n.flip.state==100 &&
             n.flip.mode<=1 && (allow_action || !frame.competing_action) && frame.physical.valid() &&
             frame.physical.physics_step==n.physics_step));
    }
    bool coherent(const StanceTransactionFrame& frame) const noexcept {
        return frame.physical.same_board_direction(plan_.physical_source) &&
            frame.physical.same_travel_direction(plan_.physical_source) &&
            frame.physical.same_motion_target(plan_.physical_source);
    }
    bool endpoint(const StanceTransactionFrame& frame) const noexcept {
        return coherent(frame) && frame.physical.leading()==plan_.target.leading() &&
            frame.physical.same_riding_height(plan_.physical_source) &&
            frame.physical.same_riding_footprint(plan_.physical_source);
    }
    bool settled_off_source(const StanceTransactionFrame& frame) const noexcept {
        const auto& physical=frame.physical;
        return !frame.competing_action && profile_ && physical.leading()==profile_->target.leading() &&
            physical.same_riding_height(plan_.physical_source) &&
            physical.same_riding_footprint(plan_.physical_source) &&
            frame.push_frame && frame.push_frame->follows(physical.travel_velocity) &&
            (!off_settled_source_ || (physical.same_board_direction(*off_settled_source_) &&
             physical.same_travel_direction(*off_settled_source_) &&
             physical.same_motion_target(*off_settled_source_) && frame.native.sampled_at>=off_settled_at_));
    }
    void fail() noexcept {
        phase_=Phase::failed;commit_pending_=false;pending_cancel_.reset();observation_.cancelled=true;
        off_settled_source_.reset();off_last_step_=off_settled_at_=0;
        actuator.pose_owner.withdraw();
    }
    bool return_to_native(const StanceTransactionFrame& frame,const StancePoseProfile& previous,
                          std::uint64_t now,std::uint64_t deadline) noexcept {
        if(previous.target.opposite()!=native_source_ || !actuator.pose_owner.active() ||
           commit_serial_==std::numeric_limits<std::uint64_t>::max() || now>=deadline)return false;
        plan_.source=previous.target;plan_.target=native_source_;plan_.physical_source=frame.physical;
        plan_.start_step=frame.native.physics_step;plan_.requested_at=now;plan_.deadline=deadline;
        previous_profile_=previous;profile_.reset();retained_source_=true;++commit_serial_;
        elapsed_=0;endpoint_at_=endpoint_step_=stable_at_=stable_step_=restore_at_=restore_step_=0;
        graph_job_=0;commit_pending_=original_returned_=false;
        restoration_transition_=true;restore_native_after_source_=false;
        observation_.cancelled=true;phase_=Phase::requested;return true;
    }
    template<class Snapshot,class Clock>
    void original(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission,
                  Snapshot snapshot,Clock clock,std::uint64_t now) noexcept {
        const auto kept=retained_source_?actuator.retain(job,submission,now):native_animation_jobs::MirrorPoseReceipt{};
        const auto result=retained_source_?kept.submission:submission.finish();
        if(phase_!=Phase::restoring)return;
        const auto frame=snapshot();now=clock();
        if(now>cleanup_deadline_) {fail();return;}
        if(!result.native_result || !result.source_current_after_return ||
           (retained_source_?(!kept.current || !kept.retired):result.composed) ||
           !owned(job) || !current(frame,now) || !profile_ ||
           !profile_->matches(Actuator::read_properties(job),false)) {fail();return;}
        // Forwarding the original is not itself restoration. Require later
        // original physics to recover the source configuration and supported
        // height. No flag or completion bit is copied back.
        if(!original_returned_) {
            original_returned_=true;restore_at_=now;restore_step_=frame.native.physics_step;return;
        }
        if(frame.native.physics_step>restore_step_ && frame.native.sampled_at>restore_at_ &&
           frame.physical.leading()==plan_.source.leading() && coherent(frame) &&
           frame.physical.same_riding_height(plan_.physical_source) &&
           frame.physical.same_riding_footprint(plan_.physical_source)) {
            if(!stable_step_) {stable_step_=frame.native.physics_step;stable_at_=frame.native.sampled_at;}
            else if(frame.native.physics_step>stable_step_ && frame.native.sampled_at-stable_at_>=50)
                {
                    if(restore_native_after_source_) {
                        if(!previous_profile_ || !return_to_native(frame,*previous_profile_,now,cleanup_deadline_))fail();
                    } else {
                        restored_owned_=retained_source_;
                        if(restored_owned_ && previous_profile_)profile_=previous_profile_;
                        if(!restored_owned_)actuator.pose_owner.withdraw();
                        restoration_transition_=false;
                        // Source restoration ends this RT's cancellation, not
                        // the preceding stance's live native pose ownership.
                        phase_=restored_owned_?Phase::retained:Phase::restored;
                    }
                }
        } else stable_step_=stable_at_=0;
    }
    template<class Snapshot,class Clock>
    void handback(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission,
                  const StanceTransactionFrame& entry,Snapshot snapshot,Clock clock,std::uint64_t now) noexcept {
        // The last reflected return cannot certify an unmodified native pose.
        // Keep the original cleanup deadline while forwarding native jobs and
        // observing fresh original physics after ownership has been withdrawn.
        const auto ordered=[&](const StanceTransactionFrame& frame,std::uint64_t step,std::uint64_t at) {
            return frame.native.physics_step>=step && frame.native.sampled_at>=at &&
                (frame.native.physics_step!=step || frame.native.sampled_at==at);
        };
        const bool before=graph_job_==job.serial && binding_ && !actuator.pose_owner.active() &&
            profile_ && endpoint(entry) && profile_->matches(Actuator::read_properties(job),true) &&
            ordered(entry,handback_step_,handback_at_) && now>=handback_now_;
        const auto result=submission.finish();
        const auto after=snapshot();const auto returned_at=clock();
        if(phase_!=Phase::handing_back || !before || !result.native_result || result.composed || !result.source_current_after_return ||
           !owned(job) || !current(after,returned_at) || !endpoint(after) ||
           !profile_->matches(Actuator::read_properties(job),true) ||
           !ordered(after,entry.native.physics_step,entry.native.sampled_at) ||
           returned_at<now || returned_at>cleanup_deadline_) {fail();return;}
        const auto previous_step=handback_step_;
        handback_step_=after.native.physics_step;handback_at_=after.native.sampled_at;handback_now_=returned_at;
        if(!original_returned_) {
            original_returned_=true;restore_step_=handback_step_;restore_at_=handback_at_;
            return;
        }
        // Duplicate callbacks/polls cannot supply either a successor or time.
        if(handback_step_==previous_step)return;
        if(handback_step_<=restore_step_ || handback_at_<=restore_at_)return;
        if(!stable_step_) {stable_step_=handback_step_;stable_at_=handback_at_;return;}
        if(handback_step_>stable_step_ && handback_at_-stable_at_>=50) {
            restoration_transition_=false;phase_=Phase::restored;
        }
    }
public:
    Phase phase() const noexcept {return phase_;}
    const StanceNativeObservation& observation() const noexcept {return observation_;}
    const StanceTransactionPlan& plan() const noexcept {return plan_;}
    const std::optional<StancePoseProfile>& profile() const noexcept {return profile_;}
    float elapsed() const noexcept {return elapsed_;}
    unsigned foreign_graphs() const noexcept {return foreign_graphs_;}
    bool busy() const noexcept {return pending_cancel_.has_value() || phase_==Phase::requested || phase_==Phase::animating ||
        phase_==Phase::committed || phase_==Phase::restoring || phase_==Phase::handing_back;}
    bool request(const StanceTransactionPlan& plan,const NoBailSkater& owner,std::uint64_t now) noexcept {
        if(busy() || phase_==Phase::failed || !actuator.available() || !plan.owner.valid() ||
           !plan.serial || plan.serial<=plan_.serial || !plan.source.known() || plan.target!=plan.source.opposite() ||
           !plan.physical_source.valid() || !plan.physical_source.same_riding_footprint(plan.physical_source) ||
           plan.physical_source.physics_step!=plan.start_step ||
           plan.physical_source.leading()!=plan.source.leading() || !owner.base || !owner.context || !owner.rig ||
           owner.entity!=plan.owner.entity || owner.core!=plan.owner.core ||
           now<plan.requested_at || now>plan.deadline || plan.deadline-plan.requested_at>5000 ||
           commit_serial_==std::numeric_limits<std::uint64_t>::max())return false;
        const bool retained=actuator.pose_owner.active();
        if(retained && (owner!=skater_ || !profile_ || plan.source!=profile_->target))return false;
        if(!retained){native_source_=plan.source;pose_generation_=0;}
        cleanup_generation_=cleanup_start_step_=0;
        off_settled_source_.reset();off_last_step_=off_settled_at_=0;
        plan_=plan;skater_=owner;retained_source_=retained;++commit_serial_;
        previous_profile_=profile_;profile_.reset();if(!retained)binding_.reset();
        level_=graph_job_=last_job_=0;
        elapsed_=0;endpoint_at_=endpoint_step_=stable_at_=stable_step_=0;
        commit_pending_=original_returned_=restoration_transition_=restored_owned_=restore_native_after_source_=false;restore_at_=restore_step_=cleanup_deadline_=0;
        handback_step_=handback_at_=handback_now_=0;
        observation_={};observation_.owner=plan.owner;observation_.serial=plan.serial;
        observation_.physics_step=plan.start_step;observation_.observed_at=plan.requested_at;
        observation_.source_snapshot=plan.source;phase_=Phase::requested;return true;
    }
    // The binding is borrowed from graph_mirroring during this exact callback.
    // Foreign graph rows are counted explicitly, never attributed by GUID alone.
    void graph(const native_animation_jobs::Graph& callback,
               const std::optional<NativeStateFlowMirrorBinding>& binding,
               const StanceTransactionFrame& frame,std::uint64_t now) noexcept {
        if(callback.observed.guid!=stance_graph_guid)return;
        if(callback.observed.view!=callback.job.native.view || !owned(callback.job)) {++foreign_graphs_;return;}
        if(phase_==Phase::idle || phase_==Phase::restored || phase_==Phase::failed)return;
        if(!binding || !current(frame,now,!retaining(),phase_==Phase::committed) ||
           !std::isfinite(callback.delta) || callback.delta<=0 || callback.delta>2.5f ||
           ((!retaining() || restoration_transition_) && !pending_cancel_ && now>((phase_==Phase::restoring || phase_==Phase::handing_back)?cleanup_deadline_:plan_.deadline))) {fail();return;}
        latest_=frame;if(!pose_generation_)pose_generation_=frame.pose_clock.generation;
        if(!level_)level_=callback.job.level_epoch;
        if(!profile_ && phase_==Phase::requested && frame.native.physics_step>plan_.start_step) {
            const auto captured=StancePoseProfile::capture(Actuator::read_properties(callback.job),
                callback.job.native.view,frame.physical.leading(),frame.animation_root_frame,
                Actuator::read_root(callback.job,frame.animation_root_frame));
            if(!captured || !captured->clip_parent_conversion() || captured->source!=plan_.source || captured->target!=plan_.target ||
               (!retained_source_ && binding->mirrored!=binding->evaluation_mirrored)) {fail();return;}
            profile_=captured;binding_=binding;
        }
        if(!profile_) {
            // A new RT does not release the preceding physical configuration
            // while waiting for successor physics.
            if(retained_source_) {
                if(!binding_ || !same_binding(*binding_,*binding) ||
                   !actuator.pose_owner.renew(callback.job,frame.pose_clock.step,frame.pose_clock.at,now) ||
                   !actuator.pose_owner.observe_graph(callback.job,*binding,now)) {fail();return;}
                graph_job_=callback.job.serial;
            }
            return;
        }
        if(!binding_ || !same_binding(*binding_,*binding)) {fail();return;}
        if(actuator.pose_owner.active() &&
           (!actuator.pose_owner.renew(callback.job,frame.pose_clock.step,frame.pose_clock.at,now) ||
            !actuator.pose_owner.observe_graph(callback.job,*binding,now))) {fail();return;}
        graph_job_=callback.job.serial;
        if(!commit_pending_)return;
        if(!endpoint(frame) || frame.native.physics_step<=stable_step_ ||
           frame.native.sampled_at<stable_at_ || frame.native.sampled_at-stable_at_<50 ||
           !profile_->matches(Actuator::read_properties(callback.job),false,false)) {fail();return;}
        const auto receipt=actuator.commit(callback,*binding,*profile_,commit_serial_);
        if(!receipt.complete || receipt.quarantined) {fail();return;}
        actuator.pose_owner.withdraw();
        if(!actuator.pose_owner.adopt(callback.job,receipt.graph,frame.pose_clock.step,frame.pose_clock.at,now,NativePoseParentPolicy::inherit)) {fail();return;}
        binding_=receipt.graph.after;commit_pending_=false;phase_=Phase::committed;
        observation_.animation_exited=false;
        observation_.commit_event=true;observation_.committed_stance=plan_.target;
        observation_.committed_physical=frame.physical;
        observation_.physics_step=frame.native.physics_step;observation_.observed_at=now;
    }
    // Snapshot must read the existing original-physics publication. It is called
    // again after native submission; callback-entry eligibility cannot commit
    // across a changed owner, physical state or native property source.
    template<class Snapshot,class Clock>
    void visit(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission,
               Snapshot snapshot,Clock clock) noexcept {
        const auto now=clock();const auto frame=snapshot();
        if(phase_==Phase::idle || phase_==Phase::restored || phase_==Phase::failed) {submission.finish();return;}
        if(!owned(job) || job.serial<=last_job_ || !current(frame,now,!retaining(),phase_==Phase::committed) ||
           !std::isfinite(job.native.delta) || job.native.delta<=0 || job.native.delta>2.5f ||
           ((!retaining() || restoration_transition_) && !pending_cancel_ && now>((phase_==Phase::restoring || phase_==Phase::handing_back)?cleanup_deadline_:plan_.deadline))) {
            fail();submission.finish();return;
        }
        latest_=frame;last_job_=job.serial;
        if(phase_==Phase::restoring) {original(job,submission,snapshot,clock,now);return;}
        if(phase_==Phase::handing_back) {handback(job,submission,frame,snapshot,clock,now);return;}
        if(!profile_ || frame.native.physics_step<=plan_.start_step) {
            if(retained_source_) {
                if(graph_job_!=job.serial || !previous_profile_ ||
                   !previous_profile_->matches(Actuator::read_properties(job),true) ||
                   !actuator.pose_owner.renew(job,frame.pose_clock.step,frame.pose_clock.at,now)) {
                    fail();submission.finish();return;
                }
                const auto kept=actuator.retain(job,submission,now);
                if(!kept.current || !kept.retired)fail();
            } else submission.finish();
            return;
        }
        if(graph_job_!=job.serial || !binding_) {fail();submission.finish();return;}
        if(phase_==Phase::committed || retaining()) {
            if(!profile_->matches(Actuator::read_properties(job),true,false) ||
               !actuator.pose_owner.renew(job,frame.pose_clock.step,frame.pose_clock.at,now)) {
                fail();submission.finish();return;
            }
            if(pending_cancel_ && phase_!=Phase::failed_retained) {
                if(!current(frame,now,true,true) || frame.native.physics_step<off_last_step_) {
                    fail();submission.finish();return;
                }
                // Native submission may publish a clear successor after this
                // entry was unsettled. Revoke the old interval now; only the
                // returned observation may admit a return after submission.
                if(!settled_off_source(frame)) {
                    off_last_step_=frame.native.physics_step;
                    off_settled_source_.reset();off_settled_at_=0;
                }
            }
            const auto result=actuator.retain(job,submission,now);
            const auto returned=snapshot();const auto returned_at=clock();
            const bool action_held=frame.competing_action || returned.competing_action;
            if(!result.current || !result.retired || !current(returned,returned_at,phase_==Phase::committed,true) ||
               !profile_->matches(Actuator::read_properties(job),true,false) ||
               (phase_==Phase::committed && !action_held && !pending_cancel_ && !endpoint(returned))) {fail();return;}
            // Expired cancellation has no remaining restoration authority. Only this
            // already-owned, freshly authenticated submission may continue.
            if(phase_==Phase::failed_retained)return;
            if(phase_==Phase::committed && !action_held && endpoint(returned)) {
                // A competing action may move a foot before successor physics
                // establishes this destination. Keep the already committed
                // owner; neither that action nor its return certifies exit.
                // The setter callback still sees pre-commit physics. Retain the
                // owned pose, but wait for an original successor before exit.
                if(returned.native.physics_step<=observation_.physics_step && !pending_cancel_)return;
                if(returned.native.physics_step>observation_.physics_step) {
                    const auto destination=StancePoseProfile::capture(Actuator::read_properties(job),
                        job.native.view,returned.physical.leading(),returned.animation_root_frame,
                        Actuator::read_root(job,returned.animation_root_frame));
                    if(!destination || destination->source!=plan_.target ||
                       !destination->clip_parent_conversion() || !returned.push_frame ||
                       !returned.push_frame->follows(returned.physical.travel_velocity)) {fail();return;}
                    // Preserve the exact commitment witness. A later pose job
                    // cannot rename its physical step or fabricate another event.
                    observation_.animation_active=false;observation_.animation_exited=true;
                    phase_=Phase::retained;
                }
            }
            if(restoration_transition_) {
                const auto after=snapshot();const auto at=clock();
                if(at>cleanup_deadline_ || !current(after,at) || !endpoint(after) ||
                   !profile_->matches(Actuator::read_properties(job),true)) {fail();return;}
                if(!restore_step_) {restore_step_=after.native.physics_step;restore_at_=after.native.sampled_at;}
                else if(after.native.physics_step>restore_step_ && after.native.sampled_at>=restore_at_ && after.native.sampled_at-restore_at_>=50) {
                    if(restore_native_after_source_) {
                        const auto previous=*profile_;
                        if(!return_to_native(after,previous,at,cleanup_deadline_))fail();
                    } else {
                        restored_owned_=binding_->mirrored!=binding_->evaluation_mirrored;
                        if(restored_owned_) {
                            // A preceding stance still needs its existing owner.
                            restoration_transition_=false;phase_=Phase::retained;
                        } else {
                            actuator.pose_owner.withdraw();phase_=Phase::handing_back;
                            original_returned_=false;stable_step_=stable_at_=0;
                            handback_step_=after.native.physics_step;handback_at_=after.native.sampled_at;handback_now_=at;
                        }
                    }
                }
            }
            if(pending_cancel_) {
                latest_=returned;
                const auto requested=*pending_cancel_;
                if(cancel(plan_,returned_at,requested.off,requested.at)==StanceCleanup::unavailable &&
                   phase_!=Phase::failed_retained)fail();
            }
            return;
        }
        if(!coherent(frame) || !profile_->matches(Actuator::read_properties(job),false,false)) {
            fail();submission.finish();return;
        }
        const auto sample=actuator.sample(job,submission,*profile_,elapsed_,retained_source_,now);
        if(!sample.current) {fail();return;}
        const auto after=snapshot();const auto returned_at=clock();
        if(!current(after,returned_at) || !coherent(after) || after.native.physics_step<frame.native.physics_step ||
           after.native.sampled_at<frame.native.sampled_at || returned_at>plan_.deadline ||
           !profile_->matches(Actuator::read_properties(job),false,false)) {fail();return;}
        elapsed_=sample.clip.after-10.f;phase_=Phase::animating;
        observation_.graph=binding_->controller;observation_.actor=sample.clip.controller;
        observation_.animation_tick=sample.clip.after;observation_.animation_active=true;
        observation_.clip_asset=sample.clip.asset;observation_.job_serial=job.serial;
        observation_.instance_retired=sample.clip.retired;observation_.held_sample=sample.clip.held;
        observation_.physics_step=frame.native.physics_step;observation_.observed_at=returned_at;
        if(elapsed_==24.f && !endpoint_at_) {endpoint_at_=returned_at;endpoint_step_=frame.native.physics_step;}
        const bool stable=sample.clip.held && frame.native.physics_step>endpoint_step_ &&
            frame.native.sampled_at>endpoint_at_ && endpoint(frame) && endpoint(after);
        if(stable) {
            if(!stable_step_) {stable_step_=frame.native.physics_step;stable_at_=frame.native.sampled_at;}
            else if(frame.native.physics_step>stable_step_ && frame.native.sampled_at-stable_at_>=50)commit_pending_=true;
        } else stable_at_=stable_step_=0;
    }
    // This is only the explicitly linked cleanup domain. It cannot arm RT,
    // change the request's original owner identity or make gameplay enabled.
    bool use_cleanup(const StanceRestorationBinding& binding,const StanceTransactionFrame& frame,std::uint64_t now) noexcept {
        if(!binding.valid() || binding.owner()!=plan_.owner || frame.enabled || frame.gameplay ||
           frame.native.generations.owner!=binding.generation() || frame.native.physics_step<binding.step() ||
           frame.pose_clock.generation!=binding.generation() ||
           frame.pose_clock.step!=frame.native.physics_step)return false;
        const auto old_generation=cleanup_generation_,old_step=cleanup_start_step_;
        cleanup_generation_=binding.generation();cleanup_start_step_=binding.step();
        // A committed pose may keep its existing owner while cancellation
        // waits for action exit. This changes clocks only; it cannot start a return.
        if(!current(frame,now,true,phase_==Phase::retained || phase_==Phase::committed)) {
            cleanup_generation_=old_generation;cleanup_start_step_=old_step;return false;
        }
        latest_=frame;return true;
    }
    bool uses_cleanup() const noexcept {return cleanup_generation_!=0;}
    StanceCleanup release(const StanceTransactionPlan& plan) const noexcept {
        return plan.serial==plan_.serial && plan.owner==plan_.owner && phase_==Phase::retained &&
            actuator.pose_owner.active()?StanceCleanup::owned_pose_retained:StanceCleanup::unavailable;
    }
    // OFF returns a committed configuration through the same authored
    // opposite transaction. Before commitment, the existing original (possibly
    // reflected) source can settle back without publishing any native state.
    StanceCleanup cancel(const StanceTransactionPlan& plan,std::uint64_t now,bool off=false,
                         std::uint64_t requested_at=0) noexcept {
        if(plan.serial!=plan_.serial || plan.owner!=plan_.owner || phase_==Phase::failed_retained)
            return StanceCleanup::unavailable;
        if(pending_cancel_) {
            off=off || pending_cancel_->off;
            requested_at=requested_at?std::min(requested_at,pending_cancel_->at):pending_cancel_->at;
            pending_cancel_->at=requested_at;pending_cancel_->off=off;
        }
        if(!requested_at)requested_at=now;
        if(requested_at>now || requested_at>std::numeric_limits<std::uint64_t>::max()-1000)
            return StanceCleanup::unavailable;
        if(now>=requested_at+1000) {
            // Timeout cannot safely undo an already committed pose. Fault the
            // cancellation, preserving only its existing owner and first clock.
            // Later callbacks must still renew every original execution guard;
            // this state can neither sample a return nor claim restoration.
            if((phase_==Phase::retained || phase_==Phase::committed) && !restoration_transition_ &&
               profile_ && binding_ && actuator.pose_owner.active()) {
                pending_cancel_=PendingCancellation{requested_at,off};phase_=Phase::failed_retained;commit_pending_=false;observation_.cancelled=true;
                off_settled_source_.reset();off_last_step_=off_settled_at_=0;
            }
            return StanceCleanup::unavailable;
        }
        if(phase_==Phase::restored)return cleanup();
        if(phase_==Phase::handing_back)return StanceCleanup::pending;
        if(!restoration_transition_ && (phase_==Phase::retained || phase_==Phase::committed) &&
           (phase_==Phase::committed || latest_.competing_action || pending_cancel_)) {
            if(!actuator.pose_owner.active() || !current(latest_,now,true,true) ||
               latest_.native.physics_step<off_last_step_)
                return StanceCleanup::unavailable;
            // An action's first clear frame can still carry its moving foot.
            // Keep the existing pose until original successor physics proves
            // a settled return source; polls never renew the first deadline.
            const bool first=!pending_cancel_;
            pending_cancel_=PendingCancellation{requested_at,off};
            // Input can cancel before the animation callback observes an
            // action's new physical sample. Never launch an inverse from that
            // cached pre-action endpoint at the commitment boundary.
            if(latest_.competing_action || (first && phase_==Phase::committed)) {
                off_last_step_=latest_.native.physics_step;
                off_settled_source_.reset();off_settled_at_=0;
                return StanceCleanup::pending;
            }
            if(latest_.native.physics_step==off_last_step_)return StanceCleanup::pending;
            off_last_step_=latest_.native.physics_step;
            const auto& physical=latest_.physical;
            if(!settled_off_source(latest_)) {
                off_settled_source_.reset();off_settled_at_=0;
                return StanceCleanup::pending;
            }
            if(!off_settled_source_) {
                off_settled_source_=physical;off_settled_at_=latest_.native.sampled_at;
                return StanceCleanup::pending;
            }
            if(latest_.native.sampled_at-off_settled_at_<StanceTransaction::persistence_ms ||
               phase_==Phase::committed)
                return StanceCleanup::pending;
        }
        pending_cancel_.reset();off_settled_source_.reset();off_last_step_=off_settled_at_=0;
        if(phase_==Phase::retained && restored_owned_) {
            if(!off)return cleanup();
            // A prior cancellation already settled its source and kept that
            // native pose alive. OFF now starts a new bounded return from the
            // measured current configuration; it does not invent a commit.
            if(!profile_ || !current(latest_,now) ||
               latest_.physical.leading()!=profile_->target.leading() ||
               !latest_.physical.same_riding_height(plan_.physical_source) ||
               !latest_.physical.same_riding_footprint(plan_.physical_source) ||
               !latest_.push_frame || !latest_.push_frame->follows(latest_.physical.travel_velocity))
                return StanceCleanup::unavailable;
            const auto previous=*profile_;
            cleanup_deadline_=requested_at+1000;
            if(!return_to_native(latest_,previous,now,cleanup_deadline_))return StanceCleanup::unavailable;
            restored_owned_=false;return StanceCleanup::pending;
        }
        if(phase_==Phase::restoring || restoration_transition_) {
            if(off && restoration_transition_ && plan_.source==native_source_ &&
               (phase_==Phase::requested || phase_==Phase::animating)) {
                // The action cancellation began returning away from the
                // original native convention, but has not committed it.
                // Withdraw that scoped clip and settle its current source;
                // two unnecessary opposite transactions would exceed cleanup.
                if(!profile_) {
                    if(!previous_profile_)return StanceCleanup::unavailable;
                    const auto& previous=*previous_profile_;
                    profile_=StancePoseProfile{previous.target,previous.source,previous.view,
                                              previous.target_mirrored(),previous.target_board_backwards(),latest_.animation_root_frame};
                }
                retained_source_=binding_ && binding_->mirrored!=binding_->evaluation_mirrored;
                phase_=Phase::restoring;restoration_transition_=restore_native_after_source_=false;
                commit_pending_=original_returned_=false;stable_at_=stable_step_=restore_at_=restore_step_=0;
                return StanceCleanup::pending;
            }
            if(off) {
                const auto destination=restoration_transition_?plan_.target:plan_.source;
                restore_native_after_source_=destination!=native_source_;
            }
            return StanceCleanup::pending;
        }
        if(phase_==Phase::failed || now>std::numeric_limits<std::uint64_t>::max()-1000)return StanceCleanup::unavailable;
        if(!profile_ && !retained_source_ && elapsed_==0) {
            phase_=Phase::restored;return StanceCleanup::native_owner_released;
        }
        if(!profile_ && retained_source_ && previous_profile_) {
            const auto& previous=*previous_profile_;
            profile_=StancePoseProfile{previous.target,previous.source,previous.view,previous.target_mirrored(),previous.target_board_backwards(),latest_.animation_root_frame};
        }
        if(!profile_ || !current(latest_,now))return StanceCleanup::unavailable;
        const auto goal=off?native_source_:plan_.source;
        if(observation_.commit_event) {
            const auto source=profile_->target;
            if(latest_.physical.leading()!=source.leading())return StanceCleanup::unavailable;
            if(phase_==Phase::retained) {
                // A completed stance can subsequently push or steer. Its
                // return starts from that current supported configuration,
                // not the speed and heading of the original RT admission.
                if(!observation_.animation_exited || !actuator.pose_owner.active() ||
                   !latest_.physical.same_riding_height(plan_.physical_source) ||
                   !latest_.physical.same_riding_footprint(plan_.physical_source) ||
                   !latest_.push_frame || !latest_.push_frame->follows(latest_.physical.travel_velocity))
                    return StanceCleanup::unavailable;
            } else if(!endpoint(latest_))return StanceCleanup::unavailable;
            const auto previous=*profile_;
            plan_.source=source;plan_.target=source.opposite();plan_.physical_source=latest_.physical;
            plan_.start_step=latest_.native.physics_step;plan_.requested_at=now;plan_.deadline=requested_at+1000;
            retained_source_=true;previous_profile_=previous;
            if(goal!=source) {
                if(goal!=plan_.target || commit_serial_==std::numeric_limits<std::uint64_t>::max())return StanceCleanup::unavailable;
                ++commit_serial_;profile_.reset();elapsed_=0;
                endpoint_at_=endpoint_step_=stable_at_=stable_step_=0;
                graph_job_=0;commit_pending_=false;restoration_transition_=true;cleanup_deadline_=plan_.deadline;
                observation_.cancelled=true;phase_=Phase::requested;return StanceCleanup::pending;
            }
            profile_=StancePoseProfile{source,source.opposite(),previous.view,previous.target_mirrored(),previous.target_board_backwards(),latest_.animation_root_frame};
            // An original convention needs no owned reflection after its
            // unmodified submission and subsequent physical persistence.
            retained_source_=binding_ && binding_->mirrored!=binding_->evaluation_mirrored;
        } else if(goal!=plan_.source) {
            // Restore the partially sampled source first, then use the
            // opposite authored interval. Both share the original cleanup
            // deadline; completing the first part cannot extend it.
            if(!off || !retained_source_ || !previous_profile_ || previous_profile_->target!=plan_.source)
                return StanceCleanup::unavailable;
            restore_native_after_source_=true;
        }
        phase_=Phase::restoring;commit_pending_=false;stable_at_=stable_step_=0;
        original_returned_=false;cleanup_deadline_=requested_at+1000;
        observation_.cancelled=true;return StanceCleanup::pending;
    }
    StanceCleanup cleanup() const noexcept {
        if(phase_==Phase::failed || phase_==Phase::failed_retained)return StanceCleanup::unavailable;
        if(pending_cancel_)return StanceCleanup::pending;
        return phase_==Phase::retained && restored_owned_?StanceCleanup::source_pose_restored:
            phase_==Phase::restored?StanceCleanup::restored:
            (phase_==Phase::restoring || phase_==Phase::handing_back || restoration_transition_)?StanceCleanup::pending:StanceCleanup::unavailable;
    }
};
}
