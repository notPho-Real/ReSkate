#pragma once
#include <cstdint>

namespace dingosdk::skater_control {
// Delivery evidence is separate from animation completion or physical success.
// The caller serializes access and supplies only observations from the native
// request/commit/evaluation sites. No clock or state here authorizes an action.
class ActionDelivery {
public:
    enum class Phase : std::uint8_t { unavailable, armed, requested, intent, committed, initialized, cancelled, expired };
    struct Snapshot {
        std::uint64_t ticket{}, armed_at{}, requested_at{}, intent_at{}, committed_at{}, initialized_at{}, ended_at{};
        std::int32_t selection{-1};
        Phase phase{Phase::unavailable};
    };
    void begin(std::uint64_t ticket, std::uint64_t now) noexcept {
        value_ = {}; last_ = now;
        if (ticket) { value_.ticket=ticket; value_.armed_at=now; value_.phase=Phase::armed; }
    }
    bool request(std::uint64_t ticket, std::int32_t selection, std::uint64_t now) noexcept {
        if (!current(ticket,now) || value_.phase!=Phase::armed || selection<0) return false;
        value_.selection=selection; value_.requested_at=now; value_.phase=Phase::requested; last_=now;
        return true;
    }
    bool intent(std::uint64_t ticket, std::uint64_t now) noexcept {
        if (!current(ticket,now) || value_.phase!=Phase::requested) return false;
        value_.intent_at=now; value_.phase=Phase::intent; last_=now; return true;
    }
    bool commit(std::uint64_t ticket, std::uint64_t now) noexcept {
        if (!current(ticket,now) || (value_.phase!=Phase::intent && value_.phase!=Phase::committed)) return false;
        // Native prediction may commit a disposable controller first. Preserve
        // the first commit observation without calling it actor initialization.
        if (value_.phase==Phase::intent) value_.committed_at=now;
        value_.phase=Phase::committed; last_=now; return true;
    }
    bool initialize(std::uint64_t ticket, std::uint64_t now) noexcept {
        if (!current(ticket,now) || value_.phase!=Phase::committed) return false;
        value_.initialized_at=now; value_.phase=Phase::initialized; last_=now; return true;
    }
    bool cancel(std::uint64_t ticket, std::uint64_t now, bool expired=false) noexcept {
        if (!current(ticket,now) || value_.phase==Phase::unavailable ||
            value_.phase==Phase::initialized || value_.phase==Phase::cancelled || value_.phase==Phase::expired) return false;
        value_.ended_at=now; value_.phase=expired?Phase::expired:Phase::cancelled; last_=now; return true;
    }
    Snapshot snapshot(std::uint64_t ticket) const noexcept {
        return ticket && ticket==value_.ticket ? value_ : Snapshot{};
    }
private:
    bool current(std::uint64_t ticket,std::uint64_t now) const noexcept {
        return ticket && ticket==value_.ticket && now>=last_;
    }
    Snapshot value_{};
    std::uint64_t last_{};
};
}
