#pragma once
#include "arcade_stance_input.h"
#include "arcade_native_input_state.h"
#include "Extension/Skater/no_bail.h"
#if defined(DINGOSDK_DEV_TOOLS)
#include "Engine/Game/Skater/native_actor_observation.h"
#include "arcade_launch_observation.h"
#endif

namespace dingosdk::native_animation_jobs {struct Client;}
namespace dingosdk::arcade_mode {
struct InputRequest;
struct MotionCleanupProof;
namespace native_stance {
native_animation_jobs::Client animation_client() noexcept;
void tick(std::uintptr_t image,bool gameplay) noexcept;
// Original local physics callback only; readable means the existing physics
// reader has authenticated the supported body-transform contract.
void observe_physics(const NoBailSkater&,const InputNativeContext&,bool readable,float seconds=0,
                     const MotionCleanupProof& cleanup={}) noexcept;
bool available() noexcept;
bool request(const NoBailSkater&,const InputRequest&,const InputNativeContext&,std::uint64_t now) noexcept;
StanceControl controls(const NoBailSkater&,const InputNativeContext&,std::uint64_t now,std::uint64_t tick) noexcept;
void delivered(const NoBailSkater&,const InputNativeContext&,StanceControl,std::uint16_t final_buttons,
               std::uint64_t now,std::uint64_t tick) noexcept;
// Withdraw only an in-flight RT request for a competing native action.
void cancel_pending() noexcept;
// Mode/controller withdrawal also restores any completed owned stance pose.
// Explicit mode reset separately closes the development-only physical probe.
void cancel() noexcept;
#if defined(DINGOSDK_DEV_TOOLS)
// Bounded observation of native property producers, including Arcade OFF.
bool capture_producers(unsigned milliseconds) noexcept;
// Read-only scopes on the existing PTM callbacks, independent of input leases.
LaunchProbeTicket before_launch_evaluate(std::uintptr_t ptm,std::uintptr_t context,float delta) noexcept;
LaunchCommitTicket before_launch_commit(std::uintptr_t path,std::uintptr_t result,bool contaminated) noexcept;
void after_launch_commit(const LaunchCommitTicket&,bool committed) noexcept;
void after_launch_evaluate(LaunchProbeTicket&,std::uintptr_t context) noexcept;
// Passive extensions of the existing shared ActorController hooks. A ticket
// cannot attach to a later capture or a replacement native actor/model.
struct ActorProbeTicket {
    NativeActorObservation before{};
    std::uint64_t epoch{},ms{};
    float delta{};
};
void observed_actor_initialized(std::uintptr_t actor,float start_tick,
                                std::uintptr_t view,std::uintptr_t parameters) noexcept;
ActorProbeTicket before_actor_evaluate(std::uintptr_t actor,std::uintptr_t context,float delta) noexcept;
void after_actor_evaluate(const ActorProbeTicket&,std::uintptr_t context) noexcept;
#endif
}
}
