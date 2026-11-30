#include "arcade_vert_runtime.h"
#include "arcade_native_wall_contact.h"
#include <mutex>
#include <cstring>
#if defined(DINGOSDK_DEV_TOOLS)
#include "Engine/Core/Log/logging.h"
#endif
namespace dingosdk::arcade_mode::vert_runtime {
namespace {
// Controller state is short-lived and never calls back into input ownership.
// Query scopes and their input-context validation stay outside this mutex.
// Contention cannot revoke flight/trigger authority or enable ground fallback.
std::mutex mutex;
VertAirController controller;
VertPatch support;
NativeInputFrame support_frame;
// Discovery can span client callbacks; motion and clearance never do. Keep only
// the next fan position, scoped to the original consumed trigger. No geometry,
// trajectory, native authority or extended input lifetime is cached here.
std::uint64_t query_serial{};
unsigned destination_cursor{};
}
void cancel() noexcept {std::lock_guard lock(mutex);controller.reset();support={};support_frame={};destination_cursor=0;++query_serial;}
TriggerDecision qualify(void*,const TriggerPress& press,const InputNativeContext& current,std::uint64_t now) noexcept {
    // Contention is not evidence of ordinary ground. All query callbacks that
    // acquire input ownership run outside this mutex; locked owner validation
    // uses bounded memory reads only. Observe the completed controller proof
    // before allowing the shared dispatcher to fall through to ground controls.
    std::lock_guard lock(mutex);
    const auto decision=qualify_vert_trigger(controller,press,current,now);
#if defined(DINGOSDK_DEV_TOOLS)
    // Record only decision changes for a claimed landing edge. Input delivery
    // alone cannot distinguish pending physical support from cancellation.
    static std::uint64_t last_sequence{},last_owner{};
    static unsigned last_decision{};
    const unsigned state=static_cast<unsigned>(decision.owner)*2+(decision.ready?1u:0u);
    if(press.owner==TriggerOwner::landing_revert &&
       (last_sequence!=press.press.sequence || last_owner!=press.native.generations.owner || last_decision!=state)) {
        last_sequence=press.press.sequence;last_owner=press.native.generations.owner;last_decision=state;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE VERT TRIGGER: ms={} sequence={} owner={} ready={} deadline={} origin_step={} current_step={} physical_step={} origin_ms={} current_ms={} physical_ms={} contacts={} physical_contact={}.",
            now,press.press.sequence,static_cast<unsigned>(decision.owner),decision.ready,decision.deadline,
            press.native.physics_step,current.physics_step,controller.observation().native.physics_step,
            press.native.sampled_at,current.sampled_at,controller.observation().native.sampled_at,
            current.contacts,controller.landing().contact().valid);
    }
#endif
    return decision;
}
InputSurfaceState surface(std::uint64_t now,const NativeInputFrame& frame,InputSurfaceState other) noexcept {
    std::lock_guard lock(mutex);
    if(!controller.eligible(frame,now))return other;
    other.fresh=other.can_transfer=true;other.transfer_buttons=0;
    other.generation=frame.airborne_episode;other.physics_step=frame.physics_step;
    other.generations=InputNativeContext::from_frame(frame).generations;
    other.can_plant=other.can_push=false;return other;
}
InputDisposition request(const InputRequest& input,std::uint64_t now,const NativeInputFrame& frame) noexcept {
    std::lock_guard lock(mutex);
    if(input.action!=InputAction::transfer_command || input.context!=InputContext::air ||
       input.air_episode!=InputNativeContext::from_frame(frame).air_episode() ||
       input.generations.owner!=frame.owner_generation || input.first_input_at!=input.physical_pressed_at)
        return InputDisposition::cancelled;
    auto direction=controller.direction();
    if(input.direction>=1 && input.direction<=9) {
        const int lateral=(input.direction-1)%3-1;
        const int longitudinal=(input.direction-1)/3-1;
        const auto right=vert_math::cross(direction,{0,1,0});
        direction=vert_math::add(vert_math::scale(direction,longitudinal<0?.5f:1.f),
            vert_math::scale(right,static_cast<float>(lateral)*.65f));
    }
    if(!controller.request(frame,now,input.physical_pressed_at,input.input_sequence,direction))return InputDisposition::cancelled;
    destination_cursor=0;++query_serial;
    return InputDisposition::started;
}
bool submitted_native_level_out(const NativeInputFrame& frame,std::uint64_t now,const VertPlan& plan) noexcept {
    std::lock_guard lock(mutex);
    return controller.submitted_native_level_out(frame,now,plan);
}
SurfaceGeometryVector alignment(const NativeInputFrame& frame,std::uint64_t now) noexcept {
    std::lock_guard lock(mutex);
    return controller.alignment(frame,now);
}
Motion step(VertObservation observation,std::uint64_t now,const NativeInputOwner& physical_owner,
        const char* frame_reason,const NativeInputCorrelation* correlation,const NativeRequestSample* live) noexcept {
    std::lock_guard lock(mutex);
    const auto& frame=observation.native;
    if(!frame.valid) {
        [[maybe_unused]] const auto before=controller.phase();
        [[maybe_unused]] const auto previous=controller.observation().native;
#if defined(DINGOSDK_DEV_TOOLS)
        const auto retained=controller.publication_frame();
        const auto retained_live=controller.publication_sample();
#endif
        [[maybe_unused]] const bool had_landing=controller.landing().takeoff().valid;
        const char* gap_rejection="not_correlation";
        if(!controller.landing_contact_pending() && frame_reason &&
           std::strcmp(frame_reason,"frame_correlation")==0 && correlation && live &&
           controller.observe_landing_publication(observation,*correlation,*live,physical_owner,now)) {
#if defined(DINGOSDK_DEV_TOOLS)
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE VERT GROUND PUBLICATION: ms={} original_ms={} step={} previous_ms={} first_support_ms={} input_authority=false.",
                now,correlation->observed.sampled_at,correlation->observed.physics_step,previous.sampled_at,
                controller.landing().support_publication_at());
#endif
            controller.unavailable(now,physical_owner,observation.enabled,observation.contested);
            return {{},false,false,controller.preserves_native()};
        }
        if(frame_reason && std::strcmp(frame_reason,"frame_correlation")==0 && correlation && live &&
           controller.observe_ramp_publication(observation,*correlation,*live,physical_owner,now)) {
#if defined(DINGOSDK_DEV_TOOLS)
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE VERT RAMP CONTACT: ms={} original_ms={} step={} previous_ms={} original_contacts={} live_contacts={} normal={},{},{} input_authority=false.",
                now,correlation->observed.sampled_at,correlation->observed.physics_step,previous.sampled_at,
                correlation->observed.contacts,live->words[1]&0xc000u,
                observation.native_ramp.normal[0],observation.native_ramp.normal[1],observation.native_ramp.normal[2]);
#endif
            return {{},false,false,true};
        }
        const bool transition=frame_reason && std::strcmp(frame_reason,"frame_correlation")==0 &&
            correlation && live && controller.publication_gap(*correlation,*live,physical_owner,now,&gap_rejection);
        if(transition && controller.observe_landing_publication(observation,*correlation,*live,physical_owner,now)) {
#if defined(DINGOSDK_DEV_TOOLS)
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE VERT LANDING SUPPORT: ms={} original_ms={} step={} first_support_ms={} original_contacts={} live_contacts={} input_authority=false.",
                now,correlation->observed.sampled_at,correlation->observed.physics_step,
                controller.landing().support_publication_at(),correlation->observed.contacts,live->words[1]&0xc000u);
