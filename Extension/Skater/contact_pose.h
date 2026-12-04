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
enum class SelectionFailure { none,request,native_pose,authored_pose,support,level,surface,reach };
struct SelectionReport {
    SelectionFailure failure{SelectionFailure::request};
    std::size_t samples{},level_refused{},reach_refused{};
    arm_reach::ReachDistances closest_reach{};
    float closest_gap{},closest_time{};
    std::uint16_t closest_joint{};
};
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
        std::optional<Surface> surface={},SelectionReport* report=nullptr) {
    SelectionReport local;
    const auto refuse=[&](SelectionFailure failure)->std::optional<Selection> {
        local.failure=failure;if(report)*report=local;return {};
    };
    if(report)*report=local;
    if(native.size()!=anim_studio::skeleton_joints || clip.joints!=native.size() ||
       ground>=clip.joints || candidates.empty() || candidates.size()>8 ||
       std::any_of(candidates.begin(),candidates.end(),[&](auto joint){return joint<2 || joint>=clip.joints;}) || clip.times.empty() || clip.frames.size()/clip.joints<clip.times.size())return {};
    if(!valid_pose(native))return refuse(SelectionFailure::native_pose);
    std::optional<Frame> best;
    std::optional<Selection> result;
    std::vector<anim_studio::Joint> pose(native.begin(),native.end());
    for(std::size_t i=0;i<clip.times.size();++i) {
        if(!std::isfinite(clip.times[i]) || clip.times[i]<0 || clip.times[i]>clip.duration())return refuse(SelectionFailure::authored_pose);
        const auto authored=clip.frame(i);
        if(!valid_pose(authored))return refuse(SelectionFailure::authored_pose);
        ++local.samples;
        const auto support=anim_studio::world(authored,ground);
        std::optional<arm_reach::ContactFrame> reference;
        std::uint16_t selected{};
        float height{};
        for(const auto joint:candidates) {
            const auto foot=anim_studio::world(authored,joint);
            const auto frame=arm_reach::contact_frame(foot,support);
            if(!frame)return refuse(SelectionFailure::support);
            const auto clearance=frame->clearance*foot.scale[0];
            if(!reference || clearance<height) {reference=frame;selected=joint;height=clearance;}
        }
        std::copy(native.begin(),native.end(),pose.begin());
        skater_animation::blend_body_pose(pose,authored,clip,1.f);
        if(level_body && !skater_animation::level_contact_pose(pose,selected)) {
            ++local.level_refused;local.failure=SelectionFailure::level;continue;
        }
        const auto placement=anim_studio::world(pose,anim_studio::placement_joint);
        const auto scale=(placement.scale[0]+placement.scale[1]+placement.scale[2])/3;
        const auto foot=anim_studio::world(pose,selected);
        if(!anim_studio::finite(placement) || !anim_studio::finite(foot) || !std::isfinite(scale) || scale<=.00001f)return refuse(SelectionFailure::native_pose);
        if(surface) {
            const auto target=level_body?skater_animation::held_surface_target(foot,*reference,surface->point,surface->normal):
                arm_reach::contact_target(foot,*reference,surface->point,surface->normal);
            if(!target)return refuse(SelectionFailure::surface);
            auto reached_pose=pose;
            arm_reach::ReachDistances distances;
            bool reached{};
            if(level_body)reached=skater_animation::reach_contact_pair(reached_pose,selected,
                target->position,target->rotation,&distances);
            else {
                const auto single=arm_reach::reach_joint(reached_pose,selected,target->position,1,target->rotation,&distances);
                reached=single.valid && single.reached;
            }
            if(!reached) {
                if(distances.valid) {
                    const auto gap=std::max({0.f,distances.minimum-distances.target,distances.target-distances.maximum});
                    if(!local.closest_reach.valid || gap<local.closest_gap) {
                        local.closest_reach=distances;local.closest_gap=gap;
                        local.closest_time=clip.times[i];local.closest_joint=selected;
                    }
                }
                ++local.reach_refused;local.failure=SelectionFailure::reach;continue;
            }
        }
        auto relative=anim_studio::rotate(anim_studio::conjugate(placement.rotation),
            {foot.position[0]-placement.position[0],foot.position[1]-placement.position[1],foot.position[2]-placement.position[2]});
        for(auto& value:relative)value/=scale;
        if(!consider_frame(best,clip.times[i],selected,relative,wall_direction))return refuse(SelectionFailure::surface);
        if(best->time==clip.times[i] && best->joint==selected)result=Selection{*best,*reference};
    }
    if(result)local.failure=SelectionFailure::none;
    else if(local.reach_refused)local.failure=SelectionFailure::reach;
    else if(local.level_refused)local.failure=SelectionFailure::level;
    if(report)*report=local;
    return result;
}
}
