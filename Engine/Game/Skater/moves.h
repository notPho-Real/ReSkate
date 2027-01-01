#pragma once
// The game's own moves that a caller may ask for by name. Each row says which
// controls make the game do it, and what shows that it did. Nothing here
// writes a state, an animation or a launch: the game still decides.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace dingosdk::moves {
enum class Kind : std::uint8_t { plant, slide, fingerflip, body_flip };
enum class Id : std::uint8_t {
    none, no_comply, boneless, beanplant, fastplant_left, fastplant_right,
    powerslide_frontside, powerslide_backside, kick_fingerflip, heel_fingerflip, bs_fingerflip, fs_fingerflip,
    front_flip, back_flip, frontside_roll, backside_roll, frontside_roll_forward, backside_roll_forward
};
struct Move {
    Id id{};
    std::string_view name;
    Kind kind{};
    // Plants: the hand held on the board first (1 left, 2 right) and the foot button.
    std::uint8_t hand{};
    std::uint16_t button{};
    // Fingerflips: the flip whose stick movement asks for it, from a held grab.
    std::uint8_t flip{};
};
inline constexpr std::array<Move, 17> catalog{{
    {Id::no_comply, "no_comply", Kind::plant, 0, 0x1000, 0},
    {Id::boneless, "boneless", Kind::plant, 1, 0x1000, 0},
    {Id::beanplant, "beanplant", Kind::plant, 2, 0x1000, 0},
    {Id::fastplant_left, "fastplant_left", Kind::plant, 1, 0x4000, 0},
    {Id::fastplant_right, "fastplant_right", Kind::plant, 2, 0x4000, 0},
    {Id::powerslide_frontside, "powerslide_frontside", Kind::slide, 0, 0, 0},
    {Id::powerslide_backside, "powerslide_backside", Kind::slide, 0, 0, 0},
    {Id::kick_fingerflip, "kick_fingerflip", Kind::fingerflip, 0, 0, 2},
    {Id::heel_fingerflip, "heel_fingerflip", Kind::fingerflip, 0, 0, 3},
    {Id::bs_fingerflip, "bs_fingerflip", Kind::fingerflip, 0, 0, 4},
    {Id::fs_fingerflip, "fs_fingerflip", Kind::fingerflip, 0, 0, 7},
    {Id::front_flip, "front_flip", Kind::body_flip, 0, 0, 0},
    {Id::back_flip, "back_flip", Kind::body_flip, 0, 0, 0},
    {Id::frontside_roll, "frontside_roll", Kind::body_flip, 0, 0, 0},
    {Id::backside_roll, "backside_roll", Kind::body_flip, 0, 0, 0},
    {Id::frontside_roll_forward, "frontside_roll_forward", Kind::body_flip, 0, 0, 0},
    {Id::backside_roll_forward, "backside_roll_forward", Kind::body_flip, 0, 0, 0},
}};
constexpr const Move* find(std::string_view name) noexcept {
    for (const auto& move : catalog) if (move.name == name) return &move;
    return nullptr;
}
constexpr const Move* find(Id id) noexcept {
    for (const auto& move : catalog) if (move.id == id) return &move;
    return nullptr;
}
constexpr bool from_grab(Kind kind) noexcept { return kind == Kind::fingerflip || kind == Kind::body_flip; }
// Where a move may start, as rules name it.
constexpr const char* context(Kind kind) noexcept { return from_grab(kind) ? "grab" : "grounded"; }

enum class Phase : std::uint8_t { none, preparing, entered, ended, refused };
constexpr const char* phase_name(Phase phase) noexcept {
    constexpr std::array<const char*, 5> names{"none", "preparing", "entered", "ended", "refused"};
    return names[static_cast<std::size_t>(phase)];
}

// What the game says about the skater's feet and hands. Read, never written.
struct PlantObservation {
    bool valid{}, can_no_comply{}, no_comply{}, boneless{}, left_hand{}, right_hand{};
    std::int32_t grab{};
    unsigned state{};
    std::uint64_t at{}, step{};
    bool fresh(std::uint64_t now) const noexcept { return valid && step && now >= at && now - at <= 150; }
};
// owned: these are the pad's buttons, triggers and right stick for this read.
// hands: the hands stay on the board, whatever the player's button says.
struct Output {
    bool owned{}, hands{};
    std::uint16_t buttons{};
    std::uint8_t left_trigger{}, right_trigger{};
    std::int16_t left_x{}, left_y{}, right_y{};
};
inline constexpr unsigned riding_state = 100, sliding_state = 101, push_state = 103, plant_state = 602;

