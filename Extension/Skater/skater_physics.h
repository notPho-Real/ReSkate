#pragma once
#include "Engine/Game/Skater/skater_body.h"
#include "Engine/Game/Build/20260929/skater_body.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Extension/Skater/no_bail.h"
#include <cmath>
#if defined(DINGOSDK_DEV_TOOLS)
#include <atomic>
#include <chrono>
#endif
#include <cstdint>
#include <optional>

// The local skater as its physics simulates it, every physics step No Bail hands on (no_bail.h): what
// each body touched (Engine/Game/Build/20260929/skater_body.h) and how the skater moves, on the board
// or off it and whether in a ragdoll (Engine/Game/Build/20260929/skater_state.h). Plugins hear it as
// the physics_step event (skater_events.h). Read-only, but for the physics step length the game speed
// (game_speed.h) gives the skater.
namespace dingosdk::skater_physics {
#if defined(DINGOSDK_DEV_TOOLS)
// Paired with the original step only for diagnosing a later motion handoff.
// The reference origin is not a measured centre of mass.
struct BoardRates {
    struct Body {
        std::array<float,3> position{},velocity{},spin{};
        std::uint32_t pending{};
        bool known{};
    };
    std::array<Body,5> parts{}; // four wheels, then the orientation reference
};
#endif
// One physics step of the local skater.
struct Step {
    float seconds{}; // how long the step simulated, in the game's time
    std::optional<std::uint32_t> state; // native selector state; no memory identity
    bool wipeout{};  // the step asks for a wipeout
    bool airborne{}; // the skater is in the air, on the board or off it
    // The body is a ragdoll; empty when the skater state could not be read.
    std::optional<bool> ragdoll;
    // How the skater moves (with the board while on it, else as its pelvis), metres per second;
    // empty when unknown.
    std::optional<game::Vec3> velocity;
    // How fast the pelvis turns, any way round, radians per second; empty when unknown.
    std::optional<float> spin;
    struct Pose { std::array<float, 16> transform{}; game::Vec3 velocity{}; };
    // Rig bones1..23. The board_root slot stays empty: it is not rig body0.
    std::array<std::optional<Pose>, skater_body::count> poses;
    // Board physics body8, the native orientation reference. This is a
    // separate nine-body pool: rig bone8 is a forearm, and board body0 is the
    // motion root. Neither is interchangeable with this physical board pose.
    std::optional<Pose> board_reference;
    // Board pool body0, the motion root. Never substitute body8 translation.
    std::optional<Pose> board_root;
#if defined(DINGOSDK_DEV_TOOLS)
    BoardRates rates{};
#endif
    skater_body::Contacts body; // what each body touched in the step
};

namespace detail {
#if defined(DINGOSDK_DEV_TOOLS)
// Diagnostics cannot affect pose validity or authorize a velocity write.
template<class Reader>
BoardRates board_rates(Reader&& read,const NoBailSkater& skater) noexcept {
    namespace state=game::build::v20260929::skater_state;
    namespace body=game::build::v20260929::skater_body;
    constexpr auto ref=game::build::v20260929::client_source_spawn::reference_body_index;
    static_assert(state::board_root_body==0 && ref<state::board_body_count && ref>=4);
    std::uintptr_t holder{},physics{},type{},bodies{};
    std::uint32_t count{};
    if(!read(skater.core+state::board_holder_offset,holder) || !holder ||
       !read(holder+state::board_physics_offset,physics) || !physics ||
       !read(physics,type) || type!=skater.base+state::board_physics_vtable ||
       !read(physics+state::physics_bodies_offset,bodies) || !bodies ||
       !read(bodies,count) || count!=state::board_body_count)return {};
    BoardRates result{};
    for(std::size_t i=0;i<result.parts.size();++i) {
        const auto at=bodies+(i==4?ref:i)*state::physics_body_size;
        std::uintptr_t owner{};
        auto& p=result.parts[i];
        if(!read(at+state::body_owner_offset,owner) || owner!=physics ||
           !read(at+body::body_transform_offset+12*sizeof(float),p.position) ||
           !read(at+state::body_velocity_offset,p.velocity) ||
           !read(at+state::body_spin_offset,p.spin) ||
           !read(at+state::body_pending_flags_offset,p.pending) ||
           !read(at+state::body_owner_offset,owner) || owner!=physics)continue;
        p.known=true;
        for(const auto& v:{p.position,p.velocity,p.spin})
            for(float f:v)if(!std::isfinite(f))p.known=false;
    }
    std::uintptr_t after{};
    if(!read(skater.core+state::board_holder_offset,after) || after!=holder ||
       !read(holder+state::board_physics_offset,after) || after!=physics ||
       !read(physics,after) || after!=type ||
       !read(physics+state::physics_bodies_offset,after) || after!=bodies ||
       !read(bodies,count) || count!=state::board_body_count)return {};
    return result;
}
#endif
// The caller has checked the supported body-transform contract and invokes
// this in the original physics callback. Keep the existing native pool and
// per-body ownership checks together so a replaced holder cannot rebind a pose.
template<class Reader>
std::optional<Step::Pose> read_board_pose(Reader&& read,const NoBailSkater& skater,std::size_t index) noexcept {
    namespace state=game::build::v20260929::skater_state;
    namespace body=game::build::v20260929::skater_body;
    if(index>=state::board_body_count)return std::nullopt;
    std::uintptr_t holder{},physics{},type{},bodies{},owner{};
    std::uint32_t count{};
    if(!read(skater.core+state::board_holder_offset,holder) || !holder ||
        !read(holder+state::board_physics_offset,physics) || !physics ||
        !read(physics,type) || type!=skater.base+state::board_physics_vtable ||
        !read(physics+state::physics_bodies_offset,bodies) || !bodies ||
        !read(bodies,count) || count!=state::board_body_count)return std::nullopt;
    const auto at=bodies+index*state::physics_body_size;
    Step::Pose pose;
    if(!read(at+state::body_owner_offset,owner) || owner!=physics ||
        !read(at+body::body_transform_offset,pose.transform) ||
        !read(at+state::body_velocity_offset,pose.velocity))return std::nullopt;
    for(float v:pose.velocity)if(!std::isfinite(v) || std::abs(v)>=1000)return std::nullopt;
    for(float v:pose.transform)if(!std::isfinite(v) || std::abs(v)>=100000)return std::nullopt;
    for(unsigned a=0;a<3;++a)for(unsigned b=0;b<=a;++b) {
        float dot{};
        for(unsigned k=0;k<3;++k)dot+=pose.transform[a*4+k]*pose.transform[b*4+k];
        if(std::abs(dot-(a==b?1.f:0.f))>=.05f)return std::nullopt;
    }
    std::uintptr_t after{};std::uint32_t after_count{};
    if(!read(skater.core+state::board_holder_offset,after) || after!=holder ||
        !read(holder+state::board_physics_offset,after) || after!=physics ||
        !read(physics,after) || after!=type ||
        !read(physics+state::physics_bodies_offset,after) || after!=bodies ||
        !read(bodies,after_count) || after_count!=count ||
        !read(at+state::body_owner_offset,after) || after!=physics)return std::nullopt;
    return pose;
}
template<class Reader>
std::optional<Step::Pose> read_board_reference_pose(Reader&& read,const NoBailSkater& skater) noexcept {
    return read_board_pose(read,skater,game::build::v20260929::client_source_spawn::reference_body_index);
}
template<class Reader>
std::optional<Step::Pose> read_board_root_pose(Reader&& read,const NoBailSkater& skater) noexcept {
    return read_board_pose(read,skater,game::build::v20260929::skater_state::board_root_body);
}
}

// Requires the validated build and No Bail started: verifies the layout once.
bool start(std::uintptr_t image_base) noexcept;
bool available() noexcept;
#if defined(DINGOSDK_DEV_TOOLS)
// Diagnostic copies only. Never advance the observer or grant action authority.
// The observer can precede a request. Keep a short original-order history and
// associate it with the request only when the actual velocity consumer runs.
namespace phase_trace {
using Vector=std::array<float,3>;
struct Point {
    std::uint64_t ordinal{},step{},generation{},callback{};
    std::uint64_t thread{},micros{};
    const char* phase{};
    float dt{};
    Vector velocity{},position{};
    bool known{};
};
struct History {
    std::array<Point,48> rows{};
    std::uint64_t last{},lost{};
    NoBailSkater owner{};
    std::uint64_t generation{},step{};
    float dt{};
};
inline History history;
inline std::atomic_flag recording=ATOMIC_FLAG_INIT;
inline std::atomic<std::uint64_t> missed{};
struct Guard {
    bool acquired{!recording.test_and_set(std::memory_order_acquire)};
    ~Guard() noexcept {
        if(acquired)recording.clear(std::memory_order_release);
        else missed.fetch_add(1,std::memory_order_relaxed);
    }
};
inline std::uint64_t thread_token() noexcept {
    static std::atomic<std::uint64_t> threads{};
    static thread_local const auto token=1+threads.fetch_add(1,std::memory_order_relaxed);
    return token;
}
inline std::uint64_t append(const char* phase,std::uint64_t callback,
        const Vector& velocity,const Vector& position,bool known) noexcept {
    const auto ordinal=++history.last;
    const auto thread=thread_token();
    const auto micros=std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    history.rows[(ordinal-1)%history.rows.size()]={ordinal,history.step,history.generation,
        callback,thread,static_cast<std::uint64_t>(micros),phase,history.dt,velocity,position,known};
    return ordinal;
}
template<class Read>
std::uint64_t capture(const char* phase,std::uint64_t callback,Read read) noexcept {
    const auto body=detail::read_board_root_pose(read,history.owner);
    if(!body)return append(phase,callback,{},{},false);
    const auto& t=body->transform;
    return append(phase,callback,body->velocity,{t[12],t[13],t[14]},true);
}
template<class Read>
void observe(const NoBailSkater& owner,std::uint64_t generation,std::uint64_t step,
        float dt,bool enabled,Read read) noexcept {
    Guard guard;
    if(!guard.acquired)return;
    history.owner=enabled?owner:NoBailSkater{};
    history.generation=generation;history.step=step;history.dt=dt;
    if(enabled)capture("skeleton",0,read);
}
template<class Read>
std::uint64_t update(std::uintptr_t core,const char* phase,std::uint64_t callback,Read read,
        bool by_rig=false) noexcept {
    Guard guard;
    if(!guard.acquired || !core || (by_rig?history.owner.rig:history.owner.core)!=core)return 0;
    NoBailSkater owner{};
    if(!no_bail_skater(owner) || owner!=history.owner)return append(phase,callback,{},{},false);
    return capture(phase,callback,read);
}
inline std::uint64_t mark(std::uintptr_t core,const char* phase,const Vector& velocity,
        const Vector& position) noexcept {
    Guard guard;
    if(!guard.acquired || !core || history.owner.core!=core)return 0;
    return append(phase,0,velocity,position,true);
}
inline bool snapshot(History& copy) noexcept {
    Guard guard;
    if(!guard.acquired)return false;
    copy=history;copy.lost=missed.load(std::memory_order_relaxed);return true;
}
}
#endif

// Physics thread, in the step. Exact here; read outside the step, the contacts may be half written.
Step read_step(const NoBailSkater& skater, float seconds, bool wipeout) noexcept;
// The local skater's physics step length (seconds of game time): the game sets it only when it builds
// the skater's core (game_speed.h). 0 while there is no local skater.
float step_length() noexcept;
// Game update thread: gives the local skater this physics step length. False while there is no local
// skater.
bool set_step_length(float seconds) noexcept;
}
