#pragma once
#include "Engine/Game/Build/20260929/pose_parent_frame.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"
#include <cstring>

namespace dingosdk {
// ABI adapter for the existing native parent-frame pose kernel. All transform
// and child compensation work remains in that kernel. This only supplies its
// input job and retained native configuration on the owning serialized builder.
class NativePoseParentJobFunctions {
    std::uintptr_t base_{};
public:
    template<class Reader> bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        for(const auto& contract:a::job_contracts) {
            auto bytes=contract.bytes;
            if(!read(base+contract.rva,bytes) || bytes!=contract.bytes)return false;
        }
        std::uintptr_t type_name{};
        if(!read(base+a::job_type,type_name) || type_name!=base+a::job_type_name)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    friend class NativePoseParentFrameConfiguration;
#if defined(_WIN32)
    bool convert(std::uintptr_t builder,std::uintptr_t input,std::uintptr_t configuration,
                 std::uintptr_t& output) const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        using Input=void(*)(std::uintptr_t,std::uintptr_t);
        using Retain=void(*)(std::uintptr_t,std::uintptr_t);
        using Kernel=void(*)(std::uintptr_t,std::uintptr_t,std::int32_t);
        using Finish=std::uintptr_t*(*)(std::uintptr_t,std::uintptr_t*,std::uint32_t,std::uintptr_t*);
        const auto put=[](std::uintptr_t at,const auto& value) {
            std::memcpy(reinterpret_cast<void*>(at),&value,sizeof(value));
        };
        // The owner checked that no other command construction is in progress.
        // These are builder scratch fields, not animation or gameplay flags.
        put(builder+a::scratch_cursor,builder+a::scratch_begin);
        put(builder+a::scratch_depths,std::uint64_t{});
        reinterpret_cast<Input>(base_+a::job_input)(builder,input);
        std::uintptr_t cursor{};
        std::memcpy(&cursor,reinterpret_cast<const void*>(builder+a::scratch_cursor),sizeof(cursor));
        if(cursor!=builder+a::scratch_begin+2*sizeof(std::uintptr_t)) {
            // Discard only our unfinished scratch record. No result was
            // published and no configuration reference has been registered.
            put(builder+a::scratch_cursor,std::uintptr_t{});return false;
        }
        reinterpret_cast<Retain>(base_+a::job_retain)(builder,configuration);
        const auto payload=(cursor+sizeof(std::array<std::uint32_t,4>)+15)&~std::uintptr_t{15};
        const std::array<std::uint32_t,4> argument{a::argument_kind,0,
            static_cast<std::uint32_t>((payload+sizeof(configuration)-cursor-sizeof(argument))/8),0};
        put(cursor,argument);put(payload,configuration);
        put(builder+a::scratch_cursor,payload+sizeof(configuration));
        reinterpret_cast<Kernel>(base_+a::job_kernel)(
            builder,base_+a::conversion_kernel,std::int32_t{-1});
        std::uintptr_t typed{};
        const bool returned=reinterpret_cast<Finish>(base_+a::job_finish)(
            builder,&output,static_cast<std::uint32_t>(sizeof(std::uintptr_t)),&typed)==&output;
        if(!returned || !native_tag_binding_detail::pointer(output) ||
           !native_tag_binding_detail::pointer(typed) || typed<output+sizeof(std::uintptr_t) ||
           typed-output>=a::scratch_cursor)return false;
        put(typed,base_+a::job_type);return true;
    }
#else
    bool convert(std::uintptr_t,std::uintptr_t,std::uintptr_t,std::uintptr_t&) const=delete;
#endif
};
}
