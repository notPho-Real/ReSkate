#pragma once
#include "Engine/Game/Skater/native_pose_source.h"

namespace dingosdk {
struct NativePoseSubmissionArguments {
    std::uintptr_t output{},builder{},job{},destination{},view{},profile{};
};
struct NativePoseSubmissionResult {
    std::uintptr_t native_result{};
    bool composed{};
    // This authenticates the original destination/source after return on either
    // route. Composition remains a separate receipt; an unchanged original
    // can be current without claiming that any owned pose was submitted.
    bool source_current_after_return{};
};
// Authentication for the three native physical model callers. It does not
// install a hook, retain a model, or grant a cross-thread evaluation lifetime.
class NativePoseSubmissionBinding {
    std::uintptr_t base_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_pose;
        base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        auto prefix=a::submit_prefix;
        if(!read(base+a::submit,prefix) || prefix!=a::submit_prefix)return false;
        for(std::size_t i=0;i<a::submit_call_sites.size();++i) {
            auto call=a::submit_call_prefixes[i];
            if(!read(base+a::submit_call_sites[i],call) || call!=a::submit_call_prefixes[i])return false;
        }
        base_=base;return true;
    }
    bool accepts(std::uintptr_t base,std::uintptr_t caller) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        if(!base_ || base_!=base)return false;
        for(auto site:a::submit_call_sites)if(caller==base+site+5)return true;
        return false;
    }
};
namespace native_pose_submission_detail {
inline bool same_source(const NativePoseSource& a,const NativePoseSource& b) noexcept {
    return a.view==b.view && a.source_view==b.source_view && a.cell==b.cell &&
        a.runtime==b.runtime && a.feature==b.feature && a.provider==b.provider &&
        a.pose==b.pose && a.definition==b.definition && a.key==b.key && a.inheritance==b.inheritance;
}
}
// Wrap the original native submission on its owning thread. The caller must
// authenticate the current local owner and provide its exact model view. The
// composer may construct jobs only in this builder, while retaining its actor
// and source asset. Native animation events were dispatched before this boundary;
// newly queued events must follow the later native dispatch/retirement lifecycle.
// A successful composition means a job was submitted, never stance completion.
template<class Reader,class Compose,class Original>
NativePoseSubmissionResult with_native_pose_submission(Reader&& read,
        const NativePoseSubmissionBinding& binding,std::uintptr_t base,std::uintptr_t caller,
        std::uintptr_t local_view,const NativePoseSubmissionArguments input,
        Compose&& compose,Original&& original) noexcept {
    namespace a=game::build::v20260929::native_pose;
    namespace n=game::build::v20260929::native_actor;
    using native_tag_binding_detail::pointer;
    const auto ordinary_profile=[&]() {
        std::uintptr_t type{};std::uint8_t queued{};
        return pointer(input.profile) && read(input.profile,type) && type==base+a::submit_profile_type &&
            read(input.profile+a::submit_queued,queued) && queued==0;
    };
    std::array<unsigned char,a::submit_profile_size> profile{};
    const auto profile_unchanged=[&]() {
        auto current=profile;return read(input.profile,current) && current==profile;
    };
    NativePoseSubmissionResult result;
    auto job=input.job;
    std::optional<NativePoseSource> source;
    std::uintptr_t empty{};std::uint32_t header{};
    if(binding.accepts(base,caller) && pointer(local_view) && input.view==local_view &&
       pointer(input.output) && pointer(input.builder) && pointer(input.job) &&
       pointer(input.destination) && ordinary_profile() && read(input.profile,profile) &&
       read(base+n::null_pose,empty) && input.job!=empty && read(input.job,header)) {
        source=read_native_pose_source(read,base,local_view);
        if(source && source->pose==input.destination) {
            // Only the job argument may change. The original keeps its output
            // slot, destination, view, builder and complete native profile.
            const auto candidate=compose(input,*source);
            const auto after=read_native_pose_source(read,base,local_view);
            if(candidate && pointer(*candidate) && *candidate!=input.job && *candidate!=empty && read(*candidate,header) &&
               profile_unchanged() && after && native_pose_submission_detail::same_source(*source,*after)) {
                job=*candidate;result.composed=true;
            }
        } else source.reset();
    }
    result.native_result=original(input.output,input.builder,job,input.destination,input.view,input.profile);
    if(source && result.native_result==input.output && profile_unchanged()) {
        const auto after=read_native_pose_source(read,base,local_view);
        result.source_current_after_return=after && source &&
            native_pose_submission_detail::same_source(*source,*after);
    }
    return result;
}
}
