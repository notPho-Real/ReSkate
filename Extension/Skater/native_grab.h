#pragma once
#include "no_bail.h"
#include "Engine/Game/Input/pad_output.h"
#include "native_gesture_playback.h"
#include "Engine/Game/Skater/grab_catalog.h"
#include <array>

namespace dingosdk::skater_actions::grabs {
// Process-lifetime native observers share the existing Initialize/Evaluate hooks.
// They cannot be registered by plugins and never call Lua at physics rate.
struct Evaluation {std::uintptr_t actor{};float before{};std::uint64_t serial{};unsigned index{};};
struct ActorObserver {
    void (*initialized)(std::uintptr_t,std::uintptr_t) noexcept{};
    Evaluation (*before)(std::uintptr_t,std::uintptr_t,float) noexcept{};
    void (*after)(Evaluation,std::uintptr_t,float) noexcept{};
    bool operator==(const ActorObserver&) const = default;
};
using Observers=std::array<ActorObserver,3>;
struct Lineage {std::uint64_t owner{},contact{},action{};bool operator==(const Lineage&) const = default;};
struct Flight {std::uint64_t number{},departure{};bool operator==(const Flight&) const = default;};
struct Request {
    Lineage generations{};
    Flight air_episode{};
    std::uint64_t physical_pressed_at{},physical_released_at{},recognized_at{},input_sequence{};
    std::int16_t direction{};
    unsigned presses{},form{},semantic{}; // Caller diagnostics only, never native selection.
    std::uint64_t released_sequence{},released_action{}; // Matching, already evaluated basic B in this flight.
    std::uint64_t released_publication_at{}; // First physics row publishing the predecessor.
    std::uint64_t published_prior_at{}; // Delayed B2 only. Exact evaluated_at already published for B1.
    bool keep_left_over{}; // Leave the last landing's grab family in place, as before.
    bool full_exit{}; // Hold on until the foot is back even when he lands first, as before.
};
// An evaluated actor can outlive a short button press. Only the matching
// controller request may consume this fact, never as permission to hold.
struct Delivery {
    NoBailSkater owner{};
    Lineage lineage{};
    Flight air{};
    std::uint64_t sequence{},evaluated_at{};
    unsigned profile{}; // One-based profile index, zero when unconfirmed.
};
Delivery delivery(std::uint64_t service) noexcept;
bool initializing(std::uint64_t service,std::uint64_t sequence) noexcept;
struct InputTrace {
    std::uint64_t ms{},origin_action{},current_action{};
    Request physical{};
    bool extra{},native_adapter{},retired{},native_owner{};
    unsigned failed_proofs{},gate{},disposition{},result{};
};
bool start(std::uintptr_t image,Observers required) noexcept;
std::uint64_t acquire_session() noexcept;
void release_session(std::uint64_t service) noexcept;
void tick(std::uint64_t service,bool permitted) noexcept;
bool available(std::uint64_t service) noexcept;
void cancel(std::uint64_t service) noexcept;
// Only the original control service can corroborate uninterrupted B2.
struct RefreshStep {std::uint64_t sequence{},step{},previous{};};
void refresh(std::uint64_t service,const NoBailSkater&,std::uint64_t episode,bool held,bool permitted,
             const RefreshStep& proof={}) noexcept;
bool request(std::uint64_t service,const NoBailSkater&,std::uint64_t episode,
    const Request&,const Profile*,bool held) noexcept;
bool fingerflip(std::uint64_t service,const NoBailSkater&,std::uint64_t episode,std::uint8_t,
    std::span<const StickStep>,std::uint64_t tick,bool mirror) noexcept;
Control controls(std::uint64_t service,const NoBailSkater&,std::uint64_t episode,std::uint64_t tick=0) noexcept;
bool continues(std::uint64_t service,const NoBailSkater&,std::uint64_t episode,Lineage,Flight) noexcept;
// Observers remain independent of the requesting session.
bool blocks_flip(const NoBailSkater&) noexcept;
void before_transition(std::uintptr_t view,float delta) noexcept;
void trace_input(const InputTrace&) noexcept;
}
