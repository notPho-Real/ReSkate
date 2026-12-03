#pragma once
#include "control_program.h"

namespace dingosdk::prepared_contact_motion {
// Owned physical transaction observation, distinct from the input queue's
// submitted receipt. No handle in this copy grants another physical operation.
struct Receipt {
    enum class State {none,holding,released,cancelled};
    State state{};
    std::uint64_t sequence{},contact{},started_at{},finished_at{};
    skater_control::Frame frame{};
    surface_probe::Vec point{},normal{},anchor{};
    std::uint64_t expires_at{};
};
Receipt receipt(const control_program::Binding&,std::uint64_t sequence) noexcept;
void cancel(const control_program::Binding&) noexcept;

}
