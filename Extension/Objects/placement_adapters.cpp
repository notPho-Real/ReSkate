#include "placement_adapters.h"
#include "rail_launch.h"
#include "Extension/Skater/rail_probe.h"
#include <utility>
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Game/Build/20260929/local_placements.h"
#include "Engine/Game/Build/20260929/placement_adapters.h"
#include "Engine/Game/Build/20260929/placement_physics.h"
#include "Engine/Game/Build/20260929/remote_collision.h"
#include "Engine/Game/Build/20260929/skater_movement.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Engine/Game/Multiplayer/session_tools.h"
#include "ParkEditor/park_editor_bodies.h"
#include "local_placements_runtime.h"
#include <atomic>
#include <deque>
#include <intrin.h>

namespace dingosdk::placement_adapters {
namespace {
using namespace placement_geometry;
namespace abi = addr::placement_adapters;
namespace physics = addr::placement_physics;
std::uintptr_t base{};
bool attempted{}, ready{};
// False from a level's teardown until the next world is active: every stored world pointer (the
// published bodies, surfaces, cached edges and chains) is from the old world then, and no hook
// reads through one.
std::atomic<bool> world_live{true};
std::mutex mutex;
std::map<std::uint64_t, Published> published;
std::map<std::uint64_t, std::uintptr_t> selected;
std::vector<Edit> edits;
std::map<Body, std::uint64_t> surfaces;
struct Support {
    std::uintptr_t context{};
    Body body{};
    Vec3 point{};
    std::uint64_t at{};
};
Support supporting;
std::uintptr_t surface_context{};
struct CachedEdge {
    Edge object_space;
    Body shape;
};
struct NativeChain {
    const Edge* edges{};
    std::uint32_t count{}, padding{};
};
// A chain's edges in the body's frame, and in the world twice over: chain_hook hands a contact one
// world copy and writes the next pose into the other, so a caller still reading the copy it was
// given is not written under. It writes only when the body has moved.
struct CachedChain {
    Body body{}, shape{};
    std::vector<Edge> object_space;
    std::array<std::vector<Edge>, 2> world;
    unsigned front{};
    Pose posed{};
    bool placed{};
};
std::map<Body, std::vector<CachedEdge>> cached_edges;
std::map<std::array<std::uint64_t, 2>, CachedChain*> cached_chains;
// Contacts borrow these pointers across worker phases, so a chain is never freed while its world is:
// the storage is let go when the next world is active (world_ready), and a world holds at most
// max_chain_edges.
std::deque<CachedChain> chain_storage;
std::size_t chain_edge_count{};
bool chains_retired{};
constexpr std::size_t max_chain_edges = 65536;
bool (*chain_original)(const std::uint64_t*, NativeChain*){};
void (*edges_original)(std::uintptr_t){};
std::uintptr_t (*candidate_original)(std::uintptr_t, std::uintptr_t, std::uint8_t){};
std::mutex edge_install;
std::uintptr_t edge_image{};
std::atomic<bool> placement_active{}, candidate_active{};
std::atomic<std::uint64_t> edge_world{}, next_pair{};
thread_local candidate::Observation latest_gather{};
using Adjust = void (*)(std::uintptr_t, int, std::uintptr_t, float);
Adjust adjust_original{};
std::atomic<bool> launch_ready{};
thread_local candidate::Takeoff launch_sample{};
bool (*edge_query_original)(std::uintptr_t, const float*, std::uintptr_t){};
void (*friction_original)(std::uintptr_t, float, float, float){};
int (*motion_original)(const Body*){};
void* (*root_original)(void*, std::uint64_t, bool){};
void (*transform_original)(const void*, const float*, std::uintptr_t){};
float* (*pose_original)(float*, const void*){};
void (*select_original)(std::uintptr_t, const void*, bool){};
void (*finish_original)(std::uintptr_t, const void*, bool, bool, bool){};
bool (*valid)(const Body*){};
float* (*body_pose)(const Body*, float*){};
float* (*point_velocity)(const Body*, float*, const float*){};
Body* (*shape_body)(const Body*, Body*){};
thread_local std::uintptr_t selecting{};
thread_local std::map<std::uint64_t, Pose>* selection_poses{};
bool read_body_pose(const Body& body, Pose& pose) {
    alignas(16) std::array<float, 8> rigid{};
    if (!valid(&body) || body_pose(&body, rigid.data()) != rigid.data())
        return false;
    std::copy_n(rigid.begin(), 4, pose.begin() + 4);
    std::copy_n(rigid.begin() + 4, 3, pose.begin() + 8);
    return finite(pose);
}
bool read_pose(std::uint64_t entity, Pose& pose) {
    alignas(16) std::array<std::uint64_t, 3> query{};
    // This read uses native functions, not the plugin host or the game mutex.
    const auto query_fn = profile_runtime::placements_runtime().query;
    return query_fn(query.data(), entity) == query.data() && pose_original(pose.data(), query.data()) == pose.data() && finite(pose);
}
bool selection_contains(std::uintptr_t controller, std::uint64_t entity) {
    std::uintptr_t buckets{}, node{};
    std::uint32_t count{}, size{};
    if (!memory::peek(controller + abi::selection_buckets, buckets) || !buckets ||
        !memory::peek(controller + abi::selection_count, count) || !count || count > 65536 ||
        !memory::peek(controller + abi::selection_size, size) || !size || size > 1024 ||
        !memory::peek(buckets + (entity % count) * 8, node))
        return false;
    for (unsigned n = 0; node && n < size; ++n) {
        std::uint64_t key{};
        if (!memory::peek(node, key))
            return false;
        if (key == entity)
            return true;
        if (!memory::peek(node + abi::selection_next, node))
            return false;
    }
    return false;
}
void reconcile(std::uintptr_t controller) {
    std::lock_guard lock(mutex);
    std::erase_if(selected, [&](const auto& e) { return e.second == controller && !selection_contains(controller, e.first); });
}
void* root_hook(void* out, std::uint64_t entity, bool checks) {
    auto* result = root_original(out, entity, checks);
    if (checks && result == out && out && world_live.load(std::memory_order_acquire) && !multiplayer_session_active()) {
        std::lock_guard lock(mutex);
        if (published.contains(*static_cast<std::uint64_t*>(out)))
            *reinterpret_cast<std::uint32_t*>(static_cast<std::byte*>(out) + abi::root_flags) &= ~abi::root_dynamic_restriction;
    }
    return result;
}
void transform_hook(const void* query, const float* pose, std::uintptr_t source) {
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - base;
    transform_original(query, pose, source);
    if (!world_live.load(std::memory_order_acquire) || std::none_of(abi::transform_calls.begin(), abi::transform_calls.end(), [&](auto call) { return caller == call + 5; }))
        return;
    try {
        Pose wanted{};
        std::uint64_t entity{};
        if (!query || !pose || !memory::peek(reinterpret_cast<std::uintptr_t>(pose), wanted) || !finite(wanted) ||
            !memory::peek(reinterpret_cast<std::uintptr_t>(query), entity))
            return;
        alignas(16) std::array<std::uint64_t, 2> root{};
        if (root_original(root.data(), entity, false) == root.data() && root[0])
            entity = root[0];
        std::lock_guard lock(mutex);
        const auto at = published.find(entity);
        if (at != published.end() && edits.size() < 4096)
            edits.push_back({at->second.id, wanted, false});
    } catch (...) {
    }
}
float* pose_hook(float* out, const void* query) {
    auto* result = pose_original(out, query);
    if (!selecting || result != out || !out || !query || !world_live.load(std::memory_order_acquire) || multiplayer_session_active())
        return result;
    try {
        std::uint64_t entity{};
        if (!memory::peek(reinterpret_cast<std::uintptr_t>(query), entity))
            return result;
        if (selection_poses) {
            const auto at = selection_poses->find(entity);
            if (at != selection_poses->end()) {
                std::copy(at->second.begin(), at->second.end(), out);
                return result;
            }
        }
        Published object;
        {
            std::lock_guard lock(mutex);
            const auto at = published.find(entity);
            if (at == published.end() || selected.contains(entity))
                return result;
            object = at->second;
        }
        Pose current{};
        if (!memory::peek(reinterpret_cast<std::uintptr_t>(out), current) || !read_body_pose(object.body, current))
            return result;
        std::copy(current.begin(), current.end(), out);
        if (selection_poses)
            (*selection_poses)[entity] = current;
    } catch (...) {
    }
    return result;
}
void select_hook(std::uintptr_t controller, const void* entities, bool quiet) {
    struct Scope {
        std::uintptr_t previous{selecting};
        std::map<std::uint64_t, Pose>* poses{selection_poses};
        ~Scope() {
            selecting = previous;
            selection_poses = poses;
        }
    } scope;
    std::map<std::uint64_t, Pose> poses;
    selection_poses = &poses;
    selecting = controller;
    select_original(controller, entities, quiet);
    try {
        {
            std::lock_guard lock(mutex);
            for (const auto& [entity, pose] : poses) {
                const auto at = published.find(entity);
                if (at != published.end() && selection_contains(controller, entity) && edits.size() < 4096) {
                    selected[entity] = controller;
                    edits.push_back({at->second.id, pose, false});
                }
            }
        }
        reconcile(controller);
    } catch (...) {
    }
}
void finish_hook(std::uintptr_t controller, const void* entities, bool keep, bool cancel, bool force) {
    std::vector<std::uint64_t> finishing;
    try {
        if (!cancel) {
            std::lock_guard lock(mutex);
            for (const auto& [entity, owner] : selected)
                if (owner == controller)
                    finishing.push_back(entity);
        }
    } catch (...) {
    }
    finish_original(controller, entities, keep, cancel, force);
    try {
        for (auto entity : finishing) {
            Pose pose{};
            if (!selection_contains(controller, entity) && read_pose(entity, pose)) {
                std::lock_guard lock(mutex);
                const auto at = published.find(entity);
                if (at != published.end() && edits.size() < 4096)
                    edits.push_back({at->second.id, pose, true});
            }
        }
        reconcile(controller);
    } catch (...) {
    }
}
int motion_hook(const Body* body) {
    const auto actual = motion_original(body);
    if (actual != physics::motion_dynamic || !body || !world_live.load(std::memory_order_acquire) || multiplayer_session_active())
        return actual;
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - base;
    int view = actual;
    for (auto call : abi::moving_calls)
        if (caller == call + 5)
            view = physics::motion_keyframed;
    for (auto call : abi::material_calls)
        if (caller == call + 5)
            view = physics::motion_fixed;
    if (view == actual)
        return actual;
    Body handle{};
    if (!memory::peek(reinterpret_cast<std::uintptr_t>(body), handle))
        return actual;
    std::lock_guard lock(mutex);
    return surface_context && surfaces.contains(handle) ? view : actual;
}
// Adds the claimed surfaces' edges that overlap the box center +/- half to a native edge list: the
// count at `result`, at most 100 edges of 0x70 bytes from result + edge_data. The overlap test is the
// game's own per-edge one (placement_geometry::overlaps).
void adapt_edges(std::uintptr_t result, Vec3 center, Vec3 half) {
    if (!world_live.load(std::memory_order_acquire) || multiplayer_session_active())
        return;
    try {
        std::uint32_t count{};
        if (!memory::peek(result, count) || count > 100)
            return;
        std::lock_guard lock(mutex);
        if (!surface_context || surfaces.empty())
            return;
        std::erase_if(cached_edges,
                      [&](const auto& e) { return !surfaces.contains(e.first) || !valid(&e.first) || motion_original(&e.first) != physics::motion_dynamic; });
        std::vector<Edge> native(count);
        if (count && !memory::peek_bytes(result + abi::edge_data, native.data(), count * sizeof(Edge)))
            return;
        for (const auto& edge : native) {
            const auto index = edge.details[1];
            if (index >= 1000000)
                continue;
            for (const auto& [body, id] : surfaces) {
                (void)id;
                Body shape{body.world, index, 0}, owner{};
                std::uintptr_t generations{};
                std::uint8_t generation{};
                if (!memory::peek(body.world + abi::shape_generations, generations) || !generations ||
                    !memory::peek(generations + index, generation))
                    continue;
                shape.generation = generation;
                if (!profile_runtime::park_handle_valid(&shape) ||
                    shape_body(&shape, &owner) != &owner || owner != body)
                    continue;
                Pose pose{};
                pose[0] = pose[1] = pose[2] = 1;
                if (!read_body_pose(body, pose))
                    continue;
                const auto inverse = conjugate({pose[4], pose[5], pose[6], pose[7]});
                NativeChain chain{};
                if (chain_original(edge.identity.data(), &chain) && chain.edges && chain.count && chain.count <= 4096) {
                    std::vector<Edge> snapshot(chain.count);
                    if (!memory::peek_bytes(reinterpret_cast<std::uintptr_t>(chain.edges), snapshot.data(), chain.count * sizeof(Edge)) ||
                        !std::all_of(snapshot.begin(), snapshot.end(),
                                     [&](const auto& e) { return e.identity == edge.identity && e.details[1] == index && finite(e); }))
                        continue;
                    auto& stored = cached_chains[edge.identity];
                    if (!stored || stored->body != body || stored->shape != shape || stored->object_space.size() != chain.count) {
                        if (chain_edge_count + chain.count > max_chain_edges)
                            continue;
                        chain_storage.emplace_back();
                        stored = &chain_storage.back();
                        stored->body = body;
                        stored->shape = shape;
                        stored->object_space.resize(chain.count);
                        for (auto& copy : stored->world)
                            copy.resize(chain.count);
                        chain_edge_count += chain.count;
                    }
                    stored->placed = false; // its local edges may have changed
                    for (unsigned n = 0; n < chain.count; ++n)
                        stored->object_space[n] = transform(snapshot[n], inverse, rotate(inverse, {-pose[8], -pose[9], -pose[10]}));
                }
                const auto complete = cached_chains.find(edge.identity);
                if (complete == cached_chains.end() || !complete->second || complete->second->body != body ||
                    complete->second->shape != shape)
                    continue;
                const auto local = transform(edge, inverse, rotate(inverse, {-pose[8], -pose[9], -pose[10]}));
                auto& edges = cached_edges[body];
                const auto old = std::find_if(edges.begin(), edges.end(), [&](const auto& e) { return same_edge(e.object_space, edge); });
                if (old != edges.end())
                    *old = {local, shape};
                else if (edges.size() < 100)
                    edges.push_back({local, shape});
                break;
            }
        }
        for (auto& [body, edges] : cached_edges) {
            Pose pose{};
            pose[0] = pose[1] = pose[2] = 1;
            if (!read_body_pose(body, pose))
                continue;
            std::erase_if(edges, [&](const auto& e) {
                Body owner{};
                return !profile_runtime::park_handle_valid(&e.shape) ||
                       shape_body(&e.shape, &owner) != &owner || owner != body;
            });
            for (const auto& edge : edges) {
                if (count >= 100)
                    break;
                const auto chain = cached_chains.find(edge.object_space.identity);
                if (chain == cached_chains.end() || !chain->second || chain->second->body != body || chain->second->shape != edge.shape)
                    continue;
                if (std::any_of(native.begin(), native.end(), [&](const auto& e) { return same_edge(edge.object_space, e); }))
                    continue;
                const auto current = transform(edge.object_space, {pose[4], pose[5], pose[6], pose[7]}, {pose[8], pose[9], pose[10]});
                if (!overlaps(current, center, half))
                    continue;
                std::memcpy(reinterpret_cast<void*>(result + abi::edge_data + count * sizeof(Edge)), &current, sizeof(current));
                ++count;
            }
        }
        *reinterpret_cast<std::uint32_t*>(result) = count;
    } catch (...) {
    }
}
bool chain_hook(const std::uint64_t* identity, NativeChain* out) {
    if (chain_original(identity, out))
        return true;
    if (!world_live.load(std::memory_order_acquire) || multiplayer_session_active())
        return false;
    try {
        std::array<std::uint64_t, 2> key{};
        if (!out || !memory::peek(reinterpret_cast<std::uintptr_t>(identity), key))
            return false;
        std::lock_guard lock(mutex);
        const auto at = cached_chains.find(key);
        if (!surface_context || at == cached_chains.end() || !at->second)
            return false;
        auto& chain = *at->second;
        Body owner{};
        if (!surfaces.contains(chain.body) || !valid(&chain.body) || motion_original(&chain.body) != physics::motion_dynamic ||
            !profile_runtime::park_handle_valid(&chain.shape) ||
            shape_body(&chain.shape, &owner) != &owner || owner != chain.body)
            return false;
        Pose pose{};
        pose[0] = pose[1] = pose[2] = 1;
        if (!read_body_pose(chain.body, pose))
            return false;
        if (!chain.placed || !same_pose(chain.posed, pose)) {
            auto& next = chain.world[chain.front ^ 1];
            for (std::size_t n = 0; n < chain.object_space.size(); ++n)
                next[n] = transform(chain.object_space[n], {pose[4], pose[5], pose[6], pose[7]}, {pose[8], pose[9], pose[10]});
            chain.front ^= 1;
            chain.posed = pose;
            chain.placed = true;
        }
        const auto& world = chain.world[chain.front];
        *out = {world.data(), static_cast<std::uint32_t>(world.size()), 0};
        return true;
    } catch (...) {
        return false;
    }
}
// The game's edge gather around a grind context: the box is its position +/- query_half (1.2 m on
// each axis), and it gathers nothing while the context has disabled_query set.
void moving_edges(std::uintptr_t cache) {
    if (!placement_active.load(std::memory_order_acquire) || !world_live.load(std::memory_order_acquire))
        return;
    std::uintptr_t context{};
    std::uint32_t flags{};
    Vec3 center{}, half{};
    if (!memory::peek(cache, context) || !memory::peek(context + abi::context_flags, flags) || (flags & abi::disabled_query) ||
        !memory::peek(context + abi::context_position, center) || !memory::peek(base + abi::query_half, half))
        return;
    {
        std::lock_guard lock(mutex);
        if (context != surface_context)
            return;
    }
    adapt_edges(cache + abi::edge_data, center, half);
}
// Only an original, local gather can be paired with the immediately following
// grind evaluator. Do not infer a skater from proximity, held tools or placements.
candidate::Observation edge_sample(std::uintptr_t cache, std::uint64_t pair) noexcept {
    candidate::Observation sample;
    sample.world = edge_world.load(std::memory_order_acquire);
    auto& owner = sample.owner;
    std::uintptr_t update{}, receiver{}, attached_cache{}, parent{};
    std::uint32_t flags{};
    if (!world_live.load(std::memory_order_acquire) || !cache || !no_bail_skater(owner) ||
        owner.base != edge_image || !owner.context || !owner.core ||
        !memory::peek(owner.core + abi::core_update, update) || !update ||
        !memory::peek(update, parent) || parent != owner.context ||
        !memory::peek(update + abi::update_cache, attached_cache) || attached_cache != cache ||
        !memory::peek(cache, parent) || parent != owner.context ||
        !memory::peek(update + abi::update_receiver, receiver) || !receiver ||
        !memory::peek(receiver, parent) || parent != owner.context ||
        !memory::peek(receiver + abi::receiver_cache, attached_cache) || attached_cache != cache ||
        !memory::peek(owner.core + addr::arcade_grind_transition::active_actor, sample.actor) || !sample.actor ||
        !memory::peek(sample.actor, sample.actor_table) ||
        !memory::peek(parent + addr::skater_state::physics_state_offset, sample.state) ||
        !memory::peek(parent + abi::context_family, sample.family) ||
        !memory::peek(parent + abi::context_flags, flags))
        return {};
    if (!memory::peek(cache + abi::edge_data, sample.count) || sample.count > 100)
        sample.count = UINT32_MAX;
    sample.disabled = (flags & abi::disabled_query) != 0;
    sample.at = GetTickCount64();
    sample.policy = control_program::rail_entry(owner, sample.at);
    sample.pair = pair;
    sample.cache = cache;
    sample.receiver = receiver;
    return sample;
}
bool solo_launch() noexcept {
    return candidate_active.load(std::memory_order_acquire) && launch_ready.load(std::memory_order_acquire) &&
        world_live.load(std::memory_order_acquire) && !multiplayer_session_active() && !competition_stock_physics();
}
constexpr auto read_launch = [](std::uintptr_t location, auto& value) { return memory::peek(location, value); };
void adjust_launch(std::uintptr_t packet, int frames, std::uintptr_t shift, float limit) {
    const auto saved = GetLastError();
    const auto prior = std::exchange(launch_sample, {});
    if (!prior.sample.pair || !solo_launch() || !packet || !shift ||
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()) != edge_image + abi::launch_return) {
        SetLastError(saved);
        return adjust_original(packet, frames, shift, limit);
    }
    const auto current = edge_sample(prior.sample.cache, prior.sample.pair);
    const candidate::Takeoff live{current, candidate::launch_row(current, true, read_launch)};
    candidate::Contribution term{};
    term.frames = frames;
    term.limit = limit;
    const bool known = prior.sample.owner == current.owner &&
        memory::peek(packet + abi::packet_velocity, term.velocity) && memory::peek(shift, term.shift) &&
        memory::peek(packet + abi::packet_dt, term.dt);
    bool unassisted = false;
    if (known && candidate::suppress_adjustment(prior, live, packet, term)) {
        auto latest = current;
        latest.at = GetTickCount64();
        latest.policy = control_program::rail_entry(current.owner, latest.at);
        unassisted = candidate::unaided_takeoff(prior.sample, latest) && solo_launch();
    }
    if (unassisted)
        control_program::note_unaided_launch(current.owner, prior.sample.policy, GetTickCount64(),
                                             {term.shift[0], term.shift[1], term.shift[2]}, term.seconds(),
                                             {term.velocity[0], term.velocity[1], term.velocity[2]});
    SetLastError(saved);
    adjust_original(packet, frames, shift, unassisted ? 0.0f : limit);
#if defined(DINGOSDK_DEV_TOOLS)
    const auto returned = GetLastError();
    auto& trace = rail_probe::adjustment;
    if (trace.pair == prior.sample.pair) {
        trace.invoked = true;
        trace.suppressed = unassisted;
        trace.same_row = live.row.object && live.row == prior.row && packet == live.row.object + abi::first_packet;
        trace.same_poll = prior.sample.policy == current.policy;
        trace.dt = term.dt;
        trace.frames = frames;
        trace.limit = limit;
        trace.before = term.velocity;
        trace.shift = term.shift;
        trace.known = known && memory::peek(packet + abi::packet_velocity, trace.after);
    }
    SetLastError(returned);
#endif
}
void edges_hook(std::uintptr_t cache) {
    const auto saved = GetLastError();
    latest_gather = {};
    launch_sample = {};
#if defined(DINGOSDK_DEV_TOOLS)
    rail_probe::adjustment = {};
#endif
    const bool watch = candidate_active.load(std::memory_order_acquire) &&
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()) == edge_image + abi::gather_call + 5;
    const auto before = watch ? edge_sample(cache, 1 + next_pair.fetch_add(1, std::memory_order_relaxed))
                              : candidate::Observation{};
#if defined(DINGOSDK_DEV_TOOLS)
    if (before.matches_owner())
        rail_probe::edge(before.owner, false, before.count, before.pair, before.disabled);
#endif
    SetLastError(saved);
    edges_original(cache);
    const auto returned = GetLastError();
    moving_edges(cache);
    latest_gather = {};
    if (before.matches_owner()) {
        const auto after = edge_sample(cache, before.pair);
        if (after.matches_owner() && before.owner == after.owner && before.world == after.world &&
            before.receiver == after.receiver && before.state == after.state && before.family == after.family &&
            before.actor == after.actor && before.actor_table == after.actor_table &&
            before.policy.state == after.policy.state &&
            before.policy.session == after.policy.session && before.policy.controller == after.policy.controller &&
            before.policy.owner_generation == after.policy.owner_generation && before.policy.step == after.policy.step) {
            latest_gather = after;
            // The contact veto still consumes the latest intent. Launch
            // assistance needs uninterrupted evidence across the gather.
            if (after.policy.unassisted_launch && !candidate::same_launch_input(before, after)) {
                latest_gather.policy.unassisted_launch = false;
                latest_gather.policy.unassisted_epoch = 0;
            }
#if defined(DINGOSDK_DEV_TOOLS)
            rail_probe::edge(after.owner, true, after.count, after.pair, after.disabled);
#endif
        }
    }
    SetLastError(returned);
}
bool edge_query_hook(std::uintptr_t registry, const float* bounds, std::uintptr_t out);
template <std::size_t N> bool matches(std::uintptr_t address, const std::array<unsigned char, N>& expected);
// Edges where he comes down. In the air the game looks only 1.2 m around him, so over a kerb
// it sees none until the last step. Ask its box search about the places the program names, in
// the same step as the game's own search and into a list of our own.
void look_ahead(const candidate::Observation& live) noexcept {
    const auto search = control_program::rail_search(live.owner);
    if (!search || live.disabled)
        return;
    std::uintptr_t registry{};
    if (!memory::peek(edge_image + abi::edge_registry, registry) || !registry)
        return;
    // With placements the search is hooked, and the hook adds their edges.
    const bool hooked = placement_active.load(std::memory_order_acquire);
    if (!hooked && !matches(edge_image + abi::edge_query, abi::edge_query_prefix))
        return;
    const auto query = hooked ? &edge_query_hook : reinterpret_cast<bool (*)(std::uintptr_t, const float*, std::uintptr_t)>(edge_image + abi::edge_query);
    alignas(16) static thread_local std::array<std::byte, abi::edge_list> list;
    static thread_local std::array<control_program::RailEdge, control_program::RailSearch::most_edges> found;
    std::size_t count = 0;
    const auto out = reinterpret_cast<std::uintptr_t>(list.data());
    for (const auto& center : search->centers) {
        constexpr float half = control_program::RailSearch::half;
        alignas(16) const std::array<float, 8> bounds{center[0] - half, center[1] - half, center[2] - half, 0,
                                                      center[0] + half, center[1] + half, center[2] + half, 0};
        std::uint32_t edges{};
        std::memcpy(list.data(), &edges, sizeof edges);
        if (!query(registry, bounds.data(), out))
            continue;
        std::memcpy(&edges, list.data(), sizeof edges);
        for (std::uint32_t i = 0; edges <= 100 && i < edges && count < found.size(); ++i) {
            placement_geometry::Edge edge{};
            std::memcpy(&edge, list.data() + abi::edge_data + i * sizeof(edge), sizeof edge);
            if (placement_geometry::finite(edge))
                found[count++] = {placement_geometry::xyz(edge.from), placement_geometry::xyz(edge.to)};
        }
    }
    control_program::note_rail_edges(live.owner, search->id, {found.data(), count});
}
std::uintptr_t candidate_hook(std::uintptr_t receiver, std::uintptr_t output, std::uint8_t mode) {
    const auto saved = GetLastError();
    launch_sample = {};
    const auto gathered = std::exchange(latest_gather, {});
    const bool matched = gathered.matches_owner() && receiver == gathered.receiver && output &&
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()) == edge_image + abi::evaluate_call + 5;
    const auto live = matched ? edge_sample(gathered.cache, gathered.pair) : candidate::Observation{};
    const bool empty = candidate::withhold(gathered, live);
