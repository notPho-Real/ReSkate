#pragma once
// SPDX-License-Identifier: GPL-3.0-only
// Existing static-patch corroboration and measured support-ray clearance.
// The caller owns callback scope and gameplay selection. Queries neither
// suppress collision nor acquire an animation/physics writer.
#include "surface_probe.h"
#include "Engine/Game/World/surface_patch.h"
#include <span>
namespace dingosdk::surface_patch {
using namespace detail;
using surface_probe::current;
using surface_probe::body_owner;
using surface_probe::Exclusions;
using surface_probe::Hit;
using surface_probe::cast;
using surface_probe::exclusions_current;
template<class Context>
bool retain_adjacent(Sample<Context>& sample,const Hit& hit) noexcept {
    if(hit.body==sample.body)
        return hit.owner==sample.body_owner && hit.world_owner==sample.world_owner;
    // Equal entity IDs alone never establish static ownership. Independent
    // pieces need their own qualified shape/body/owner incarnation.
    if(!sample.world_owner.value || !hit.world_owner.value)return false;
    for(unsigned i=0;i<sample.adjacent_shape_count;++i)
        if(sample.adjacent_shapes[i]==hit.body)return sample.adjacent_world_owners[i]==hit.world_owner;
    if(sample.adjacent_shape_count==sample.adjacent_shapes.size())return false;
    const auto index=sample.adjacent_shape_count++;
    sample.adjacent_shapes[index]=hit.body;sample.adjacent_world_owners[index]=hit.world_owner;
    return true;
}
template<class Context>
bool revalidate(const surface_probe::Api<Context>& api, const Context& ctx,
                       const Sample<Context>& sample,Trace* trace) noexcept {
    try {
        std::uint64_t owner{};
        surface_probe::OwnerStamp world_owner{};
        if (!(current(api,ctx,trace) && sample.fresh_for(ctx,api.now(api.user)) &&
            body_owner(api,ctx,sample.body,owner,trace,&world_owner) && owner == sample.body_owner &&
            world_owner == sample.world_owner)) return false;
        if(sample.adjacent_shape_count>sample.adjacent_shapes.size() ||
           (sample.adjacent_shape_count && !sample.world_owner.value))return false;
        for(unsigned i=0;i<sample.adjacent_shape_count;++i) {
            const auto& expected=sample.adjacent_world_owners[i];
            if(!expected.value || expected.kind>1)return false;
            if(!body_owner(api,ctx,sample.adjacent_shapes[i],owner,trace,&world_owner) ||
               owner!=(expected.kind?expected.value:0) || world_owner!=expected)return false;
        }
        return true;
    } catch (...) { return false; }
}
// Five downward samples retain the caller's footprint and actual static
// owner incarnations. This is a measured floor patch, not skater support.
template<class Context>
Sample<Context> query_floor(const surface_probe::Api<Context>& api,const Context& ctx,
        const std::array<surface_probe::Segment,5>& segments,Trace* trace=nullptr) noexcept {
    const auto fail=[&](const char* reason) -> Sample<Context> {if(trace)trace->reason=reason;return {};};
    if(trace)*trace={};
    try {
        if (!current(api,ctx,trace)) return fail("query_context");
        Sample<Context> sample;
        sample.context = ctx; sample.queried_at = api.now(api.user);
        for (const auto& segment : segments) {
            const auto delta = sub(segment.end,segment.start);
            if (!finite(segment.start) || !finite(segment.end) || delta[1] >= 0 || delta[1] < -20 ||
                std::abs(delta[0]) > .00001f || std::abs(delta[2]) > .00001f) return fail("ground_segment");
            const auto offset = sub(segment.start,segments[0].start);
            if (offset[0]*offset[0]+offset[2]*offset[2] > 4) return fail("ground_footprint");
        }
        Exclusions excluded;
        std::array<surface_probe::Vec,5> points{};
        std::array<surface_probe::Vec,5> independent_normals{};
        for (std::size_t i = 0; i < points.size(); ++i) {
            if(trace)trace->ray=static_cast<unsigned>(i);
            const auto hit = cast(api,ctx,segments[i],excluded,trace,nullptr,false,i?&sample.world_owner:nullptr);
            if (!hit) return {};
            if(!i) {
                sample.body=hit->body;sample.body_owner=hit->owner;sample.world_owner=hit->world_owner;
            } else if(!retain_adjacent(sample,*hit))return fail("ground_shape_seam");
            if(hit->world_owner!=sample.world_owner)independent_normals[i]=hit->normal;
            points[i]=hit->point;
        }
        if (!plane(points,sample.query_normal)) return fail("ground_plane");
        for(auto normal:independent_normals)
            if(normal!=surface_probe::Vec{} && (!unit(normal) || dot(normal,sample.query_normal)<.995f))
                return fail("ground_piece_normal");
        sample.point = points[0]; sample.valid = true;
        if (!exclusions_current(api,ctx,excluded,trace) || !revalidate(api,ctx,sample,trace)) return fail("ground_revalidation");
        if(trace)trace->reason="ground_valid";
        return sample;
    } catch (...) { return fail("ground_exception"); }
}
template<class Context>
Sample<Context> query_patch(const surface_probe::Api<Context>& api,const Context& ctx,
        surface_probe::Shape body,surface_probe::Vec point,surface_probe::Vec normal,
        surface_probe::Vec approach_velocity,float native_seconds,const PatchRequest& request,Trace* trace=nullptr) noexcept {
    const auto fail=[&](const char* reason) -> Sample<Context> {if(trace)trace->reason=reason;return {};};
    if(trace)*trace={};
    try {
        if(!request.valid())return fail("patch_request");
        if(!current(api,ctx,trace) || !finite(point) || !finite(normal) ||
            std::abs(dot(normal,normal)-1.f)>.02f || !unit(normal) || std::abs(normal[1])>request.maximum_normal_y) return fail("wall_context_normal");
        // The caller selects the required footprint. Every contributing piece
        // still needs the same static ownership and plane corroboration.
        constexpr float depth=.1f; // Query reach only, never a displacement.
        // Match the existing NativeInputState timestep admission. The runtime
        // additionally matches this value to the retained original physics frame.
        if(!finite(approach_velocity) || !std::isfinite(native_seconds) ||
           native_seconds<.001f || native_seconds>.1f)return fail("wall_step_motion");
        const float approach=-dot(approach_velocity,normal);
        if(!std::isfinite(approach) || approach<=0)return fail("wall_step_approach");
        const float inward=std::max(depth,approach*native_seconds);
        // Keep the existing surface-query maximum segment length; malformed
        // native motion must not turn corroboration into an unbounded search.
        if(!std::isfinite(inward) || inward+depth>20.f)return fail("wall_step_reach");
        const surface_probe::Vec right{-normal[2],0,normal[0]};
        auto up=cross(right,normal);
        if(!unit(up))return fail("wall_basis");
        const std::array<std::array<float,2>,5> offsets{{{0,0},{-request.half_width,0},{request.half_width,0},{0,-request.half_height},{0,request.half_height}}};
        Sample<Context> sample;sample.context=ctx;sample.body=body;sample.queried_at=api.now(api.user);
        Exclusions excluded;std::array<surface_probe::Vec,5> points{};
        for(std::size_t i=0;i<points.size();++i) {
            surface_probe::Segment segment;
            // Solver contact coordinates are not a triangle-plane promise:
            // the pinned AIR contact can precede the same shape's ray plane.
            // Search inward by at most the observed step's normal travel, then
            // measure the broad patch around the actual same-shape hit. This
            // does not assert a speculative-contact or separation-field meaning.
            const auto anchor=i?points[0]:point;
            for(unsigned axis=0;axis<3;++axis) {
                const float center=anchor[axis]+right[axis]*offsets[i][0]+up[axis]*offsets[i][1];
                segment.start[axis]=center+normal[axis]*depth;
                segment.end[axis]=center-normal[axis]*(i?depth:inward);
            }
            if(trace)trace->ray=static_cast<unsigned>(i);
            const auto hit=cast(api,ctx,segment,excluded,trace,nullptr,false,i?&sample.world_owner:nullptr);
            if(!hit)return {};
            // Center remains the contacted shape. Other static pieces must
            // also present an actual facing native normal, not only ray points
            // which happen to line up across a railing or corner.
            if(!i) {
                if(hit->body!=body)return fail("wall_shape_seam");
                sample.body_owner=hit->owner;sample.world_owner=hit->world_owner;
            } else if(!retain_adjacent(sample,*hit))return fail("wall_shape_seam");
            if(hit->world_owner!=sample.world_owner) {
                auto measured_normal=hit->normal;
                if(!unit(measured_normal) || dot(measured_normal,normal)<.995f)return fail("wall_piece_normal");
            }
            points[i]=hit->point;
            const auto separation=std::abs(dot(sub(hit->point,points[0]),normal));
            if(trace)trace->value=separation;
            if(separation>.005f)return fail("wall_patch_plane_offset");
        }
        auto measured=cross(sub(points[4],points[3]),sub(points[2],points[1]));
        if(!unit(measured) || dot(measured,normal)<.995f)return fail("wall_plane_normal");
        sample.point=points[0];sample.query_normal=measured;sample.valid=true;
        if(!exclusions_current(api,ctx,excluded,trace) || !revalidate(api,ctx,sample,trace))return fail("wall_revalidation");
        if(trace)trace->reason="wall_valid";
        return sample;
    } catch(...) {return fail("wall_exception");}
}
template<class Context>
Sample<Context> query_motion(const surface_probe::Api<Context>& api,const Context& ctx,
        surface_probe::Vec board,surface_probe::Vec up,surface_probe::Vec velocity,float seconds,const MotionRequest& request,
        Trace* trace=nullptr) noexcept {
    const auto fail=[&](const char* reason)->Sample<Context> {if(trace)trace->reason=reason;return {};};
    if(trace)*trace={};
    try {
        if(!request.valid())return fail("motion_request");
        if(!current(api,ctx,trace) ||
           !finite(board) || !finite(up) || !finite(velocity) ||
           std::abs(dot(up,up)-1.f)>.02f || up[1]<request.minimum_up_y ||
           !std::isfinite(seconds) || seconds<.001f || seconds>.1f)return fail("motion_query_context");
        auto direction=velocity;
        if(!unit(direction))return fail("motion_query_velocity");
        surface_probe::Vec right{-direction[2],0,direction[0]};
        if(!unit(right))return fail("motion_query_vertical");
        const float height=request.origin_offset,extension=request.extension;
        surface_probe::Vec travel{};
        for(unsigned axis=0;axis<3;++axis)travel[axis]=velocity[axis]*seconds+direction[axis]*extension;
        if(!finite(travel) || dot(travel,travel)>400.f)return fail("motion_query_reach");
        const auto queried_at=api.now(api.user);
        Exclusions excluded;
        surface_probe::Segment segment;
        for(unsigned axis=0;axis<3;++axis) {
            segment.start[axis]=board[axis]+up[axis]*height;
            segment.end[axis]=segment.start[axis]+travel[axis];
        }
        const auto hit=cast(api,ctx,segment,excluded,trace,nullptr,true);
        if(!hit)return fail("motion_query_miss");
        // Travel-aligned side rays change their distance to an oblique wall.
        // First find the wall with the unchanged bounded motion ray, then
        // corroborate its full patch in the measured wall plane.
        auto result=query_patch(api,ctx,hit->body,hit->point,hit->normal,velocity,seconds,request.patch,trace);
        if(!result.valid || result.body_owner!=hit->owner || result.world_owner!=hit->world_owner)
            return fail("motion_query_patch");
        result.queried_at=queried_at;
        if(!exclusions_current(api,ctx,excluded,trace) || !revalidate(api,ctx,result,trace))
            return fail("motion_query_changed");
        return result;
    } catch(...) {return fail("motion_query_exception");}
}
template<class Context>
Anchor query_anchor(const surface_probe::Api<Context>& api,const Context& ctx,
        surface_probe::Shape shape,surface_probe::Vec point,surface_probe::Vec normal,
        surface_probe::Vec root,surface_probe::Vec board_offset,
        std::span<const surface_probe::Vec> body_offsets,const AnchorRequest& request,
        Trace* trace=nullptr) noexcept {
    const auto fail=[&](const char* reason)->Anchor {if(trace)trace->reason=reason;return {};};
    if(trace)*trace={};
    try {
        if(!request.valid())return fail("anchor_request");
        if(!current(api,ctx,trace) || !finite(point) || !finite(root) || !finite(board_offset) || !finite(normal) ||
           std::abs(dot(normal,normal)-1.f)>.02f || !unit(normal) || std::abs(normal[1])>request.maximum_normal_y)
            return fail("anchor_context_normal");
        if(body_offsets.empty() || body_offsets.size()>32)return fail("anchor_supports");
        for(const auto& offset:body_offsets)if(!finite(offset))return fail("anchor_support_invalid");
        // The contact belongs to the board. The entity origin is a different
        // point in the articulated skater. Translate both by the same measured
        // displacement instead of pulling the entity origin onto a board anchor.
        // Keep the existing bound on the complete adjustment, not a shape radius.
        const float distance=request.distance;
        constexpr float plane_tolerance=.005f; // Existing plane corroboration tolerance.
        Anchor result;
        surface_probe::Vec body{},body_target{};
        for(unsigned axis=0;axis<3;++axis) {
            body[axis]=root[axis]+board_offset[axis];
            body_target[axis]=point[axis]+normal[axis]*distance;
            result.target[axis]=body_target[axis]-board_offset[axis];
        }
        const auto delta=sub(result.target,root);
        result.displacement=std::sqrt(dot(delta,delta));
        if(trace) {
            trace->shape=shape;trace->point=point;trace->anchor_root=root;
            trace->anchor_body=body;trace->anchor_target=result.target;
            trace->anchor_displacement=result.displacement;
        }
        if(!finite(body) || !finite(body_target) || !finite(result.target) || !std::isfinite(result.displacement) ||
           result.displacement>request.maximum_displacement)return fail("anchor_adjustment");
        Sample<Context> source;source.context=ctx;source.body=shape;source.queried_at=api.now(api.user);
        if(!body_owner(api,ctx,shape,source.body_owner,trace,&source.world_owner) ||
           source.body_owner==ctx.self_entity)return fail("anchor_shape");
        source.valid=true;
        Exclusions excluded;
        const auto clear_segment=[&](const surface_probe::Vec& start,const surface_probe::Vec& end) {
            if(!finite(start) || !finite(end))return false;
            if(trace)trace->ray=result.checked_rays;
            bool clear=false;
            const auto hit=cast(api,ctx,{start,end},excluded,trace,&clear);
            if(hit || !clear)return false;
            ++result.checked_rays;return true;
        };
        surface_probe::Vec outside{};
        for(unsigned axis=0;axis<3;++axis)outside[axis]=point[axis]+normal[axis]*plane_tolerance;
        // Never exclude the contacted wall or another obstacle. Only existing
        // revalidated local-player shape exclusions are permitted.
        if(!clear_segment(outside,body_target))return fail("anchor_outward_blocked");
        // An already stationary root introduces no translated support path.
        // The nonzero wall-outward segment and unchanged owner stamp remain
        // mandatory; a zero-length native ray is never taken as clear evidence.
        if(result.displacement>0 && !clear_segment(root,result.target))return fail("anchor_root_blocked");
        // The explicitly observed board must have a clearance path even if a
        // caller's additional support list does not include its origin.
        const bool board_in_supports=std::find(body_offsets.begin(),body_offsets.end(),board_offset)!=body_offsets.end();
        if(result.displacement>0 && board_offset!=surface_probe::Vec{} && !board_in_supports &&
           !clear_segment(body,body_target))return fail("anchor_board_blocked");
        if(result.displacement>0)for(const auto& offset:body_offsets) {
            surface_probe::Vec start{},end{};
            for(unsigned axis=0;axis<3;++axis){start[axis]=root[axis]+offset[axis];end[axis]=result.target[axis]+offset[axis];}
            if(!clear_segment(start,end))return fail("anchor_support_blocked");
        }
        if(!exclusions_current(api,ctx,excluded,trace) || !revalidate(api,ctx,source,trace))
            return fail("anchor_revalidation");
        result.valid=true;if(trace)trace->reason="anchor_rays_clear";return result;
    } catch(...) {return fail("anchor_exception");}
}

// Same-stack geometric admission shared by native anchored motion consumers.
// Every query and the closing fence uses the immutable original scope.
template<class Context>
ContactSample<Context> query_contact(const surface_probe::Api<Context>& api,const Context& ctx,
        surface_probe::Vec root,surface_probe::Vec board_offset,surface_probe::Vec up,
        surface_probe::Vec velocity,float seconds,std::span<const surface_probe::Vec> supports,
        const ContactRequest& request,const Sample<Context>& retained_floor={},
        Trace* trace=nullptr,const char** phase=nullptr) noexcept {
    const auto note=[&](const char* value){if(phase)*phase=value;};
    note("contact_request");
    if(!request.valid() || !finite(root) || !finite(board_offset) ||
       supports.empty() || supports.size()>32 || !api.static_world_owner ||
       !api.surface.contact_ready || ctx.phase!=surface_probe::Phase::motion_admission)return {};
    try {
        auto board=root;for(unsigned i=0;i<3;++i)board[i]+=board_offset[i];
        note("motion_wall");
        ContactSample<Context> result;
        result.wall=query_motion(api,ctx,board,up,velocity,seconds,request.motion,trace);
        if(!result.wall.valid)return {};
        note("wall_identity");
        if(!revalidate(api,ctx,result.wall,trace))return {};
        note("clearance");result.floor=retained_floor;
        if(!result.floor.fresh_for(ctx,api.now(api.user)) || !revalidate(api,ctx,result.floor,trace)) {
            auto rays=request.floor;
            for(auto& ray:rays)for(unsigned i=0;i<3;++i){ray.start[i]+=root[i];ray.end[i]+=root[i];}
            result.floor=query_floor(api,ctx,rays,trace);
        }
        result.clearance=root[1]-result.floor.point[1];
        if(!result.floor.valid || !revalidate(api,ctx,result.floor,trace) ||
           !std::isfinite(result.clearance) || result.clearance<request.minimum_clearance)return {};
        note("anchor");
        result.anchor=query_anchor(api,ctx,result.wall.body,result.wall.point,result.wall.query_normal,
            root,board_offset,supports,request.anchor,trace);
        if(!result.anchor.valid || !revalidate(api,ctx,result.wall,trace))return {};
        note("contact_publication");
        const auto now=api.now(api.user);
        if(!current(api,ctx,trace) || !result.wall.fresh_for(ctx,now) ||
           !result.floor.fresh_for(ctx,now))return {};
        result.valid=true;return result;
    } catch(...) {note("contact_exception");return {};}
}
}
