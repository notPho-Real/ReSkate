#pragma once
#include "Engine/Game/Skater/held_flip.h"
#include "no_bail.h"

// Read-only native actor observation, using the existing Initialize/Evaluate
// hook chain. Sessions isolate clients; no call creates or changes an actor.
namespace dingosdk::skater_actions::held_flips {
std::uint64_t acquire_session() noexcept;
void release_session(std::uint64_t session) noexcept;
void tick(std::uint64_t session,std::uintptr_t image,bool permitted) noexcept;
skater_control::HeldFlipObservation observe(std::uint64_t session,const NoBailSkater&,std::uint64_t now) noexcept;
void initialized(std::uintptr_t actor,std::uintptr_t view) noexcept;
struct Evaluation {std::uintptr_t actor{};float before{};std::uint64_t serial{};};
Evaluation before_evaluate(std::uintptr_t actor,std::uintptr_t context,float delta) noexcept;
void after_evaluate(Evaluation,std::uintptr_t context,float delta) noexcept;
}
