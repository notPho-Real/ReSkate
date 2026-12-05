#pragma once
#include "native_control_state.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Engine/Game/Build/20260929/arcade_native_probe.h"

namespace dingosdk::skater_control {
// The retained native equipment-interaction predicate. A walking state alone
// is not sufficient: the same state also contains ragdoll and airborne bodies.
// This observes eligibility; it never writes a request or defeats a board lock.
template<class Read,class Resolve>
bool native_board_interaction_safe(const Sample& sample,const Owner& expected,
        Read read,Resolve resolve) noexcept {
    namespace addr=game::build::v20260929;
    Owner before{},after{};
    if(!sample.valid || !expected.valid() || !resolve(before) || before!=expected)return false;
    bool safe=sample.state==100 && sample.crouch_mode==1 && (sample.words[1]&0xc000u)==0xc000u;
    if(!safe && sample.state==addr::arcade_native_probe::offboard_state) {
        std::uintptr_t trick{},offboard{};
        std::uint8_t ragdoll{},airborne{};
        std::uint32_t current{};
        safe=read(before.core+addr::skater_state::trick_state_offset,trick) && trick &&
            read(trick+addr::skater_state::offboard_state_offset,offboard) && offboard &&
            read(offboard+addr::skater_state::ragdoll_offset,ragdoll) && ragdoll==0 &&
            read(offboard+addr::skater_state::in_the_air_offset,airborne) && airborne==0 &&
            read(before.context+addr::skater_state::physics_state_offset,current) && current==sample.state;
    }
    return safe && resolve(after) && after==before;
}
}
