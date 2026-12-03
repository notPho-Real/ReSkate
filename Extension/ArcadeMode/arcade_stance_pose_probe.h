#pragma once
#if defined(DINGOSDK_DEV_TOOLS)
#include "Extension/Skater/no_bail.h"
namespace dingosdk::native_animation_jobs {struct Client;}
namespace dingosdk::arcade_mode::stance_pose_probe {
native_animation_jobs::Client animation_client() noexcept;
// Existing original physics listener only; no animation-worker rigid-body reads.
void observe_physics(const NoBailSkater& owner,float seconds,bool wipeout) noexcept;
// One fixed existing-clip round trip to the original native graph, Arcade OFF.
// Strength is25,50 or100 percent; zero cancels. The optional endpoint experiment
// uses the captured Regular source and verified local native setters after an
// observed physical exchange. Its receipt is not full Switch acceptance.
bool begin(unsigned strength,bool mirrored,bool preserve_trajectory=false,bool exclude_trajectory=false,
           bool authored_channels_only=false,bool convert_parent=false,bool commit_endpoint=false,
           bool retain_live_pose=false,bool round_trip=false,bool push_window=false) noexcept;
void cancel() noexcept;
void tick() noexcept;
}
#endif
