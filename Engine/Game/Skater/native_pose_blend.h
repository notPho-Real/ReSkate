#pragma once
#include "Engine/Game/Skater/native_pose_source.h"
#include <limits>

namespace dingosdk {
// This is a job constructor, not a pose writer or an immediate physics update.
// The original owning native evaluation must keep the builder, both input jobs,
// provider and definition alive until its scheduled work retires.
class NativePoseBlendFunctions {
    std::uintptr_t base_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_pose;
        base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        auto prefix=a::blend_pair_prefix;
        if(!read(base+a::blend_pair,prefix) || prefix!=a::blend_pair_prefix)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    friend class NativeActorExecution;
#if defined(_WIN32)
    bool blend(std::uintptr_t builder,const std::array<std::uintptr_t,2>& pair,
               std::uintptr_t first,std::uintptr_t second,float second_weight,
               std::uintptr_t& output) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        using Blend=std::uintptr_t*(*)(std::uintptr_t*,std::uintptr_t,const std::uintptr_t*,
            std::uintptr_t,std::uintptr_t,float,float,std::uint8_t,std::int32_t);
        // Preserve the ordinary native caller's fixed profile. The final
        // sentinel disables a pose-channel override of the supplied weight.
        return reinterpret_cast<Blend>(base_+a::blend_pair)(&output,builder,pair.data(),
            first,second,second_weight,0.f,0,std::numeric_limits<std::int32_t>::min())==&output;
    }
#else
    bool blend(std::uintptr_t,const std::array<std::uintptr_t,2>&,std::uintptr_t,
               std::uintptr_t,float,std::uintptr_t&) const=delete;
#endif
};
}
