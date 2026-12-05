#include "native_animation_root_frame_fixture.h"
#include "Extension/ArcadeMode/arcade_stance_animation.h"
#include "arcade_stance_transaction_tests.h"
#include "Extension/ArcadeMode/arcade_stance_restoration.h"
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace {
using namespace dingosdk;
using namespace dingosdk::arcade_mode;
unsigned checks{};
void check(bool value,const char* message) {
    ++checks;if(!value){std::fprintf(stderr,"stance animation: %s\n",message);std::exit(1);}
}
struct Submission final:native_animation_jobs::Submission {
    unsigned calls{};
    NativePoseSubmissionResult result{0x90000,false,true};
    std::function<void()> during_finish{};
    NativePoseSubmissionResult finish(void*,native_animation_jobs::Compose) noexcept override {
        ++calls;if(during_finish)during_finish();return result;
    }
};
// Native ABI boundary only. The production animation transaction, input
// coordinator, profile and retained-pose owner execute unchanged.
struct Calls {
    inline static StanceProperties values{};
    inline static std::optional<NativePoseRotationPair> native_root{};
    inline static unsigned samples{},commits{},retains{},fault{};
    inline static std::function<void()> during_retain{};
    native_animation_jobs::MirrorPoseSession pose_owner;
    bool available() const noexcept {return true;}
    static StanceProperties read_properties(const native_animation_jobs::Job&) noexcept {return values;}
    static std::optional<NativePoseRotationPair> read_root(const native_animation_jobs::Job&,
            const std::optional<NativeAnimationRootFrame>& frame) noexcept {
        return frame?native_root:std::nullopt;
    }
    StanceClipReceipt sample(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission,
            const StancePoseProfile& profile,float elapsed,bool retained,std::uint64_t now) noexcept {
        ++samples;const auto request=StanceNativeActuator::request(profile,elapsed,job.native.delta);
        check(request.has_value(),"executor requests a real bounded recipe");
        const auto make=[&](auto& target) {
            NativeClipPoseResult out;out.submission=target.finish();out.submission.composed=fault!=1;
            out.asset=0x60000;out.controller=0x51000+job.serial*8;
            out.before=request->start;out.after=std::min(34.f,out.before+(request->hold_sample?0:job.native.delta));
            out.constructed=out.tagless=out.retired=true;out.held=request->hold_sample;out.advanced=!out.held;
            return out;
        };
        StanceClipReceipt result;
        if(retained) {
            const auto receipt=pose_owner.transition(job,submission,now,make,[&](auto& target) {
                native_animation_jobs::ReflectedClipResult out;out.clip=make(target);
                out.source.prepared=out.source.mirrored=out.source.retired=true;
                out.source.parent_policy=pose_owner.parent_policy();
                out.source.parent_converted=out.source.parent_policy==NativePoseParentPolicy::convert;
                out.source.submission=out.clip.submission;return out;
            });
            result.clip=receipt.sample.clip;result.source=receipt.sample.source;result.route=receipt.route;
            result.current=receipt.current;
        } else {result.clip=make(submission);result.current=fault!=1;}
        return result;
    }
    StanceCommitReceipt commit(const native_animation_jobs::Graph&,const NativeStateFlowMirrorBinding& binding,
            const StancePoseProfile& profile,std::uint64_t serial) noexcept {
        ++commits;StanceCommitReceipt out;
        out.graph.serial=serial;out.graph.before=binding;out.graph.after=binding;out.graph.after.mirrored=!binding.mirrored;
        out.graph.attempted=true;out.graph.owner_current=out.graph.graph_and_node_updated=fault!=2;
        out.complete=fault!=2;out.quarantined=fault==2;
        if(out.complete) {
            values[1]->value=profile.target_mirrored();
            values[2]->value=profile.target_board_backwards();
            values[4]->value=profile.target.relative==RelativeRidingStance::switch_stance;
        }
        return out;
    }
    native_animation_jobs::MirrorPoseReceipt retain(const native_animation_jobs::Job& job,
            native_animation_jobs::Submission& submission,std::uint64_t now) noexcept {
        ++retains;
        auto result=pose_owner.submit(job,submission,now,[&](auto& target) {
            NativePoseLiveReflectionResult out;out.submission=target.finish();out.submission.composed=true;
            out.prepared=out.mirrored=out.retired=true;
            out.parent_policy=pose_owner.parent_policy();
            out.parent_converted=out.parent_policy==NativePoseParentPolicy::convert;return out;
        });
        if(during_retain) {auto callback=std::move(during_retain);during_retain={};callback();}
        if(fault==3)result.current=false;
        return result;
    }
};
struct Port {
    StanceAnimationTransaction<Calls> execution;
    NoBailSkater owner{0x140000000,0x10000,0x20000,0x90000,0xa0000};
    std::uint64_t now{};
    bool delay_cancel{};
    std::uint64_t animation_limit{2000};
    StanceTransactionFrame* frame{};
    StanceRestorationBinding restoration;
    MotionCleanupProof proof() const noexcept {
        NativeInputFrame clean;
        clean.valid=clean.flip_known=true;
        clean.owner={owner.base,owner.entity,owner.core,owner.context,owner.rig};
        clean.owner_generation=frame->pose_clock.generation;clean.physics_step=frame->pose_clock.step;
        clean.sampled_at=frame->pose_clock.at;clean.state=frame->native.flip.state;clean.mode=frame->native.flip.mode;
        clean.stance_and_push=frame->native.flip.stance;clean.selection_object=frame->native.flip.object;
        clean.airborne=frame->native.airborne;clean.rail_family=frame->native.rail_family;
        return MotionCleanupProof{clean};
    }
    StanceNativeOperations operations() const noexcept {return {true,true,true,true,true,true,true,animation_limit,1000};}
    bool request(const StanceTransactionPlan& plan) noexcept {
        StanceRestorationBinding next;
        if(!frame || !next.bind(plan.owner,owner,frame->native,proof()))return false;
        if(!execution.request(plan,owner,now))return false;
        restoration=next;return true;
    }
    StanceNativeObservation observe(const StanceTransactionPlan&) const noexcept {return execution.observation();}
    StanceCleanup release(const StanceTransactionPlan& plan) const noexcept {return execution.release(plan);}
    StanceCleanup cancel(const StanceTransactionPlan& plan,StanceStop reason,std::uint64_t requested_at=0) noexcept {
        if(delay_cancel)return StanceCleanup::pending;
        if(reason==StanceStop::off && !execution.uses_cleanup()) {
            if(!restoration.observe(owner,proof(),now))return StanceCleanup::unavailable;
            auto cleanup=*frame;cleanup.enabled=cleanup.gameplay=false;
            cleanup.owner.generation=cleanup.native.generations.owner=cleanup.pose_clock.generation;
            cleanup.native.physics_step=cleanup.native.flip.step=cleanup.physical.physics_step=cleanup.pose_clock.step;
            if(!execution.use_cleanup(restoration,cleanup,now))return StanceCleanup::unavailable;
            *frame=cleanup;
        }
        return execution.cancel(plan,now,reason==StanceStop::off,requested_at);
    }
    StanceCleanup poll_cleanup(const StanceTransactionPlan&) const noexcept {return execution.cleanup();}
};
void scenario(unsigned hz,PreferredRidingStance preferred,RelativeRidingStance source,unsigned interruption,unsigned off_phase=0,unsigned cancel_first=0,unsigned retained_motion=0,unsigned retained_action=0,unsigned handback_fault=0) {
    stance_transaction_test::Fixture f(preferred,source);Port port;StanceTransaction input;
    f.current.pose_clock={9,1001,f.now};port.frame=&f.current;
    if(retained_motion==8)f.current.physical.board_reference_known=true;
    Calls::samples=Calls::commits=Calls::retains=Calls::fault=0;
    for(std::size_t i=0;i<Calls::values.size();++i)Calls::values[i]=NativeBoolObservation{false,f.current.owner.animation};
    Calls::values[0]->value=preferred==PreferredRidingStance::goofy;
    Calls::values[1]->value=source==RelativeRidingStance::natural;
    Calls::values[2]->value=true;Calls::values[4]->value=source==RelativeRidingStance::switch_stance;
    f.current.animation_root_frame=fixture_animation_root_frame(preferred==PreferredRidingStance::goofy);
    Calls::native_root=fixture_animation_root_rotations(preferred==PreferredRidingStance::goofy);
    f.current.animation_root_frame->local_x={1,0,0};
    f.current.animation_root_frame->local_y={0,1,0};
    f.current.animation_root_frame->local_z={0,0,1};
    bool handback_seen=false,handback_injected=false,handback_duplicates_done=false;std::uint64_t uncomposed_step{},uncomposed_at{};
    bool graph_mirrored=false,motion_changed=false,off_unsettled=false,off_unstable_target=false,off_footprint=false,off_height=false;std::uint64_t job_serial=1;unsigned containment_fault{};
    for(unsigned toggle=0;toggle<(interruption?1u:3u);++toggle) {
        f.edge();port.now=f.now;check(input.request(f.trigger,f.current,f.now,port),"one original RT reaches animation executor");
        const auto native=[&](bool fresh) {
            if(fresh){f.now+=1000/hz;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
                f.current.physical.physics_step=f.current.native.physics_step;
                ++f.current.pose_clock.step;f.current.pose_clock.at=f.now;}
            port.now=f.now;
            if(motion_changed)f.pose(f.current.stance.leading());
            if(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::restoring)
                f.pose(port.execution.plan().source.leading());
            if(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained && port.execution.profile())
                f.pose(port.execution.profile()->target.leading());
            else if(port.execution.elapsed()==24 && port.execution.phase()!=StanceAnimationTransaction<Calls>::Phase::restoring)
                f.pose(port.execution.plan().target.leading());
            if(motion_changed) {
                const bool turned=retained_motion!=1;
                const float speed=retained_motion==2?4.f:6.f;
                f.current.physical.travel_velocity=turned?StanceVector{speed,0,0}:StanceVector{0,0,speed};
                if(turned) {
                    f.current.physical.board_axis={1,0,0};f.current.physical.hips_axis_z={0,0,-1};
                    f.current.physical.nose={.4f,0,0};f.current.physical.tail={-.4f,0,0};
                    for(auto* foot:{&f.current.physical.left_foot,&f.current.physical.right_foot}) {
                        (*foot)[0]=(*foot)[2];(*foot)[2]=0;
                    }
                    f.current.push_frame->board_axis=f.current.push_frame->push_axis={1,0,0};
                }
                if(retained_motion==4)f.current.push_frame.reset();
                if(retained_motion==5)f.current.push_frame->push_axis={-1,0,0};
                if(retained_motion==6)f.current.physical.native_support=false;
                if(retained_motion==7)std::swap(f.current.physical.left_foot,f.current.physical.right_foot);
                if(retained_motion==8)f.current.physical.left_foot[1]+=.2f;
            }
            if(off_footprint)for(auto* foot:{&f.current.physical.left_foot,&f.current.physical.right_foot})(*foot)[0]+=1;
            if(off_height)f.current.physical.left_foot[1]+=.2f;
            if(off_unsettled)std::swap(f.current.physical.left_foot,f.current.physical.right_foot);
            if(off_unstable_target) {f.current.physical.motion_target_known=true;f.current.physical.motion_target_axis={1,0,0};}
            native_animation_jobs::Job job{port.owner,{0,0,0,0,f.current.owner.animation,0,0,60.f/static_cast<float>(hz)},job_serial++,1};
            NativeStateFlowMirrorBinding binding{0x400000,0x410000,0x420000,0x430000,0,0x440000,
                job.native.view,stance_graph_guid,graph_mirrored,false,0x450000};
            native_animation_jobs::Graph graph{job,{binding.controller,binding.asset,binding.node,binding.view,
                stance_graph_guid,static_cast<std::uint8_t>(binding.mirrored)},binding.context,job.native.delta};
            if(containment_fault==1)++graph.observed.child,binding.child++;
            if(containment_fault==2)++job.level_epoch,graph.job.level_epoch++;
            const auto before_commits=Calls::commits;
            if(interruption && Calls::samples>=3) {
                if(interruption==1)f.current.physical.motion_target_known=true;
                if(interruption==2)++graph.observed.view;
                if(interruption==3)f.current.native.airborne=true;
                if(interruption==4)Calls::fault=1;
                if(interruption==5)++job.owner.entity;
                if(interruption==10)f.current.physical.left_foot[0]+=1;
            }
            const bool handback_entry=port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::handing_back;
            if(!(handback_entry && handback_fault==12))port.execution.graph(graph,binding,f.current,f.now);
            if(Calls::commits>before_commits && Calls::fault!=2)graph_mirrored=!graph_mirrored;
            if(interruption>=6 && port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::committed &&
               f.current.native.physics_step>port.execution.observation().physics_step) {
                if(interruption==6)f.current.push_frame.reset();
                if(interruption==7)f.current.push_frame->push_axis={0,0,-1};
                if(interruption==8)f.current.animation_root_frame.reset();
                if(interruption==9)Calls::native_root->current.value={0,0,0,1};
            }
            const auto before_retains=Calls::retains;
            Submission submission;
            if(handback_entry && !handback_injected) {
                handback_seen=true;handback_injected=true;
                if(handback_fault==1)submission.result.native_result=0;
                if(handback_fault==2)submission.result.composed=true;
                if(handback_fault==3)submission.result.source_current_after_return=false;
                submission.during_finish=[&] {
                    if(handback_fault==4)Calls::values[1]->value=!Calls::values[1]->value;
                    if(handback_fault==5)f.current.physical.native_support=false;
                    if(handback_fault==6)std::swap(f.current.physical.left_foot,f.current.physical.right_foot);
                    if(handback_fault==7)f.current.physical.board_axis={0,0,-1};
                    if(handback_fault==8)++f.current.owner.entity;
                    if(handback_fault==9)--f.current.native.sampled_at,--f.current.pose_clock.at;
                    if(handback_fault==10)--f.now;
                    if(handback_fault==11)f.now=port.execution.plan().deadline+1;
                };
            }
            port.execution.visit(job,submission,[&]{return f.current;},[&]{return f.now;});
            if(handback_entry && port.execution.cleanup()==StanceCleanup::pending) {
                if(!uncomposed_step) {uncomposed_step=f.current.native.physics_step;uncomposed_at=f.current.native.sampled_at;}
                check(!port.execution.actuator.pose_owner.active() && port.execution.busy(),
                      "uncomposed handback remains busy and pending without reacquiring the pose");
            }
            if(handback_entry && port.execution.cleanup()==StanceCleanup::restored)
                check(uncomposed_step && f.current.native.physics_step>uncomposed_step &&
                      f.current.native.sampled_at-uncomposed_at>=50,
                      "full restored requires fresh persistent physics after uncomposed handback");
            if(Calls::retains>before_retains && !port.execution.actuator.pose_owner.active())
                check(port.execution.cleanup()!=StanceCleanup::restored,
                      "composed submission and withdrawal alone cannot report restored");
            check(submission.calls==1,"each original job is submitted exactly once");
            if(Calls::commits>before_commits && Calls::fault!=2)
                check(!port.execution.observation().animation_exited,
                      "the pre-commit physics sample cannot certify native exit");
            f.current.stance=f.current.interpretation={preferred,Calls::values[4]->value?
                RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
            input.update(f.current,f.now,port);
            const auto samples=Calls::samples,commits=Calls::commits;
            for(unsigned poll=0;poll<5;++poll)input.update(f.current,f.now,port);
            check(samples==Calls::samples && commits==Calls::commits,"duplicate input polling cannot invoke native operations");
        };
        const auto initial_samples=Calls::samples;native(false);
        check(Calls::samples==initial_samples && !port.execution.observation().animation_active,
            "initial original-physics wait cannot fabricate advancement");
        bool early_off=false;
        for(unsigned step=0;step<hz*2 && input.busy() && input.phase()!=StanceTransactionPhase::faulted;++step) {
            native(true);
            if(toggle==1 && off_phase && !early_off && (off_phase==25?port.execution.observation().commit_event:port.execution.elapsed()>=static_cast<float>(off_phase))) {
                if(cancel_first) {
                    input.cancel(StanceStop::manual_or_action,f.now,port);
                    check(input.phase()==StanceTransactionPhase::cleanup,"competing action starts source restoration");
                    if(cancel_first>=2) {
                        for(unsigned settling=0;settling<hz && input.phase()==StanceTransactionPhase::cleanup;++settling)native(true);
                        check(input.phase()==StanceTransactionPhase::cancelled && input.retains_pose(),
                              "cancelled return retains the previously completed stance");
                        const auto retained_calls=Calls::retains;
                        for(unsigned idle=0;idle<5;++idle)native(true);
                        check(Calls::retains>retained_calls && port.execution.actuator.pose_owner.active(),
                              "completed source cancellation keeps composing its physical stance");
                        if(cancel_first==4) {
                            const auto admitted=port.execution.plan().physical_source;
                            const auto push=f.current.push_frame;
                            for(unsigned fault=0;fault<4;++fault) {
                                off_footprint=fault==0;off_height=fault==1;
                                if(fault==2)f.current.push_frame.reset();
                                if(fault==3)f.current.push_frame->push_axis={0,0,-1};
                                native(true);
                                const auto samples=Calls::samples,commits=Calls::commits;
                                check(port.execution.cancel(input.plan(),f.now,true)==StanceCleanup::unavailable &&
                                      port.execution.plan().physical_source==admitted &&
                                      port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                                      port.execution.actuator.pose_owner.active() &&
                                      Calls::samples==samples && Calls::commits==commits,
                                      "restored-owned OFF refuses displaced feet or incoherent push without rebasing source");
                                off_footprint=off_height=false;f.current.push_frame=push;
                                native(true);
                            }
                            check(f.current.physical.same_riding_height(admitted) &&
                                  f.current.physical.same_riding_footprint(admitted),
                                  "restored-owned source recovers its original endpoint envelope before OFF retry");
                        }
                        if(cancel_first==3) {
                            f.sequence+=2;f.edge();port.now=f.now;
                            check(input.request(f.trigger,f.current,f.now,port),
                                  "fresh RT can reuse the restored source owner after cancellation");
                            for(unsigned retry=0;retry<hz*2 && input.owns_input();++retry)native(true);
                            check(input.phase()==StanceTransactionPhase::completed && input.retains_pose() &&
                                  f.current.stance==RidingStance{preferred,source},
                                  "a fresh authored return commits after cancelled source restoration");
                        }
                    }
                }
                input.restore(StanceStop::off,f.now,port);early_off=true;
            }
        }
        if(early_off) {
            if(input.phase()!=StanceTransactionPhase::cancelled || input.retains_pose())
                std::fprintf(stderr,"case hz=%u preferred=%u source=%u phase=%u cancel=%u input=%u animation=%u elapsed=%g cleanup=%u now=%llu deadline=%llu\n",
                    hz,static_cast<unsigned>(preferred),static_cast<unsigned>(source),off_phase,cancel_first,
                    static_cast<unsigned>(input.phase()),static_cast<unsigned>(port.execution.phase()),
                    static_cast<double>(port.execution.elapsed()),static_cast<unsigned>(port.execution.cleanup()),
                    static_cast<unsigned long long>(f.now),static_cast<unsigned long long>(port.execution.plan().deadline));
            check(input.phase()==StanceTransactionPhase::cancelled && !input.retains_pose(),
                  "OFF during a partial return closes through the native source then opposite transaction");
            check(f.current.stance==RidingStance{preferred,source} && f.current.physical.leading()==f.current.stance.leading() &&
                  !port.execution.actuator.pose_owner.active(),"partial-return OFF restores original physical and native state");
            return;
        }
        if(interruption) {
            check(input.phase()!=StanceTransactionPhase::completed && Calls::commits==(interruption>=6 && interruption<=9?1u:0u),
                "pre-commit failures prevent publication; post-commit failures cannot report completion");
            return;
        }
        check(input.phase()==StanceTransactionPhase::completed && input.retains_pose(),"native exit and original physics settle the input transaction");
        check(Calls::commits==toggle+1 && f.current.stance==input.plan().target,"one native commitment per RT");
        check(f.current.physical.leading()==f.current.stance.leading(),"physical endpoint agrees with native relative stance");
        if(toggle==0) {
            const auto state=f.current.native.flip.state,mode=f.current.native.flip.mode;
            f.current.native.airborne=true;f.current.native.flip.state=200;f.current.native.flip.mode=2;
            native(true);
            check(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                  port.execution.actuator.pose_owner.active() && input.retains_pose(),
                  "a fresh authenticated native action keeps the completed stance owner without admitting ground RT");
            f.current.native.airborne=false;f.current.native.flip.state=state;f.current.native.flip.mode=mode;
            native(true);
        }
        if(toggle==2) {
            if(retained_motion) {
                motion_changed=true;native(true);
                check(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                      port.execution.actuator.pose_owner.active(),
                      "completed stance survives subsequent ordinary riding motion");
            }
            if(retained_action) {
                off_footprint=retained_action==20;
                f.current.competing_action=true;native(true);
                if(off_footprint)check(!f.current.physical.same_riding_footprint(input.plan().physical_source) &&
                    port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                    port.execution.actuator.pose_owner.active(),
                    "active native Push may leave the endpoint envelope without losing retained ownership");
            }
            auto restoration_source=f.current.physical;
            const auto before_restoration_commits=Calls::commits;
            const auto first_off_at=f.now;
            port.delay_cancel=retained_action==19;
            input.restore(StanceStop::off,f.now,port);
            if(retained_action==19) {
                // Original physics continues, but the queued OFF has not yet
                // obtained the worker. Its first delivery is already expired.
                f.now=first_off_at+1001;port.now=f.now;port.delay_cancel=false;
                ++f.current.native.physics_step;f.current.native.sampled_at=f.now;
                f.current.physical.physics_step=f.current.native.physics_step;
                ++f.current.pose_clock.step;f.current.pose_clock.at=f.now;
                input.update(f.current,f.now,port);
                check(input.phase()==StanceTransactionPhase::faulted &&
                      port.execution.cleanup()==StanceCleanup::unavailable &&
                      port.execution.actuator.pose_owner.active() && port.execution.busy() &&
                      port.execution.uses_cleanup(),
                      "late first OFF delivery contains the committed pose on the original expired clock");
                native(true);
                check(!port.execution.actuator.pose_owner.active(),
                      "late queued OFF cannot renew a lease across missing animation observations");
                return;
            }
            if(retained_motion>=4) {
                check(input.phase()==StanceTransactionPhase::faulted &&
                      Calls::commits==before_restoration_commits &&
                      port.execution.actuator.pose_owner.active(),
                      "unqualified current support, feet or push frame cannot fabricate OFF restoration");
                return;
            }
            // OFF links the same physical sample to the independent cleanup clock.
            restoration_source.physics_step=f.current.pose_clock.step;
            check(input.phase()==StanceTransactionPhase::cleanup,"OFF waits for native opposite restoration");
            if(retained_motion)
                check(port.execution.plan().physical_source==restoration_source,
                      "OFF preserves current supported momentum and heading as its return source");
            check(port.execution.uses_cleanup() && f.current.native.generations.owner==9 &&
                  input.plan().owner.generation==1 && !f.current.enabled && !f.current.gameplay,
                  "OFF uses the distinct linked cleanup clock without renaming RT or enabling input");
            if(retained_action) {
                const auto requested_at=f.now;const auto samples=Calls::samples,commits=Calls::commits;
                if(retained_action>=3 && retained_action<=5) {
                    if(retained_action==3)++port.owner.entity;
                    if(retained_action==4)f.current.native.airborne=true;
                    if(retained_action==5)f.current.physical.native_support=false;
                    native(true);
                    check(input.phase()==StanceTransactionPhase::faulted &&
                          !port.execution.actuator.pose_owner.active() &&
                          Calls::samples==samples && Calls::commits==commits,
                          "pending OFF refuses changed ownership, airborne state or missing physical support");
                    return;
                }
                if(retained_action==13) {
                    // The client expires cleanup even when no animation job
                    // arrives. It must deliver that original deadline once.
                    f.now=requested_at+1001;port.now=f.now;
                    input.update(f.current,f.now,port);
                    check(input.phase()==StanceTransactionPhase::faulted &&
                          port.execution.cleanup()==StanceCleanup::unavailable &&
                          port.execution.actuator.pose_owner.active() && port.execution.busy(),
                          "callback-free OFF expiry contains the existing owner and reports failure");
                    check(Calls::samples==samples && Calls::commits==commits,
                          "callback-free timeout cannot sample or commit recovery");
                    // No lease is renewed by client polling. A later callback
                    // across this missing-physics interval still refuses it.
                    native(true);
                    check(!port.execution.actuator.pose_owner.active(),
                          "timeout containment cannot resurrect a stale pose lease");
                    return;
                }
                const bool expires=retained_action==2 || (retained_action>=14 && retained_action<=18);
                const auto waiting=expires?1000/(1000/hz)+2:hz/10;
                for(unsigned step=0;step<waiting && input.phase()==StanceTransactionPhase::cleanup;++step) {
                    native(true);
                    check(Calls::samples==samples && Calls::commits==commits,
                          "OFF cannot sample a return or publish state while a native action owns the source");
                    if(f.now<requested_at+1000) {
                        check(port.execution.cancel(input.plan(),f.now,true)==StanceCleanup::pending,
                              "repeated OFF stays pending on the first cancellation deadline");
                        check(port.execution.actuator.pose_owner.active() &&
                              port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained,
                              "pending OFF preserves the existing native pose until action exit");
                    }
                }
                if(expires) {
                    check(input.phase()==StanceTransactionPhase::faulted &&
                          port.execution.cleanup()==StanceCleanup::unavailable &&
                          port.execution.actuator.pose_owner.active() && port.execution.busy(),
                          "expired OFF reports failure without withdrawing the committed pose");
                    const auto plan=port.execution.plan();
                    const auto retained=Calls::retains;
                    f.current.competing_action=false;
                    for(unsigned step=0;step<5;++step) {
                        native(true);
                        check(port.execution.cancel(input.plan(),f.now,true)==StanceCleanup::unavailable &&
                              port.execution.actuator.pose_owner.active() &&
                              port.execution.cleanup()==StanceCleanup::unavailable &&
                              port.execution.plan().deadline==plan.deadline &&
                              port.execution.plan().requested_at==plan.requested_at &&
                              Calls::samples==samples && Calls::commits==commits,
                              "action exit and repeated OFF cannot restart or complete expired cleanup");
                    }
                    check(Calls::retains==retained+5 && !port.execution.request(plan,port.owner,f.now),
                          "fault containment only renews existing native pose submissions");
                    if(retained_action==2)++port.owner.entity;
                    if(retained_action==14)containment_fault=1;
                    if(retained_action==15)containment_fault=2;
                    if(retained_action==16)Calls::values[0]->value=!Calls::values[0]->value;
                    if(retained_action==17)Calls::fault=3;
                    if(retained_action==18)f.current.native.sampled_at=f.now-101;
                    native(retained_action!=18);
                    check(!port.execution.actuator.pose_owner.active() &&
                          port.execution.cleanup()==StanceCleanup::unavailable &&
                          Calls::samples==samples && Calls::commits==commits,
                          "contained owner still refuses owner, graph, level, property, submission and clock loss");
                    return;
                }
                f.current.competing_action=false;
                if(retained_action==20) {
                    for(unsigned outside=0;outside<3;++outside) {
                        native(true);
                        check(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                              Calls::samples==samples && Calls::commits==commits,
                              "OFF waits for footprint recovery after whole-Push exit");
                    }
                    off_footprint=false;
                }
                native(true);
                check(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                      Calls::samples==samples && Calls::commits==commits,
                      "action exit starts physical settling without sampling an opposite clip");
                const auto first_clear_at=f.now;
                for(unsigned duplicate=0;duplicate<4;++duplicate) {
                    native(false);
                    check(port.execution.cancel(input.plan(),f.now,true)==StanceCleanup::pending &&
                          port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                          Calls::samples==samples && Calls::commits==commits,
                          "duplicate jobs and OFF polls cannot settle original physics");
                }
                check(port.execution.cancel(input.plan(),f.now+75,true)==StanceCleanup::pending &&
                      port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained,
                      "elapsed wall time cannot settle a repeated original physics sample");
                auto settled_from=first_clear_at;
                if(retained_action>=6 && retained_action<=9) {
                    const auto push=f.current.push_frame;
                    if(retained_action==6)f.current.competing_action=true;
                    else if(retained_action==9)off_unsettled=true;
                    else f.current.push_frame.reset();
                    native(true);
                    check(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                          Calls::samples==samples && Calls::commits==commits,
                          "renewed action, unsettled feet or unavailable push frame resets OFF settling");
                    if(retained_action==8) {
                        while(f.now<requested_at+1000 && input.phase()==StanceTransactionPhase::cleanup)native(true);
                        check(input.phase()==StanceTransactionPhase::faulted &&
                              Calls::samples==samples && Calls::commits==commits &&
                              port.execution.actuator.pose_owner.active() &&
                              port.execution.cleanup()==StanceCleanup::unavailable,
                              "unsettled physical frames fail OFF without dropping the committed pose");
                        return;
                    }
                    f.current.competing_action=false;f.current.push_frame=push;off_unsettled=false;
                    native(true);settled_from=f.now;
                }
                if(retained_action>=10 && retained_action<=12) {
                    const auto settled=f.current.physical;
                    if(retained_action==10)f.current.competing_action=true;
                    if(retained_action==11)off_unsettled=true;
                    if(retained_action==12)off_unstable_target=true;
                    Calls::during_retain=[&] {
                        check(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                              Calls::samples==samples && Calls::commits==commits,
                              "entry observations cannot start an opposite transaction during native retention");
                        // Original physics publishes a clear successor while
                        // the retained native submission is still in flight.
                        f.now+=50;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
                        f.current.physical=settled;f.current.physical.physics_step=f.current.native.physics_step;
                        ++f.current.pose_clock.step;f.current.pose_clock.at=f.now;port.now=f.now;
                        f.current.competing_action=false;off_unsettled=off_unstable_target=false;
                    };
                    native(true);
                    check(!Calls::during_retain &&
                          port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                          Calls::samples==samples && Calls::commits==commits,
                          "an unsettled entry cannot borrow prior settling through a clear returned successor");
                    settled_from=f.now;
                }
                while(f.now-settled_from<50) {
                    check(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::retained &&
                          Calls::samples==samples && Calls::commits==commits,
                          "OFF keeps the source pose throughout the original-physics settling interval");
                    native(true);
                }
                check(port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::requested &&
                      port.execution.plan().deadline==requested_at+1000 &&
                      Calls::samples==samples && Calls::commits==commits,
                      "fifty milliseconds of successor physics admits return within the first OFF deadline");
            }
            for(unsigned step=0;step<hz && input.phase()==StanceTransactionPhase::cleanup;++step) {
                native(true);
                if(handback_fault==13 && !handback_duplicates_done && port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::handing_back) {
                    handback_duplicates_done=true;
                    const auto samples=Calls::samples,commits=Calls::commits,retains=Calls::retains;
                    const auto deadline=port.execution.plan().deadline;
                    for(unsigned duplicate=0;duplicate<5;++duplicate) {
                        f.now+=10;native(false);
                        check(port.execution.cleanup()==StanceCleanup::pending &&
                              port.execution.plan().deadline==deadline && Calls::samples==samples &&
                              Calls::commits==commits && Calls::retains==retains,
                              "duplicate handback jobs cannot advance physics, sample, commit or extend cleanup");
                    }
                }
            }
            if(handback_fault && handback_fault!=13) {
                check(handback_seen && input.phase()==StanceTransactionPhase::faulted &&
                      port.execution.cleanup()==StanceCleanup::unavailable &&
                      !port.execution.actuator.pose_owner.active(),
                      "uncomposed handback refuses missing return, composition, changed properties, physical state, owner, clocks or graph");
                return;
            }
            const bool delayed_handback=hz==30 && (retained_action==6 || retained_action==7 ||
                retained_action==9 || retained_action==10 || retained_action==11 ||
                retained_action==12 || retained_action==20);
            if(delayed_handback) {
                check(handback_seen && input.phase()==StanceTransactionPhase::faulted &&
                      f.now>=first_off_at+1000 && port.execution.cleanup()==StanceCleanup::unavailable &&
                      port.execution.plan().deadline==first_off_at+1000 &&
                      !port.execution.actuator.pose_owner.active(),
                      "delayed native action cannot borrow composed time or extend the first OFF handback deadline");
                std::printf("bounded OFF unavailable: hz=%u preferred=%u source=%u action=%u elapsed=%llu handback_seen=%s\n",
                    hz,static_cast<unsigned>(preferred),static_cast<unsigned>(source),retained_action,
                    static_cast<unsigned long long>(f.now-first_off_at),handback_seen?"true":"false");
                return;
            }
            if(input.phase()!=StanceTransactionPhase::cancelled ||
               port.execution.phase()!=StanceAnimationTransaction<Calls>::Phase::restored)
                std::fprintf(stderr,"OFF motion case hz=%u preferred=%u source=%u motion=%u action=%u input=%u animation=%u elapsed=%g now=%llu deadline=%llu\n",
                    hz,static_cast<unsigned>(preferred),static_cast<unsigned>(source),retained_motion,retained_action,
                    static_cast<unsigned>(input.phase()),static_cast<unsigned>(port.execution.phase()),
                    static_cast<double>(port.execution.elapsed()),static_cast<unsigned long long>(f.now),
                    static_cast<unsigned long long>(port.execution.plan().deadline));
            check(input.phase()==StanceTransactionPhase::cancelled && !input.retains_pose() &&
                  port.execution.phase()==StanceAnimationTransaction<Calls>::Phase::restored &&
                  !port.execution.actuator.pose_owner.active(),"OFF restores the original native convention and releases pose ownership");
            check(f.current.stance==RidingStance{preferred,source} && f.current.physical.leading()==f.current.stance.leading(),
                  "OFF returns both native state and physical lead");
        }
        f.sequence+=2;
    }
}
// The graph has published its pair, but no successor has certified the new
// destination yet. A native action may begin at either callback boundary.
void committed_action_scenario(unsigned hz,PreferredRidingStance preferred,
        RelativeRidingStance source,unsigned order,bool later,unsigned ending=0) {
    using Phase=StanceAnimationTransaction<Calls>::Phase;
    stance_transaction_test::Fixture f(preferred,source);Port port;StanceTransaction input;
    f.current.pose_clock={9,1001,f.now};port.frame=&f.current;
    if(ending==2 || ending==3)port.animation_limit=1000;
    Calls::samples=Calls::commits=Calls::retains=Calls::fault=0;Calls::during_retain={};
    for(auto& value:Calls::values)value=NativeBoolObservation{false,f.current.owner.animation};
    Calls::values[0]->value=preferred==PreferredRidingStance::goofy;
    Calls::values[1]->value=source==RelativeRidingStance::natural;
    Calls::values[2]->value=true;Calls::values[4]->value=source==RelativeRidingStance::switch_stance;
    f.current.animation_root_frame=fixture_animation_root_frame(preferred==PreferredRidingStance::goofy);
    Calls::native_root=fixture_animation_root_rotations(preferred==PreferredRidingStance::goofy);
    f.current.animation_root_frame->local_x={1,0,0};
    f.current.animation_root_frame->local_y={0,1,0};
    f.current.animation_root_frame->local_z={0,0,1};
    bool graph_mirrored=false,unsettled_foot=false;std::uint64_t serial=1;
    const auto native=[&](bool input_first=false,bool fresh=true) {
        if(fresh) {
            f.now+=1000/hz;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
            f.current.physical.physics_step=f.current.native.physics_step;
            ++f.current.pose_clock.step;f.current.pose_clock.at=f.now;
        }
        port.now=f.now;
        if(port.execution.phase()==Phase::restoring)f.pose(port.execution.plan().source.leading());
        else if(port.execution.phase()==Phase::retained && port.execution.profile())
            f.pose(port.execution.profile()->target.leading());
        else if(port.execution.elapsed()==24)f.pose(port.execution.plan().target.leading());
        if(f.current.competing_action || unsettled_foot)f.current.physical.left_foot[0]+=1;
        if(input_first)input.update(f.current,f.now,port);
        native_animation_jobs::Job job{port.owner,{0,0,0,0,f.current.owner.animation,0,0,
            60.f/static_cast<float>(hz)},serial++,1};
        NativeStateFlowMirrorBinding binding{0x400000,0x410000,0x420000,0x430000,0,0x440000,
            job.native.view,stance_graph_guid,graph_mirrored,false,0x450000};
        native_animation_jobs::Graph graph{job,{binding.controller,binding.asset,binding.node,binding.view,
            stance_graph_guid,static_cast<std::uint8_t>(binding.mirrored)},binding.context,job.native.delta};
        const auto committed=Calls::commits;
        port.execution.graph(graph,binding,f.current,f.now);
        if(Calls::commits>committed)graph_mirrored=!graph_mirrored;
        Submission submission;
        port.execution.visit(job,submission,[&]{return f.current;},[&]{return f.now;});
        check(submission.calls==1,"committed-action callbacks submit exactly once");
        f.current.stance=f.current.interpretation={preferred,Calls::values[4]->value?
            RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
        input.update(f.current,f.now,port);
    };
    const auto request=[&] {
        f.sequence+=2;f.edge();port.now=f.now;
        check(input.request(f.trigger,f.current,f.now,port),"committed-action fixture admits an ordinary RT");
    };
    if(later) {
        request();
        for(unsigned step=0;step<hz*2 && input.owns_input();++step)native();
        check(input.phase()==StanceTransactionPhase::completed && input.retains_pose(),
              "later cancellation starts from a separately completed retained stance");
    }
    request();const auto request_source=input.plan().source;
    if(ending==4) {
        native();f.current.competing_action=true;native(order==1);
        check(Calls::commits==0 && !port.execution.actuator.pose_owner.active() &&
              input.phase()!=StanceTransactionPhase::completed,
              "an action before commitment still refuses transition publication");
        return;
    }
    for(unsigned step=0;step<hz*2 && port.execution.phase()!=Phase::committed;++step)native();
    check(port.execution.phase()==Phase::committed && port.execution.actuator.pose_owner.active() &&
          !port.execution.observation().animation_exited,
          "committed-action fixture stops after paired publication before destination successor");
    const auto witness=port.execution.observation();
    const auto transition_deadline=port.execution.plan().deadline;
    const auto samples=Calls::samples,commits=Calls::commits;
    const auto paired=Calls::values;
    const auto same_pair=[&] {
        for(std::size_t i=0;i<paired.size();++i)
            if(!Calls::values[i] || !paired[i] || Calls::values[i]->value!=paired[i]->value ||
               Calls::values[i]->view!=paired[i]->view)return false;
        return true;
    };
    if(ending==5 || ending==6) {
        f.current.competing_action=true;
        if(ending==5)++port.owner.entity;
        else f.current.native.flip.state=202;
        native();
        check(!port.execution.actuator.pose_owner.active() && Calls::commits==commits &&
              Calls::samples==samples && !port.execution.observation().animation_exited,
              "committed action does not excuse foreign ownership or native bail");
        return;
    }
    if(order==2) {
        Calls::during_retain=[&] {
            f.current.competing_action=true;f.current.physical.left_foot[0]+=1;
        };
    } else f.current.competing_action=true;
    native(order==1);
    const auto first_cancel=f.now;
    check(port.execution.actuator.pose_owner.active() && port.execution.phase()!=Phase::failed,
          "a grounded action after paired commit retains its existing authenticated pose");
    check(input.phase()==StanceTransactionPhase::cleanup &&
          !port.execution.observation().animation_exited &&
          port.execution.observation().physics_step==witness.physics_step &&
          port.execution.observation().observed_at==witness.observed_at &&
          Calls::samples==samples && Calls::commits==commits && same_pair(),
          "action cancellation cannot rename the commit witness, exit, sample or republish");
    const bool promote=ending==1 || ending==3;
    if(promote) {
        native();
        input.restore(StanceStop::off,f.now,port);
        check(input.phase()==StanceTransactionPhase::cleanup && port.execution.uses_cleanup(),
              "OFF promotes grounded cancellation into the linked cleanup domain");
    }
    const bool expires=ending==2 || ending==3;
    const unsigned held=expires?1000/(1000/hz)+2:2;
    for(unsigned step=0;step<held && input.phase()==StanceTransactionPhase::cleanup;++step) {
        native();
        check(Calls::samples==samples && Calls::commits==commits &&
              !port.execution.observation().animation_exited && port.execution.actuator.pose_owner.active(),
              "held action keeps the owner without destination settlement or an inverse");
        if(promote && f.now<first_cancel+1000)
            check(port.execution.cancel(input.plan(),f.now,true)==StanceCleanup::pending,
                  "repeated OFF cannot renew promoted cancellation");
    }
    if(expires) {
        check(f.now>transition_deadline && f.now<=first_cancel+1000+1000/hz && input.phase()==StanceTransactionPhase::faulted &&
              port.execution.phase()==Phase::failed_retained &&
              port.execution.cleanup()==StanceCleanup::unavailable &&
              port.execution.actuator.pose_owner.active(),
              "first cancellation deadline contains the owner and reports unavailable");
        const auto plan=port.execution.plan();
        f.current.competing_action=false;
        for(unsigned step=0;step<3;++step) {
            native();
            check(Calls::samples==samples && Calls::commits==commits &&
                  port.execution.actuator.pose_owner.active() && port.execution.cleanup()==StanceCleanup::unavailable &&
                  port.execution.plan().deadline==plan.deadline &&
                  port.execution.plan().requested_at==plan.requested_at,
                  "idle after expiry cannot restart, extend or complete cancelled work");
        }
        return;
    }
    f.current.competing_action=false;unsettled_foot=true;native();
    check(port.execution.actuator.pose_owner.active() &&
          input.phase()==StanceTransactionPhase::cleanup &&
          !port.execution.observation().animation_exited &&
          Calls::samples==samples && Calls::commits==commits,
          "action-clear moving foot cannot settle, withdraw or begin the inverse");
    unsettled_foot=false;native();
    check(Calls::samples==samples && Calls::commits==commits,
          "first idle successor alone cannot begin the cancelled inverse");
    const auto clear_at=f.now;
    for(unsigned duplicate=0;duplicate<3;++duplicate) {
        native(false,false);
        check(Calls::samples==samples && Calls::commits==commits,
              "duplicate idle callbacks cannot manufacture settled action exit");
    }
    for(unsigned step=0;step<hz*2 && input.phase()==StanceTransactionPhase::cleanup;++step) {
        native();
        if(Calls::samples>samples)
            check(f.now>=clear_at+50,"inverse sampling requires a fresh persistent idle source");
    }
    const RidingStance expected=promote?RidingStance{preferred,source}:request_source;
    if(input.phase()!=StanceTransactionPhase::cancelled || f.current.stance!=expected ||
       f.current.physical.leading()!=expected.leading() || f.now>first_cancel+1000)
        std::fprintf(stderr,"committed action hz=%u preferred=%u source=%u order=%u later=%u ending=%u input=%u animation=%u elapsed=%g cleanup=%u now=%llu first=%llu deadline=%llu commits=%u samples=%u stance=%u expected=%u\n",
            hz,static_cast<unsigned>(preferred),static_cast<unsigned>(source),order,later?1u:0u,ending,
            static_cast<unsigned>(input.phase()),static_cast<unsigned>(port.execution.phase()),
            static_cast<double>(port.execution.elapsed()),static_cast<unsigned>(port.execution.cleanup()),
            static_cast<unsigned long long>(f.now),static_cast<unsigned long long>(first_cancel),
            static_cast<unsigned long long>(port.execution.plan().deadline),Calls::commits,Calls::samples,
            static_cast<unsigned>(f.current.stance.relative),static_cast<unsigned>(expected.relative));
    check(input.phase()==StanceTransactionPhase::cancelled &&
          f.current.stance==expected && f.current.physical.leading()==expected.leading() &&
          f.now<=first_cancel+1000,
          "grounded cancellation returns to its exact source within the original deadline");
    check(input.retains_pose()==(later && !promote) &&
          port.execution.actuator.pose_owner.active()==(later && !promote),
          "manual cancellation retains only the prior stance; OFF completes native handback");
}

}
int main() {
    for(unsigned hz:{30u,60u,120u})
    for(auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(auto source:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance}) {
        for(unsigned order:{0u,1u,2u})for(bool later:{false,true})
            committed_action_scenario(hz,preferred,source,order,later);
        for(unsigned ending:{1u,2u,3u})committed_action_scenario(hz,preferred,source,0,true,ending);
        for(unsigned ending:{4u,5u,6u})committed_action_scenario(hz,preferred,source,0,false,ending);
    }

    for(unsigned hz:{30u,60u,120u})
    for(auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(auto source:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(unsigned fault=1;fault<=13;++fault)scenario(hz,preferred,source,0,0,0,0,0,fault);
    {
        stance_transaction_test::Fixture f;Port port;
        check(f.start(),"source footprint request fixture admits");
        const auto plan=f.transaction.plan();
        StanceAnimationTransaction<Calls> accepted;
        check(accepted.request(plan,port.owner,f.now),"animation request accepts known physical board frame");
        for(unsigned fault=0;fault<4;++fault) {
            auto missing=plan;
            if(fault==0)missing.physical_source.board_reference_known=false;
            if(fault==1)missing.physical_source.board_up={0,0,0};
            if(fault==2)missing.physical_source.board_axis={0,0,0};
            if(fault==3)missing.physical_source.board_up=missing.physical_source.board_axis;
            StanceAnimationTransaction<Calls> refused;
            check(!refused.request(missing,port.owner,f.now) && !refused.busy(),
                  "animation request refuses unknown or degenerate source footprint before ownership");
        }
    }
    for(unsigned hz:{30u,60u,120u})
    for(auto preferred:{dingosdk::arcade_mode::PreferredRidingStance::regular,dingosdk::arcade_mode::PreferredRidingStance::goofy})
    for(auto source:{dingosdk::arcade_mode::RelativeRidingStance::natural,dingosdk::arcade_mode::RelativeRidingStance::switch_stance})
    for(unsigned interruption=0;interruption<11;++interruption)scenario(hz,preferred,source,interruption);
    for(unsigned hz:{30u,60u,120u})
    for(auto preferred:{dingosdk::arcade_mode::PreferredRidingStance::regular,dingosdk::arcade_mode::PreferredRidingStance::goofy})
    for(auto source:{dingosdk::arcade_mode::RelativeRidingStance::natural,dingosdk::arcade_mode::RelativeRidingStance::switch_stance})
    for(unsigned phase:{2u,20u,24u,25u})for(unsigned cancel_first:{0u,1u,2u,3u,4u})scenario(hz,preferred,source,0,phase,cancel_first);
    for(unsigned hz:{30u,60u,120u})
    for(auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(auto source:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(unsigned action:{1u,2u,3u,4u,5u,6u,7u,8u,9u,10u,11u,12u,13u,14u,15u,16u,17u,18u,19u,20u})scenario(hz,preferred,source,0,0,0,0,action);
    for(unsigned hz:{30u,60u,120u})
    for(auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(auto source:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(unsigned motion:{1u,2u,3u,4u,5u,6u,7u,8u})scenario(hz,preferred,source,0,0,0,motion);
    {
        using namespace dingosdk::arcade_mode;
        stance_transaction_test::Fixture f;
        check(f.start(),"cancel test admits original RT");
        f.port.cleanup=StanceCleanup::source_pose_restored;
        f.transaction.cancel(StanceStop::manual_or_action,f.now,f.port);
        check(f.transaction.phase()==StanceTransactionPhase::cancelled && f.transaction.retains_pose(),
              "restored source retains its real pose owner after input cancellation");
        f.port.cleanup=StanceCleanup::restored;
        f.transaction.restore(StanceStop::off,f.now+1,f.port);
        check(!f.transaction.retains_pose() && f.port.cancels==2,
              "OFF still reaches a pose retained by cancelled input");
        stance_transaction_test::Fixture bad;check(bad.start(),"OFF negative admits");
        bad.port.cleanup=StanceCleanup::source_pose_restored;
        bad.transaction.cancel(StanceStop::off,bad.now,bad.port);
        check(bad.transaction.phase()==StanceTransactionPhase::faulted,
              "retained source cannot masquerade as full OFF restoration");
        stance_transaction_test::Fixture timed;check(timed.start(),"cleanup promotion timeout source");
        timed.port.cleanup=StanceCleanup::pending;
        const auto began=timed.now;
        timed.transaction.cancel(StanceStop::manual_or_action,began,timed.port);
        timed.transaction.restore(StanceStop::off,began+900,timed.port);
        timed.transaction.restore(StanceStop::off,began+950,timed.port);
        check(timed.port.cancels==2,"OFF promotes one existing cancellation exactly once");
        timed.transaction.update({},began+1001,timed.port);
        check(timed.transaction.phase()==StanceTransactionPhase::faulted,
              "late OFF cannot restart the original cleanup deadline");
    }
    {
        using namespace dingosdk::arcade_mode;
        stance_transaction_test::Fixture f;Port port;
        NativeInputFrame clean;
        clean.valid=clean.flip_known=true;
        clean.owner={port.owner.base,port.owner.entity,port.owner.core,port.owner.context,port.owner.rig};
        clean.owner_generation=9;clean.physics_step=17;clean.sampled_at=f.now;
        clean.state=f.current.native.flip.state;clean.mode=f.current.native.flip.mode;
        clean.stance_and_push=f.current.native.flip.stance;clean.selection_object=f.current.native.flip.object;
        StanceRestorationBinding binding;
        check(binding.bind(f.current.owner,port.owner,f.current.native,MotionCleanupProof{clean}),
              "same original callback links distinct input and cleanup clocks");
        check(binding.generation()==9 && binding.step()==17 && binding.owner().generation==1,
              "cleanup never renames the original input generation");
        for(unsigned duplicate=0;duplicate<8;++duplicate)
            check(binding.observe(port.owner,MotionCleanupProof{clean},f.now),"duplicate cleanup observation retains its original timestamp");
        check(!binding.observe(port.owner,MotionCleanupProof{clean},f.now+101),
              "polling cannot extend the cleanup lease");
        for(unsigned fault=0;fault<9;++fault) {
            StanceRestorationBinding linked;
            check(linked.bind(f.current.owner,port.owner,f.current.native,MotionCleanupProof{clean}),"cleanup source fixture binds");
            auto changed=clean;auto owner=port.owner;changed.physics_step++;changed.sampled_at++;
            if(fault==0)++changed.owner_generation;
            if(fault==1)++changed.owner.core;
            if(fault==2)++owner.rig;
            if(fault==3)changed.valid=false;
            if(fault==4)changed.physics_step=16;
            if(fault==5)changed.sampled_at=f.now;
            if(fault==6)changed.physics_step=17;
            if(fault==7)changed.sampled_at=f.now+200;
            MotionCleanupProof proof{changed};if(fault==8)proof.inspected=false;
            check(!linked.observe(owner,proof,f.now+1),"cleanup cannot adopt a foreign, stale, mixed or unavailable observation");
        }
        StanceRestorationBinding successor;
        check(successor.bind(f.current.owner,port.owner,f.current.native,MotionCleanupProof{clean}),"independent cleanup owner binds once");
        check(!successor.bind(f.current.owner,port.owner,f.current.native,MotionCleanupProof{clean}),"an active cleanup owner cannot be rebound");
        ++clean.physics_step;++clean.sampled_at;
        check(!binding.observe(port.owner,MotionCleanupProof{clean},clean.sampled_at),"expired cleanup ownership cannot revive");
        check(successor.observe(port.owner,MotionCleanupProof{clean},clean.sampled_at),
              "an original successor can advance cleanup without re-enabling input");
        auto mixed=clean;++mixed.sampled_at;
        StanceRestorationBinding refused;
        check(!refused.bind(f.current.owner,port.owner,f.current.native,MotionCleanupProof{mixed}),
              "different callbacks cannot establish cleanup lineage");
    }
    std::printf("stance animation: %u checks passed\n",checks);
}
