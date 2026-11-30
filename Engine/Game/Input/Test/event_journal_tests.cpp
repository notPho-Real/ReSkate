#include "Engine/Game/Input/event_journal.h"
#include <array>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <span>
using dingosdk::input::EventJournal;
namespace {
unsigned checks{};
void check(bool value, const char* why) {
    ++checks;
    if (!value) { std::cerr << why << '\n'; std::exit(1); }
}
struct Event {
    std::uint64_t at{}, sequence{};
    std::uint32_t owners{};
    int payload{};
    bool operator==(const Event&) const = default;
};
void transaction_tests() {
    EventJournal<Event, 3> journal;
    journal.record({0, 999, 255, 11}, 10);
    journal.record({0, 999, 255, 22}, 10);
    check(journal.events()[0] == Event{10, 1, 0, 11}, "journal assigns identity without changing payload");
    const std::array<std::uint64_t, 2> invalid{1, 999}, pair{1, 2};
    check(!journal.consume(invalid, 1) && journal.events()[0].owners == 0, "missing tail cannot partially consume");
    check(!journal.consume(pair, 0), "zero owner cannot claim");
    check(!journal.consume({}, 1), "empty footprint cannot claim");
    check(journal.consume(std::span(pair).last(1), 2), "last event is claimed");
    check(!journal.consume(pair, 1) && journal.events()[0].owners == 0, "conflicting tail cannot partially consume");
    check(journal.consume(pair, 1, ~std::uint32_t{0}, 2), "explicit shared prerequisite retains prior owner");
    check(journal.events()[0].owners == 1 && journal.events()[1].owners == 3, "only selected ownership is added");
    journal.clear_intent();
    journal.record({0, 0, 0, 33}, 11);
    check(journal.events().back().sequence == 3 && !journal.consume(pair, 4), "clear cannot replay old claims");
    journal.record({}, 9);
    check(journal.events().empty(), "clock rollback discards the discontinuous event");
    journal.record({}, 9);
    check(journal.events().back().sequence == 4, "clock rollback never recycles event identities");
    journal.reset(); journal.record({}, 0);
    check(journal.events().back().sequence == 5, "owner reset preserves monotonic identity");
}
void cursor_tests() {
    using Journal = EventJournal<Event, 3>;
    Journal journal;
    const auto start = journal.tail_cursor();
    std::array<Event, 2> page{};
    check(journal.read(start, page).count == 0, "new reader sees no invented event");
    for (int i = 1; i <= 5; ++i) journal.record({0, 0, 0, i}, 10);
    auto result = journal.read(start, page);
    check(result.status == Journal::ReadStatus::ready && result.count == 2 && result.lost == 2,
          "slow reader receives explicit loss and a bounded retained page");
    check(page[0].sequence == 3 && page[1].sequence == 4, "equal-time events retain original ordering");
    page[0].owners = 255;
    check(journal.events()[0].owners == 0, "reader owns a copy and cannot consume through it");
    result = journal.read(result.next, page);
    check(result.count == 1 && !result.lost && page[0].sequence == 5, "next page has no duplicate or invented drop");
    check(journal.read(result.next, page).count == 0, "finished cursor never replays held history");
    auto ahead = result.next; ++ahead.after;
    check(journal.read(ahead, page).status == Journal::ReadStatus::ahead, "future cursor is rejected");
    auto empty = journal.read(start, {});
    check(empty.count == 0 && empty.lost == 2 && empty.next.after == 2, "zero-sized page acknowledges only reported loss");
    const auto all = journal.begin_cursor();
    check(journal.read(all, page).count == 2, "explicit retained-history cursor starts at the oldest retained event");
    journal.clear_intent();
    journal.record({}, 11);
    check(journal.read(result.next, page).status == Journal::ReadStatus::invalidated,
          "cancelled context cannot silently continue into new intent");
    auto current = journal.tail_cursor();
    journal.reset();
    check(journal.read(current, page).status == Journal::ReadStatus::invalidated, "owner reset invalidates readers");
    journal.record({}, 50); current = journal.tail_cursor();
    check(!journal.advance(49) && journal.read(current, page).status == Journal::ReadStatus::invalidated,
          "clock rollback invalidates readers even when sequence IDs are retained");
}
void delayed_reader_tests() {
    for (const std::uint64_t poll : {8u, 17u, 34u}) {
        EventJournal<Event> journal;
        auto cursor = journal.tail_cursor();
        std::array<Event, 7> page{};
        std::uint64_t expected = 1, delivered{};
        // Controller samples and client delivery have independent cadences.
        // Several physical edges may precede one callback; pages retain all.
        for (std::uint64_t now = 0; now < 1000; ++now) {
            if (now % 2 == 0) journal.record({0, 0, 0, static_cast<int>(now)}, now);
            if (now % poll == 0 || now == 999) {
                for (;;) {
                    const auto result = journal.read(cursor, page);
                    check(result.status == decltype(journal)::ReadStatus::ready && result.lost == 0,
                          "bounded client paging retains between-tick edges");
                    for (std::size_t i = 0; i < result.count; ++i) {
                        check(page[i].sequence == expected++ && page[i].at == (page[i].sequence - 1) * 2,
                              "callback cadence cannot replace physical timestamps");
                        ++delivered;
                    }
                    cursor = result.next;
                    if (result.count < page.size()) break;
                }
            }
        }
        check(delivered == 500, "all physical edges delivered exactly once");
    }
}
template<std::size_t Capacity>
void model_test(std::uint64_t interval) {
    EventJournal<Event, Capacity> journal;
    std::deque<Event> reference;
    std::uint64_t sequence{}, overflows{}, now{}, last{};
    bool clocked{};
    std::uint32_t random = static_cast<std::uint32_t>(Capacity * 173 + interval);
    auto next = [&] { random = random * 1664525u + 1013904223u; return random; };
    for (unsigned step = 0; step < 1000; ++step) {
        const auto operation = next() % 9;
        if (operation < 5) {
            now += interval;
            const Event event{now, ++sequence, 0, static_cast<int>(step)};
            journal.record(event, now);
            if (reference.size() == Capacity) { reference.pop_front(); ++overflows; }
            reference.push_back(event); last = now; clocked = true;
        } else if (operation == 5) {
            journal.clear_intent(); reference.clear();
        } else if (operation == 6) {
            journal.reset(); reference.clear(); clocked = false;
        } else if (operation == 7) {
            const auto time = now > 2 * interval ? now - 2 * interval : 0;
            const bool continuous = !clocked || time >= last;
            check(journal.advance(time) == continuous, "clock continuity matches independent model");
            if (!continuous) reference.clear();
            last = time; clocked = true;
        } else {
            std::array<std::uint64_t, 2> ids{
                reference.empty() ? sequence + 1 : reference.front().sequence,
                (next() & 1u) || reference.empty() ? sequence + 1 : reference.back().sequence};
            const std::uint32_t owner = 1u << (next() % 4);
            bool accepted = true;
            for (const auto id : ids) {
                bool found{};
                for (const auto& event : reference) if (event.sequence == id) {
                    found = true; accepted = accepted && event.owners == 0;
                }
                accepted = accepted && found;
            }
            check(journal.consume(ids, owner) == accepted, "transaction admission matches independent model");
            if (accepted) for (auto& event : reference)
                for (const auto id : ids) if (event.sequence == id) event.owners |= owner;
        }
        const auto events = journal.events();
        check(events.size() == reference.size(), "retained event count matches model");
        check(journal.overflows() == overflows, "loss accounting survives reset and cancellation");
        for (std::size_t i = 0; i < reference.size(); ++i)
            check(events[i] == reference[i], "ordered payload, timestamp and ownership match model");
    }
}
}
int main() {
    transaction_tests();
    cursor_tests();
    delayed_reader_tests();
    for (const auto interval : {8u, 17u, 34u}) {
        model_test<3>(interval);
        model_test<100>(interval);
    }
    std::cout << checks << " input journal checks passed\n";
}
