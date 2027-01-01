#pragma once
#include "event_sequence.h"
#include "physical_controls.h"
#include "direction_projection.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace dingosdk::input {
// Bounded immutable recognition rules. The plugin chooses bindings and priority;
// this kernel uses the existing matcher over the caller's original journal.
// A match carries its whole footprint but never grants a native action.
class SequenceProgram {
public:
    // An empty value has no rules or controller actions. Public construction
    // also keeps optional<T> instantiation portable across the supported compilers.
    SequenceProgram()=default;
    static constexpr std::size_t maximum_rules=128, maximum_steps=6;
    static constexpr std::uint64_t maximum_window_ms=2000;
    struct Rule {
        std::uint32_t command{}, required_tags{}, forbidden_tags{};
        std::uint16_t priority{};
        std::array<ControlToken,maximum_steps> steps{};
        std::uint8_t count{};
        std::uint64_t window_ms{};
        bool allow_intervening{true},simultaneous{},inclusive_boundary{};
        bool opposed_axis{}; // Two original throws; qualification cannot mint edges.
    };
    template<std::size_t Capacity>
    struct Match {
        std::uint32_t command{};
        std::size_t rule{};
        EventMatch<Capacity> footprint{};
        explicit operator bool() const noexcept{return command!=0 && bool(footprint);}
    };
    static std::optional<SequenceProgram> make(std::span<const Rule> rules) noexcept {
        if(rules.empty() || rules.size()>maximum_rules)return std::nullopt;
        SequenceProgram program;
        for(const auto& rule:rules) {
            if(!rule.command || !rule.count || rule.count>maximum_steps ||
               !rule.window_ms || rule.window_ms>maximum_window_ms ||
               (rule.required_tags&rule.forbidden_tags))return std::nullopt;
            for(std::size_t i=0;i<rule.count;++i)if(!valid_token(rule.steps[i]))return std::nullopt;
            if(rule.opposed_axis) {
                const auto first=rule.steps[0],last=rule.steps[1];
                if(rule.count!=2 || !rule.allow_intervening || rule.simultaneous ||
                   first.source!=ControlSource::direction || last.source!=ControlSource::direction ||
                   first.edge!=ControlEdge::press || last.edge!=ControlEdge::press ||
                   !((first.code==8 && last.code==2) || (first.code==2 && last.code==8) ||
                     (first.code==6 && last.code==4) || (first.code==4 && last.code==6)))return std::nullopt;
            }
            program.order_[program.size_]=program.size_;
            program.rules_[program.size_++]=rule;
        }
        std::sort(program.order_.begin(),program.order_.begin()+program.size_,[&](auto a,auto b){
            return program.rules_[a].priority<program.rules_[b].priority ||
                (program.rules_[a].priority==program.rules_[b].priority && a<b);
        });
        return program;
    }
    // origin_tags returns optional tags retained with the original terminal
    // physical edge. Current context must not retag an airborne trigger after
    // landing. Unknown/lost origin evidence is a refusal, not a ground default.
    struct NoQualification {
        template<class Event>
        DirectionQualification operator()(const Event&) const noexcept {return {};}
    };
    template<std::size_t Capacity=100,class Events,class OriginTags,class Qualification=NoQualification>
    Match<Capacity> recognize(const Events& events,std::uint64_t now,OriginTags&& origin_tags,
                              Qualification qualification={}) const noexcept {
        for(std::size_t index=0;index<size_;++index) {
            const auto rule_index=order_[index];
            const auto& rule=rules_[rule_index];
            const EventPattern<ControlToken> pattern{std::span(rule.steps).first(rule.count),
                rule.window_ms,~std::uint32_t{0},rule.allow_intervening,rule.simultaneous,rule.inclusive_boundary};
            auto footprint=match_sequence<Capacity>(events,pattern,now);
            if(rule.opposed_axis) {
                const bool horizontal=rule.steps[0].code==4 || rule.steps[0].code==6;
                const auto throws=direction_throws(events,0,now,horizontal?6:8,horizontal?4:2,true,qualification);
                footprint=throws.template match<Capacity>(now,rule.window_ms,rule.inclusive_boundary);
                const int expected=rule.steps[0].code==(horizontal?6:8)?1:-1;
                if(throws.prior_sign!=expected)continue;
                if(footprint && parted(events,footprint.events[0],footprint.events[1]))continue;
            }
            if(!footprint)continue;
            const auto tags=origin_tags(footprint.events[footprint.count-1]);
            if(!tags || (*tags&rule.required_tags)!=rule.required_tags || (*tags&rule.forbidden_tags))continue;
            return {rule.command,rule_index,footprint};
        }
        return {};
    }
    std::size_t size() const noexcept{return size_;}
private:
    // A button pressed between two throws belongs with the first of them, so the
    // second starts anew. The D-pad's own buttons are throws, not presses.
    template<class Events>
    static bool parted(const Events& events,std::uint64_t first,std::uint64_t last) noexcept {
        constexpr std::int16_t dpad_buttons=4;
        for(const auto& event:events)
            if(event.sequence>first && event.sequence<last && event.token.source==ControlSource::buttons &&
               event.token.edge==ControlEdge::press && event.token.code>=dpad_buttons)return true;
        return false;
    }
    static bool valid_token(ControlToken token) noexcept {
        if(token.edge!=ControlEdge::press && token.edge!=ControlEdge::release)return false;
        switch(token.source) {
        case ControlSource::buttons:return token.code>=0 && token.code<16;
        case ControlSource::triggers:return token.code>=0 && token.code<2;
        case ControlSource::direction:return token.code>=1 && token.code<=9 && token.code!=5;
        // Projection/compatibility views do not produce extra physical edges.
        default:return false;
        }
    }
    std::array<Rule,maximum_rules> rules_{};
    std::array<std::size_t,maximum_rules> order_{};
    std::size_t size_{};
};
}
