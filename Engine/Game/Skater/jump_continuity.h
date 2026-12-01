#pragma once
#include <cstdint>

namespace dingosdk::skater_control {
// Projection of authenticated native observations. The caller separately proves
// freshness, monotonically published frames and the same local owner.
// This qualifies queued intent, never physical execution or landing.
struct JumpObservation {
    bool known{},airborne{};
    std::uint64_t owner{},contact{},action{},episode{},departure{};
    std::uint32_t state{},mode{},stance{};
    std::int32_t id{-1};
    std::uintptr_t selection{};
    std::uint64_t mode_generation{};
};
inline bool released_jump_continues(const JumpObservation& before,const JumpObservation& current) noexcept {
    const auto phase=[](unsigned state){return state==100?0:state==103?1:state==200?2:state==201?3:-1;};
    const auto jump=[](int id){return id==1 || id==16;};
    const bool awaiting=!before.airborne && before.id==-1 &&
        (jump(current.id) || (!current.airborne && current.id==-1));
    const bool observed=jump(before.id) && (current.id==before.id || (current.airborne && current.id==-1));
    const bool retired=before.airborne && current.airborne && before.id==-1 && current.id==-1;
    if(!before.known || !current.known || current.owner!=before.owner ||
       !before.selection || current.selection!=before.selection || current.stance!=before.stance ||
       (!awaiting && !observed && !retired) || phase(before.state)<0 ||
       phase(current.state)<phase(before.state) || current.mode>2 || before.mode>2 ||
       !current.mode_generation || !before.mode_generation ||
       current.action<before.action || current.contact<before.contact ||
       current.mode_generation<before.mode_generation)return false;
    const unsigned action_change=current.state!=before.state || current.id!=before.id;
    const unsigned mode_change=current.mode!=before.mode;
    return current.action-before.action==action_change &&
        current.mode_generation-before.mode_generation==mode_change &&
        current.contact-before.contact<=1 && current.departure==before.departure &&
        current.episode==before.episode+(current.airborne&&!before.airborne?1u:0u);
}
template<class Frame>
JumpObservation jump_observation(const Frame& frame) noexcept {
    return {frame.flip_known,frame.airborne,frame.owner_generation,frame.contact_generation,
        frame.action_generation,frame.airborne_episode,frame.air_departure,
        frame.state,frame.mode,frame.stance_and_push,frame.flip_id,frame.selection_object,frame.mode_generation};
}
}
