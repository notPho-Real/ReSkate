#pragma once
#include "Engine/Game/Skater/native_animation_root_frame.h"
#include "Engine/Game/Skater/native_pose_root_rotation.h"

namespace dingosdk::arcade_mode {
// Test boundary only: independent root-reader tests authenticate the native
// mapping and matrices. These values exercise the consuming transaction.
inline NativePoseRotationPair fixture_animation_root_rotations(bool positive,std::uint32_t joint=0) {
    NativePoseRotationPair value;value.definition=0x10000;value.layout=0x20000;
    value.current.pose=0x30000;value.defaults.pose=0x40000;
    value.current.channel=value.defaults.channel=joint*3+1;
    value.current.offset=value.defaults.offset=0x5000;
    value.current.activity=0xff;value.defaults.activity=0;
    value.current.value={0,positive?.70710678f:-.70710678f,0,.70710678f};
    value.defaults.value={0,.70710678f,0,.70710678f};
    return value;
}
inline NativeAnimationRootFrame fixture_animation_root_frame(bool positive) {
    NativeAnimationRootFrame value;
    const float sign=positive?1.f:-1.f;
    value.local_x={0,0,-sign};value.local_y={0,1,0};value.local_z={sign,0,0};
    return value;
}
}