// First the hand or foot the move starts from, and once the game shows it,
// the button or flick that makes the plant. The game owns the rest.
class PlantInput {
public:
    static constexpr std::uint64_t entry_limit_ms = 300;
    // How long the hand or foot may take. From standing feet the game shows it
    // within a few steps. The press is a jump after that, so this is kept short.
    static constexpr std::uint64_t wait_ms = 400, longest_wait_ms = 2000;
    // An ordinary push that has begun is finished before the feet change: 1.43 s measured.
    static constexpr std::uint64_t push_ms = 1300, push_run_ms = 1450;
    // The end of a push that is worth waiting for, and what the feet take after it.
    static constexpr std::uint64_t push_tail_ms = 500, feet_ms = 250;
    // A read that falls into the very moment the game changes state gives nothing. The
    // plant is such a change: in AC409 one Boneless was done and never heard of.
    static constexpr std::uint64_t unread_ms = 100;
    bool start(const Move& move, std::uint64_t now, const PlantObservation& seen, std::uint64_t wait = wait_ms) noexcept {
        if (active() || move.kind != Kind::plant || !seen.fresh(now) || seen.state != riding_state || seen.no_comply || seen.boneless)
            return false;
        *this = {};
        move_ = &move; started_ = now; last_step_ = seen.step; phase_ = Phase::preparing; wait_ = wait;
        read_at_ = now;
        return true;
    }
    Output poll(std::uint64_t now, const PlantObservation& seen, bool options_read) noexcept {
        if (!active()) return {};
        const auto id = move_->id;
        if (!seen.valid && now >= read_at_ && now - read_at_ <= unread_ms) return last_;
        if (!seen.fresh(now) || seen.step < last_step_ || now < started_ || (!issued_ && now - started_ > wait_) ||
            (seen.state != riding_state && seen.state != push_state && seen.state != plant_state)) return end(Phase::refused);
        last_step_ = seen.step;
        read_at_ = now;
        last_ = Output{true};
        const bool planted = id == Id::no_comply ? seen.no_comply :
            seen.state == plant_state && (id != Id::boneless || seen.boneless);
        if (planted) return end(issued_ ? Phase::entered : Phase::refused);
        if (seen.state == (id == Id::no_comply ? plant_state : push_state)) return end(Phase::refused);
        Output out{true};
        // The game must have read our options before it sees the first button.
        if (!options_read) return prepared_ ? end(Phase::refused) : out;
        const bool left = move_->hand == 1;
        const bool ready = id == Id::no_comply ? seen.can_no_comply :
            seen.left_hand == left && seen.right_hand == !left && (!left || seen.grab == 1);
        // Only a later step can show the result of what was put out here.
        if (!prepared_) { prepared_ = true; prepared_at_ = now; prepared_step_ = seen.step; }
        else if (!issued_ && ready && seen.at > prepared_at_ && seen.step > prepared_step_) { issued_ = true; issued_at_ = now; }
        if (issued_ && now - issued_at_ > entry_limit_ms) return end(Phase::refused);
        if (id == Id::no_comply) {
            out.buttons = move_->button; // the front foot's push, with options()
            if (issued_) out.right_y = -28000;
        } else {
            (left ? out.left_trigger : out.right_trigger) = 255;
            if (issued_) out.buttons = move_->button;
        }
        last_ = out;
        return out;
    }
    // Swapped A and X, separate feet and No Comply: with these A pushes with the
    // front foot. The other plants need the game's plain buttons.
    std::array<bool, 3> options() const noexcept {
        const bool on = active() && move_->id == Id::no_comply;
        return {on, on, on};
    }
    bool active() const noexcept { return move_ != nullptr; }
    Phase phase() const noexcept { return phase_; }
    void cancel() noexcept { if (active()) (void)end(Phase::refused); }
private:
    Output end(Phase phase) noexcept { *this = {}; phase_ = phase; return {}; }
    const Move* move_{};
    Phase phase_{};
    std::uint64_t started_{}, wait_{}, prepared_at_{}, issued_at_{}, prepared_step_{}, last_step_{}, read_at_{};
    bool prepared_{}, issued_{};
    Output last_{};
};

