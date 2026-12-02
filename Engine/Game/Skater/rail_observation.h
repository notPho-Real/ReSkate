#pragma once
#include "native_control_state.h"

namespace dingosdk::skater_control {
// Copy of the sole native physics producer. This projection neither publishes
// physics nor supplies a grind identity, geometry, named trick or new episode.
struct RailObservation : Frame {
    bool required{true};
    struct Generations {std::uint64_t owner{},contact{},action{};} generations;
    struct Selection {
        bool valid{};std::uintptr_t object{};
        std::uint32_t state{},mode{},stance{};
        std::int32_t id{-1};std::uint64_t mode_generation{};
    } flip;
    static RailObservation from_frame(const Frame& value) noexcept {
        RailObservation result;static_cast<Frame&>(result)=value;
        result.generations={value.owner_generation,value.contact_generation,value.action_generation};
        result.flip={value.flip_known,value.selection_object,value.state,value.mode,
            value.stance_and_push,value.flip_id,value.mode_generation};
        return result;
    }
    bool fresh(std::uint64_t now) const noexcept {
        return valid && owner_generation && contact_generation && action_generation && physics_step &&
            now>=sampled_at && now-sampled_at<=150;
    }
    bool follows(const RailObservation& previous) const noexcept {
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
