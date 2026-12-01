#pragma once
#include "arcade_input_policy.h"
#include "arcade_input_types.h"
#include "Engine/Game/Skater/rail_input.h"

namespace dingosdk::arcade_mode {
using RailAdapterMethod=skater_control::RailInputMethod;
using RailAdapterResult=skater_control::RailInputResult;
using RailAdapterPhase=skater_control::RailInputPhase;
using RailAdapterPad=skater_control::RailInputPad;
class RailAdapter : public skater_control::RailInput<InputNativeContext> {
public:
    using Base=skater_control::RailInput<InputNativeContext>;
    using Base::sample;
    using Base::observe;
    void reset() noexcept {*this={};}
    // Consumes a semantic handoff; it never reads a journal or recognizes a
    // physical level as a new command. The original deadline gates first issue.
    RailAdapterPad sample(const InputRailOutput& handoff, std::uint64_t now,
            bool enabled, bool admitted) noexcept {
        const auto& request = handoff.request;
        const auto retire = [&]() noexcept { cancel(); semantic_retired_ = true; };
        if (request.action != InputAction::rail_request || !handoff.held || !enabled) { retire(); return {}; }
        if (request.session < semantic_.session || (request.session == semantic_.session &&
            request.input_sequence < semantic_.input_sequence)) { retire(); return {}; }
        if (request.session != semantic_.session || request.input_sequence != semantic_.input_sequence) {
            cancel(); semantic_ = request; semantic_started_ = semantic_retired_ = false;
        } else if (request != semantic_) { retire(); return {}; }
        if (semantic_retired_) return {};
        if (!request.session || !request.input_sequence || request.control != 0x8000 || request.presses != 1 ||
            request.variant || request.modifier || request.form != InputForm::ordinary ||
            (request.context != InputContext::ground && request.context != InputContext::air && request.context != InputContext::rail) ||
            !native_.fresh(now) || !request.generations.owner || request.generations.owner != native_.generations.owner ||
            now < request.recognized_at || now < request.physical_pressed_at) { retire(); return {}; }
        if (semantic_started_ && (!active() || !admitted)) { retire(); return {}; }
        const bool occupied = handoff.blocked || handoff.occupied.owns_right_stick;
        if (occupied) { if (semantic_started_) retire(); return {}; }
        if (!semantic_started_) {
            if (!request.unbounded && (request.inclusive_deadline ? now > request.deadline : now >= request.deadline)) { retire(); return {}; }
            if (now < request.ready_at || !admitted || phase() == RailAdapterPhase::unavailable) return {};
            RailAdapterMethod method{};
            switch (request.direction) {
            case 0: method = RailAdapterMethod::align; break;
            case 8: method = RailAdapterMethod::nose_pressure; break;
            case 2: method = RailAdapterMethod::tail_pressure; break;
            default: retire(); return {};
            }
            // Accepted held actuation has no renewed recognition lease. Native
            // continuity, physical release and explicit admission end ownership.
            if (this->request(method,now,UINT64_MAX,true,true,false) != RailAdapterResult::started) return {};
            semantic_started_ = true;
        }
        return sample(now,true,true,true,false);
    }
private:
    InputRequest semantic_{};
    bool semantic_started_{},semantic_retired_{};
};
}
