#pragma once
#include "native_animation_jobs.h"

namespace dingosdk::native_animation_jobs {
enum class MirrorPoseRoute { unavailable,original,reflected };
struct MirrorPoseReceipt {
    MirrorPoseRoute route{};
    NativePoseLiveReflectionResult reflection{};
    NativePoseSubmissionResult submission{};
    std::uint64_t serial{};
    bool current{},retired{};
};
struct MirrorPoseTransitionReceipt {
    MirrorPoseRoute route{};
    ReflectedClipResult sample{};
    bool current{};
};
// A native pose owner outlives an individual clip and its RT request. It owns
// no controller across jobs. Each job reacquires the existing native operation;
// the latest original-physics observation renews a short execution lease.
//
// The graph's desired mirroring and its child's evaluation basis are distinct.
// The observed child can itself retain a separate construction basis. A changed
// node evaluation value cannot prove that child adopted a new physical pose.
// Unknown/replaced children or evaluation conventions refuse. Original handback
// requires the explicit opposite transaction and its physical endpoint.
class MirrorPoseSession {
    NoBailSkater owner_{};
    NativeStateFlowMirrorBinding binding_{};
    std::uint64_t level_{},request_{},physics_step_{},physics_at_{},graph_job_{},claimed_job_{};
    bool active_{};
    NativePoseParentPolicy parent_policy_{NativePoseParentPolicy::convert};
    static bool same_graph(NativeStateFlowMirrorBinding a,NativeStateFlowMirrorBinding b) noexcept {
        // The evaluation context is freshly borrowed on each callback.
        a.context=b.context=0;
        return a==b;
    }
    bool owns(const Job& job) const noexcept {
        return active_ && job.owner==owner_ && job.level_epoch==level_ && job.native.view==binding_.view;
    }
    bool fresh(std::uint64_t now) const noexcept {
        return physics_step_ && now>=physics_at_ && now-physics_at_<=100;
    }
public:
    bool active() const noexcept {return active_;}
    NativePoseParentPolicy parent_policy() const noexcept {return parent_policy_;}
    std::uint64_t request() const noexcept {return request_;}
    void withdraw() noexcept {active_=false;graph_job_=0;}
    bool adopt(const Job& job,const NativeStateFlowMirrorReceipt& commit,
            std::uint64_t physics_step,std::uint64_t physics_at,std::uint64_t now,
            NativePoseParentPolicy parent_policy=NativePoseParentPolicy::convert) noexcept {
        auto expected=commit.before;expected.mirrored=!expected.mirrored;
        if((parent_policy!=NativePoseParentPolicy::convert && parent_policy!=NativePoseParentPolicy::inherit) ||
           active_ || !job.serial || !job.level_epoch || !job.owner.base || !job.owner.entity ||
           !job.owner.core || !job.owner.context || !job.owner.rig || !job.native.view ||
           !commit.serial || commit.serial<=request_ || !commit.attempted || !commit.owner_current ||
           !commit.graph_and_node_updated || commit.quarantined || !commit.after.controller ||
           !commit.after.asset || !commit.after.node || !commit.after.child || !commit.after.child_type ||
           commit.after.guid==std::array<std::uint32_t,4>{} || commit.after.view!=job.native.view ||
           !same_graph(expected,commit.after) || !physics_step || physics_at>now || now-physics_at>100)return false;
        parent_policy_=parent_policy;owner_=job.owner;level_=job.level_epoch;request_=commit.serial;binding_=commit.after;
        physics_step_=physics_step;physics_at_=physics_at;graph_job_=job.serial;claimed_job_=0;active_=true;
        return true;
    }
    // Call with the actual original-physics token. Duplicate polling retains
    // the old expiry; it cannot turn a stale pose into a current observation.
    bool renew(const Job& job,std::uint64_t step,std::uint64_t at,std::uint64_t now) noexcept {
        // Physics publishes independently of the animation callback. A fresh
        // successor can overlap the prior sample's lease even when this
        // callback arrives after that prior expiry. Require that overlap and
        // the successor's own freshness; neither a gap nor a duplicate can
        // resurrect withdrawn ownership or extend an observation's timestamp.
        if(!owns(job) || !physics_step_ || !step || step<physics_step_ || at<physics_at_ || at>now || now-at>100 ||
           at-physics_at_>100 || (step==physics_step_ && at!=physics_at_) ||
           (step>physics_step_ && at<=physics_at_)) {
            withdraw();return false;
        }
        if(step>physics_step_){physics_step_=step;physics_at_=at;}
        if(!fresh(now)){withdraw();return false;}
        return true;
    }
    // Only an independently authenticated callback may supply this binding.
    // Foreign graph observations remain the caller's explicit unattributed
    // evidence; they must not be passed here as this owner's graph.
    bool observe_graph(const Job& job,const NativeStateFlowMirrorBinding& observed,std::uint64_t now) noexcept {
        if(!owns(job) || !fresh(now) || !job.serial || job.serial<graph_job_ ||
           !same_graph(binding_,observed)) {withdraw();return false;}
        binding_=observed;graph_job_=job.serial;return true;
    }
    // A return clip starts from this owned configuration. Both alternatives
    // submit exactly once; source reflection and clip success remain separate.
    template<class Sample,class ReflectedSample>
    MirrorPoseTransitionReceipt transition(const Job& job,Submission& submission,std::uint64_t now,
            Sample&& sample,ReflectedSample&& reflected_sample) noexcept {
        MirrorPoseTransitionReceipt result;
        if(!owns(job) || !fresh(now) || !job.serial || job.serial!=graph_job_ || job.serial<=claimed_job_) {
            withdraw();result.sample.clip.submission=submission.finish();return result;
        }
        claimed_job_=job.serial;
        if(binding_.mirrored==binding_.evaluation_mirrored) {
            result.route=MirrorPoseRoute::original;result.sample.clip=sample(submission);
        } else {
            result.route=MirrorPoseRoute::reflected;result.sample=reflected_sample(submission);
        }
        const auto& clip=result.sample.clip;const auto& source=result.sample.source;
        result.current=owns(job) && clip.submission.native_result && clip.submission.composed &&
            clip.submission.source_current_after_return && clip.retired &&
            (result.route==MirrorPoseRoute::original || (source.prepared && source.mirrored &&
             source.parent_policy==parent_policy_ && source.parent_satisfied() && source.submission.composed &&
             source.submission.source_current_after_return && source.retired));
        if(!result.current)withdraw();
        return result;
    }
    template<class Reflect>
    MirrorPoseReceipt submit(const Job& job,Submission& submission,std::uint64_t now,Reflect&& reflect) noexcept {
        MirrorPoseReceipt result;result.serial=job.serial;
        if(!owns(job) || !fresh(now) || !job.serial || job.serial!=graph_job_ || job.serial<=claimed_job_) {
            withdraw();result.submission=submission.finish();result.retired=true;return result;
        }
        claimed_job_=job.serial;
        if(binding_.mirrored==binding_.evaluation_mirrored) {
            result.route=MirrorPoseRoute::original;result.submission=submission.finish();result.retired=true;
        } else {
            result.route=MirrorPoseRoute::reflected;result.reflection=reflect(submission);
            result.submission=result.reflection.submission;result.retired=result.reflection.retired;
        }
        result.current=owns(job) && result.submission.native_result && result.submission.source_current_after_return &&
            (result.route==MirrorPoseRoute::original || (result.reflection.prepared &&
             result.reflection.mirrored && result.reflection.parent_policy==parent_policy_ && result.reflection.parent_satisfied() &&
             result.submission.composed && result.retired));
        if(!result.current)withdraw();
        return result;
    }
};
}
