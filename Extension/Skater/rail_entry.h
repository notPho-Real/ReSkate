#pragma once
#include <cstdint>
#include <array>
#include <optional>
#include <span>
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
// went unaided, and his own velocity there. Called from the physics thread and never waits for the program.
void note_unaided_launch(const NoBailSkater&,const RailEntrySnapshot&,std::uint64_t now,
                         std::array<float,3> shift,float seconds,std::array<float,3> velocity={}) noexcept;
// A held button in the air reaches for a rail the game itself does not aim at. The
// program names places on his way down, the physics thread asks the game for the edges
// there, and the client thread looks for a wall in between. Nobody waits for anybody.
struct RailEdge {std::array<float,3> from{},to{};};
struct RailSearch {
    static constexpr std::size_t places=4,most_edges=64;
    static constexpr float half=1.2f; // As the game's own search around him.
    std::uint64_t id{};
    std::array<std::array<float,3>,places> centers{};
};
struct RailSight {std::uint64_t id{};std::array<float,3> from{},to{};};
std::optional<RailSearch> rail_search(const NoBailSkater&) noexcept;
void note_rail_edges(const NoBailSkater&,std::uint64_t id,std::span<const RailEdge>) noexcept;
std::optional<RailSight> rail_sight() noexcept;
// clear: nothing stands between him and the rail. A line that cannot be looked at is not clear.
void note_rail_sight(std::uint64_t id,bool clear) noexcept;
#if defined(DINGOSDK_DEV_TOOLS)
// What became of a late Y: why it has not steered him yet, or that it has.
struct LateLaunch {
    std::string reason;
    std::uint64_t sequence{},step{};
    std::array<float,3> shift{};
    std::array<float,2> speed{};
    float left{},kept{}; // Seconds until the rail, and how many of them he was kept up for.
    bool fresh{};
};
// Each change once.
bool take_late_launch(LateLaunch&) noexcept;
#endif
// Current transport clock in milliseconds. Never waits on the input thread.
RailEntrySnapshot rail_entry(const NoBailSkater& owner,std::uint64_t now) noexcept;
}