#endif
        }
        if(transition || (frame_reason && std::strcmp(frame_reason,"frame_lock_busy")==0))
            controller.unavailable(now,physical_owner,observation.enabled,observation.contested);
        else controller.observe(observation);
#if defined(DINGOSDK_DEV_TOOLS)
        static std::uint64_t last_unavailable{};
        const bool lost_history=(before!=controller.phase() && before!=VertPhase::idle && before!=VertPhase::cancelled) ||
            (had_landing && !controller.landing().takeoff().valid);
        if(lost_history || now<last_unavailable || now-last_unavailable>=250) {
            last_unavailable=now;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE VERT UNAVAILABLE: reason={} before={} phase={} landing_pending={} previous_ms={} now={} supported={} up_y={} mismatch={} original_step={} original_ms={} original_state={} live_state={} original_mode={} live_mode={} original_contacts={} live_contacts={} original_stance={} live_stance={} previous_step={} previous_generation={} original_generation={} gap_rejection={}.",
                frame_reason?frame_reason:"unknown",static_cast<unsigned>(before),static_cast<unsigned>(controller.phase()),controller.landing_contact_pending(),
                previous.sampled_at,now,observation.supported,observation.up[1],
                correlation?correlation->mismatches:0,correlation?correlation->observed.physics_step:0,
                correlation?correlation->observed.sampled_at:0,correlation?correlation->observed.state:0,live?live->state:0,
                correlation?correlation->observed.mode:0,live?live->crouch_mode:0,
                correlation?correlation->observed.contacts:0,live?(live->words[1]&0xc000u):0,
                correlation?correlation->observed.stance_and_push:0,live?(live->words[0]&0x60u):0,
                previous.physics_step,previous.owner_generation,correlation?correlation->observed.owner_generation:0,
                transition?"retained":gap_rejection);
            if(lost_history && correlation && retained.valid) {
                const auto& original=correlation->observed;
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE VERT PUBLICATION: original_step={} previous_episode={} previous_departure={} retained_step={} retained_ms={} retained_state={} retained_episode={} retained_departure={} retained_actor={} expected_state={} expected_mode={} expected_contacts={} expected_stance={} original_episode={} original_departure={} original_start={} start_known={} original_actor={} original_flip={} flip_known={}.",
                    original.physics_step,previous.airborne_episode,previous.air_departure,
                    retained.physics_step,retained.sampled_at,retained.state,retained.airborne_episode,retained.air_departure,
                    retained.selection_object,retained_live.state,retained_live.crouch_mode,
                    retained_live.words[1]&0xc000u,retained_live.words[0]&0x60u,
                    original.airborne_episode,original.air_departure,original.airborne_started_at,original.airborne_started_known,
                    original.selection_object,original.flip_id,original.flip_known);
            }
        }
