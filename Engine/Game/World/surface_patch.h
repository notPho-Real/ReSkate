#pragma once
#include "surface_probe.h"

// Copied geometry and bounded geometric requests. No gameplay action, native
// support claim or script-visible native identity is granted by these values.
namespace dingosdk::surface_patch {
inline constexpr std::uint64_t observation_lease_ms=150;
struct PatchRequest {
    float half_width{},half_height{},maximum_normal_y{};
    bool valid() const noexcept {
        return std::isfinite(half_width) && half_width>0 && half_width<=2 &&
            std::isfinite(half_height) && half_height>0 && half_height<=2 &&
            std::isfinite(maximum_normal_y) && maximum_normal_y>=0 && maximum_normal_y<1;
    }
};
struct MotionRequest {
    PatchRequest patch{};
    float origin_offset{},extension{},minimum_up_y{};
    bool valid() const noexcept {
        return patch.valid() && std::isfinite(origin_offset) && origin_offset>=0 && origin_offset<=2 &&
            std::isfinite(extension) && extension>0 && extension<=2 &&
            std::isfinite(minimum_up_y) && minimum_up_y>=-1 && minimum_up_y<=1;
    }
};
struct AnchorRequest {
    float distance{},maximum_displacement{},maximum_normal_y{};
    bool valid() const noexcept {
        return std::isfinite(distance) && distance>.005f && distance<=2 &&
            std::isfinite(maximum_displacement) && maximum_displacement>=0 && maximum_displacement<=2 &&
            std::isfinite(maximum_normal_y) && maximum_normal_y>=0 && maximum_normal_y<1;
    }
};
// Caller-selected geometry for an anchored motion transaction. No input,
// response velocity, balance state or gameplay binding is selected here.
struct ContactRequest {
    MotionRequest motion{};
    AnchorRequest anchor{};
    std::array<surface_probe::Segment,5> floor{}; // Relative to the measured root.
    float minimum_clearance{};
    bool valid() const noexcept {
        if(!motion.valid() || !anchor.valid() || !std::isfinite(minimum_clearance) ||
           minimum_clearance<0 || minimum_clearance>20)return false;
        for(const auto& ray:floor) {
            for(unsigned i=0;i<3;++i)
                if(!std::isfinite(ray.start[i]) || !std::isfinite(ray.end[i]) ||
                   std::abs(ray.start[i])>20 || std::abs(ray.end[i])>20)return false;
            const float dy=ray.end[1]-ray.start[1];
            if(dy>=0 || dy< -20 || std::abs(ray.end[0]-ray.start[0])>.00001f ||
               std::abs(ray.end[2]-ray.start[2])>.00001f)return false;
            const float x=ray.start[0]-floor[0].start[0],z=ray.start[2]-floor[0].start[2];
            if(x*x+z*z>4)return false;
        }
        return true;
    }
};
struct Anchor {
    surface_probe::Vec target{};
    float displacement{};
    unsigned checked_rays{};
    bool valid{};
};
template<class Context> struct Sample {
    Context context;
    surface_probe::Shape body;
    std::uint64_t body_owner{}, queried_at{};
    surface_probe::Vec point{}, query_normal{};
    bool valid{};
    surface_probe::OwnerStamp world_owner{};
    // A broad surface can span independently authenticated static pieces.
    // Keep every additional shape and its own complete native owner stamp;
    // the central contact identity remains body, never a neighboring shape.
    // These are allocation/owner lifetimes, not transform stamps. As with the
    // center, same-incarnation editor relocation is not proven unchanged.
    std::array<surface_probe::Shape,4> adjacent_shapes{};
    std::array<surface_probe::OwnerStamp,4> adjacent_world_owners{};
    unsigned adjacent_shape_count{};
    // This is query geometry, never actual board support or prediction normal.
    // Revalidation of the live body is also required in the authorized callback.
    bool fresh_for(const Context& current, std::uint64_t now) const noexcept {
        return valid && current.fresh(now) && context.native.fresh(now) && now >= queried_at &&
            now - queried_at <= observation_lease_ms && context.owner == current.owner &&
            context.client_context == current.client_context && context.world == current.world &&
            context.world_generation == current.world_generation && context.self_entity == current.self_entity &&
            context.self_generation == current.self_generation && context.native.generations == current.native.generations &&
            context.native.air_episode() == current.native.air_episode() &&
            context.native.airborne == current.native.airborne;
    }
};
template<class Context> struct ContactSample {
    Sample<Context> wall{},floor{};
    Anchor anchor{};
    float clearance{};
    bool valid{};
};
struct Trace : surface_probe::Trace {
    // Anchor operands survive individual clearance-ray diagnostics.
    surface_probe::Vec anchor_root{}, anchor_body{}, anchor_target{};
    float anchor_displacement{};
};
namespace detail {
inline surface_probe::Vec sub(surface_probe::Vec a, surface_probe::Vec b) noexcept {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}
inline float dot(surface_probe::Vec a, surface_probe::Vec b) noexcept {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
inline surface_probe::Vec cross(surface_probe::Vec a, surface_probe::Vec b) noexcept {
    return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}
inline bool finite(surface_probe::Vec v) noexcept {
    for (const float x : v) if (!std::isfinite(x) || std::abs(x)>100000) return false;
    return true;
}
inline bool unit(surface_probe::Vec& v) noexcept {
    const float length = std::sqrt(dot(v,v));
    if (!std::isfinite(length) || length < .00001f) return false;
    for (float& x : v) x /= length;
    return true;
}
inline bool plane(const std::array<surface_probe::Vec, 5>& points, surface_probe::Vec& normal) noexcept {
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
