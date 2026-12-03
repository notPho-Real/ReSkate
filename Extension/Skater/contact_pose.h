#pragma once
#include "contact_pose_math.h"
#include "arm_reach.h"
#include "body_contact.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>

namespace dingosdk::contact_pose {
struct Selection {
    Frame sample;
    arm_reach::ContactFrame frame;
};
struct Surface { anim_studio::Vec3 point,normal; };
inline bool valid_pose(std::span<const anim_studio::Joint> pose) noexcept {
    for(const auto& joint:pose) {
        if(!anim_studio::finite(joint))return false;
        float square{};
        for(const auto value:joint.rotation)square+=value*value;
        if(std::abs(square-1.f)>.001f || joint.scale[0]<=1e-6f ||
           std::abs(joint.scale[0]-joint.scale[1])>1e-5f || std::abs(joint.scale[0]-joint.scale[2])>1e-5f)return false;
    }
    return true;
}
// Choose the lowest caller-selected joint in the authored support frame, then
// maximize its reachable extent toward the observed surface across clip samples.
// The caller supplies the candidates; no trick, asset or physical owner is chosen.
inline std::optional<Selection> select(const anim_studio::Clip& clip,std::uint16_t ground,
        std::span<const std::uint16_t> candidates,
        const anim_studio::Vec3& wall_direction,std::span<const anim_studio::Joint> native,bool level_body=false,
        std::optional<Surface> surface={}) {
    if(native.size()!=anim_studio::skeleton_joints || clip.joints!=native.size() ||
       ground>=clip.joints || candidates.empty() || candidates.size()>8 ||
       std::any_of(candidates.begin(),candidates.end(),[&](auto joint){return joint<2 || joint>=clip.joints;}) || clip.times.empty() || clip.frames.size()/clip.joints<clip.times.size() ||
       !valid_pose(native))return {};
    std::optional<Frame> best;
    std::optional<Selection> result;
    std::vector<anim_studio::Joint> pose(native.begin(),native.end());
    for(std::size_t i=0;i<clip.times.size();++i) {
        if(!std::isfinite(clip.times[i]) || clip.times[i]<0 || clip.times[i]>clip.duration())return {};
        const auto authored=clip.frame(i);
        if(!valid_pose(authored))return {};
        const auto support=anim_studio::world(authored,ground);
        std::optional<arm_reach::ContactFrame> reference;
        std::uint16_t selected{};
        float height{};
        for(const auto joint:candidates) {
            const auto foot=anim_studio::world(authored,joint);
            const auto frame=arm_reach::contact_frame(foot,support);
            if(!frame)return {};
            const auto clearance=frame->clearance*foot.scale[0];
            if(!reference || clearance<height) {reference=frame;selected=joint;height=clearance;}
        }
        std::copy(native.begin(),native.end(),pose.begin());
        skater_animation::blend_body_pose(pose,authored,clip,1.f);
        if(level_body && !skater_animation::level_contact_pose(pose,selected))continue;
        const auto placement=anim_studio::world(pose,anim_studio::placement_joint);
        const auto scale=(placement.scale[0]+placement.scale[1]+placement.scale[2])/3;
        const auto foot=anim_studio::world(pose,selected);
        if(!anim_studio::finite(placement) || !anim_studio::finite(foot) || !std::isfinite(scale) || scale<=.00001f)return {};
        if(surface) {
            const auto target=level_body?skater_animation::held_surface_target(foot,*reference,surface->point,surface->normal):
                arm_reach::contact_target(foot,*reference,surface->point,surface->normal);
            if(!target)return {};
            auto reached_pose=pose;
            const auto reached=arm_reach::reach_joint(reached_pose,selected,target->position,1,target->rotation);
            if(!reached.valid || !reached.reached)continue;
        }
        auto relative=anim_studio::rotate(anim_studio::conjugate(placement.rotation),
            {foot.position[0]-placement.position[0],foot.position[1]-placement.position[1],foot.position[2]-placement.position[2]});
        for(auto& value:relative)value/=scale;
        if(!consider_frame(best,clip.times[i],selected,relative,wall_direction))return {};
        if(best->time==clip.times[i] && best->joint==selected)result=Selection{*best,*reference};
    }
    return result;
}
}
