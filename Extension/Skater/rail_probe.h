#pragma once
#include <cstdint>
#if defined(DINGOSDK_DEV_TOOLS)
#include <array>
namespace dingosdk { struct NoBailSkater; }
namespace dingosdk::control_program { struct RailEntrySnapshot; }
namespace dingosdk::rail_probe {
// Consumed by the next same-thread, same-owner choose. No extra probe
// ordinals, pointers, logging or unbounded allocation on the physics path.
struct Adjustment {
    std::uint64_t pair{},owner{},session{},step{},poll{};
    unsigned slot{};
    bool pending{},up{},invoked{},same_row{},same_poll{},known{},suppressed{};
    int frames{};
    float dt{},limit{};
    std::array<float,4> before{},shift{},after{};
};
inline thread_local Adjustment adjustment{};
void edge(const NoBailSkater&, bool after, std::uint32_t count, std::uint64_t pair, bool disabled) noexcept;
// Gathered geometry only. A pass through the evaluator need not mean
// any of these edges was selected. Never publish pointers or game IDs.
struct GroundOffer {
    struct Segment { std::array<float,3> from{},to{}; bool known{}; };
    std::array<Segment,5> edges{};
    unsigned mode{},sampled{};
};
void candidate(const NoBailSkater&, bool after, unsigned count, std::uint64_t pair, bool withheld,
               const control_program::RailEntrySnapshot& policy, const GroundOffer* offer=nullptr) noexcept;
void selection(const NoBailSkater&, bool after, unsigned selected, std::uint64_t pair, bool withheld) noexcept;
}
#endif
