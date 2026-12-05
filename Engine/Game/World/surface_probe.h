#pragma once
#include "body_hit_identity.h"
#include <array>
#include <cmath>
#include <cstdint>

// Internal native query values. Context freshness belongs to its authenticated
// observation type; the execution adapter additionally checks thread, locks,
// world and local actor ownership before and after native calls.
// No native identity in this header is a plugin handle or memory interface.
namespace dingosdk::surface_probe {
using Vec = std::array<float, 3>;
using Shape = body_hit_identity::NativeHandle;
// A validated static native owner retains its kind: non-ECS0 or entity1.
// An unknown/zero entity ID alone never proves a static owner.
// Retain both native owner incarnation and shape-to-body association.
struct OwnerStamp {
    Shape body;
    std::uintptr_t store{};
    std::uint32_t index{UINT32_MAX}, generation{}, kind{};
    std::uint64_t value{};
    bool operator==(const OwnerStamp&) const = default;
};
// Internal immutable provenance carried from a query to the existing writer.
// Neither field is serialized to a plugin.
struct OwnedSurface {Shape shape;OwnerStamp owner;};
enum class Phase : std::uint8_t { unavailable, client, park, collision_response, motion_admission };
template<class Observation> struct Context {
    std::array<std::uintptr_t, 5> owner{};
    Observation native;
    std::uintptr_t client_context{}, world{};
    std::uint64_t world_generation{}, self_entity{}, self_generation{};
    Phase phase{};
    // Internal query binding; never exposed as plugin memory or handles.
    std::array<std::uintptr_t,4> self_binding{};
    bool operator==(const Context&) const = default;
    bool fresh(std::uint64_t now) const noexcept {
        return native.required && native.fresh(now) && client_context && world && world_generation &&
            self_entity && self_generation &&
            (phase == Phase::client || phase == Phase::park ||
             phase == Phase::collision_response || phase == Phase::motion_admission) &&
            owner[0] && owner[1] && owner[2] && owner[3] && owner[4];
    }
};
struct Segment { Vec start{}, end{}; };
struct Trace {
    const char* reason{"not_started"};
    const char* context_reason{"not_observed"};
    unsigned ray{}, attempt{}, hits{};
    Shape shape{};
    std::uint64_t entity{};
    Vec start{}, end{}, point{};
    float value{};
#if defined(DINGOSDK_DEV_TOOLS)
    const char* self_position_reason{"not_observed"};
    Vec self_position{};
    double self_position_residual{};
    bool self_position_known{};
#endif
};
}