// The left stick held down and to a side, for as long as the button is down.
class SlideInput {
public:
    static constexpr std::uint64_t entry_limit_ms = 600, least_ms = 200, limit_ms = 4000;
    static constexpr std::int16_t diagonal = 23170;
    bool start(const Move& move, bool mirror, std::uint64_t now) noexcept {
        if (active_ || move.kind != Kind::slide) return false;
        *this = {};
        const bool right = (move.id == Id::powerslide_frontside) != mirror;
        x_ = right ? diagonal : static_cast<std::int16_t>(-diagonal);
        active_ = true; started_ = last_ = now; phase_ = Phase::preparing;
        return true;
    }
    Output poll(std::uint64_t now, unsigned state, bool held) noexcept {
        if (!active_) return {};
        if (now < last_ || now - last_ > 150 || (state != riding_state && state != sliding_state))
            return end(phase_ == Phase::entered ? Phase::ended : Phase::refused);
        last_ = now;
        if (state == sliding_state) {
            if (phase_ != Phase::entered) { phase_ = Phase::entered; entered_ = now; }
        } else if (phase_ == Phase::entered) return end(Phase::ended);
        else if (now - started_ > entry_limit_ms) return end(Phase::refused);
        // A quick tap still gives a slide that can be seen.
        if ((!held && phase_ == Phase::entered && now - entered_ >= least_ms) || now - started_ > limit_ms) return end(Phase::ended);
        Output out{true};
        out.left_x = x_; out.left_y = static_cast<std::int16_t>(-diagonal);
        return out;
    }
    bool active() const noexcept { return active_; }
    Phase phase() const noexcept { return phase_; }
    void cancel() noexcept { if (active_) (void)end(phase_ == Phase::entered ? Phase::ended : Phase::refused); }
private:
    Output end(Phase phase) noexcept { *this = {}; phase_ = phase; return {}; }
    bool active_{};
    std::int16_t x_{};
    std::uint64_t started_{}, last_{}, entered_{};
    Phase phase_{};
};

// What the game says about a body flip. Read, never written.
struct BodyObservation {
    // asked: the stick is where a flip needs it. turning: one has started in this flight.
    bool valid{}, asked{}, hands{}, turning{};
    std::optional<float> up;    // The board's own up axis: 1 upright, -1 upside down.
    std::optional<float> climb; // Vertical speed, m/s.
    std::optional<std::array<float, 6>> axes{}; // The board's up and ahead axes.
    bool assist{}; // The game is ending the flip level with the landing it expects.
};

