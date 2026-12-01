#pragma once
#include "Engine/Game/Skater/native_pose_source.h"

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
#if defined(_WIN32)
    bool mirror(std::uintptr_t builder,const std::array<std::uintptr_t,2>& pair,
                std::uintptr_t input,std::uintptr_t& output) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        using Mirror=std::uintptr_t*(*)(std::uintptr_t*,std::uintptr_t,const std::uintptr_t*,std::uintptr_t);
        return reinterpret_cast<Mirror>(base_+a::mirror_job)(&output,builder,pair.data(),input)==&output;
    }
#else
    bool mirror(std::uintptr_t,const std::array<std::uintptr_t,2>&,std::uintptr_t,std::uintptr_t&) const=delete;
#endif
};
}
