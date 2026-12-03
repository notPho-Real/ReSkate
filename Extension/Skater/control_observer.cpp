#include "control_observer.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Game/Build/addresses.h"
#include "Engine/Game/Build/20260929/control_observation.h"
#include "Engine/Game/Skater/flip_selection.h"
#include <Windows.h>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>

namespace dingosdk::control_observer {
namespace {
namespace layout = addr::control_observation;
std::mutex state_mutex, start_mutex;
skater_control::State state;
std::array<Listener, 8> listeners{};
std::size_t listener_count{};
std::atomic<bool> ready{};
std::uintptr_t authenticated_base{};
bool steps_allowed{true};
std::uint64_t scene_generation{};

skater_control::Owner identity(const NoBailSkater& owner) noexcept {
    return {owner.base, owner.entity, owner.core, owner.context, owner.rig};
}
bool read_sample(const NoBailSkater& owner, skater_control::Sample& value) noexcept {
    return memory::peek(owner.context + layout::request_words, value.words) &&
        memory::peek(owner.context + layout::selected_state, value.state) &&
        memory::peek(owner.rig + layout::crouch_mode, value.crouch_mode);
}
void on_step(const NoBailSkater& owner, float seconds, bool wipeout) noexcept {
    // Keep the native callback's clock, not the later client delivery clock.
    Observation observation{owner, {}, {}, {}, GetTickCount64(), seconds, wipeout};
    std::uint64_t scene{};
    {
        std::lock_guard lock(state_mutex);
        if (!steps_allowed) return;
        scene = scene_generation;
    }
    const bool read = read_sample(owner, observation.sample);
    NativeOrientation orientation{};
    if (read) {
        observation.flip = skater_control::read_flip_selection(
            [](auto address, auto& value) { return memory::peek(address, value); }, owner.core);
        orientation = read_native_orientation(
            [](auto address, auto& value) { return memory::peek(address, value); }, owner.core, owner.context);
    }
    NoBailSkater after{};
    observation.sample.valid = read && no_bail_skater(after) && owner == after;
    std::array<Listener, 8> dispatch{};
    std::size_t count{};
    {
        std::lock_guard lock(state_mutex);
        if (!steps_allowed || scene != scene_generation) {
            observation.sample.valid = false;
            state.invalidate();
        } else if (observation.sample.valid && std::isfinite(seconds) && seconds >= .001f && seconds <= .1f) {
            observation.frame = state.observe(observation.at, identity(owner), observation.sample,
                observation.flip, wipeout, seconds, orientation);
        } else {
            state.invalidate();
        }
        dispatch = listeners;
        count = listener_count;
    }
    // Never hold the shared observer mutex while entering a consumer's lock.
    for (std::size_t i = 0; i < count; ++i) dispatch[i](observation);
}
}

bool start(std::uintptr_t image_base) noexcept {
    std::lock_guard lock(start_mutex);
    if (ready.load(std::memory_order_acquire)) return image_base == authenticated_base;
    if (!image_base) return false;
    for (const auto& contract : {layout::crouch_predicate, layout::crouch_producer}) {
        decltype(contract.bytes) actual{};
        if (!memory::read(image_base + contract.rva, actual) || actual != contract.bytes) return false;
    }
    if (!add_no_bail_step_listener(on_step)) return false;
    authenticated_base = image_base;
    ready.store(true, std::memory_order_release);
    return true;
}
bool add_listener(Listener listener) noexcept {
    if (!listener) return false;
    std::lock_guard lock(state_mutex);
    for (std::size_t i = 0; i < listener_count; ++i)
        if (listeners[i] == listener) return true;
    if (listener_count == listeners.size()) return false;
    listeners[listener_count++] = listener;
    return true;
}
void before_level_transition(unsigned next) noexcept {
    std::lock_guard lock(state_mutex);
    if (next == 3 || next == 14 || next == 22 || next == 24 || next == 25) {
        steps_allowed = false;
        ++scene_generation;
        state.invalidate();
    } else if (next == 13 || next == 21) {
        steps_allowed = true;
    }
}
skater_control::Sample sample(NoBailSkater& validated_owner) noexcept {
    NoBailSkater owner{}, after{};
    skater_control::Sample result{};
    if (!ready.load(std::memory_order_acquire) || !no_bail_skater(owner) ||
        !read_sample(owner, result) || !no_bail_skater(after) || owner != after) return {};
    result.valid = true;
    validated_owner = after;
    return result;
}
Current current() noexcept {
    Current result;
    result.value=sample(result.owner);
    if(result.value.valid)result.at=GetTickCount64();
    return result;
}
ControlFrames control_frames(std::uint64_t physical_at, const NoBailSkater& owner,
        skater_control::Sample current) noexcept {
    std::lock_guard lock(state_mutex);
    // A physics callback may publish between the controller's timestamp and
    // this locked read. That newer frame cannot describe the earlier input,
    // but it does not replace a still-current transport owner. Check transport
    // freshness here, and retain the original clock for action correlation.
    const auto checked_at=GetTickCount64();
    if(physical_at>checked_at || checked_at-physical_at>150)return {};
    return {state.binding_owner_proof(checked_at,identity(owner),current),
        state.correlate(physical_at,identity(owner),current)};
}
skater_control::Frame binding_owner(std::uint64_t now,const NoBailSkater& owner,
        skater_control::Sample current) noexcept {
    std::lock_guard lock(state_mutex);
    return state.binding_owner_proof(now,identity(owner),current);
}
skater_control::Frame correlate(std::uint64_t now, const NoBailSkater& owner,
        skater_control::Sample current, skater_control::Correlation* diagnostic) noexcept {
    std::lock_guard lock(state_mutex);
    return state.correlate(now, identity(owner), current, diagnostic);
}
}
