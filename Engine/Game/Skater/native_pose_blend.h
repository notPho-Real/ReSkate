#pragma once
#include "Engine/Game/Skater/native_pose_source.h"
#include "Engine/Game/Skater/native_pose_trajectory.h"
#include <limits>

namespace dingosdk {
// This is a job constructor, not a pose writer or an immediate physics update.
// The original owning native evaluation must keep the builder, both input jobs,
// provider and definition alive until its scheduled work retires.
class NativePoseBlendFunctions {
    std::uintptr_t base_{};
    bool trajectory_bound_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_pose;
        base_=0;trajectory_bound_=false;
        if(!native_tag_binding_detail::pointer(base))return false;
        auto prefix=a::blend_pair_prefix;
        if(!read(base+a::blend_pair,prefix) || prefix!=a::blend_pair_prefix)return false;
        base_=base;
        const auto matches=[&](auto address,auto expected) {
            auto bytes=expected;return read(base+address,bytes) && bytes==expected;
        };
        std::uintptr_t evaluate{},kind{};
        trajectory_bound_=
            read(base+a::mask_type+a::mask_evaluate_slot,evaluate) && evaluate==base+a::mask_evaluate &&
            read(base+a::mask_type+a::mask_kind_slot,kind) && kind==base+a::mask_kind &&
            matches(a::mask_kind,a::mask_kind_prefix) &&
            matches(a::blend_masked,a::blend_masked_prefix) &&
            matches(a::mask_construct,a::mask_construct_prefix) &&
            matches(a::mask_destroy,a::mask_destroy_prefix) &&
            matches(a::mask_evaluate,a::mask_evaluate_prefix) &&
            matches(a::mask_kernel,a::mask_kernel_prefix) &&
            matches(a::trajectory_descriptor,a::trajectory_descriptor_prefix) &&
            matches(a::delta_descriptor,a::delta_descriptor_prefix);
        return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
    bool trajectory_bound(std::uintptr_t base) const noexcept {return bound(base) && trajectory_bound_;}
private:
    friend class NativeActorExecution;
    friend class NativePoseLiveReflection;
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
    bool blend_preserving_trajectory(std::uintptr_t builder,const std::array<std::uintptr_t,2>& pair,
            std::uintptr_t first,std::uintptr_t second,float weight,
            const NativePoseTrajectorySets& sets,std::uintptr_t& output) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        if(!trajectory_bound_)return false;
        using Construct=void*(*)(void*,float,float,std::int32_t,std::int32_t);
        using Destroy=void(*)(void*);
        using Blend=std::uintptr_t*(*)(std::uintptr_t*,std::uintptr_t,const std::uintptr_t*,
            std::uintptr_t,std::uintptr_t,void*,float,std::uint8_t,std::int32_t);
        alignas(16) std::array<unsigned char,a::mask_size> storage{};
        const auto mask=reinterpret_cast<Construct>(base_+a::mask_construct)(
            storage.data(),weight,0.f,sets.indices[0],sets.indices[1]);
        if(mask!=storage.data())return false;
        const bool returned=reinterpret_cast<Blend>(base_+a::blend_masked)(
            &output,builder,pair.data(),first,second,mask,1.f,0,
            std::numeric_limits<std::int32_t>::min())==&output;
        reinterpret_cast<Destroy>(base_+a::mask_destroy)(mask);
        return returned;
    }
#else
    bool blend_preserving_trajectory(std::uintptr_t,const std::array<std::uintptr_t,2>&,
            std::uintptr_t,std::uintptr_t,float,const NativePoseTrajectorySets&,std::uintptr_t&) const=delete;
    bool blend(std::uintptr_t,const std::array<std::uintptr_t,2>&,std::uintptr_t,
               std::uintptr_t,float,std::uintptr_t&) const=delete;
#endif
};
}
