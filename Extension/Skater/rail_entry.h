#pragma once
#include <cstdint>
#include <array>

namespace dingosdk { struct NoBailSkater; }
namespace dingosdk::control_program {
// Only a prospective attachment consumes this decision. It is not a request
// for alignment, an established grind, or permission to change collision.
enum class RailEntryDecision : std::uint8_t { stock, unknown, deny, allow };
struct RailEntrySnapshot {
    RailEntryDecision decision{RailEntryDecision::unknown};
    unsigned controller{4};
    std::uint64_t session{},owner_generation{},sequence{},at{},step{};
    unsigned state{};
};
void note_ground_edge(const NoBailSkater&,const RailEntrySnapshot&,std::uint64_t,
                      std::array<float,3>,std::array<float,3>) noexcept;
// Current transport clock in milliseconds. Never waits on the input thread.
RailEntrySnapshot rail_entry(const NoBailSkater& owner,std::uint64_t now) noexcept;
}
