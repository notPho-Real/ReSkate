#pragma once
#include <cstdint>
#include <string>
#include <string_view>

// The local skater's grace after a push, for plugins (reskate.skater.push_grace): the few seconds
// in which the game lets a rolling board keep its speed. How the game keeps it is in
// Engine/Game/Build/20260929/push_grace.h, what is done with it in Engine/Game/Skater/push_grace.h.
namespace dingosdk::push_grace {
// Requires the validated build and No Bail started (its physics-step listeners).
bool start() noexcept;

enum class Kind : std::uint8_t {
    pushes, // every push starts the grace, also one the game does not count because the board
            // touched a ramp since it last left the ground
    hold,   // the grace does not end while the skater rolls, flies or grinds and is not braking
};
// Client thread. An ask stands for 300 ms (ask every tick); after the last one the grace runs out by
// itself. One plugin a kind at a time. Empty when done, else why not.
std::string ask(std::string_view owner, Kind kind, bool on);
// Whether the game's values were found: nullopt before the first physics step that looked.
struct Status {
    bool looked{}, found{};
    std::uint32_t pushes{}, holds{}; // how often each has put the grace back
};
Status status() noexcept;
// Whatever the plugin asked.
void release(std::string_view owner);
}
