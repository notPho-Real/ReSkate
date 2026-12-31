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
// Whose they are, from the game's code: one component of the skater's entity runs its scripts. It is
// 0x48 bytes, and at +0x40 has a record that is its own (the component's destructor at 0xf8af80
// frees it with its size, 0x3b0). The record's first word is the variables object, which the
// record's constructor at 0x104bdb0 makes, and it is named again at the record's +0x18. The
// variables object has the map at +0x30, an ordered tree of 40 to 130 nodes that grows as the
// scripts first use a variable.
// Two ways that only looked right are why this follows owners alone: +0x78 and +0x1020 of the
// entity each led to the map in one launch and to something else in the next. The entity ends
// before the second, and what lies after it is any other object.
//
// The entity's components: a list of entries 0x20 apart, each with the component first, and each
// component with the list at +0x18. This one was the tenth of 39.
inline constexpr std::uintptr_t components = 0x70, first_component = 0x20, component_stride = 0x20, component_list = 0x18;
inline constexpr std::size_t most_components = 128;
inline constexpr std::uintptr_t scripts_class = 0x6171500, scripts_record = 0x40, record_variables[2]{0, 0x18};
inline constexpr std::uintptr_t variables_class = 0x63cb8c8, variables_map = 0x30;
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
