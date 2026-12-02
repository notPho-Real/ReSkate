#pragma once
#include "arcade_input_policy.h"
#include "Engine/Game/World/surface_probe.h"
#include <array>
#include <cmath>
#include <cstdint>

namespace dingosdk::arcade_mode {
using SurfaceGeometryVector = surface_probe::Vec;
using SurfaceGeometryBody = surface_probe::Shape;
using SurfaceGeometryWorldOwner = surface_probe::OwnerStamp;
using SurfaceGeometryPhase = surface_probe::Phase;
using SurfaceGeometryContext = surface_probe::Context<InputNativeContext>;
using SurfaceGeometrySegment = surface_probe::Segment;
// Center, left, right, back, front. Only downward segment intersections count.
struct SurfaceGeometryRequest { std::array<SurfaceGeometrySegment, 5> segments; };
struct SurfaceGeometrySample {
    SurfaceGeometryContext context;
    SurfaceGeometryBody body;
    std::uint64_t body_owner{}, queried_at{};
    SurfaceGeometryVector point{}, query_normal{};
    bool valid{};
    SurfaceGeometryWorldOwner world_owner{};
    // A broad surface can span independently authenticated static pieces.
    // Keep every additional shape and its own complete native owner stamp;
    // the central contact identity remains body, never a neighboring shape.
    // These are allocation/owner lifetimes, not transform stamps. As with the
    // center, same-incarnation editor relocation is not proven unchanged.
    std::array<SurfaceGeometryBody,4> adjacent_shapes{};
    std::array<SurfaceGeometryWorldOwner,4> adjacent_world_owners{};
    unsigned adjacent_shape_count{};
    // This is query geometry, never actual board support or prediction normal.
    // Revalidation of the live body is also required in the authorized callback.
    bool fresh_for(const SurfaceGeometryContext& current, std::uint64_t now) const noexcept {
        return valid && current.fresh(now) && context.native.fresh(now) && now >= queried_at &&
            now - queried_at <= InputTiming::native_sample_lease_ms && context.owner == current.owner &&
            context.client_context == current.client_context && context.world == current.world &&
            context.world_generation == current.world_generation && context.self_entity == current.self_entity &&
            context.self_generation == current.self_generation && context.native.generations == current.native.generations &&
            context.native.air_episode() == current.native.air_episode() &&
            context.native.airborne == current.native.airborne;
    }
};
// Optional copied receipts from calls already made by a geometry query. Never
// issues another native query or changes its admission/cleanup behavior.
struct SurfaceGeometryTrace : surface_probe::Trace {
    // Anchor operands survive individual clearance-ray diagnostics.
    SurfaceGeometryVector anchor_root{}, anchor_body{}, anchor_target{};
    float anchor_displacement{};
};
namespace surface_geometry_detail {
inline SurfaceGeometryVector sub(SurfaceGeometryVector a, SurfaceGeometryVector b) noexcept {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}
inline float dot(SurfaceGeometryVector a, SurfaceGeometryVector b) noexcept {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
inline SurfaceGeometryVector cross(SurfaceGeometryVector a, SurfaceGeometryVector b) noexcept {
    return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}
inline bool finite(SurfaceGeometryVector v) noexcept {
    for (const float x : v) if (!std::isfinite(x) || std::abs(x)>100000) return false;
    return true;
}
inline bool unit(SurfaceGeometryVector& v) noexcept {
    const float length = std::sqrt(dot(v,v));
    if (!std::isfinite(length) || length < .00001f) return false;
    for (float& x : v) x /= length;
    return true;
}
inline bool plane(const std::array<SurfaceGeometryVector, 5>& points, SurfaceGeometryVector& normal) noexcept {
    for (const auto p : points) if (!finite(p)) return false;
    normal = cross(sub(points[4],points[3]),sub(points[2],points[1]));
    if (!unit(normal) || normal[1] <= 0) return false;
    constexpr std::array<unsigned, 5> ring{1,4,2,3,1};
    for (unsigned i = 0; i < 4; ++i) {
        auto face = cross(sub(points[ring[i]],points[0]),sub(points[ring[i+1]],points[0]));
        if (!unit(face) || dot(face,normal) < .995f ||
            std::abs(dot(sub(points[i+1],points[0]),normal)) > .005f) return false;
    }
    return true;
}
}
}
