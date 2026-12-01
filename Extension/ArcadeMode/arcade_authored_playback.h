#pragma once
#include "arcade_authored_gestures.h"
#include "Extension/Skater/native_gesture_playback.h"

namespace dingosdk::arcade_mode {
using AuthoredStickStep=skater_actions::StickStep;
using AuthoredTickClock=skater_actions::StickTickClock;
using AuthoredPlaybackSchedule=skater_actions::StickSchedule;
using AuthoredPlayback=skater_actions::StickPlayback;
using NeutralStickDelivery=skater_actions::NeutralStickDelivery;
using skater_actions::compile_airborne_flick;
using skater_actions::compile_held_flick;
inline std::vector<AuthoredStickStep> compile_authored_flick(const AuthoredGesture& gesture,
        unsigned flick_ms=24,bool maximum_magnitude=false) {
    return skater_actions::compile_native_flick(gesture,flick_ms,maximum_magnitude);
}
}
