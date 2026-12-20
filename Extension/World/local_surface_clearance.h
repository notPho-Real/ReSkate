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
                            std::uint64_t deadline) noexcept {
    batch.cancel();
    struct Request {
        Clearance& batch;std::span<const surface_probe::Segment> rays;
        std::uint64_t deadline;
    } request{batch,rays,deadline};
    const bool accepted=visit(original,[](void* user,const Api& api,const Context& context) noexcept {
        auto& r=*static_cast<Request*>(user);
        return r.batch.begin(context,r.rays,api.now(api.user),r.deadline);
    },&request);
    if(!accepted)batch.cancel();
    return accepted;
}
// Resolve a measured static face only once, inside the final authenticated
// query. A missing/blocked probe or spent budget leaves ordinary flight intact.
struct LandingProbe {
    std::optional<surface_probe::Vec> hint{};
    std::uint64_t deadline{};
    surface_probe::Hit face{};
    void sample(const Api& api,const Context& context,body_query::Budget& budget,unsigned& rays) noexcept {
        if(!hint || !rays || !budget.remaining() || !api.static_world_owner)return;
        const auto p=*hint;
        hint.reset();
        if(!surface_probe::finite(p))return;
        surface_probe::Segment segment{p,p};
        segment.start[1]+=.20f;segment.end[1]-=.20f;
        surface_probe::CastBudget casts{budget,false,false,deadline};
        surface_probe::Exclusions exclusions{};
        --rays;
        try {
            // Placement normally requests positions only. Verify measured
            // contact contracts without changing the shared editor API.
            auto measured=api;
            if(!measured.surface.contact_ready) {
                measured.surface=editor::surface_api(api.base,true);
                if(!measured.surface.contact_ready || measured.surface.world!=api.surface.world ||
                   measured.surface.ray!=api.surface.ray || measured.surface.release!=api.surface.release ||
                   measured.surface.scope_allocator!=api.surface.scope_allocator)return;
            }
            const auto hit=surface_probe::cast(measured,context,segment,exclusions,nullptr,nullptr,true,nullptr,&casts);
            if(hit && !casts.expired && !casts.exhausted && hit->world_owner.value &&
               std::hypot(hit->point[0]-p[0],hit->point[1]-p[1],hit->point[2]-p[2])<=.06f)face=*hit;
        } catch(...) {face={};}
    }
};
inline bool advance_clearance(const skater_control::Frame& original,Clearance& batch,
                              body_query::Budget& budget,unsigned& rays_remaining,
                              LandingProbe* landing=nullptr) noexcept {
    struct Request {Clearance& batch;body_query::Budget& budget;unsigned& rays;LandingProbe* landing;};
    Request request{batch,budget,rays_remaining,landing};
    const bool accepted=visit(original,[](void* user,const Api& api,const Context& context) noexcept {
        auto& r=*static_cast<Request*>(user);
        const bool pending=r.batch.state()==Clearance::State::pending;
        const auto state=r.batch.advance(api,context,r.budget,
            [](const Context& before,const Context& after,std::uint64_t now) noexcept {
                return continues(before,after,now);
            },nullptr,&r.rays);
        if(pending && state==Clearance::State::clear && r.landing)
            r.landing->sample(api,context,r.budget,r.rays);
        return state==Clearance::State::pending || state==Clearance::State::clear;
    },&request);
    // A closing-fence failure revokes even an otherwise completed footprint.
    if(!accepted && landing)*landing={};
    if(!accepted)batch.cancel();
    return accepted;
}
}
