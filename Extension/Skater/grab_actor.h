#pragma once
#include "Engine/Game/Skater/grab_lease.h"

namespace dingosdk::skater_actions::grabs {
// The old hand can still be animating after its input lease is gone.
// Neither the release callback nor another controller poll proves that the
// native transition ran neutral. Observe the clear there, then recheck it
// on the original hand producer. No elapsed timeout grants admission.
struct GrabReentry {
    bool waiting{},cleared{};
    static bool neutral(const RetargetObservation& n) noexcept {
        return n.valid && !n.left && !n.right && !n.grabbing && !n.can_grab && n.family==0;
    }
    void transition(const RetargetObservation& n) noexcept { cleared=waiting && neutral(n); }
    enum class Admission { blocked, released_before_start, deliver };
    Admission resume(const RetargetObservation& n,const Lease& lease,std::uint64_t now) noexcept {
        if(!lease.intent(now))return Admission::blocked;
        if(!waiting)return Admission::deliver;
        if(!neutral(n))cleared=false;
        if(!cleared)return Admission::blocked;
        // Wait for BOTH neutral observations even if B was released. A
        // third press must not borrow an unfinished predecessor's hand.
        // Once a hand actually starts, the regular lease owns its late
        // actor confirmation, including a tap released before evaluation.
        if(!lease.physical_hold(now))return Admission::released_before_start;
        *this={};
        return Admission::deliver;
    }
};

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
