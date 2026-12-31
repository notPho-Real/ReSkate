#pragma once
#include <cstdint>
#include <string_view>
#include "control_observation.h"
#include "engine.h"

namespace dingosdk::game::build::v20260929::push_grace {
// The time after a push in which a rolling board keeps its speed (Extension/Skater/push_grace.h),
// measured on 2026-12-30 by watching the two values below through 40 runs.
//
// The game keeps its animation scripts' own skater variables in a map from an asset object to a
// value. Two of them are the grace:
//  - `timer`, in seconds. A push that counts sets it to -3.5 for as long as it is flagged, and it
//    counts up from there. At 5.0 the grace is over: the limit below goes to 0 and the board slows.
//  - `limit`, in m/s: the speed up to which the grace holds. The scripts work it out from the pushes.
// A push does not count while a place on a ramp is stored in another of the variables: riding the
// steep part of a ramp stores one, and only leaving the ground clears it.
inline constexpr std::string_view timer = "Gameplay/SkaterVariables/EATVariable_Friction_GraceTimer";
inline constexpr std::string_view limit = "Gameplay/SkaterVariables/EATVariable_SpeedModel_GraceMaxSpeed";
inline constexpr float pushed = -3.5f, ended = 5.0f;
//
// The map hangs off the skater's entity three ways that all led to the same one: +0x78, then
// +0x60 -> +0xd0, +0x68 -> +0xa8 or +0x70 -> +0x90. The first and the second have to agree.
// It is an ordered tree of 128 nodes.
inline constexpr std::uintptr_t variables = 0x78;
inline constexpr std::uintptr_t ways[2][2]{{0x60, 0xd0}, {0x68, 0xa8}};
inline constexpr std::uintptr_t map_root = 0x10;
inline constexpr std::uintptr_t node_left = 0, node_right = 8, node_key = 0x20, node_type = 0x28, node_value = 0x30;
inline constexpr std::uintptr_t key_name = 0x18; // the asset object's name
inline constexpr std::uintptr_t value_type = engine::float_type;
// One word of the skater's context has the push flag, set for about 0.15 s by each push (the word
// at +0x13dc has a like bit that is not it: it stayed clear through eight pushes), and the two
// bits the game's brake code tests, the second with an amount.
inline constexpr std::uintptr_t request_flags = control_observation::request_words, brake_amount = 0x1880;
inline constexpr std::uint32_t pushing = 0x40, brake_held = 4, brake_squeezed = 2;
}
