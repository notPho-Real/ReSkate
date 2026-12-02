#pragma once
#if defined(DINGOSDK_DEV_TOOLS)
#include "Extension/Skater/no_bail.h"
namespace dingosdk::arcade_mode::stance_pose_probe {
// Existing original physics listener only; no animation-worker rigid-body reads.
void observe_physics(const NoBailSkater& owner,float seconds,bool wipeout) noexcept;
// One fixed existing-clip round trip to the original native graph, Arcade OFF.
// Strength is 25,50 or100 percent; zero cancels. No persistent stance is written.
bool begin(unsigned strength,bool mirrored,bool preserve_trajectory=false,bool exclude_trajectory=false,
           bool authored_channels_only=false,bool convert_parent=false) noexcept;
void cancel() noexcept;
void tick() noexcept;
}
#endif
