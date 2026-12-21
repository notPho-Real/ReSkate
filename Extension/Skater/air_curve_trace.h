#pragma once
#if defined(DINGOSDK_DEV_TOOLS)
#include "Engine/Game/Build/20260929/trajectory.h"
#include "Engine/Game/Build/20260929/client_source_spawn.h"
#include "Engine/Game/Skater/native_control_state.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

// The composed wallplant wrapper builds independently of the DEV observer.
#define DINGOSDK_AIR_CURVE_OBSERVER 1

namespace dingosdk::air_curve_trace {
using Vector=std::array<float,3>;
struct Curve {
    Vector requested{},reference{},origin{},velocity{};
    std::uint8_t pending{},selected{};
    bool operator==(const Curve&) const = default;
};
struct Observation {
    Curve curve{};
    bool known{};
};
inline bool finite(const Vector& v) noexcept {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
// Use the existing pinned fields and recheck the entire chain and payload.
// Stable reads are observations only. The selected flag may describe an old curve.
template<class Read>
Observation observe(const skater_control::Owner& owner,std::uintptr_t object,Read read) noexcept {
    namespace t=game::build::v20260929::trajectory;
    const auto same=[&] {
        std::uintptr_t current{},context{},rig_context{};
        return owner.valid() && object && read(owner.core+t::core_object,current) && current==object &&
            read(object+t::object_context,context) && context==owner.context &&
            read(owner.rig,rig_context) && rig_context==owner.context;
    };
    const auto sample=[&](Curve& c) {
        return read(object+t::query_pending,c.pending) && read(object+t::curve_selected,c.selected) &&
            read(object+t::requested_velocity,c.requested) && read(object+t::reference_velocity,c.reference) &&
            read(object+t::curve_position,c.origin) && read(object+t::curve_velocity,c.velocity) &&
            finite(c.requested) && finite(c.reference) && finite(c.origin) && finite(c.velocity);
    };
    Curve a{},b{};
    if(!same() || !sample(a) || !sample(b) || !same() || a!=b)return {};
    return {a,true};
}
struct Flight {
    skater_control::Owner owner{};
    std::uintptr_t object{};
    std::uint64_t generation{},episode{},departure{},sequence{},source_step{},execution_step{},at{};
    bool submitted{},published{},rail{};
    bool matches(const skater_control::Frame& f) const noexcept {
        return f.valid && f.owner==owner && f.owner_generation==generation &&
            f.airborne_episode==episode && f.air_departure==departure &&
            f.physics_step>=execution_step && f.airborne && !f.rail_family && f.state==201;
    }
};
struct Sample {
    Flight flight{};
    unsigned ordinal{};
};
// Never wait on a concurrent callback. The tag only identifies the observation
// window. No gameplay reader, clock, lock or command depends on this journal.
class Tracker {
    std::atomic_flag busy_=ATOMIC_FLAG_INIT;
    std::atomic<std::uintptr_t> rig_{};
    std::atomic<std::uint64_t> epoch_{},lost_{};
    std::uint64_t active_{};
    Sample last_{};
public:
    static constexpr unsigned capacity=240,rail_capacity=8;
    static constexpr std::uint64_t lifetime_ms=1800;
    bool begin(const Flight& f) noexcept {
        const auto next=epoch_.fetch_add(1)+1;
        if(busy_.test_and_set(std::memory_order_acquire)){++lost_;return false;}
        const bool valid=f.owner.valid() && f.object && f.sequence && f.generation && f.source_step &&
            f.execution_step>=f.source_step && next==epoch_.load();
        active_=next;
        last_={f,0};
        rig_.store(valid?f.owner.rig:0,std::memory_order_release);
        busy_.clear(std::memory_order_release);
        return valid;
    }
    bool watching(std::uintptr_t rig) const noexcept {
        return rig && rig_.load(std::memory_order_acquire)==rig;
    }
    std::uint64_t lost() const noexcept {return lost_.load();}
    Sample next(std::uintptr_t rig,std::uintptr_t caller,std::uint64_t now) noexcept {
        if(!watching(rig))return {};
        if(busy_.test_and_set(std::memory_order_acquire)){++lost_;return {};}
        const auto& f=last_.flight;
        Sample result{};
        if(active_!=epoch_.load() || now<f.at || now-f.at>=lifetime_ms || last_.ordinal>=(f.rail?rail_capacity:capacity))
            rig_.store(0,std::memory_order_release);
        else if(rig==f.owner.rig && caller==f.owner.base+game::build::v20260929::client_source_spawn::air_position_return) {
            ++last_.ordinal;
            result=last_;
        }
        busy_.clear(std::memory_order_release);
        return result;
    }
};
}
#endif
