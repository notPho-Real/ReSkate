#pragma once
// Existing GPL v3 authored-gesture compilation, shared with native action users.
// Input bindings and action eligibility remain outside these asset conversions.
#include "native_gestures.h"
#include "Engine/Game/Skater/stick_playback.h"
#include <cmath>
#include <vector>

namespace dingosdk::skater_actions {
// Prepare away from the input callback. Authored step offsets use game ticks,
// independent of the number of XInput reads in a frame.
inline std::vector<StickStep> compile_native_flick(const NativeGesture& gesture,
                                                           unsigned flick_ms = 24, bool maximum_magnitude = false) {
    if (gesture.arcs.empty() || gesture.arcs.size() > 32 || flick_ms > 1000) return {};
    constexpr float pi = 3.14159265358979323846f;
    std::vector<std::array<float, 2>> points;
    points.reserve(gesture.arcs.size());
    for (const auto& arc : gesture.arcs) {
        if (!std::isfinite(arc.start) || !std::isfinite(arc.end) ||
            std::abs(arc.start) > 3600 || std::abs(arc.end) > 3600 ||
            !std::isfinite(arc.minimum) || !std::isfinite(arc.maximum) ||
            arc.minimum < 0 || arc.minimum > 1 || arc.maximum < arc.minimum || arc.maximum > 2)
            return {};
        const auto angle = (arc.start + std::remainder(arc.end - arc.start, 360.0f) / 2 + 180.0f) * pi / 180;
        float magnitude = arc.maximum <= .25f ? 0 : (arc.minimum + arc.maximum) / 2;
        if (maximum_magnitude && arc.maximum > .25f) magnitude = std::min(arc.maximum, 1.0f);
        if (points.empty() && arc.maximum >= 1) magnitude = 1;
        points.push_back({std::sin(angle) * magnitude, std::cos(angle) * magnitude});
    }
    const auto axis = [](float value) {
        return static_cast<std::int16_t>(std::clamp(value, -1.0f, 1.0f) * 32767);
    };
    std::vector<StickStep> result;
    const auto append = [&](unsigned tick, const std::array<float, 2>& p) {
        result.push_back({tick, axis(p[0]), axis(p[1])});
    };
    append(0, points.front());
    const auto moves = static_cast<unsigned>(std::max<std::size_t>(points.size() - 1, 1));
    const auto total = std::max(moves, (flick_ms * 60 + 500) / 1000);
    unsigned tick = 18;
    for (std::size_t i = 1; i < points.size(); ++i) {
        const auto& a = points[i - 1]; const auto& b = points[i];
        const float turn = std::abs(std::remainder(std::atan2(b[0], b[1]) - std::atan2(a[0], a[1]), 2 * pi)) * 180 / pi;
        const auto least = i > 1 ? static_cast<unsigned>(std::ceil(turn / 90)) : 1u;
        const auto share = std::max(total / moves + (i - 1 < total % moves ? 1u : 0u), least);
        for (unsigned t = 1; t <= share; ++t) {
            const float f = static_cast<float>(t) / static_cast<float>(share);
            append(tick + t - 1, {a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f});
        }
        tick += share;
    }
    append(tick + 3, {0, 0});
    append(tick + 35, {0, 0});
    return result;
}

// SessionSticks0.6.1 (GPL-3.0-or-later), core.c build_stroke(rest_first)
// establishes neutral30ms/setup35ms/end60ms. Native controls1792218594467142000
// and1792218776707718000 land exact2/3 at the apex with35ms setup and a fast
// full-range native flick. Retain the authored24ms flick path; unnecessary
// neutral/load latency previously delayed native recognition by~80ms.
inline std::vector<StickStep> compile_airborne_flick(std::span<const StickStep> ground,
                                                          bool neutral_reset = true) {
    if (ground.empty() || ground.size() > 128) return {};
    std::vector<StickStep> result;
    unsigned tick{};
    if (neutral_reset) { result = {{0, 0, 0}}; tick = 2; }
    bool first = true;
    for (const auto& point : ground) {
        if (!point.x && !point.y) break;
        result.push_back({tick, point.x, point.y});
        tick += first ? 2 : 1;
        first = false;
    }
    if (first || tick + 5 > 180 || result.size() + 2 > 128) return {};
    result.push_back({tick + 3, 0, 0});
    result.push_back({tick + 5, 0, 0});
    return result;
}

// HeldTrick consumes the original gesture recognizer's held flag. Preserve the
// authored flick and its final point only when that point also satisfies the
// asset's hold sector. This supplies input, never a rotation or animation count.
inline std::vector<StickStep> compile_held_flick(const NativeGesture& gesture) {
    if (gesture.nollie || gesture.context != NativeGestureContext::ground ||
        (gesture.native_id != 2 && gesture.native_id != 3) ||
        !std::isfinite(gesture.hold_start) || !std::isfinite(gesture.hold_end) ||
        std::abs(gesture.hold_start) > 3600 || std::abs(gesture.hold_end) > 3600 ||
        !std::isfinite(gesture.hold_minimum) || gesture.hold_minimum <= 0 || gesture.hold_minimum > 1)
        return {};
    auto steps = compile_airborne_flick(compile_native_flick(gesture, 24, true));
    if (steps.size() < 4) return {};
    const auto& end = steps[steps.size() - 3];
    constexpr float pi = 3.14159265358979323846f;
    const auto wrap = [](float angle) { return std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f); };
    const float angle = wrap(std::atan2(static_cast<float>(end.x), static_cast<float>(end.y)) * 180 / pi - 180);
    const float extent = wrap(gesture.hold_end - gesture.hold_start);
    const float position = wrap(angle - gesture.hold_start);
    const float magnitude = std::hypot(static_cast<float>(end.x), static_cast<float>(end.y)) / 32767;
    if (extent <= 0 || extent > 180 || position > extent || magnitude < gesture.hold_minimum) return {};
    return steps;
}

struct PreparedNativeGesture {
    std::uint8_t native_id{};
    bool nollie{};
    NativeGestureContext context{};
    std::vector<StickStep> steps;
    std::vector<StickStep> air_steps;
    std::vector<StickStep> ready_air_steps;
    std::vector<StickStep> held_air_steps;
    PreparedNativeGesture(std::uint8_t id, bool from_nollie, NativeGestureContext from_context,
                    std::vector<StickStep> ground, std::vector<StickStep> air_path = {})
        : native_id(id), nollie(from_nollie), context(from_context), steps(std::move(ground)),
          air_steps(compile_airborne_flick(air_path.empty() ? steps : air_path)),
          ready_air_steps(compile_airborne_flick(air_path.empty() ? steps : air_path, false)) {}
};
inline std::vector<PreparedNativeGesture> prepare_native_gestures(std::span<const NativeGesture> catalog) {
    std::vector<PreparedNativeGesture> result;
    for (const auto& gesture : catalog) {
        const bool full_pop = gesture.context == NativeGestureContext::ground && (gesture.native_id == 1 || gesture.native_id == 16);
        auto steps = compile_native_flick(gesture, 24, full_pop);
        if (!steps.empty()) {
            result.push_back({gesture.native_id, gesture.nollie, gesture.context,
                std::move(steps), compile_native_flick(gesture, 24, true)});
            result.back().held_air_steps = compile_held_flick(gesture);
        }
    }
    return result;
}

struct NativeGestureCatalog {
    std::vector<NativeGesture> definitions;
    std::vector<PreparedNativeGesture> prepared;
    NativeGestureDiagnostics diagnostic{};
};

}
