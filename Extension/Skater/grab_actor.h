#pragma once
#include "Engine/Game/Skater/grab_lease.h"

namespace dingosdk::skater_actions::grabs {
struct GrabActor {
    std::uintptr_t object{};
    float before{},after{},delta{};
    std::uint64_t advanced_at{};
    bool initialized{},missing_initialization_reported{},reported{};
    std::uint64_t initialized_serial{};

    bool report(Lease& lease,std::uint64_t serial,std::uint64_t input_sequence,
                std::int32_t detail,std::int32_t one_footer,bool exact_actor,bool grabbing) noexcept {
        // An advancing loop may still own the physical release. It cannot
        // consume a later press's report before that press initializes.
        if (!lease.acknowledge(detail,delta,before,after,initialized,exact_actor,grabbing,one_footer))
            return false;
        if (reported || (input_sequence && (!serial || initialized_serial!=serial))) return false;
        reported=true;
        return true;
    }
};
}
