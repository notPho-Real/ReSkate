#include "arcade_native_grab_transition.h"
#include "arcade_native_grab_lease.h"
#include "arcade_native_held_flip.h"
#include "arcade_native_manual_pose.h"
#include "arcade_native_ground_grab.h"
#include "Extension/Skater/native_grab.h"
#include <atomic>

namespace dingosdk::arcade_mode::native_grab {
namespace actor=skater_actions::grabs;
namespace {
std::atomic<std::uint64_t> legacy_session{};
actor::Request physical_request(const InputRequest& value) noexcept {
    return {{value.generations.owner,value.generations.contact,value.generations.action},
        {value.air_episode.number,value.air_episode.departure},value.physical_pressed_at,
        value.physical_released_at,value.recognized_at,value.input_sequence,value.direction,
        value.presses,static_cast<unsigned>(value.form),static_cast<unsigned>(value.air.trick)};
}
template<class Value> actor::Evaluation observed(Value value) noexcept {
    actor::Evaluation result{value.actor,value.before,value.serial};
    if constexpr(requires {value.index;})result.index=value.index;
    return result;
}
}
bool start(std::uintptr_t base) noexcept {
    const actor::Observers observers{{
        {native_held_flip::initialized,
            [](std::uintptr_t native_actor,std::uintptr_t context,float delta) noexcept {
                return observed(native_held_flip::before_evaluate(native_actor,context,delta));},
            [](actor::Evaluation value,std::uintptr_t context,float delta) noexcept {
                native_held_flip::after_evaluate({value.actor,value.before,value.serial},context,delta);}},
        {native_manual_pose::initialized,
            [](std::uintptr_t native_actor,std::uintptr_t context,float delta) noexcept {
                return observed(native_manual_pose::before_evaluate(native_actor,context,delta));},
            [](actor::Evaluation value,std::uintptr_t context,float delta) noexcept {
                native_manual_pose::after_evaluate({value.actor,value.before,value.serial,value.index},context,delta);}},
        {native_ground_grab::initialized,
            [](std::uintptr_t native_actor,std::uintptr_t context,float delta) noexcept {
                return observed(native_ground_grab::before_evaluate(native_actor,context,delta));},
            [](actor::Evaluation value,std::uintptr_t context,float delta) noexcept {
                native_ground_grab::after_evaluate({value.serial,value.actor,value.before,value.index},context,delta);}},
    }};
    return actor::start(base,observers);
}
void tick(bool gameplay) noexcept {
    if(!gameplay) {actor::release_session(legacy_session.exchange(0));return;}
    auto service=legacy_session.load();
    if(!service) {service=actor::acquire_session();legacy_session.store(service);}
    actor::tick(service,true);
}
void cancel() noexcept {actor::cancel(legacy_session.load());}
bool available() noexcept {return actor::available(legacy_session.load());}
bool blocks_flip(const NoBailSkater& owner) noexcept {return actor::blocks_flip(owner);}
void before_transition(std::uintptr_t view,float delta) noexcept {actor::before_transition(view,delta);}
void refresh(const NoBailSkater& owner,std::uint64_t episode,bool held,bool permitted) noexcept {
    actor::refresh(legacy_session.load(),owner,episode,held,permitted);
}
bool request(const NoBailSkater& owner,std::uint64_t episode,const InputRequest& physical,ArcadeTrick trick,bool held) noexcept {
    const auto* profile=pilot(trick);
    auto command=physical_request(physical);command.semantic=static_cast<unsigned>(trick);
    return actor::request(legacy_session.load(),owner,episode,command,
        profile?actor::find(profile->name):nullptr,held);
}
bool fingerflip(const NoBailSkater& owner,std::uint64_t episode,std::uint8_t id,
        std::span<const AuthoredStickStep> steps,std::uint64_t tick,bool mirror) noexcept {
    return actor::fingerflip(legacy_session.load(),owner,episode,id,steps,tick,mirror);
}
Control controls(const NoBailSkater& owner,std::uint64_t episode,std::uint64_t tick) noexcept {
    return actor::controls(legacy_session.load(),owner,episode,tick);
}
unsigned hand_inputs(const NoBailSkater& owner,std::uint64_t episode) noexcept {return controls(owner,episode).hands;}
bool right_hand_input(const NoBailSkater& owner,std::uint64_t episode) noexcept {return (hand_inputs(owner,episode)&2u)!=0;}
bool continues(const NoBailSkater& owner,std::uint64_t episode,InputGenerations origin,InputAirEpisode air) noexcept {
    return actor::continues(legacy_session.load(),owner,episode,{origin.owner,origin.contact,origin.action},{air.number,air.departure});
}
void trace_input(std::uint64_t now,const UnifiedInput::Diagnostic& diagnostic,const ActionInputOutput& output) noexcept {
    const auto& proof=diagnostic.grab_repeat;
    if (!proof.observed) return;
    const auto& current=proof.current;const auto& before=proof.before.flip;
    const auto& flip=current.flip;
    unsigned failed{};
    if (!current.valid || !current.airborne || !current.airborne_episode) failed|=1u;
    if (current.air_episode()!=proof.before.air_episode()) failed|=2u;
    if (current.generations.owner!=proof.origin.owner) failed|=4u;
    if (current.generations.action<=proof.origin.action || current.generations.action-proof.origin.action!=1) failed|=8u;
    if (!before.valid || !flip.valid) failed|=16u;
    if (before.id!=1 || flip.id!=-1) failed|=32u;
    if (!before.object || before.object!=flip.object) failed|=64u;
    if (before.state!=201 || before.state!=flip.state) failed|=128u;
    if (before.mode!=2 || before.mode!=flip.mode) failed|=256u;
    if (before.stance!=flip.stance) failed|=512u;
    if (!before.step || flip.step<=before.step) failed|=1024u;
    if (!before.mode_generation || before.mode_generation!=flip.mode_generation) failed|=2048u;
    for (std::size_t i=0;i<diagnostic.recognition_count;++i) {
        const auto& request=diagnostic.recognition[i].request;
        if (request.action!=InputAction::grab) continue;
        actor::InputTrace e{};e.ms=now;e.physical=physical_request(request);
        e.extra=proof.extra;e.native_adapter=proof.native_adapter;e.retired=proof.retired;e.native_owner=proof.native_owner;
        e.origin_action=proof.origin.action;e.current_action=current.generations.action;
        e.failed_proofs=failed;e.gate=output.grab_gate;e.result=static_cast<unsigned>(output.result);
        for (std::size_t j=0;j<diagnostic.dispatched;++j) {
            const auto& dispatch=diagnostic.dispatch[j];
            if (dispatch.request.recognition==request.recognition)
                e.disposition=static_cast<unsigned>(dispatch.disposition);
        }
        actor::trace_input(e);
    }
}
}
