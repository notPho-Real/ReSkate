#pragma once
#include "rail_candidate.h"
#include "Engine/Game/Build/20260929/trajectory.h"
#include "Engine/Game/Build/20260929/grind_target.h"
#include <array>
#include <cmath>

namespace dingosdk::placement_adapters::candidate {
namespace trajectory = game::build::v20260929::trajectory;
struct LaunchRow {
    std::uintptr_t object{},target{};
    std::uint16_t rows{};
    bool operator==(const LaunchRow&) const = default;
};
// The original contact evaluator has just returned. The pending row has not
// been scored yet. At adjustment the same object is inside the first pass.
// A selected, airborne, active, foreign or refined trajectory stays native.
template<class Read>
LaunchRow launch_row(const Observation& observation, bool scoring, Read read) noexcept {
    namespace target_layout = game::build::v20260929::grind_target;
    namespace actors = game::build::v20260929::arcade_grind_transition;
    const auto& owner = observation.owner;
    LaunchRow out{};
    std::uintptr_t context{},root{},winning_row_address{};
    std::uint32_t flags{},edges{};
    std::uint16_t pass{},index{};
    std::uint8_t pending{},chosen{},row_is_ready{},alternate{},accepted{},update{},refine{},contact{},targeting{},found{};
    if (!observation.matches_owner() || observation.state != 103 || observation.family != 100 ||
        observation.policy.state != 103 || observation.count || observation.disabled ||
        attached_or_unknown(observation) ||
        observation.actor_table!=owner.base+contract::pop_vtable ||
        !read(owner.core+contract::pop_actor,context) || context!=observation.actor ||
        !read(owner.rig,context) || context!=owner.context ||
        !read(owner.core+actors::core_context,context) || context!=owner.context ||
        !read(observation.actor+actors::actor_context,context) || context!=owner.context ||
        !read(owner.context+target_layout::request_flags,flags) || (flags & target_layout::requested_mask) ||
        !read(owner.context+target_layout::contact_pair,contact) || contact ||
        !read(owner.core+target_layout::root,root) || !root ||
        !read(root+target_layout::target,out.target) || !out.target ||
        !read(out.target+target_layout::targeting,targeting) || targeting ||
        !read(owner.core+trajectory::core_object,out.object) || !out.object || out.object%8)
        return {};
    const auto object = out.object;
    if (!read(observation.actor+contract::pop_trajectory,context) || context!=object ||
        !read(object+trajectory::object_context,context) || context!=owner.context ||
        !read(object+trajectory::curve_selected,chosen) || chosen ||
        !read(object+trajectory::query_pending,pending) || pending!=(scoring?0:1) ||
        !read(object+contract::air_update,update) || update ||
        !read(object+contract::refinement,refine) || refine ||
        !read(object+contract::accepted_edge,accepted) || accepted ||
        !read(object+contract::pass_index,pass) || pass!=(scoring?1:0) ||
        !read(object+contract::winner_index,index) || index!=(scoring?0:UINT16_MAX) ||
        !read(object+contract::row_count,out.rows) || !out.rows || out.rows>16 ||
        !read(object+contract::alternate_row,alternate) || alternate ||
        // Completion can occur between the nearby gather and scoring.
        !read(object+contract::row_ready,row_is_ready) || row_is_ready>1 || (scoring && !row_is_ready))
        return {};
    if (scoring && (!read(object+contract::winning_row,winning_row_address) || winning_row_address ||
        !read(object+contract::has_edges,found) || found!=1 ||
        !read(object+contract::projected_edges,edges) || !edges || edges>100))
        return {};
    return out;
}
struct Takeoff {
    Observation sample{};
    LaunchRow row{};
};
using MotionVector = std::array<float,4>;
struct Contribution {
    MotionVector velocity{},shift{};
    int frames{};
    float dt{},limit{};
    float seconds() const noexcept {return static_cast<float>(frames)*dt;}
    bool valid() const noexcept {
        if (frames<=0 || limit!=999.f || !(dt>=.001f && dt<=.1f)) return false;
        float length_squared{};
        for (std::size_t i=0;i<shift.size();++i) {
            const float rate=shift[i]/(static_cast<float>(frames)*dt);
            if (!std::isfinite(rate) || !std::isfinite(velocity[i])) return false;
            if (i<3) length_squared+=rate*rate;
        }
        return std::isnormal(length_squared);
    }
};
// Reduce only the native rail displacement limit. Preserve caller-owned
// displacement, endpoint, duration, target, stance and normal landing solver.
inline bool suppress_adjustment(const Takeoff& prior, const Takeoff& current, std::uintptr_t packet,
                                const Contribution& term) noexcept {
    return prior.row.object && prior.row==current.row && packet==prior.row.object+contract::first_packet &&
        unaided_takeoff(prior.sample,current.sample) && term.valid();
}
}
