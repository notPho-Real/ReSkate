#pragma once
#include "Engine/Game/Skater/native_pose_submission.h"
#include <cmath>

namespace dingosdk {
// A snapshot of one model's membership in the currently executing native batch.
// It grants no lifetime outside that callback and is not a physics/input step.
struct NativePoseJob {
    std::uintptr_t batch{},entries{},entry{},model{},view{};
    std::uint32_t count{},index{};
    float delta{};
    bool operator==(const NativePoseJob&) const = default;
};
template<class Reader>
std::optional<NativePoseJob> read_native_pose_job(Reader&& read,std::uintptr_t batch,
                                                std::uintptr_t view) noexcept {
    namespace a=game::build::v20260929::native_pose;
    using native_tag_binding_detail::pointer;
    if(!pointer(batch) || !pointer(view) || view<a::model_view)return std::nullopt;
    NativePoseJob result;result.batch=batch;result.view=view;result.model=view-a::model_view;
    // This is a bounded admission policy, not a claim about the game's limit.
    if(!pointer(result.model) || !read(batch+a::batch_entries,result.entries) || !pointer(result.entries) ||
       !read(batch+a::batch_count,result.count) || !result.count || result.count>256)return std::nullopt;
    unsigned matches{};
    for(std::uint32_t i=0;i<result.count;++i) {
        std::uintptr_t entry{},model{};
        if(!read(result.entries+i*sizeof(std::uintptr_t),entry) || !pointer(entry) ||
           !read(entry+a::entry_model,model) || !pointer(model))return std::nullopt;
        if(model==result.model) {
            if(++matches!=1)return std::nullopt;
            result.entry=entry;result.index=i;
            if(!read(entry+a::entry_delta,result.delta) || !std::isfinite(result.delta) ||
               result.delta<0 || result.delta>8)return std::nullopt;
        }
    }
    std::uintptr_t entries{},entry{},model{};std::uint32_t count{};float delta{};
    if(matches!=1 || !read(batch+a::batch_entries,entries) || entries!=result.entries ||
       !read(batch+a::batch_count,count) || count!=result.count ||
       !read(entries+result.index*sizeof(std::uintptr_t),entry) || entry!=result.entry ||
       !read(entry+a::entry_model,model) || model!=result.model ||
       !read(entry+a::entry_delta,delta) || delta!=result.delta)return std::nullopt;
    return result;
}
class NativePoseJobBinding {
    std::uintptr_t base_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_pose;
        base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        for(std::size_t i=0;i<a::model_jobs.size();++i) {
            auto bytes=a::model_job_prefixes[i];
            if(!read(base+a::model_jobs[i],bytes) || bytes!=a::model_job_prefixes[i])return false;
        }
        base_=base;return true;
    }
    bool accepts(std::uintptr_t base,unsigned route,std::uintptr_t caller) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        return base_ && base==base_ && route<a::submit_call_sites.size() &&
            caller==base+a::submit_call_sites[route]+5;
    }
};
// Use a thread-local head in the runtime adapter. Even an invalid nested batch
// masks its parent. The native call alone owns the stack scope; never cache it.
class NativePoseJobScope {
    NativePoseJobScope*& head_;
    NativePoseJobScope* parent_{};
    std::optional<NativePoseJob> job_;
    std::uint64_t serial_{};
    unsigned route_{};
    bool claimed_{};
public:
    NativePoseJobScope(NativePoseJobScope*& head,std::optional<NativePoseJob> job,
                       unsigned route,std::uint64_t serial) noexcept
        :head_(head),parent_(head),job_(job),serial_(serial),route_(route) {head_=this;}
    ~NativePoseJobScope() {head_=parent_;}
    NativePoseJobScope(const NativePoseJobScope&)=delete;
    NativePoseJobScope& operator=(const NativePoseJobScope&)=delete;
    std::uint64_t serial() const noexcept {return serial_;}
    const std::optional<NativePoseJob>& job() const noexcept {return job_;}
    template<class Reader>
    bool current(Reader&& read) const noexcept {
        return head_==this && job_ && read_native_pose_job(read,job_->batch,job_->view)==job_;
    }
    template<class Reader>
    bool claim(Reader&& read,const NativePoseJobBinding& binding,std::uintptr_t base,
               std::uintptr_t caller,std::uintptr_t view) noexcept {
        if(claimed_ || !serial_ || !job_ || view!=job_->view ||
           !binding.accepts(base,route_,caller) || !current(read))return false;
        claimed_=true;return true;
    }
};

// The client can hold its owner/cancellation lock across composition AND native
// submission. Calling finish twice cannot execute or advance anything twice.
// A scope exit still forwards the exact original if the client declines it.
template<class Reader,class Original,class Current>
class NativePoseContinuation {
    Reader& read_;
    Original& original_;
    Current& current_;
    const NativePoseSubmissionBinding& binding_;
    std::uintptr_t base_{},caller_{},view_{};
    NativePoseSubmissionArguments input_;
    NativePoseSubmissionResult result_{};
    bool finished_{};
public:
    NativePoseContinuation(Reader& read,Original& original,Current& current,
            const NativePoseSubmissionBinding& binding,std::uintptr_t base,
            std::uintptr_t caller,std::uintptr_t view,NativePoseSubmissionArguments input) noexcept
        :read_(read),original_(original),current_(current),binding_(binding),
         base_(base),caller_(caller),view_(view),input_(input) {}
    ~NativePoseContinuation() {finish();}
    NativePoseContinuation(const NativePoseContinuation&)=delete;
    NativePoseContinuation& operator=(const NativePoseContinuation&)=delete;
    const NativePoseSubmissionArguments& arguments() const noexcept {return input_;}
    template<class Compose>
    NativePoseSubmissionResult finish(Compose&& compose) noexcept {
        if(finished_)return result_;
        finished_=true;
        result_=with_native_pose_submission(read_,binding_,base_,caller_,view_,input_,
            [&](const auto& input,const auto& source)->std::optional<std::uintptr_t> {
                if(!current_())return std::nullopt;
                const auto job=compose(input,source);
                return current_()?job:std::nullopt;
            },original_);
        result_.source_current_after_return=result_.source_current_after_return && current_();
        return result_;
    }
    NativePoseSubmissionResult finish() noexcept {
        return finish([](const auto&,const auto&)->std::optional<std::uintptr_t>{return std::nullopt;});
    }
};
}
