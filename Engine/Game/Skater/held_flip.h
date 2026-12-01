#pragma once
#include "Engine/Game/Skater/physics_state_read.h"
#include "native_control_state.h"
#include <cmath>
#include <cstdint>
#include <utility>
namespace dingosdk::skater_control {
template<class Frame>
bool held_flip_continues(const Frame& before,const Frame& current,std::uint64_t now,std::int32_t id) noexcept {
    const auto air_mode=[](const auto& flip) noexcept {
        return (flip.state==200 && flip.mode<=2) || (flip.state==201 && flip.mode>=1 && flip.mode<=2);
    };
    if (!before.required || !current.required || !before.fresh(now) || !current.fresh(now) ||
        !before.airborne || !current.airborne || before.air_episode()!=current.air_episode() ||
        before.generations.owner!=current.generations.owner || !before.flip.valid || !current.flip.valid ||
        !before.flip.object || before.flip.object!=current.flip.object || before.flip.stance!=current.flip.stance ||
        (current.flip.stance&0x40u) ||
        (before.flip.state!=current.flip.state && !(before.flip.state==200 && current.flip.state==201)) ||
        !air_mode(before.flip) || !air_mode(current.flip) ||
        (before.flip.id==id ? current.flip.id!=id :
            (before.flip.id!=1 && before.flip.id!=-1) || (current.flip.id!=1 && current.flip.id!=-1 && current.flip.id!=id))) return false;
    const unsigned action_change=before.flip.state!=current.flip.state || before.flip.id!=current.flip.id;
    const unsigned mode_change=before.flip.mode!=current.flip.mode;
    return current.generations.action>=before.generations.action &&
        current.generations.action-before.generations.action==action_change &&
        current.flip.mode_generation>=before.flip.mode_generation &&
        current.flip.mode_generation-before.flip.mode_generation==mode_change;
}
// Narrow projection onto the retained continuity predicate. These are copied
// native observations, never a source of actor or physical support authority.
inline bool held_flip_continues(const Frame& before,const Frame& current,std::uint64_t now,std::int32_t id) noexcept {
    struct Projection {
        bool required{},airborne{};
        std::uint64_t sampled{},episode{},departure{};
        struct Generation {std::uint64_t owner{},action{};} generations;
        struct Flip {
            bool valid{};std::uintptr_t object{};
            std::uint32_t stance{},state{},mode{};std::int32_t id{};
            std::uint64_t mode_generation{};
        } flip;
        bool fresh(std::uint64_t at) const noexcept {return required && at>=sampled && at-sampled<=150;}
        std::pair<std::uint64_t,std::uint64_t> air_episode() const noexcept {return {episode,departure};}
    };
    const auto project=[](const Frame& f) noexcept {
        return Projection{f.valid,f.airborne,f.sampled_at,f.airborne_episode,f.air_departure,
            {f.owner_generation,f.action_generation},
            {f.flip_known,f.selection_object,f.stance_and_push,f.state,f.mode,f.flip_id,f.mode_generation}};
    };
    return before.owner==current.owner && !before.rail_family && !current.rail_family &&
        held_flip_continues(project(before),project(current),now,id);
}
// Shared by held-input observation and original actor ownership checks.
template<class ReadState,class SameOwner>
bool sample_held_flip_airborne(ReadState&& read_state,SameOwner&& same_owner,
    game::skater::PhysicsStateRead* evidence=nullptr) noexcept {
    // Reuse the native grab's current-read contract: only zero gets one
    // owner-verified reread. Never carry a prior phase across this boundary.
    const auto phase=game::skater::read_current_physics_state(read_state,same_owner);
    if(evidence)*evidence=phase;
    return phase.known() && (phase.state==200 || phase.state==201);
}
// Native reads only. Count is additional rotations: stock Double Kickflip=1.
// Input playback cannot acknowledge an actor or manufacture this observation.
struct HeldFlipObservation {
    bool available{}, valid{}, prepare{}, holding{}, actor_advanced{};
    std::int32_t id{};
    float extra_rotations{};
    std::uint64_t sampled_at{};
    bool fresh(std::uint64_t now) const noexcept {
        return available && valid && now>=sampled_at && now-sampled_at<=150 &&
            std::isfinite(extra_rotations) && extra_rotations>=0 && extra_rotations<=32;
    }
};
// Prepare/Held flags are native entry outputs and may have no state page yet.
// Only the selected flip and native count are prerequisites for preparing input.
// Missing flags never acknowledge native admission or animation ownership.
template<class Read>
bool sample_held_flip_state(HeldFlipObservation& out,Read&& read) noexcept {
    if (!read(0,out.id) || (out.id!=2 && out.id!=3) ||
        !read(4,out.extra_rotations) || !std::isfinite(out.extra_rotations) ||
        out.extra_rotations<0 || out.extra_rotations>32) return false;
    bool prepare{},intent{},active{};
    out.prepare=read(1,prepare) && prepare;
    out.holding=read(2,intent) && read(3,active) && intent && active;
    return true;
}
class HeldFlipInput {
public:
    bool start(std::uint64_t now,std::int32_t id,const HeldFlipObservation& native) noexcept {
        if (active_ || (id!=2 && id!=3) || !native.fresh(now) || native.id!=id ||
            native.holding || native.extra_rotations!=0) return false;
        *this={};active_=true;id_=id;began_=now;return true;
    }
    // A third physical edge may extend only this still-owned held gesture.
    // Keep its original admission clock; a caught double cannot be restarted.
    bool extend(std::uint64_t now,std::int32_t id,const HeldFlipObservation& native,bool same_flight) noexcept {
        if (!active_ || target_!=1.0f || !same_flight || id!=id_ || !native.fresh(now) || native.id!=id_ ||
            native.extra_rotations>=1 || now<began_ || now-began_>1200 ||
            (!entered_ && now-began_>200) || (entered_ && !native.holding)) return false;
        target_=2.0f;return true;
    }
    bool hold(std::uint64_t now,const HeldFlipObservation& native,bool same_flight) noexcept {
        if (!active_) return false;
        if (!same_flight || !native.fresh(now) || native.id!=id_ || now<began_ || now-began_>1200) {
            active_=false;return false;
        }
        entered_=entered_ || native.holding;
        actor_=actor_ || native.actor_advanced;
        // The original native counter counts EXTRA rotations. Withdrawal at
        // the requested extra count asks for the original native catch. The
        // target changes only after a third physical edge, never native state.
        if (native.extra_rotations>=target_) {
            acknowledged_=native.extra_rotations==target_ && entered_ && actor_;
            active_=false;return false;
        }
        // The original gesture must be recognized before EAT tests PrepareHeldFlip.
        // Starting the flick only when that short window opens misses admission.
        // Give the requested gesture its existing 200ms readiness bound even
        // if a sampled Prepare flag closes meanwhile. That flag is an original
        // EAT admission predicate, not a rejection receipt for our input. The
        // game still decides whether to admit it; no animation window changes.
        if ((!entered_ && now-began_>200) ||
            (entered_ && !native.holding)) active_=false;
        return active_;
    }
    bool active() const noexcept {return active_;}
    bool acknowledged() const noexcept {return acknowledged_;}
    void cancel() noexcept {*this={};}
private:
    std::uint64_t began_{};
    std::int32_t id_{};
    float target_{1.0f};
    bool active_{},entered_{},actor_{},acknowledged_{};
};
}
