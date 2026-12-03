#pragma once
#include <array>
#include <cstdint>

namespace dingosdk::game::build::v20260929::stateflow_mirroring {
// Constructor129C0B0 installs the graph's mirroring interface at58.
// 12A58C0 invokes its slot10 with the evaluation view and target Boolean.
// 12A37F0 updates graphA3, publishes MirroredSignal when configured, and
// forwards to active node78. This is distinct from an animation Boolean tag.
inline constexpr std::uintptr_t interface_offset=0x58, setter_slot=0x10;
inline constexpr std::uintptr_t graph_interface_type=0x61be2d0, graph_setter=0x12a37f0;
inline constexpr std::array<unsigned char,16> graph_setter_prefix{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x48};
// Constructor129C470 installs this node interface. 12A3890 updates nodeAE,
// skips propagation when nodeB0 is set, otherwise forwards through the active
// controller's77C7888E interface and optional native mirroring pipeline.
inline constexpr std::uintptr_t node_type=0x61bdff8, node_interface_type=0x61be0e8;
inline constexpr std::uintptr_t node_setter=0x12a3890, node_mirrored=0xae;
// Node evaluation12A5170 scopes the mirror value from AF, whereas the native
// setter updates AE. Initialization12A3BF0 establishes both and may construct
// a mirror wrapper through1272090. The two bytes are not interchangeable.
inline constexpr std::uintptr_t node_evaluation_mirrored=0xaf;
inline constexpr std::uintptr_t node_suppressed=0xb0, node_controller=0x70, node_pipeline=0xb8;
inline constexpr std::array<unsigned char,16> node_setter_prefix{0x48,0x89,0x5c,0x24,0x18,0x55,0x48,0x83,0xec,0x20,0x48,0x8b,0xea,0x48,0x8b,0xd9};
inline constexpr std::uintptr_t asset_signal=0x40, asset_output=0x48;
}
