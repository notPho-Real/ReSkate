#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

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
    // Original completed board processor values, not a response-consumption
    // permission or evidence that a later native writer has executed.
    std::array<float,3> velocity_before{},velocity_after{};
    std::array<ContactFact,64> contacts{};
    std::size_t count{};
    // Copied live-grid label for this exact publication; no material pointers.
    std::array<char,64> support_material{};
    std::string_view material_label() const noexcept {
        for(std::size_t i=0;i<support_material.size();++i)
            if(!support_material[i])return {support_material.data(),i};
        return {};
    }
};
}
