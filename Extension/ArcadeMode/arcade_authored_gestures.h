#pragma once
#include "Extension/Skater/native_gestures.h"

// Compatibility vocabulary for the preserved gameplay baseline. Both callers
// use the same typed native definitions and strict installed-asset reader.
namespace dingosdk::arcade_mode {
using GestureContext=skater_actions::NativeGestureContext;
using AuthoredArc=skater_actions::NativeGestureArc;
using AuthoredGesture=skater_actions::NativeGesture;
using AuthoredLoadDiagnostics=skater_actions::NativeGestureDiagnostics;
constexpr unsigned authored_name_tokens(std::string_view name) noexcept {
    return skater_actions::native_gesture_name_tokens(name);
}
inline std::vector<AuthoredGesture> read_authored_gestures(const std::filesystem::path& game_root,
                                                         AuthoredLoadDiagnostics* diagnostics=nullptr) {
    return skater_actions::read_native_gestures(game_root,diagnostics);
}
}
