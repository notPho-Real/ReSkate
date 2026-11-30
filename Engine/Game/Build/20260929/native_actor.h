#pragma once
#include <cstdint>
#include <array>

namespace dingosdk::game::build::v20260929::native_actor {
// ActorControllerInitParams constructor 0x127d510 installs these two tables.
// Query 0x257cd87d through the interface at +0x20 returns the complete object.
// ActorController initialization 0x127b090 consumes the fields below. The
// observer accepts only this concrete type; it never calls an unknown query.
inline constexpr std::uintptr_t parameters_type=0x61ba798;
inline constexpr std::uintptr_t parameters_interface_type=0x61ba800;
inline constexpr std::uintptr_t parameters_interface=0x20;
inline constexpr std::uintptr_t orientation=0x30,position=0x40;
inline constexpr std::uintptr_t scale=0x4c,start_tick=0x50,facing=0x54;
inline constexpr std::uintptr_t mirrored=0x58,orientation_valid=0x59;
// Initialization combines asset flag bit9 with the typed parameter's Mirrored
// value into this actor-local byte. This is not persistent animation stance.
inline constexpr std::uintptr_t actor_mirrored=0x91,asset_content_flags=0x78;
// Asset constructor 127d330 installs the factory interface at +28. Its +18
// slot is 1272550. The factory can select a native clip controller without
// calling ActorController initialization or evaluation. Observe both paths.
inline constexpr std::uintptr_t factory=0x1272550,factory_interface=0x28;
inline constexpr std::uintptr_t factory_interface_type=0x61ba8d8;
inline constexpr std::uintptr_t construction_parameters=0x18,construction_view=0x20;
inline constexpr std::uintptr_t asset_loop_point=0x70;
inline constexpr std::array<unsigned char,16> factory_prefix{
    0x4c,0x8b,0xdc,0x53,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x78,0x8b,0x79,0x50};
// SignalDrivenBlendSpaceControllerAsset ctor12ac440 and runtime ctor12b26f0.
// The latter owns a master clock/tag controller and a separate pose subject.
inline constexpr std::uintptr_t blendspace_asset_type=0x61c0f08,blendspace_type=0x61c1c48;
inline constexpr std::uintptr_t blendspace_asset=0x60,blendspace_master=0x68,blendspace_subject=0x70;
inline constexpr std::uintptr_t blendspace_evaluate=0x12b87d0;
inline constexpr std::array<unsigned char,17> blendspace_evaluate_prefix{
    0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x58,0x48,0x8b,0x41,0x60};
// These controller constructors all retain their source asset at +60.
inline constexpr std::array<std::uintptr_t,4> actor_runtime_types{
    0x61b9ea0,0x61b9fd0,0x619b490,0x61b92e0};
inline constexpr std::uintptr_t sequence_asset_type=0x61bab98;
}
