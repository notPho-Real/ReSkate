#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace dingosdk::contact_pose {
struct Frame {float time{},reach{};std::uint16_t joint{};};
inline bool consider_frame(std::optional<Frame>& best,float time,std::uint16_t joint,
        const std::array<float,3>& relative,const std::array<float,3>& direction) noexcept {
    if(!std::isfinite(time) || time<0)return false;
    float reach{};
    for(std::size_t i=0;i<3;++i) {
        if(!std::isfinite(relative[i]) || !std::isfinite(direction[i]))return false;
        reach+=relative[i]*direction[i];
    }
    if(!std::isfinite(reach))return false;
    if(!best || reach>best->reach)best=Frame{time,reach,joint};
    return true;
}
// Express the real surface-facing direction in the observed placement's frame.
// The intended outgoing direction is not the body's current orientation: the
// articulated native body can still be pitched, rolled or turning at admission.
inline std::optional<std::array<float,3>> surface_direction(const std::array<float,3>& normal,
        const std::array<float,4>& rotation) noexcept {
    for(auto value:normal)if(!std::isfinite(value))return {};
    float square{};
    for(auto value:rotation){if(!std::isfinite(value))return {};square+=value*value;}
    const auto n=std::hypot(normal[0],normal[1],normal[2]);
    if(n<.99f || n>1.01f || !std::isfinite(square) || std::abs(square-1.f)>.001f)return {};
    const std::array<float,3> q{-rotation[0],-rotation[1],-rotation[2]};
    const std::array<float,3> v{-normal[0]/n,-normal[1]/n,-normal[2]/n};
    const std::array<float,3> t{2*(q[1]*v[2]-q[2]*v[1]),2*(q[2]*v[0]-q[0]*v[2]),2*(q[0]*v[1]-q[1]*v[0])};
    return std::array<float,3>{v[0]+rotation[3]*t[0]+q[1]*t[2]-q[2]*t[1],
        v[1]+rotation[3]*t[1]+q[2]*t[0]-q[0]*t[2],v[2]+rotation[3]*t[2]+q[0]*t[1]-q[1]*t[0]};
}
}
