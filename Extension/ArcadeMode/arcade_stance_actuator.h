#pragma once
#include "arcade_stance_profile.h"
#include "Extension/Skater/native_pose_mirror_session.h"

namespace dingosdk::arcade_mode {
// Fixed existing assets for the measured forward-riding transaction. These
// identify content; native addresses and ABI checks remain in the SDK service.
inline constexpr char stance_clip_name[]="Animation/Dingo/c_proto_onb_setup_switch_low_into_from_push_mongo_01";
inline constexpr NativePropertyGuid stance_clip_guid{0x9a95b21f,0xfead8bd0,0x1fb2959a,0xadfed08b};
inline constexpr char stance_parent_name[]="Animation/Dingo/BoardBackwards_Config";
inline constexpr NativePropertyGuid stance_parent_guid{0x40416a72,0xd2732219,0x726a4140,0x73d21922};
inline constexpr NativePropertyGuid stance_graph_guid{0xcfffa0ab,0x4a181229,0xaba0ffcf,0x184a2912};

struct StanceClipReceipt {
    NativeClipPoseResult clip{};
    NativePoseLiveReflectionResult source{};
    native_animation_jobs::MirrorPoseRoute route{};
    bool current{},parent_requested{};
};
struct StanceCommitReceipt {
    NativeStateFlowMirrorReceipt graph{};
    NativeBoolPairCommitReceipt properties{};
    bool complete{},quarantined{},unattributed{};
};
// Concrete native operations shared by the production coordinator and its
// bounded native test. The caller owns admission, the original RT, physical
// endpoint verification and cancellation. This class cannot grant those facts.
// Borrowed native objects never escape their graph/job callback.
class StanceNativeActuator {
public:
    NativeClipPoseSampler sampler;
    NativePoseLiveReflection reflection;
    native_animation_jobs::MirrorPoseSession pose_owner;
    NativeBoolPairCommit properties;
    NativeStateFlowMirrorCommit graph;
    bool quarantined{};

