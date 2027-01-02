#pragma once
#include <cstdint>
#include <array>
#include <string>

namespace dingosdk { struct NoBailSkater; }
namespace dingosdk::control_program {
// Prospective attachment and optional takeoff assistance only. This never
// authorizes alignment, changes an established grind or controls collision.
enum class RailEntryDecision : std::uint8_t { stock, unknown, deny, allow };
struct RailEntrySnapshot {
    RailEntryDecision decision{RailEntryDecision::unknown};
    unsigned controller{4};
    std::uint64_t session{},owner_generation{},sequence{},at{},step{};
    unsigned state{};
    // A deny alone does not mean the original button is up. A run of
    // correlated up polls on this step shares one publication identity.
    bool unassisted_launch{};
    std::uint64_t unassisted_epoch{};
    bool operator==(const RailEntrySnapshot&) const = default;
};
void note_ground_edge(const NoBailSkater&,const RailEntrySnapshot&,std::uint64_t,
                      std::array<float,3>,std::array<float,3>) noexcept;
// The sideways way the game wanted to add over its planned flight when the takeoff
// went unaided. Called from the physics thread and never waits for the program.
void note_unaided_launch(const NoBailSkater&,const RailEntrySnapshot&,std::uint64_t now,
                         std::array<float,3> shift,float seconds) noexcept;
#if defined(DINGOSDK_DEV_TOOLS)
// What became of a late Y: why it has not steered him yet, or that it has.
struct LateLaunch {
    std::string reason;
    std::uint64_t sequence{},step{};
    std::array<float,3> shift{};
    std::array<float,2> speed{};
    float left{};
    bool fresh{};
};
// Each change once.
bool take_late_launch(LateLaunch&) noexcept;
#endif
// Current transport clock in milliseconds. Never waits on the input thread.
RailEntrySnapshot rail_entry(const NoBailSkater& owner,std::uint64_t now) noexcept;
}
