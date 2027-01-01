#pragma once
// The grace after a push: found by name in a map laid out as the game's, and kept only as asked.
// The model below is what the game's scripts were measured to do with the two values.
#include "Engine/Game/Skater/push_grace.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>
namespace push_grace_cases {
namespace grace = dingosdk::push_grace;
namespace layout = grace::layout;

struct Memory {
    std::map<std::uintptr_t, unsigned char> bytes;
    template<class T> void put(std::uintptr_t at, const T& value) {
        unsigned char raw[sizeof(T)];
        std::memcpy(raw, &value, sizeof(T));
        for (std::size_t i = 0; i < sizeof(T); ++i) bytes[at + i] = raw[i];
    }
    void text(std::uintptr_t at, std::string_view value) {
        for (std::size_t i = 0; i <= value.size(); ++i) bytes[at + i] = i < value.size() ? static_cast<unsigned char>(value[i]) : 0;
    }
    template<class T> bool operator()(std::uintptr_t at, T& value) const noexcept {
        unsigned char raw[sizeof(T)];
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            const auto found = bytes.find(at + i);
            if (found == bytes.end()) return false;
            raw[i] = found->second;
        }
        std::memcpy(&value, raw, sizeof(T));
        return true;
    }
};
constexpr std::uintptr_t base = 0x140000000, entity = 0x20000, list = 0x28000, components = 0x24000, record = 0x26000, object = 0x23000, map = 0x22000, nodes = 0x30000, keys = 0x50000, names = 0x60000, values = 0x80000;
constexpr int node_count = 129, timer_at = 17, limit_at = 90;
constexpr int component_count = 39, scripts_at = 9;
constexpr std::uintptr_t component(int i) { return components + static_cast<std::uintptr_t>(i) * 0x80; }
constexpr std::uintptr_t entry(int i) { return list + layout::first_component + static_cast<std::uintptr_t>(i) * layout::component_stride; }
constexpr std::uintptr_t node(int i) { return nodes + static_cast<std::uintptr_t>(i) * 0x40; }
// A balanced tree of 129 variables, 0 the lowest key.
inline std::uintptr_t branch(Memory& m, int low, int high) {
    if (low >= high) return 0;
    const int middle = (low + high) / 2;
    m.put(node(middle) + layout::node_left, branch(m, low, middle));
    m.put(node(middle) + layout::node_right, branch(m, middle + 1, high));
    return node(middle);
}
inline Memory world() {
    Memory m;
    m.put(entity + layout::components, list);
    for (int i = 0; i < component_count; ++i) {
        m.put(entry(i), component(i));
        m.put(component(i), base + (i == scripts_at ? layout::scripts_class : std::uintptr_t{0x6000000} + static_cast<std::uintptr_t>(i) * 0x100));
        m.put(component(i) + layout::component_list, list);
    }
    m.put(entry(component_count), std::uintptr_t{0x80}); // what follows the list
    m.put(component(scripts_at) + layout::scripts_record, record);
    for (const auto at : layout::record_variables) m.put(record + at, object);
    m.put(object, base + layout::variables_class);
    m.put(object + layout::variables_map, map);
    m.put(map + layout::map_root, branch(m, 0, node_count));
    for (int i = 0; i < node_count; ++i) {
        const auto key = keys + static_cast<std::uintptr_t>(i) * 0x40, name = names + static_cast<std::uintptr_t>(i) * 0x80, value = values + static_cast<std::uintptr_t>(i) * 8;
        m.put(node(i) + layout::node_key, key);
        m.put(node(i) + layout::node_type, base + layout::value_type);
        m.put(node(i) + layout::node_value, value);
        m.put(key + layout::key_name, name);
        m.text(name, i == timer_at ? std::string(layout::timer) : i == limit_at ? std::string(layout::limit)
                                   : "Gameplay/SkaterVariables/EATVariable_Friction_Other" + std::to_string(i));
        m.put(value, 1.0f);
    }
    return m;
}
template<class Check> void lookup(Check&& confirm) {
    auto m = std::make_unique<Memory>(world());
    const auto look = [&] { return grace::find(*m, base, grace::map_of(*m, base, entity)); };
    const auto good = look();
    confirm(good && good.timer == values + timer_at * 8 && good.limit == values + limit_at * 8 && grace::still(*m, base, good),
          "both values are found by name in the skater's variables");
    // Anything that is not the layout measured leaves the game alone.
    const auto broken = [&](const char* what, auto&& change) {
        *m = world();
        change(*m);
        confirm(!look(), what);
    };
    broken("a renamed timer finds nothing", [](Memory& w) { w.text(names + timer_at * 0x80, "Gameplay/SkaterVariables/EATVariable_Friction_GraceTimer2"); });
    broken("a shorter name finds nothing", [](Memory& w) { w.text(names + limit_at * 0x80, "Gameplay/SkaterVariables/EATVariable_SpeedModel_GraceMaxSpee"); });
    broken("a name found twice is not guessed at", [](Memory& w) { w.text(names + 3 * 0x80, layout::timer); });
    broken("a value of another type is refused", [](Memory& w) { w.put(node(limit_at) + layout::node_type, base + std::uintptr_t{0x765d8e8}); });
    broken("a value nowhere is refused", [](Memory& w) { w.put(node(timer_at) + layout::node_value, std::uintptr_t{}); });
    broken("two places naming two objects are refused", [](Memory& w) { w.put(record + layout::record_variables[1], object + 0x100); });
    broken("an object of another class is refused", [](Memory& w) { w.put(object, base + layout::variables_class + 8); });
    broken("no scripts, no values", [](Memory& w) { w.put(component(scripts_at), base + std::uintptr_t{0x6000000}); });
    broken("a component without its record is refused", [](Memory& w) { w.put(component(scripts_at) + layout::scripts_record, std::uintptr_t{}); });
    broken("two components for the scripts are not guessed at", [](Memory& w) { w.put(component(20), base + layout::scripts_class); });
    broken("the scripts of another entity are refused", [](Memory& w) { w.put(component(scripts_at) + layout::component_list, list + 0x1000); });
    // Build 915 found nothing in a game where its places held two floats of 1 (AC317).
    broken("what is no address is refused", [](Memory& w) { w.put(object + layout::variables_map, std::uintptr_t{0x3f8000003f800000}); });
    // The places two earlier versions went by held the map in one launch and this in the next: they
    // make no difference either way.
    const auto neighbours = [&](std::uintptr_t value) {
        *m = world();
        for (const auto at : {std::uintptr_t{0x78}, std::uintptr_t{0xfc8}, std::uintptr_t{0x1020}}) m->put(entity + at, value);
        return look() == good;
    };
    confirm(neighbours(object) && neighbours(0x3f8000003f800000) && neighbours(object + 0x5000), "what lies after the entity is never read as its own");
    // The component's place in the list is not fixed, and the list can end the readable memory.
    *m = world();
    m->put(entry(scripts_at), component(38));
    m->put(entry(38), component(scripts_at));
    for (std::size_t i = 0; i < sizeof(std::uintptr_t); ++i) m->bytes.erase(entry(component_count) + i);
    confirm(look() == good, "the scripts' component is found anywhere in the list");
    // A new map as three launches had it: the timer is there, the limit not before the skater has ridden.
    *m = world();
    m->text(names + limit_at * 0x80, "Gameplay/SkaterVariables/EATVariable_TurnMultiplier");
    const bool early = !look();
    m->text(names + limit_at * 0x80, layout::limit);
    confirm(early && look() == good, "a value the scripts make later is found once it is there");
    broken("a map that never ends is refused", [](Memory& w) { w.put(node(0) + layout::node_left, node(0)); });
    broken("an unreadable node is refused", [](Memory& w) { w.put(node(0) + layout::node_left, std::uintptr_t{0x999000}); });
    broken("no components, no values", [](Memory& w) { w.put(entity + layout::components, std::uintptr_t{}); });
    // A respawn may move a value or give its node to another variable.
    *m = world();
    m->put(node(timer_at) + layout::node_value, values + 0x1000);
    confirm(!grace::still(*m, base, good), "a moved value is looked up again");
    *m = world();
    m->put(node(timer_at) + layout::node_key, keys);
    confirm(!grace::still(*m, base, good), "a node of another variable is looked up again");
}

