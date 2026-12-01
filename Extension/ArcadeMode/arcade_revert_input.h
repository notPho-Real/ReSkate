#pragma once
#include "Engine/Game/Skater/revert_input.h"

namespace dingosdk::arcade_mode {
// The accepted adapter uses the same native path and original polling clock.
// Gameplay trigger qualification and balance successor ownership stay outside
// this playback primitive.
using skater_control::RevertSide;
using skater_control::RevertPhase;
using skater_control::RevertContext;
using skater_control::RevertInputStep;
using skater_control::RevertRecipe;
using skater_control::revert_recipe_duration_ms;
using skater_control::make_revert_recipe;
using skater_control::RevertPlayback;
}