#if defined(DINGOSDK_DEV_TOOLS)
    if (live.matches_owner()) {
        rail_probe::GroundOffer offer{};
        if (live.state == 100 && live.count && live.count <= 100) {
            offer.mode = mode;
            // The cache holds the list at edge_data, the list its first edge
            // at edge_data again. Use the same layout as moving_edges.
            const auto list = live.cache + abi::edge_data;
            for (auto& segment : offer.edges) {
                if (offer.sampled == live.count)
                    break;
                placement_geometry::Edge edge{};
                if (memory::peek(list + abi::edge_data + offer.sampled * sizeof(edge), edge) &&
                    placement_geometry::finite(edge))
                    segment = {placement_geometry::xyz(edge.from), placement_geometry::xyz(edge.to), true};
                ++offer.sampled;
            }
        }
        // Lab only. Reuse the exact segment sampled at the evaluator.
        if (!empty && live.count == 1 && offer.sampled == 1 && offer.edges[0].known &&
            live.policy.state == 100 && live.policy.decision == control_program::RailEntryDecision::allow &&
            candidate::matched_approach(gathered, live) && !multiplayer_session_active())
            control_program::note_ground_edge(live.owner, live.policy, live.at,
                                              offer.edges[0].from, offer.edges[0].to);
        rail_probe::candidate(live.owner, false, live.count, live.pair, empty, live.policy, &offer);
    }
