#include "arcade_stance_jobs.h"
#include "arcade_native_stance.h"
#include "arcade_stance_pose_probe.h"
#include "Extension/Skater/native_animation_jobs.h"
#include <atomic>
#include <mutex>

namespace dingosdk::arcade_mode::stance_jobs {
namespace {
std::atomic<unsigned> selected{};
std::mutex startup_mutex;
native_animation_jobs::Client client(unsigned owner) noexcept {
    if(owner==1)return native_stance::animation_client();
#if defined(DINGOSDK_DEV_TOOLS)
    if(owner==2)return stance_pose_probe::animation_client();
#endif
    return {};
}
bool interested() noexcept {
    const auto current=client(selected.load(std::memory_order_acquire));
    return current.interested && current.interested();
}
void visit(const native_animation_jobs::Job& job,native_animation_jobs::Submission& submission) noexcept {
    const auto current=client(selected.load(std::memory_order_acquire));
    if(current.visit)current.visit(job,submission);
    else submission.finish();
}
void graph(const native_animation_jobs::Graph& value) noexcept {
    const auto current=client(selected.load(std::memory_order_acquire));
    if(current.graph)current.graph(value);
}
}
bool start(std::uintptr_t base,Owner owner) noexcept {
    const auto desired=owner==Owner::production?1u:2u;
    const auto next=client(desired);
    if(!base || !next.interested || !next.visit)return false;
    // Callback paths never acquire this startup lock. Native hook installation
    // can synchronize workers without holding either transaction's mutex.
    std::lock_guard lock(startup_mutex);
    const auto prior=selected.load(std::memory_order_acquire);
    const auto active=client(prior);
    if(prior!=desired && active.interested && active.interested())return false;
    if(!native_animation_jobs::start(base,{interested,visit,graph}))return false;
    selected.store(desired,std::memory_order_release);return true;
}
}
