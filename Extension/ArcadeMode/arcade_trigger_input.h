#pragma once
#include "arcade_input_events.h"
#include "Engine/Game/Input/press_claims.h"

namespace dingosdk::arcade_mode {
enum class TriggerOwner : std::uint8_t {
    none, setup, switch_stance, manual_pivot, landing_revert, transfer, cancelled
};
// This is provenance from the existing physical journal, not another edge
// sampler. The original context and native observation never follow the player
// into a later context. A retained edge may be qualified only by its own owner.
struct TriggerPress {
    InputEvent press{}, release{};
    InputContext context{};
    InputNativeContext native{};
    TriggerOwner owner{};
    std::uint64_t deadline{};
    bool released{};
    bool operator==(const TriggerPress&) const = default;
    explicit operator bool() const noexcept { return press.sequence!=0; }
    unsigned channel() const noexcept { return static_cast<unsigned>(press.token.code); }
    std::uint8_t mask() const noexcept { return *this && channel()<2 ? static_cast<std::uint8_t>(1u<<channel()) : 0; }
    bool held_for(std::uint64_t now,std::uint64_t duration) const noexcept {
        const auto end=released?release.at:now;
        return *this && end>=press.at && end-press.at>=duration;
    }
};
struct TriggerDecision {
    TriggerOwner owner{};
    // Original-edge deadline, never a polling-relative renewal. A reservation
    // consumes the edge too; the action adapter may wait for actual contact.
    std::uint64_t deadline{};
    bool ready{}; // False reserves the edge while awaiting actual native contact.
};
struct TriggerRouting {
    void* context{};
    TriggerDecision (*qualify)(void*,const TriggerPress&,const InputNativeContext&,std::uint64_t) noexcept{};
};
class TriggerJournal {
public:
    static constexpr std::uint64_t context_window_ms=500;
    void reset() noexcept { presses_.reset(); }
    void observe(InputHistory& history,InputContext context,const InputNativeContext& native) noexcept {
        presses_.observe(history.events(),
            [&](const InputEvent& event,TriggerOwner owner) noexcept {
                return TriggerPress{event,{},context,native,owner};
            },
            [&](std::span<const std::uint64_t> footprint) noexcept {
                return history.consume_sequences(footprint,InputConsumption::trigger);
            });
    }
    const TriggerPress& get(unsigned channel) const noexcept { return presses_.get(channel); }
    bool claim(unsigned channel,TriggerDecision decision,InputHistory& history,std::uint64_t now) noexcept {
        if(channel>=2 || decision.owner==TriggerOwner::none)return false;
        const auto& value=presses_.get(channel);
        if(!value || value.owner!=TriggerOwner::none || now<value.press.at)return false;
        if((decision.owner==TriggerOwner::setup && (channel!=0 ||
                (value.context!=InputContext::ground && value.context!=InputContext::balance && value.context!=InputContext::rail))) ||
           (decision.owner==TriggerOwner::switch_stance && (channel!=1 || value.context!=InputContext::ground)) ||
           (decision.owner==TriggerOwner::manual_pivot && (channel!=1 || value.context!=InputContext::balance)) ||
           (decision.owner==TriggerOwner::transfer && value.context!=InputContext::air) ||
           (decision.owner==TriggerOwner::landing_revert && value.context!=InputContext::air && value.context!=InputContext::ground))return false;
        if(decision.owner!=TriggerOwner::setup && decision.owner!=TriggerOwner::cancelled &&
           (now-value.press.at>context_window_ms || decision.deadline<now ||
            decision.deadline-value.press.at>context_window_ms))return false;
        return presses_.claim(channel,decision.owner,decision.deadline,now,
            [&](std::span<const std::uint64_t> footprint) noexcept {
                return history.consume_sequences(footprint,InputConsumption::trigger);
            });
    }
    std::uint8_t owned_held() const noexcept {
        std::uint8_t mask{};
        for(unsigned channel=0;channel<2;++channel) {
            const auto& value=get(channel);
            if(value && !value.released && value.owner!=TriggerOwner::none)mask|=value.mask();
        }
        return mask;
    }
private:
    input::PressClaims<TriggerPress,2> presses_{
        std::array{InputToken{InputSource::triggers,0,InputEdge::press},
                   InputToken{InputSource::triggers,1,InputEdge::press}},
        TriggerOwner::none,TriggerOwner::cancelled};
};
}