#endif
        // Withholding the ordinary Arcade air shaper is not motion authority.
        // Native gravity/collision continue during this bounded history gap.
        return {{},false,false,controller.preserves_native()};
    }
    if(support.valid && frame.valid && frame.owner==support_frame.owner &&
       frame.owner_generation==support_frame.owner_generation && !frame.airborne && !support_frame.airborne &&
       frame.sampled_at>=support_frame.sampled_at && frame.sampled_at-support_frame.sampled_at<=100 &&
       vert_math::length(vert_math::sub(observation.position,support.center().point))<2)
        if(std::any_of(support.samples.begin(),support.samples.end(),[&](const auto& sample) {
            return sample.body==observation.contacted_shape;
        }))observation.support=support;
    if(frame.airborne && controller.origin().valid) {
        for(const auto& contact:controller.origin().contacts) {
            SurfaceGeometryWorldOwner current{};
            if(!native_wall_contact::static_world_owner(contact.shape,current) || current!=contact.owner) {
                controller.cancel();break;
            }
        }
    }
    if(controller.phase()==VertPhase::released) {
        const auto& released=controller.released_plan();
        for(const auto& sample:released.destination.samples)if(released.destination.valid) {
            SurfaceGeometryWorldOwner current{};
            if(!native_wall_contact::static_world_owner(sample.body,current) || current!=sample.world_owner) {
                controller.cancel();break;
            }
        }
    }
    [[maybe_unused]] const auto before=controller.phase();
