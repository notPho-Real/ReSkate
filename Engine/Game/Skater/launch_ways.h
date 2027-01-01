#pragma once
#include "Engine/Game/Build/20260929/launch_exits.h"
#include "Engine/Game/Build/20260929/flip_transition.h"
#include <optional>
namespace dingosdk::skater_control::launch_ways {
namespace exits=game::build::v20260929::launch_exits;
namespace layout=game::build::v20260929::flip_transition;
// A flip only starts while the jump is still in its launch. Once the game has left
// it, a flip's ID is noted but no clip begins, and asking again changes nothing.
enum class Wait {
    may_come, // Nothing is pressed yet: only the exits of a plain jump, which the top of the jump frees again.
    asked     // A flip has been asked for and starts within about 40 ms: the exit for late ticks waits as well.
};
// Held flips and underflips keep their own exits: those moves need them.
inline bool held(const exits::Guid& way,Wait wait) noexcept {
    if (way==exits::ground || way==exits::ground_other || way==exits::manual || way==exits::done) return true;
    // With no landing expected the game leaves for its air trick state instead. That is
    // every jump of a short crouch: in AC409 its launch ended within 0.2 s of the takeoff
    // 13 of 13 times, by none of the exits above, and 8 of 8 late flips were lost.
    if (way==exits::trick || way==exits::trick_other) return true;
    return wait==Wait::asked && way==exits::done_late;
}
// The transition at this place in the node the game is asking about.
template<class Read>
std::optional<exits::Guid> way_at(Read&& read,std::uintptr_t context,std::uint32_t index) noexcept {
    const auto pointer=[&](std::uintptr_t at) noexcept { std::uintptr_t p{};return read(at,p)?p:0; };
    const auto entries=pointer(pointer(context+layout::context_node)+layout::node_entries);
    std::uint32_t count{};
    if (!entries || !read(entries-layout::entries_count_before,count) || index>=(count&layout::entries_count_mask) ||
        index>=layout::invalid_candidate) return {};
    const auto transition=pointer(entries+layout::entry_stride*index+layout::entry_transition)&~layout::transition_tag;
    exits::Guid way{};
    if (transition<layout::minimum_asset || !read(transition-layout::asset_guid_before,way)) return {};
    return way;
}
}
