#pragma once
#include "Engine/Game/Build/20260929/push_grace.h"
#include <array>
#if defined(DINGOSDK_DEV_TOOLS)
#include "Engine/Game/Build/20260929/engine.h"
#include <bit>
#include <cstdio>
#include <map>
#include <string>
#endif
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

// The game's grace after a push, found and kept (what the values mean: the build header). Nothing
// here touches the game by itself: `Read` reads memory, and the caller writes what step() asks for.
namespace dingosdk::push_grace {
namespace layout = game::build::v20260929::push_grace;

struct Found {
    std::uintptr_t map{}, timer{}, limit{};         // the map, and where the two values are
    std::uintptr_t timer_node{}, limit_node{};      // their nodes, to tell that they still are
    explicit operator bool() const noexcept { return timer && limit; }
    bool operator==(const Found&) const = default;
};
// The entity's component that runs its scripts, 0 without exactly one.
template<class Read> std::uintptr_t scripts_of(Read&& read, std::uintptr_t base, std::uintptr_t entity) noexcept {
    std::uintptr_t list{}, found{};
    if (!entity || !read(entity + layout::components, list) || !list) return 0;
    for (std::size_t i = 0; i < layout::most_components; ++i) {
        std::uintptr_t component{}, kind{}, owner{};
        // The list ends at the first entry that is not a component of this entity.
        if (!read(list + layout::first_component + i * layout::component_stride, component) || !component ||
            !read(component + layout::component_list, owner) || owner != list || !read(component, kind)) break;
        if (kind != base + layout::scripts_class) continue;
        if (found) return 0;
        found = component;
    }
    return found;
}
// The variables' map of an entity, 0 without one.
template<class Read> std::uintptr_t map_of(Read&& read, std::uintptr_t base, std::uintptr_t entity) noexcept {
    const auto scripts = scripts_of(read, base, entity);
    std::uintptr_t record{}, object{}, again{}, kind{}, map{};
    if (!scripts || !read(scripts + layout::scripts_record, record) || !record ||
        !read(record + layout::record_variables[0], object) || !object || !read(record + layout::record_variables[1], again) ||
        again != object || !read(object, kind) || kind != base + layout::variables_class ||
        !read(object + layout::variables_map, map)) return 0;
    return map;
}
template<class Read> bool named(Read&& read, std::uintptr_t key, std::string_view name) noexcept {
    std::uintptr_t text{};
    if (!key || !read(key + layout::key_name, text) || !text) return false;
    for (std::size_t i = 0; i <= name.size(); ++i) {
        char letter{};
        if (!read(text + i, letter) || letter != (i < name.size() ? name[i] : '\0')) return false;
    }
    return true;
}
template<class Read> std::uintptr_t value_of(Read&& read, std::uintptr_t base, std::uintptr_t node) noexcept {
    std::uintptr_t type{}, value{};
    if (!read(node + layout::node_type, type) || type != base + layout::value_type || !read(node + layout::node_value, value) || (value & 3)) return 0;
    return value;
}
// Every variable's node and key, in no order, until `visit` returns false. False when the tree is
// not one: unreadable, or without an end.
template<class Read, class Visit> bool walk(Read&& read, std::uintptr_t map, Visit&& visit) noexcept(noexcept(visit(map, map))) {
    constexpr std::size_t most_nodes = 1024, most_waiting = 64;
    std::array<std::uintptr_t, most_waiting> waiting{};
    std::size_t count{}, seen{};
    if (!map || !read(map + layout::map_root, waiting[0]) || !waiting[0]) return false;
    count = 1;
    while (count) {
        const auto node = waiting[--count];
        if (++seen > most_nodes) return false;
        std::uintptr_t left{}, right{}, key{};
        if (!read(node + layout::node_left, left) || !read(node + layout::node_right, right) || !read(node + layout::node_key, key)) return false;
        if (!visit(node, key)) return false;
        for (const auto next : {left, right})
            if (next) {
                if (count == waiting.size()) return false;
                waiting[count++] = next;
            }
    }
    return true;
}
// Both values by name. Nothing when either is missing, named twice or not a number.
template<class Read> Found find(Read&& read, std::uintptr_t base, std::uintptr_t map) noexcept {
    Found out{map};
    const bool whole = walk(read, map, [&](std::uintptr_t node, std::uintptr_t key) noexcept {
        const bool timer = named(read, key, layout::timer), limit = !timer && named(read, key, layout::limit);
        if (!timer && !limit) return true;
        auto& at = timer ? out.timer : out.limit;
        const auto value = value_of(read, base, node);
        if (at || !value) return false;
        at = value;
        (timer ? out.timer_node : out.limit_node) = node;
        return true;
    });
    if (!whole) return {};
    return out ? out : Found{};
}
#if defined(DINGOSDK_DEV_TOOLS)
// Everything the scripts remember, as text by short name, to see what differs between two pushes
// that look alike. Numbers and flags as they are, any other type as its type and its first words.
template<class Read> std::map<std::string, std::string> remembered(Read&& read, std::uintptr_t base, std::uintptr_t map) {
    std::map<std::string, std::string> out;
    const bool whole = walk(read, map, [&](std::uintptr_t node, std::uintptr_t key) {
        std::uintptr_t text{}, type{}, at{};
        std::string name;
        if (!key || !read(key + layout::key_name, text) || !text) return true;
        for (char letter{}; name.size() < 160 && read(text + name.size(), letter) && letter >= ' ' && letter <= '~';) name += letter;
        for (const std::string_view cut : {std::string_view("/"), std::string_view("EATVariable_")})
            if (const auto found = name.rfind(cut); found != name.npos) name.erase(0, found + cut.size());
        if (name.empty() || !read(node + layout::node_type, type) || !read(node + layout::node_value, at) || !at) return true;
        std::array<std::uint32_t, 4> words{};
        unsigned char flag{};
        const auto number = [](std::uint32_t word) { char buffer[24]; std::snprintf(buffer, sizeof(buffer), "%.5g", static_cast<double>(std::bit_cast<float>(word))); return std::string(buffer); };
        std::string value;
        if (type == base + game::build::v20260929::engine::bool_type) value = read(at, flag) ? (flag ? "true" : "false") : "unread";
        else if (type == base + layout::value_type) value = read(at, words[0]) ? number(words[0]) : "unread";
        else if (type == base + game::build::v20260929::engine::int32_type || type == base + game::build::v20260929::engine::uint32_type)
            value = read(at, words[0]) ? std::to_string(static_cast<std::int32_t>(words[0])) : "unread";
        else {
            char buffer[24];
            std::snprintf(buffer, sizeof(buffer), "%llx", static_cast<unsigned long long>(type - base));
            value = std::string("type ") + buffer;
            for (std::size_t i = 0; i < words.size() && read(at + i * 4, words[i]); ++i) value += (i ? "/" : " ") + number(words[i]);
        }
        out.insert_or_assign(std::move(name), std::move(value));
        return true;
    });
    if (!whole) out.clear();
    return out;
}
#endif
// The same two nodes still hold the same two values.
template<class Read> bool still(Read&& read, std::uintptr_t base, const Found& found) noexcept {
    std::uintptr_t key{};
    return found && read(found.timer_node + layout::node_key, key) && named(read, key, layout::timer) &&
           value_of(read, base, found.timer_node) == found.timer && read(found.limit_node + layout::node_key, key) &&
           named(read, key, layout::limit) && value_of(read, base, found.limit_node) == found.limit;
}

struct Wanted {
    bool pushes{}; // every push counts
    bool hold{};   // the grace does not end
};
struct Sample {
    std::uint32_t state{}; // the physics state
    bool pushing{}, braking{};
    float timer{}, limit{};
};
struct Change {
    std::optional<float> timer, limit;
    bool operator==(const Change&) const = default;
};
// On the board, on the ground or in the air, or on a rail: not a fall, walking or being placed.
constexpr bool rolls(std::uint32_t state) noexcept {
    return (state >= 100 && state <= 103) || state == 200 || state == 201 || (state >= 400 && state <= 406);
}
class Grace {
public:
    static constexpr float kept_limit = 10.0f; // what the scripts leave there after a run of pushes and a rail
    static constexpr float renew_at = -2.5f;   // a second after a push: one write a second while held
    // Once each physics step. It only ever puts back what a push that counts puts there, so the
    // board keeps its speed and never gains any. When nothing is asked the values are left where
    // they are: the grace then ends by itself, 5 to 8.5 s later.
    Change step(const Wanted& wanted, const Sample& sample) noexcept {
        Change out;
        const bool readable = std::isfinite(sample.timer) && std::isfinite(sample.limit) && sample.timer >= -20 && sample.limit >= 0 && sample.limit <= 100;
        if (!readable || !rolls(sample.state)) {
            pushed_ = false;
            return out;
        }
        const bool riding = sample.state == 100 || sample.state == 101;
        if (wanted.pushes && riding && sample.pushing) {
            if (sample.timer > layout::pushed) out.timer = layout::pushed;
            pushed_ = true;
        } else if (pushed_) {
            // The scripts set the limit from the push once the timer runs. A push they did not
            // count can leave none.
            pushed_ = false;
            if (sample.timer < layout::ended && sample.limit <= 0) out.limit = kept_limit;
        }
        if (wanted.hold && !sample.braking) {
            if (!out.timer && sample.timer > renew_at) out.timer = layout::pushed;
            if (sample.limit < kept_limit) out.limit = kept_limit;
        }
        return out;
    }
    void reset() noexcept { pushed_ = false; }

private:
    bool pushed_{};
};
}
