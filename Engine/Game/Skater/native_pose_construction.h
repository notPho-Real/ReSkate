#pragma once
#include "Engine/Game/Skater/native_pose_submission.h"
#include "Engine/Game/Skater/native_pose_channel_exclusion.h"
#include <cstring>

namespace dingosdk {
template<class Reader,class Calls,class Use>
bool with_native_pose_construction(Reader&&,Calls&,std::uintptr_t,
    const NativePoseSource&,std::uintptr_t,Use&&,bool exclude_trajectory=false) noexcept;
class NativePoseConstructionFunctions {
    std::uintptr_t base_{};
    NativePoseChannelExclusion exclusion_;
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_pose;
        base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        const auto matches=[&](std::uintptr_t at,const auto& expected) {
            auto actual=expected;return read(at,actual) && actual==expected;
        };
        if(!matches(base+a::construction_pair,a::construction_pair_prefix) ||
           !matches(base+a::construction_pair_release,a::construction_pair_release_prefix) ||
           !matches(base+a::construction_pose_retain,a::construction_pose_retain_prefix) ||
           !matches(base+a::construction_pose_release,a::construction_pose_release_prefix))return false;
        exclusion_.bind(read,base);base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    template<class Reader,class Calls,class Use>
    friend bool with_native_pose_construction(Reader&&,Calls&,std::uintptr_t,
        const NativePoseSource&,std::uintptr_t,Use&&,bool) noexcept;
#if defined(_WIN32)
    template<class Reader>
    bool exclude_trajectory(Reader&& read,std::uintptr_t base,
            const std::array<std::uintptr_t,2>& pair) const noexcept {
        const auto write=[](std::uintptr_t at,const auto& value) noexcept {
            std::memcpy(reinterpret_cast<void*>(at),&value,sizeof(value));return true;
        };
        return exclusion_.exclude_trajectory(read,write,base,pair);
    }
    bool derive(std::uintptr_t definition,std::array<std::uintptr_t,2>& pair) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        using Derive=std::uintptr_t*(*)(std::uintptr_t*,std::uintptr_t,std::uintptr_t,std::uintptr_t);
        return reinterpret_cast<Derive>(base_+a::construction_pair)(pair.data(),definition,0,0)==pair.data();
    }
    void release_pair(std::array<std::uintptr_t,2>& pair) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        using Release=void(*)(std::uintptr_t*);
        reinterpret_cast<Release>(base_+a::construction_pair_release)(pair.data());
    }
    void retain_pose(std::uintptr_t pose) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        using Retain=int(*)(std::uintptr_t);
        reinterpret_cast<Retain>(base_+a::construction_pose_retain)(pose);
    }
    void release_pose(std::uintptr_t pose) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        using Release=int(*)(std::uintptr_t);
        reinterpret_cast<Release>(base_+a::construction_pose_release)(pose);
    }
#else
    bool derive(std::uintptr_t,std::array<std::uintptr_t,2>&) const=delete;
    void release_pair(std::array<std::uintptr_t,2>&) const=delete;
    void retain_pose(std::uintptr_t) const=delete;
    void release_pose(std::uintptr_t) const=delete;
#endif
};
// Enter only within the current local model's serialized native animation job.
// The caller holds that job/model/source lifetime before this function starts.
// Retaining a pose and derived provider does not retain the asset or model view.
// use consumes the construction context synchronously and records ownership of
// any returned controller, even if a later source recheck rejects the result.
template<class Reader,class Calls,class Use>
bool with_native_pose_construction(Reader&& read,Calls& calls,std::uintptr_t base,
        const NativePoseSource& source,std::uintptr_t parameters,Use&& use,bool exclude_trajectory) noexcept {
    using native_tag_binding_detail::pointer;
    const auto current=[&]() {
        const auto value=read_native_pose_source(read,base,source.view);
        return value && native_pose_submission_detail::same_source(*value,source);
    };
    if(!calls.bound(base) || source.provider!=source.definition ||
       (parameters && !pointer(parameters)) || !current())return false;
    calls.retain_pose(source.pose);
    struct PoseCleanup {
        Calls& calls;std::uintptr_t pose;
        ~PoseCleanup(){calls.release_pose(pose);}
    } pose_cleanup{calls,source.pose};
    std::array<std::uintptr_t,2> pair{};
    const bool derived=calls.derive(source.definition,pair);
    struct PairCleanup {
        Calls& calls;std::array<std::uintptr_t,2>& pair;
        ~PairCleanup(){calls.release_pair(pair);}
    } pair_cleanup{calls,pair};
    if(!derived || !pointer(pair[0]) || pair[1]!=source.definition || !current())return false;
    if(exclude_trajectory) {
        if constexpr(requires {calls.exclude_trajectory(read,base,pair);}) {
            if(!calls.exclude_trajectory(read,base,pair) || !current())return false;
        } else return false;
    }
    const std::array<std::uintptr_t,5> context{source.pose,pair[0],pair[1],parameters,source.view};
    const bool result=use(reinterpret_cast<std::uintptr_t>(context.data()));
    return current() && result;
}
}
