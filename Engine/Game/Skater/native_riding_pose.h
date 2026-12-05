#pragma once
#include "Engine/Game/Build/20260929/skater_body.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Engine/Game/Skater/skater_body.h"
#include "Engine/Game/Skater/native_riding_drives.h"
#include "Engine/Game/Skater/native_riding_targets.h"
#include "Engine/Game/Skater/native_push_frame.h"
#include "Engine/Game/Skater/native_riding_actions.h"
#include "Engine/Game/Skater/native_riding_steering.h"
#include "Engine/Game/Skater/native_animation_root_frame.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace dingosdk {
// Native rigid-body observations. These do not establish which bodies drive
// an on-board animation, sole contact, nose/tail identity or riding stance.
struct NativeRidingPose {
    using Transform=std::array<float,16>;
    std::uintptr_t rig_physics{},rig_bodies{},board_physics{},board_bodies{};
    Transform left_foot{},right_foot{},hips{},board_reference{};
    std::array<float,3> travel_velocity{};
    // Native stance classification uses this rig target, not the hips or board
    // basis. It is an animation/physics target, never physical pose authority.
    std::optional<Transform> world_motion_target;
    // Original-step solver links, when available; still not a support verdict.
    std::optional<NativeRidingDrives> drives;
    std::optional<NativeRidingTargets> foot_targets;
    // Correlated native push inputs; this does not establish successful pushing.
    std::optional<NativePushFrame> push_frame;
    // Whole native action ownership on this same original physics observation.
    std::optional<NativeRidingActions> actions;
    // Cached steering inputs on this same physics sample, never turn success.
    std::optional<NativeRidingSteering> steering;
    std::optional<NativeAnimationRootFrame> animation_root_frame;
};
// Only call in the original local physics step after skater_physics::start has
// authenticated the supported body-transform contract. No native method runs.
template<class Reader>
std::optional<NativeRidingPose> read_native_riding_pose(Reader&& read,
        std::uintptr_t base,std::uintptr_t core,std::uintptr_t rig) noexcept {
    namespace state=game::build::v20260929::skater_state;
    namespace body=game::build::v20260929::skater_body;
    namespace source=game::build::v20260929::client_source_spawn;
    if(!base || !core || !rig)return std::nullopt;
    NativeRidingPose result;std::uintptr_t holder{},type{};std::uint32_t count{};
    if(!read(rig+state::rig_physics_offset,result.rig_physics) || !result.rig_physics ||
       !read(result.rig_physics,type) || type!=base+state::rig_physics_vtable ||
       !read(result.rig_physics+state::physics_bodies_offset,result.rig_bodies) || !result.rig_bodies ||
       !read(result.rig_bodies,count) || count!=state::rig_body_count ||
       !read(core+state::board_holder_offset,holder) || !holder ||
       !read(holder+state::board_physics_offset,result.board_physics) || !result.board_physics ||
       !read(result.board_physics,type) || type!=base+state::board_physics_vtable ||
       !read(result.board_physics+state::physics_bodies_offset,result.board_bodies) || !result.board_bodies ||
       !read(result.board_bodies,count) || count!=state::board_body_count)return std::nullopt;
    struct Body {std::uintptr_t pool,owner;std::size_t index;NativeRidingPose::Transform* pose;};
    const std::array<Body,4> bodies{{
        {result.rig_bodies,result.rig_physics,skater_body::index(skater_body::Bone::left_foot),&result.left_foot},
        {result.rig_bodies,result.rig_physics,skater_body::index(skater_body::Bone::right_foot),&result.right_foot},
        {result.rig_bodies,result.rig_physics,skater_body::index(skater_body::Bone::hips),&result.hips},
        {result.board_bodies,result.board_physics,source::reference_body_index,&result.board_reference}}};
    const auto valid_transform=[](const NativeRidingPose::Transform& value) noexcept {
        for(float v:value)if(!std::isfinite(v) || std::abs(v)>=100000)return false;
        for(unsigned a=0;a<3;++a)for(unsigned c=0;c<=a;++c) {
            float dot{};for(unsigned k=0;k<3;++k)dot+=value[a*4+k]*value[c*4+k];
            if(std::abs(dot-(a==c?1.f:0.f))>=.05f)return false;
        }
        return true;
    };
    for(const auto& b:bodies) {
        const auto at=b.pool+b.index*state::physics_body_size;std::uintptr_t owner{};
        if(!read(at+state::body_owner_offset,owner) || owner!=b.owner ||
           !read(at+body::body_transform_offset,*b.pose))return std::nullopt;
        if(!valid_transform(*b.pose))return std::nullopt;
    }
    // The board motion root supplies travel; body8 supplies orientation. Their
    // velocities/frames are not interchangeable during rotation.
    const auto root=result.board_bodies+state::board_root_body*state::physics_body_size;
    std::uintptr_t owner{};
    if(!read(root+state::body_owner_offset,owner) || owner!=result.board_physics ||
       !read(root+state::body_velocity_offset,result.travel_velocity))return std::nullopt;
    for(float v:result.travel_velocity)if(!std::isfinite(v) || std::abs(v)>=1000)return std::nullopt;
    // FE8BF0 consumes this world target when classifying evaluated foot targets.
    // Keep it separate from rigid feet, world travel and the physical board8.
    // Absence or a changing target must not erase an otherwise valid body pose.
    NativeRidingPose::Transform target{},target_after{};
    const auto target_at=rig+source::rig_world_motion_target;
    if(read(target_at,target) && valid_transform(target) &&
       read(target_at,target_after) && target_after==target)result.world_motion_target=target;
    std::uintptr_t after{};
    if(!read(rig+state::rig_physics_offset,after) || after!=result.rig_physics ||
       !read(result.rig_physics,after) || after!=base+state::rig_physics_vtable ||
       !read(result.rig_physics+state::physics_bodies_offset,after) || after!=result.rig_bodies ||
       !read(result.rig_bodies,count) || count!=state::rig_body_count ||
       !read(core+state::board_holder_offset,after) || after!=holder ||
       !read(holder+state::board_physics_offset,after) || after!=result.board_physics ||
       !read(result.board_physics,after) || after!=base+state::board_physics_vtable ||
       !read(result.board_physics+state::physics_bodies_offset,after) || after!=result.board_bodies ||
       !read(result.board_bodies,count) || count!=state::board_body_count ||
       !read(root+state::body_owner_offset,after) || after!=result.board_physics)return std::nullopt;
    for(const auto& b:bodies)
        if(!read(b.pool+b.index*state::physics_body_size+state::body_owner_offset,after) || after!=b.owner)
            return std::nullopt;
    return result;
}
}
