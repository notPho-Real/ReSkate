#pragma once
#include "Engine/Game/Skater/native_pose_source.h"
#include "Engine/Game/Build/20260929/pose_reflection.h"

namespace dingosdk {
// Native pose-job mirroring; no persistent stance or transform is written.
// The owning evaluation keeps the job builder and rig interfaces alive.
class NativePoseMirrorFunctions {
    std::uintptr_t base_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_pose;
        base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        auto prefix=a::mirror_job_prefix;
        if(!read(base+a::mirror_job,prefix) || prefix!=a::mirror_job_prefix)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    friend class NativeActorExecution;
    friend class NativePoseLiveReflection;
#if defined(_WIN32)
    template<class Profile>
    bool mirror_generic(std::uintptr_t builder,std::uintptr_t input,
            const Profile& profile,std::uintptr_t& output) const noexcept {
        namespace a=game::build::v20260929::pose_reflection;
        using Mirror=std::uintptr_t*(*)(std::uintptr_t*,std::uintptr_t,std::uintptr_t,
            std::int32_t,std::int32_t,std::int32_t,std::uintptr_t,std::uintptr_t,std::uintptr_t);
        // The owner authenticated these current definition maps and both active
        // trajectory descriptors. Keep all of them alive through submission.
        return reinterpret_cast<Mirror>(base_+a::mirror_job)(&output,builder,input,
            profile.descriptors[1][3],profile.trajectory_joint,profile.joint_count,
            profile.map,profile.flags,profile.types)==&output;
    }
    bool mirror(std::uintptr_t builder,const std::array<std::uintptr_t,2>& pair,
                std::uintptr_t input,std::uintptr_t& output) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        using Mirror=std::uintptr_t*(*)(std::uintptr_t*,std::uintptr_t,const std::uintptr_t*,std::uintptr_t);
        return reinterpret_cast<Mirror>(base_+a::mirror_job)(&output,builder,pair.data(),input)==&output;
    }
#else
    template<class Profile> bool mirror_generic(std::uintptr_t,std::uintptr_t,const Profile&,std::uintptr_t&) const=delete;
    bool mirror(std::uintptr_t,const std::array<std::uintptr_t,2>&,std::uintptr_t,std::uintptr_t&) const=delete;
#endif
};
}
