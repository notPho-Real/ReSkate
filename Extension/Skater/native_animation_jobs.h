#pragma once
#include "Engine/Game/Skater/native_pose_job.h"
#include "Extension/Skater/no_bail.h"

namespace dingosdk::native_animation_jobs {
// Internal native-code callbacks only. No plugin VM may run on this worker.
// Pointers and the continuation are borrowed until visit returns.
struct Job {
    NoBailSkater owner{};
    NativePoseJob native{};
    std::uint64_t serial{};
};
using Compose=std::optional<std::uintptr_t>(*)(void*,const NativePoseSubmissionArguments&,
                                             const NativePoseSource&) noexcept;
class Submission {
public:
    virtual NativePoseSubmissionResult finish(void* context=nullptr,Compose compose=nullptr) noexcept=0;
protected:
    ~Submission()=default;
};
// Callback functions must have process lifetime. interested must be lock-free;
// visit must hold its transaction lock through finish to serialize OFF/release.
struct Client {
    bool (*interested)() noexcept{};
    void (*visit)(const Job&,Submission&) noexcept{};
    bool operator==(const Client&) const = default;
};
// Install once on the client thread after hooks initialize. One native client
// owns this composition boundary; another cannot replace it. No action is queued
// and no hook is installed until this is called. An unsupported image refuses.
bool start(std::uintptr_t base,Client client) noexcept;
}
