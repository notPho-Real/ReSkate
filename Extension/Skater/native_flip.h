#pragma once
#include "no_bail.h"
#include "Engine/Game/Skater/action_delivery.h"
#include <cstdint>
#include <optional>

// Internal native actor service. Input recognition, bindings and plugin access
// belong to the caller; this is not an arbitrary native invocation API.
namespace dingosdk::skater_actions::flip {
struct Interlock {
    void (*before_transition)(std::uintptr_t, float) noexcept{};
    bool (*blocks_flip)(const NoBailSkater&) noexcept{};
    bool operator==(const Interlock&) const = default;
};
// The existing native grab observer remains part of the single candidate hook.
// Interlocks are process-lifetime native functions, never plugin callbacks.
bool start(std::uintptr_t image_base, Interlock required) noexcept;
// Exclusive native execution session. A caller keeps this opaque identity until
// OFF/unload; conflicting callers cannot acquire, tick or release its service.
// This is internal C++ admission, not permission to claim a physical input.
std::uint64_t acquire_session() noexcept;
void release_session(std::uint64_t session) noexcept;
void tick(std::uint64_t session, bool permitted) noexcept;
bool available(std::uint64_t session) noexcept;
// Shared input execution must also respect the native grab interlock and any
// pending actor lease. This observes ownership; it never initializes an actor.
bool permits_gesture(std::uint64_t session,const NoBailSkater& owner) noexcept;
// Air steering can coexist with this session's pending flip or authenticated
// grab. owned_grab must come from grabs::continues, never a requested label.
// It does not authorize another launch or actor and retains native owner checks.
bool permits_air_steering(std::uint64_t session,const NoBailSkater& owner,
    std::uint64_t owned_ticket,bool owned_grab) noexcept;
// A delayed caller can retire only the exact lease it acquired.
void cancel(std::uint64_t ticket) noexcept;
std::uint64_t arm(std::uint64_t session, const NoBailSkater& owner, bool from_rail=false) noexcept;
// Keep a rising rail launch's native node open until the given time, so a flip
// pressed within its input window still has a launch to change. This selects
// nothing, holds no ticket and never blocks another action. It ends once the
// board climbs slower than slowest, in m/s, which may be below zero to go on a
// little past the top.
inline constexpr float still_rising=.25f;
void retain_launch(std::uint64_t session, const NoBailSkater& owner, std::uint64_t until, float slowest=still_rising) noexcept;
void release_launch(std::uint64_t session) noexcept;
// Whether the jump's launch could still take a request. It only does while the
// board rises or its launch is held, and one made later would be refused.
bool launching(const NoBailSkater& owner) noexcept;
bool request(const NoBailSkater& owner, std::uint64_t ticket, std::int32_t selection) noexcept;
std::optional<int> observed_trick(const NoBailSkater& owner) noexcept;
skater_control::ActionDelivery::Snapshot delivery(const NoBailSkater& owner, std::uint64_t ticket) noexcept;
}
