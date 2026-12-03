#pragma once
#include <array>
#include <cstdint>

namespace dingosdk::skater_control {
struct Owner;
struct Frame;
struct Correlation;
namespace contact_motion { struct ExecutionProof; }
// Internal snapshots only. These values are neither script handles nor commands.
struct Sample {
    bool valid{};
    std::uint32_t state{}, crouch_mode{};
    std::array<std::uint32_t, 8> words{};
    bool operator==(const Sample&) const = default;
};
struct Selection {
    bool valid{};
    std::int32_t id{-1};
    std::uintptr_t object{}; // Native lifetime identity; never serialized.
    bool operator==(const Selection&) const = default;
};
}
