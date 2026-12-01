#pragma once
#include "arcade_manual_balance_entry.h"
#include "Engine/Game/Skater/balance_episode.h"

namespace dingosdk::arcade_mode {
// The accepted controller keeps its presentation/diagnostic types. Original
// native support, transition evidence and lifetime now share one SDK owner.
class ManualEpisode : public skater_control::BalanceEpisode {
    using Base=skater_control::BalanceEpisode;
public:
    enum class Phase { inactive,acquiring,active,transitioning,airborne_suspended,combo_airborne,ended };
    ManualEpisode() noexcept : Base(500) {}
    Phase phase() const noexcept {
        switch(Base::phase()) {
        case Base::Phase::inactive:return Phase::inactive;
        case Base::Phase::acquiring:return Phase::acquiring;
        case Base::Phase::active:return Phase::active;
        case Base::Phase::transitioning:return Phase::transitioning;
        case Base::Phase::airborne_suspended:return Phase::airborne_suspended;
        case Base::Phase::airborne_detached:return Phase::combo_airborne;
        case Base::Phase::ended:return Phase::ended;
        }
        return Phase::inactive;
    }
    struct PivotEvidence {
        PivotStatus status{PivotStatus::inactive};
        PivotRejection rejection{PivotRejection::none};
        std::uint64_t transition{},episode{},started_at{},completed_at{},completed_step{};
        SkatePose origin{SkatePose::unknown},successor{SkatePose::unknown};
        float board_radians{},body_radians{};
    };
    void reset() noexcept {Base::reset();command_={};}
    SkatePose pose() const noexcept {return pose_of(Base::pose());}
    PivotEvidence pivot_evidence() const noexcept {
        const auto& value=Base::pivot_evidence();
        return {value.status,value.rejection,value.transition,value.episode,value.started_at,
            value.completed_at,value.completed_step,pose_of(value.origin),pose_of(value.successor),
            value.board_radians,value.body_radians};
    }
    ManualInputDiagnostic take_resume(std::uint64_t now) noexcept {
        return Base::take_resume(now).owns?command_:ManualInputDiagnostic{};
    }
    void delivery(const NativeInputFrame& frame,const ManualInputDiagnostic& command,bool eligible) noexcept {
        const auto& link=command.revert;
        if(Base::delivery(frame,{command.owns,command.safe,command.request,command.request_at,
            {link.owner,link.step,link.contact,link.ack_at}},eligible))command_=command;
    }
    void admit(const NativeInputFrame& frame,const ManualObservationResult& admission) noexcept {
        using Native=skater_control::BalanceAdmission::Support;
        Base::admit(frame,{admission.pose==SkatePose::manual?Native::rear_truck:
            admission.pose==SkatePose::nose_manual?Native::front_truck:Native::unknown,
            admission.confirmed,admission.admitted});
    }
private:
    static SkatePose pose_of(Support support) noexcept {
        switch(support) {
        case Support::rear_truck:return SkatePose::manual;
        case Support::front_truck:return SkatePose::nose_manual;
        case Support::riding:return SkatePose::riding;
        case Support::air:return SkatePose::air;
        default:return SkatePose::unknown;
        }
    }
    ManualInputDiagnostic command_{};
};
}
