#pragma once
#include "native_control_state.h"

namespace dingosdk::skater_control {
// Copy of the sole native physics producer. This projection neither publishes
// physics nor supplies support, geometry, a named trick or a new episode.
struct ControlObservation : Frame {
    bool operator==(const ControlObservation&) const = default;
    bool required{true};
    bool contacts_known{};
    struct AirEpisode {
        std::uint64_t number{},departure{};
        bool operator==(const AirEpisode&) const = default;
    };
    AirEpisode air_episode() const noexcept {return {airborne_episode,air_departure};}
    struct Generations {
        std::uint64_t owner{},contact{},action{};
        bool operator==(const Generations&) const = default;
    } generations;
    struct Selection {
        bool operator==(const Selection&) const = default;
        bool valid{};std::uintptr_t object{};
        std::uint32_t state{},mode{},stance{};
        std::int32_t id{-1};std::uint64_t mode_generation{};
    } flip;
    static ControlObservation from_frame(const Frame& value) noexcept {
        ControlObservation result;static_cast<Frame&>(result)=value;
        result.contacts_known=value.valid;
        result.generations={value.owner_generation,value.contact_generation,value.action_generation};
        result.flip={value.flip_known,value.selection_object,value.state,value.mode,
            value.stance_and_push,value.flip_id,value.mode_generation};
        return result;
    }
    bool fresh(std::uint64_t now) const noexcept {
        return valid && owner_generation && contact_generation && action_generation && physics_step &&
            now>=sampled_at && now-sampled_at<=150;
    }
    bool follows(const ControlObservation& previous) const noexcept {
        if(!previous.valid)return true;
        if(physics_step<previous.physics_step || sampled_at<previous.sampled_at)return false;
        if(owner_generation!=previous.owner_generation)
            return owner_generation>previous.owner_generation && physics_step>previous.physics_step;
        return owner==previous.owner && contact_generation>=previous.contact_generation &&
            action_generation>=previous.action_generation && airborne_episode>=previous.airborne_episode &&
            air_departure>=previous.air_departure &&
            (physics_step!=previous.physics_step || static_cast<const Frame&>(*this)==static_cast<const Frame&>(previous));
    }
};
}
