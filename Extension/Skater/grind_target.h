#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
namespace dingosdk::grind_target {
bool start_air_selection(std::uintptr_t base) noexcept;
struct Target { bool available{}, targeting{}; std::array<float,3> direction{}; };
std::optional<Target> read();
// Native target class 0..6, and the requested alignment sign. Nil releases this plugin's lease.
std::string request(std::string_view owner, std::optional<int> type, bool negative);
void release(std::string_view owner);
}
