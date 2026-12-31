#include "arcade_wallplant_runtime.h"
#include "Extension/Skater/contact_motion_receipt.h"
#if defined(DINGOSDK_ARCADE_WALLPLANTS)
#include "Extension/Skater/prepared_contact_motion.h"
#include "arcade_surface_geometry_native.h"
#include "arcade_native_wall_contact.h"
#include "arcade_wallplant_animation.h"
#include "arcade_wallplant_hold.h"
#include "Engine/Core/Log/logging.h"
#include <Windows.h>
#include <atomic>
#include <mutex>

namespace dingosdk::arcade_mode::wallplant_runtime {
namespace {
using Raw=native_wall_contact::Snapshot;
using Hit=native_wall_contact::Contact;
struct Candidate {
    WallplantContact contact{};
    Hit hit{};
    SurfaceGeometrySample wall{},ground{};
    SurfaceGeometryVector root{};
    SurfaceGeometryAnchor anchor{};
    float clearance{};
    std::uint64_t published_at{},motion{};
    bool valid{};
};
std::mutex mutex;
std::atomic<bool> external_owner{};
body_motion::HorizontalResponse external_response{};
std::uint64_t external_hold_ms{},external_last_input{},external_started{},external_finished{};
bool external_touched{}; // The measured motion is already the wall's own answer.
control_program::Binding external_binding{};
control_program::PreparedMotionRequest external_request{};
WallplantPolicy policy;
NativeInputFrame observed{};
Raw raw{};
NativeInputFrame raw_frame{};
Candidate candidate{};
WallplantPress pending{};
WallplantCommand in_flight{},receipt{};
WallplantHoldContinuity hold,combo_bridge;
WallplantCommand hold_play{},hold_stop{},grind_exclusion{};
Hit held_hit{};
SurfaceGeometrySample held_wall{};
bool held_motion{},motion_wall_near{};
struct MotionScope {std::uint64_t serial{},started{};NativeInputFrame frame{};};
thread_local MotionScope motion_scope{};
std::uint64_t motion_serial{};
std::uint64_t hold_play_started{},grind_exclusion_started{};
std::uint64_t contact_identity{},last_raw{},last_used_contact{},last_success_at{},last_handled_input{};
bool grounded{},takeoff{},separated{},contact_active{},permitted{},animation_ready{};
std::atomic<bool> interrupt{};
std::atomic<bool> stop_pose{};
std::atomic<std::uint64_t> pending_writer_input{};
std::atomic<bool> retained_contact_hint{};
// Diagnostic receipts only: bounded for the process lifetime and emitted once
// per stage/contact. This lock never acquires the runtime lock or calls native code.
std::mutex diagnostic_mutex;
struct DiagnosticSeen {std::uint64_t contact{},stages{};};
std::array<DiagnosticSeen,7> diagnostic_seen{};
unsigned diagnostic_count{};
unsigned query_diagnostic_count{};
DiagnosticSeen writer_seen{};
unsigned writer_diagnostic_count{};
DiagnosticSeen prepublish_seen{};
unsigned prepublish_count{};
DiagnosticSeen retained_writer_seen{};
unsigned retained_writer_count{};
struct RetainedPhaseRow {
    WriterProbe probe{};
    std::uint64_t now{},pending{};
    std::uintptr_t core{};
    unsigned stage{};
    const char* reason{};
    std::uint32_t state{};
    bool known{};
};
std::array<RetainedPhaseRow,128> retained_writer_rows{};
unsigned retained_writer_read{};
std::atomic<bool> retained_writer_queued{};
std::array<MotionDiagnostic,128> motion_rows{};
unsigned motion_count{},motion_read{},motion_dropped{},motion_reported_dropped{};
std::atomic<bool> motion_queued{};
void flush_motion_diagnostics() noexcept {
    if(!motion_queued.load(std::memory_order_acquire))return;
    try {
        for(;;) {
            MotionDiagnostic row{};unsigned dropped{};
            {
                std::lock_guard lock(diagnostic_mutex);
                if(motion_read==motion_count) {
                    dropped=motion_dropped-motion_reported_dropped;
                    motion_reported_dropped=motion_dropped;
                    motion_queued.store(false,std::memory_order_release);
                    if(!dropped)return;
                } else row=motion_rows[motion_read++];
            }
            if(dropped) {
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE WALLPLANT MOTION: dropped_at_first_overflow={} capacity=128 further_receipts_suppressed=true.",dropped);
                return;
            }
            const auto& f=row.native;const auto& t=row.trace;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE WALLPLANT MOTION: begin={} end={} token={} reason={} geometry={} owner={} owner_generation={} step={} frame_ms={} state={} dt={} request={} animation={} query={} context={} ray={} hits={} start={},{},{} end={},{},{} value={}.",
                row.started,row.finished,row.token,row.reason,row.geometry_reason,f.owner.core,
                f.owner_generation,f.physics_step,f.sampled_at,f.state,f.physics_seconds,row.request_word,row.animation,
                t.reason,t.context_reason,t.ray,t.hits,t.start[0],t.start[1],t.start[2],t.end[0],t.end[1],t.end[2],t.value);
        }
    } catch(...) {}
}
void flush_retained_phases() noexcept {
    if(!retained_writer_queued.load(std::memory_order_acquire))return;
    try {
        for(;;) {
            RetainedPhaseRow row{};
            {
                std::lock_guard lock(diagnostic_mutex);
                if(retained_writer_read==retained_writer_count) {
                    retained_writer_queued.store(false,std::memory_order_release);return;
                }
                row=retained_writer_rows[retained_writer_read++];
            }
            const auto& p=row.probe;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE WALLPLANT PHASE: ms={} stage={} reason={} input_snapshot={} pending_now={} contact={} raw={} callback_core={} owner_generation={} step={} frame_ms={} frame_state={} state_known={} state={}.",
                row.now,row.stage,row.reason,p.input,row.pending,p.contact,p.raw,row.core,
                p.native.owner_generation,p.native.physics_step,p.native.sampled_at,
                p.native.state,row.known,row.state);
        }
    } catch(...) {}
}
void diagnose_query(const char* query,const SurfaceGeometryTrace& trace,const Raw& source,
        const NativeInputFrame& f,std::uint64_t identity) noexcept {
    try {
        std::lock_guard lock(diagnostic_mutex);
        if(query_diagnostic_count>=64)return;
        ++query_diagnostic_count;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALLPLANT QUERY: query={} reason={} context_reason={} ms={} step={} state={} owner_generation={} contact={} raw={} ray={} attempt={} hits={} shape_world={} shape={} generation={} entity={} start={},{},{} end={},{},{} point={},{},{} value={} anchor_root={},{},{} anchor_body={},{},{} anchor_target={},{},{} anchor_displacement={}.",
            query,trace.reason,trace.context_reason,GetTickCount64(),f.physics_step,f.state,f.owner_generation,identity,source.serial,
            trace.ray,trace.attempt,trace.hits,trace.shape.world,trace.shape.index,trace.shape.generation,trace.entity,
            trace.start[0],trace.start[1],trace.start[2],trace.end[0],trace.end[1],trace.end[2],
            trace.point[0],trace.point[1],trace.point[2],trace.value,
            trace.anchor_root[0],trace.anchor_root[1],trace.anchor_root[2],
            trace.anchor_body[0],trace.anchor_body[1],trace.anchor_body[2],
            trace.anchor_target[0],trace.anchor_target[1],trace.anchor_target[2],trace.anchor_displacement);
    } catch(...) {}
}
void diagnose(unsigned phase,unsigned stage,const char* reason,const Raw& source,
        const NativeInputFrame& f,std::uint64_t now,std::uint64_t identity,
        std::uint64_t flags=0,float value=0,float extra=0,
        std::uint64_t input_sequence=0,std::uint64_t pressed_at=0) noexcept {
    if(!source.valid || !source.serial || phase>=diagnostic_seen.size() || stage>=64)return;
    try {
        std::lock_guard lock(diagnostic_mutex);
        if(diagnostic_count>=128)return;
        auto& seen=diagnostic_seen[phase];
        const auto key=identity?identity:source.serial;
        if(seen.contact!=key)seen={key,0};
        const auto bit=std::uint64_t{1}<<stage;
        if(seen.stages&bit)return;
        seen.stages|=bit;++diagnostic_count;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALLPLANT GATE: phase={} stage={} reason={} ms={} step={} state={} airborne={} owner={} owner_generation={} episode={} departure={} contact={} raw={} source={} source_serial={} raw_ms={} age_valid={} age={} raw_state={} raw_after={} flags={} value={} extra={} input={} press_age_valid={} press_age={}.",
            phase,stage,reason,now,f.physics_step,f.state,f.airborne,f.owner.core,f.owner_generation,
            f.airborne_episode,f.air_departure,identity,source.serial,static_cast<unsigned>(source.source),
            source.source_serial,source.sampled_at,now>=source.sampled_at,
            now>=source.sampled_at?now-source.sampled_at:0,source.state,source.state_after,flags,value,extra,
            input_sequence,input_sequence&&now>=pressed_at,input_sequence&&now>=pressed_at?now-pressed_at:0);
    } catch(...) {} // Logging must never change the original physics callback.
}
NoBailSkater skater(NativeInputOwner o) noexcept {return {o.base,o.entity,o.core,o.context,o.rig};}
InputNativeContext context(const NativeInputFrame& f) noexcept {
    InputNativeContext n{};n.required=true;n.valid=f.valid;
    n.generations={f.owner_generation,f.contact_generation,f.action_generation};
    n.physics_step=f.physics_step;n.sampled_at=f.sampled_at;n.rail_family=f.rail_family;
    n.airborne=f.airborne;n.airborne_episode=f.airborne_episode;n.air_departure=f.air_departure;
    return n;
}
bool flight(const NativeInputFrame& a,const NativeInputFrame& b) noexcept {
    return a.valid && b.valid && a.owner==b.owner && a.owner_generation==b.owner_generation &&
        a.airborne && b.airborne && a.airborne_episode && a.airborne_episode==b.airborne_episode &&
        a.air_departure==b.air_departure;
}
bool fresh(const NativeInputFrame& f,std::uint64_t now) noexcept {
    return f.valid && f.owner.valid() && f.owner_generation && f.physics_step &&
        now>=f.sampled_at && now-f.sampled_at<=InputTiming::native_sample_lease_ms;
}
bool same_command(const WallplantCommand& a,const WallplantCommand& b,bool anchored) noexcept {
    return a && b && a.input_sequence==b.input_sequence && a.contact==b.contact &&
        a.issued_at==b.issued_at && a.hold_duration_ms==b.hold_duration_ms && wallplant_same_observation(a.native,b.native) &&
        a.native.physics_seconds==b.native.physics_seconds && a.geometry==b.geometry && a.body==b.body &&
        a.point==b.point && a.normal==b.normal && a.contact_normal==b.contact_normal &&
        a.before==b.before && a.after==b.after && a.incoming==b.incoming &&
        a.reflected==b.reflected && a.hold_forward==b.hold_forward &&
        (!anchored || (a.anchor_verified && b.anchor_verified && a.anchor==b.anchor));
}
bool raw_wall(const Hit& h) noexcept {
    // Mobility and full body/shape association exclude live skaters and moving
    // objects. Category bits are observed, never interpreted as guessed IDs.
    // The independent broad planar patch below rejects rails/poles/corners.
    return h.identity_valid && h.static_body && h.categories_known &&
        h.kind!=4 && h.kind!=5 && h.kind!=8 && h.kind!=11 &&
        std::isfinite(h.normal[1]) && std::abs(h.normal[1])<=.1f;
}
bool query_current(const SurfaceGeometrySample& wall) noexcept {
    SurfaceGeometryWorldOwner owner{};
    if(!(wall.valid && wall.world_owner.value &&
        wall.world_owner.kind==(wall.body_owner?1u:0u) &&
        (!wall.body_owner || wall.world_owner.value==wall.body_owner) &&
        native_wall_contact::static_world_owner(wall.body,owner) && owner==wall.world_owner))return false;
    if(wall.adjacent_shape_count>wall.adjacent_shapes.size())return false;
    for(unsigned i=0;i<wall.adjacent_shape_count;++i) {
        const auto& expected=wall.adjacent_world_owners[i];
        if(!expected.value || expected.kind>1 ||
           !native_wall_contact::static_world_owner(wall.adjacent_shapes[i],owner) || owner!=expected)return false;
    }
    return true;
}
bool scoped_motion(std::uint64_t token,const NativeInputFrame& frame,std::uint64_t now) noexcept {
    // AIR preparation runs inside the original update; its observation was
    // published after the preceding update. Budget this callback from entry,
    // while keeping the unchanged observation under its separate native lease.
    return token && token==motion_scope.serial && wallplant_same_observation(motion_scope.frame,frame) &&
        now>=motion_scope.started && fresh(frame,now) && std::isfinite(frame.physics_seconds) && frame.physics_seconds>0 &&
        double(now-motion_scope.started)<=std::ceil(double(frame.physics_seconds)*1000);
}
bool candidate_current() noexcept {
    // Every ground patch supplies admission's measured height evidence. Its
    // center and any child shapes must still exist when publication becomes
    // a hold; the floor is no longer a dependency once that hold has begun.
    if(!query_current(candidate.ground))return false;
    return candidate.contact.motion_query?
        (scoped_motion(candidate.motion,candidate.contact.native,GetTickCount64()) && query_current(candidate.wall)):
        (native_wall_contact::current(candidate.hit,candidate.contact.geometry.world) &&
         (!candidate.wall.adjacent_shape_count || query_current(candidate.wall)));
}
bool held_current(const WallplantCommand& command) noexcept {
    return held_motion?query_current(held_wall):
        (native_wall_contact::current(held_hit,command.geometry.world) &&
         (!held_wall.adjacent_shape_count || query_current(held_wall)));
}
bool ready(std::uint64_t now,const NativeInputFrame& f) noexcept {
    // The alternative admits only during the native motion call. Collision
    // publications and the optional pose cannot authorize a late plant.
    if(!candidate.contact.motion_query || !scoped_motion(candidate.motion,f,now) ||
       !permitted || hold.active() || !takeoff || !candidate.valid || pending.sequence || in_flight ||
       !fresh(f,now) || !flight(candidate.contact.native,f) || !flight(observed,f) ||
       now<candidate.published_at || now-candidate.published_at>InputTiming::native_sample_lease_ms ||
       now<candidate.contact.sampled_at || now-candidate.contact.sampled_at>InputTiming::native_sample_lease_ms ||
       now<candidate.wall.queried_at || now-candidate.wall.queried_at>InputTiming::native_sample_lease_ms ||
       now<candidate.ground.queried_at || now-candidate.ground.queried_at>InputTiming::native_sample_lease_ms)return false;
    if(!external_owner.load(std::memory_order_relaxed) && last_used_contact && (candidate.contact.identity==last_used_contact || !separated ||
       now<last_success_at || now-last_success_at<WallplantParameters::reference_prototype().repeat_ms))return false;
    return candidate_current();
}
WallplantFrame frame(std::uint64_t now,const NativeInputFrame& f,SurfaceGeometryVector velocity) noexcept {
    WallplantFrame out{};out.native=f;out.geometry=candidate.contact.geometry;
    // Copy current physical identity without renewing either query timestamp.
    out.geometry.native=context(f);out.velocity=velocity;out.now=now;out.ground_clearance=candidate.clearance;
    out.enabled=permitted;out.focused=permitted;out.controller_owned=permitted;
    out.takeoff_observed=takeoff;out.clearance_known=candidate.valid;out.separated=separated;
    return out;
}
void hold_rejected(const WallplantCommand& command,const NativeInputFrame& frame,
        std::uint64_t now,const char* reason) noexcept {
    logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE WALLPLANT HOLD REJECTION: occurrence={} contact={} ms={} reason={} permitted={} valid={} state={} owner={} owner_generation={} action_generation={} step={} sampled={} episode={} departure={} flip_known={} flip={} selection={}.",
        command.input_sequence,command.contact,now,reason,permitted,frame.valid,frame.state,
        frame.owner.core,frame.owner_generation,frame.action_generation,frame.physics_step,frame.sampled_at,
        frame.airborne_episode,frame.air_departure,frame.flip_known,frame.flip_id,frame.selection_object);
}
void withdraw(const char* reason,const NativeInputFrame* frame=nullptr) noexcept {
    if(pending.sequence)diagnose(6,0,reason,raw,frame?*frame:observed,GetTickCount64(),contact_identity,
        0,0,0,pending.sequence,pending.pressed_at);
    retained_contact_hint.store(false,std::memory_order_release);
    candidate={};raw={};raw_frame={};pending={};in_flight={};
    if(hold.active()) {
        hold_stop=hold.command();
        hold_rejected(hold.command(),frame?*frame:observed,GetTickCount64(),reason);
    }
    hold.cancel(reason);combo_bridge.cancel(reason);hold_play={};held_hit={};held_wall={};held_motion=false;motion_wall_near=false;
    pending_writer_input.store(0,std::memory_order_release);
    takeoff=grounded=separated=contact_active=animation_ready=false;policy.cancel();
}
}

