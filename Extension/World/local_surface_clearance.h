#pragma once
#include "local_surface_scope.h"
#include "surface_clearance.h"
#include "Extension/Skater/landing_pitch.h"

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
    std::optional<surface_probe::Vec> outward{};
    // Diagnostics only: what the wall ray met, whether or not it was accepted.
    std::optional<surface_probe::Hit> met{};
    const char* refused="";
    // The three terminal strips select a measurement direction only. The
    // sweep must clear before sampling, and the resulting normal must
    // independently agree with these strips before a native submission.
    void corridor(const std::array<surface_probe::Segment,3>& tail) noexcept {
        outward.reset();
        if(!hint || !surface_probe::finite(*hint))return;
        const auto& p=*hint;
        const float dx=tail[0].end[0]-p[0],dz=tail[0].end[2]-p[2];
        const float length=std::hypot(dx,dz);
        if(!(std::abs(length-.12f)<.005f))return;
        const float x=dx/length,z=dz/length;
        constexpr std::array<float,3> lanes{0,.30f,-.30f};
        for(std::size_t i=0;i<tail.size();++i) {
            const auto& a=tail[i].start;
            const auto& b=tail[i].end;
            if(!(std::abs((a[0]-p[0])-dx+z*lanes[i])<.005f &&
                 std::abs((a[2]-p[2])-dz-x*lanes[i])<.005f &&
                 std::abs(a[1]-p[1]-1.60f)<.005f && std::abs(b[1]-p[1]-.12f)<.005f &&
                 std::abs(b[0]-a[0])<.005f && std::abs(b[2]-a[2])<.005f))return;
        }
        outward=surface_probe::Vec{x,0,z};
    }
    // The sweep is clear, but no ray was left to measure the wall with.
    bool waiting() const noexcept {return outward && hint;}
    // Intent comes from the caller even if the last strip was truncated
    // or reordered. A plain landing hint may still request the vertical ray.
    bool prepare(bool require_lip,unsigned count,const std::array<surface_probe::Segment,3>& tail) noexcept {
        outward.reset();
        if(count>=45)corridor(tail);
        return !require_lip || outward.has_value();
    }
    // A caller beside a wall names the way out of it instead of terminal strips.
    // It selects the one measurement's direction only, as they do.
    bool beside(const surface_probe::Vec& way) noexcept {
        outward.reset();
        const float length=std::hypot(way[0],way[2]);
        if(!hint || !surface_probe::finite(*hint) || !surface_probe::finite(way) || !(std::abs(way[1])<.001f) ||
           !(std::abs(length-1)<.01f))return false;
        outward=surface_probe::Vec{way[0]/length,0,way[2]/length};
        return true;
    }
    // The motion's own checks still hold an unguided move to a steeper wall.
    bool lip() const noexcept {return outward && face.world_owner.value && face.normal[1]<landing_pitch::greatest_lean;}
    void sample(const Api& api,const Context& context,body_query::Budget& budget,unsigned& rays) noexcept {
        if(!hint || !rays || !budget.remaining() || !api.static_world_owner)return;
        const auto p=*hint;
        hint.reset();
        if(!surface_probe::finite(p))return;
        surface_probe::Segment segment{p,p};
        if(outward) {
            // A vertical query can run parallel to a vertical wall. Spend
            // the same single ray across the wall at the requested height.
            for(unsigned i=0;i<3;++i) {
                segment.start[i]+=.12f*(*outward)[i];
                segment.end[i]-=.12f*(*outward)[i];
            }
        } else {segment.start[1]+=.20f;segment.end[1]-=.20f;}
        surface_probe::CastBudget casts{budget,false,false,deadline};
        surface_probe::Exclusions exclusions{};
        surface_probe::Trace trace{};
        met.reset();refused="api";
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
            const auto hit=surface_probe::cast(measured,context,segment,exclusions,&trace,nullptr,true,nullptr,&casts);
            met=hit;refused=hit?"surface":trace.reason;
            if(!hit || casts.expired || casts.exhausted || !hit->world_owner.value)return;
            if(outward) {
                const auto& n=hit->normal;
                if(!(n[1]>=-.01f && n[1]<=.50f &&
                     n[0]*(*outward)[0]+n[2]*(*outward)[2]>.998f*std::hypot(n[0],n[2]) &&
                     std::abs(hit->point[1]-p[1])<.005f))return;
            }
            if(std::hypot(hit->point[0]-p[0],hit->point[1]-p[1],hit->point[2]-p[2])
               <=(outward?.025f:.06f))face=*hit;
        } catch(...) {face={};}
    }
};
inline bool advance_clearance(const skater_control::Frame& original,Clearance& batch,
                              body_query::Budget& budget,unsigned& rays_remaining,
                              LandingProbe* landing=nullptr,surface_probe::Trace* trace=nullptr) noexcept {
    struct Request {Clearance& batch;body_query::Budget& budget;unsigned& rays;LandingProbe* landing;surface_probe::Trace* trace;};
    Request request{batch,budget,rays_remaining,landing,trace};
    const bool accepted=visit(original,[](void* user,const Api& api,const Context& context) noexcept {
        auto& r=*static_cast<Request*>(user);
        const auto state=r.batch.advance(api,context,r.budget,
            [](const Context& before,const Context& after,std::uint64_t now) noexcept {
                return continues(before,after,now);
            },r.trace,&r.rays);
        // Once only: the probe forgets its hint when it runs. A sweep that used
        // the last ray leaves the wall for the next step.
        if(state==Clearance::State::clear && r.landing)
            r.landing->sample(api,context,r.budget,r.rays);
        return state==Clearance::State::pending || state==Clearance::State::clear;
    },&request);
    // A closing-fence failure revokes even an otherwise completed footprint.
    if(!accepted && landing)*landing={};
    if(!accepted)batch.cancel();
    return accepted;
}
}
