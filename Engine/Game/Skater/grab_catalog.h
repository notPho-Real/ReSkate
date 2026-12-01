#pragma once
#include <array>
#include <cstdint>
#include <string_view>

// Native selector, pose and actor identities only. Controller bindings and
// repeated-press selection belong to the caller, not to this catalog.
namespace dingosdk::skater_actions::grabs {
struct Control {
    unsigned hands{};
    std::int16_t x{}, y{};
    std::uint16_t feet{}; // Original face-button foot input, only after native grab entry.
    bool transition{}; // Original grab-to-flip input owns neutral RS during catch too.
    bool selector() const noexcept {return x!=0 || y!=0;}
};
// Profiles describe native hand/selector semantics in the original stance.
// After a leading-foot change, the game's producer swaps the trigger hands
// and horizontal selector. Vertical selectors and anatomical foot buttons
// retain their existing convention. Authored fingerflip X is already mirrored
// by its own playback and must not be mirrored a second time here.
constexpr Control physical_control(Control control,bool mirror_x) noexcept {
    if (!mirror_x) {
        control.hands=((control.hands&1u)<<1)|((control.hands&2u)>>1);
        if (!control.transition) control.x=static_cast<std::int16_t>(-control.x);
    }
    return control;
}
struct Profile {
    std::string_view name;
    std::int32_t detail;
    float x{}, y{};
    std::int32_t family{2};
    unsigned hands{2};
    std::int16_t selector_x{}, selector_y{};
    std::int32_t one_footer{};
    unsigned foot{}; // Physical left/right/both feet, never an animation identity.
    unsigned actor_index{}; // Original native actor observer slot.
    bool enters_from_nose{}; // Original double-hand entry retains an established Nose family.
    constexpr Control control() const noexcept {return {hands,selector_x,selector_y};}
};

inline constexpr std::array<Profile,57> profiles{{
    {"basic_bs_grab",1,0,0,2,2,0,0,0,0,0,false},
    {"melon",4,0,1,2,2,0,0,0,0,1,false},
    {"method",2,1,0,2,2,0,0,0,0,2,false},
    {"japan",3,0,-1,2,2,0,0,0,0,3,false},
    {"crossbone",5,-1,0,2,2,0,0,0,0,4,false},
    {"indy",6,0,0,1,1,0,0,0,0,5,false},
    {"fs_nosebone",7,0,1,1,1,0,0,0,0,6,false},
    {"fs_tailbone",8,0,-1,1,1,0,0,0,0,7,false},
    {"tuck_knee",9,1,0,1,1,0,0,0,0,8,false},
    {"stiffy",10,-1,0,1,1,0,0,0,0,9,false},
    {"double_grab",33,0,0,9,3,0,0,0,0,10,false},
    {"double_grab_front",36,0,1,9,3,0,0,0,0,11,false},
    {"double_grab_back",37,0,-1,9,3,0,0,0,0,12,false},
    {"double_grab_left",34,-1,0,9,3,0,0,0,0,13,false},
    {"double_grab_right",35,1,0,9,3,0,0,0,0,14,false},
    {"tail_bs_shifty",14,-1,-0.01f,3,1,0,28000,0,0,15,false},
    {"tail_fs_shifty",13,1,0,3,1,0,28000,0,0,16,false},
    {"tailgrab",11,0,0,3,1,0,28000,0,0,17,false},
    {"tail_nosebone",12,0,1,3,1,0,28000,0,0,18,false},
    {"nose_bs_shifty",24,-1,0,6,2,0,-28000,0,0,19,false},
    {"nose_fs_shifty",23,1,0,6,2,0,-28000,0,0,20,false},
    {"nosegrab",21,0,0,6,2,0,-28000,0,0,21,false},
    {"nose_tailbone",22,0,-1,6,2,0,-28000,0,0,22,false},
    {"nosegrab_alternate",21,0,-0.49f,6,2,0,-28000,0,0,23,false},
    {"nose_crail_fs_shifty",19,0.5f,0,6,2,0,-28000,0,0,24,false},
    {"seatbelt_fs_shifty",16,-1,0,4,2,0,28000,0,0,25,false},
    {"seatbelt",15,0,0,4,2,0,28000,0,0,26,false},
    {"crail",18,0,0,5,1,0,-28000,0,0,27,false},
    {"crail_fs_shifty",19,1,0,5,1,0,-28000,0,0,28,false},
    {"crail_bs_shifty",20,-1,0,5,1,0,-28000,0,0,29,false},
    {"crail_bs_shifty_alternate",20,-0.5f,0,5,1,0,-28000,0,0,30,false},
    {"stale_nosebone",27,0.01f,1,7,1,28000,0,0,0,31,false},
    {"stale_tailbone",26,0,-1,7,1,28000,0,0,0,32,false},
    {"stale_tuck_knee_right",28,1,0,7,1,28000,0,0,0,33,false},
    {"stale_tuck_knee",28,-1,0,7,1,28000,0,0,0,34,false},
    {"stale_tuck_knee_middle",28,-0.51f,0,7,1,28000,0,0,0,35,false},
    {"stale",25,0,0,7,1,28000,0,0,0,36,false},
    {"weddle_japan",32,-1,0,8,2,28000,0,0,0,37,false},
    {"weddle",29,0,0,8,2,28000,0,0,0,38,false},
    {"weddle_alternate",29,1,0,8,2,28000,0,0,0,39,false},
    {"weddle_nose",31,0,1,8,2,28000,0,0,0,40,false},
    {"weddle_tail",30,0,-1,8,2,28000,0,0,0,41,false},
    {"rocket_air",38,0,0,10,3,0,-28000,0,0,42,true},
    {"fs_one_foot",0,0,0,1,1,0,0,1,1,43,false},
    {"frigid_air",0,0,0,1,1,0,0,2,2,44,false},
    {"no_foot",0,0,0,1,1,0,0,3,3,45,false},
    {"judo",0,0,0,2,2,0,0,4,1,46,false},
    {"bs_one_foot",0,0,0,2,2,0,0,5,2,47,false},
    {"christ_air",0,0,0,2,2,0,0,6,3,48,false},
    {"benihana",0,0,0,3,1,0,28000,7,1,49,false},
    {"one_foot_tailgrab",0,0,0,3,1,0,28000,8,2,50,false},
    {"tailwalk",0,0,0,3,1,0,28000,9,3,51,false},
    {"dog_piss",0,0,0,6,2,0,-28000,10,1,52,false},
    {"nose_judo",0,0,0,6,2,0,-28000,11,2,53,false},
    {"airwalk",0,0,0,6,2,0,-28000,12,3,54,false},
    {"superdude",0,0,0,9,3,0,0,13,3,55,false},
    {"seatbelt_bs_shifty",24,1,0,4,2,0,28000,0,0,56,false},
}};
constexpr const Profile* find(std::string_view name) noexcept {
    for(const auto& profile:profiles)if(profile.name==name)return &profile;
    return nullptr;
}
struct FingerflipRow { int identity{}, family{}; unsigned gestures{}; int destination{}; unsigned actor_index{}; };
inline constexpr std::array<FingerflipRow,26> fingerflips{{
    {1,6,2,6,0},
    {2,8,2,8,1},
    {3,8,56,2,2},
    {4,4,62,6,3},
    {5,7,56,1,4},
    {6,7,2,7,5},
    {7,3,2,3,6},
    {8,5,62,3,7},
    {9,2,16,8,8},
    {10,2,40,2,9},
    {11,2,2,2,10},
    {12,1,16,7,11},
    {13,1,40,1,12},
    {14,1,2,1,13},
    {19,9,2,9,14},
    {20,9,4,9,15},
    {21,9,16,9,16},
    {22,9,40,9,17},
    {23,2,4,2,18},
    {24,1,4,1,19},
    {25,6,4,6,20},
    {26,3,4,3,21},
    {27,8,4,8,22},
    {28,7,4,7,23},
    {29,3,56,5,24},
    {30,6,56,4,25},
}};
constexpr const FingerflipRow* fingerflip_identity(int identity) noexcept {
    for(const auto& row:fingerflips)if(row.identity==identity)return &row;
    return nullptr;
}
constexpr const Profile* family_profile(int family) noexcept {
    switch(family) {
    case 1:return find("indy");case 2:return find("basic_bs_grab");
    case 3:return find("tailgrab");case 4:return find("seatbelt");
    case 5:return find("crail");case 6:return find("nosegrab");
    case 7:return find("stale");case 8:return find("weddle");
    case 9:return find("double_grab");default:return nullptr;
    }
}
}
