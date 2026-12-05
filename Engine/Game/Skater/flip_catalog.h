#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace dingosdk::skater_actions::flips {
// Existing authenticated ordinary launch identities for the supported build.
// No controller bindings or repeat-selection policy belongs in this table.
struct Identity {
    std::string_view name;
    std::uint8_t ordinary, nollie;
};
inline constexpr std::array catalog{
    Identity{"kickflip",2,17}, Identity{"heelflip",3,18},
    Identity{"impossible",36,38}, Identity{"pop_shove_it",4,19},
    Identity{"hardflip",9,20}, Identity{"inward_heelflip",6,24},
    Identity{"varial_kickflip",5,23}, Identity{"varial_heelflip",8,21},
    Identity{"shove_it_360",10,28}, Identity{"hardflip_360",15,26},
    Identity{"inward_heelflip_360",12,30}, Identity{"flip_360",11,29},
    Identity{"heelflip_360",14,27}, Identity{"fs_pop_shove_it",7,22},
    Identity{"fs_shove_it_360",13,25}, Identity{"frontfoot_impossible",37,39},
};
constexpr const Identity* find(std::string_view name) noexcept {
    for(const auto& item:catalog)if(item.name==name)return &item;
    return nullptr;
}
}
