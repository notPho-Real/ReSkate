#pragma once
// The game's own moves that a caller may ask for by name. Each row says which
// controls make the game do it, and what shows that it did. Nothing here
// writes a state, an animation or a launch: the game still decides.
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace dingosdk::moves {
enum class Kind : std::uint8_t { plant, slide, fingerflip, body_flip };
enum class Id : std::uint8_t {
    none, no_comply, boneless, beanplant, fastplant_left, fastplant_right,
    powerslide_frontside, powerslide_backside, kick_fingerflip, heel_fingerflip, bs_fingerflip, fs_fingerflip,
    front_flip, back_flip, frontside_roll, backside_roll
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
inline constexpr std::array<Move, 15> catalog{{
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
struct Output {
    bool owned{};
    std::uint16_t buttons{};
    std::uint8_t left_trigger{}, right_trigger{};
    std::int16_t left_x{}, left_y{}, right_y{};
};
inline constexpr unsigned riding_state = 100, sliding_state = 101, push_state = 103, plant_state = 602;

// First the hand or foot the move starts from, and once the game shows it,
// the button or flick that makes the plant. The game owns the rest.
class PlantInput {
public:
    static constexpr std::uint64_t grab_limit_ms = 1000, entry_limit_ms = 300;
    // A push that has just begun is finished before the feet change: 1.43 s measured.
    static constexpr std::uint64_t push_limit_ms = 2000;
    bool start(const Move& move, std::uint64_t now, const PlantObservation& seen) noexcept {
        if (active() || move.kind != Kind::plant || !seen.fresh(now) || seen.state != riding_state || seen.no_comply || seen.boneless)
            return false;
        *this = {};
        move_ = &move; started_ = now; last_step_ = seen.step; phase_ = Phase::preparing;
        return true;
    }
    Output poll(std::uint64_t now, const PlantObservation& seen, bool options_read) noexcept {
        if (!active()) return {};
        const auto id = move_->id;
        const auto limit = id == Id::no_comply ? push_limit_ms : grab_limit_ms;
        if (!seen.fresh(now) || seen.step < last_step_ || now < started_ || now - started_ > limit ||
            (seen.state != riding_state && seen.state != push_state && seen.state != plant_state)) return end(Phase::refused);
        last_step_ = seen.step;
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
    std::uint64_t started_{}, prepared_at_{}, issued_at_{}, prepared_step_{}, last_step_{};
    bool prepared_{}, issued_{};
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

// The whole skater turns over: in this game that is a held grab with the left
// stick up or down, and off to a side for a roll. The stick stays there until
// the board has been upside down and is coming up again, so one request is one
// turn. The board's own up axis decides, never a time or an animation.
class BodyFlipInput {
public:
    static constexpr std::uint64_t turn_limit_ms = 900, limit_ms = 2500, unread_ms = 150;
    static constexpr float over = -.5f, upright = .25f, start_least = -.3f;
    bool start(const Move& move, bool mirror, std::uint64_t now, std::optional<float> up) noexcept {
        if (active_ || move.kind != Kind::body_flip || !up || *up < start_least) return false;
        *this = {};
        const bool roll = move.id == Id::frontside_roll || move.id == Id::backside_roll;
        const bool right = (move.id == Id::frontside_roll) != mirror;
        if (roll) {
            x_ = right ? SlideInput::diagonal : static_cast<std::int16_t>(-SlideInput::diagonal);
            y_ = static_cast<std::int16_t>(-SlideInput::diagonal);
        } else y_ = move.id == Id::front_flip ? std::int16_t{32767} : std::int16_t{-32767};
        active_ = true; started_ = last_ = read_ = now; phase_ = Phase::preparing;
        return true;
    }
    // held: the grab's button is down. Let go before the board is over, the
    // turn is given up. After that it is finished, or the skater lands on their head.
    Output poll(std::uint64_t now, bool airborne, bool held, std::optional<float> up) noexcept {
        if (!active_) return {};
        if (!airborne || now < last_ || now - last_ > unread_ms || now - started_ > limit_ms) return end(Phase::refused);
        last_ = now;
        if (up) {
            read_ = now;
            if (*up <= over) over_ = true;
            else if (over_ && *up >= upright) return end(Phase::entered);
        } else if (now - read_ > unread_ms) return end(Phase::refused);
        if (!over_ && (!held || now - started_ > turn_limit_ms)) return end(Phase::refused);
        Output out{true};
        out.left_x = x_; out.left_y = y_;
        return out;
    }
    bool active() const noexcept { return active_; }
    Phase phase() const noexcept { return phase_; }
private:
    Output end(Phase phase) noexcept { *this = {}; phase_ = phase; return {}; }
    bool active_{}, over_{};
    std::int16_t x_{}, y_{};
    std::uint64_t started_{}, last_{}, read_{};
    Phase phase_{};
};
}
