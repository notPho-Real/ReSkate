#pragma once
#include "arcade_stance_transaction.h"
#include "arcade_native_input_state.h"

namespace dingosdk::arcade_mode {
// Link the input request to the already existing cleanup observer during one
// original physics callback. The clocks remain distinct. This receipt cannot
// enter input admission or turn OFF into a new input owner generation.
class StanceRestorationBinding {
    NoBailSkater skater_{};
    StanceTransactionOwner owner_{};
    std::uint64_t input_step_{},cleanup_step_{},cleanup_generation_{},sampled_at_{};
public:
    bool bind(const StanceTransactionOwner& owner,const NoBailSkater& skater,
              const InputNativeContext& input,const MotionCleanupProof& cleanup) noexcept {
        const auto& frame=cleanup.observed;
        const NativeInputOwner expected{skater.base,skater.entity,skater.core,skater.context,skater.rig};
        if(valid() || !owner.valid() || owner.entity!=skater.entity || owner.core!=skater.core ||
           !expected.valid() || owner.generation!=input.generations.owner ||
           !input.required || !input.fresh(input.sampled_at) || !cleanup.inspected || !frame.valid ||
           frame.owner!=expected || !frame.owner_generation || !frame.physics_step ||
           frame.sampled_at!=input.sampled_at || frame.state!=input.flip.state || frame.mode!=input.flip.mode ||
           frame.stance_and_push!=input.flip.stance || frame.flip_known!=input.flip.valid ||
           frame.selection_object!=input.flip.object || frame.airborne!=input.airborne ||
           frame.rail_family!=input.rail_family)return false;
        skater_=skater;owner_=owner;input_step_=input.physics_step;cleanup_step_=frame.physics_step;
        cleanup_generation_=frame.owner_generation;sampled_at_=frame.sampled_at;return true;
    }
    bool valid() const noexcept {return owner_.valid() && input_step_ && cleanup_step_ && cleanup_generation_;}
    const StanceTransactionOwner& owner() const noexcept {return owner_;}
    std::uint64_t generation() const noexcept {return cleanup_generation_;}
    std::uint64_t step() const noexcept {return cleanup_step_;}
    // Only original cleanup physics advances this receipt. Repeated consumer
    // polls cannot renew it; an observed generation boundary cannot be rebound.
    bool observe(const NoBailSkater& skater,const MotionCleanupProof& cleanup,std::uint64_t now) noexcept {
        const auto& frame=cleanup.observed;
        const NativeInputOwner expected{skater_.base,skater_.entity,skater_.core,skater_.context,skater_.rig};
        if(!cleanup.inspected)return false;
        if(!valid() || skater!=skater_ || !frame.valid || frame.owner!=expected ||
           frame.owner_generation!=cleanup_generation_ || frame.physics_step<cleanup_step_ ||
           frame.sampled_at<sampled_at_ || frame.sampled_at>now || now-frame.sampled_at>100 ||
           (frame.physics_step==cleanup_step_ && frame.sampled_at!=sampled_at_) ||
           (frame.physics_step>cleanup_step_ && frame.sampled_at<=sampled_at_)) {owner_={};return false;}
        cleanup_step_=frame.physics_step;sampled_at_=frame.sampled_at;return true;
    }
};
}
