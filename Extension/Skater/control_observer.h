#pragma once
#include "Engine/Game/Skater/native_control_state.h"
#include "no_bail.h"
#if defined(DINGOSDK_DEV_TOOLS)
#include <string_view>
#endif

// Original local physics observations for deterministic input/action services.
// This internal C++ interface supplies no command and exposes no plugin memory.
namespace dingosdk::control_observer {
struct Observation {
    NoBailSkater owner{};
    skater_control::Sample sample{};
    skater_control::Selection flip{};
    skater_control::Frame frame{};
    std::uint64_t at{};
    float seconds{};
    bool wipeout{};
};
struct Current {
    NoBailSkater owner{};
    skater_control::Sample value{};
    std::uint64_t at{};
};
// Guarded live read with its own clock, never an original physics frame.
Current current() noexcept;
using Listener = void (*)(const Observation&) noexcept;
// Process-lifetime native consumers only. No Luau executes in this callback.
bool start(std::uintptr_t image_base) noexcept;
bool add_listener(Listener listener) noexcept;
void before_level_transition(unsigned next) noexcept;
// Independent guarded reads, not an atomic physics snapshot or a new frame.
skater_control::Sample sample(NoBailSkater& validated_owner) noexcept;
// Detailed reads preserve the existing one-argument native consumer contract.
skater_control::Sample sample(NoBailSkater& validated_owner,const char** refusal) noexcept;
struct ControlFrames {
    skater_control::Frame binding, action;
    const char* refusal{}; // First failed transport check, never execution authority.
#if defined(DINGOSDK_DEV_TOOLS)
    // The same locked correlation attempt, copied only for bounded diagnostics.
    skater_control::Sample live{};
    skater_control::Correlation correlation{};
    std::uint64_t checked_at{};
#endif
};
#if defined(DINGOSDK_DEV_TOOLS)
void report_shoulder_edge(std::string_view message) noexcept;
#endif
// Transport checks run at the synchronized read time. Gameplay correlation
// keeps the caller's original physical timestamp; a newer frame grants no action.
ControlFrames control_frames(std::uint64_t physical_at, const NoBailSkater& owner,
    skater_control::Sample current) noexcept;
// Transport continuity only; never action/context admission across a phase gap.
skater_control::Frame binding_owner(std::uint64_t now,const NoBailSkater& owner,
    skater_control::Sample current) noexcept;
skater_control::Frame correlate(std::uint64_t now, const NoBailSkater& owner,
    skater_control::Sample current, skater_control::Correlation* diagnostic = nullptr) noexcept;
}
