#include "launches.h"
#include "native_moves.h"
#include "client_source_spawn_internal.h"
#include "no_bail.h"
#include "push_grace.h"
#include "Engine/Core/Log/logging.h"
#include "Engine/Game/Abi/native_data.h"
#include "Engine/Game/Build/20260929/arcade_footplant.h"
#include "Engine/Game/Build/20260929/flip_transition.h"
#include "Engine/Game/Input/gameplay_options.h"
#include "Engine/Game/Skater/native_assets.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Game/Build/addresses.h"
#include "Engine/Game/Build/20260929/control_observation.h"
#include "Engine/Game/Build/20260929/launches.h"
#include "Engine/Game/Build/20260929/skater_body.h"
#include "Engine/Game/Build/20260929/skater_movement.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Engine/Game/Skater/body_flip_signs.h"
#include "Engine/Game/Skater/push_grace.h"
#include "Extension/Trainer/trainer_jump.h"
#include "Extension/UI/Overlay/overlay.h"
#include "Engine/Core/Platform/performance_counter.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>

namespace dingosdk::launches {
namespace {
namespace sstate = addr::skater_state;
namespace gl = addr::launches;

constexpr double fresh_seconds = 0.1;       // a physics step this recent means "the state now"
constexpr double axes_fresh_seconds = 0.25; // the skater's facing, sampled on the client tick
constexpr std::size_t travel_steps = 6;     // physics steps the direction of travel is averaged over
constexpr float min_travel_speed = 0.5f;
constexpr std::size_t most_launches = 32;
constexpr std::size_t kinds = 5;

struct Control {
    std::atomic<std::uintptr_t> base{};
    std::atomic<bool> started{}, listening{}, modifying{}, hooked{};
    // Physics thread -> the launch hook.
    std::atomic<std::uint32_t> state{};
    std::atomic<std::int64_t> step_qpc{};
    std::atomic<float> travel_x{}, travel_z{}, travel_speed{};
    std::atomic<bool> switch_stance{};
    // Client tick -> reskate.skater.get: the skater root's right axis.
    std::atomic<float> right_x{}, right_y{}, right_z{};
    std::atomic<std::int64_t> axes_qpc{};
    std::atomic<bool> facing_asked{};
    std::uint64_t next_axes_try{};
    // Physics thread only.
    std::array<std::array<float, 2>, travel_steps> travel{};
    std::size_t travel_head{}, travel_count{};
    // The plugins' shapes by kind (client thread -> the launch hook), and the launches seen.
    std::mutex mutex;
    std::array<std::string, kinds> shaper;
    std::array<std::optional<Shape>, kinds> shapes;
    std::vector<Launch> launches; // under mutex
    std::atomic<bool> has_refused{}; // refused is set: logged from the client tick, never from a physics step
    std::optional<Launch> refused;   // under mutex: the newest launch a plugin's shape was not put on
};
Control& control() {
    static auto* value = new Control; // process lifetime: hooks may call in until exit
    return *value;
}
double seconds(std::int64_t ticks) noexcept {
    static const double frequency = [] {
        LARGE_INTEGER value{};
        QueryPerformanceFrequency(&value);
        return static_cast<double>(value.QuadPart);
    }();
    return static_cast<double>(ticks) / frequency;
}
bool grinding_now(const Control& c, std::int64_t now) noexcept {
    return gl::is_grind_state(c.state.load(std::memory_order_acquire)) && seconds(now - c.step_qpc.load(std::memory_order_acquire)) < fresh_seconds;
}

// ---- physics side --------------------------------------------------------------------------
// The board's root body velocity (as skater_events.cpp reads it).
bool board_velocity(const NoBailSkater& skater, std::array<float, 3>& velocity) noexcept {
    std::uintptr_t holder{}, physics{}, type{}, bodies{}, owner{};
    std::uint32_t count{};
    if (!memory::peek(skater.core + sstate::board_holder_offset, holder) || !memory::peek(holder + sstate::board_physics_offset, physics) ||
        !memory::peek(physics, type) || type != skater.base + sstate::board_physics_vtable ||
        !memory::peek(physics + sstate::physics_bodies_offset, bodies) || !memory::peek(bodies, count) || count != sstate::board_body_count)
        return false;
    const auto body = bodies + sstate::board_root_body * sstate::physics_body_size;
    if (!memory::peek(body + sstate::body_owner_offset, owner) || owner != physics || !memory::peek(body + sstate::body_velocity_offset, velocity))
        return false;
    return std::all_of(velocity.begin(), velocity.end(), [](float v) { return std::isfinite(v) && std::abs(v) < 1000; });
}
// Physics thread, every step of the local skater.
void on_step(const NoBailSkater& skater, float, bool) noexcept {
    auto& c = control();
    std::uint32_t state{};
    if (!memory::peek(skater.context + sstate::physics_state_offset, state)) return;
    const auto now = qpc_now();
    std::uint8_t flags{};
    if (memory::peek(skater.context + gl::stance_flags_offset, flags))
        c.switch_stance.store((flags & gl::stance_switch_mask) != 0, std::memory_order_relaxed);
    // The direction of travel: the board's horizontal velocity over the last steps on the board.
    std::array<float, 3> v{};
    if (state != gl::pop_state && board_velocity(skater, v)) {
        c.travel[c.travel_head] = {v[0], v[2]};
        c.travel_head = (c.travel_head + 1) % travel_steps;
        c.travel_count = std::min(c.travel_count + 1, travel_steps);
        float x{}, z{};
        for (std::size_t i = 0; i < c.travel_count; ++i) {
            x += c.travel[i][0];
            z += c.travel[i][1];
        }
        x /= static_cast<float>(c.travel_count);
        z /= static_cast<float>(c.travel_count);
        const float speed = std::hypot(x, z);
        if (speed > 0.0f) {
            c.travel_x.store(x / speed, std::memory_order_relaxed);
            c.travel_z.store(z / speed, std::memory_order_relaxed);
        }
        c.travel_speed.store(speed, std::memory_order_relaxed);
    }
    c.step_qpc.store(now, std::memory_order_release);
    c.state.store(state, std::memory_order_release);
}

// ---- the launch ----------------------------------------------------------------------------
From classify(Control& c, std::uintptr_t caller_rva, std::int64_t now) noexcept {
    if (caller_rva == gl::ollie_call) return From::ollie;
    if (caller_rva == gl::boneless_call) return From::boneless;
    // The grind pop's call is also the no comply's (from the crouch).
    if (caller_rva == gl::grind_pop_call) return grinding_now(c, now) ? From::grind : From::no_comply;
    return From::other;
}
void record(Control& c, Launch launch) {
    std::lock_guard lock(c.mutex);
    if (launch.reason == "slow" || launch.reason == "not_ours") {
        c.refused = launch;
        c.has_refused.store(true, std::memory_order_release);
    }
    if (c.launches.size() < most_launches) c.launches.push_back(std::move(launch));
}
// Physics thread: every call of the jump-trajectory setter.
void modify_launch(std::uintptr_t caller_rva, std::uintptr_t, float (&v)[3]) noexcept {
    auto& c = control();
    try {
        Launch launch;
        launch.from = classify(c, caller_rva, qpc_now());
        launch.game = launch.velocity = {v[0], v[1], v[2]};
        const float tx = c.travel_x.load(std::memory_order_relaxed), tz = c.travel_z.load(std::memory_order_relaxed);
        launch.travel_speed = c.travel_speed.load(std::memory_order_relaxed);
        if (launch.travel_speed >= min_travel_speed) launch.travel = {tx, tz};
        std::optional<Shape> shape;
        {
            std::lock_guard lock(c.mutex);
            const auto kind = static_cast<std::size_t>(launch.from);
            shape = c.shapes[kind];
            if (shape) launch.by = c.shaper[kind];
        }
        if (!shape) {
            launch.reason = "none";
            return record(c, std::move(launch));
        }
        if (shape->up) v[1] = *shape->up;
        if (shape->across || shape->along) {
            if (launch.travel_speed < min_travel_speed) {
                launch.reason = "slow";
                launch.by.clear();
                return record(c, std::move(launch));
            }
            // A launch along its travel, at about its speed (out of a grind, measured 0.93x): a
            // launch of something else through the same call is left alone.
            const float along = v[0] * tx + v[2] * tz;
            const float horizontal = std::hypot(v[0], v[2]);
            if (!(along > 0.5f * launch.travel_speed && along < 1.6f * launch.travel_speed && horizontal < 2.0f * launch.travel_speed + 3.0f)) {
                launch.reason = "not_ours";
                launch.by.clear();
                return record(c, std::move(launch));
            }
            const float nx = tz, nz = -tx; // the left of travel
            const float across_now = v[0] * nx + v[2] * nz;
            const float new_along = shape->along.value_or(along), new_across = shape->across.value_or(across_now);
            v[0] = new_along * tx + new_across * nx;
            v[2] = new_along * tz + new_across * nz;
        }
        launch.velocity = {v[0], v[1], v[2]};
        launch.reason = "applied";
        record(c, std::move(launch));
    } catch (...) {
    }
}

// The step listener and the launch hook, from the first use on.
void listen(Control& c) {
    if (!c.listening.load(std::memory_order_acquire) && add_no_bail_step_listener(&on_step)) c.listening.store(true, std::memory_order_release);
    if (!c.modifying.exchange(true)) trainer::set_trajectory_modifier(&modify_launch);
}
} // namespace

bool start(std::uintptr_t image_base) noexcept {
    auto& c = control();
    if (c.started.load(std::memory_order_acquire)) return true;
    if (!no_bail_available()) {
        logging::write(logging::Level::warning, logging::Channel::skater,
                       "Launches for plugins are unavailable: they follow the skater's physics steps through No Bail's hooks, which did not start.");
        return false;
    }
    c.base.store(image_base, std::memory_order_release);
    c.started.store(true, std::memory_order_release);
    return true;
}
bool available() noexcept { return control().started.load(std::memory_order_acquire); }

const char* name(From from) noexcept {
    switch (from) {
    case From::grind: return "grind";
    case From::ollie: return "ollie";
    case From::no_comply: return "no_comply";
    case From::boneless: return "boneless";
    default: return "other";
    }
}
std::optional<From> from_name(std::string_view name) noexcept {
    for (const auto from : {From::grind, From::ollie, From::no_comply, From::boneless})
        if (name == launches::name(from)) return from;
    return std::nullopt;
}

std::string shape(std::string_view owner, From from, std::optional<Shape> s) {
    auto& c = control();
    if (!c.started.load(std::memory_order_acquire)) return "launches are unavailable for this game build";
    std::lock_guard lock(c.mutex);
    const auto kind = static_cast<std::size_t>(from);
    if (!c.shaper[kind].empty() && c.shaper[kind] != owner) return c.shaper[kind] + " shapes " + name(from) + " launches";
    c.shaper[kind] = s ? std::string(owner) : std::string{};
    c.shapes[kind] = s;
    listen(c);
    return {};
}
std::vector<Launch> take() {
    auto& c = control();
    if (!c.started.load(std::memory_order_acquire)) return {};
    std::lock_guard lock(c.mutex);
    listen(c);
    return std::exchange(c.launches, {});
}
void release(std::string_view owner) {
    auto& c = control();
    std::lock_guard lock(c.mutex);
    for (std::size_t kind = 0; kind < kinds; ++kind)
        if (c.shaper[kind] == owner) {
            c.shaper[kind].clear();
            c.shapes[kind].reset();
        }
}
std::optional<Facing> facing() noexcept {
    auto& c = control();
    c.facing_asked.store(true, std::memory_order_relaxed);
    if (!c.started.load(std::memory_order_acquire) || seconds(qpc_now() - c.axes_qpc.load(std::memory_order_acquire)) > axes_fresh_seconds)
        return std::nullopt;
    return Facing{{c.right_x.load(std::memory_order_relaxed), c.right_y.load(std::memory_order_relaxed), c.right_z.load(std::memory_order_relaxed)},
                  c.switch_stance.load(std::memory_order_relaxed)};
}
bool grinding() noexcept {
    auto& c = control();
    if (!c.started.load(std::memory_order_acquire)) return false;
    if (!c.listening.load(std::memory_order_acquire)) {
        std::lock_guard lock(c.mutex);
        listen(c);
    }
    return grinding_now(c, qpc_now());
}

void tick(std::uintptr_t client) noexcept {
    auto& c = control();
    if (!c.started.load(std::memory_order_acquire)) return;
    const auto base = c.base.load(std::memory_order_acquire);
    if (c.modifying.load(std::memory_order_acquire) && !c.hooked.load(std::memory_order_acquire) && trainer::start_trick_heights(base))
        c.hooked.store(true, std::memory_order_release);
    if (c.has_refused.exchange(false, std::memory_order_acq_rel)) {
        std::optional<Launch> refused;
        {
            std::lock_guard lock(c.mutex);
            refused = std::exchange(c.refused, std::nullopt);
        }
        if (refused)
            logging::log(logging::Level::info, logging::Channel::skater,
                         "A plugin's launch speed was not used: from={} reason={} game={:.2f}/{:.2f}/{:.2f} travel={:.2f}/{:.2f} travel_speed={:.2f}",
                         name(refused->from), refused->reason, refused->game[0], refused->game[1], refused->game[2],
                         refused->travel[0], refused->travel[1], refused->travel_speed);
    }
    // The skater's facing (rows: right, up, forward, position), once it is asked for.
    if (!c.facing_asked.load(std::memory_order_relaxed)) return;
    const auto now = GetTickCount64();
    if (now < c.next_axes_try) return;
    try {
        overlay::DebugModel skater;
        const auto matrix = client_source::detail::debug_skater(base, client, skater);
        if (skater.skater_position_valid && std::isfinite(matrix[0]) && std::isfinite(matrix[1]) && std::isfinite(matrix[2])) {
            c.right_x.store(matrix[0], std::memory_order_relaxed);
            c.right_y.store(matrix[1], std::memory_order_relaxed);
            c.right_z.store(matrix[2], std::memory_order_relaxed);
            c.axes_qpc.store(qpc_now(), std::memory_order_release);
        }
    } catch (...) {
        c.next_axes_try = now + 250; // no skater: menus, loading, a respawn
    }
}
}

