#include "control_program.h"
#include "control_observer.h"
#include "native_flip.h"
#include "Engine/Game/Input/control_edges.h"
#include "Engine/Game/Input/event_journal.h"
#include "Engine/Game/Input/press_claims.h"
#include <atomic>
#include <memory>
#include <mutex>

namespace dingosdk::control_program {
namespace {
namespace actor=skater_actions::flip;
constexpr unsigned no_controller=~0u;
struct Compiled {
    Definition definition;
    input::ControlEdges edges;
    input::SequenceProgram rules;
};
struct Event {
    input::ControlToken token{};
    std::uint64_t at{},sequence{};
    std::uint32_t owners{};
    skater_control::Frame origin{};
};
struct PressRecord {
    Event press{},release{};
    std::uint32_t owner{};
    std::uint64_t deadline{};
    bool released{};
};
constexpr auto press_channels() noexcept {
    std::array<input::ControlToken,18> channels{};
    for(unsigned control=0;control<channels.size();++control)
        channels[control]={control<16?input::ControlSource::buttons:input::ControlSource::triggers,
            static_cast<std::int16_t>(control<16?control:control-16),input::ControlEdge::press};
    return channels;
}
input::PressClaims<PressRecord,18> presses{press_channels(),0,2};
std::mutex mutex;
std::atomic<unsigned> selected{no_controller};
std::shared_ptr<const Compiled> program;
std::string plugin;
std::uint64_t reservation{},session{},ticket{};
NoBailSkater rider{};
std::uint64_t rider_generation{};
input::EventJournal<Event> journal;
input::PhysicalControls previous{};
std::int16_t direction{};
bool baselined{};
Status progress{};
skater_control::Owner key(const NoBailSkater& value) noexcept {
    return {value.base,value.entity,value.core,value.context,value.rig};
}
struct Observed {skater_control::Frame binding,action;};
Observed frame(std::uint64_t now,NoBailSkater& owner) noexcept {
    const auto sample=control_observer::sample(owner);
    return {control_observer::binding_owner(now,owner,sample),
        control_observer::correlate(now,owner,sample)};
}
void clear_locked() noexcept {
    selected.store(no_controller);
    actor::release_session(session);
    if(program)input::pad_outputs().release_reservation(plugin,program->definition.controller,reservation);
    program.reset();plugin.clear();reservation=session=ticket=0;rider={};rider_generation=0;
    journal.reset();presses.reset();previous={};direction=0;baselined=false;progress={};
}
bool current_locked() noexcept {
    return program && input::pad_outputs().owns(plugin,program->definition.controller,reservation);
}
bool same_rider(const skater_control::Frame& observed,const NoBailSkater& owner) noexcept {
    return observed.valid && owner==rider && observed.owner==key(rider) &&
        observed.owner_generation==rider_generation;
}
}
std::string configure(std::string_view owner,Definition definition,std::uint64_t now) {
    if(owner.empty() || owner.size()>128 || definition.controller>3)return "invalid input program owner or controller";
    if(!definition.gates.valid() || definition.capture_triggers>3)return "invalid physical input gates or capture mask";
    const auto edges=input::ControlEdges::make(definition.control_order,definition.direction_order,definition.gates.trigger);
    if(!edges)return "invalid physical edge ordering";
    for(auto control:definition.control_order)if(control<4)return "direction input uses the canonical direction channel";
    if(definition.rules.empty() || definition.rules.size()>input::SequenceProgram::maximum_rules)return "invalid input rule count";
    std::array<input::SequenceProgram::Rule,input::SequenceProgram::maximum_rules> rules{};
    for(std::size_t index=0;index<definition.rules.size();++index) {
        const auto& rule=definition.rules[index];
        if(rule.action!=Action::kickflip && rule.action!=Action::heelflip)return "unsupported native action";
        rules[index]=rule.pattern;rules[index].command=static_cast<std::uint32_t>(index+1);
    }
    const auto compiled=input::SequenceProgram::make(std::span(rules).first(definition.rules.size()));
    if(!compiled)return "invalid input sequence rule";
    auto next=std::make_shared<Compiled>(Compiled{std::move(definition),*edges,*compiled});
    NoBailSkater owner_now{};
    const auto observed=frame(now,owner_now);
    if(!observed.binding.valid || !observed.binding.owner_generation)return "original native control observation unavailable";
    std::lock_guard lock(mutex);
    if(program && plugin!=owner)return "another plugin owns native input";
    // Retire invalid ownership, but preserve a working program if the requested
    // destination is occupied. Reserve that output before cancelling its actor.
    if(program && (!same_rider(observed.binding,owner_now) || !current_locked() ||
                   !actor::available(session)))clear_locked();
    const bool replacing=static_cast<bool>(program);
    const auto acquired=replacing?session:actor::acquire_session();
    if(!acquired)return "another native action session is active";
    actor::tick(acquired,true);
    if(!actor::available(acquired)) {
        if(replacing)clear_locked();else actor::release_session(acquired);
        return "native action service is unavailable";
    }
    auto [output_owner,error]=input::pad_outputs().reserve(owner,next->definition.controller,now);
    if(!output_owner) {
        if(!replacing)actor::release_session(acquired);
        return error;
    }
    if(replacing) {
        actor::cancel(ticket);
        if(program->definition.controller!=next->definition.controller)
            input::pad_outputs().release_reservation(plugin,program->definition.controller,reservation);
    }
    plugin=owner;program=std::move(next);session=acquired;reservation=output_owner;
    rider=owner_now;rider_generation=observed.binding.owner_generation;progress={};progress.enabled=true;progress.session=session;
    journal.reset();presses.reset();previous={};direction=0;baselined=false;ticket=0;

    selected.store(program->definition.controller);
    return {};
}
void release(std::string_view owner) noexcept {
    std::lock_guard lock(mutex);
    if(program && plugin==owner)clear_locked();
}
void cancel_all() noexcept {std::lock_guard lock(mutex);clear_locked();}
void tick(std::uint64_t now,bool permitted) noexcept {
    if(selected.load()==no_controller)return;
    std::lock_guard lock(mutex);
    if(!program)return;
    if(!permitted || !current_locked()){clear_locked();return;}
    NoBailSkater owner_now{};const auto observed=frame(now,owner_now);
    if(!same_rider(observed.binding,owner_now)){clear_locked();return;}
    actor::tick(session,true); // Asset discovery stays on the client thread.
    if(!actor::available(session))clear_locked();
}
std::optional<Status> status(std::string_view owner) noexcept {
    std::lock_guard lock(mutex);
    if(!program || plugin!=owner)return std::nullopt;
    auto result=progress;
    result.delivery=actor::delivery(rider,ticket);
    return result;
}
std::optional<Press> press(std::string_view owner,unsigned control,std::uint64_t sequence,
        bool claim,std::uint64_t now,bool next) noexcept {
    std::lock_guard lock(mutex);
    if(!program || plugin!=owner || control>=18 || !current_locked() || (next && claim))return std::nullopt;
    NoBailSkater owner_now{};const auto observed=frame(now,owner_now);
    if(!same_rider(observed.binding,owner_now))return std::nullopt;
    const auto baseline=[&](bool lost=false) {
        Press value;value.observed_at=now;value.current=observed.action;
        value.cursor=journal.tail_cursor().after;value.lost=lost;return value;
    };
    const auto events=journal.events();
    if(next && !events.empty() && sequence<events[0].sequence-1)return baseline(true);
    if(next && sequence>journal.tail_cursor().after)return baseline(true);
    const auto& latest=presses.get(control);
    PressRecord retained{};
    if(!next && (!sequence || sequence==latest.press.sequence))retained=latest;
    else {
        const auto channel=press_channels()[control];
        for(const auto& event:events) {
            if(event.token.source!=channel.source || event.token.code!=channel.code)continue;
            if(!retained.press.sequence) {
                if(event.token.edge!=input::ControlEdge::press ||
                   (next?event.sequence<=sequence:event.sequence!=sequence))continue;
                retained.press=event;retained.owner=event.owners;
            } else if(event.token.edge==input::ControlEdge::release) {
                retained.release=event;retained.released=true;break;
            } else break;
        }
        if(retained.press.sequence==latest.press.sequence)retained=latest;
    }
    if(!retained.press.sequence) {
        if(claim || sequence || next)return std::nullopt;
        return baseline(); // Current observation, never a startup-held edge.
    }
    if((claim && (!sequence || !retained.press.origin.valid)) || now<retained.press.at)return std::nullopt;
    if(retained.press.origin.valid && (retained.press.origin.owner!=observed.binding.owner ||
       retained.press.origin.owner_generation!=observed.binding.owner_generation))return std::nullopt;
    // An uncorrelated edge remains readable so ordered consumers can advance.
    // It can never be claimed or gain authority from the current observation.
    if(claim && retained.owner!=1) {
        if(now-retained.press.at>input::SequenceProgram::maximum_window_ms)return std::nullopt;
        const auto consume=[&](std::span<const std::uint64_t> footprint){return journal.consume(footprint,1);};
        if(retained.press.sequence==latest.press.sequence) {
            if(!presses.claim(control,1,retained.press.at,now,consume))return std::nullopt;
        } else {
            // A completed older press remains claimable in the same journal.
            // Never create a second held owner or reconstruct a missing release.
            if(!retained.released)return std::nullopt;
            const std::array footprint{retained.press.sequence,retained.release.sequence};
            if(!consume(footprint))return std::nullopt;
        }
        retained.owner=1;
    }
    Press result;
    result.control=retained.press.token;result.sequence=retained.press.sequence;result.at=retained.press.at;
    result.release_sequence=retained.release.sequence;result.release_at=retained.release.at;result.observed_at=now;
    result.cursor=retained.press.sequence;result.origin=retained.press.origin;result.current=observed.action;
    result.released=retained.released;result.claimed=retained.owner==1;return result;
}
void observe(unsigned controller,const std::optional<input::PadOutput>& physical,
             std::uint64_t now,bool permitted) noexcept {
    if(controller!=selected.load())return;
    std::lock_guard lock(mutex);
    if(!program || controller!=program->definition.controller)return;
    if(!permitted || !physical || !current_locked()){clear_locked();return;}
    NoBailSkater owner_now{};const auto observed=frame(now,owner_now);
    if(!same_rider(observed.binding,owner_now)){clear_locked();return;}
    const input::PhysicalControls raw{physical->buttons,physical->left_x,physical->left_y,
        physical->left_trigger,physical->right_trigger};
    const auto digital=input::normalize_controls(raw,now,true,program->definition.gates);
    ++progress.samples;
    const bool continuous=journal.advance(now);
    if(!continuous){clear_locked();return;}
    if(!baselined) {
        previous=raw;direction=digital.direction;baselined=true;return;
    }
    const auto emit=[&](input::ControlToken token) noexcept {journal.record({token,0,0,0,observed.action},now);};
    (void)program->edges.direction(direction,digital.direction,emit);
    program->edges.buttons(previous,raw,emit);
    previous=raw;direction=digital.direction;
    presses.observe(journal.events(),[](const Event& event,std::uint32_t owner){
        return PressRecord{event,{},owner};
    },[](std::span<const std::uint64_t> footprint){return journal.consume(footprint,1);});
    const auto match=program->rules.recognize(journal.events(),now,[&](std::uint64_t sequence)->std::optional<std::uint32_t>{
        for(const auto& event:journal.events())if(event.sequence==sequence) {
            if(!event.origin.valid)return std::nullopt;
            // Native phase tags only. These are neither named trick nor physical
            // balance/landing acceptance; action admission below is independent.
            return event.origin.rail_family?4u:event.origin.airborne?1u:2u;
        }
        return std::nullopt;
    });
    if(!match)return;
    ++progress.matches;
    // Claim once even if native execution refuses. The same physical command
    // must not replay after landing or after a conflicting action ends.
    if(!journal.consume(std::span(match.footprint.events).first(match.footprint.count),2))return;
    const auto terminal=match.footprint.events[match.footprint.count-1];
    const Event* original{};
    for(const auto& event:journal.events())if(event.sequence==terminal)original=&event;
    if(!original)return;
    progress.last_sequence=terminal;progress.last_input_at=original->at;
    const auto& origin=original->origin;
    const auto& current=observed.action;
    if(!current.valid || !origin.airborne || !current.airborne || origin.owner!=current.owner ||
       origin.owner_generation!=current.owner_generation || !origin.airborne_episode ||
       origin.airborne_episode!=current.airborne_episode || origin.air_departure!=current.air_departure ||
       origin.action_generation!=current.action_generation || origin.mode_generation!=current.mode_generation ||
       origin.stance_and_push!=current.stance_and_push || origin.flip_id!=current.flip_id ||
       origin.selection_object!=current.selection_object || !current.flip_known || (current.flip_id!=1 && current.flip_id!=16))return;
    const auto action=program->definition.rules[match.rule].action;
    // Exact native identities already used by the supported actor registry.
    const auto id=action==Action::kickflip?(current.flip_id==16?17:2):(current.flip_id==16?18:3);
    if(ticket) {
        const auto state=actor::delivery(rider,ticket);
        using Phase=skater_control::ActionDelivery::Phase;
        if(state.phase!=Phase::unavailable && state.phase!=Phase::initialized &&
           state.phase!=Phase::cancelled && state.phase!=Phase::expired)return;
    }
    ticket=actor::arm(session,rider);
    if(ticket && actor::request(rider,ticket,id))++progress.requests;
    else {actor::cancel(ticket);ticket=0;}
}
bool mask(unsigned controller,input::PadOutput& output) noexcept {
    if(controller!=selected.load())return false;
    std::lock_guard lock(mutex);
    if(!program || controller!=program->definition.controller || !current_locked())return false;
    output.buttons=static_cast<std::uint16_t>(output.buttons&~program->definition.capture_buttons);
    if(program->definition.capture_triggers&1u)output.left_trigger=0;
    if(program->definition.capture_triggers&2u)output.right_trigger=0;
    return true;
}
}
