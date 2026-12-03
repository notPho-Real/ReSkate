// SPDX-License-Identifier: GPL-3.0-only
// Native result lifecycle and closest-hit/body validation adapted from ReSkate
// Park Editor and the experimental traffic-surface consumer. See LICENSE.
#include "arcade_surface_geometry_native.h"
#include "Extension/World/surface_patch.h"
#include <algorithm>
#include <optional>
#include <span>

namespace dingosdk::arcade_mode {
namespace {
using namespace surface_geometry_detail;
using surface_probe::current;
using surface_probe::Exclusions;
using surface_probe::cast;
using surface_probe::exclusions_current;
using surface_patch::retain_adjacent;
using surface_patch::revalidate;
}

bool revalidate_surface_geometry(const SurfaceGeometryNativeApi& api,const SurfaceGeometryContext& ctx,
                                 const SurfaceGeometrySample& sample) noexcept {
    return revalidate(api,ctx,sample,nullptr);
}
VertPatch query_vert_patch(const SurfaceGeometryNativeApi& api,const SurfaceGeometryContext& ctx,
        SurfaceGeometryVector point,SurfaceGeometryVector normal,float reach,SurfaceGeometryTrace* trace) noexcept {
    using namespace vert_math;
    VertPatch patch;
    if(trace)*trace={};
    const auto fail=[&](const char* reason)->VertPatch {if(trace)trace->reason=reason;return {};};
    try {
        if(!current(api,ctx,trace) || !api.static_world_owner || !api.surface.contact_ready || !finite(point) ||
           !finite(normal) || !unit(normal) || normal[1]<-.01f || !std::isfinite(reach) || reach<=0 || reach>12)return fail("vert_patch_context");
        auto right=cross(normal,{0,1,0});
        if(!unit(right))right={1,0,0};
        const auto forward=cross(right,normal);
        constexpr std::array<std::array<float,2>,9> offsets{{{0,0},{-.3f,0},{.3f,0},{0,-.4f},{0,.4f},
            {-.3f,-.4f},{.3f,-.4f},{-.3f,.4f},{.3f,.4f}}};
        Exclusions excluded;
        for(std::size_t i=0;i<offsets.size();++i) {
            const auto center=add(point,add(scale(right,offsets[i][0]),scale(forward,offsets[i][1])));
            const SurfaceGeometrySegment ray{add(center,scale(normal,.5f)),add(center,scale(normal,-reach))};
            if(trace)trace->ray=static_cast<unsigned>(i);
            const auto hit=cast(api,ctx,ray,excluded,trace,nullptr,true);
            if(!hit)return {};
            if(!hit->world_owner.value || dot(hit->normal,normal)<.85f || hit->normal[1]<-.01f)return fail("vert_patch_normal");
            auto& sample=patch.samples[i];
            sample.context=ctx;sample.body=hit->body;sample.body_owner=hit->owner;sample.world_owner=hit->world_owner;
            sample.point=hit->point;sample.query_normal=hit->normal;sample.queried_at=api.now(api.user);sample.valid=true;
            if(i && (std::abs(dot(sub(sample.point,patch.center().point),patch.center().query_normal))>.12f ||
                     dot(sample.query_normal,patch.center().query_normal)<.85f))return fail("vert_patch_discontinuous");
        }
        for(const auto& sample:patch.samples)if(!revalidate(api,ctx,sample,trace))return fail("vert_patch_revalidate");
        patch.valid=exclusions_current(api,ctx,excluded,trace);if(trace)trace->reason=patch.valid?"vert_patch_valid":"vert_patch_exclusions";return patch;
    } catch(...) {return fail("vert_patch_exception");}
}
bool query_vert_clearance(const SurfaceGeometryNativeApi& api,const SurfaceGeometryContext& ctx,
        SurfaceGeometryVector point,SurfaceGeometryVector velocity,float gravity,float seconds,SurfaceGeometryVector direction) noexcept {
    using namespace vert_math;
    try {
        if(!current(api,ctx) || !finite(point) || !finite(velocity) || !std::isfinite(seconds) || seconds<=0 ||
           seconds>2.5f || !std::isfinite(gravity) || gravity<0 || gravity>60)return false;
        auto heading=horizontal(velocity);
        // At the apex use the owned ramp/intent direction to orient the same
        // footprint. It supplies no velocity and cannot make a zero ray clear.
        if(length(heading)<.9f)heading=horizontal(direction);
        auto right=cross(heading,{0,1,0});if(!unit(right))return false;
        // A finite swept ray bundle is conservative admission, not a claim of
        // capsule collision coverage. Native articulated collisions stay enabled.
        constexpr std::array<std::array<float,2>,6> offsets{{{0,.15f},{-.3f,.15f},{.3f,.15f},{0,1.6f},{-.3f,1.6f},{.3f,1.6f}}};
        Exclusions excluded;
        constexpr unsigned steps=12;
        for(unsigned step=0;step<steps;++step)for(const auto offset:offsets) {
            const auto shift=add(scale(right,offset[0]),SurfaceGeometryVector{0,offset[1],0});
            const auto start=add(position(point,velocity,gravity,seconds*static_cast<float>(step)/steps),shift);
            const auto end=add(position(point,velocity,gravity,seconds*static_cast<float>(step+1)/steps),shift);
            const auto delta=sub(end,start);if(dot(delta,delta)<=1e-12f)return false;
            bool clear{};
            (void)cast(api,ctx,{start,end},excluded,nullptr,&clear);
            if(!clear)return false;
        }
        return exclusions_current(api,ctx,excluded);
    } catch(...) {return false;}
}
SurfaceGeometrySample query_surface_geometry(const SurfaceGeometryNativeApi& api, const SurfaceGeometryContext& ctx,
                                             const SurfaceGeometryRequest& request, SurfaceGeometryTrace* trace) noexcept {
    const auto fail=[&](const char* reason) -> SurfaceGeometrySample {if(trace)trace->reason=reason;return {};};
    if(trace)*trace={};
    try {
        if (!current(api,ctx,trace)) return fail("query_context");
        SurfaceGeometrySample sample;
        sample.context = ctx; sample.queried_at = api.now(api.user);
        for (const auto& segment : request.segments) {
            const auto delta = sub(segment.end,segment.start);
            if (!finite(segment.start) || !finite(segment.end) || delta[1] >= 0 || delta[1] < -20 ||
                std::abs(delta[0]) > .00001f || std::abs(delta[2]) > .00001f) return fail("ground_segment");
            const auto offset = sub(segment.start,request.segments[0].start);
            if (offset[0]*offset[0]+offset[2]*offset[2] > 4) return fail("ground_footprint");
        }
        Exclusions excluded;
        std::array<SurfaceGeometryVector,5> points{};
        std::array<SurfaceGeometryVector,5> independent_normals{};
        for (std::size_t i = 0; i < points.size(); ++i) {
            if(trace)trace->ray=static_cast<unsigned>(i);
            const auto hit = cast(api,ctx,request.segments[i],excluded,trace,nullptr,false,i?&sample.world_owner:nullptr);
            if (!hit) return {};
            if(!i) {
                sample.body=hit->body;sample.body_owner=hit->owner;sample.world_owner=hit->world_owner;
            } else if(!retain_adjacent(sample,*hit))return fail("ground_shape_seam");
            if(hit->world_owner!=sample.world_owner)independent_normals[i]=hit->normal;
            points[i]=hit->point;
        }
        if (!plane(points,sample.query_normal)) return fail("ground_plane");
        for(auto normal:independent_normals)
            if(normal!=SurfaceGeometryVector{} && (!unit(normal) || dot(normal,sample.query_normal)<.995f))
                return fail("ground_piece_normal");
        sample.point = points[0]; sample.valid = true;
        if (!exclusions_current(api,ctx,excluded,trace) || !revalidate(api,ctx,sample,trace)) return fail("ground_revalidation");
        if(trace)trace->reason="ground_valid";
        return sample;
    } catch (...) { return fail("ground_exception"); }
}
SurfaceGeometrySample query_motion_wall(const SurfaceGeometryNativeApi& api,const SurfaceGeometryContext& ctx,
        SurfaceGeometryVector board,SurfaceGeometryVector up,SurfaceGeometryVector velocity,float seconds,
        SurfaceGeometryTrace* trace) noexcept {
    if(!ctx.native.airborne || ctx.native.rail_family) {
        if(trace){*trace={};trace->reason="motion_query_context";}return {};
    }
    const surface_patch::MotionRequest request{{24.f*.0254f,24.f*.0254f,.1f},8.1f*.0254f,10.f*.0254f,.1f};
    return surface_patch::query_motion(api,ctx,board,up,velocity,seconds,request,trace);
}
SurfaceGeometrySample query_wall_geometry(const SurfaceGeometryNativeApi& api,const SurfaceGeometryContext& ctx,
        SurfaceGeometryBody body,SurfaceGeometryVector point,SurfaceGeometryVector normal,
        SurfaceGeometryVector velocity,float seconds,SurfaceGeometryTrace* trace) noexcept {
    return surface_patch::query_patch(api,ctx,body,point,normal,velocity,seconds,
        {24.f*.0254f,24.f*.0254f,.1f},trace);
}
SurfaceGeometryAnchor query_wallplant_anchor(const SurfaceGeometryNativeApi& api,const SurfaceGeometryContext& ctx,
        SurfaceGeometryBody body,SurfaceGeometryVector point,SurfaceGeometryVector normal,
        SurfaceGeometryVector root,SurfaceGeometryVector board_offset,std::span<const SurfaceGeometryVector> supports,
        SurfaceGeometryTrace* trace) noexcept {
    return surface_patch::query_anchor(api,ctx,body,point,normal,root,board_offset,supports,
        {27.6f*.0254f,27.6f*.0254f,.1f},trace);
}
}
