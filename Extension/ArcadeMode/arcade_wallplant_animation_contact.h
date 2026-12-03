#pragma once
#include "arcade_wallplant_animation_measurement.h"
#include "Extension/Skater/skater_skeleton.h"
#include "Extension/Skater/contact_pose.h"

namespace dingosdk::arcade_mode::wallplant_animation {
using PlantContact=contact_pose::Selection;
using ContactSurface=contact_pose::Surface;
inline bool valid_contact_pose(std::span<const anim_studio::Joint> pose) noexcept {
    return contact_pose::valid_pose(pose);
}
inline std::optional<PlantContact> plant_contact(const anim_studio::Clip& clip,std::uint16_t ground,
        const anim_studio::Vec3& wall_direction,std::span<const anim_studio::Joint> native,bool level_body=false,
        std::optional<ContactSurface> surface={}) {
    constexpr std::array candidates{bonecam::joint::left_foot,bonecam::joint::right_foot};
    return contact_pose::select(clip,ground,candidates,wall_direction,native,level_body,surface);
}
}
