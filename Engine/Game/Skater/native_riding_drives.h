#pragma once
#include "Engine/Game/Build/20260929/riding_drives.h"
#include "Engine/Game/Build/20260929/body_drive.h"
#include "Engine/Game/World/body_hit_identity.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"
#include <optional>

namespace dingosdk {
// Solver ownership and enablement only. These observations do not prove sole
// contact, force convergence or riding stance. Joint order follows the
// authenticated rig body mapping in riding_drives::rig_bones.
struct NativeRidingDrives {
    using Handle=body_hit_identity::NativeHandle;
    struct Joint {
        Handle handle{},driven{};
        bool enabled{},driven_first{};
        bool operator==(const Joint&) const=default;
    };
    std::uintptr_t core{},world{},state{},joint_generations{},body_generations{};
    std::uintptr_t allocated{},retiring{},enabled{},endpoints{};
    std::uint32_t joint_capacity{},body_capacity{};
    Handle anchor{};
    std::array<Joint,5> joints{};
    bool operator==(const NativeRidingDrives&) const=default;
};
class NativeRidingDriveReader {
    std::uintptr_t base_{};
    bool attempted_{};
public:
    bool available(std::uintptr_t base) const noexcept {return base_ && base_==base;}
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::riding_drives;
        namespace d=game::build::v20260929::body_drive;
        if(attempted_)return base_ && base_==base;
        attempted_=true;
        if(!native_tag_binding_detail::pointer(base))return false;
        for(const auto& pin:a::contracts) {
            auto bytes=pin.bytes;
            if(!read(base+pin.rva,bytes) || bytes!=pin.bytes)return false;
        }
        auto bytes=d::joint_valid.bytes;
        if(!read(base+d::joint_valid.rva,bytes) || bytes!=d::joint_valid.bytes)return false;
        base_=base;return true;
    }
    // Caller supplies the current local core from the original physics phase.
    // It must keep that same owner current throughout this read. No native
    // function runs; no joint, anchor, pose, property or enable bit is changed.
    template<class Reader,class Current>
    std::optional<NativeRidingDrives> observe(Reader&& read,Current&& current,
            std::uintptr_t base,std::uintptr_t core) const noexcept {
        namespace a=game::build::v20260929::riding_drives;
        namespace d=game::build::v20260929::body_drive;
        namespace r=game::build::v20260929::rigid_bodies;
        namespace p=game::build::v20260929::physics_bodies;
        using native_tag_binding_detail::pointer;
        using body_hit_identity::element;
        if(!base_ || base_!=base || !pointer(core) || !current())return std::nullopt;
        const auto capture=[&]()->std::optional<NativeRidingDrives> {
            if(!current())return std::nullopt;
            NativeRidingDrives out;out.core=core;std::uintptr_t owner{};std::uint8_t ready{};
            const auto controller=core+a::controller;
            if(!read(core+a::bodies_ready,ready) || ready!=1 ||
               !read(controller+a::owner,owner) || owner!=core ||
               !read(controller+a::world,out.world) || !pointer(out.world) ||
               !read(out.world+p::store_offset,out.state) || !pointer(out.state) ||
               !read(out.world+d::joint_capacity,out.joint_capacity) ||
               !out.joint_capacity || out.joint_capacity>0x100000 ||
               !read(out.state+r::body_capacity,out.body_capacity) ||
               !out.body_capacity || out.body_capacity>0x100000 ||
               !read(out.world+a::generations,out.joint_generations) || !pointer(out.joint_generations) ||
               !read(out.world+r::world_body_generations,out.body_generations) || !pointer(out.body_generations) ||
               !read(out.state+r::allocated_bits,out.allocated) || !pointer(out.allocated) ||
               !read(out.world+d::body_retirement_bits,out.retiring) || !pointer(out.retiring) ||
               !read(out.state+a::enabled,out.enabled) || !pointer(out.enabled) ||
               !read(out.state+a::endpoints,out.endpoints) || !pointer(out.endpoints))return std::nullopt;
            const auto body_current=[&](const NativeRidingDrives::Handle& body) {
                std::uint32_t generation{};std::uint8_t allocated{},queued{};
                return current() && body.world==out.world && body.index<out.body_capacity &&
                    element(read,out.allocated,body.index>>3,allocated) && (allocated&(1u<<(body.index&7))) &&
                    element(read,out.retiring,body.index>>3,queued) && !(queued&(1u<<(body.index&7))) &&
                    element(read,out.body_generations,body.index,generation) && generation==body.generation;
            };
            if(!read(controller+a::anchor,out.anchor) || !body_current(out.anchor))return std::nullopt;
            for(std::size_t i=0;i<out.joints.size();++i) {
                auto& joint=out.joints[i];std::uint32_t generation{},first{},second{};std::uint8_t enabled{};
                if(!current() || !read(controller+a::joints[i],joint.handle) ||
                   joint.handle.world!=out.world || joint.handle.index>=out.joint_capacity ||
                   !element(read,out.joint_generations,joint.handle.index,generation) ||
                   generation!=joint.handle.generation || !read(core+a::driven[i],joint.driven) ||
                   !body_current(joint.driven) || joint.driven==out.anchor)return std::nullopt;
                for(std::size_t j=0;j<i;++j)
                    if(out.joints[j].handle==joint.handle || out.joints[j].driven==joint.driven)return std::nullopt;
                const auto packed=joint.handle.index+(joint.handle.index&~3u);
                if(!element(read,out.endpoints,packed,first) ||
                   !element(read,out.endpoints,packed+a::endpoint_second,second) ||
                   !((first==joint.driven.index && second==out.anchor.index) ||
                     (second==joint.driven.index && first==out.anchor.index)) ||
                   !element(read,out.enabled,joint.handle.index>>3,enabled))return std::nullopt;
                joint.enabled=(enabled&(1u<<(joint.handle.index&7)))!=0;
                joint.driven_first=first==joint.driven.index;
            }
            if(!read(core+a::bodies_ready,ready) || ready!=1)return std::nullopt;
            return current()?std::optional{out}:std::nullopt;
        };
        const auto before=capture();
        if(!before)return std::nullopt;
        const auto after=capture();
        return after && *after==*before && current()?after:std::nullopt;
    }
};
}
