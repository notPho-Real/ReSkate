#pragma once
#include "arm_reach.h"
#include "skater_skeleton.h"
#include "Extension/AnimationStudio/pose_math.h"
#include <limits>

namespace dingosdk::skater_animation {
// Project the origin into the intersection of two reach balls. Their centres
// are endpoint minus leg root, so the result is a shared hips displacement.
// A projection on either ball is sufficient unless both boundaries are active;
// in that case the closest point lies on their intersection circle.
inline std::optional<anim_studio::Vec3> closest_reach_translation(
        const anim_studio::Vec3& first, float first_radius,
        const anim_studio::Vec3& second, float second_radius) {
    using namespace anim_studio::pose_math;
    if(!finite(first) || !finite(second) || !std::isfinite(first_radius) ||
       !std::isfinite(second_radius) || first_radius<=0 || second_radius<=0)return {};
    using V=std::array<double,3>;
    const auto norm=[](const V& v){return std::hypot(v[0],v[1],v[2]);};
    const auto difference=[](const V& a,const V& b)->V{return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};};
    const V a{first[0],first[1],first[2]},b{second[0],second[1],second[2]};
    const double ra=first_radius,rb=second_radius;
    if(norm(a)<=ra && norm(b)<=rb)return anim_studio::Vec3{};
    const auto project=[&](const V& centre,double radius) {
        const auto size=norm(centre);
        const double t=size>radius?1-radius/size:0;
        return V{centre[0]*t,centre[1]*t,centre[2]*t};
    };
    const auto narrow=[](const V& value)->anim_studio::Vec3 {
        return {static_cast<float>(value[0]),static_cast<float>(value[1]),static_cast<float>(value[2])};
    };
    const auto on_a=project(a,ra),on_b=project(b,rb);
    if(norm(difference(on_a,b))<=rb)return narrow(on_a);
    if(norm(difference(on_b,a))<=ra)return narrow(on_b);
    const auto separation=difference(b,a);
    const double distance=norm(separation);
    if(distance<=0 || distance>ra+rb || distance<std::abs(ra-rb))return {};
    const double along=(ra*ra-rb*rb+distance*distance)/(2*distance);
    const double radius=std::sqrt(std::max(0.,ra*ra-along*along));
    V axis{},centre{};
    for(unsigned k=0;k<3;++k) {
        axis[k]=separation[k]/distance;
        centre[k]=a[k]+axis[k]*along;
    }
    double axial{};
    for(unsigned k=0;k<3;++k)axial+=centre[k]*axis[k];
    V planar{};
    for(unsigned k=0;k<3;++k)planar[k]=centre[k]-axis[k]*axial;
    const double planar_length=norm(planar);
    // With no preferred direction every point on a nonzero circle is equally
    // near. Refuse rather than invent a world-axis-dependent body direction.
    if(planar_length<=std::numeric_limits<double>::epsilon()) {
        if(radius>std::numeric_limits<double>::epsilon())return {};
        return narrow(centre);
    }
    V result{};
    for(unsigned k=0;k<3;++k)result[k]=centre[k]-radius*planar[k]/planar_length;
    return narrow(result);
}

// Solve two fixed feet using native bone lengths. Only hips translation and
// the existing two-bone solver's rotations may change. Placement stays native.
// This fits a drawn body to already-owned physical contact; it grants no
// contact, trajectory, balance or scoring authority.
inline bool reach_contact_pair(std::span<anim_studio::Joint> pose,std::uint16_t foot,
        const anim_studio::Vec3& target,const anim_studio::Quat& rotation,
        arm_reach::ReachDistances* distances=nullptr) {
    using namespace anim_studio;
    using namespace pose_math;
    if(distances)*distances={};
    if(pose.size()!=skeleton_joints || (foot!=bonecam::joint::right_foot && foot!=bonecam::joint::left_foot))return false;
    const auto other=foot==bonecam::joint::right_foot?bonecam::joint::left_foot:bonecam::joint::right_foot;
    std::array<Joint,skeleton_joints> result;
    std::copy(pose.begin(),pose.end(),result.begin());
    const auto held=world(result,other);
    arm_reach::ReachDistances first,second;
    const auto initial=arm_reach::reach_joint(result,foot,target,0,rotation,&first);
    const auto support=arm_reach::reach_joint(result,other,held.position,0,held.rotation,&second);
    if(distances)*distances=first;
    if(!initial.valid || !support.valid || !first.valid || !second.valid)return false;
    if(!initial.reached || !support.reached) {
        const auto root_of=[](std::uint16_t tip) {
            return static_cast<std::uint16_t>(parent(static_cast<std::uint16_t>(parent(tip))));
        };
        const auto root=world(result,root_of(foot)),board_root=world(result,root_of(other));
        // Leave enough room inside the spheres for float world/local conversion.
        // This tightens reach, never extends a leg or relaxes endpoint admission.
        float magnitude=1;
        for(const auto& value:{root.position,board_root.position,target,held.position})
            for(const float component:value)magnitude=std::max(magnitude,std::abs(component));
        const float roundoff=8*std::numeric_limits<float>::epsilon()*magnitude;
        const auto shift=closest_reach_translation(sub(target,root.position),first.maximum-roundoff,
            sub(held.position,board_root.position),second.maximum-roundoff);
        if(!shift)return false;
        const auto parent_pose=world(result,static_cast<std::uint16_t>(parent(hips_joint)));
        const auto local=rotate(conjugate(parent_pose.rotation),*shift);
        for(unsigned k=0;k<3;++k) {
            if(!std::isfinite(parent_pose.scale[k]) || parent_pose.scale[k]<=1e-6f)return false;
            result[hips_joint].position[k]+=local[k]/parent_pose.scale[k];
        }
    }
    const auto planted=arm_reach::reach_joint(result,foot,target,1,rotation);
    const auto kept=arm_reach::reach_joint(result,other,held.position,1,held.rotation);
    // These unchanged strict checks also enforce each leg's minimum reach.
    if(!planted.valid || !planted.reached || !kept.valid || !kept.reached)return false;
    std::copy(result.begin(),result.end(),pose.begin());
    return true;
}
}
