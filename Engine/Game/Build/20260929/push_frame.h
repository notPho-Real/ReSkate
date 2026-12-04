#pragma once
#include "Engine/Game/Build/fingerprint.h"

namespace dingosdk::game::build::v20260929::push_frame {
// Supported image fbce74d5e28ef525dbba2cb4adbebc13405bdbd88f31bc940bca45e4ae88b8f9.
// 47D1DF0 copies physical board body8 to context+40, then multiplies its
// longitudinal axis by +1/-1 selected by context13C4 mask2000. 4745060
// consumes that signed axis for its push increment. This is separate from
// the evaluated rig motion target and does not identify the board nose.
// The copy at 47D1E3C..47D1E51 and signed-axis stores at 47D1FCF..47D1FE4
// authenticate this producer's inputs, not equality with a later body8 read.
inline constexpr std::uintptr_t core_context=0x3c0;
inline constexpr std::uintptr_t board_axis=0x60,push_axis=0x3a0;
inline constexpr std::uintptr_t request_word=0x13c4,direction_sign=0x1804;
inline constexpr std::uintptr_t requested_speed=0x17f4,fallback_speed=0x17f0,forward_speed=0x17fc;
inline constexpr std::uint32_t reverse_mask=0x2000,push_mask=0x40;
inline constexpr std::uintptr_t update=0x47d1df0,increment=0x4745060;
inline constexpr std::array<unsigned char,16> update_prefix{
    0x48,0x8b,0xc4,0x48,0x89,0x58,0x08,0x57,0x48,0x81,0xec,0xc0,0x00,0x00,0x00,0x48};
inline constexpr std::array<unsigned char,16> increment_prefix{
    0x48,0x83,0xec,0x28,0x33,0xc0,0x48,0x89,0x42,0x10,0x48,0x89,0x42,0x18,0x48,0x89};
}
