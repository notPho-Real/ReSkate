#pragma once
#include <array>
#include <cstdint>
#include "Engine/Game/Build/fingerprint.h"

// The landing that the game plans at takeoff. client_noclip.cpp is its only user, so it
// has its own header: client_source_spawn.h reaches files that have nothing to do with it.
namespace dingosdk::game::build::v20260929::client_source_spawn {
// AIR201 keeps the landing that its takeoff planned. 0x14481cf23 writes it, a few
// times in the first third of a second, and 0x144818f2c copies it to the animation
// on every step. The object's context pointer and elapsed clock are its own.
inline constexpr std::uintptr_t core_air_plan = 0x308;
inline constexpr std::uintptr_t air_plan_vtable = 0x65e8a18;
inline constexpr std::uintptr_t air_plan_context = 0x8;
inline constexpr std::array<std::uintptr_t,2> air_plan_normals{0x2e0,0x2f0};
inline constexpr std::uintptr_t air_plan_elapsed = 0x404;
inline constexpr std::uintptr_t air_plan_duration = 0x418;
}