#if defined(DINGOSDK_DEV_TOOLS)
    const auto previous=controller.observation();
    const bool had_landing=controller.landing().takeoff().valid;
    const char* observation_rejection{};
    const char* motion_rejection{};
    controller.observe(observation,&observation_rejection);
    const auto after_observation=controller.phase();
    // Publication time describes the observation, not execution. Using it as
    // the clock lets an old query pass its 50ms deadline and backdates the
    // release receipt that the native handoff checks against this callback.
    auto plan=controller.consume(frame,now,observation.velocity,&motion_rejection);
    // Touchdown already withdrew flight into cancelled. Report loss of its
    // retained landing lineage too, instead of hiding that failure as idle.
    if((before!=VertPhase::idle && before!=VertPhase::cancelled && controller.phase()==VertPhase::cancelled) ||
       (had_landing && !controller.landing().takeoff().valid))
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE VERT CANCEL: before={} observed={} observation={} motion={} now={} step={} sampled={} previous_step={} previous_ms={} episode={} previous_episode={} departure={} previous_departure={} enabled={} contested={} state={} mode={} actor={} previous_actor={} position={},{},{} previous_position={},{},{} velocity={},{},{} previous_velocity={},{},{}.",
            static_cast<unsigned>(before),static_cast<unsigned>(after_observation),observation_rejection,motion_rejection,
            now,frame.physics_step,frame.sampled_at,previous.native.physics_step,previous.native.sampled_at,
            frame.airborne_episode,previous.native.airborne_episode,frame.air_departure,previous.native.air_departure,
            observation.enabled,observation.contested,frame.state,frame.mode,frame.selection_object,previous.native.selection_object,
            observation.position[0],observation.position[1],observation.position[2],previous.position[0],previous.position[1],previous.position[2],
            observation.velocity[0],observation.velocity[1],observation.velocity[2],previous.velocity[0],previous.velocity[1],previous.velocity[2]);
    else if(motion_rejection && std::strcmp(motion_rejection,"none")!=0)
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE VERT PLAN REJECT: reason={} step={} sampled={} phase={} native_flight_retained=true input_deadline_renewed=false.",
            motion_rejection,frame.physics_step,frame.sampled_at,static_cast<unsigned>(controller.phase()));
#else
    controller.observe(observation);
    auto plan=controller.consume(frame,now,observation.velocity);
#endif
    if(plan.destination.valid)for(const auto& sample:plan.destination.samples) {
        SurfaceGeometryWorldOwner current{};
        if(!native_wall_contact::static_world_owner(sample.body,current) || current!=sample.world_owner) {
            controller.cancel();plan={};break;
        }
    }
#if defined(DINGOSDK_DEV_TOOLS)
    if(before!=controller.phase() || plan || (!frame.airborne && observation.up[1]<.8f && frame.physics_step%6==0))logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE VERT: step={} episode={} phase={} action={} position={},{},{} velocity={},{},{} planned={},{},{} supported={} patch={} native_ramp={} normal={},{},{} mode={}.",
        frame.physics_step,frame.airborne_episode,static_cast<unsigned>(controller.phase()),static_cast<unsigned>(plan.action),
        observation.position[0],observation.position[1],observation.position[2],
        observation.velocity[0],observation.velocity[1],observation.velocity[2],
        plan.velocity[0],plan.velocity[1],plan.velocity[2],observation.supported,observation.support.valid,observation.native_ramp.valid,
        observation.ramp().normal[0],observation.ramp().normal[1],observation.ramp().normal[2],frame.mode);
