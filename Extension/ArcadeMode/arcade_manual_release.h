#pragma once
#include "arcade_combo_session.h"
#include "arcade_native_input_state.h"
#include "Engine/Game/Skater/balance_release.h"

namespace dingosdk::arcade_mode {
// Preserve the accepted pose vocabulary at the shared native release owner.
class ManualRelease : public skater_control::BalanceRelease {
public:
    Output step(std::uint64_t now,std::uint64_t owner_epoch,bool valid,
                SkatePose physical,bool putdown,std::uint64_t physics_step=0) noexcept {
        using Support=skater_control::BalanceInput::Support;
        const auto support=physical==SkatePose::riding?Support::riding:
            physical==SkatePose::air?Support::air:physical==SkatePose::bail?Support::bail:
            physical==SkatePose::grind?Support::rail:Support::unknown;
        return skater_control::BalanceRelease::step(now,owner_epoch,valid,support,putdown,physics_step);
    }
};
}
