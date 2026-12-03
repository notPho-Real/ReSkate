#pragma once
#include "native_animation_graphs.h"
#include "Engine/Game/Skater/native_pose_job.h"
#include "Engine/Game/Skater/native_pose_root_rotation.h"
#include "Engine/Game/Skater/native_clip_pose.h"
#include "Engine/Game/Skater/native_pose_live_reflection.h"
#include "Engine/Game/Skater/native_bool_pair_commit.h"
#include "Engine/Game/Skater/native_resident_float.h"
#include "Extension/Skater/no_bail.h"
#include "Engine/Game/Skater/native_stateflow_mirroring.h"

namespace dingosdk::native_animation_jobs {
// Internal native-code callbacks only. No plugin VM may run on this worker.
// Pointers and the continuation are borrowed until visit returns.
struct Job {
    NoBailSkater owner{};
    NativePoseJob native{};
    std::uint64_t serial{},level_epoch{};
};
using Compose=std::optional<std::uintptr_t>(*)(void*,const NativePoseSubmissionArguments&,
                                             const NativePoseSource&) noexcept;
class Submission {
public:
    virtual NativePoseSubmissionResult finish(void* context=nullptr,Compose compose=nullptr) noexcept=0;
    template<class Function>
    NativePoseSubmissionResult finish(Function compose) noexcept {
        return finish(&compose,[](void* context,const auto& input,const auto& source) noexcept {
            return (*static_cast<Function*>(context))(input,source);
        });
    }
protected:
    ~Submission()=default;
};
// Callback functions must have process lifetime. interested must be lock-free;
// visit must hold its transaction lock through finish to serialize OFF/release.
// All owned native clip/controller references must be retired before visit
// returns. Borrowed resident-compartment assets may not escape this callback.
// Do not request level transitions or reenter the service from visit.
struct Graph {
    Job job{};
    NativeStateFlowObservation observed{};
    std::uintptr_t context{};
    float delta{};
};
struct Client {
    bool (*interested)() noexcept{};
    void (*visit)(const Job&,Submission&) noexcept{};
    // Optional borrowed pre-evaluation boundary, before the original graph runs.
    // Native objects cannot be accessed after return; identity values may be
    // retained as evidence. Foreign observed views are explicitly unattributed
    // and refuse graph mutation. It cannot sample clips or reenter the service.
    void (*graph)(const Graph&) noexcept{};
    bool operator==(const Client&) const = default;
};
// Only available inside this exact graph callback. The GUID is caller-selected,
// but all graph, active-child and local-view identities must authenticate.
std::optional<NativeStateFlowMirrorBinding> graph_mirroring(const Graph&,
    const std::array<std::uint32_t,4>& guid) noexcept;
NativeStateFlowMirrorReceipt commit_graph_mirroring(NativeStateFlowMirrorCommit&,
    const Graph&,const NativeStateFlowMirrorBinding&,std::uint64_t serial,bool target) noexcept;
// Authenticate the native Boolean publication contract during runtime startup,
// before SDK state-lookup instrumentation. This installs no hooks, queues no
// action and grants no owner/job authority. A failed first check stays refused;
// a later Detours jump is never accepted as a substitute fingerprint.
bool prepare_properties(std::uintptr_t base) noexcept;
// Install once on the client thread after hooks initialize. One native client
// owns this composition boundary; another cannot replace it. Property preparation
// must already have succeeded for the same image. No action is queued
// and no hook is installed until this is called. An unsupported image refuses.
bool start(std::uintptr_t base,Client client) noexcept;
// Available only inside visit or graph for this exact owner/job and residency epoch.
// These operations neither infer physical stance nor enable an Arcade action.
// The caller serializes its commit object and supplies the original transaction
// serial. A publication receipt is evidence of one native property only.
// Current and default rotation from this exact local job's pose definition.
// Inherited pose providers remain unavailable to this local-frame operation.
std::optional<NativePoseRotationPair> read_root_rotations(const Job&,std::uint32_t joint) noexcept;
std::optional<bool> read_bool(const Job&,const char* name,const NativePropertyGuid&) noexcept;
// Occupied Boolean readback retains the supplying view. Callers requiring a
// local commitment must compare that view with this job's authenticated view.
std::optional<NativeBoolObservation> read_occupied_bool(const Job&,const char* name,const NativePropertyGuid&) noexcept;
// Read-only occupied graph control with its supplying view. An inherited
// value is identified explicitly; neither absence nor an asset default is zero.
std::optional<NativeFloatObservation> read_occupied_float(const Job&,const char* name,const NativePropertyGuid&) noexcept;
NativeBoolCommitReceipt commit_bool(NativeBoolCommit&,const Job&,const char* name,
    const NativePropertyGuid&,std::uint64_t serial,bool source,bool target) noexcept;
// Both sources must already be occupied in this exact local view. No stance
// policy is inferred. An attempted incomplete pair permanently quarantines its
// publisher; callers must not describe that outcome as an atomic rollback.
NativeBoolPairCommitReceipt commit_bool_pair(NativeBoolPairCommit&,const Job&,
    const std::array<const char*,2>& names,const std::array<NativeBoolChange,2>&,
    std::uint64_t serial) noexcept;
// Explicit read-only verification of two occupied targets, with the same exact
// owner/view/cell checks. Neither property may request a change; no setter
// receipt is synthesized. The caller separately attributes any preceding action.
NativeBoolPairCommitReceipt retain_bool_pair(NativeBoolPairCommit&,const Job&,
    const std::array<const char*,2>& names,const std::array<NativeBoolChange,2>&,
    std::uint64_t serial) noexcept;
// Connected to the existing authenticated client transition hook. Closing
// waits for in-flight composition and release before native asset teardown.
void before_level_transition(unsigned next) noexcept;
bool level_available() noexcept;
// The name is resolved within the current job's resident-asset lease. This
// accepts only a matching tagless clip owned by Static or Game, never a streamed asset.
// It neither caches a native asset pointer nor commits the player's stance.
// Compose this same original physical job through native reflection and an
// existing resident parent-frame configuration. No clip phase, native action,
// persistent stance or completion is implied. Owned data retires after finish.
NativePoseLiveReflectionResult reflect_original(NativePoseLiveReflection&,const Job&,Submission&,
    const char* parent_config_name,const NativePropertyGuid&,std::uint16_t lookup_compartment=6,
    NativePoseParentPolicy=NativePoseParentPolicy::convert) noexcept;
// A clip entrance blend from an already reflected original pose. Both operations
// share one original submission and keep distinct success/retirement receipts.
// This is required when an owned reflected configuration transitions back.
// source_parent_guid belongs to the reflected entrance; request.parent_guid
// independently selects destination conversion (empty keeps it inherited).
struct ReflectedClipResult {
    NativeClipPoseResult clip{};
    NativePoseLiveReflectionResult source{};
};
ReflectedClipResult sample_clip_from_reflected_original(NativeClipPoseSampler&,NativePoseLiveReflection&,
    const Job&,Submission&,const char* name,const NativeClipPoseRequest&,
    const char* parent_config_name,const NativePropertyGuid& source_parent_guid,
    NativePoseParentPolicy=NativePoseParentPolicy::convert) noexcept;
NativeClipPoseResult sample_clip(NativeClipPoseSampler&,const Job&,Submission&,
                                const char* name,const NativeClipPoseRequest&,const char* parent_config_name=nullptr) noexcept;
}
