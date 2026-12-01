#pragma once
#include "Engine/Game/Skater/native_pose_job.h"
#include "Engine/Game/Skater/native_clip_pose.h"
#include "Extension/Skater/no_bail.h"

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
// returns. Borrowed Game-compartment assets may not escape this callback.
// Do not request level transitions or reenter the service from visit.
struct Client {
    bool (*interested)() noexcept{};
    void (*visit)(const Job&,Submission&) noexcept{};
    bool operator==(const Client&) const = default;
};
// Install once on the client thread after hooks initialize. One native client
// owns this composition boundary; another cannot replace it. No action is queued
// and no hook is installed until this is called. An unsupported image refuses.
bool start(std::uintptr_t base,Client client) noexcept;
// Connected to the existing authenticated client transition hook. Closing
// waits for in-flight composition and release before native asset teardown.
void before_level_transition(unsigned next) noexcept;
bool level_available() noexcept;
// The name is resolved within the current job's resident-asset lease. This
// accepts only a matching tagless clip owned by Game, never a streamed asset.
// It neither caches a native asset pointer nor commits the player's stance.
NativeClipPoseResult sample_clip(NativeClipPoseSampler&,const Job&,Submission&,
                                const char* name,const NativeClipPoseRequest&) noexcept;
}
