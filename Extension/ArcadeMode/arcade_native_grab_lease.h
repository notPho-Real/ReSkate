#pragma once
#include "arcade_trick_table.h"
#include "Engine/Game/Skater/grab_lease.h"

namespace dingosdk::arcade_mode::native_grab {
using skater_actions::grabs::IdentityObservation;
using skater_actions::grabs::FooterObservation;
using skater_actions::grabs::RetargetObservation;
using skater_actions::grabs::sample_footer_state;
using skater_actions::grabs::observe_identity;
using skater_actions::grabs::foot_button;
// Selector RS coordinates preserve the original qualified-stance producer.
// They select the family before the original blendspace applies tweak X/Y;
// no hand, family enum, animation ID or score is written by this control map.
inline constexpr auto pilots=[] {
    constexpr auto count=[] {std::size_t n=0;for(const auto& t:trick_registry)n+=t.grab_variant_count;return n;}();
    std::array<Pilot,count> result{};
    for(const auto& t:trick_registry)for(unsigned i=0;i<t.grab_variant_count;++i) {
        const auto& variant=t.grab_variants[i];result[variant.actor_index]=variant;
    }
    return result;
}();
constexpr ArcadeTrick extended_grab(std::int16_t direction,ArcadeTrick selected=ArcadeTrick::double_grab) noexcept {
    return extended_grab_binding(trick_registry,direction,selected);
}
constexpr const Pilot* pilot(ArcadeTrick trick) noexcept {
    for (const auto& p:pilots) if (p.trick==trick) return &p;
    return nullptr;
}

// Compatibility lookup only; native hold and release have one implementation.
class Lease : public skater_actions::grabs::Lease {
public:
    bool request(ArcadeTrick trick,std::uint64_t now,bool held) noexcept {
        return skater_actions::grabs::Lease::request(pilot(trick),now,held);
    }
    const Pilot* selected() const noexcept {
        return static_cast<const Pilot*>(skater_actions::grabs::Lease::selected());
    }
};
}
