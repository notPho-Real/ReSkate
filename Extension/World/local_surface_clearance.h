#pragma once
#include "local_surface_scope.h"
#include "surface_clearance.h"

namespace dingosdk::local_surface_scope {
using Clearance=surface_probe::ClearanceBatch<Context>;

// Only a live authenticated client callback can start or continue a batch.
// Future public callers must additionally bind this state to their plugin's
// input session and spend that plugin's shared query budget.
inline bool begin_clearance(const skater_control::Frame& original,Clearance& batch,
                            std::span<const surface_probe::Segment> rays,
                            std::uint64_t deadline,bool observe_hits=false) noexcept {
    batch.cancel();
    struct Request {
        Clearance& batch;std::span<const surface_probe::Segment> rays;
        std::uint64_t deadline;
        bool observe_hits;
    } request{batch,rays,deadline,observe_hits};
    const bool accepted=visit(original,[](void* user,const Api& api,const Context& context) noexcept {
        auto& r=*static_cast<Request*>(user);
        return r.batch.begin(context,r.rays,api.now(api.user),r.deadline,r.observe_hits);
    },&request);
    if(!accepted)batch.cancel();
    return accepted;
}
inline bool advance_clearance(const skater_control::Frame& original,Clearance& batch,
                              body_query::Budget& budget,unsigned& rays_remaining) noexcept {
    struct Request {Clearance& batch;body_query::Budget& budget;unsigned& rays;} request{batch,budget,rays_remaining};
    const bool accepted=visit(original,[](void* user,const Api& api,const Context& context) noexcept {
        auto& r=*static_cast<Request*>(user);
        const auto state=r.batch.advance(api,context,r.budget,
            [](const Context& before,const Context& after,std::uint64_t now) noexcept {
                return continues(before,after,now);
            },nullptr,&r.rays);
        return state==Clearance::State::pending || state==Clearance::State::clear;
    },&request);
    // A closing-fence failure revokes even an otherwise completed footprint.
    if(!accepted)batch.cancel();
    return accepted;
}
}
