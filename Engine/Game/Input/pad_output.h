#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

// Short-lived replacement for one real controller. No plugin code runs on input threads.
namespace dingosdk::input {
struct PadOutput {
    std::uint16_t buttons{};
    std::uint8_t left_trigger{}, right_trigger{};
    std::int16_t left_x{}, left_y{}, right_x{}, right_y{};
    bool operator==(const PadOutput&) const = default;
};
class PadOutputs {
public:
    static constexpr unsigned playstation = 4;
    static constexpr std::uint64_t lifetime_ms = 100;
    std::string write(std::string_view owner, unsigned controller, std::optional<PadOutput> pad, std::uint64_t now) {
        if (controller > playstation) return "controller is 0 to 3, or playstation";
        std::lock_guard lock(mutex_);
        auto& lease = leases_[controller];
        if (!pad) { if (lease.owner == owner) lease = {}; return {}; }
        if (reservations_[controller].serial)
            return reservations_[controller].owner + " owns a controller input program";
        if (!lease.owner.empty() && lease.owner != owner && now < lease.expires)
            return lease.owner + " replaces this controller";
        lease = {std::string(owner), *pad, now + lifetime_ms};
        return {};
    }
    std::optional<PadOutput> read(unsigned controller, std::uint64_t now, bool allowed) {
        std::lock_guard lock(mutex_);
        // Never replay an old gesture after a menu closes or focus returns.
        if (!allowed) {
            for (auto& lease : leases_) lease = {};
            for (std::size_t i = 0; i < reservations_.size(); ++i) {
                auto& slot = reservations_[i];
                if (slot.serial) {
                    live_[i].store(0);
                    blocked_[i] = slot.serial;
                }
                slot = {};
            }
            return std::nullopt;
        }
        if (controller > playstation) return std::nullopt;
        auto& lease = leases_[controller];
        if (lease.owner.empty()) return std::nullopt;
        if (now >= lease.expires) { lease = {}; return std::nullopt; }
        return lease.pad;
    }
    // An input-rate program reserves the same output slot as write_pad. There
    // cannot be a second replacement stream, even from the same plugin. A
    // reservation is not a packet, an input edge or native action authority.
    std::pair<std::uint64_t,std::string> reserve(std::string_view owner,unsigned controller,std::uint64_t now) {
        if(owner.empty() || controller>playstation)return {0,"invalid controller owner"};
        std::lock_guard lock(mutex_);
        auto& reservation=reservations_[controller];
        if(reservation.serial) {
            if(reservation.owner==owner)return {reservation.serial,{}};
            return {0,reservation.owner+" owns a controller input program"};
        }
        auto& lease=leases_[controller];
        if(!lease.owner.empty() && lease.owner!=owner && now<lease.expires)
            return {0,lease.owner+" replaces this controller"};
        if(next_reservation_==UINT64_MAX)return {0,"controller reservation identity exhausted"};
        reservation={std::string(owner),++next_reservation_};
        live_[controller].store(reservation.serial);
        lease={};
        return {reservation.serial,{}};
    }
    // A physics callback cannot take the pad lock. A matching unique
    // reservation is necessary for a previously published policy to survive.
    bool current_reservation(unsigned controller,std::uint64_t serial) const noexcept {
        return serial && controller<live_.size() && live_[controller].load()==serial;
    }
    bool owns(std::string_view owner,unsigned controller,std::uint64_t serial) {
        if(!serial || controller>playstation)return false;
        std::lock_guard lock(mutex_);
        const auto& reservation=reservations_[controller];
        return reservation.serial==serial && reservation.owner==owner;
    }
    // Record only why an exact reservation ended. No press or output
    // survives focus loss. Serial numbers are unique and never reused.
    bool was_blocked(unsigned controller, std::uint64_t serial) {
        std::lock_guard lock(mutex_);
        return serial && controller < blocked_.size() && blocked_[controller] == serial;
    }
    void release_reservation(std::string_view owner,unsigned controller,std::uint64_t serial) {
        if(!serial || controller>playstation)return;
        std::lock_guard lock(mutex_);
        auto& reservation=reservations_[controller];
        if(reservation.serial==serial && reservation.owner==owner) {
            live_[controller].store(0);reservation={};
        }
    }
    void release(std::string_view owner) {
        std::lock_guard lock(mutex_);
        for (auto& lease : leases_) if (lease.owner == owner) lease = {};
        for(std::size_t i=0;i<reservations_.size();++i)if(reservations_[i].owner==owner) {
            live_[i].store(0);reservations_[i]={};
        }
    }
private:
    struct Lease { std::string owner; PadOutput pad; std::uint64_t expires{}; };
    std::mutex mutex_;
    std::array<Lease, 5> leases_{};
    struct Reservation {std::string owner;std::uint64_t serial{};};
    std::array<Reservation,5> reservations_{};
    std::array<std::uint64_t, 5> blocked_{};
    std::array<std::atomic<std::uint64_t>,5> live_{};
    std::uint64_t next_reservation_{};
};
inline PadOutputs& pad_outputs() { static auto* value = new PadOutputs; return *value; }
}
