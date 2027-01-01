#pragma once
#include "Extension/AnimationStudio/anim_core.h"
#include <cmath>
#include <span>

namespace dingosdk::skater_animation {
// Every solver here takes a joint's scale as one number, the mean of the three. This is how far
// the three may lie apart before that number stops being true: at one part in a hundred a leg
// is solved less than a centimetre off.
// The game's own pose needs the room. Its last joints creep away from an even scale while it runs
// (measured 2027-01-01: 1.00001 to 1.00003 in two and a half minutes) and never come back, so a
// limit of 0.00001 refused every wall pose for the rest of the session.
inline constexpr float uneven_scale_limit=.01f;
// A joint that can be posed and solved: finite, a rotation of length one, one scale above zero.
inline bool usable_joint(const anim_studio::Joint& joint) noexcept {
    if(!anim_studio::finite(joint) || joint.scale[0]<=1e-6f)return false;
    float square{};
    for(const auto value:joint.rotation)square+=value*value;
    const float limit=joint.scale[0]>.001f?joint.scale[0]*uneven_scale_limit:1e-5f;
    return std::abs(square-1.f)<=.001f && std::abs(joint.scale[0]-joint.scale[1])<=limit &&
        std::abs(joint.scale[0]-joint.scale[2])<=limit;
}
// Give every joint of a working copy the one scale the solvers read, so that the solvers in
// body_contact.h, which allow no drift, take it too. Changes nothing if a joint can't be used.
inline bool even_scales(std::span<anim_studio::Joint> pose) noexcept {
    for(const auto& joint:pose)if(!usable_joint(joint))return false;
    for(auto& joint:pose) {
        const float mean=(joint.scale[0]+joint.scale[1]+joint.scale[2])/3;
        joint.scale={mean,mean,mean};
    }
    return true;
}
}
