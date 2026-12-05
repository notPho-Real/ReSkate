#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace dingosdk::control_clearance {
// Public values only. Tickets are scoped to the caller's original input session;
// no world address, body handle or native action authority crosses this boundary.
inline constexpr unsigned maximum_rays=128;
struct Ray {std::array<float,3> from{},to{};};
struct Request {
    enum class Operation {begin,poll,cancel,observe};
    Operation operation{Operation::cancel};
    std::uint64_t ticket{},session{},epoch{},sequence{},step{},valid_until{};
    std::uint64_t retain_ticket{};
    unsigned control{};
    std::vector<Ray> rays;
};
enum class State {unavailable,pending,clear,cancelled,observed};
struct Surface {
    bool valid{};
    std::array<float,3> point{},normal{};
    unsigned group{}; // Equality only within this result, never a native handle.
};
struct Result {
    State state{State::unavailable};
    std::uint64_t ticket{};
    unsigned completed{},count{},native_casts{},rays{};
    bool accounting_valid{true};
    std::vector<Surface> surfaces;
};
}