#endif
    return {plan,controller.phase()==VertPhase::native_air || controller.phase()==VertPhase::requested ||
        controller.phase()==VertPhase::released || controller.phase()==VertPhase::native_owned,
        controller.phase()==VertPhase::released,controller.landing_contact_pending()};
}
void geometry(const SurfaceGeometryNativeApi& supplied,const SurfaceGeometryContext& context,
        const NativeInputFrame& frame,SurfaceGeometryVector board,SurfaceGeometryVector up) noexcept {
    auto api=supplied;
    api.static_world_owner=[](void*,const SurfaceGeometryBody& shape,SurfaceGeometryWorldOwner& owner) noexcept {
        return native_wall_contact::static_world_owner(shape,owner);
    };
    api.local_component_owner=[](void*,const SurfaceGeometryContext& ctx,const SurfaceGeometryBody& shape,
            SurfaceGeometryWorldOwner& owner) noexcept {
        return native_wall_contact::local_component_owner(shape,ctx.owner[1],owner);
    };
    if(!api.now || !api.current)return;
    if(!api.current(api.user,context)) {
#if defined(DINGOSDK_DEV_TOOLS)
        static std::uint64_t reported{};const auto failed_at=api.now(api.user);
        if(failed_at<reported || failed_at-reported>=250) {
            reported=failed_at;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE VERT QUERY REJECT: reason={}.",api.current_failure?api.current_failure(api.user):"unknown");
        }
#endif
        return;
    }
    const auto now=api.now(api.user);
    if(!frame.airborne) {
        // The board basis chooses probe orientation; the measured normal and
        // independently observed wheel contacts, not that basis, admit takeoff.
        SurfaceGeometryTrace trace;
        const auto patch=query_vert_patch(api,context,board,up,.9f,&trace);
#if defined(DINGOSDK_DEV_TOOLS)
        static std::uint64_t reported{};
        if(now<reported || now-reported>=250) {
            reported=now;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE VERT PATCH: step={} valid={} reason={} context={} ray={} hits={} up={},{},{} fraction={} expected={},{},{} self_position_reason={} self_position_known={} self_position={},{},{} self_residual={}.",
                frame.physics_step,patch.valid,trace.reason,trace.context_reason,trace.ray,trace.hits,up[0],up[1],up[2],
                trace.value,trace.point[0],trace.point[1],trace.point[2],trace.self_position_reason,trace.self_position_known,
                trace.self_position[0],trace.self_position[1],trace.self_position[2],trace.self_position_residual);
        }
#endif
        std::lock_guard lock(mutex);support=patch;support_frame=frame;return;
    }
    VertAirController snapshot;
    std::uint64_t serial{};
    unsigned first_destination{};
    {
        std::unique_lock lock(mutex,std::try_to_lock);
        if(!lock.owns_lock() || (!controller.pending(frame,now) && !controller.landing().flight(frame)))return;
        snapshot=controller;serial=query_serial;first_destination=destination_cursor;
    }
    using namespace vert_math;
    const auto observation=snapshot.observation();const auto direction=snapshot.direction();
    if(snapshot.landing().flight(frame) && observation.velocity[1]<-.1f) {
        // A short footprint query reserves touchdown input only. The original
        // physics callback must still observe actual wheel support to execute.
        SurfaceGeometryRequest probe;
        constexpr std::array<std::array<float,2>,5> offsets{{{0,0},{-.025f,0},{.025f,0},{0,-.025f},{0,.025f}}};
        for(std::size_t i=0;i<5;++i)probe.segments[i]={{board[0]+offsets[i][0],board[1]+.05f,board[2]+offsets[i][1]},
            {board[0]+offsets[i][0],board[1]-1.5f,board[2]+offsets[i][1]}};
        const auto hit=query_surface_geometry(api,context,probe);
        if(hit.valid) {
            const auto patch=query_vert_patch(api,context,hit.point,hit.query_normal,.5f);
            bool current=patch.valid && api.current(api.user,context);
            for(const auto& sample:patch.samples)if(current && !revalidate_surface_geometry(api,context,sample))current=false;
            if(current) {std::lock_guard lock(mutex);(void)controller.landing().approach(frame,patch);}
        }
    }
    if(!snapshot.pending(frame,now))return;
    const auto right=cross(direction,{0,1,0});const float gravity=snapshot.gravity();
    const auto save_cursor=[&](unsigned next) {
        const auto completed=api.now(api.user);
        if(!context.fresh(completed) || !api.current(api.user,context))return false;
        std::lock_guard lock(mutex);
        if(query_serial!=serial || !controller.pending(frame,completed))return false;
        destination_cursor=next;return true;
    };
    VertPlan selected;
    if(gravity>0) {
        // A fixed travel-relative fan and fixed flight times provide stable
        // selection without depending on allocation order or a map's axes.
        constexpr std::array<float,5> angles{0,-.4f,.4f,-.8f,.8f};
        constexpr std::array<float,5> reaches{.12f,.25f,.45f,.7f,1.f};
        // Discovery runs on client callbacks, whose cadence can differ from
        // physics. A physics-step budget fragmented the captured miss scan
        // into five callbacks and expired its original150ms input deadline.
        // Budget discovery against query elapsed time. Client geometry can
        // precede this frame's motion observer, so the controller's previous
        // observation must not shorten every miss batch to a single query.
        // Resume only the cursor; no geometry or input lease is renewed.
        // Neutral triggers still visit the complete fan; an eligible transfer
        // still runs the existing cost selection and all clearance checks.
        constexpr auto budget=VertAirController::plan_max_age_ms/2;
        for(unsigned index=first_destination;index<angles.size()*reaches.size();++index) {
            const auto queried_at=api.now(api.user);
            if(!selected && index>first_destination && queried_at>=now && queried_at-now>=budget) {
                const bool retained=save_cursor(index);
#if defined(DINGOSDK_DEV_TOOLS)
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE VERT SEARCH: serial={} first={} next={} elapsed={} retained={} complete=false query_ms={} source_ms={}.",
                    serial,first_destination,index,queried_at-now,retained,now,observation.native.sampled_at);
#else
                (void)retained;
#endif
                return;
            }
            const float reach=reaches[index/angles.size()],angle=angles[index%angles.size()];
            const auto heading=add(scale(direction,std::cos(angle)),scale(right,std::sin(angle)));
            auto center=add(observation.position,scale(heading,std::max(.8f,length(observation.velocity)*reach)));
            center[1]+=.5f;
            // A downward cast finds the transition. A second footprint aligns
            // to its measured normal; curved and split meshes retain all owners.
            SurfaceGeometryRequest probe;
            constexpr std::array<std::array<float,2>,5> offsets{{{0,0},{-.025f,0},{.025f,0},{0,-.025f},{0,.025f}}};
            for(std::size_t i=0;i<5;++i)probe.segments[i]={{center[0]+offsets[i][0],center[1],center[2]+offsets[i][1]},
                {center[0]+offsets[i][0],center[1]-12,center[2]+offsets[i][1]}};
            const auto hit=query_surface_geometry(api,context,probe);
            if(!hit.valid)continue;
            const auto patch=query_vert_patch(api,context,hit.point,hit.query_normal,.5f);
            // Search distance and flight time independently: a nearly vertical
            // launch can clear a close spine after a long flight. Tying the
            // two misses those trajectories even when the solver admits them.
            std::array<SurfaceGeometrySample,3> crest{};
            bool crest_queried{},crest_valid{};
            for(float time:{.5f,.8f,1.1f,1.4f,1.8f}) {
                auto candidate=vert_destination(observation,snapshot.origin(),patch,direction,gravity,time);
                if(candidate.action==VertAction::none || (selected && candidate.cost>=selected.cost))continue;
                if(candidate.action==VertAction::spine || candidate.action==VertAction::hip) {
                    if(!crest_queried) {
                        crest_queried=true;crest_valid=true;
                        float highest=-100000;
                        for(std::size_t k=0;k<crest.size();++k) {
                            const float fraction=static_cast<float>(k+1)*.25f;
                            auto middle=add(snapshot.origin().point,
                                scale(sub(candidate.landing,snapshot.origin().point),fraction));
                            middle[1]=std::max(observation.position[1],candidate.landing[1])+3;
                            for(std::size_t i=0;i<5;++i)probe.segments[i]={{middle[0]+offsets[i][0],middle[1],middle[2]+offsets[i][1]},
                                {middle[0]+offsets[i][0],middle[1]-12,middle[2]+offsets[i][1]}};
                            crest[k]=query_surface_geometry(api,context,probe);
                            if(!crest[k].valid || crest[k].query_normal[1]<.05f){crest_valid=false;break;}
                            highest=std::max(highest,crest[k].point[1]);
                        }
                        // The connection must rise back toward the originating
                        // lip. Missing support anywhere across it rejects a gap;
                        // a sloped crest need not have a flat midpoint.
                        crest_valid=crest_valid && highest>=std::max(snapshot.origin().point[1],candidate.landing[1])-.25f;
                    }
                    if(!crest_valid)continue;
                    candidate.crest=crest;
                }
                candidate.clear=query_vert_clearance(api,context,observation.position,candidate.velocity,gravity,time);
                if(candidate)selected=candidate;
            }
        }
        // A selected transfer that loses freshness must be queried again, not
        // remembered as an exhausted fan and replaced by Level Out next tick.
        if(!selected && !save_cursor(static_cast<unsigned>(angles.size()*reaches.size())))return;
        // The miss cursor is not motion evidence. If discovery spent more than
        // half the immutable physical source's50ms lease, leave clearance for
        // the next callback. There it uses a newer original observation; we
        // never retimestamp the old source or retain a selected trajectory.
        // A completed fan skips this yield so clearance can actually run.
        const auto completed=api.now(api.user);
        if(!selected && first_destination<angles.size()*reaches.size() &&
           completed>=observation.native.sampled_at &&
           completed-observation.native.sampled_at>=budget) {
#if defined(DINGOSDK_DEV_TOOLS)
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE VERT SEARCH: serial={} first={} next={} elapsed={} retained=true complete=false clearance_deferred=true query_ms={} source_ms={}.",
                serial,first_destination,angles.size()*reaches.size(),completed>=now?completed-now:0,
                now,observation.native.sampled_at);
