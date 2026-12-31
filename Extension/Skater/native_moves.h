#pragma once
// Reads what the plants in Engine/Game/Skater/moves.h need from the game and
// holds the three gameplay options they are made with. In launches.cpp.
#include "no_bail.h"
#include "Engine/Game/Skater/moves.h"

namespace dingosdk::native_moves {
// Client thread: finds the game's state assets. Nothing is available before that.
void tick(std::uintptr_t image, bool permitted) noexcept;
bool available() noexcept;
moves::PlantObservation observe(const NoBailSkater& owner, std::uint64_t now, std::uint64_t step) noexcept;
// Keeps the options for this read. True once the game itself has read all three.
bool hold_options(const std::array<bool, 3>& values, std::uint64_t since, std::uint64_t now) noexcept;
void release_options() noexcept;
// How far up the board's own up axis points: 1 upright, -1 upside down.
std::optional<float> board_up(const NoBailSkater& owner) noexcept;
}
