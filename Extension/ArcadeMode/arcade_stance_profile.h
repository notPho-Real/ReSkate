#pragma once
#include "arcade_stance_transaction.h"
#include "Engine/Game/Skater/native_resident_bool.h"

namespace dingosdk::arcade_mode {
struct StanceBooleanProperty {const char* name;NativePropertyGuid guid;};
inline constexpr std::array<StanceBooleanProperty,5> stance_properties{{
    {"Animation/Dingo/Bool.Style.SkaterGoofy",{0xab489c1e,0x3df20423,0x1e9c48ab,0xf23d2304}},
    {"Animation/Dingo/Bool.Anim.Mirrored",{0x7b522e46,0x62e736fa,0x462e527b,0xe762fa36}},
    {"Animation/Dingo/Bool.Anim.BoardBackwards",{0x4b27d366,0x7bd69a2a,0x66d3274b,0xd67b2a9a}},
    {"Animation/Dingo/Bool.Physics.RidingFakie",{0xf9a95db4,0xf765e022,0xb45da9f9,0x65f722e0}},
    {"Animation/Dingo/Bool.Intent.IsRidingSwitch",{0x712f0f68,0x4f037bce,0x680f2f71,0x034fce7b}}
}};
using StanceProperties=std::array<std::optional<NativeBoolObservation>,stance_properties.size()>;
// These values name different coordinate conventions. In particular, mirroring
// is observed independently of preferred stance and physical leading foot.
// This profile never grants native consumer authority or writes IsRidingSwitch.
struct StancePoseProfile {
    RidingStance source{},target{};
    std::uintptr_t view{};
    bool source_mirrored{},board_backwards{};
    static std::optional<StancePoseProfile> capture(const StanceProperties& properties,
            std::uintptr_t local_view,RidingFoot physical_lead) noexcept {
        if(!local_view || physical_lead==RidingFoot::unknown)return std::nullopt;
        for(const auto& property:properties)
            if(!property || property->view!=local_view)return std::nullopt;
        if(properties[3]->value)return std::nullopt;
        const RidingStance source{
            properties[0]->value?PreferredRidingStance::goofy:PreferredRidingStance::regular,
            properties[4]->value?RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
        if(source.leading()!=physical_lead)return std::nullopt;
        return StancePoseProfile{source,source.opposite(),local_view,properties[1]->value,properties[2]->value};
    }
    bool valid() const noexcept {return view && source.known() && target==source.opposite();}
    bool target_mirrored() const noexcept {return !source_mirrored;}
    // The selected authored interval ends right-foot-leading. Its mirrored
    // counterpart is the candidate left-foot-leading return trajectory; native
    // acceptance remains required for each direction and preferred stance.
    bool clip_mirrored() const noexcept {return target.leading()==RidingFoot::left;}
    bool matches(const StanceProperties& properties,bool destination,bool require_relative=true) const noexcept {
        if(!valid())return false;
        const auto stance=destination?target:source;
        const std::array<bool,5> expected{stance.preferred==PreferredRidingStance::goofy,
            destination?target_mirrored():source_mirrored,board_backwards,false,
            stance.relative==RelativeRidingStance::switch_stance};
        const auto count=require_relative?expected.size():expected.size()-1;
        for(std::size_t i=0;i<count;++i)
            if(!properties[i] || properties[i]->view!=view || properties[i]->value!=expected[i])return false;
        return true;
    }
};
}