// The game's side, a step at a time (AC304 to AC315).
// The gain: a push from standing ends at 4.99 m/s, and with a limit far above that the board went
// on to 5.59, a factor of 1.12, along a curve of about 9 a second (AC423, AC425, AC429). That the
// limit is what stops it otherwise is inferred: both values were never logged beside the speed.
struct Board {
    float timer = 9, limit{}, speed{}, gain_to{};
    bool ramp{}, manual{};
    float dt = 1.0f / 30;
    void step(std::uint32_t state, bool pushing, bool braking) {
        if (state == 201) ramp = false;
        timer += dt;
        if (pushing) speed = std::min(9.4f, speed + 8 * dt);
        if (pushing) gain_to = speed * 1.12f;
        if (pushing && !ramp) {
            timer = layout::pushed;
            limit = speed; // a counted push earns its own speed
        }
        if (timer >= layout::ended) limit = gain_to = 0;
        if (state != 100) return;
        if (!pushing && !braking && speed < std::min(gain_to, limit))
            speed = std::min(limit, speed + (gain_to - speed) * (1 - std::exp(-9 * dt)));
        if (braking) speed = std::max(0.0f, speed - 3 * dt);
        else if (!pushing && (timer >= layout::ended || speed > limit + 0.05f)) speed = std::max(0.0f, speed - (manual ? 0.85f : 0.35f) * dt);
    }
};
template<class Check> void rides(Check&& confirm) {
    for (const int hz : {30, 60, 120}) {
        struct Ride {
            Board board;
            grace::Grace grace;
            int writes{};
            void step(grace::Wanted wanted, std::uint32_t state, bool pushing = false, bool braking = false) {
                board.step(state, pushing, braking);
                const auto before = board.speed;
                const auto change = grace.step(wanted, {state, pushing, braking, board.timer, board.limit, board.speed});
                if (change.timer) board.timer = *change.timer, ++writes;
                if (change.limit) board.limit = *change.limit;
                board.speed = before;
            }
            void run(double seconds, int rate, grace::Wanted wanted, std::uint32_t state, bool pushing = false, bool braking = false) {
                for (int i = 0; i < seconds * rate; ++i) step(wanted, state, pushing, braking);
            }
        };
        const auto fresh = [&] { Ride r; r.board.dt = 1.0f / static_cast<float>(hz); return r; };
        constexpr grace::Wanted none{}, pushes{true, false}, hold{false, true}, both{true, true};
        const std::string at = " at " + std::to_string(hz) + " Hz";
        const auto say = [&](bool ok, const char* what) { confirm(ok, (what + at).c_str()); };

        for (const auto wanted : {none, pushes}) { // a push after touching a ramp
            auto r = fresh();
            r.board.ramp = true;
            r.run(1, hz, wanted, 100, true);
            const auto top = r.board.speed;
            r.run(4, hz, wanted, 100);
            say(wanted.pushes ? r.board.speed > top - 0.05f : r.board.speed < top - 1, "after a ramp a push keeps its speed only when it counts");
            r.run(12, hz, wanted, 100);
            say(r.board.speed < top - 2, "with no push the board still slows down");
        }
        // A push gives the game's own speed, whether the game or we make it count (AC423: 5.0 after a
        // fall, 5.6 after a ride up a ramp).
        for (const double seconds : {0.2, 0.6, 1.0})
            for (const bool ramp : {false, true})
                for (const float left : {0.0f, 2.0f, 10.0f}) { // the limit before: none, a slower push's, a held line's
                    auto r = fresh();
                    if (left > 0) r.board.timer = 0, r.board.limit = left;
                    if (left == 10.0f) r.run(0.2, hz, hold, 100);
                    r.board.ramp = ramp;
                    r.run(seconds, hz, pushes, 100, true);
                    const auto top = r.board.speed;
                    auto fastest = top;
                    for (int i = 0; i < 4 * hz; ++i) r.step(pushes, 100), fastest = std::max(fastest, r.board.speed);
                    // A held line's limit is only taken back a step after the push.
                    say(fastest < top + (ramp && left == 10.0f ? 0.3f : 0.06f), "a push gives no more than the game's own speed");
                    say(r.board.speed > top - 0.06f, "and keeps it");
                }
        { // three pushes in a row after a ramp: each adds its speed, and the last one's is kept
            auto r = fresh();
            r.board.ramp = true;
            float top{};
            for (int i = 0; i < 3; ++i) {
                const auto before = r.board.speed;
                r.run(0.3, hz, pushes, 100, true);
                top = r.board.speed;
                say(top > before + 2, "each push adds its speed");
                r.run(0.6, hz, pushes, 100);
                say(r.board.speed > top - 0.06f && r.board.speed < top + 0.06f, "and the board rolls on at it");
            }
            r.run(4, hz, pushes, 100);
            say(r.board.speed > top - 0.06f, "the last push's speed is kept");
        }
        { // a push at a speed from a big ramp: the limit never goes above what it was before
            grace::Grace g;
            (void)g.step(pushes, {100, true, false, 9, 0, 15});
            say(g.step(pushes, {100, false, false, -3.4f, 0, 15}).limit == grace::Grace::kept_limit, "a fast push gets no more than the old limit");
            (void)g.step(pushes, {100, true, false, 9, 0, 5});
            say(g.step(pushes, {100, false, false, -3.4f, 0, std::nanf("")}) == grace::Change{}, "a speed that makes no sense changes nothing");
        }
        { // a push the game counts is left as it is
            auto r = fresh();
            r.run(1, hz, pushes, 100, true);
            const auto top = r.board.speed;
            r.run(8, hz, pushes, 100);
            say(r.writes == 0 && r.board.speed > top - 0.05f, "a push that counts by itself is not touched");
            r.run(3, hz, pushes, 100);
            say(r.board.speed < top - 0.5f, "and its grace ends when the game ends it");
        }
        for (const float started : {-3.0f, 0.0f, 4.9f, 9.0f, 300.0f}) { // a combo, also one begun after the grace ended
            auto r = fresh();
            r.board = {started, started < 5 ? 9.4f : 0, 9.2f, 0, true, true, 1.0f / static_cast<float>(hz)};
            r.run(0.5, hz, hold, 401);
            r.run(0.7, hz, hold, 201);
            r.board.ramp = true;
            r.run(6, hz, hold, 100);
            say(r.board.speed > 9.15f, "a held combo keeps its speed along the flat");
            say(r.writes <= 12, "with about one write a second");
            r.run(1, hz, hold, 100, false, true);
            say(r.board.speed < 6.5f, "braking slows the board as always");
            const auto left = r.board.speed;
            r.run(0.2, hz, none, 100);
            say(r.board.speed > left - 0.05f, "nothing brakes when the combo ends");
            r.run(12, hz, none, 100);
            say(r.board.speed < left - 1, "afterwards the board slows as always");
        }
        for (const std::uint32_t state : {300u, 504u, 605u, 700u}) { // a fall, on foot, being placed
            auto r = fresh();
            r.board.ramp = true;
            r.run(1, hz, both, state, true);
            say(r.writes == 0 && r.board.limit == 0, "no grace is given off the board");
        }
        { // braking through a push after a ramp, and nonsense in the values
            grace::Grace g;
            say(g.step(both, {100, false, true, 9, 0, 5}) == grace::Change{}, "no hold while braking");
            say(g.step(both, {100, true, false, std::nanf(""), 0, 5}) == grace::Change{} && g.step(both, {100, true, false, 1, -4, 5}) == grace::Change{} &&
                    g.step(both, {100, true, false, -900, 5, 5}) == grace::Change{},
                "values that make no sense are left alone");
        }
    }
}
template<class Check> void run(Check&& confirm) {
    lookup(confirm);
    rides(confirm);
}
}
