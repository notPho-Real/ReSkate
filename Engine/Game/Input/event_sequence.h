#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace dingosdk::input {
// Matching is read-only. The caller supplies token meaning, recognition windows
// and priorities, then claims the complete footprint through EventJournal.
// This bounded matcher never grants native execution or runs a script callback.
template<class Token>
struct EventPattern {
    std::span<const Token> steps;
    std::uint64_t window_ms{};
    std::uint32_t reject_owners{~std::uint32_t{0}};
    bool allow_intervening{true};
    bool simultaneous{};
    bool inclusive_boundary{};
};
template<std::size_t Capacity = 100>
struct EventMatch {
    static_assert(Capacity > 0);
    std::array<std::uint64_t, Capacity> events{};
    std::uint64_t first_at{}, last_at{};
    std::size_t count{};
    std::uint64_t held_reuse{};
    bool operator==(const EventMatch&) const = default;
    template<class Event>
    static EventMatch single(const Event& event) noexcept {
        EventMatch result{}; result.events[0] = event.sequence; result.count = 1;
        result.first_at = result.last_at = event.at; return result;
    }
    explicit operator bool() const noexcept { return count != 0; }
};
template<std::size_t Capacity = 100, class Events, class Token>
EventMatch<Capacity> match_sequence(const Events& events, const EventPattern<Token>& pattern,
                                   std::uint64_t now) noexcept {
    EventMatch<Capacity> result{};
    if (pattern.steps.empty() || pattern.steps.size() > 6 || pattern.steps.size() > Capacity) return {};
    // Latest complete match wins. Recognition age starts at the first
    // required event and is measured at query time, including delayed polls.
    for (std::size_t end = events.size(); end > 0; --end) {
        const auto& last = events[end - 1];
        if (last.at > now || (pattern.inclusive_boundary ? now - last.at > pattern.window_ms : now - last.at >= pattern.window_ms) ||
            last.token != pattern.steps.back() || (last.owners & pattern.reject_owners)) continue;
        result = {}; result.count = pattern.steps.size(); result.last_at = last.at;
        result.events[result.count - 1] = last.sequence;
        std::size_t wanted = result.count - 1;
        for (std::size_t i = end - 1; i > 0 && wanted; ) {
            const auto& event = events[--i];
            if (pattern.inclusive_boundary ? now - event.at > pattern.window_ms : now - event.at >= pattern.window_ms) break;
            if (pattern.simultaneous && event.at != last.at) break;
            if (event.token == pattern.steps[wanted - 1] && !(event.owners & pattern.reject_owners)) {
                result.events[--wanted] = event.sequence;
                result.first_at = event.at;
            } else if (!pattern.allow_intervening) break;
        }
        if (!wanted) {
            if (result.count == 1) result.first_at = last.at;
            return result;
        }
    }
    return {};
}
}
