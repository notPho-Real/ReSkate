#pragma once
#include "arcade_input_policy.h"
#include "Engine/Game/Skater/rail_pop.h"

namespace dingosdk::arcade_mode {
using skater_control::rail_pop_physics_state;
using skater_control::rail_pop_input_ready;
using skater_control::rail_pop_input_continues;
using skater_control::rail_pop_jump;
using skater_control::rail_pop_followup_continues;
struct RailPopReleaseProof : skater_control::RailPopReleaseProof<InputNativeContext> {
    void begin(const InputNativeContext& frame,std::uint64_t pressed) noexcept {
        skater_control::RailPopReleaseProof<InputNativeContext>::begin(frame,pressed,InputTiming::direction_ms);
    }
};
}
