#pragma once
#include <cstddef>
#include <cstdint>

// How the game turns a skater over, read from its flight step at 4814840 and
// the start it calls at 4754420. In request_words (control_observation.h):
namespace dingosdk::game::build::v20260929::body_flip {
// Word 0: the stick asks for a front or a back flip. Seen on the Deck in flight.
inline constexpr std::size_t asked_word = 0;
inline constexpr std::uint32_t front_asked = 0x40000000, back_asked = 0x80000000;
// Word 1: a hand wants the board, or has it. A flip starts only with one.
inline constexpr std::size_t hands_word = 1;
inline constexpr std::uint32_t hands = 0x18;
// Word 1 too: the flip's own speed, integrated at 4756bb0. The stick held the
// way of the flip raises it, held back lowers it, and let go keeps it. Under the
// third the game picks the speed that ends the flip level with the landing.
inline constexpr std::uint32_t faster = 0x1, slower = 0x2, landing_assist = 0x4;
// Word 2: a flip has started. 47d8f28 copies it from the flight on every step.
// It stays until the flight ends, so a flight has one flip.
inline constexpr std::size_t turning_word = 2;
inline constexpr std::uint32_t turning = 0x100000;
// The start tilts the flip's axis by four times the wish to spin, at most one:
// a quarter of full stick to that side is already a whole roll. It also needs a
// flight long enough. The flight's own check at 4824cd0 records a wipeout when
// the hands let go during a flip, until the skater is falling and upright.
}
