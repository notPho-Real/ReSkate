#pragma once
#include "Engine/Game/Skater/native_animation_root_frame.h"

namespace dingosdk::arcade_mode {
// Test boundary only: independent root-reader tests authenticate the native
// mapping and matrices. These values exercise the consuming transaction.
inline NativeAnimationRootFrame fixture_animation_root_frame(bool positive) {
    NativeAnimationRootFrame value;
    const float sign=positive?1.f:-1.f;
    value.local_x={0,0,-sign};value.local_y={0,1,0};value.local_z={sign,0,0};
    return value;
}
}