void motion_diagnostic(const MotionDiagnostic& diagnostic) noexcept {
    // Called after scope retirement. Never reads game memory or updates policy.
    try {
        auto row=diagnostic;row.finished=GetTickCount64();
        std::lock_guard lock(diagnostic_mutex);
        if(motion_count<motion_rows.size())motion_rows[motion_count++]=row;
        else {
            if(motion_dropped!=UINT_MAX)++motion_dropped;
            if(motion_reported_dropped)return;
        }
        motion_queued.store(true,std::memory_order_release);
    } catch(...) {}
}
bool external_active() noexcept {return external_owner.load(std::memory_order_acquire);}
bool external_input(control_program::PreparedMotionRequest& output) noexcept {
    std::lock_guard lock(mutex);output={};
    if(!external_owner.load(std::memory_order_relaxed))return false;
    output=external_request;return true;
}
static void cancel_external_locked() noexcept {
    if(!external_owner.load(std::memory_order_relaxed))return;
    permitted=false;withdraw("external_cancel");observed={};last_handled_input=0;receipt={};
    external_response={};external_touched=false;external_hold_ms=external_last_input=external_started=external_finished=0;external_binding={};external_request={};external_owner.store(false,std::memory_order_release);
}
void cancel_external() noexcept {
    std::lock_guard lock(mutex);cancel_external_locked();
}
void cancel() noexcept {
    {std::lock_guard lock(mutex);
     if(external_owner.load(std::memory_order_relaxed))return;
     permitted=false;withdraw("cancel");observed={};last_handled_input=0;receipt={};}
    interrupt.store(true,std::memory_order_release);
    native_wall_contact::enable(false);
}
void interrupt_animation() noexcept {interrupt.store(true,std::memory_order_release);}
void tick(std::uintptr_t base,bool gameplay) noexcept {
    flush_retained_phases();
    flush_motion_diagnostics();
    // The standalone owner supplies its own original observations and cleanup.
    // The historical OFF tick cannot revoke that different input session.
    if(external_active())return;
    const bool active=gameplay && native_wall_contact::start(base);
    native_wall_contact::enable(active);
    if(interrupt.exchange(false,std::memory_order_acq_rel)) {
        wallplant_animation::cancel();
        // X/B may interrupt the optional pose. Physical cancellation is owned
        // by cancel(), native ownership/state checks and the hold deadline.
        std::lock_guard lock(mutex);hold_play={};
    }
    if(stop_pose.exchange(false,std::memory_order_acq_rel))wallplant_animation::cancel();
    wallplant_animation::tick(active);
    NativeInputFrame f{};WallplantCommand play{},stop{};std::uint64_t started{},expires{};
    {
        std::lock_guard lock(mutex);permitted=active;
        if(!active){withdraw("inactive");observed={};return;}
        f=observed;
        stop=hold_stop;hold_stop={};
        play=hold_play;hold_play={};started=hold_play_started;
        expires=hold.target_expiry();
        if(!hold.active() || hold.command().input_sequence!=play.input_sequence)play={};
    }
    if(stop)wallplant_animation::release(skater(stop.native.owner),stop.input_sequence);
    if(play) {
        bool accepted=!interrupt.load(std::memory_order_acquire) && !stop_pose.load(std::memory_order_acquire) &&
            wallplant_animation::begin_hold(skater(play.native.owner),play.input_sequence,started,expires,play.point,play.contact_normal,play.hold_forward);
        bool still_held{};
        {std::lock_guard lock(mutex);still_held=hold.active() && same_command(hold.command(),play,true) &&
            hold.started_at()==started && hold.target_active(GetTickCount64());}
        if(accepted && (!still_held || interrupt.load(std::memory_order_acquire) || stop_pose.load(std::memory_order_acquire))) {
            wallplant_animation::cancel();accepted=false;
        }
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALLPLANT VISUAL: occurrence={} requested={} approximation=true native_actor_verified=false native_scoring_verified=false.",
            play.input_sequence,accepted);
    }
    const bool available=fresh(f,GetTickCount64()) && f.airborne && wallplant_animation::available(skater(f.owner));
    std::lock_guard lock(mutex);animation_ready=available && flight(f,observed);
    const auto diagnostic_now=GetTickCount64();
    diagnose(2,animation_ready?1u:0u,"animation",raw,observed,diagnostic_now,contact_identity,
        (available?1ull:0ull)|(flight(f,observed)?2ull:0ull)|(animation_ready?4ull:0ull)|
        (fresh(f,diagnostic_now)?8ull:0ull)|(f.airborne?16ull:0ull));
}
static void observe_physics_impl(const NativeInputFrame& f,bool external) noexcept {
    if(external_active()!=external)return;
    const auto contacts=f.valid ? native_wall_contact::observe(skater(f.owner),f.sampled_at) : Raw{};
    std::lock_guard lock(mutex);
    if(external_owner.load(std::memory_order_relaxed)!=external)return;
    const bool same=observed.valid && f.valid && observed.owner==f.owner && observed.owner_generation==f.owner_generation &&
        f.physics_step>observed.physics_step && f.sampled_at>=observed.sampled_at &&
        f.sampled_at-observed.sampled_at<=InputTiming::native_sample_lease_ms;
    const auto preceding_at=observed.sampled_at;
    bool wall=false;
    if(contacts.state==200 || contacts.state==201) {
        for(std::size_t i=0;i<contacts.count;++i)wall=wall || raw_wall(contacts.contacts[i]);
    }
    const auto retention=[&](unsigned stage,const char* reason) {
        if(wall)diagnose(0,stage,reason,contacts,f,f.sampled_at,contact_active?contact_identity:0,
            (same?1ull:0ull)|(permitted?2ull:0ull)|(takeoff?4ull:0ull)|
            (contacts.serial==last_raw?8ull:0ull),contacts.seconds,f.physics_seconds);
    };
    if(!same) {withdraw("physics_continuity",&f);last_used_contact=last_success_at=0;policy.reset();}
    if(!f.valid || !f.owner.valid()) {retention(0,"invalid_frame");observed={};return;}
    if(hold.active()) {
        const auto active_command=hold.command();
        if(permitted && hold.observe(f,GetTickCount64()) &&
           held_current(hold.command())) {
            observed=f;return;
        }
        if(!hold.active())hold_rejected(active_command,f,GetTickCount64(),hold.reason());
        hold_stop=active_command;withdraw("hold_observation",&f);stop_pose.store(true,std::memory_order_release);
    }
    if(combo_bridge.active()) {
        if(!combo_bridge.observe(f,GetTickCount64()) || f.airborne)combo_bridge.cancel("released_air_or_invalid");
        else {observed=f;return;}
    }
    if(!f.airborne) {
        retention(1,"not_airborne");
        withdraw("physics_not_airborne",&f);grounded=!f.rail_family && (f.state==100 || f.state==103);observed=f;
        // Authenticated hold/release continuity returned above. Ordinary
        // ground observations still stop any owned pose.
        stop_pose.store(true,std::memory_order_release);return;
    }
    if(same && grounded && !observed.airborne)takeoff=true;
    grounded=false;observed=f;
    if(!permitted || !takeoff || !contacts.valid || contacts.serial==last_raw){retention(2,"retention_admission");return;}
    last_raw=contacts.serial;
    if(contacts.sampled_at>f.sampled_at){retention(3,"raw_after_frame");return;}
    if(contacts.sampled_at<preceding_at){retention(4,"raw_before_preceding_frame");return;}
    if(!std::isfinite(contacts.seconds) || contacts.seconds<=0 ||
       !AirMotion::same_velocity(contacts.seconds,f.physics_seconds)){retention(5,"physics_seconds");return;}
    if(!wall){if(!motion_wall_near)separated=true;contact_active=false;retained_contact_hint.store(false,std::memory_order_release);return;}
    if(!contact_active) {
        if(contact_identity==UINT64_MAX){withdraw("contact_overflow",&f);return;}
        ++contact_identity;
    }
    contact_active=true;raw=contacts;raw_frame=f;
    retained_contact_hint.store(true,std::memory_order_release);
    retention(6,"retained");
}
void observe_physics(const NativeInputFrame& f) noexcept {observe_physics_impl(f,false);}
void observe_external(const NativeInputFrame& f) noexcept {observe_physics_impl(f,true);}
bool retain_collision_before_response(const NativeInputFrame&,std::uint64_t) noexcept {
    // Original collision processing is already under way. This branch plants
    // at motion preparation and never converts a pending bail into a plant.
    return false;
}
std::uint64_t begin_motion(const NativeInputFrame& f,std::uint64_t now) noexcept {
    std::lock_guard lock(mutex);
    if(motion_scope.serial || !permitted || !takeoff || hold.active() || pending.sequence || in_flight ||
       !fresh(f,now) || f.state!=201 || !wallplant_same_observation(observed,f) ||
       motion_serial==UINT64_MAX)return 0;
    candidate={};motion_scope={++motion_serial,now,f};return motion_scope.serial;
}
bool motion_current(std::uint64_t token,const NativeInputFrame& f) noexcept {
    std::lock_guard lock(mutex);
    return permitted && scoped_motion(token,f,GetTickCount64()) && wallplant_same_observation(observed,f);
}
void end_motion(std::uint64_t token) noexcept {
    std::lock_guard lock(mutex);
    if(!token || motion_scope.serial!=token)return;
    if(candidate.motion==token) {
        candidate={};pending={};in_flight={};pending_writer_input.store(0,std::memory_order_release);
    }
    motion_scope={};
}
std::uint64_t adopt_prepared(const prepared_contact_motion::Prepared& prepared,
        const prepared_contact_motion::Request& request) noexcept {
    std::lock_guard lock(mutex);
    const auto now=GetTickCount64();const auto& f=prepared.input.frame;
    if(!request.valid() || !prepared_contact_motion::same_request(prepared.input.request,request.input) ||
       prepared.hold_ms!=request.hold_ms || !prepared.geometry.valid || !prepared.geometry.anchor.valid ||
       !prepared.geometry.wall.valid || !prepared.geometry.floor.valid || !prepared.response ||
       !fresh(f,now) || f.state!=201 || !f.airborne || !f.airborne_started_known ||
       f.owner!=request.input.binding.owner || f.owner_generation!=request.input.binding.owner_generation ||
       !prepared.started_at || now<prepared.started_at || now<prepared.sampled_at ||
       now>=request.input.valid_until || !std::isfinite(f.physics_seconds) ||
       f.physics_seconds<.001f || f.physics_seconds>.1f ||
       double(now-prepared.started_at)>std::ceil(double(f.physics_seconds)*1000) ||
       (external_owner.load(std::memory_order_relaxed) &&
        (external_binding!=request.input.binding || request.input.sequence<=external_last_input)) ||
       !prepared.input.pressed_at || prepared.input.pressed_at<f.airborne_started_at ||
       now<prepared.input.pressed_at ||
       now-prepared.input.pressed_at>control_program::PreparedMotionRequest::longest_press_ms ||
       !prepared.context.fresh(now) || prepared.geometry.wall.context!=prepared.context ||
       prepared.geometry.floor.context!=prepared.context ||
       !wallplant_same_observation(f,prepared.context.native) ||
       // The approach is the measured motion, or the recorded one before a touch.
       prepared.approach!=(prepared.touched?prepared.input.approach.velocity:prepared.measured.velocity) ||
       (prepared.touched && (!prepared.input.approach.step || prepared.input.approach.step>f.physics_step)) ||
       motion_scope.serial || hold.active() || pending.sequence || in_flight ||
       (permitted && !external_owner.load(std::memory_order_relaxed)) ||
       motion_serial==UINT64_MAX || contact_identity==UINT64_MAX)return 0;
    SurfaceGeometryContext ctx;
    ctx.owner=prepared.context.owner;ctx.native=InputNativeContext::from_frame(f);
    ctx.client_context=prepared.context.client_context;ctx.world=prepared.context.world;
    ctx.world_generation=prepared.context.world_generation;ctx.self_entity=prepared.context.self_entity;
    ctx.self_generation=prepared.context.self_generation;ctx.phase=prepared.context.phase;
    ctx.self_binding=prepared.context.self_binding;
    const auto copy=[&](const auto& source) {
        SurfaceGeometrySample value;value.context=ctx;value.body=source.body;value.body_owner=source.body_owner;
        value.queried_at=source.queried_at;value.point=source.point;value.query_normal=source.query_normal;
        value.valid=source.valid;value.world_owner=source.world_owner;
        value.adjacent_shapes=source.adjacent_shapes;value.adjacent_world_owners=source.adjacent_world_owners;
        value.adjacent_shape_count=source.adjacent_shape_count;return value;
    };
    Candidate next;next.wall=copy(prepared.geometry.wall);next.ground=copy(prepared.geometry.floor);
    if(!next.wall.fresh_for(ctx,now) || !next.ground.fresh_for(ctx,now) ||
       !query_current(next.wall) || !query_current(next.ground))return 0;
    next.root=prepared.measured.root;next.anchor=prepared.geometry.anchor;
    next.clearance=prepared.geometry.clearance;next.published_at=now;next.valid=true;
    next.contact={f,ctx,next.wall.body,next.wall.point,next.wall.query_normal,prepared.approach,
        contact_identity+1,next.wall.queried_at,false,true,false,false,true};
    next.motion=motion_serial+1;
    candidate=next;observed=f;permitted=takeoff=true;
    external_response=request.response;external_hold_ms=request.hold_ms;external_touched=prepared.touched;
    motion_scope={++motion_serial,prepared.started_at,f};++contact_identity;
    external_binding=request.input.binding;external_last_input=request.input.sequence;external_request=request.input;
    external_started=external_finished=0;receipt={};
    pending={InputNativeContext::from_frame(prepared.input.press_frame),request.input.sequence,
        prepared.input.pressed_at,true};
    pending_writer_input.store(pending.sequence,std::memory_order_release);
    external_owner.store(true,std::memory_order_release);
    return motion_scope.serial;
}
void publish_motion_geometry(std::uint64_t token,const SurfaceGeometryNativeApi& supplied,
        const SurfaceGeometryContext& ctx,const NativeInputFrame& f,SurfaceGeometryVector root,
        SurfaceGeometryVector up,SurfaceGeometryVector velocity,const SurfaceGeometrySample& ground,
        std::span<const SurfaceGeometryVector> supports,MotionDiagnostic* diagnostic) noexcept {
    const auto note=[&](const char* reason){if(diagnostic)diagnostic->geometry_reason=reason;};
    auto* trace=diagnostic?&diagnostic->trace:nullptr;
    note("motion_geometry_guard");
    if(!supplied.now || !supplied.current || supports.empty() || supports.size()>32 ||
       ctx.phase!=SurfaceGeometryPhase::motion_admission || !motion_current(token,f))return;
    auto api=supplied;
    api.static_world_owner=[](void*,const SurfaceGeometryBody& shape,SurfaceGeometryWorldOwner& owner) noexcept {
        return native_wall_contact::static_world_owner(shape,owner);
    };
    api.local_component_owner=[](void*,const SurfaceGeometryContext& context,const SurfaceGeometryBody& shape,
            SurfaceGeometryWorldOwner& owner) noexcept {
        return native_wall_contact::local_component_owner(shape,context.owner[1],owner);
    };
    auto board=root;for(unsigned axis=0;axis<3;++axis)board[axis]+=supports.front()[axis];
    note("motion_wall");
    const auto wall=query_motion_wall(api,ctx,board,up,velocity,f.physics_seconds,trace);
    if(!wall.valid) {
        std::lock_guard lock(mutex);
        if(scoped_motion(token,f,api.now(api.user))) {motion_wall_near=false;separated=true;}
        return;
    }
    note("wall_identity");
    if(!query_current(wall))return;
    note("clearance");
    auto clearance=ground;
    // Ordinary ground queries do not carry this consumer's static-owner stamp.
    // Reuse only evidence that also survives the final wallplant owner policy.
    if(!clearance.fresh_for(ctx,api.now(api.user)) || !revalidate_surface_geometry(api,ctx,clearance))
        clearance=query_surface_geometry(api,ctx,wallplant_clearance_request(root));
    const auto height=root[1]-clearance.point[1];
    if(!clearance.valid || !revalidate_surface_geometry(api,ctx,clearance) ||
       !std::isfinite(height) || height<WallplantParameters::reference_prototype().minimum_height)return;
    note("anchor");
    const auto anchor=query_wallplant_anchor(api,ctx,wall.body,wall.point,wall.query_normal,root,supports.front(),supports,trace);
    if(!anchor.valid || !revalidate_surface_geometry(api,ctx,wall))return;
    note("motion_publication_guard");
    const auto now=api.now(api.user);
    std::lock_guard lock(mutex);
    if(!permitted || !takeoff || hold.active() || pending.sequence || in_flight ||
       !scoped_motion(token,f,now) || !wallplant_same_observation(observed,f) ||
       !wall.fresh_for(ctx,now) || !clearance.fresh_for(ctx,now) || contact_identity==UINT64_MAX)return;
    Candidate result{};result.wall=wall;result.ground=clearance;result.root=root;result.anchor=anchor;
    result.clearance=height;result.published_at=now;result.motion=token;result.valid=true;
    auto& contact=result.contact;contact.native=f;contact.geometry=ctx;contact.body=wall.body;
    contact.point=wall.point;contact.normal=wall.query_normal;contact.approach_velocity=velocity;
    contact.identity=++contact_identity;contact.sampled_at=wall.queried_at;
    contact.motion_query=contact.static_world=true;
    motion_wall_near=true;candidate=result;note("published");
}
void publish_geometry(const SurfaceGeometryNativeApi& supplied_api,const SurfaceGeometryContext& ctx,
        const NativeInputFrame& f,SurfaceGeometryVector root,const SurfaceGeometrySample& ground,
        std::span<const SurfaceGeometryVector> verified_support_offsets) noexcept {
    Raw source{};NativeInputFrame origin{};std::uint64_t identity{};
    {
        std::lock_guard lock(mutex);candidate={};
        if(!permitted || !takeoff || !flight(raw_frame,f)) {
            diagnose(1,0,"geometry_admission",raw,f,GetTickCount64(),contact_identity,
                (permitted?1ull:0ull)|(takeoff?2ull:0ull)|(flight(raw_frame,f)?4ull:0ull));return;
        }
        source=raw;origin=raw_frame;identity=contact_identity;
    }
    // Map collision owners are native world objects, not necessarily ECS
    // entities. Opt in only here, after real airborne collision retention.
    auto api=supplied_api;
    api.static_world_owner=[](void*,const SurfaceGeometryBody& shape,SurfaceGeometryWorldOwner& owner) noexcept {
        return native_wall_contact::static_world_owner(shape,owner);
    };
    api.local_component_owner=[](void*,const SurfaceGeometryContext& context,
            const SurfaceGeometryBody& shape,SurfaceGeometryWorldOwner& owner) noexcept {
        return native_wall_contact::local_component_owner(shape,context.owner[1],owner);
    };
    const auto geometry=[&](unsigned stage,const char* reason,std::uint64_t now,
            std::uint64_t flags=0,float value=0,float extra=0) {
        diagnose(1,stage,reason,source,f,now,identity,flags,value,extra);
    };
    if(verified_support_offsets.empty() || verified_support_offsets.size()>32) {
        geometry(15,"anchor_support_unavailable",GetTickCount64());return;
    }
    if(!api.now || !api.current){geometry(1,"geometry_api",GetTickCount64());return;}
    auto now=api.now(api.user);
    if(!source.valid || !identity || !fresh(f,now) || source.owner!=skater(f.owner) ||
       (source.state!=200 && source.state!=201) || now<source.sampled_at ||
       now-source.sampled_at>InputTiming::native_sample_lease_ms || !ctx.fresh(now)) {
        geometry(2,"geometry_provenance",now,(source.valid?1ull:0ull)|(identity?2ull:0ull)|
            (fresh(f,now)?4ull:0ull)|(source.owner==skater(f.owner)?8ull:0ull)|
            ((source.state==200||source.state==201)?16ull:0ull)|(ctx.fresh(now)?32ull:0ull));return;
    }
    auto clearance_ground=ground;
    const bool ground_reused=clearance_ground.fresh_for(ctx,now) &&
        revalidate_surface_geometry(api,ctx,clearance_ground);
    if(!ground_reused) {
        SurfaceGeometryTrace trace;
        clearance_ground=query_surface_geometry(api,ctx,wallplant_clearance_request(root),&trace);
        if(!clearance_ground.valid)diagnose_query("clearance",trace,source,f,identity);
    }
    // A fallback stamps its own query time after the initial admission check.
    // Validate at the actual current clock, not against an earlier millisecond
    // which would misclassify a successful fresh query as a future observation.
    now=api.now(api.user);
    if(!clearance_ground.fresh_for(ctx,now)) {
        geometry(3,"ground_freshness",now,(clearance_ground.valid?1ull:0ull)|(ground_reused?2ull:0ull)|
            (clearance_ground.context.native.fresh(now)?4ull:0ull)|
            (clearance_ground.context.native.generations==ctx.native.generations?8ull:0ull)|
            (clearance_ground.context.native.air_episode()==ctx.native.air_episode()?16ull:0ull)|
            (now>=clearance_ground.queried_at&&now-clearance_ground.queried_at<=InputTiming::native_sample_lease_ms?32ull:0ull));return;
    }
    if(!revalidate_surface_geometry(api,ctx,clearance_ground)){geometry(4,"ground_current",now);return;}
    const float clearance=root[1]-clearance_ground.point[1];
    if(!surface_geometry_detail::finite(root) || !std::isfinite(clearance) ||
       clearance<WallplantParameters::reference_prototype().minimum_height){geometry(5,"ground_clearance",now,0,clearance,root[1]);return;}
    for(std::size_t i=0;i<source.count;++i) {
        const auto& hit=source.contacts[i];
        if(!raw_wall(hit) || hit.other_entity==f.owner.entity || hit.shape.world!=ctx.world) {
            geometry(6,"hit_identity",now,(raw_wall(hit)?1ull:0ull)|
                (hit.other_entity!=f.owner.entity?2ull:0ull)|(hit.shape.world==ctx.world?4ull:0ull));continue;
        }
        if(!native_wall_contact::current(hit,ctx.world)){geometry(7,"hit_current",now);continue;}
        const float approach=-(source.velocity[0]*hit.normal[0]+source.velocity[2]*hit.normal[2]);
        const float speed=std::hypot(source.velocity[0],source.velocity[2]);
        if(!(speed>0) || approach/speed<WallplantParameters::reference_prototype().minimum_approach_sine) {
            geometry(8,"approach",now,0,approach,speed);continue;
        }
        const SurfaceGeometryBody shape{hit.shape.world,hit.shape.index,hit.shape.generation};
        SurfaceGeometryTrace trace;
        const auto wall=query_wall_geometry(api,ctx,shape,hit.point,hit.normal,source.velocity,source.seconds,&trace);
        now=api.now(api.user);
        if(!wall.valid)diagnose_query("wall",trace,source,f,identity);
        if(!wall.valid){geometry(9,"broad_wall",now);continue;}
        SurfaceGeometryTrace anchor_trace;
        // The callback's first support is the revalidated native board part0.
        // Use the corroborated wall plane, not the solver's displaced contact.
        const auto anchor=query_wallplant_anchor(api,ctx,shape,wall.point,wall.query_normal,root,
            verified_support_offsets.front(),verified_support_offsets,&anchor_trace);
        diagnose_query("anchor",anchor_trace,source,f,identity);
        if(!anchor.valid) {
            geometry(16,"anchor_clearance",api.now(api.user));continue;
        }
        if(!native_wall_contact::current(hit,ctx.world)){geometry(10,"hit_current_after_query",now);continue;}
        if(!api.current(api.user,ctx)){geometry(11,"world_current_after_query",now);continue;}
        now=api.now(api.user);
        // Native queries/revalidation may advance time. Preserve every original
        // timestamp and reject expired contact/frame/geometry at publication.
        if(!fresh(f,now) || now<source.sampled_at ||
           now-source.sampled_at>InputTiming::native_sample_lease_ms ||
           !clearance_ground.fresh_for(ctx,now) || !wall.fresh_for(ctx,now)) {
            geometry(14,"publication_freshness",now);continue;
        }
        Candidate result{};result.hit=hit;result.wall=wall;result.ground=clearance_ground;result.root=root;
        result.anchor=anchor;
        result.clearance=clearance;result.published_at=now;result.valid=true;
        auto& c=result.contact;c.native=origin;c.geometry=ctx;c.body=shape;c.point=wall.point;
        c.normal=hit.normal;c.approach_velocity=source.velocity;c.identity=identity;
        c.sampled_at=source.sampled_at;c.collision=c.static_world=true;
        std::lock_guard lock(mutex);
        if(permitted && takeoff && contact_identity==identity && flight(observed,f))candidate=result;
        geometry(candidate.valid?12u:13u,candidate.valid?"geometry_published":"geometry_commit",now,
            (permitted?1ull:0ull)|(takeoff?2ull:0ull)|(contact_identity==identity?4ull:0ull)|
            (flight(observed,f)?8ull:0ull),clearance);
        return;
    }
}
InputSurfaceState surface(std::uint64_t now,const NativeInputFrame& f) noexcept {
    std::lock_guard lock(mutex);
    const bool eligible=ready(now,f);
    // Pure copies of the existing gates: no extra native identity queries.
    const std::uint64_t flags=(permitted?1ull:0ull)|2ull|(takeoff?4ull:0ull)|
        (candidate.valid?8ull:0ull)|(!pending.sequence?16ull:0ull)|(!in_flight?32ull:0ull)|
        (fresh(f,now)?64ull:0ull)|(flight(candidate.contact.native,f)?128ull:0ull)|
        (flight(observed,f)?256ull:0ull)|
        ((now>=candidate.published_at&&now-candidate.published_at<=InputTiming::native_sample_lease_ms)?512ull:0ull)|
        ((now>=candidate.contact.sampled_at&&now-candidate.contact.sampled_at<=InputTiming::native_sample_lease_ms)?1024ull:0ull)|
        ((now>=candidate.wall.queried_at&&now-candidate.wall.queried_at<=InputTiming::native_sample_lease_ms)?2048ull:0ull)|
        ((now>=candidate.ground.queried_at&&now-candidate.ground.queried_at<=InputTiming::native_sample_lease_ms)?4096ull:0ull)|
        ((!last_used_contact||(candidate.contact.identity!=last_used_contact&&separated&&
           now>=last_success_at&&now-last_success_at>=WallplantParameters::reference_prototype().repeat_ms))?8192ull:0ull);
    // Stages 0..13 identify the first missing flag above; 14 means the final
    // native target revalidation failed; 15 means all existing gates passed.
    unsigned gate=0;
    while(gate<14 && (flags&(std::uint64_t{1}<<gate)))++gate;
    diagnose(3,eligible?15u:gate,eligible?"surface_ready":"surface_rejected",raw,f,now,contact_identity,flags);
    if(!eligible)return {};
    return {candidate.contact.identity,f.physics_step,true,true,false,false,0,
        {f.owner_generation,f.contact_generation,f.action_generation}};
}
InputDisposition request(const InputRequest& request,std::uint64_t now,const NativeInputFrame& f) noexcept {
    std::lock_guard lock(mutex);
    const auto disposition=[&](unsigned stage,const char* reason) {
        diagnose(4,stage,reason,raw,f,now,contact_identity,0,0,0,request.input_sequence,request.physical_pressed_at);
    };
    if(request.action!=InputAction::wall_command || request.variant!=1 || !request.input_sequence ||
       request.input_sequence<=last_handled_input){disposition(0,"request_identity");return InputDisposition::cancelled;}
    last_handled_input=request.input_sequence;
    if(!ready(now,f)){disposition(1,"request_not_ready");return InputDisposition::cancelled;}
    if(request.surface_generation!=candidate.contact.identity ||
       request.generations!=InputGenerations{f.owner_generation,f.contact_generation,f.action_generation} ||
       request.air_episode!=InputAirEpisode{f.airborne_episode,f.air_departure} ||
       now<request.physical_pressed_at || now-request.physical_pressed_at>InputTiming::native_sample_lease_ms)
        {disposition(2,"request_provenance");return InputDisposition::cancelled;}
    pending={context(f),request.input_sequence,request.physical_pressed_at,true};
    pending_writer_input.store(pending.sequence,std::memory_order_release);
    disposition(3,"pending_accepted");
    return InputDisposition::started;
}
WallplantCommand consume(std::uint64_t now,const NativeInputFrame& f,SurfaceGeometryVector velocity,
        std::uint64_t expected_input,const WallplantReconstructionProof* reconstruction,
        const WallplantCollisionResponseProof* collision,SurfaceGeometryVector forward) noexcept {
    std::lock_guard lock(mutex);
    if(!pending.sequence)return {};
    // A selector handoff is valid only before another original physics
    // observation. Do not consume a replacement input or renew its AIR frame.
    if(expected_input && (pending.sequence!=expected_input || !wallplant_same_observation(f,observed)))return {};
    const auto press=pending;pending={};
    pending_writer_input.store(0,std::memory_order_release);
    const auto consumption=[&](unsigned stage,const char* reason) {
        diagnose(5,stage,reason,raw,f,now,contact_identity,0,0,0,press.sequence,press.pressed_at);
    };
    if(!ready(now,f)){consumption(0,"consume_not_ready");return {};}
    if(collision && (reconstruction || collision->raw!=raw.serial || collision->sampled_at!=raw.sampled_at ||
       !native_wall_contact::collision_current(collision->raw,skater(f.owner)))) {
        consumption(3,"collision_scope_changed");return {};
    }
    auto current_frame=frame(now,f,velocity);
    WallplantPolicyDecision decision{};
    if(external_owner.load(std::memory_order_relaxed)) {
        // Coefficients came from the owned request. Recompute from the actual
        // pre-write body velocity, never a client-supplied target or old solver response.
        const auto response=body_motion::horizontal_response(external_response,candidate.contact.normal,
            candidate.contact.approach_velocity,velocity,external_touched);
        if(response && !reconstruction && !collision) {
            in_flight={};in_flight.native=f;in_flight.geometry=candidate.contact.geometry;
            in_flight.body=candidate.contact.body;in_flight.point=candidate.contact.point;
            in_flight.normal=response.normal;in_flight.contact_normal=candidate.contact.normal;
            in_flight.before=velocity;in_flight.after=response.velocity;in_flight.incoming=candidate.contact.approach_velocity;
            in_flight.reflected=response.reflected;in_flight.hold_forward=planted_facing(forward,response.direction);
            in_flight.contact=candidate.contact.identity;in_flight.input_sequence=press.sequence;
            in_flight.issued_at=now;in_flight.hold_duration_ms=external_hold_ms;
            in_flight.motion.ready=in_flight.motion.vertical=in_flight.motion.horizontal=true;
            in_flight.motion.velocity_y=response.velocity[1];
            in_flight.motion.delta_x=response.velocity[0]-velocity[0];in_flight.motion.delta_z=response.velocity[2]-velocity[2];
            decision.reason="prepared_response";
        } else {in_flight={};decision.reason="prepared_response_refused";}
    } else in_flight=policy.step(current_frame,candidate.contact,press,reconstruction,&decision,collision);
    if(in_flight) {
        in_flight.anchor=candidate.anchor.target;
        in_flight.anchor_verified=candidate.anchor.valid;
        if(!in_flight.anchor_verified)in_flight={};
    }
    diagnose(5,in_flight?2u:1u,decision.reason,raw,f,now,contact_identity,
        (decision.reconstruction?1u:0u)|(decision.collision_response?2u:0u),
        decision.current_normal,decision.target_normal,press.sequence,press.pressed_at);
    return in_flight;
}
bool current(const WallplantCommand& command,std::uint64_t now,const NativeInputFrame& f,SurfaceGeometryVector velocity) noexcept {
    std::lock_guard lock(mutex);
    return permitted && candidate.valid && same_command(command,in_flight,true) &&
        flight(command.native,f) && fresh(f,now) &&
        candidate_current() &&
        (external_owner.load(std::memory_order_relaxed)?
            (command.before==velocity && wallplant_same_observation(command.native,f)):
            policy.current(command,frame(now,f,velocity),candidate.contact));
}
void completed(const WallplantCommand& command,bool applied) noexcept {
    std::lock_guard lock(mutex);
    if(!command || !in_flight || command.input_sequence!=in_flight.input_sequence)return;
    in_flight={};
    // Legacy failure retirement only. Success requires the owned hold/release
    // transaction; a writer cannot bypass that phase by reporting completion.
    (void)applied;
}
bool begin_hold(const WallplantCommand& command,std::uint64_t& now) noexcept {
    std::lock_guard lock(mutex);
    now=GetTickCount64();
    if(!permitted || hold.active() || !command || !in_flight || !candidate.valid ||
       !command.anchor_verified || !surface_geometry_detail::finite(command.anchor) ||
       !same_command(command,in_flight,true) ||
       !candidate_current() || !hold.begin(command,now))return false;
    held_hit=candidate.hit;held_wall=candidate.wall;held_motion=candidate.contact.motion_query;in_flight={};
    if(external_owner.load(std::memory_order_relaxed))external_started=now;
    hold_play=external_owner.load(std::memory_order_relaxed)?WallplantCommand{}:command;hold_play_started=now;
    combo_bridge.cancel();last_used_contact=command.contact;last_success_at=now;
    grind_exclusion=command;grind_exclusion_started=now;
    separated=false;animation_ready=false;return true;
}
bool hold_current(const WallplantCommand& command,std::uint64_t& now,const NativeInputFrame& live,bool* stale_query) noexcept {
    std::lock_guard lock(mutex);
    now=GetTickCount64();
    if(stale_query)*stale_query=false;
    if(!hold.active() || !same_command(command,hold.command(),true))return false;
    const bool contact_current=permitted && held_current(command);
    if(contact_current) {
        if(hold.stale_query(live,now)) {
            if(stale_query)*stale_query=true;
            return false;
        }
        if(hold.observe(live,now))return true;
    }
    hold_rejected(command,live,now,!permitted?"not_permitted":!contact_current?"contact_changed":hold.reason());
    hold_stop=command;hold.cancel("hold_invalid");hold_play={};held_hit={};return false;
}
void finish_hold(const WallplantCommand& command,bool released,std::uint64_t now) noexcept {
    std::lock_guard lock(mutex);
    now=GetTickCount64();
    if(!hold.active() || !same_command(command,hold.command(),true))return;
    if(external_owner.load(std::memory_order_relaxed))external_finished=now;
    // The caller's hold was current when it wrote the bounce. The clock has moved on since, and a
    // bounce that happened keeps its name and points (AC331 pack3 lost them by 1 ms).
    released=released && hold.elapsed(now);
    if(released){receipt=hold.command();combo_bridge=hold;(void)combo_bridge.release_bridge(now);}
    hold_stop=hold.command();hold.cancel(released?"released":"cancelled");hold_play={};held_hit={};
    if(!released)return;
    logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE WALLPLANT REBOUND: occurrence={} contact={} owner={} owner_generation={} episode={} departure={} step={} before={},{},{} after={},{},{} point={},{},{} normal={},{},{} applied=true native_scoring_verified=false combo_continuity_verified=false animation_verified=false.",
        command.input_sequence,command.contact,command.native.owner.core,command.native.owner_generation,
        command.native.airborne_episode,command.native.air_departure,command.native.physics_step,
        command.before[0],command.before[1],command.before[2],command.after[0],command.after[1],command.after[2],
        command.point[0],command.point[1],command.point[2],command.normal[0],command.normal[1],command.normal[2]);
}
WallplantCommand held_command() noexcept {std::lock_guard lock(mutex);return hold.command();}
std::uint64_t hold_started_at() noexcept {std::lock_guard lock(mutex);return hold.started_at();}
bool preserves_combo(const NativeInputFrame& frame,std::uint64_t now) noexcept {
    std::lock_guard lock(mutex);
    now=GetTickCount64();
    auto proof=hold.active()?hold:combo_bridge;
    return permitted && proof.active() && proof.observe(frame,now) && frame.state==100 && !frame.airborne;
}
bool excludes_grind(const NativeInputFrame& frame,std::uint64_t now) noexcept {
    std::lock_guard lock(mutex);
    return permitted && grind_exclusion && frame.valid && frame.owner==grind_exclusion.native.owner &&
        frame.owner_generation==grind_exclusion.native.owner_generation && now>=grind_exclusion_started &&
        now-grind_exclusion_started<200;
}
WallplantCommand latest_completed() noexcept {std::lock_guard lock(mutex);return receipt;}
GeometryProbe geometry_probe() noexcept {
    if(!retained_contact_hint.load(std::memory_order_acquire))return {};
    std::lock_guard lock(mutex);
    if(!permitted || !takeoff || !contact_active || !raw.valid || !contact_identity || !fresh(raw_frame,GetTickCount64()))return {};
    return {contact_identity,raw.serial,raw_frame};
}
bool geometry_probe_current(const GeometryProbe& probe,const NativeInputFrame& frame) noexcept {
    std::lock_guard lock(mutex);
    const auto now=GetTickCount64();
    return permitted && takeoff && contact_active && raw.valid && probe.contact==contact_identity &&
        probe.raw==raw.serial && wallplant_same_observation(probe.native,raw_frame) &&
        fresh(raw_frame,now) && fresh(frame,now) && flight(raw_frame,frame);
}
void geometry_event(const GeometryProbe& probe,unsigned stage,const char* reason) noexcept {
    if(!probe.contact || !probe.raw || stage>=64)return;
    try {
        Raw source{};NativeInputFrame frame{};
        {
            std::lock_guard lock(mutex);
            if(probe.contact!=contact_identity || probe.raw!=raw.serial || !raw.valid)return;
            source=raw;frame=raw_frame;
        }
        std::lock_guard lock(diagnostic_mutex);
        if(prepublish_count>=128)return;
        if(prepublish_seen.contact!=probe.contact)prepublish_seen={probe.contact,0};
        const auto bit=std::uint64_t{1}<<stage;
        if(prepublish_seen.stages&bit)return;
        prepublish_seen.stages|=bit;++prepublish_count;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALLPLANT PREPUBLISH: ms={} stage={} reason={} contact={} raw={} source={} source_serial={} raw_ms={} frame_ms={} step={} state={} owner_generation={}.",
            GetTickCount64(),stage,reason,probe.contact,probe.raw,static_cast<unsigned>(source.source),
            source.source_serial,source.sampled_at,frame.sampled_at,frame.physics_step,frame.state,frame.owner_generation);
    } catch(...) {}
}
WriterProbe writer_probe() noexcept {
    if(!pending_writer_input.load(std::memory_order_acquire))return {};
    std::lock_guard lock(mutex);
    return {pending.sequence,candidate.contact.identity,candidate.motion?0:raw.serial,observed,candidate.motion};
}
WriterProbe retained_writer_probe() noexcept {
    if(!retained_contact_hint.load(std::memory_order_acquire))return {};
    std::lock_guard lock(mutex);
    if(!permitted || !takeoff || !contact_active || !raw.valid || !contact_identity || !fresh(raw_frame,GetTickCount64()))return {};
    return {pending.sequence,contact_identity,raw.serial,raw_frame};
}
void retained_writer_event(const WriterProbe& probe,unsigned stage,const char* reason,
        std::uint32_t state,bool state_known,std::uintptr_t core) noexcept {
    if(!probe.contact || !probe.raw || core!=probe.native.owner.core || stage>=64)return;
    const auto now=GetTickCount64();
    const auto pending_now=pending_writer_input.load(std::memory_order_acquire);
    try {
        std::lock_guard lock(diagnostic_mutex);
        if(retained_writer_count>=128)return;
        if(retained_writer_seen.contact!=probe.contact)retained_writer_seen={probe.contact,0};
        const auto bit=std::uint64_t{1}<<stage;
        if(retained_writer_seen.stages&bit)return;
        retained_writer_seen.stages|=bit;
        retained_writer_rows[retained_writer_count++]={probe,now,pending_now,core,stage,reason,state,state_known};
        retained_writer_queued.store(true,std::memory_order_release);
    } catch(...) {}
}
void writer_event(const WriterProbe& probe,unsigned stage,const char* reason,
        std::uint32_t state,bool state_known,std::uintptr_t core) noexcept {
    if(!probe.input || core!=probe.native.owner.core || stage>=64)return;
    try {
        std::lock_guard lock(diagnostic_mutex);
        if(writer_diagnostic_count>=96)return;
        if(writer_seen.contact!=probe.input)writer_seen={probe.input,0};
        const auto bit=std::uint64_t{1}<<stage;
        if(writer_seen.stages&bit)return;
        writer_seen.stages|=bit;++writer_diagnostic_count;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALLPLANT WRITER: ms={} stage={} reason={} input={} contact={} raw={} callback_core={} owner={} owner_generation={} step={} frame_ms={} frame_state={} state_known={} state={}.",
            GetTickCount64(),stage,reason,probe.input,probe.contact,probe.raw,core,probe.native.owner.core,
            probe.native.owner_generation,probe.native.physics_step,probe.native.sampled_at,probe.native.state,state_known,state);
    } catch(...) {}
}
}
#else
// A build with the experimental feature disabled has no contact hooks or input ownership,
// geometry queries or rebound transactions. Enabling requires a new exact-source build.
namespace dingosdk::arcade_mode::wallplant_runtime {
bool external_active() noexcept {return false;}
bool external_input(control_program::PreparedMotionRequest&) noexcept {return false;}
std::uint64_t adopt_prepared(const prepared_contact_motion::Prepared&,const prepared_contact_motion::Request&) noexcept {return 0;}
void observe_external(const NativeInputFrame&) noexcept {}
void cancel_external() noexcept {}
void tick(std::uintptr_t, bool) noexcept {}
void observe_physics(const NativeInputFrame&) noexcept {}
void motion_diagnostic(const MotionDiagnostic&) noexcept {}
std::uint64_t begin_motion(const NativeInputFrame&,std::uint64_t) noexcept { return 0; }
bool motion_current(std::uint64_t,const NativeInputFrame&) noexcept { return false; }
void end_motion(std::uint64_t) noexcept {}
void publish_motion_geometry(std::uint64_t,const SurfaceGeometryNativeApi&,const SurfaceGeometryContext&,
    const NativeInputFrame&,SurfaceGeometryVector,SurfaceGeometryVector,SurfaceGeometryVector,
    const SurfaceGeometrySample&,std::span<const SurfaceGeometryVector>,MotionDiagnostic*) noexcept {}
bool retain_collision_before_response(const NativeInputFrame&,std::uint64_t) noexcept { return false; }
bool begin_hold(const WallplantCommand&,std::uint64_t&) noexcept { return false; }
bool hold_current(const WallplantCommand&,std::uint64_t&,const NativeInputFrame&,bool* stale) noexcept {
    if(stale)*stale=false;
    return false;
}
void finish_hold(const WallplantCommand&,bool,std::uint64_t) noexcept {}
WallplantCommand held_command() noexcept { return {}; }
std::uint64_t hold_started_at() noexcept { return 0; }
bool preserves_combo(const NativeInputFrame&,std::uint64_t) noexcept { return false; }
bool excludes_grind(const NativeInputFrame&,std::uint64_t) noexcept { return false; }
WriterProbe writer_probe() noexcept { return {}; }
WriterProbe retained_writer_probe() noexcept { return {}; }
void retained_writer_event(const WriterProbe&,unsigned,const char*,std::uint32_t,bool,std::uintptr_t) noexcept {}
void writer_event(const WriterProbe&,unsigned,const char*,std::uint32_t,bool,std::uintptr_t) noexcept {}
GeometryProbe geometry_probe() noexcept { return {}; }
bool geometry_probe_current(const GeometryProbe&,const NativeInputFrame&) noexcept { return false; }
void geometry_event(const GeometryProbe&,unsigned,const char*) noexcept {}

void publish_geometry(const SurfaceGeometryNativeApi&, const SurfaceGeometryContext&,
    const NativeInputFrame&, SurfaceGeometryVector, const SurfaceGeometrySample&, std::span<const SurfaceGeometryVector>) noexcept {}
InputSurfaceState surface(std::uint64_t, const NativeInputFrame&) noexcept { return {}; }
InputDisposition request(const InputRequest&, std::uint64_t, const NativeInputFrame&) noexcept {
    return InputDisposition::unsupported;
}
WallplantCommand consume(std::uint64_t, const NativeInputFrame&, SurfaceGeometryVector,
    std::uint64_t,const WallplantReconstructionProof*,const WallplantCollisionResponseProof*,SurfaceGeometryVector) noexcept { return {}; }
bool current(const WallplantCommand&, std::uint64_t, const NativeInputFrame&, SurfaceGeometryVector) noexcept { return false; }
void completed(const WallplantCommand&, bool) noexcept {}
WallplantCommand latest_completed() noexcept { return {}; }
void interrupt_animation() noexcept {}
void cancel() noexcept {}
}
#endif

