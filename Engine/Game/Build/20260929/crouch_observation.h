#pragma once
#include <cstddef>
#include <cstdint>

// Apart from control_observation.h, since only the control program reads it.
namespace dingosdk::game::build::v20260929::control_observation {
// Set in this word of request_words for each step in which the board rides on
// all wheels and has taken a crouch from the stick. All 495 recorded jumps from
// four wheels showed it first. None of 181 jumps out of a Manual did.
inline constexpr std::size_t crouch_taken_word = 3;
inline constexpr std::uint32_t crouch_taken = 0x2000;
}
