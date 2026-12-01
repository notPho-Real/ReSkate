#pragma once
#include <cstdint>

namespace dingosdk::skater_control {
// Bounded native right-stick balance delivery. The caller owns recognition,
// conflict policy and independent support admission. This class does not infer
// balance from labels, reset a verified episode at a test-duration threshold,
// or author a physical turn.
class BalanceInput {
public:
    struct Output { bool owns_stick{}, confirmed{}; std::int16_t y{}; bool suppress_reverse{}; };
    enum class Support { unknown,riding,rear_truck,front_truck,air,rail,bail };
    struct Resume {
        bool owns{};
        int request{};
        std::uint64_t request_at{},recognized_at{},recognition_id{};
        bool from_air{};
    };
    BalanceInput(std::uint64_t acquisition,std::uint64_t air_request) noexcept
        : acquisition_ms_(acquisition),air_request_ms_(air_request) {}
    bool confirmed() const noexcept { return confirmed_; }
    void cancel() noexcept { confirmed_ = established_ = balance_established_ = air_prepared_ = landed_ = wrong_contact_ = clocked_ = held_air_ = flight_bound_ = false; requested_ = 0; recognition_id_=0; hard_reset_ = true; }
    // Resume one retained, independently revalidated episode after suspension.
    // No recognition/controller edge and no new acquisition clock is created.
    void resume(const Resume& d) noexcept {
        if(busy() || !d.owns || (d.request!=-1 && d.request!=1))return;
        requested_=d.request;requested_at_=d.request_at;recognized_at_=d.recognized_at;recognition_id_=d.recognition_id;
        confirmed_=established_=balance_established_=landed_=true;air_prepared_=d.from_air;
        hard_reset_=clocked_=wrong_contact_=held_air_=flight_bound_=false;
    }
    bool hard_reset() const noexcept { return hard_reset_; }
    bool busy() const noexcept { return requested_ != 0; }
    bool established_balance() const noexcept { return requested_ && confirmed_ && balance_established_; }
    bool initial_ground_acquisition(std::uint64_t now) const noexcept {
        return requested_ && !air_prepared_ && !established_ && now >= requested_at_ &&
            now-requested_at_ < acquisition_ms_;
    }
    int requested() const noexcept { return requested_; }
    std::uint64_t recognized_at() const noexcept { return requested_ ? recognized_at_ : 0; }
    std::uint64_t recognition_id() const noexcept { return requested_ ? recognition_id_ : 0; }
    bool from_air() const noexcept { return requested_ && air_prepared_; }
    bool held_air() const noexcept { return requested_ && air_prepared_ && !landed_ && held_air_; }
    bool air_episode_owned() const noexcept { return requested_ && air_prepared_ && !landed_ && flight_bound_; }
    std::uint64_t requested_at() const noexcept { return requested_ ? requested_at_ : 0; }
    bool request(std::uint64_t now, int direction, bool airborne, bool safe,
                 bool prepared_air, std::uint64_t recognized_at,std::uint64_t recognition_id=0, bool held_air=false,
                 bool flight_bound=false) noexcept {
        if (!safe || requested_ || (direction != -1 && direction != 1)) return false;
        if (prepared_air && (now < recognized_at || now - recognized_at > air_request_ms_)) return false;
        hard_reset_ = false; requested_ = direction;
        // Keep recognition immutable. A verified flight owns admitted preparation;
        // first ground execution begins the separate landing-settling clock.
        requested_at_ = prepared_air && airborne ? recognized_at : now;
        recognized_at_ = recognized_at;recognition_id_=recognition_id;
        air_prepared_ = prepared_air; landed_ = !airborne;
        held_air_ = prepared_air && airborne && held_air;
        flight_bound_ = prepared_air && airborne && flight_bound;
        confirmed_ = established_ = balance_established_ = wrong_contact_ = false;
        return true;
    }
    Output sample(std::uint64_t now,Support observed,bool terminate,bool hard,
                  bool balance_admitted=false,bool contact_only=false,bool held_air=false,
                  bool flight_continues=false,bool native_revert_pending=false) noexcept {
        if(terminate || observed==Support::bail || observed==Support::rail || (clocked_ && now<last_)) {
            const bool hard_exit=hard || observed==Support::bail || observed==Support::rail ||
                (clocked_ && now<last_);
            cancel();hard_reset_=hard_exit;return {};
        }
        const auto wanted=requested_<0?Support::rear_truck:Support::front_truck;
        clocked_ = true; last_ = now;
        if (requested_) {
            // Unadmitted requests expire; admitted preparations follow native
            // flight identity. Landing settling has its own bounded clock.
            if (air_prepared_ && !landed_ && !confirmed_) {
                // A continuously held final direction is live input, not a
                // renewed released request. Once lost, it cannot rearm itself.
                held_air_ = held_air_ && held_air;
                // The admission deadline bounds an unverified request, not an
                // already-delivered preparation in the same native flight.
                // Neutral stick input does not withdraw that landing selection.
                // A brief landing/rebound between input polls still has the
                // original bounded preparation window. It cannot inherit the
                // old flight's extended authority or renew that deadline.
                if (flight_bound_ && !flight_continues) flight_bound_ = false;
                if (!flight_bound_ && now - requested_at_ > air_request_ms_ && !held_air_) { cancel(); return {}; }
                // Missing observation is neither ground nor wheel contact. It
                // cannot turn the recognition deadline into a fresh lease.
                if (observed == Support::riding || observed == Support::rear_truck ||
                    observed == Support::front_truck) { landed_ = true; requested_at_ = now; }
            }
            const auto opposite = requested_ < 0 ? Support::front_truck : Support::rear_truck;
            // A prepared landing can briefly touch one wheel then rebound. The
            // fixture measured17ms contact followed by150ms air. Retain only
            // that bounded initial landing request; intentional trick commands
            // still cancel above, and established manual takeoffs release.
            const bool settling_air = confirmed_ && air_prepared_ && observed == Support::air &&
                now - first_confirmed_at_ < 250;
            // The Nose Manual fixture first touched the opposite wheel17ms,
            // rebounded200ms, then reached the requested pose. Keep only that
            // initial unconfirmed preparation; never call the wrong pose a match.
            if (observed == opposite && air_prepared_ && !confirmed_ && !wrong_contact_) {
                wrong_contact_ = true; wrong_contact_at_ = now;
            }
            const bool brief_wrong_contact = air_prepared_ && !confirmed_ && wrong_contact_ &&
                now - wrong_contact_at_ < 50;
            if ((observed == opposite && !brief_wrong_contact) ||
                (wrong_contact_ && !confirmed_ && now - wrong_contact_at_ >= 250) ||
                (confirmed_ && observed == Support::air && !settling_air)) {
                cancel(); return {};
            }
            if (observed == wanted) {
                if (!confirmed_) first_confirmed_at_ = now;
                confirmed_ = true; confirmed_at_ = now;
                balance_established_ = balance_established_ || balance_admitted;
                // Physical confirmation remains available to existing balance
                // controls. Independent history ends only the initial ground
                // acquisition exception; model feedback alone cannot do so.
                if (!contact_only || air_prepared_) established_ = true;
            }
            // Brief observer gaps must not drop a held native manual. A failed
            // request or an observed exit always has a bounded release path.
            // Acquisition ends once matching contact and independent balance are admitted.
            // A one-poll balance-publication gap must use the continuation
            // lease below, not re-enter an already expired acquisition timer.
            // A verified manual's native RT transition owns a separate bounded
            // lease. Its temporary wheel-contact loss must not expire this RS
            // actuator after150ms. Do not renew contact or admit a new balance;
            // the session still requires original successor observations.
            if (((!air_prepared_ || landed_) && (!confirmed_ || !balance_established_) && now - requested_at_ >= acquisition_ms_) ||
                (confirmed_ && !native_revert_pending && !initial_ground_acquisition(now) &&
                 now - confirmed_at_ >= (settling_air ? 200u : 150u))) {
                cancel(); return {};
            }
            return {true, confirmed_, static_cast<std::int16_t>(requested_ * 20000)};
        }
        return {};
    }
private:
    std::uint64_t acquisition_ms_{},air_request_ms_{};
    bool hard_reset_{}, clocked_{}, confirmed_{}, established_{}, balance_established_{}, air_prepared_{}, landed_{}, wrong_contact_{}, held_air_{}, flight_bound_{};
    int requested_{};
    std::uint64_t last_{}, requested_at_{}, recognized_at_{}, recognition_id_{}, confirmed_at_{}, first_confirmed_at_{}, wrong_contact_at_{};
};

}
