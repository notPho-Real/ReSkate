#pragma once
#include "native_control_state.h"

// Internal authority checks shared by native surface/motion transactions.
// They observe existing native selections; none selects a game state, grants
// geometry ownership or accepts a plugin-supplied proof.
namespace dingosdk::skater_control::contact_motion {
inline constexpr std::uint64_t observation_lease_ms=150;
// Keep request provenance and current execution inputs separate. The native
// input importer can publish wheel contact/mode before the chooser changes
// selected AIR201. This is not a new physics observation or a landing receipt.
struct ExecutionProof {
    Frame native{};
    Sample live{};
    bool imported_contact{};
};
inline bool imported_contact_phase(const Correlation& correlation,
        const Sample& live) noexcept {
    const auto& original=correlation.observed;
    const auto contacts=live.words[1]&0xc000u;
    // 1009c40 imports mode; 47d7ac0 imports the two wheel pairs, swapping
    // them by stance. 929 HIL measured exactly mode2->1 and contact0->8000
    // while selected state remained201. Both axle identities use this source
    // path; both-axle contact and every additional mismatch remain rejected.
    return correlation.mismatches==(Correlation::mode_changed|Correlation::contacts_changed) &&
        original.valid && original.airborne && original.owner.valid() && original.state==201 &&
        original.mode==2 && original.contacts==0 && live.valid && live.state==201 &&
        live.crouch_mode==1 && (contacts==0x4000u || contacts==0x8000u);
}
inline bool execution_current(const ExecutionProof& proof,const Owner& owner,
        const Sample& live,std::uint64_t now) noexcept {
    return proof.native.valid && proof.native.airborne && owner.valid() && proof.native.owner==owner &&
        now>=proof.native.sampled_at && now-proof.native.sampled_at<=observation_lease_ms &&
        proof.live.valid && proof.live.state==proof.native.state && live.valid &&
        live.state==proof.live.state && live.crouch_mode==proof.live.crouch_mode &&
        (live.words[0]&0x60u)==(proof.live.words[0]&0x60u) &&
        (live.words[1]&0xc000u)==(proof.live.words[1]&0xc000u);
}
// The existing native chooser receives the current state before its caller
// commits the returned state. This proof admits only the already-observed AIR
// owner at that seam; it never supplies or overrides the next native state.
inline bool selection_current(const Frame& frame,
        const Owner& owner,std::uintptr_t selector,std::uintptr_t core_selector,
        std::uintptr_t selector_context,std::uint32_t current,std::uint32_t selected,
        std::uint64_t now) noexcept {
    return frame.valid && frame.airborne && frame.owner.valid() && frame.owner==owner &&
        selector && selector==core_selector && selector_context==owner.context &&
        (current==200 || current==201) && selected==current && frame.state==current &&
        now>=frame.sampled_at && now-frame.sampled_at<=observation_lease_ms;
}
// Prepared only inside an admitted AIR chooser invocation. This records the
// original result; it never supplies a selected state. Taking it removes its
// authority before a native callback can reenter the writer.
struct SelectionTicket {
    std::uint64_t invocation{}, input{};
    std::uintptr_t selector{};
    std::uint32_t before{}, chosen{};
    bool selected{};
    bool finish(std::uint64_t call,std::uintptr_t current_selector,std::uint32_t current,
            std::uint32_t result) noexcept {
        if(!invocation || call!=invocation || selector!=current_selector || before!=current ||
           (result!=before && !(before==201 && result==100))) { *this={};return false; }
        chosen=result;selected=true;return true;
    }
    SelectionTicket take() noexcept { auto result=*this;*this={};return result; }
};
inline bool same_observation(const Frame& a,const Frame& b) noexcept {
    return a.valid && b.valid && a.owner==b.owner && a.owner_generation==b.owner_generation &&
        a.contact_generation==b.contact_generation && a.action_generation==b.action_generation &&
        a.physics_step==b.physics_step && a.sampled_at==b.sampled_at && a.state==b.state &&
        a.airborne && b.airborne && a.airborne_episode==b.airborne_episode && a.air_departure==b.air_departure;
}
// A retained collision only scopes arbitration with an in-progress input
// dispatch. Read pending AFTER that serialized dispatch completes; neither a
// retained collision nor the synchronized frame can manufacture an A request.
template<class Probe,class Synchronize,class Pending>
Probe pending_after_arbitration(const Probe& retained,ExecutionProof& execution,
        Synchronize&& synchronize,Pending&& pending) {
    if(!retained.contact || !retained.raw || !retained.native.valid)return {};
    execution=synchronize();
    if(!same_observation(retained.native,execution.native))return {};
    const auto request=pending();
    if(!request.input || request.contact!=retained.contact || request.raw!=retained.raw ||
       !same_observation(execution.native,request.native))return {};
    return request;
}
inline bool reconstruction_current(const SelectionTicket& ticket,
        const ExecutionProof& proof,const Owner& owner,std::uintptr_t selector,
        std::uint32_t previous,const Sample& live,std::uint64_t now) noexcept {
    if(!ticket.invocation || !ticket.input || !ticket.selected || !selector || ticket.selector!=selector ||
       (ticket.before!=200 && ticket.before!=201) || !proof.live.valid || proof.live.state!=ticket.before ||
       ticket.before!=proof.native.state || live.state!=ticket.chosen || !proof.native.valid ||
       !proof.native.airborne || !owner.valid() || owner!=proof.native.owner || !live.valid ||
       now<proof.native.sampled_at || now-proof.native.sampled_at>observation_lease_ms ||
       live.crouch_mode!=proof.live.crouch_mode || (live.words[0]&0x60u)!=(proof.live.words[0]&0x60u) ||
       (live.words[1]&0xc000u)!=(proof.live.words[1]&0xc000u))return false;
    if(ticket.chosen==ticket.before)return execution_current(proof,owner,live,now);
    // 47d3fa0 stores the old selected state in +1410 before native100 entry
    // 482c200 reconstructs velocities. Corroborate this exact chooser result;
    // the previous-state field never authorizes a ground request by itself.
    return proof.imported_contact && ticket.before==201 && ticket.chosen==100 && previous==201;
}
// Original collision resolution may already produce outward normal velocity.
// Only the recorded AIR201 -> native100 reconstruction can corroborate that
// response; a generic outward frame remains ineligible for a new kick.
struct ReconstructionProof {
    SelectionTicket ticket{};
    ExecutionProof execution{};
    Sample live{};
    std::uintptr_t selector{};
    std::uint32_t previous{};
    std::uint64_t contact{};
    bool matches(const Frame& frame,std::uint64_t input,std::uint64_t identity,
            std::uint64_t now) const noexcept {
        return input && ticket.input==input && contact==identity && contact &&
            ticket.before==201 && ticket.chosen==100 && execution.imported_contact &&
            same_observation(execution.native,frame) &&
            reconstruction_current(ticket,execution,frame.owner,selector,previous,live,now);
    }
};
}
