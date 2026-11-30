#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace dingosdk::input {
// Bounded, allocation-free storage for timestamped input observations. The caller
// serializes access and supplies event payloads; this class knows no bindings,
// recognition windows, native actors or gameplay contexts. Event has at,
// sequence and owners fields in addition to the caller's own data.
template<class Event, std::size_t Capacity = 100>
class EventJournal {
    static_assert(Capacity > 0);
public:
    static constexpr std::size_t capacity = Capacity;
    // Identities and loss accounting survive cancellation. A stale claim must
    // not acquire a different event after a reset or clock discontinuity.
    void reset() noexcept { size_ = start_ = 0; now_ = 0; clocked_ = false; }
    void clear_intent() noexcept { size_ = start_ = 0; }
    bool advance(std::uint64_t now) noexcept {
        if (clocked_ && now < now_) { reset(); now_ = now; clocked_ = true; return false; }
        now_ = now; clocked_ = true;
        return true;
    }
    void record(Event event, std::uint64_t now) noexcept {
        if (!advance(now)) return;
        if (size_ == capacity) { start_ = (start_ + 1) % capacity; --size_; ++overflows_; }
        event.at = now; event.sequence = ++sequence_; event.owners = 0;
        at(size_++) = event;
    }
    struct EventView {
        const EventJournal* journal;
        struct Iterator {
            const EventJournal* journal;
            std::size_t index;
            const Event& operator*() const noexcept { return journal->at(index); }
            Iterator& operator++() noexcept { ++index; return *this; }
            bool operator!=(const Iterator& other) const noexcept { return index != other.index; }
        };
        Iterator begin() const noexcept { return {journal, 0}; }
        Iterator end() const noexcept { return {journal, journal->size_}; }
        std::size_t size() const noexcept { return journal->size_; }
        bool empty() const noexcept { return journal->size_ == 0; }
        const Event& operator[](std::size_t index) const noexcept { return journal->at(index); }
        const Event& back() const noexcept { return journal->at(journal->size_ - 1); }
    };
    EventView events() const noexcept { return {this}; }
    std::uint64_t overflows() const noexcept { return overflows_; }
    // Validate the whole footprint before changing any ownership. Recognition
    // may explicitly share one held prerequisite; all other claims are exclusive
    // under the supplied reject mask. This is not a cross-thread lock.
    bool consume(std::span<const std::uint64_t> events, std::uint32_t owner,
                 std::uint32_t reject_owners = ~std::uint32_t{0},
                 std::uint64_t shared_sequence = 0) noexcept {
        if (events.empty() || !owner || events.size() > capacity) return false;
        std::array<std::size_t, capacity> indices{};
        for (std::size_t m = 0; m < events.size(); ++m) {
            bool found{};
            for (std::size_t i = 0; i < size_; ++i) if (at(i).sequence == events[m]) {
                if (at(i).sequence != shared_sequence && (at(i).owners & reject_owners)) return false;
                indices[m] = i; found = true; break;
            }
            if (!found) return false;
        }
        for (std::size_t m = 0; m < events.size(); ++m) at(indices[m]).owners |= owner;
        return true;
    }
protected:
    Event& at(std::size_t logical) noexcept { return events_[(start_ + logical) % capacity]; }
    const Event& at(std::size_t logical) const noexcept { return events_[(start_ + logical) % capacity]; }
    std::size_t size_{};
private:
    std::array<Event, capacity> events_{};
    std::size_t start_{};
    std::uint64_t sequence_{}, now_{}, overflows_{};
    bool clocked_{};
};
}
