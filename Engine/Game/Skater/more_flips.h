#pragma once
#include "flip_catalog.h"

// More of the game's flips. Kept beside flip_catalog.h, which the old arcade
// tests all include, so that a new flip does not bring every one of them along.
namespace dingosdk::skater_actions::flips {
inline constexpr std::array more{
    Identity{"fs_shove_it",7,22}, Identity{"shove_it_360",10,28},
    Identity{"fs_shove_it_360",13,25}, Identity{"heelflip_360",14,27}, // Laserflip
    Identity{"hardflip_360",15,26}, Identity{"inward_heelflip_360",12,30},
    Identity{"front_foot_impossible",37,39},
};
constexpr const Identity* find_any(std::string_view name) noexcept {
    if(const auto* item=find(name))return item;
    for(const auto& item:more)if(item.name==name)return &item;
    return nullptr;
}
}
