#pragma once
#include "arcade_manual_acquisition.h"
#include "Engine/Game/Skater/balance_admission.h"

namespace dingosdk::arcade_mode {
// Preserve the accepted controller's policy and names around the shared
// physical admission capability. No threshold or ownership check changes.
class GroundManualBalance {
public:
    void reset() noexcept { admission_.reset(); }
    void observe(std::uint64_t now,const NativeInputFrame& frame,
                 const ManualInputDiagnostic& command,bool eligible) noexcept {
        const auto& link=command.revert;
        admission_.observe(now,frame,{command.owns,command.safe,command.from_air,command.held_air,
            command.air_episode_owned,command.request,command.request_at,command.recognized_at,
            {link.owner,link.step,link.contact,link.ack_at}},eligible);
    }
    ManualObservationResult sample(std::uint64_t now,const NativeInputFrame& frame,
            bool valid,bool may_begin,bool continuous=false) noexcept {
        const auto result=admission_.sample(now,frame,valid,may_begin,continuous);
        using Support=skater_control::BalanceAdmission::Support;
        return {result.support==Support::rear_truck?SkatePose::manual:
            result.support==Support::front_truck?SkatePose::nose_manual:SkatePose::unknown,
            result.confirmed,result.admitted};
    }
private:
    skater_control::BalanceAdmission admission_{ManualActuation::acquisition_ms,ManualActuation::air_request_ms};
};
inline ManualObservationResult manual_balance_observation(const ManualObservationResult& ground,
                                                         const ManualObservationResult& history) noexcept {
    return ground.confirmed ? ground : history;
}
}
