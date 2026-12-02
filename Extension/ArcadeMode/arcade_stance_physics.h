#pragma once
#include "arcade_native_input_state.h"
#include "arcade_input_policy.h"
#include "Engine/Game/Skater/native_riding_pose.h"

namespace dingosdk::arcade_mode {
// One observation on the existing native input clock, not a second input
// engine or an animation clock. A consumer can never renew its source lease.
class StancePhysicsSource {
public:
    void clear() noexcept {pose_.reset();native_={};owner_={};}
    void publish(NativeInputOwner owner,const InputNativeContext& native,
                 std::optional<NativeRidingPose> pose) noexcept {
        // Ordinary native riding uses mode1 (also accepted by the transaction
        // admission). Retaining its measured pose grants no stance authority;
        // competing actions remain excluded by the coordinator.
        if(!owner.valid() || !native.required || !native.fresh(native.sampled_at) ||
           !native.flip.valid || !native.flip.object || native.flip.state!=100 || native.flip.mode>1 ||
           native.airborne || native.rail_family || !pose) {clear();return;}
        if(owner==owner_ && native.generations.owner==native_.generations.owner) {
            if(native.physics_step<native_.physics_step || native.sampled_at<native_.sampled_at ||
               (native.physics_step==native_.physics_step && native!=native_)) {clear();return;}
            if(native.physics_step==native_.physics_step)return;
        }
        owner_=owner;native_=native;pose_=pose;
    }
    const NativeRidingPose* current(NativeInputOwner owner,const InputNativeContext& native,
                                   std::uint64_t now) const noexcept {
        return pose_ && owner==owner_ && native==native_ && native.fresh(now)?&*pose_:nullptr;
    }
private:
    NativeInputOwner owner_{};
    InputNativeContext native_{};
    std::optional<NativeRidingPose> pose_;
};
}
