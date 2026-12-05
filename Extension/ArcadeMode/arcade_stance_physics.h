#pragma once
#include "arcade_native_input_state.h"
#include "arcade_input_policy.h"
#include "arcade_stance_contacts.h"
#include "Engine/Game/Skater/native_riding_pose.h"
#include "Engine/Game/Skater/native_riding_publication.h"

namespace dingosdk::arcade_mode {
// One observation on the existing native input clock, not a second input
// engine or an animation clock. A consumer can never renew its source lease.
class StancePhysicsSource {
public:
    void clear() noexcept {clear_ground();board_=0;native_={};owner_={};}
    // Ownership survives a native action, but this receipt grants no action,
    // physical support, mirroring or consumer authority. It keeps the exact
    // input journal's original physics clock; polling cannot renew it.
    bool publish_owner(NativeInputOwner owner,const InputNativeContext& native) noexcept {
        if(!owner.valid() || !native.required || !native.generations.owner ||
           !native.fresh(native.sampled_at)) {clear();return false;}
        if(owner==owner_ && native.generations.owner==native_.generations.owner) {
            // Distinct original steps may share GetTickCount64's millisecond.
            // A repeated step still requires the exact original context.
            if(native.physics_step<native_.physics_step || native.sampled_at<native_.sampled_at ||
               (native.physics_step==native_.physics_step && native!=native_)) {
                clear();return false;
            }
            if(native.physics_step==native_.physics_step)return true;
        }
        clear_ground();board_=0;owner_=owner;native_=native;return true;
    }
    std::optional<InputNativeContext> owner_observation(NativeInputOwner owner,
            std::uint64_t generation,std::uint64_t now) const noexcept {
        return owner==owner_ && generation && generation==native_.generations.owner && native_.fresh(now)?
            std::optional{native_}:std::nullopt;
    }
    std::optional<InputNativeContext> owner_observation(NativeInputOwner owner,std::uint64_t now) const noexcept {
        return owner==owner_ && native_.generations.owner && native_.fresh(now)?std::optional{native_}:std::nullopt;
    }
    // Fresh physical board identity can renew an already owned pose through
    // native actions. It supplies no grounded pose, contact or RT admission.
    std::uintptr_t owner_board(NativeInputOwner owner,const InputNativeContext& native,std::uint64_t now) const noexcept {
        return owner==owner_ && native==native_ && native.fresh(now)?board_:0;
    }
    static bool accepts_ground_observation(const InputNativeContext& native) noexcept {
        // Ordinary native riding uses mode1 (also accepted by the transaction
        // admission). Retaining its measured pose grants no stance authority;
        // competing actions remain excluded by the coordinator.
        return native.required && native.fresh(native.sampled_at) && native.flip.valid &&
            native.flip.object && native.flip.state==100 && native.flip.mode<=1 &&
            !native.airborne && !native.rail_family;
    }
    void publish(NativeInputOwner owner,const InputNativeContext& native,
                 std::optional<NativeRidingPose> pose,std::optional<NativeRidingPublication> publication={},
                 std::optional<StanceBoardContactObservation> board_contact={}) noexcept {
        if(!publish_owner(owner,native))return;
        if(!board_ && pose)board_=pose->board_physics;
        if(!accepts_ground_observation(native) || !pose) {clear_ground();return;}
        // A separate owner-only publication may precede these ground reads on
        // this same original callback. Only the first complete pose is retained.
        if(pose_)return;
        pose_=pose;publication_=publication;
        board_contact_=board_contact && board_contact->owner==NoBailSkater{owner.base,owner.entity,owner.core,owner.context,owner.rig} &&
            board_contact->observed_step==native.physics_step &&
            board_contact->sampled_at<=native.sampled_at?board_contact:std::nullopt;
    }
    const NativeRidingPose* current(NativeInputOwner owner,const InputNativeContext& native,
                                   std::uint64_t now) const noexcept {
        return pose_ && owner==owner_ && native==native_ && native.fresh(now)?&*pose_:nullptr;
    }
    std::optional<NativeRidingPublication> publication(NativeInputOwner owner,const InputNativeContext& native,
                                                     std::uint64_t now) const noexcept {
        return current(owner,native,now)?publication_:std::nullopt;
    }
    std::optional<StanceBoardContactObservation> board_contact(NativeInputOwner owner,const InputNativeContext& native,
                                                             std::uint64_t now) const noexcept {
        return current(owner,native,now) && board_contact_ && now>=board_contact_->sampled_at &&
            now-board_contact_->sampled_at<=InputTiming::native_sample_lease_ms?board_contact_:std::nullopt;
    }
private:
    void clear_ground() noexcept {pose_.reset();publication_.reset();board_contact_.reset();}
    std::optional<StanceBoardContactObservation> board_contact_;
    NativeInputOwner owner_{};
    std::uintptr_t board_{};
    InputNativeContext native_{};
    std::optional<NativeRidingPose> pose_;
    std::optional<NativeRidingPublication> publication_;
};
}
