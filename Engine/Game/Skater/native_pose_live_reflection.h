#pragma once
#include "Engine/Game/Skater/native_clip_pose.h"
#include "Engine/Game/Build/20260929/pose_reflection.h"

namespace dingosdk {
enum class NativePoseParentPolicy { convert,inherit };
struct NativePoseLiveReflectionResult {
    NativePoseSubmissionResult submission{};
    bool prepared{},mirrored{},parent_converted{},retired{};
    NativePoseParentPolicy parent_policy{NativePoseParentPolicy::convert};
    bool parent_satisfied() const noexcept {
        return (parent_policy==NativePoseParentPolicy::convert && parent_converted) ||
            (parent_policy==NativePoseParentPolicy::inherit && !parent_converted);
    }
};
// Compose an original native job through the existing mirror and parent-frame
// kernels. The caller owns the model job and resident configuration lease.
// No actor is replayed, graph child replaced, event dispatched or stance claimed.
// Both branches start with the same original job. Unlike a new authored clip,
// this permits a zero trajectory weight only when native mirroring preserves
// the protected channels' activity. A provider exclusion alone cannot prove it.
// Keep the derived provider and configuration alive through original submission.
struct NativePoseReflectionProfile {
    std::uintptr_t map{},flags{},types{},rig{};
    std::int32_t trajectory_joint{},joint_count{};
    std::array<std::array<std::int32_t,5>,2> descriptors{};
    bool operator==(const NativePoseReflectionProfile&) const=default;
};
template<class Reader>
std::optional<NativePoseReflectionProfile> read_native_pose_reflection_profile(Reader&& read,std::uintptr_t base,
        const NativePoseParentFrameBinding& binding) noexcept {
    namespace p=game::build::v20260929::native_pose;
    namespace a=game::build::v20260929::pose_reflection;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(binding.definition) || binding.count>binding.children.size() ||
       binding.parent<0 || binding.parent>=4096 || binding.activity<0 || binding.activity>=4096)return std::nullopt;
    for(unsigned i=0;i<binding.count;++i)
        if(binding.children[i]<0 || binding.children[i]>=4096)return std::nullopt;
    for(const auto& pin:a::contracts) {
        auto bytes=pin.bytes;
        if(!read(base+pin.rva,bytes) || bytes!=pin.bytes)return std::nullopt;
    }
    const auto snapshot=[&]()->std::optional<NativePoseReflectionProfile> {
        NativePoseReflectionProfile out;
        std::uintptr_t table{},getter{};
        if(!read(binding.definition,table) || table!=base+p::trajectory_definition_type)return std::nullopt;
        constexpr std::array slots{a::mirror_map_slot,a::mirror_flags_slot,a::mirror_types_slot,a::rig_slot};
        constexpr std::array methods{a::mirror_map_getter,a::mirror_flags_getter,a::mirror_types_getter,a::rig_getter};
        constexpr std::array fields{a::mirror_map,a::mirror_flags,a::mirror_types,a::rig};
        const std::array outputs{&out.map,&out.flags,&out.types,&out.rig};
        for(unsigned i=0;i<slots.size();++i)
            if(!read(table+slots[i],getter) || getter!=base+methods[i] ||
               !read(binding.definition+fields[i],*outputs[i]) || !pointer(*outputs[i]))return std::nullopt;
        if(!read(out.rig+a::rig_trajectory_joint,out.trajectory_joint) ||
           !read(out.rig+a::rig_joint_count,out.joint_count) ||
           out.trajectory_joint<0 || out.joint_count<1 || out.joint_count>1024 ||
           out.trajectory_joint>=out.joint_count || binding.parent>=out.joint_count)return std::nullopt;
        for(unsigned i=0;i<binding.count;++i)if(binding.children[i]>=out.joint_count)return std::nullopt;
        for(unsigned set=0;set<out.descriptors.size();++set) {
            auto& descriptor=out.descriptors[set];
            if(!read(binding.definition+p::trajectory_descriptor_fields[set],descriptor) || descriptor[3]<0 ||
               descriptor[4]<1 || descriptor[4]>64 || descriptor[3]>4096-descriptor[4])return std::nullopt;
            const auto protected_channel=[&](std::int32_t channel) {
                return channel>=descriptor[3] && channel<descriptor[3]+descriptor[4];
            };
            if(protected_channel(binding.activity))return std::nullopt;
            const auto joint=[&](std::int32_t index) {
                return !protected_channel(3*index) && !protected_channel(3*index+1) &&
                    !protected_channel(3*index+2);
            };
            if(!joint(binding.parent))return std::nullopt;
            for(unsigned i=0;i<binding.count;++i)if(!joint(binding.children[i]))return std::nullopt;
            for(auto index=descriptor[3];index<descriptor[3]+descriptor[4];++index) {
                std::int32_t paired{};
                if(!read(out.map+static_cast<std::uintptr_t>(index)*sizeof(paired),paired) ||
                   paired!=index)return std::nullopt;
            }
        }
        return out;
    };
    const auto first=snapshot(),second=snapshot();
    return first && second && *first==*second?first:std::nullopt;
}
class NativePoseLiveReflection {
    NativePoseParentFrameConfiguration parent_;
    std::uint64_t last_serial_{};
public:
    bool empty() const noexcept {return parent_.reusable();}
    template<class Reader,class Calls,class Current,class Submission>
    NativePoseLiveReflectionResult compose(Reader&& read,Calls& calls,Current&& current,
            std::uintptr_t base,std::uintptr_t view,std::uint64_t serial,
            std::uintptr_t configuration,const std::array<std::uint32_t,4>& guid,
            Submission& submission,NativePoseParentPolicy parent_policy=NativePoseParentPolicy::convert) noexcept {
        namespace a=game::build::v20260929::native_actor;
        using native_tag_binding_detail::pointer;
        NativePoseLiveReflectionResult result;result.parent_policy=parent_policy;
        bool submitted{};
        const auto source=current()?read_native_pose_source(read,base,view):std::nullopt;
        const auto same_source=[&] {
            if(!current() || !source)return false;
            const auto after=read_native_pose_source(read,base,view);
            return after && native_pose_submission_detail::same_source(*source,*after);
        };
        const auto finish_original=[&] {
            if(!submitted){submitted=true;result.submission=submission.finish();}
        };
        const bool convert=parent_policy==NativePoseParentPolicy::convert;
        const bool policy_valid=convert || parent_policy==NativePoseParentPolicy::inherit;
        if(policy_valid && empty() && serial && serial>last_serial_ && pointer(configuration) &&
           guid!=std::array<std::uint32_t,4>{} && calls.bound(base) &&
           calls.mirror.bound(base) && calls.blend.trajectory_bound(base) &&
           calls.parent.bound(base) && (!convert || calls.parent_job.bound(base)) && source && same_source()) {
            last_serial_=serial;
            with_native_pose_construction(read,calls.construction,base,*source,0,[&](auto context) {
                const auto constructing=[&](auto at,auto& value) {
                    return native_clip_pose_detail::local_read(at,value,context,5*sizeof(std::uintptr_t)) ||
                        read(at,value);
                };
                result.prepared=parent_.open(constructing,calls.parent,same_source,base,
                    configuration,guid,context,view);
                const auto binding=parent_.binding(read,same_source);
                if(result.prepared && binding) {
                    const std::array<std::uintptr_t,2> pair{binding->provider,binding->definition};
                    const auto native_profile=read_native_pose_reflection_profile(read,base,*binding);
                    const auto profile=[&] {
                        return same_source() && read_native_pose_trajectory_sets(read,base,pair).has_value() &&
                            native_profile && read_native_pose_reflection_profile(read,base,*binding)==native_profile &&
                            parent_.binding(read,same_source)==binding;
                    };
                    if(profile()) {
                        submitted=true;bool composed_once{};
                        result.submission=submission.finish([&](const NativePoseSubmissionArguments& input,
                                const NativePoseSource& observed)->std::optional<std::uintptr_t> {
                            if(composed_once)return std::nullopt;
                            composed_once=true;
                            if(input.view!=view || !native_pose_submission_detail::same_source(observed,*source) ||
                               !profile())return std::nullopt;
                            std::uintptr_t empty{},cursor{},output{};std::uint32_t header{};
                            namespace p=game::build::v20260929::pose_parent_frame;
                            if(!pointer(input.builder) || !pointer(input.job) ||
                               !read(base+a::null_pose,empty) || input.job==empty || !read(input.job,header) ||
                               !read(input.builder+p::scratch_cursor,cursor) || cursor)return std::nullopt;
                            const auto valid_job=[&](std::uintptr_t job,std::uintptr_t previous) {
                                return pointer(job) && job!=previous && job!=empty && read(job,header) &&
                                    read(input.builder+p::scratch_cursor,cursor) && !cursor && profile();
                            };
                            result.mirrored=calls.mirror.mirror_generic(input.builder,input.job,*native_profile,output) &&
                                valid_job(output,input.job);
                            if(!result.mirrored)return std::nullopt;
                            const std::array<std::uintptr_t,3> evaluation{input.builder,view,0};
                            const auto at=reinterpret_cast<std::uintptr_t>(evaluation.data());
                            const auto evaluating=[&](auto address,auto& value) {
                                return native_clip_pose_detail::local_read(address,value,at,sizeof(evaluation)) ||
                                    read(address,value);
                            };
                            auto transformed=output;
                            if(convert) {
                                const auto converted=parent_.compose(evaluating,calls.parent_job,profile,at,output,serial);
                                result.parent_converted=converted && valid_job(*converted,output);
                                if(!result.parent_converted)return std::nullopt;
                                transformed=*converted;
                            }
                            // Inheritance retains the mirrored parent's native frame.
                            // It is an explicit choice, never a fallback after failure.
                            std::uintptr_t blended{};
                            // Both branches inherit trajectory activity from this same
                            // original job. Self-pairing and disjoint conversion prevent
                            // a solely active transformed trajectory from bypassing zero.
                            const auto& destination=pair;
                            const auto sets=read_native_pose_trajectory_sets(read,base,pair);
                            if(!sets || !calls.blend.blend_preserving_trajectory(input.builder,destination,
                                   input.job,transformed,1.f,*sets,blended) ||
                               !valid_job(blended,transformed) || blended==input.job ||
                               read_native_pose_trajectory_sets(read,base,pair)!=sets)return std::nullopt;
                            return blended;
                        });
                    }
                }
                finish_original();
                // Even cancellation after submission cannot release a new owner's
                // objects: close authenticates only this exact private ownership.
                return parent_.close(read,calls.parent);
            },false);
        }
        finish_original();
        result.retired=empty();
        return result;
    }
};
}
