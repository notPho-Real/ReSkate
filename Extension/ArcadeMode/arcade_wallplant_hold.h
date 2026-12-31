#pragma once
#include "arcade_wallplant.h"
#include "Engine/Game/Skater/native_contact_hold.h"

namespace dingosdk::arcade_mode {
// Preserve the existing native release proof through the generic SDK contact
// transaction. The caller still owns admission and the actual physical write.
inline bool wallplant_release_continuity_current(const WallplantCommand& command,
        const NativeInputFrame& released,const NativeInputFrame& live,
        std::uint64_t released_at,std::uint64_t now,
        std::uint32_t selected,std::uint32_t previous,bool contact_target) noexcept {
    const skater_control::ContactHoldReceipt receipt{static_cast<bool>(command),command.native,
        command.input_sequence,command.contact,command.issued_at};
    return skater_control::contact_release_continuity_current(
        receipt,released,live,released_at,now,selected,previous,contact_target);
}
inline bool wallplant_release_departure_current(const WallplantCommand& command,
        const NativeInputFrame& released,const NativeInputFrame& live,
        std::uint64_t released_at,std::uint64_t now,
        std::uint32_t selected,std::uint32_t previous) noexcept {
    return wallplant_release_continuity_current(command,released,live,released_at,now,selected,previous,false);
}
// The same release may still be in its original contact state while native
// movement leaves the wall. This permits orientation handoff only; it cannot
// extend the plant, request a state, move a body or renew the release lease.
inline bool wallplant_release_ground_current(const WallplantCommand& command,
        const NativeInputFrame& released,const NativeInputFrame& live,
        std::uint64_t released_at,std::uint64_t now,std::uint32_t selected) noexcept {
    return wallplant_release_continuity_current(command,released,live,released_at,now,selected,0,true);
}
inline bool wallplant_release_velocity_current(const WallplantCommand& command,
        const std::array<float,3>& velocity) noexcept {
    for(unsigned axis=0;axis<3;++axis)
        if(!std::isfinite(velocity[axis]) || !std::isfinite(command.after[axis]) ||
           !std::isfinite(command.normal[axis]))return false;
    const float outward=velocity[0]*command.normal[0]+velocity[2]*command.normal[2];
    return velocity[1]>0 && velocity[1]<=command.after[1] && outward>0 &&
        std::hypot(velocity[0],velocity[2])<=std::hypot(command.after[0],command.after[2]);
}
// How far the held skater may be brought to its place beside the wall. At an
// angle that place lies further along than the wall is away.
inline constexpr float wallplant_longest_adjustment=.90f;
inline bool wallplant_hold_anchor_current(const WallplantCommand& command,
        const std::array<float,3>& root) noexcept {
    if(!command.anchor_verified)return false;
    for(unsigned axis=0;axis<3;++axis)
        if(!std::isfinite(root[axis]) || !std::isfinite(command.anchor[axis]))return false;
    return std::hypot(root[0]-command.anchor[0],root[1]-command.anchor[1],
        root[2]-command.anchor[2])<=wallplant_longest_adjustment;
}
// Preserve the accepted gameplay duration while reusing the SDK's generic
// native contact/return continuity. Qualification, geometry and physical writes
// stay with their existing owners; this receipt admits none of them.
class WallplantHoldContinuity : public skater_control::ContactHoldContinuity {
    using Base=skater_control::ContactHoldContinuity;
    static_assert(InputTiming::native_sample_lease_ms==Base::observation_lease_ms);
public:
    static constexpr std::uint64_t duration_ms=160;
    const WallplantCommand& command() const noexcept { return command_; }
    void cancel(const char* reason="cancel") noexcept { command_={};Base::cancel(reason); }
    bool begin(const WallplantCommand& command,std::uint64_t now) noexcept {
        cancel();
        const skater_control::ContactHoldReceipt receipt{static_cast<bool>(command),command.native,
            command.input_sequence,command.contact,command.issued_at};
        if(!Base::begin(receipt,now,command.hold_duration_ms))return false;
        command_=command;return true;
    }
    bool observe(const NativeInputFrame& frame,std::uint64_t now) noexcept {
        const bool result=Base::observe(frame,now);
        if(!result)command_={};
        return result;
    }
    bool release_bridge(std::uint64_t now) noexcept {
        const bool result=Base::release_bridge(now);
        if(!result)command_={};
        return result;
    }
private:
    WallplantCommand command_{};
};

}