// The whole skater turns over: in this game that is a held grab with the left
// stick up or down, and off to a side for a roll. The game says when it takes
// the stick and when the flip starts, once a flight and only with air enough.
// From then on it turns by itself, and hands off the board is a fall until the
// skater is upright and on the way down. So the hands stay on that long.
class BodyFlipInput {
public:
    // ask: for one place of the stick. air: from there to the start of the flip.
    // settle: a flip can still start just after the stick has been let go.
    static constexpr std::uint64_t ask_ms = 150, air_ms = 250, limit_ms = 900, settle_ms = 120, unread_ms = 150;
    static constexpr float over = -.5f, upright = .25f, steep = -.1f;
    // The game turns faster while the stick is held the way of the flip, slower with
    // it held back, and keeps that speed after. Near the ground it ends the flip by
    // itself, but only with less than half a turn to go: AC325 fell four times of four
    // with the stick let go at the start, half way round at the landing.
    // So it is hurried round, and waits short of upright for the game to finish it.
    static constexpr float half_deg = 180, wait_deg = 310, round_deg = 285, easing = 400, slack = 30;
    static constexpr std::uint64_t rate_ms = 50;
    bool start(const Move& move, bool mirror, std::uint64_t now, const BodyObservation& seen) noexcept {
        if (active_ || move.kind != Kind::body_flip || !seen.valid || seen.turning) return false;
        *this = {};
        const bool frontside = move.id == Id::frontside_roll || move.id == Id::frontside_roll_forward;
        const bool forward = move.id == Id::front_flip || move.id == Id::frontside_roll_forward || move.id == Id::backside_roll_forward;
        if (move.id != Id::front_flip && move.id != Id::back_flip) side_ = frontside != mirror ? 1 : -1;
        turn_ = forward ? 1 : -1;
        active_ = true; started_ = last_ = read_ = stick_at_ = now; phase_ = Phase::preparing;
        return true;
    }
    // held: the grab's button is down.
    Output poll(std::uint64_t now, bool airborne, bool held, const BodyObservation& seen) noexcept {
        if (!active_) return {};
        const bool entered = phase_ == Phase::entered;
        if (!airborne || now < last_ || now - last_ > unread_ms) return end(entered ? Phase::ended : Phase::refused);
        last_ = now;
        if (seen.valid) read_ = now;
        if (entered || (seen.valid && seen.turning)) {
            phase_ = Phase::entered;
            if (seen.up && *seen.up <= over) over_ = true;
            follow(now, seen);
            // Unread, or never seen over: the hands stay on until the landing. A
            // steep landing never has the board upright, so there the turn decides.
            const bool round = tracked_ ? turned_ >= round_deg && seen.up && *seen.up >= steep :
                over_ && seen.up && *seen.up >= upright;
            if (round && seen.climb && *seen.climb < 0) {
                if (!tracked_) return end(Phase::ended);
                let_go_ = true;
            }
            // The speed is still ours after the hands are off, up to the landing.
            Output out{true, !let_go_};
            if (tracked_) out.left_y = static_cast<std::int16_t>(turn_ * hurry(seen.assist));
            return out;
        }
        if (now - read_ > unread_ms) return end(Phase::refused);
        if (quit_) return now - quit_ > settle_ms ? end(Phase::refused) : Output{true, true};
        if (!seen.hands) stick_at_ = now;
        else if (seen.asked) { if (!asked_) asked_ = now; }
        else if (!asked_ && now - stick_at_ > ask_ms) {
            if (side_ && place_ + 1u < places.size()) { ++place_; stick_at_ = now; }
            else quit_ = now;
        }
        if (!held || now - started_ > limit_ms || (asked_ && now - asked_ > air_ms)) quit_ = now;
        if (quit_) return {true, true};
        Output out{true, true};
        const auto& place = places[place_];
        out.left_x = static_cast<std::int16_t>(side_ * place[0]);
        out.left_y = static_cast<std::int16_t>(turn_ * (side_ ? place[1] : 32767));
        return out;
    }
    bool active() const noexcept { return active_; }
    Phase phase() const noexcept { return phase_; }
private:
    // Where a roll puts the stick, one after the other until the game takes it:
    // 45, 30 and 22 degrees off straight. Each is more to the side than it needs.
    static constexpr std::array<std::array<int, 2>, 3> places{{{23170, 23170}, {16384, 28377}, {12540, 30273}}};
    Output end(Phase phase) noexcept { *this = {}; phase_ = phase; return {}; }
    // Adds up how far the board has turned, from one read of its axes to the next.
    void follow(std::uint64_t now, const BodyObservation& seen) noexcept {
        if (!seen.axes) return;
        const auto& b = *seen.axes;
        if (tracked_) {
            const auto& a = axes_;
            const auto side = [](const std::array<float, 6>& m) {
                return std::array<float, 3>{m[1] * m[5] - m[2] * m[4], m[2] * m[3] - m[0] * m[5], m[0] * m[4] - m[1] * m[3]};
            };
            const auto c = side(a), d = side(b);
            float trace = 0;
            for (std::size_t i = 0; i < 6; ++i) trace += a[i] * b[i];
            for (std::size_t i = 0; i < 3; ++i) trace += c[i] * d[i];
            const float cosine = std::clamp((trace - 1) / 2, -1.f, 1.f);
            if (cosine < .99995f) { turned_ += std::acos(cosine) * 57.29578f; axes_ = b; }
        } else { axes_ = b; rate_at_ = now; }
        tracked_ = true;
        if (now - rate_at_ >= rate_ms) {
            rate_ = (turned_ - rate_from_) * 1000 / static_cast<float>(now - rate_at_);
            rate_from_ = turned_; rate_at_ = now;
        }
    }
    int hurry(bool assist) const noexcept {
        if (assist) return turned_ < half_deg ? 32767 : 0;
        const float wanted = turned_ < wait_deg ? std::sqrt(2 * easing * (wait_deg - turned_)) : 0;
        return rate_ > wanted + slack ? -32767 : rate_ + slack < wanted ? 32767 : 0;
    }
    bool active_{}, over_{}, tracked_{}, let_go_{};
    int side_{}, turn_{};
    float turned_{}, rate_{}, rate_from_{};
    std::array<float, 6> axes_{};
    std::uint64_t rate_at_{};
    std::size_t place_{};
    std::uint64_t started_{}, last_{}, read_{}, stick_at_{}, asked_{}, quit_{};
    Phase phase_{};
};
}
