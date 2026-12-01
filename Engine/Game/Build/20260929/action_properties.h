#pragma once
#include <array>
#include <cstdint>

// Authenticated installed animation property used by the existing grab owner.
// Shared observation must not depend on a particular gameplay mode being ON.
namespace dingosdk::game::build::v20260929::action_properties {
inline constexpr std::array<std::uint8_t,16> grabbing{0x5a,0x63,0x51,0x18,0xf0,0xbd,0x1a,0xf5,0x18,0x51,0x63,0x5a,0xbd,0xf0,0xf5,0x1a};
}
