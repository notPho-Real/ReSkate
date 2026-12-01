#pragma once
#include "arcade_authored_playback.h"
#include "arcade_native_mapping.h"

namespace dingosdk::arcade_mode {
using PreparedGesture=skater_actions::PreparedNativeGesture;
inline std::vector<PreparedGesture> prepare_gestures(std::span<const AuthoredGesture> catalog) {
    return skater_actions::prepare_native_gestures(catalog);
}
inline constexpr std::uint16_t classic_a = 0x1000, classic_x = 0x4000;
}
