#pragma once
#include <array>
#include <cstdint>
namespace dingosdk::game::build::v20260929::animation_values {
inline constexpr std::uintptr_t core_position = 0x100, core_forward = 0x150, core_backwards = 0x5e4;
inline constexpr std::uintptr_t frame_source = 0x3c8, frame_flags = 0x10;
inline constexpr std::uintptr_t frame_context = 0x13dc, basis_context = 0x13c4;
inline constexpr std::uint32_t native_mask = 1u << 11, basis_mask = 1u << 13;
inline constexpr std::uintptr_t state_root = 0x3b8, export_state = 0x60, exported_flags = 0xa3;
// FEBA50 publishes independent configured animation inputs.47D7AC0 consumes
// packet+12/+13 into these context fields. They corroborate propagation, not
// physical stance, contact or successful execution of a trick.
inline constexpr std::uintptr_t mirrored_context = 0x13d0, preferred_mirroring_context = 0x13cc;
inline constexpr std::uint32_t mirrored_mask = 1u << 12, preferred_mirroring_mask = 1u << 26;
// Occupied per-rider animation graph properties, build 20260929. The descriptor carries
// its inline name and an encoded byte offset, not an array index. Boolean defaults
// are readable only through the authenticated zero-key-type contract below.
inline constexpr std::uintptr_t provider = 0x630, model = 0x610;
inline constexpr std::uintptr_t input = 0x28, output = 0x38, graph_bytes = 0x500;
inline constexpr std::uintptr_t type = 0x20, secondary_type = 0x60, key = 0x28;
inline constexpr std::uintptr_t bool_type = 0x61ab030, bool_secondary = 0x61ab080;
inline constexpr std::uintptr_t enum_type = 0x61926d8, enum_secondary = 0x6192728;
// Float interface 1182000 maps hash67745308 to asset+60; its +18
// getter11dd500 reads the occupied/inherited cell through11dcdd0.
// Physics IK1012fc0 uses this interface for left/right foot-to-deck reach.
inline constexpr std::uintptr_t float_type = 0x61ab550, float_secondary = 0x61ab5a0;
inline constexpr std::uintptr_t bool_name = 0x88, float_name = 0x78;
inline constexpr std::uintptr_t pages = 0x60, occupied = 0x71c, last_value = 0x718;
// Bool value getter 11dd4c0 first tries the per-model page through 11dcdd0.
// A zero key type bypasses that lookup and uses the asset's virtual default.
// P26 identifies the following default getter on Mirrored and Push.Mongo;
// it returns asset+78. Read-only observation, never a writable player value.
inline constexpr std::uintptr_t bool_default_slot = 0xa0, bool_default = 0x78;
inline constexpr std::uintptr_t bool_default_getter = 0x10ffbd0;
inline constexpr std::array<unsigned char,5> bool_default_getter_prefix{0x48,0x8d,0x41,0x78,0xc3};
// Bool secondary vtable +20: (descriptor+60, model+48, byte) allocates the
// per-model cell through 11dcff0 and writes that byte. The return is the local
// cell, even when its initial value was inherited. Call only on the owning job.
inline constexpr std::uintptr_t bool_setter_slot = 0x20;
inline constexpr std::uintptr_t bool_cell = 0x11dcff0;
inline constexpr std::array<unsigned char,19> bool_cell_prefix{
    0x48,0x89,0x6c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x20};
inline constexpr std::uintptr_t bool_setter = 0x11dd7a0, model_state = 0x48;
inline constexpr std::array<unsigned char,17> bool_setter_prefix{
    0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xc2,0x41,0x0f,0xb6,0xd8,0x48,0x8d,0x51,0xa0};
}
