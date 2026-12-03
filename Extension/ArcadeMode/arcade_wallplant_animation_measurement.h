#pragma once
#include "Extension/Skater/contact_pose_math.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace dingosdk::arcade_mode::wallplant_animation {
inline constexpr std::uint64_t hold_duration_ms=160;
// The physical entry owns this clock. A late client tick has less time to show
// the held native sample; it cannot restart or extend the physical phase.
inline std::optional<std::uint64_t> hold_remaining_ms(std::uint64_t start,std::uint64_t now,
        std::uint64_t expires=0) noexcept {
    if(!start || start>UINT64_MAX-hold_duration_ms)return {};
    if(!expires)expires=start+hold_duration_ms;
    if(expires<start+hold_duration_ms || now<start || now>=expires)return {};
    return expires-now;
}
struct FootWallMeasurement { float signed_plane_distance{},tangent_distance{}; };
using PlantFrame=contact_pose::Frame;
inline bool consider_plant_frame(std::optional<PlantFrame>& best,float time,std::uint16_t joint,
        const std::array<float,3>& relative,const std::array<float,3>& direction) noexcept {
    return contact_pose::consider_frame(best,time,joint,relative,direction);
}
inline std::optional<std::array<float,3>> hold_wall_direction(const std::array<float,3>& normal,
        const std::array<float,4>& rotation) noexcept {
    return contact_pose::surface_direction(normal,rotation);
}
// Joint origins and collision point share world space. Report distances only:
// joint proximity does not prove the sole touches the wall or physical anchoring.
inline std::optional<FootWallMeasurement> measure_foot_wall(const std::array<float,3>& foot,
        const std::array<float,3>& point,const std::array<float,3>& normal) noexcept {
    float norm{},distance{},length{};
    for(std::size_t i=0;i<3;++i) {
        if(!std::isfinite(foot[i]) || !std::isfinite(point[i]) || !std::isfinite(normal[i]))return {};
        const auto d=foot[i]-point[i];
        norm+=normal[i]*normal[i];distance+=d*normal[i];length+=d*d;
    }
    if(!std::isfinite(length) || !std::isfinite(distance) || std::abs(norm-1.f)>.001f)return {};
    return FootWallMeasurement{distance,std::sqrt(std::fmax(0.f,length-distance*distance))};
}
}