#endif
    SetLastError(saved);
    const auto result = candidate::invoke(candidate_original, receiver, output, mode, live.owner.context, empty);
    const auto returned = GetLastError();
    if (live.matches_owner() && live.family == 200 && solo_launch())
        look_ahead(live);
    if (live.state == 103 && !live.count && candidate::same_approach(gathered, live) && solo_launch()) {
        const auto after = edge_sample(live.cache, live.pair);
        if (candidate::same_approach(live, after) &&
            (gathered.policy == live.policy || candidate::same_launch_input(gathered, live)) &&
            (after.policy == live.policy || candidate::same_launch_input(live, after)))
            launch_sample = {after, candidate::launch_row(after, false, read_launch)};
#if defined(DINGOSDK_DEV_TOOLS)
        auto& trace = rail_probe::adjustment;
        trace = {};
        trace.pair = live.pair;
        trace.owner = live.policy.owner_generation;
        trace.session = live.policy.session;
        trace.step = live.policy.step;
        trace.poll = live.policy.at;
        trace.slot = live.policy.controller;
        trace.pending = launch_sample.row.object != 0;
        trace.up = live.policy.unassisted_launch;
#endif
    }
#if defined(DINGOSDK_DEV_TOOLS)
    if (live.matches_owner())
        rail_probe::candidate(live.owner, true, empty ? 0u : live.count, live.pair, empty, live.policy);
