#pragma once
#include "arcade_gesture.h"
#include "arcade_controller_route_observation.h"
#include "Engine/Game/Input/controller_route.h"

namespace dingosdk::arcade_mode {
// Fixed gameplay normalization remains plugin policy. The routing kernel does
// not know these stick/trigger thresholds or select a control layout.
struct ControllerRouteNeutral {
    bool operator()(const ArcadeInput::Physical& pad) const noexcept {
        const auto left=InputEvents::normalize({pad.buttons,pad.lx,pad.ly,pad.lt,pad.rt},pad.at);
        const auto right=InputEvents::normalize({0,pad.rx,pad.ry,0,0},pad.at);
        return !left.buttons && !left.triggers && !right.buttons;
    }
};
using NativeControllerRoute = input::ControllerRoute<ArcadeInput::Physical,ControllerRouteNeutral>;
}
