#pragma once
#include "Engine/Game/Skater/control_observation.h"
#include "Engine/Game/World/surface_probe.h"
namespace dingosdk::surface_probe { template<class Context> struct Api; }

// Internal synchronous client query scope. It exposes neither raw identities
// nor callbacks to plugins; permission and request budgets belong to callers.
namespace dingosdk::local_surface_scope {
using Observation=skater_control::ControlObservation;
using Context=surface_probe::Context<Observation>;
using Api=surface_probe::Api<Context>;

// Retain the existing query continuity rules. New physics steps may refresh
// observation time, but cannot cross rider, contact, action or flight episodes.
inline bool continues(const Observation& before,const Observation& after,
                      std::uint64_t now) noexcept {
    return before.required && after.required && before.fresh(now) && after.fresh(now) &&
        before.owner.valid() && after.owner==before.owner &&
        after.generations.owner==before.generations.owner &&
        after.generations.contact==before.generations.contact &&
        after.generations.action==before.generations.action &&
        after.air_episode()==before.air_episode() && after.airborne==before.airborne &&
        after.physics_step>=before.physics_step && after.sampled_at>=before.sampled_at;
}

// A later client callback may observe a newer physics step in the same request.
// Every world and self binding remains exact; no borrowed callback is retained.
inline bool continues(const Context& before,const Context& after,std::uint64_t now) noexcept {
    auto identity=after;
    identity.native=before.native;
    return identity==before && continues(before.native,after.native,now);
}

// Runtime opens this only around the existing client-thread plugin callbacks.
// The borrowed Api/Context cannot outlive visit(). No physics or Lua callback
// is scheduled, and a read never grants a native action or clearance result.
class ClientScope {
    std::uint64_t serial_{};
public:
    ClientScope(std::uintptr_t client,bool ready) noexcept;
    ~ClientScope();
    ClientScope(const ClientScope&)=delete;
    ClientScope& operator=(const ClientScope&)=delete;
};
using Visitor=bool (*)(void*,const Api&,const Context&) noexcept;
bool visit(const skater_control::Frame& original,Visitor visitor,void* user) noexcept;
// Internal original-AIR preparation seam. The existing hook authenticates its
// callsite; this query independently checks it, worker TLS, native/world locks,
// original observation and measured board/root positions. No Lua runs here.
struct PreparedMotion {
    surface_probe::Vec root{},board_offset{},up{},velocity{};
    std::uint64_t started_at{}; // Original native scope entry; never renewed after queries.
};
using MotionVisitor=bool (*)(void*,const Api&,const Context&,const PreparedMotion&) noexcept;
bool visit_prepared_motion(const skater_control::Frame& original,std::uintptr_t rig,
    std::uintptr_t caller,MotionVisitor visitor,void* user) noexcept;
}