// The grace after a push (push_grace.h). It is in this file, which has the other step listener for
// plugins, because a new source file makes the build check every file again.
namespace dingosdk::push_grace {
namespace {
constexpr ULONGLONG ask_ms = 300, look_again_ms = 2000;

struct Control {
    std::atomic<bool> started{}, listening{};
    std::array<std::atomic<ULONGLONG>, 2> until{}; // by kind
    std::atomic<bool> looked{}, found{};
    std::atomic<std::uint32_t> push_count{}, hold_count{};
    std::mutex mutex;
    std::array<std::string, 2> owners; // by kind, under mutex
    // Physics thread only.
    NoBailSkater skater{};
    Found at{};
    ULONGLONG next_look{};
    Grace grace;
#if defined(DINGOSDK_DEV_TOOLS)
    bool was_pushing{}, was_ours{};
    ULONGLONG follow{};
    std::map<std::string, std::string> remembered; // at the start of the push
#endif
};
Control& control() {
    static auto* value = new Control; // process lifetime: the step listener may call in until exit
    return *value;
}
constexpr auto read_game = [](std::uintptr_t address, auto& value) noexcept { return memory::peek(address, value); };
bool put(std::uintptr_t address, float value) noexcept {
    __try {
        *reinterpret_cast<volatile float*>(address) = value;
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}
// Physics thread. The values are looked up once for each skater and map; a level or a respawn that
// makes new ones is seen by the map's address and the two nodes.
// The scripts make the second value only once the skater has ridden, so a new map has one at first.
bool ready(Control& c, const NoBailSkater& skater, ULONGLONG now) noexcept {
    const auto map = map_of(read_game, skater.base, skater.entity);
    if (skater == c.skater && c.at && map == c.at.map && still(read_game, skater.base, c.at)) return true;
    if (!(skater == c.skater) || map != c.at.map) {
        c.grace.reset();
        if (c.at) c.next_look = 0;
    }
    c.at = {};
    c.skater = skater;
    if (now < c.next_look) return false;
    c.next_look = now + look_again_ms;
    c.at = find(read_game, skater.base, map);
    const bool found = static_cast<bool>(c.at);
    if (!c.looked.exchange(true) || c.found.load(std::memory_order_relaxed) != found)
        try {
            logging::write(found ? logging::Level::info : logging::Level::warning, logging::Channel::skater,
                           found ? "The grace after a push was found: plugins can use it."
                                 : "The grace after a push is not in the game's values yet: plugins' use of it waits, and it is looked for every 2 s.");
        } catch (...) {}
    c.found.store(found, std::memory_order_release);
    return found;
}
#if defined(DINGOSDK_DEV_TOOLS)
// What the scripts remember as a push starts, and what has changed at its end and 0.6 s later. The
// two values alone are alike in a push that ends at 5.0 m/s and one that goes on to 5.6 (AC437).
void note(Control& c, const Sample& seen, float speed, const Change& change, ULONGLONG now) noexcept {
    const bool begins = !c.was_pushing && seen.pushing, ended = c.was_pushing && !seen.pushing, later = !seen.pushing && c.follow && now >= c.follow;
    if (seen.pushing) c.was_ours = (c.was_pushing && c.was_ours) || change.timer.has_value();
    c.was_pushing = seen.pushing;
    if (seen.pushing || later) c.follow = 0;
    if (ended) c.follow = now + 600;
    if (!begins && !ended && !later) return;
    try {
        const std::string head = std::string("PUSH GRACE ") + (begins ? "START" : ended ? "END" : "LATER") + ": ms=" + std::to_string(now);
        const auto write = [](const std::string& line) { logging::write(logging::Level::info, logging::Channel::skater, line); };
        write(head + " state=" + std::to_string(seen.state) + " written=" + (c.was_ours ? "true" : "false") + " speed=" + std::to_string(speed) +
              " timer=" + std::to_string(seen.timer) + " limit=" + std::to_string(seen.limit) + " set=" + (change.limit ? std::to_string(*change.limit) : std::string("no")));
        auto all = remembered(read_game, c.skater.base, c.at.map);
        std::string part;
        int parts{};
        const auto send = [&] {
            if (!part.empty()) write(head + " values " + std::to_string(++parts) + part);
            part.clear();
        };
        for (const auto& [name, value] : all) {
            const auto before = c.remembered.find(name);
            if (!begins && before != c.remembered.end() && before->second == value) continue;
            part += " " + name + "=" + value;
            if (part.size() > 1200) send();
        }
        send();
        if (begins) c.remembered = std::move(all);
    } catch (...) {}
}
#endif
void on_step(const NoBailSkater& skater, float, bool wipeout) noexcept {
    auto& c = control();
    const auto now = GetTickCount64();
    const Wanted wanted{now < c.until[0].load(std::memory_order_acquire), now < c.until[1].load(std::memory_order_acquire)};
    const bool idle = (!wanted.pushes && !wanted.hold) || wipeout;
    if (idle) {
        c.grace.reset();
#if !defined(DINGOSDK_DEV_TOOLS)
        return;
#endif
    }
    if (!ready(c, skater, now)) return;
    Sample sample;
    std::uint32_t requests{};
    float amount{};
    if (!memory::peek(skater.context + addr::skater_state::physics_state_offset, sample.state) ||
        !memory::peek(skater.context + layout::request_flags, requests) ||
        !memory::peek(skater.context + layout::brake_amount, amount) || !memory::peek(c.at.timer, sample.timer) ||
        !memory::peek(c.at.limit, sample.limit))
        return;
    sample.pushing = (requests & layout::pushing) != 0;
    sample.braking = (requests & layout::brake_held) != 0 || ((requests & layout::brake_squeezed) != 0 && std::abs(amount) > 0.05f);
    const auto change = idle ? Change{} : c.grace.step(wanted, sample);
#if defined(DINGOSDK_DEV_TOOLS)
    std::array<float, 3> velocity{};
    if (memory::peek(skater.context + game::build::v20260929::skater_movement::context_velocity, velocity))
        note(c, sample, std::hypot(velocity[0], velocity[1], velocity[2]), change, now);
#endif
    if (change.limit) put(c.at.limit, *change.limit);
    if (change.timer && put(c.at.timer, *change.timer)) {
        // A push puts it back for as long as it is flagged. Count its start.
        if (!sample.pushing) c.hold_count.fetch_add(1, std::memory_order_relaxed);
        else if (sample.timer > Grace::renew_at) c.push_count.fetch_add(1, std::memory_order_relaxed);
    }
}
// The step listener, from the first use on.
std::string listen(Control& c) {
    if (!c.started.load(std::memory_order_acquire)) return "the grace after a push is unavailable for this game build";
    if (!c.listening.load(std::memory_order_acquire)) {
        if (!add_no_bail_step_listener(&on_step)) return "the grace after a push is unavailable";
        c.listening.store(true, std::memory_order_release);
    }
    if (c.looked.load(std::memory_order_acquire) && !c.found.load(std::memory_order_acquire)) return "the grace after a push is not in the game's values yet";
    return {};
}
} // namespace

bool start() noexcept {
    const bool available = no_bail_available();
    control().started.store(available, std::memory_order_release);
    return available;
}
std::string ask(std::string_view owner, Kind kind, bool on) {
    auto& c = control();
    std::lock_guard lock(c.mutex);
    const auto i = static_cast<std::size_t>(kind);
    const auto now = GetTickCount64();
    if (now >= c.until[i].load(std::memory_order_acquire)) c.owners[i].clear();
    if (!c.owners[i].empty() && c.owners[i] != owner) return on ? c.owners[i] + " has the grace after a push" : std::string{};
    c.owners[i] = on ? std::string(owner) : std::string{};
    c.until[i].store(on ? now + ask_ms : 0, std::memory_order_release);
    return on ? listen(c) : std::string{};
}
Status status() noexcept {
    auto& c = control();
    return {c.looked.load(std::memory_order_acquire), c.found.load(std::memory_order_acquire), c.push_count.load(std::memory_order_relaxed),
            c.hold_count.load(std::memory_order_relaxed)};
}
void release(std::string_view owner) {
    (void)ask(owner, Kind::pushes, false);
    (void)ask(owner, Kind::hold, false);
}
}

// What the skater's hands and feet are doing, for the moves asked for by name.
namespace dingosdk::native_moves {
namespace {
namespace contract = game::build::v20260929::arcade_footplant;
struct Asset {
    const char* name;
    contract::Guid guid;
    std::uintptr_t object{};
};
constexpr const char* option_owner = "native-moves";
constexpr std::array<const char*, 3> option_names{"egf_invertxaonboard", "egf_frontbackfoot", "nocomply"};
struct Control {
    std::atomic<bool> permitted{}, ready{};
    std::atomic<std::uintptr_t> image{};
    std::uint64_t retry_at{}; // client thread
    std::mutex mutex;         // the assets
    std::array<Asset, 6> assets{{{"Animation/Dingo/Bool.GP.CanNoComply", contract::can_no_comply},
                                 {"Animation/Dingo/Bool.Anim.Is.NoComply", contract::no_comply},
                                 {"Animation/Dingo/Bool.Intent.Boneless", contract::boneless},
                                 {"Animation/Dingo/Bool.Intent.LeftHandGrab", contract::left},
                                 {"Animation/Dingo/Bool.Intent.RightHandGrab", contract::right},
                                 {"Animation/Dingo/EnumGS.GrabType", contract::family}}};
};
Control& control() {
    static auto* value = new Control; // process lifetime, as above
    return *value;
}
std::uintptr_t pointer(std::uintptr_t at) noexcept {
    std::uintptr_t value{};
    return memory::peek(at, value) ? value : 0;
}
bool guid_is(std::uintptr_t object, const contract::Guid& expected) noexcept {
    contract::Guid actual{};
    return object >= 0x10000 + contract::asset_guid_prefix && memory::peek(object - contract::asset_guid_prefix, actual) && actual == expected;
}
std::uintptr_t block_for(const NoBailSkater& skater, std::uintptr_t image) noexcept {
    const auto collection = pointer(skater.entity + contract::collection);
    std::uint8_t count{};
    if (!collection || pointer(collection + contract::collection_owner) != skater.entity ||
        !memory::peek(collection + contract::collection_count, count) || count > 128)
        return 0;
    for (unsigned i = 0; i < count; ++i) {
        const auto component = pointer(collection + contract::components + i * contract::component_stride);
        if (!component || pointer(component) != image + contract::component_type) continue;
        const auto block = pointer(pointer(pointer(component + contract::animatable) + contract::holder) + contract::state_block);
        return pointer(block) == image + contract::block_type ? block : 0;
    }
    return 0;
}
template<class T>
bool state(std::uintptr_t block, const Asset& asset, T& value) noexcept {
    std::uint32_t handle{}, valid{};
    if (!guid_is(asset.object, asset.guid) || !memory::peek(asset.object + contract::handle, handle) || !(handle >> 24) || (handle & 4095) >= 16)
        return false;
    const auto page = pointer(block + contract::pages + 8 * static_cast<std::uintptr_t>(handle & 4095));
    const auto offset = (handle >> 12) & 2047;
    return page && memory::peek(page + contract::valid_words + 4 * static_cast<std::uintptr_t>(offset >> 5), valid) && (valid & (1u << (offset & 31))) &&
           memory::peek(page + offset, value);
}
bool flag(std::uintptr_t block, const Asset& asset) noexcept {
    std::uint8_t value{};
    return state(block, asset, value) && value == 1;
}
} // namespace

void tick(std::uintptr_t image, bool permitted) noexcept {
    auto& c = control();
    c.permitted.store(permitted, std::memory_order_release);
    if (!permitted || !image) return;
    c.image.store(image, std::memory_order_release);
    std::lock_guard lock(c.mutex);
    // A new map can put another asset at the same address.
    if (c.ready.load(std::memory_order_acquire)) {
        if (skater_control::native_assets_current(std::span{c.assets}, guid_is)) return;
        c.ready.store(false, std::memory_order_release);
    }
    const auto now = GetTickCount64();
    const auto find = game::native_data().find_asset;
    if (now < c.retry_at || !find) return;
    c.retry_at = now + 1000;
    bool complete = true;
    for (auto& asset : c.assets) {
        if (guid_is(asset.object, asset.guid)) continue;
        asset.object = 0;
        for (std::uint16_t domain = 0; domain < 0xbbf && !asset.object; ++domain) {
            if (!pointer(image + game::build::v20260929::flip_transition::domain_owners + 8 * static_cast<std::uintptr_t>(domain))) continue;
            const auto object = find(domain, asset.name);
            if (guid_is(object, asset.guid)) asset.object = object;
        }
        complete = complete && asset.object;
    }
    c.ready.store(complete, std::memory_order_release);
}
bool available() noexcept {
    auto& c = control();
    return c.permitted.load(std::memory_order_acquire) && c.ready.load(std::memory_order_acquire);
}
moves::PlantObservation observe(const NoBailSkater& owner, std::uint64_t now, std::uint64_t step) noexcept {
    moves::PlantObservation seen;
    NoBailSkater current{};
    if (!available() || !no_bail_skater(current) || current != owner) return seen;
    auto& c = control();
    std::lock_guard lock(c.mutex);
    const auto block = block_for(owner, c.image.load(std::memory_order_acquire));
    std::uint32_t physics{};
    if (!block || !memory::peek(owner.context + contract::physics_state, physics)) return seen;
    seen.can_no_comply = flag(block, c.assets[0]);
    seen.no_comply = flag(block, c.assets[1]);
    seen.boneless = flag(block, c.assets[2]);
    seen.left_hand = flag(block, c.assets[3]);
    seen.right_hand = flag(block, c.assets[4]);
    if (!state(block, c.assets[5], seen.grab)) seen.grab = 0;
    // The same skater and state as before the reads, or they may be of two moments.
    std::uint32_t after{};
    if (!no_bail_skater(current) || current != owner || !memory::peek(owner.context + contract::physics_state, after) || after != physics) return {};
    seen.state = physics;
    seen.at = now;
    seen.step = step;
    seen.valid = true;
    return seen;
}
bool hold_options(const std::array<bool, 3>& values, std::uint64_t since, std::uint64_t now) noexcept {
    try {
        auto& options = input::gameplay_options();
        bool read = true;
        for (std::size_t i = 0; i < option_names.size(); ++i) {
            if (!options.hold(option_owner, option_names[i], values[i], now).empty()) return false;
            const auto sample = options.sampled(option_names[i], since, now);
            read = read && sample && *sample == values[i];
        }
        return read;
    } catch (...) {
        return false;
    }
}
void release_options() noexcept {
    try {
        input::gameplay_options().release(option_owner);
    } catch (...) {
    }
}
namespace {
// The board's root body: the second row of its matrix is its up axis, the third
// points ahead.
std::optional<std::array<float, 6>> board_axes(const NoBailSkater& owner) noexcept {
    namespace layout = addr::skater_state;
    NoBailSkater current{};
    std::uint32_t count{};
    std::array<float, 7> rows{};
    if (!no_bail_skater(current) || current != owner) return std::nullopt;
    const auto physics = pointer(pointer(owner.core + layout::board_holder_offset) + layout::board_physics_offset);
    if (!physics || pointer(physics) != owner.base + layout::board_physics_vtable) return std::nullopt;
    const auto bodies = pointer(physics + layout::physics_bodies_offset);
    const auto body = bodies + layout::board_root_body * layout::physics_body_size;
    if (!bodies || !memory::peek(bodies, count) || count != layout::board_body_count || pointer(body + layout::body_owner_offset) != physics ||
        !memory::peek(body + addr::skater_body::body_transform_offset + 16, rows))
        return std::nullopt;
    for (const std::size_t row : {std::size_t{0}, std::size_t{4}}) {
        const float length = rows[row] * rows[row] + rows[row + 1] * rows[row + 1] + rows[row + 2] * rows[row + 2];
        if (!(length > .9f && length < 1.1f)) return std::nullopt;
    }
    return std::array<float, 6>{rows[0], rows[1], rows[2], rows[4], rows[5], rows[6]};
}
}
moves::BodyObservation body(const NoBailSkater& owner) noexcept {
    NoBailSkater current{};
    std::array<std::uint32_t, 3> words{};
    if (!no_bail_skater(current) || current != owner ||
        !memory::peek(owner.context + game::build::v20260929::control_observation::request_words, words)) return {};
    auto seen = moves::read_body(words);
    seen.axes = board_axes(owner);
    if (seen.axes) seen.up = (*seen.axes)[1];
    std::array<float, 3> velocity{};
    if (memory::peek(owner.context + game::build::v20260929::skater_movement::context_velocity, velocity) && std::isfinite(velocity[1]))
        seen.climb = velocity[1];
    return seen;
}
}
