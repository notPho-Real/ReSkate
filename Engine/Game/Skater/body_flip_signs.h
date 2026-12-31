#pragma once
#include "Engine/Game/Build/20260929/body_flip.h"
#include "Engine/Game/Skater/moves.h"
#include <span>

namespace dingosdk::moves {
// The first words of request_words, as the game publishes them on each step.
constexpr BodyObservation read_body(std::span<const std::uint32_t, 3> words) noexcept {
    namespace native = game::build::v20260929::body_flip;
    BodyObservation seen;
    seen.valid = true;
    seen.asked = (words[native::asked_word] & (native::front_asked | native::back_asked)) != 0;
    seen.hands = (words[native::hands_word] & native::hands) != 0;
    seen.turning = (words[native::turning_word] & native::turning) != 0;
    seen.assist = (words[native::hands_word] & native::landing_assist) != 0;
    return seen;
}
}
