#pragma once
#include "arcade_authored_playback.h"
#include "arcade_native_grab_lease.h"
#include "Extension/Skater/native_fingerflip.h"

namespace dingosdk::arcade_mode::native_grab {
using skater_actions::grabs::finger_setting_ready;
using skater_actions::grabs::FingerflipRow;
using skater_actions::grabs::fingerflips;
using skater_actions::grabs::finger_gesture;
using skater_actions::grabs::fingerflip_row;
using skater_actions::grabs::FingerflipObservation;
using skater_actions::grabs::GrabFamilyEntryObservation;
using skater_actions::grabs::sample_fingerflip_state;
using skater_actions::grabs::FingerflipInput;
constexpr ArcadeTrick grab_family_trick(int family) noexcept {
    switch(family) {
    case 1:return ArcadeTrick::indy;case 2:return ArcadeTrick::basic_bs_grab;
    case 3:return ArcadeTrick::tailgrab;case 4:return ArcadeTrick::seatbelt;
    case 5:return ArcadeTrick::crail;case 6:return ArcadeTrick::nosegrab;
    case 7:return ArcadeTrick::stale;case 8:return ArcadeTrick::weddle;
    case 9:return ArcadeTrick::double_grab;default:return ArcadeTrick::none;
    }
}
}
