#pragma once
#include <array>
#include <cstdint>
namespace dingosdk::game::build::v20260929::grind_target {
// Ordinary airborne rail candidate selection. Native geometry and acceptance tests still run.
inline constexpr std::uintptr_t select = 0x47fc590;
inline constexpr std::array<std::uint8_t,16> select_prefix{0x40,0x53,0x48,0x83,0xec,0x40,0x48,0x8b,0x81,0x98,0,0,0,0x48,0x8b,0xd9};
inline constexpr std::uintptr_t context = 0x98, request_gate = 0xaec, alignment = 0xb10;
inline constexpr std::uintptr_t requested = 0x17d0, request_flags = 0x13dc;
inline constexpr std::uint32_t requested_mask = 0x20000;
inline constexpr std::uintptr_t root = 0x3b8, target = 0x10, targeting = 0x1fb, direction = 0xc0;
// The AIR caller initializes an empty result, calls select, then tests
// selected before computing assistance. Its parent follows the local rig's
// selector member. The targeting record at root->target is independent.
inline constexpr std::uintptr_t rig_selector=0x8c0, selected=0xad0, output_active=0x30;
inline constexpr std::uintptr_t select_return=0x4804a71, family=0x1418;
inline constexpr std::uintptr_t selector_load=0x47741b2, clear_output=0x480493f, clear_selection=0x48049fa;
inline constexpr std::array<std::uint8_t,17> selector_load_prefix{
    0x48,0x8b,0x89,0xc0,0x08,0x00,0x00,0x48,0x8d,0x54,0x24,0x40,0xe8,0x6d,0x07,0x09,0x00};
inline constexpr std::array<std::uint8_t,8> clear_output_prefix{0x33,0xed,0x66,0xc7,0x42,0x30,0x00,0x00};
inline constexpr std::array<std::uint8_t,13> clear_selection_prefix{
    0x89,0x87,0xdc,0x0a,0x00,0x00,0x40,0x88,0xaf,0xd0,0x0a,0x00,0x00};
inline constexpr std::array<std::uint8_t,13> consume_prefix{
    0x80,0xbf,0xd0,0x0a,0x00,0x00,0x01,0x0f,0x85,0x93,0x01,0x00,0x00};
// The native chooser consumes the published contact pair and rail type.
// These fields are observed only in development traces.
inline constexpr std::uintptr_t contact_pair=0xfb0, contact_type=0xdb8;
}
