#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <optional>

namespace dingosdk::control_clearance {
// Public values only. Tickets are scoped to the caller's original input session;
// no world address, body handle or native action authority crosses this boundary.
inline constexpr unsigned maximum_rays=128;
struct Ray {std::array<float,3> from{},to{};};
struct Request {
    enum class Operation {begin,poll,cancel};
    Operation operation{Operation::cancel};
    std::uint64_t ticket{},session{},epoch{},sequence{},step{},valid_until{};
    unsigned control{};
    std::vector<Ray> rays;
    std::optional<std::array<float,3>> landing{}; // Optional probe location only, never a supplied normal.
    std::optional<std::array<float,3>> wall{}; // Horizontal way out of the wall at `landing`. Measured there, never trusted.
    bool require_lip{}; // No alternate trajectory when the terminal strips or measured face fail.
};
enum class State {unavailable,pending,clear,cancelled};
struct Result {
    State state{State::unavailable};
    std::uint64_t ticket{};
    unsigned completed{},count{},native_casts{},rays{};
    bool accounting_valid{true};
    struct Surface {std::array<float,3> point{},normal{};};
    std::optional<Surface> lip{}; // Value copy, only from the final authenticated cast.
};
}
