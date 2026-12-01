#pragma once
#include <array>
#include <cstdint>

namespace dingosdk::game::build::v20260929::native_asset_scope {
// 41ca7c0 prepares unload and 41ccf10 releases resources/clears the registry.
// Both enter 41b06c0's process resource critical section before their owner lock.
// 41b4b90 destroys a compartment/registry under the separate root critical
// section. The resident level lease additionally excludes manager shutdown.
// 158fd80/1590860 jump to imported EnterCriticalSection/LeaveCriticalSection.
// Use TryEnterCriticalSection on these same objects: sampling must never wait
// behind a streaming task or invert its blocking lock order.
inline constexpr std::uintptr_t resource_lock=0x7726ca0,root_lock=0x774d060;
inline constexpr std::uintptr_t roots=0x7726d10,owner_id=0x40,owner_registry=0x48;
inline constexpr std::uint16_t compartment_count=3007;
inline constexpr std::uintptr_t resource_guard=0x41b06c0;
inline constexpr std::array<unsigned char,24> resource_guard_prefix{
    0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0xc6,0x01,0x00,
    0x48,0x8d,0x0d,0xcd,0x65,0x57,0x03,0xe8,0xa8,0xf6,0x3d,0xfd};
inline constexpr std::uintptr_t root_guard=0x41b4bac;
inline constexpr std::array<unsigned char,27> root_guard_prefix{
    0x48,0x8d,0x0d,0xad,0x84,0x59,0x03,0x4c,0x89,0x64,0x24,0x40,
    0x4c,0x89,0x74,0x24,0x38,0x4c,0x89,0x7c,0x24,0x30,0xe8,0xb9,0xb1,0x3d,0xfd};
inline constexpr std::uintptr_t prepare_guard_call=0x41ca7ee,release_guard_call=0x41ccf31;
inline constexpr std::array<unsigned char,5> prepare_guard_call_prefix{0xe8,0xcd,0x5e,0xfe,0xff};
inline constexpr std::array<unsigned char,5> release_guard_call_prefix{0xe8,0x8a,0x37,0xfe,0xff};
constexpr bool clip_lookup_compartment(std::uint16_t value) noexcept {
    // 41b6900 allocates the ordinary sublevel range 6..1505. Frontend and
    // the separate 1507..3006 range are not admitted for physical model clips.
    return value==5 || (value>=6 && value<=1505);
}
constexpr bool clip_owner(std::uint16_t lookup,std::uint16_t owner) noexcept {
    return lookup==5 ? owner==1 || owner==5 : clip_lookup_compartment(lookup) && owner==lookup;
}
}
