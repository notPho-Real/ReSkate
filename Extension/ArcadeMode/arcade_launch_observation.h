#pragma once
#if defined(DINGOSDK_DEV_TOOLS)
#include "arcade_native_input_state.h"
#include "Engine/Game/Skater/native_launch_selection.h"
#include "Engine/Game/Skater/native_launch_parent_observation.h"
#include <cmath>

namespace dingosdk::arcade_mode::native_stance {
enum class LaunchProbeStatus : unsigned {
    ready,foreign_view,owner_unavailable,ptm_unavailable,expired,owner_changed,selection_unavailable
};
struct LaunchProbeTicket {
    std::uint64_t epoch{},serial{},before_ms{},after_ms{};
    NativeLaunchScope scope{};
    NativeInputFrame physics_before{},physics_after{};
    std::optional<NativeLaunchPtmObservation> before{},after{};
    std::optional<std::int32_t> current_before{},current_after{};
    std::optional<NativeLaunchSelectionObservation> selection{};
    NativeLaunchParentScope parent_scope{};
    NativeLaunchParentObservation parent_before{},parent_after{};
    bool parent_interval_stable{};
    float delta{};
    unsigned commits{},committed{},unmatched_commits{};
    LaunchProbeStatus status{LaunchProbeStatus::owner_unavailable};
    bool contaminated{},selection_changed{},initialization{},advanced{};
};
struct LaunchCommitTicket {
    LaunchProbeTicket* parent{};
    std::uint64_t epoch{},serial{};
    std::uintptr_t path{},result{};
    std::optional<NativeLaunchSelectionObservation> before{};
};
// Separate from the ordinary-flip actuator TLS. Even an unavailable nested
// ticket suspends its parent; a foreign commit cannot attach to an outer PTM.
class LaunchProbeScope {
    inline static thread_local LaunchProbeScope* top_{};
    LaunchProbeScope* previous_;
    LaunchProbeTicket* ticket_;
public:
    explicit LaunchProbeScope(LaunchProbeTicket& ticket) noexcept
        :previous_(top_),ticket_(&ticket){top_=this;}
    ~LaunchProbeScope(){top_=previous_;}
    LaunchProbeScope(const LaunchProbeScope&)=delete;
    LaunchProbeScope& operator=(const LaunchProbeScope&)=delete;
    static LaunchProbeTicket* current() noexcept {return top_?top_->ticket_:nullptr;}
    static void contaminate() noexcept {
        for(auto* scope=top_;scope;scope=scope->previous_)scope->ticket_->contaminated=true;
    }
};
inline bool launch_ptm_identity(const NativeLaunchPtmObservation& a,
                                const NativeLaunchPtmObservation& b) noexcept {
    return a.scope==b.scope && a.asset==b.asset && a.asset_guid==b.asset_guid;
}
inline bool launch_selection_identity(const NativeLaunchSelectionObservation& a,
                                      const NativeLaunchSelectionObservation& b) noexcept {
    return launch_ptm_identity(a.ptm,b.ptm) &&
        a.path==b.path && a.database==b.database && a.clips==b.clips && a.clip==b.clip &&
        a.sequence==b.sequence && a.database_guid==b.database_guid && a.sequence_guid==b.sequence_guid &&
        a.clip_index==b.clip_index && a.selection_mirrored==b.selection_mirrored;
}
inline bool launch_physics_continuity(const NativeInputFrame& a,const NativeInputFrame& b) noexcept {
    return a.valid && b.valid && a.owner==b.owner && a.owner_generation &&
        a.owner_generation==b.owner_generation && a.physics_step && b.physics_step>=a.physics_step &&
        b.sampled_at>=a.sampled_at &&
        (b.physics_step!=a.physics_step || b.sampled_at==a.sampled_at);
}
inline void classify_launch_observation(LaunchProbeTicket& row) noexcept {
    row.initialization=false;row.advanced=false;
    if(!row.before || !row.after)return;
    const auto& a=*row.before;const auto& b=*row.after;
    const bool initialized=[](float duration) {return std::isfinite(duration) && duration>0 && duration<10000;}(b.duration);
    row.initialization=initialized && (!std::isfinite(a.duration) || a.duration<=0 ||
        a.duration>=10000 || a.duration!=b.duration);
    row.advanced=row.status==LaunchProbeStatus::ready && !row.initialization && !row.contaminated &&
        !row.selection_changed && row.selection && row.commits && row.committed==row.commits && !row.unmatched_commits &&
        row.current_before && row.current_after && *row.current_before>=0 && *row.current_before==*row.current_after &&
        launch_physics_continuity(row.physics_before,row.physics_after) &&
        launch_ptm_identity(a,b) && launch_ptm_identity(row.selection->ptm,a) &&
        launch_ptm_identity(row.selection->ptm,b) &&
        std::isfinite(row.delta) && row.delta>0 && initialized && a.duration==b.duration &&
        std::isfinite(a.tick) && std::isfinite(b.tick) && b.tick>a.tick;
}
}
#endif