namespace dingosdk::prepared_contact_motion {
Receipt receipt(const control_program::Binding& binding,std::uint64_t sequence) noexcept {
#if defined(DINGOSDK_ARCADE_WALLPLANTS)
    namespace runtime=arcade_mode::wallplant_runtime;
    std::lock_guard lock(runtime::mutex);
    if(!runtime::external_owner.load(std::memory_order_relaxed) ||
       binding!=runtime::external_binding || !sequence || sequence!=runtime::external_last_input)return {};
    const auto held=runtime::hold.command();
    const auto command=held?held:runtime::receipt;
    const auto state=held?Receipt::State::holding:
        (runtime::receipt && runtime::receipt.input_sequence==sequence)?Receipt::State::released:Receipt::State::cancelled;
    return {state,sequence,command.contact,runtime::external_started,runtime::external_finished,
        command.native,command.point,command.normal,command.anchor,
        command && runtime::external_started?runtime::external_started+command.hold_duration_ms:0};
#else
    (void)binding;(void)sequence;return {};
#endif
}
void cancel(const control_program::Binding& binding) noexcept {
#if defined(DINGOSDK_ARCADE_WALLPLANTS)
    namespace runtime=arcade_mode::wallplant_runtime;
    std::lock_guard lock(runtime::mutex);
    if(runtime::external_owner.load(std::memory_order_relaxed) && binding==runtime::external_binding)
        runtime::cancel_external_locked();
#else
    (void)binding;
#endif
}
}
