#pragma once
#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace dingosdk::plugins {
// The physics values a plugin may change only while the player is on their own.
// How fast a rider can land and stay on the board is one, and so is how fast they can
// fall before the game throws them off: lifted, every drop can be ridden away from,
// which the others in a session can't do. Switching the check for bad landings off does
// the same (the Deck's search of 2027-01-01 named it). The plugin needs no
// permission to read the session for that, the refusal is here. The player's own
// trainer is not asked: a host has its own say over that.
inline constexpr std::string_view bad_landing_check = "physicsmode.wipeoutcheckforbadlanding";
inline constexpr std::array<std::string_view, 5> offline_values{
    bad_landing_check, "physicswipeout.maxspeedlandingonboard", "wipeoutfallspeed.lowmaxspeed_ground",
    "wipeoutfallspeed.normalmaxspeed_ground", "wipeoutfallspeed.highmaxspeed_ground"};
// Where `id` is in that list, in any case; its size for every other value.
inline std::size_t offline_tuning_index(std::string_view id) noexcept {
    const auto same = [id](std::string_view name) {
        return std::ranges::equal(id, name, [](char a, char b) {
            return (a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a) == b;
        });
    };
    return static_cast<std::size_t>(std::ranges::find_if(offline_values, same) - offline_values.begin());
}
inline bool tuned_only_offline(std::string_view id) noexcept { return offline_tuning_index(id) < offline_values.size(); }
// A switch left on is no help, so a preset that only names it may be used in a session.
inline bool makes_landings_easier(std::string_view id, double value) noexcept {
    const auto at = offline_tuning_index(id);
    return at < offline_values.size() && (offline_values[at] != bad_landing_check || value != 1);
}
inline constexpr std::string_view offline_tuning_reason =
    "what a fall or a landing may be like cannot be changed during a multiplayer session";

// Keeps those values out of a session, whether the plugin asks during one or held
// them already when it began. `Trainer` is where the values are: tune(plugin, id, value)
// and preset(plugin, name, values), both empty when done.
class OfflineTuning {
public:
    using Values = std::optional<std::map<std::string, double, std::less<>>>;
    template<class Trainer>
    std::string tune(Trainer&& trainer, bool online, std::string_view plugin, std::string_view id, std::optional<double> value) {
        const auto at = offline_tuning_index(id);
        const bool limited = value && makes_landings_easier(id, *value);
        if (limited && online) return std::string(offline_tuning_reason);
        auto why = trainer.tune(plugin, id, value);
        if (at < tuned_by_.size() && why.empty() && (limited || tuned_by_[at] == plugin)) tuned_by_[at] = limited ? std::string(plugin) : std::string{};
        return why;
    }
    template<class Trainer>
    std::string preset(Trainer&& trainer, bool online, std::string_view plugin, std::string_view name, Values values) {
        const bool limited = values && std::ranges::any_of(*values, [](const auto& value) { return makes_landings_easier(value.first, value.second); });
        if (limited && online) return std::string(offline_tuning_reason);
        auto why = trainer.preset(plugin, name, std::move(values));
        if (why.empty()) preset_by_ = limited ? std::string(plugin) : std::string{};
        return why;
    }
    // Every tick. A letting go that fails is tried again in the next one.
    template<class Trainer>
    void tick(Trainer&& trainer, bool online) {
        if (!online) return;
        for (std::size_t at = 0; at < tuned_by_.size(); ++at)
            if (auto& holder = tuned_by_[at]; !holder.empty() && trainer.tune(holder, offline_values[at], std::nullopt).empty()) holder.clear();
        if (!preset_by_.empty() && trainer.preset(preset_by_, {}, std::nullopt).empty()) preset_by_.clear();
    }
    // The plugin stopped; the trainer has let go of everything it held.
    void release(std::string_view plugin) {
        for (auto& holder : tuned_by_)
            if (holder == plugin) holder.clear();
        if (preset_by_ == plugin) preset_by_.clear();
    }
private:
    std::array<std::string, offline_values.size()> tuned_by_;
    std::string preset_by_;
};
}
