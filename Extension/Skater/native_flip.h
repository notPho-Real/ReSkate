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
void tick(bool permitted) noexcept;
bool available() noexcept;
void cancel() noexcept;
// A delayed caller can retire only the exact lease it acquired.
void cancel(std::uint64_t ticket) noexcept;
std::uint64_t arm(const NoBailSkater& owner, bool from_rail=false) noexcept;
bool request(const NoBailSkater& owner, std::uint64_t ticket, std::int32_t selection) noexcept;
std::optional<int> observed_trick(const NoBailSkater& owner) noexcept;
skater_control::ActionDelivery::Snapshot delivery(const NoBailSkater& owner, std::uint64_t ticket) noexcept;
}
