#pragma once
#include "surface_probe.h"
#include <span>

namespace dingosdk::surface_probe {
// Internal fixed-size transaction for caller-supplied rays. The caller owns
// permissions, request identity and the VM budget. No borrowed Api or callback
// survives advance(), and this result never authorizes a native action.
template<class Context> class ClearanceBatch {
public:
    static constexpr std::size_t maximum_rays=128;
    enum class State { empty, pending, clear, rejected };
private:
    Context original_{}, previous_{};
    std::array<Segment,maximum_rays> rays_{};
    Exclusions excluded_{};
    std::size_t count_{}, completed_{};
    std::uint64_t deadline_{}, last_at_{};
    State state_{State::empty};
public:
    State state() const noexcept {return state_;}
    std::size_t completed() const noexcept {return completed_;}
    void cancel() noexcept {*this={};}
    bool begin(const Context& context,std::span<const Segment> rays,
               std::uint64_t now,std::uint64_t deadline) noexcept {
        cancel();
        state_=State::rejected;
        if(rays.empty() || rays.size()>maximum_rays || !context.fresh(now) ||
           deadline<=now || !context.fresh(deadline))return false;
        for(const auto& ray:rays) {
            if(!finite(ray.start) || !finite(ray.end))return false;
            double length_squared{};
            for(unsigned axis=0;axis<3;++axis) {
                const double delta=double(ray.end[axis])-ray.start[axis];
                length_squared+=delta*delta;
            }
            if(length_squared<=1e-12)return false;
        }
        original_=previous_=context;
        std::copy(rays.begin(),rays.end(),rays_.begin());
        count_=rays.size();deadline_=deadline;last_at_=now;
        state_=State::pending;
        return true;
    }
    // Continuity must authenticate the new callback against the original request,
    // including owner/world/self incarnations and physics/action episodes.
    // Pending rays and local exclusions survive a budget boundary, not authority.
    template<class Continues>
    State advance(const Api<Context>& api,const Context& context,
                  body_query::Budget& shared,Continues continues,Trace* trace=nullptr,
                  unsigned* rays_remaining=nullptr) noexcept {
        if(state_!=State::pending && state_!=State::clear)return state_;
        const auto reject=[&] {state_=State::rejected;return state_;};
        try {
            const auto valid=[&] {
                if(!api.now)return false;
                const auto now=api.now(api.user);
                if(now<last_at_ || now>=deadline_ || !original_.fresh(now) ||
                   !continues(original_,context,now) || !continues(previous_,context,now))return false;
                if(!exclusions_current(api,context,excluded_,trace))return false;
                const auto after=api.now(api.user);
                if(after<now || after>=deadline_ || !original_.fresh(after) ||
                   !continues(original_,context,after) || !continues(previous_,context,after))return false;
                last_at_=after;previous_=context;
                return true;
            };
            if(!valid())return reject();
            CastBudget budget{shared,false,false,deadline_,last_at_};
            while(completed_<count_) {
                if(!shared.remaining() || (rays_remaining && !*rays_remaining))return State::pending;
                if(rays_remaining)--*rays_remaining;
                if(trace)trace->ray=static_cast<unsigned>(completed_);
                bool clear{};
                (void)cast(api,context,rays_[completed_],excluded_,trace,&clear,false,nullptr,&budget);
                if(budget.expired || !valid())return reject();
                if(budget.exhausted)return State::pending;
                if(!clear)return reject();
                ++completed_;
            }
            // Recheck after the final result cleanup as well as when a caller
            // later asks whether a completed transaction is still current.
            if(!valid())return reject();
            state_=State::clear;
            return state_;
        }catch(...){return reject();}
    }
};
}
