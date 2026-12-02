#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace dingosdk::skater_control {
// Pointer-free facts retained at an original physics interval. Group numbers
// compare identities only within one publication, never across publications,
// sessions or maps. A group cannot authorize a native request.
struct ContactFact {
    std::array<float,3> point{},normal{};
    std::uint32_t bone{},kind{},categories{},packed_material{};
    std::uint32_t world_group{},shape_group{},body_group{},owner_group{};
    bool identity_valid{},static_body{},categories_known{},owner_known{};
    // Opaque equality only: authenticated static shape/body/owner continuity
    // within this subscription. Zero is unknown; never a native action token.
    std::uint64_t surface_revision{};
};
struct ContactSample {
    bool known{};
    std::uint64_t publication{},sampled_at{};
    float seconds{};
    std::uint32_t state{},state_after{};
    std::array<ContactFact,64> contacts{};
    std::size_t count{};
};
}