    bool empty() const noexcept {return sampler.empty() && reflection.empty();}
    bool available() const noexcept {return empty() && !quarantined && properties.available() && graph.available();}
    static StanceProperties read_properties(const native_animation_jobs::Job& job) noexcept {
        StanceProperties out;
        for(std::size_t i=0;i<out.size();++i)
            out[i]=native_animation_jobs::read_occupied_bool(job,stance_properties[i].name,stance_properties[i].guid);
        return out;
    }
    static std::optional<NativePoseRotationPair> read_root(const native_animation_jobs::Job& job,
            const std::optional<NativeAnimationRootFrame>& physical) noexcept {
        if(!physical || physical->root<0 || physical->root>=1024)return std::nullopt;
        return native_animation_jobs::read_root_rotations(job,static_cast<std::uint32_t>(physical->root));
    }
    static std::optional<NativeClipPoseRequest> request(const StancePoseProfile& profile,float elapsed,float delta) noexcept {
        if(!profile.valid() || !std::isfinite(elapsed) || elapsed<0 || elapsed>24 ||
           !std::isfinite(delta) || delta<=0 || delta>2.5f)return std::nullopt;
        const auto conversion=profile.clip_parent_conversion();
        if(!conversion)return std::nullopt;
        NativeClipPoseRequest out{stance_clip_guid,10.f+elapsed,
            std::min(1.f,(elapsed+delta)/4.f),profile.clip_mirrored(),6,false,true,true};
        // The reflected entrance has a separate policy. Destination conversion
        // follows the measured root, including the opposite preferred stance.
        if(*conversion)out.parent_guid=stance_parent_guid;
        else {
            if(!profile.root_frame || profile.root_frame->root<0 || profile.root_frame->root>=1024)return std::nullopt;
            namespace p=game::build::v20260929::pose_parent_frame;
            out.inactive_channel=p::joint_activity_stride*static_cast<std::uint32_t>(profile.root_frame->root)+p::joint_rotation_activity;
        }
        out.end_tick=34.f;out.hold_sample=elapsed==24.f;return out;
    }
    StanceClipReceipt sample(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission,
            const StancePoseProfile& profile,float elapsed,bool retained_source,std::uint64_t now) noexcept {
        StanceClipReceipt out;
        const auto intent=request(profile,elapsed,job.native.delta);
        if(!available() || !intent || profile.view!=job.native.view) {
            out.clip.submission=submission.finish();return out;
        }
        out.parent_requested=intent->parent_guid!=NativePropertyGuid{};
        const auto* parent=out.parent_requested?stance_parent_name:nullptr;
        if(retained_source) {
            const auto result=pose_owner.transition(job,submission,now,[&](auto& destination) {
                return native_animation_jobs::sample_clip(sampler,job,destination,stance_clip_name,*intent,parent);
            },[&](auto& destination) {
                return native_animation_jobs::sample_clip_from_reflected_original(sampler,reflection,job,destination,
                    stance_clip_name,*intent,stance_parent_name,stance_parent_guid,pose_owner.parent_policy());
            });
            out.clip=result.sample.clip;out.source=result.sample.source;out.route=result.route;
            if(!result.current)return out;
        } else {
            // A retained configuration may only enter via its owned continuation.
            if(pose_owner.active()){out.clip.submission=submission.finish();return out;}
            out.clip=native_animation_jobs::sample_clip(sampler,job,submission,stance_clip_name,*intent,parent);
        }
        const auto& clip=out.clip;
        const bool phase=intent->hold_sample?
            clip.held && !clip.advanced && clip.before==34.f && clip.after==34.f:
            !clip.held && clip.advanced && clip.before==intent->start &&
                clip.after==std::min(34.f,intent->start+job.native.delta);
        out.current=clip.constructed && clip.tagless && clip.retired && phase &&
            clip.submission.native_result && clip.submission.composed && clip.submission.source_current_after_return &&
            (!out.parent_requested || (clip.parent_prepared && clip.parent_converted));
        return out;
    }
    StanceCommitReceipt commit(const native_animation_jobs::Graph& callback,
            const NativeStateFlowMirrorBinding& binding,const StancePoseProfile& profile,
            std::uint64_t serial) noexcept {
        return commit_impl(callback,binding,profile,serial,false);
    }
#if defined(DINGOSDK_DEV_TOOLS)
    StanceCommitReceipt commit_observed_inverse(const native_animation_jobs::Graph& callback,
            const NativeStateFlowMirrorBinding& binding,const StanceObservedInverseSource& source,
            std::uint64_t serial) noexcept {
        if(!source.valid())return {};
        return commit_impl(callback,binding,source.profile,serial,true);
    }
#endif
private:
    StanceCommitReceipt commit_impl(const native_animation_jobs::Graph& callback,
            const NativeStateFlowMirrorBinding& binding,const StancePoseProfile& profile,
            std::uint64_t serial,bool observed_inverse) noexcept {
        const auto source_matches=[&](const StanceProperties& values) {
#if defined(DINGOSDK_DEV_TOOLS)
            if(observed_inverse)return profile.diagnostic_owned(values,false,false);
#else
            (void)observed_inverse;
#endif
            return profile.matches(values,false,false);
        };
        StanceCommitReceipt out;out.quarantined=quarantined;
        out.unattributed=callback.observed.view!=callback.job.native.view || binding.view!=callback.job.native.view;
        if(!available() || out.unattributed || !profile.valid() || profile.view!=binding.view ||
           binding.guid!=stance_graph_guid || !source_matches(read_properties(callback.job)))return out;
        out.graph=native_animation_jobs::commit_graph_mirroring(graph,callback,binding,serial,!binding.mirrored);
        if(out.graph.graph_and_node_updated && out.graph.owner_current && !out.graph.quarantined) {
            // The graph may already publish the Boolean. Retain that observed
            // target instead of fabricating a second setter receipt.
            const auto observed=read_properties(callback.job);
            const bool target=profile.target_mirrored(),board=profile.board_backwards;
            bool owned=true;
            for(const auto& value:observed)owned=owned && value && value->view==profile.view;
            if(owned && observed[0]->value==(profile.source.preferred==PreferredRidingStance::goofy) &&
               (!observed[3]->value || observed_inverse) && observed[2]->value==board) {
                // Preserve the native push basis by changing both animation
                // conventions. The owned pose supplies the separate physical
                // frame compensation; this pair alone is not a stance action.
                out.properties=native_animation_jobs::commit_bool_pair(properties,callback.job,
                    {stance_properties[1].name,stance_properties[2].name},
                    {{{stance_properties[1].guid,observed[1]->value,target},
                      {stance_properties[2].guid,board,profile.target_board_backwards()}}},serial);
                out.complete=out.properties.complete && out.properties.owner_current && !out.properties.quarantined;
            }
        }
        quarantined=out.graph.quarantined || out.properties.quarantined || (out.graph.attempted && !out.complete);
        out.quarantined=quarantined;return out;
    }
public:
    native_animation_jobs::MirrorPoseReceipt retain(const native_animation_jobs::Job& job,
            native_animation_jobs::Submission& submission,std::uint64_t now) noexcept {
        return pose_owner.submit(job,submission,now,[&](auto& destination) {
            return native_animation_jobs::reflect_original(reflection,job,destination,stance_parent_name,stance_parent_guid,6,pose_owner.parent_policy());
        });
    }
};
}
