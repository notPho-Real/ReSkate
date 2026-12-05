#pragma once
#include "arcade_stance_transaction.h"
#include "Engine/Game/Skater/native_resident_bool.h"
#include "Engine/Game/Skater/native_pose_root_rotation.h"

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
    std::optional<NativeAnimationRootFrame> root_frame{};
    std::optional<NativePoseRotationPair> animation_root{};
    static std::optional<StancePoseProfile> capture(const StanceProperties& properties,
            std::uintptr_t local_view,RidingFoot physical_lead,
            std::optional<NativeAnimationRootFrame> root_frame=std::nullopt,
            std::optional<NativePoseRotationPair> animation_root=std::nullopt) noexcept {
        if(!local_view || physical_lead==RidingFoot::unknown)return std::nullopt;
        for(const auto& property:properties)
            if(!property || property->view!=local_view)return std::nullopt;
        if(properties[3]->value)return std::nullopt;
        const RidingStance source{
            properties[0]->value?PreferredRidingStance::goofy:PreferredRidingStance::regular,
            properties[4]->value?RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
        if(source.leading()!=physical_lead)return std::nullopt;
        return StancePoseProfile{source,source.opposite(),local_view,properties[1]->value,properties[2]->value,root_frame,animation_root};
    }
    bool valid() const noexcept {return view && source.known() && target==source.opposite();}
    bool target_mirrored() const noexcept {return !source_mirrored;}
    bool target_board_backwards() const noexcept {return !board_backwards;}
    // The selected authored interval ends right-foot-leading. Its mirrored
    // counterpart is the candidate left-foot-leading return trajectory; native
    // acceptance remains required for each direction and preferred stance.
    bool clip_mirrored() const noexcept {return target.leading()==RidingFoot::left;}
    // Clip mapping uses the current model definition's default. The physical
    // input's local matrix is a different coordinate frame: it cannot choose
    // this conversion. Read both native animation rotations in the owned job.
    std::optional<bool> clip_parent_conversion() const noexcept {
        if(!root_frame || root_frame->root<0 || root_frame->root>=1024 || !animation_root)return std::nullopt;
        const auto& pair=*animation_root;
        namespace r=game::build::v20260929::pose_root_frame;
        const auto channel=static_cast<std::uint32_t>(root_frame->root)*r::joint_channels+r::rotation_channel;
        if(!pair.definition || !pair.layout || !pair.current.pose || !pair.defaults.pose ||
           pair.current.pose==pair.defaults.pose || pair.current.channel!=channel || pair.defaults.channel!=channel ||
           pair.current.offset!=pair.defaults.offset || pair.current.activity!=0xff || pair.defaults.activity!=0)
            return std::nullopt;
        const auto quarter=[](const std::array<float,4>& q)->std::optional<bool> {
            float norm{};for(float v:q){if(!std::isfinite(v))return std::nullopt;norm+=v*v;}
            if(std::abs(norm-1.f)>.002f || std::abs(q[0])>.0025f || std::abs(q[2])>.0025f ||
               std::abs(std::abs(q[1])-.70710678f)>.0025f || std::abs(std::abs(q[3])-.70710678f)>.0025f)
                return std::nullopt;
            return q[1]*q[3]>0;
        };
        const auto current=quarter(pair.current.value),defaults=quarter(pair.defaults.value);
        if(!current || !defaults)return std::nullopt;
        return *current!=(clip_mirrored()?!*defaults:*defaults);
    }
#if defined(DINGOSDK_DEV_TOOLS)
    // Diagnostic ownership excludes the derived physics flag, but still
    // requires its occupied local observation. Production matches stays strict.
    bool diagnostic_owned(const StanceProperties& properties,bool destination,bool require_relative=true) const noexcept {
        if(!valid())return false;
        const auto stance=destination?target:source;
        const std::array<bool,5> expected{stance.preferred==PreferredRidingStance::goofy,
            destination?target_mirrored():source_mirrored,
            destination?target_board_backwards():board_backwards,false,
            stance.relative==RelativeRidingStance::switch_stance};
        for(std::size_t i=0;i<(require_relative?5u:4u);++i)
            if(!properties[i] || properties[i]->view!=view ||
               (i!=3 && properties[i]->value!=expected[i]))return false;
        return true;
    }
#endif
    bool matches(const StanceProperties& properties,bool destination,bool require_relative=true) const noexcept {
        if(!valid())return false;
        const auto stance=destination?target:source;
        const std::array<bool,5> expected{stance.preferred==PreferredRidingStance::goofy,
            destination?target_mirrored():source_mirrored,
            destination?target_board_backwards():board_backwards,false,
            stance.relative==RelativeRidingStance::switch_stance};
        const auto count=require_relative?expected.size():expected.size()-1;
        for(std::size_t i=0;i<count;++i)
            if(!properties[i] || properties[i]->view!=view || properties[i]->value!=expected[i])return false;
        return true;
    }

};
#if defined(DINGOSDK_DEV_TOOLS)
// A measured source for one diagnostic inverse, not a production profile or
// permission to reinterpret a property. Its destination is the immutable
// profile from before this diagnostic's own first paired commitment.
struct StanceObservedInverseSource {
    StancePoseProfile profile{},original{};
    bool riding_fakie{};
    static std::optional<StanceObservedInverseSource> capture(const StancePoseProfile& original,
            const StanceProperties& properties,RidingFoot lead,
            const std::optional<NativeAnimationRootFrame>& root,
            const std::optional<NativePoseRotationPair>& animation) noexcept {
        if(!original.diagnostic_owned(properties,true) || lead!=original.target.leading() ||
           !root || !animation)return std::nullopt;
        StancePoseProfile inverse{original.target,original.source,original.view,
            original.target_mirrored(),original.target_board_backwards(),root,animation};
        if(!inverse.clip_parent_conversion())return std::nullopt;
        return StanceObservedInverseSource{inverse,original,properties[3]->value};
    }
    bool valid() const noexcept {
        return original.valid() && profile.valid() && profile.view==original.view &&
            profile.source==original.target && profile.target==original.source &&
            profile.source_mirrored==original.target_mirrored() &&
            profile.board_backwards==original.target_board_backwards();
    }
};
#endif
}
