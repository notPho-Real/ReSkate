#pragma once
#include "Extension/Skater/no_bail.h"
#include "Engine/Game/Skater/action_delivery.h"
#include <cstdint>
#include <optional>
namespace dingosdk::arcade_mode::native_flip {
bool start(std::uintptr_t base) noexcept;
void tick(bool gameplay) noexcept;
void cancel() noexcept;
// Reads the animation state without acquiring or changing a playback lease.
std::optional<int> observed_trick(const NoBailSkater& owner) noexcept;
// Read-only delivery progress for the exact ticket returned by arm(). An
// initialized receipt is not animation completion, landing or score evidence.
skater_control::ActionDelivery::Snapshot delivery(const NoBailSkater& owner, std::uint64_t ticket) noexcept;
bool available() noexcept;
std::uint64_t arm(const NoBailSkater& owner, bool from_rail=false) noexcept;
bool request(const NoBailSkater& owner, std::int32_t id) noexcept;
}
