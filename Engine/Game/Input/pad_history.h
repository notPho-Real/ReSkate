#pragma once
#include "event_journal.h"
#include "pad_output.h"
#include <charconv>
#include <string>

// Physical snapshots, before replacement or masking. Reading history grants no
// action ownership. Recognition and native admission consume their own events.
namespace dingosdk::input {
struct PadEvent {
    PadOutput pad{};
    std::uint64_t at{}, sequence{};
    std::uint32_t owners{};
};
class PadHistory {
    using Journal = EventJournal<PadEvent, 256>;
public:
    static constexpr unsigned controllers = 5;
    static constexpr std::uint64_t freshness_ms = 250;
    struct Cursor {
        unsigned controller{};
        Journal::Cursor position{};
        bool operator==(const Cursor&) const = default;
    };
    enum class Status { ready, baseline, reset, ahead, unavailable };
    struct Page {
        Status status{Status::unavailable};
        Cursor cursor{};
        std::array<PadEvent, 64> events{};
        std::size_t count{};
        std::uint64_t lost{}, sampled_at{};
        std::optional<PadOutput> current;
    };
    void observe(unsigned controller, std::optional<PadOutput> pad, std::uint64_t now, bool allowed) {
        std::lock_guard lock(mutex_);
        if (!allowed) { for (auto& slot : slots_) invalidate(slot); return; }
        if (controller >= controllers) return;
        auto& slot = slots_[controller];
        if (!pad) { invalidate(slot); return; }
        // A discontinuity establishes a baseline, never an edge from the old
        // controller/menu/clock episode to a newly observed held button.
        if (!slot.journal.advance(now) || (slot.current &&
            (now < slot.sampled_at || now - slot.sampled_at > freshness_ms))) invalidate(slot);
        if (slot.current && *slot.current != *pad) slot.journal.record({*pad}, now);
        slot.current = *pad;
        slot.sampled_at = now;
    }
    Page read(unsigned controller, std::optional<Cursor> cursor, std::uint64_t now, bool allowed) {
        std::lock_guard lock(mutex_);
        Page page;
        if (!allowed) { for (auto& slot : slots_) invalidate(slot); return page; }
        if (controller >= controllers) return page;
        auto& slot = slots_[controller];
        if (!slot.current || now < slot.sampled_at || now - slot.sampled_at > freshness_ms) {
            invalidate(slot); return page;
        }
        page.current = slot.current;
        page.sampled_at = slot.sampled_at;
        page.cursor = {controller, slot.journal.tail_cursor()};
        if (!cursor) { page.status = Status::baseline; return page; }
        if (cursor->controller != controller) { page.status = Status::reset; return page; }
        const auto result = slot.journal.read(cursor->position, page.events);
        if (result.status == Journal::ReadStatus::invalidated) { page.status = Status::reset; return page; }
        if (result.status == Journal::ReadStatus::ahead) { page.status = Status::ahead; return page; }
        page.status = Status::ready;
        page.cursor.position = result.next;
        page.count = result.count;
        page.lost = result.lost;
        return page;
    }
    static const char* status_name(Status status) noexcept {
        switch (status) {
        case Status::ready: return "ready";
        case Status::baseline: return "baseline";
        case Status::reset: return "reset";
        case Status::ahead: return "ahead";
        default: return "unavailable";
        }
    }
    // Text preserves full 64-bit sequence/epoch identity through Luau numbers.
    static std::string encode(Cursor cursor) {
        return std::to_string(cursor.controller) + ":" + std::to_string(cursor.position.epoch) +
            ":" + std::to_string(cursor.position.after);
    }
    static std::optional<Cursor> decode(std::string_view text) noexcept {
        Cursor cursor;
        std::array<std::uint64_t, 3> fields{};
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const auto colon = text.find(':');
            const auto part = text.substr(0, colon);
            if (part.empty() || (part.size() > 1 && part.front() == '0')) return std::nullopt;
            const auto parsed = std::from_chars(part.data(), part.data() + part.size(), fields[i]);
            if (parsed.ec != std::errc{} || parsed.ptr != part.data() + part.size()) return std::nullopt;
            if (i + 1 < fields.size()) {
                if (colon == std::string_view::npos) return std::nullopt;
                text.remove_prefix(colon + 1);
            } else if (colon != std::string_view::npos) return std::nullopt;
        }
        if (fields[0] >= controllers || !fields[1]) return std::nullopt;
        cursor.controller = static_cast<unsigned>(fields[0]);
        cursor.position = {fields[1], fields[2]};
        return cursor;
    }
private:
    struct Slot {
        Journal journal;
        std::optional<PadOutput> current;
        std::uint64_t sampled_at{};
    };
    static void invalidate(Slot& slot) noexcept {
        if (slot.current) slot.journal.reset();
        slot.current.reset();
        slot.sampled_at = 0;
    }
    std::mutex mutex_;
    std::array<Slot, controllers> slots_{};
};
inline PadHistory& pad_history() { static auto* history = new PadHistory; return *history; }
}
