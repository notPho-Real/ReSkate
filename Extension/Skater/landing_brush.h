#pragma once
#include "Engine/Game/Skater/skater_body.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
// A rider who let a grab go late comes down folded over the board. Where the ramp's curve ends in
// the flat he is pressed lower still, and an arm or the head can touch the ground with the wheels
// down. AC437 (roof drops, 26 landings): in all three falls the body touched the ground first, the
// head once and the right arm twice, and in the next step the game's animation stepped him off the
// board. The game keeps each bone's hardest contact of the step, one for each of eight groups of
// bones, and hands all of it to the animation. Cancelling the fall afterwards comes too late: he has
// already left the board. So a clean guided landing takes these touches out before they are told.
// The landing shield decides what is clean: a held grab, an unfinished flip and a crooked board
// have none, and their falls stay.
namespace dingosdk::landing_brush {
inline constexpr std::size_t group_count=8;
// What the guide whose landing this is asked for (landing_pitch::Guide::brushes). A ride along a
// wall raises the same shield and never has this.
inline std::atomic<bool>& wanted() noexcept {static std::atomic<bool> value;return value;}
struct Touch {
    float impact{},tracked{};      // the record's two peaks
    bool world{},board{},vehicle{};
};
using Touches=std::array<Touch,skater_body::count>;
// What one record holds, before any of it is believed: the hit kinds are flags, and no peak is below
// zero, endless or faster than anything falls. One value that is none of this means that the place
// is not the one that was read in the code, and then nothing is changed.
inline bool plausible(const std::array<float,2>& peaks,const std::array<std::uint8_t,5>& kinds) noexcept {
    for(const auto peak:peaks)if(!(peak>=0 && peak<1000))return false;
    for(const auto kind:kinds)if(kind>1)return false;
    return true;
}
inline bool plausible(const std::array<std::int32_t,group_count>& bone) noexcept {
    for(const auto i:bone)if(i<-1 || i>=static_cast<std::int32_t>(skater_body::count))return false;
    return true;
}
// The bones whose touch is left out, one bit for each. Bone 0 is the board's root. The feet stand on
// the board, and the game asks them whether he is on it. A car is no ground.
inline std::uint32_t brushed(const Touches& bones) noexcept {
    std::uint32_t out{};
    for(std::size_t i=1;i<bones.size();++i) {
        const auto& b=bones[i];
        const bool hit=b.impact>0 || b.tracked>0;
        if(skater_body::foot(static_cast<skater_body::Bone>(i)) || !hit || !b.world || b.board || b.vehicle)continue;
        out|=1u<<i;
    }
    return out;
}
// The groups whose hardest touch was one of those bones.
inline std::uint32_t groups(const std::array<std::int32_t,group_count>& bone,std::uint32_t bones) noexcept {
    std::uint32_t out{};
    for(std::size_t i=0;i<bone.size();++i)
        if(bone[i]>0 && static_cast<std::size_t>(bone[i])<skater_body::count && (bones>>bone[i]&1))out|=1u<<i;
    return out;
}
// On the board: the ground and the air just before it. Not on foot, in a fall or on a rail.
inline constexpr bool riding(std::uint32_t state) noexcept {return state==100 || state==101 || state==200 || state==201;}
inline std::string tell(std::uint64_t sequence,std::uint32_t state,const Touches& touches,std::uint32_t bones) {
    std::string parts;
    for(std::size_t i=1;i<touches.size();++i)if(bones>>i&1)
        parts+=std::format("{}{}:{:.2f}",parts.empty()?"":", ",skater_body::names[i],std::max(touches[i].impact,touches[i].tracked));
    return std::format("sequence={} state={} left out={}",sequence,state,parts);
}
}
