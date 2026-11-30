// Read-only native clip/tag layout for supported build 20260929.
// Extracted unchanged from the accepted flip transition reader. No new patch.
#pragma once
#include <array>
#include <cstdint>
namespace dingosdk::game::build::v20260929::flip_motion_entry {
// Memory-order GUIDs from the original animation assets, not animation IDs.
inline constexpr std::array<std::uint8_t,16> pop_guid{0x66,0x22,0x52,0xa1,0xa0,0x61,0xdc,0xb9,0xa1,0x52,0x22,0x66,0x61,0xa0,0xb9,0xdc};
inline constexpr std::array<std::uint8_t,16> jump_guid{0x5f,0x3f,0xf9,0x9d,0x8f,0xa4,0x03,0x87,0x9d,0xf9,0x3f,0x5f,0xa4,0x8f,0x87,0x03};

inline constexpr std::uintptr_t result_database=0x8;
inline constexpr std::uintptr_t database_clips=0xd0;
inline constexpr std::uintptr_t clip_vtable=0x61620e8;
inline constexpr std::uintptr_t clip_sequence=0x28;
inline constexpr std::uintptr_t sequence_vtable=0x61bab98;
inline constexpr std::uintptr_t sequence_actors=0x40;
inline constexpr std::uintptr_t actor_vtable=0x61ba838;
inline constexpr std::uintptr_t actor_set=0x30;
inline constexpr std::uintptr_t set_collections=0x28;
inline constexpr std::uintptr_t collection_tags=0x28;
inline constexpr std::uintptr_t boolean_tag_vtable=0x6189e38;
inline constexpr std::uintptr_t tag_state=0x40;
inline constexpr std::uintptr_t asset_guid_back=0x10;
inline constexpr std::uintptr_t tag_start=0x28;
inline constexpr std::uintptr_t tag_flags=0x2c;
inline constexpr std::uintptr_t tag_duration=0x30;
inline constexpr std::uintptr_t tag_enable=0x38;
inline constexpr std::uintptr_t tag_value=0x50;
inline constexpr std::uintptr_t clip_samples=0x38;
inline constexpr std::uintptr_t array_count_back=0x4;
inline constexpr std::uintptr_t pointer_stride=0x8;
inline constexpr std::uintptr_t sample_stride=0x10;
inline constexpr std::uintptr_t sample_tick=0x4;
inline constexpr std::uintptr_t object_tag_mask=0x4;
inline constexpr std::uint32_t array_count_mask=0x7fffffff;
inline constexpr std::uint32_t invalid_key=0xffffffff;
inline constexpr unsigned clip_key_shift=1, sample_key_shift=12;
inline constexpr std::uint32_t clip_key_mask=2047, sample_key_mask=16383, sample_key_field=0x03fff000;
inline constexpr std::uint16_t scaled_tag_flags=0xc0;
}
