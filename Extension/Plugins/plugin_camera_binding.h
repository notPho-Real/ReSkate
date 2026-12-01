#pragma once
#include "Extension/Skater/control_program.h"
#include <optional>

namespace dingosdk::plugins {
// Optional camera lifetime tied to a native input owner. Losing this binding
// does not make it an ordinary, unbound camera; only explicit release does.
struct CameraInputLease {
    control_program::Binding input{};
    std::optional<std::uint64_t> published;
    bool current(const std::optional<control_program::Binding>& observed,
                 std::uint64_t now,bool require_output=true) const noexcept {
        return observed && *observed==input && (!require_output ||
            (published && now>=*published && now-*published<=150));
    }
};
}