#endif
    SetLastError(returned);
    return result;
}
// The game's edge query over a box: bounds is its min (floats 0-2) and max (floats 4-6); true when it
// found any.
bool edge_query_hook(std::uintptr_t registry, const float* bounds, std::uintptr_t out) {
    const auto result = edge_query_original(registry, bounds, out);
    std::array<float, 8> box{};
    Vec3 local{};
    if (!out || !world_live.load(std::memory_order_acquire) || !memory::peek(reinterpret_cast<std::uintptr_t>(bounds), box))
        return result;
    const Vec3 center{(box[0] + box[4]) * .5f, (box[1] + box[5]) * .5f, (box[2] + box[6]) * .5f};
    const Vec3 half{(box[4] - box[0]) * .5f, (box[5] - box[1]) * .5f, (box[6] - box[2]) * .5f};
    {
        std::lock_guard lock(mutex);
        if (!surface_context || !memory::peek(surface_context + abi::context_position, local) || distance2(center, local) > 100)
            return result;
    }
    adapt_edges(out, center, half);
    std::uint32_t count{};
    return memory::peek(out, count) && count > 0;
}
void friction_hook(std::uintptr_t grind, float first, float second, float third) {
    if (!world_live.load(std::memory_order_acquire) || multiplayer_session_active()) {
        friction_original(grind, first, second, third);
        return;
    }
    Support current;
    {
        std::lock_guard lock(mutex);
        current = supporting;
    }
    std::uintptr_t context{};
    std::uint32_t physics_state{};
    Vec3 velocity{};
    alignas(16) std::array<float, 4> moving{}, point{current.point[0], current.point[1], current.point[2], 0};
    const bool relative = current.context && GetTickCount64() <= current.at + 100 && memory::peek(grind + abi::grind_context, context) &&
                          context == current.context && memory::peek(context + addr::skater_state::physics_state_offset, physics_state) &&
                          physics_state >= 400 && physics_state < 500 && memory::peek(context + addr::skater_movement::context_velocity, velocity) &&
                          valid(&current.body) && point_velocity(&current.body, moving.data(), point.data()) == moving.data() &&
                          std::all_of(moving.begin(), moving.begin() + 3, [](float v) { return std::isfinite(v) && std::abs(v) < 45; });
    if (!relative) {
        friction_original(grind, first, second, third);
        return;
    }
    for (unsigned axis = 0; axis < 3; ++axis)
        reinterpret_cast<float*>(context + addr::skater_movement::context_velocity)[axis] = velocity[axis] - moving[axis];
    friction_original(grind, first, second, third);
    std::copy(velocity.begin(), velocity.end(), reinterpret_cast<float*>(context + addr::skater_movement::context_velocity));
}
template <std::size_t N> bool matches(std::uintptr_t address, const std::array<unsigned char, N>& expected) {
    std::array<unsigned char, N> bytes{};
    return memory::peek(address, bytes) && bytes == expected;
}
// Every call site the hooks tell apart by return address is still a direct call (E8 rel32) to the
// function hooked, so a return address of site + 5 means that caller and no other.
template <std::size_t N> bool calls(const std::array<std::uintptr_t, N>& sites, std::uintptr_t target) {
    return std::all_of(sites.begin(), sites.end(), [&](std::uintptr_t site) {
        std::array<unsigned char, 5> call{};
        std::int32_t offset{};
        if (!memory::peek(base + site, call) || call[0] != 0xe8)
            return false;
        std::memcpy(&offset, call.data() + 1, sizeof offset);
        return site + 5 + static_cast<std::intptr_t>(offset) == target;
    });
}
// Placement physics and the input observer can start in either order. Once
// prepared, verify relay ownership instead of comparing already hooked bytes.
bool prepare_gather(std::uintptr_t image) {
    if (edge_image)
        return edge_image == image && edges_original;
    if (!image || !matches(image + abi::edges, abi::edges_prefix) ||
        hook_prepare(reinterpret_cast<void*>(image + abi::edges), reinterpret_cast<void*>(&edges_hook),
                     reinterpret_cast<void**>(&edges_original)) != HookOk)
        return false;
    edge_image = image;
    return true;
}
template <class Ranges> bool verified_consumer(std::uintptr_t image, const Ranges& ranges) {
    std::array<unsigned char, 192> bytes{};
    for (auto code : ranges) {
        if (!code.size || code.size > bytes.size() || !memory::peek_bytes(image + code.rva, bytes.data(), code.size))
            return false;
        std::uint64_t hash = 14695981039346656037ULL;
        for (unsigned i = 0; i < code.size; ++i)
            hash = (hash ^ bytes[i]) * 1099511628211ULL;
        if (hash != code.fingerprint)
            return false;
    }
    return true;
}
} // namespace
bool start_edges(std::uintptr_t image) noexcept {
    try {
        std::lock_guard lock(edge_install);
        if (candidate_active.load(std::memory_order_acquire))
            return edge_image == image;
        if (!image || !verified_consumer(image, abi::edge_code) || !prepare_gather(image))
            return false;
        auto* evaluator = reinterpret_cast<void*>(image + abi::evaluate);
        if (!candidate_original && hook_prepare(evaluator, reinterpret_cast<void*>(&candidate_hook),
                                                reinterpret_cast<void**>(&candidate_original)) != HookOk)
            return false;
        if (hook_queue_enable(reinterpret_cast<void*>(image + abi::edges)) != HookOk ||
            hook_queue_enable(evaluator) != HookOk || hook_apply_queued() != HookOk)
            return false;
        candidate_active.store(true, std::memory_order_release);
        return true;
    } catch (...) {
        return false;
    }
}
// Install independently. An unavailable launch hook must not disable either
// existing contact veto or alter the placement and collision paths.
bool start_launch(std::uintptr_t image) noexcept {
    try {
        std::lock_guard lock(edge_install);
        if (!image || image != edge_image || !candidate_active.load(std::memory_order_acquire)) return false;
        if (launch_ready.load(std::memory_order_acquire)) return true;
        if (!matches(image + abi::launch_adjust, abi::launch_adjust_prefix) ||
            !verified_consumer(image, abi::launch_code)) return false;
        HookBatch batch;
        auto* target = reinterpret_cast<void*>(image + abi::launch_adjust);
        if (!adjust_original && hook_prepare(target, reinterpret_cast<void*>(&adjust_launch),
                                           reinterpret_cast<void**>(&adjust_original)) != HookOk) return false;
        if (hook_queue_enable(target) != HookOk || hook_apply_queued() != HookOk) {
            // A failed transaction keeps its queue. Do not leave this
            // optional target behind for an unrelated feature to retry.
            if (hook_remove(target) == HookOk) adjust_original = nullptr;
            return false;
        }
        launch_ready.store(true, std::memory_order_release);
        return true;
    } catch (...) { return false; }
}
bool start(std::uintptr_t image_base) {
    if (attempted)
        return ready;
    attempted = true;
    base = image_base;
    const auto& movement = addr::park_editor::movement_contracts;
    if (!base || !matches(base + abi::select, abi::select_prefix) || !matches(base + abi::finish, abi::finish_prefix) ||
        !matches(base + abi::pose, abi::pose_prefix) || !matches(base + abi::friction, abi::friction_prefix) ||
        !matches(base + abi::point_velocity, abi::point_velocity_prefix) || !matches(base + abi::shape_body, abi::shape_body_prefix) ||
        !matches(base + abi::edge_query, abi::edge_query_prefix) ||
        !matches(base + abi::chain, abi::chain_prefix) || !matches(base + physics::motion_type, physics::motion_type_prefix) ||
        !matches(base + physics::body_pose, physics::body_pose_prefix) ||
        !matches(base + addr::local_placements::object_root, addr::local_placements::object_root_prefix) ||
        !matches(base + movement[2].rva, movement[2].bytes) || !calls(abi::transform_calls, movement[2].rva) ||
        !calls(abi::moving_calls, physics::motion_type) || !calls(abi::material_calls, physics::motion_type))
        return false;
    const auto& validity = addr::remote_collision::body_valid;
    if (!matches(base + validity.rva, validity.bytes))
        return false;
    valid = reinterpret_cast<decltype(valid)>(base + validity.rva);
    body_pose = reinterpret_cast<decltype(body_pose)>(base + physics::body_pose);
    point_velocity = reinterpret_cast<decltype(point_velocity)>(base + abi::point_velocity);
    shape_body = reinterpret_cast<decltype(shape_body)>(base + abi::shape_body);
    if (!valid)
        return false;
    struct Hook {
        std::uintptr_t rva;
        void* replacement;
        void** original;
    };
    const std::array hooks{
        Hook{abi::select, reinterpret_cast<void*>(&select_hook), reinterpret_cast<void**>(&select_original)},
        Hook{abi::finish, reinterpret_cast<void*>(&finish_hook), reinterpret_cast<void**>(&finish_original)},
        Hook{abi::pose, reinterpret_cast<void*>(&pose_hook), reinterpret_cast<void**>(&pose_original)},
        Hook{abi::friction, reinterpret_cast<void*>(&friction_hook), reinterpret_cast<void**>(&friction_original)},
        Hook{abi::edge_query, reinterpret_cast<void*>(&edge_query_hook), reinterpret_cast<void**>(&edge_query_original)},
        Hook{abi::chain, reinterpret_cast<void*>(&chain_hook), reinterpret_cast<void**>(&chain_original)},
        Hook{physics::motion_type, reinterpret_cast<void*>(&motion_hook), reinterpret_cast<void**>(&motion_original)},
        Hook{addr::local_placements::object_root, reinterpret_cast<void*>(&root_hook), reinterpret_cast<void**>(&root_original)},
        Hook{movement[2].rva, reinterpret_cast<void*>(&transform_hook), reinterpret_cast<void**>(&transform_original)}};
    std::lock_guard lock(edge_install);
    if (!prepare_gather(base))
        return false;
    HookBatch batch;
    for (const auto& hook : hooks)
        if (hook_prepare(reinterpret_cast<void*>(base + hook.rva), hook.replacement, hook.original) != HookOk)
            return false;
    for (const auto& hook : hooks)
        if (hook_queue_enable(reinterpret_cast<void*>(base + hook.rva)) != HookOk)
            return false;
    if (hook_queue_enable(reinterpret_cast<void*>(base + abi::edges)) != HookOk)
        return false;
    ready = hook_apply_queued() == HookOk;
    placement_active.store(ready, std::memory_order_release);
    return ready;
}
void publish(const std::map<std::uint64_t, Published>& roots) {
    std::lock_guard lock(mutex);
    published = world_live.load(std::memory_order_acquire) ? roots : std::map<std::uint64_t, Published>{};
    surfaces.clear();
    for (const auto& [entity, p] : roots) {
        (void)entity;
        if (p.surface)
            surfaces[p.body] = p.id;
    }
    if (!surfaces.contains(supporting.body))
        supporting = {};
    if (surfaces.empty())
        surface_context = 0;
    std::erase_if(selected, [](const auto& e) { return !published.contains(e.first); });
}
void edited(std::uint64_t entity, const Pose& pose, bool committed) {
    if (!finite(pose))
        return;
    std::lock_guard lock(mutex);
    const auto at = published.find(entity);
    if (at != published.end() && edits.size() < 4096)
        edits.push_back({at->second.id, pose, committed});
}
bool pending(std::uint64_t id) {
    std::lock_guard lock(mutex);
    return std::any_of(edits.begin(), edits.end(), [&](const Edit& edit) { return edit.id == id; }) ||
           std::any_of(selected.begin(), selected.end(), [&](const auto& e) {
               const auto at = published.find(e.first);
               return at != published.end() && at->second.id == id;
           });
}
Inbox drain() {
    std::lock_guard lock(mutex);
    Inbox result;
    result.edits = std::exchange(edits, {});
    std::erase_if(selected, [](const auto& e) { return !selection_contains(e.second, e.first); });
    for (const auto& [entity, controller] : selected) {
        (void)controller;
        const auto at = published.find(entity);
        if (at != published.end())
            result.selected.insert(at->second.id);
    }
    return result;
}
void support(std::uintptr_t context, bool enabled, Body body, Vec3 point) {
    std::lock_guard lock(mutex);
    surface_context = enabled ? context : 0;
    supporting = {enabled && body.world ? context : 0, body, point, GetTickCount64()};
}
void reset() {
    std::lock_guard lock(mutex);
    published.clear();
    surfaces.clear();
    selected.clear();
    edits.clear();
    cached_edges.clear();
    cached_chains.clear();
    surface_context = 0;
    supporting = {};
}
void world_gone() noexcept {
    world_live.store(false, std::memory_order_release);
    edge_world.fetch_add(1, std::memory_order_acq_rel);
    try {
        reset();
        std::lock_guard lock(mutex);
        chains_retired = true;
    } catch (...) {
    }
}
void world_ready() noexcept {
    try {
        std::lock_guard lock(mutex);
        if (chains_retired) {
            chain_storage.clear();
            chain_edge_count = 0;
            chains_retired = false;
        }
    } catch (...) {
    }
    world_live.store(true, std::memory_order_release);
}
bool world_current() noexcept { return world_live.load(std::memory_order_acquire); }
} // namespace dingosdk::placement_adapters
