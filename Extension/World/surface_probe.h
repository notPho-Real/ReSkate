#pragma once
// SPDX-License-Identifier: GPL-3.0-only
// Native result ownership and actor exclusions shared by surface consumers.
// Uses the existing fingerprinted Park Editor API; callers retain their own
// authenticated scope. No gameplay eligibility or plugin permission lives here.
#include "Engine/Game/World/surface_probe.h"
#include "Extension/Objects/ParkEditor/park_editor_surface.h"
#include <algorithm>
#include <optional>

namespace dingosdk::surface_probe {
template<class Context> struct Api {
    std::uintptr_t base{}; // base whose existing API fingerprints were validated
    editor::NativeSurfaceApi surface;
    // Borrow these three functions from the existing validated NativePickingApi.
    // Entity mapping and Build Kit mutation/query functions are not needed here.
    struct Picking {
        void* (*hit_body)(const void*, void*){};
        bool (*body_valid)(const void*){};
        void* (*body_entity)(void*, const void*){};
        bool ready{};
    } picking;
    void* user{};
    std::uint64_t (*now)(void*) noexcept{}; // same millisecond domain as native.sampled_at
    // Must verify thread/phase, lock, full owner/world/self incarnations and
    // current native generations against this immutable callback context.
    bool (*current)(void*, const Context&) noexcept{};
    // Existing bounded memory::read_bytes, limited here to query-owned result
    // storage and its published allocator. Tests supply fixture storage only.
    bool (*read_bytes)(std::uintptr_t, void*, std::size_t) noexcept{};
    // Opt-in only for static surface geometry. Must validate an allocated shape,
    // its current static body, and a complete native owner stamp. Entity-kind
    // stamps must match the separately re-read body_entity value. This opt-in
    // also queries all categories for static surface queries; the camera
    // preset cannot decide which static gameplay surfaces exist.
    bool (*static_world_owner)(void*, const Shape&, OwnerStamp&) noexcept{};
    // Copied diagnostic from the existing current() callback, never a retry.
    const char* (*current_failure)(void*) noexcept{};
    // All-category query opt-in. Resolve a non-ECS shape owner to a registered
    // component of context.owner[1] or its authenticated board entity, retaining
    // the complete owner incarnation and reciprocal local association.
    bool (*local_component_owner)(void*,const Context&,const Shape&,
        OwnerStamp&) noexcept{};
};
inline bool finite(Vec value) noexcept {
    for(float lane:value)if(!std::isfinite(lane) || std::abs(lane)>100000)return false;
    return true;
}
template<class Context,class T> bool read(const Api<Context>& api, std::uintptr_t at, T& value) noexcept {
    return api.read_bytes && api.read_bytes(at,&value,sizeof value);
}
template<class Context>
bool current(const Api<Context>& api, const Context& ctx,Trace* trace=nullptr) {
    const auto fail=[&](const char* reason){if(trace)trace->context_reason=reason;return false;};
    if(!(api.base && api.base == ctx.owner[0] && api.surface.ready && api.picking.ready && api.now && api.current && api.surface.world &&
        api.read_bytes && api.surface.ray && api.surface.scope_allocator && api.surface.release && api.picking.hit_body &&
        api.picking.body_valid && api.picking.body_entity))return fail("query_api");
    if(!ctx.fresh(api.now(api.user)))return fail("query_context_stale");
    if(!api.current(api.user,ctx))return fail(api.current_failure?api.current_failure(api.user):"callback_before_world");
    if(api.surface.world(ctx.client_context)!=ctx.world)return fail("query_world_changed");
    if(!api.current(api.user,ctx))return fail(api.current_failure?api.current_failure(api.user):"callback_after_world");
    if(trace)trace->context_reason="current";
    return true;
}
template<class Context>
bool body_owner(const Api<Context>& api, const Context& ctx,
                const Shape& body, std::uint64_t& owner, Trace* trace = nullptr,
                OwnerStamp* world_owner = nullptr) {
    alignas(16) std::array<std::uint64_t,2> value{}, after{};
    OwnerStamp native_owner{};
    const auto fail = [&](const char* reason) { if (trace) {trace->reason=reason;trace->shape=body;trace->entity=value[0];} return false; };
    if (body.world != ctx.world || body.index == UINT32_MAX || !api.picking.body_valid(&body)) return fail("shape_invalid");
    if (api.picking.body_entity(value.data(),&body) != value.data()) return fail("entity_reader");
    // Static surface consumers opt into static identity for either native owner
    // representation. The independently read entity must match the pool value.
    // Local self shapes retain the existing exact-entity exclusion path.
    const bool static_identity=world_owner && api.static_world_owner && value[0]!=ctx.self_entity;
    if (static_identity) {
        if (!api.static_world_owner(api.user,body,native_owner))return fail("static_owner_reader");
        if (!native_owner.value || native_owner.kind!=(value[0]?1u:0u) ||
            (value[0] && native_owner.value!=value[0]))return fail("static_owner_entity_mismatch");
    } else if (!value[0]) return fail("entity_zero");
    if (!api.picking.body_valid(&body)) return fail("shape_changed");
    if (api.picking.body_entity(after.data(),&body) != after.data()) return fail("entity_reader_again");
    if (value != after) return fail("entity_changed");
    if (!api.picking.body_valid(&body)) return fail("shape_changed_after_entity");
    if (!current(api,ctx,trace)) return fail("owner_context_changed");
    if (static_identity) {
        OwnerStamp again{};
        if (!api.static_world_owner(api.user,body,again))return fail("static_owner_reader_again");
        if (again!=native_owner)return fail("static_owner_stamp_changed");
        if (!current(api,ctx,trace))return fail("static_owner_context_changed");
    }
    owner = value[0];
    if(world_owner)*world_owner=native_owner;
    return true;
}
template<class Context>
bool cleanup(const Api<Context>& api, editor::NativeSurfaceResult& result) noexcept {
    bool ok = true;
    try {
        if (result.scope[2]) {
            const auto allocator = api.surface.scope_allocator();
            std::uintptr_t table{}, pop{};
            if (!read(api,allocator,table) || !read(api,table+addr::park_editor::surface_scope_pop_slot,pop) || !pop) ok = false;
            else reinterpret_cast<void (*)(std::uintptr_t,void*)>(pop)(allocator,result.scope.data());
        }
    } catch (...) { ok = false; }
    try { if (result.allocator) api.surface.release(&result.allocator_vtable,result.data); }
    catch (...) { ok = false; }
    return ok;
}
struct Hit {
    Vec point; Shape body; std::uint64_t owner;
    OwnerStamp world_owner; bool local_component{};
    Vec normal{};
};
struct Exclusions {
    std::array<Shape,8> bodies{};
    std::array<Shape,8> query_handles{};
    std::array<OwnerStamp,8> local_components{};
    std::size_t count{};
};
template<class Context>
bool exclusions_current(const Api<Context>& api, const Context& ctx,
                        const Exclusions& exclusions,Trace* trace=nullptr) {
    if (!current(api,ctx,trace)) return false;
    for (std::size_t i = 0; i < exclusions.count; ++i) {
        if(exclusions.local_components[i].value) {
            OwnerStamp again{};
            if(!api.local_component_owner ||
               !api.local_component_owner(api.user,ctx,exclusions.bodies[i],again) ||
               again!=exclusions.local_components[i] || !current(api,ctx,trace))return false;
            continue;
        }
        std::uint64_t owner{};
        if (!body_owner(api,ctx,exclusions.bodies[i],owner,trace) || owner != ctx.self_entity) return false;
    }
    return true;
}
// Optional accounting for plugin-owned queries. Legacy internal callers keep
// their existing contract; bounded callers share the VM's existing cast budget.
// Spend immediately before the native call, including calls that fail or throw.
struct CastBudget {
    body_query::Budget& shared;
    bool exhausted{}, expired{};
    std::uint64_t deadline{UINT64_MAX}, last_at{};
    bool take(std::uint64_t now) noexcept {
        if(now<last_at || now>=deadline){expired=true;return false;}
        last_at=now;
        if(!shared.remaining()){exhausted=true;return false;}
        return shared.consume(1,shared.remaining());
    }
};
template<class Context>
std::optional<Hit> cast(const Api<Context>& api, const Context& ctx,
                       const Segment& segment, Exclusions& excluded, Trace* trace = nullptr,
                       bool* clear = nullptr, bool measure_contact = false,
                       const OwnerStamp* patch_owner = nullptr, CastBudget* budget = nullptr) {
    if(clear)*clear=false;
    const auto fail = [&](const char* reason) -> std::optional<Hit> {if(trace)trace->reason=reason;return {};};
    if(trace){trace->start=segment.start;trace->end=segment.end;}
    for (unsigned attempt = 0; attempt <= 8; ++attempt) {
        if(trace)trace->attempt=attempt;
        if (!exclusions_current(api,ctx,excluded,trace)) return fail("exclusions_current");
        editor::NativeSurfaceRay ray;
        const bool all_categories=clear || api.static_world_owner;
        if(all_categories) {
            // The static-owner opt-in qualifies the actual nearest
            // shape. The camera filter can omit an otherwise eligible wall or
            // its supporting floor based on how that map authored categories.
            // Include those shapes and obstructions, then validate their owners.
            const auto filter=editor::surface_query_filter(body_query::QueryPreset::all);
            if(!filter)return fail("clearance_filter");
            ray.filter=*filter;
        }
        std::copy(segment.start.begin(),segment.start.end(),ray.start.begin());
        std::copy(segment.end.begin(),segment.end.end(),ray.end.begin());
        if (excluded.count) {
            ray.ignored_bodies[0] = reinterpret_cast<std::uintptr_t>(excluded.query_handles.data());
            ray.ignored_bodies[1] = reinterpret_cast<std::uintptr_t>(excluded.query_handles.data()+excluded.count);
            ray.ignored_bodies[2] = ray.ignored_bodies[1];
        }
        editor::NativeSurfaceResult result;
        bool released = false;
        std::optional<Hit> hit;
        bool empty=false;
        {
            struct Release {
                const Api<Context>& api; editor::NativeSurfaceResult& result; bool& ok;
                ~Release() { ok = cleanup(api,result); }
            } release{api,result,released};
            // Install cleanup before the call: partial query failure owns scope too.
            const auto inspect = [&]() -> std::optional<Hit> {
                if(budget && !budget->take(api.now(api.user)))
                    return fail(budget->expired?"cast_deadline":"cast_budget_exhausted");
                api.surface.ray(ctx.world,&result,&ray,"ReSkate_SurfaceGeometry");
                if(trace)trace->hits=result.count;
                if (result.world != ctx.world || !result.data || result.count > 4096 ||
                    result.first > UINT32_MAX-result.count) return fail("ray_result");
                std::uintptr_t fractions{};
                if (!read(api,result.data+addr::park_editor::surface_result_fractions,fractions)) return fail("fractions");
                // Same counted-empty contract as Park Editor cast_surface_once:
                // native 0x26afdc0 -> 0x2664c00 publishes first=0,count=0 with
                // valid world/data even when the readable fraction lane is null.
                // An unavailable/malformed query is never clear.
                if(clear && !result.count) {
                    if(result.first)return fail("empty_result_first");
                    empty=true;return {};
                }
                if(!fractions)return fail("fractions");
                float closest = 2;
                std::uint32_t selected{};
                for (std::uint32_t i = 0; i < result.count; ++i) {
                    float fraction{};
                    if (!read(api,fractions+static_cast<std::uintptr_t>(result.first+i)*sizeof(float),fraction) ||
                        !std::isfinite(fraction) || fraction < 0 || fraction > 1) return fail("fraction_invalid");
                    if (fraction < closest) { closest = fraction; selected = result.first+i; }
                }
                if (closest > 1) return fail("ray_miss");
                if(trace)trace->value=closest;
                alignas(16) const std::array<std::uint64_t,3> descriptor{ctx.world,selected,result.data};
                alignas(16) Shape body;
                std::uint64_t owner{};
                OwnerStamp world_owner{};
                if (api.picking.hit_body(descriptor.data(),&body) != &body) return fail("hit_shape");
                if(trace)trace->shape=body;
                bool local_component=false;
                if(all_categories && api.local_component_owner && body.world==ctx.world &&
                   api.picking.body_valid(&body)) {
                    OwnerStamp first{},again{};
                    if(api.local_component_owner(api.user,ctx,body,first)) {
                        if(!first.value || !api.local_component_owner(api.user,ctx,body,again) ||
                           first!=again || !api.picking.body_valid(&body) || !current(api,ctx,trace))
                            return fail("local_component_changed");
                        world_owner=first;local_component=true;
                    }
                }
                if (!local_component && !body_owner(api,ctx,body,owner,trace,&world_owner)) return {};
                if(trace)trace->entity=owner;
                Vec point{};
                for (std::size_t i = 0; i < 3; ++i) point[i] = segment.start[i]+(segment.end[i]-segment.start[i])*closest;
                if(trace)trace->point=point;
                if (!finite(point)) return fail("point_invalid");
                Hit found{point,body,owner,world_owner,local_component};
                // A reciprocally authenticated local component is excluded by
                // its native owner below. Its hit vectors never describe a
                // destination, including when the ray starts inside that body.
                // Captured zero-fraction local hits report a stable body contact
                // away from the ray start. That point supplies no ray geometry:
                // only the independently authenticated owner is excluded.
                if(local_component && measure_contact) {
                    const auto read_position=[&]<class T>(std::uintptr_t at,T& value) {return read(api,at,value);};
#if defined(DINGOSDK_DEV_TOOLS)
                    body_contact_read::PositionTrace position_trace;
                    auto* copied_position=&position_trace;
#else
                    body_contact_read::PositionTrace* copied_position=nullptr;
#endif
                    Vec self_point{};
                    const bool position_valid=api.surface.contact_ready &&
                        (closest==0?body_contact_read::borrowed_position(result.data,selected,self_point,read_position,copied_position):
                            body_contact_read::position(result.data,selected,point,self_point,read_position,copied_position));
#if defined(DINGOSDK_DEV_TOOLS)
                    if(closest==0 && position_trace.point_known)for(unsigned axis=0;axis<3;++axis) {
                        const double delta=double(position_trace.point[axis])-point[axis];
                        position_trace.residual_squared+=delta*delta;
                    }
                    if(trace) {
                        trace->self_position_reason=api.surface.contact_ready?position_trace.reason:"api_unavailable";
                        trace->self_position=position_trace.point;trace->self_position_known=position_trace.point_known;
                        trace->self_position_residual=position_trace.residual_squared;
                    }
#endif
                    if(!position_valid)return fail("self_hit_position");
                }
                // Requested nonlocal measurements retain their validation.
                if(!local_component && (measure_contact || (patch_owner && owner!=ctx.self_entity && world_owner!=*patch_owner))) {
                    body_contact_read::Vectors vectors;
                    const auto read_vector=[&]<class T>(std::uintptr_t at,T& value) {
                        return read(api,at,value);
                    };
                    // Reuse the counted world-probe reader while this result
                    // still owns its native point and normal arrays.
                    if(!api.surface.contact_ready ||
                       !body_contact_read::vectors(result.data,selected,point,segment.start,segment.end,
                                                   vectors,read_vector))return fail("motion_hit_vectors");
                    found.point=vectors.position;found.normal=vectors.normal;
                }
                return found;
            };
            try { hit = inspect(); } catch (...) { hit = fail("query_exception"); }
        }
        if (!released) return fail("cleanup");
        if(empty) {
            if(!exclusions_current(api,ctx,excluded,trace))return fail("exclusions_changed");
            *clear=true;if(trace)trace->reason="clear";return {};
        }
        if (!hit) return {};
        if (!exclusions_current(api,ctx,excluded,trace)) return fail("exclusions_changed");
        if (!hit->local_component && hit->owner != ctx.self_entity) {if(trace)trace->reason="hit";return hit;} // unknown nearer owner never skipped
        // An entity identity alone cannot supply the native exclusion owner.
        if (all_categories && !hit->local_component) return fail("self_owner_unavailable");
        if (excluded.count == excluded.bodies.size() ||
            std::find(excluded.bodies.begin(),excluded.bodies.begin()+static_cast<std::ptrdiff_t>(excluded.count),hit->body) !=
                excluded.bodies.begin()+static_cast<std::ptrdiff_t>(excluded.count)) return fail("self_exclusion_limit");
        excluded.query_handles[excluded.count]=hit->body;
        if(hit->local_component) {
            excluded.local_components[excluded.count]=hit->world_owner;
            // Native ray exclusions compare physics owner indices, not shape
            // indices. Keep the original shape separately for revalidation.
            excluded.query_handles[excluded.count]={hit->body.world,
                hit->world_owner.index,hit->world_owner.generation};
        }
        excluded.bodies[excluded.count++] = hit->body;
    }
    return {};
}
}