#endif
            return;
        }
    }
    if(!selected) {
        selected=vert_level_out(observation,direction);
        // Missing gravity forbids extrapolating an unmeasured landing. Only a
        // short immediate clearance check is required for breaking vert.
        selected.clear=query_vert_clearance(api,context,observation.position,selected.velocity,gravity,.2f,direction);
    }
    if(!selected || !api.current(api.user,context)) {
#if defined(DINGOSDK_DEV_TOOLS)
        const auto completed=api.now(api.user);
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE VERT SEARCH REJECT: serial={} first={} elapsed={} reason={} gravity={}.",
            serial,first_destination,completed>=now?completed-now:0,
            !selected?"clearance":"query_context",gravity);
#endif
        return;
    }
    for(const auto& sample:selected.crest)
        if(sample.valid && !revalidate_surface_geometry(api,context,sample))return;
    for(const auto& sample:selected.destination.samples)
        if(selected.destination.valid && !revalidate_surface_geometry(api,context,sample))return;
    std::lock_guard lock(mutex);
    const auto completed=api.now(api.user);
    const bool staged=query_serial==serial && controller.stage(selected,observation,completed,gravity);
#if defined(DINGOSDK_DEV_TOOLS)
    logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE VERT SEARCH: serial={} first={} next={} elapsed={} staged={} action={} gravity={} complete=true query_ms={} source_ms={}.",
        serial,first_destination,destination_cursor,completed>=now?completed-now:0,staged,
        static_cast<unsigned>(selected.action),gravity,now,observation.native.sampled_at);
#else
    (void)staged;
#endif
}
}
