#include "Engine/Game/Input/control_edges.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dingosdk::input;
namespace {
unsigned checks{};
void check(bool value,const char* why){++checks;if(!value){std::cerr<<why<<'\n';std::exit(1);}}
}
int main(){
    constexpr std::array<unsigned,4> controls{14,16,12,17};
    constexpr std::array<std::int16_t,8> directions{8,2,4,6,7,9,1,3};
    constexpr auto configured=ControlEdges::make(controls,directions,31);
    static_assert(configured.has_value());
    auto bad=controls;bad[3]=16;
    check(!ControlEdges::make(bad,directions,31),"duplicate physical controls are refused before publication");
    bad[3]=18;
    check(!ControlEdges::make(bad,directions,31),"unknown physical controls are refused");
    auto bad_directions=directions;bad_directions[7]=8;
    check(!ControlEdges::make(controls,bad_directions,31),"duplicate directions are refused");
    for(const std::int16_t invalid:{std::int16_t{-1},std::int16_t{0},std::int16_t{5},std::int16_t{10}}){
        bad_directions=directions;bad_directions[3]=invalid;
        check(!ControlEdges::make(controls,bad_directions,31),"direction policy requires the eight real directions");
    }
    check(!ControlEdges::make(controls,directions,0) && !ControlEdges::make(controls,directions,256),
        "trigger thresholds must fit a nonzero physical byte");
    check(!ControlEdges::make(controls,std::span(directions).first(7),31),"partial direction orders are refused");
    std::vector<ControlToken> seen;
    auto emit=[&](ControlToken token){seen.push_back(token);};
    configured->buttons({},PhysicalControls{0x5000,0,0,31,31},emit);
    check(seen==std::vector<ControlToken>{{ControlSource::buttons,14,ControlEdge::press},
        {ControlSource::triggers,0,ControlEdge::press},{ControlSource::buttons,12,ControlEdge::press},
        {ControlSource::triggers,1,ControlEdge::press}},"physical changes retain caller ordering across button and trigger channels");
    seen.clear();configured->buttons(PhysicalControls{0x5000,0,0,31,31},{},emit);
    check(seen.size()==4 && seen[0].edge==ControlEdge::release && seen[3].edge==ControlEdge::release,
        "release edges use the same declared ordering");
    seen.clear();configured->buttons(PhysicalControls{0,0,0,30,30},PhysicalControls{0,0,0,30,30},emit);
    check(seen.empty(),"held values never invent edges");
    for(auto before:std::array<std::int16_t,9>{0,1,2,3,4,6,7,8,9})
    for(auto after:std::array<std::int16_t,9>{0,1,2,3,4,6,7,8,9}){
        seen.clear();check(configured->direction(before,after,emit),"valid direction pair admitted");
        const auto count=before==after?0u:static_cast<unsigned>((before!=0)+(after!=0));
        check(seen.size()==count,"direction reversal has exactly its physical footprint");
        for(const auto& token:seen)check(token.source==ControlSource::direction &&
            (token.edge==ControlEdge::press?token.code==after:token.code==before),"direction identity survives ordering");
    }
    seen.clear();
    check(!configured->direction(5,8,emit) && !configured->direction(8,-1,emit) && seen.empty(),
        "invalid observations cannot partially emit a transition");
    // A different caller's order changes ordering only, without remapping IDs.
    constexpr std::array<unsigned,4> reversed{17,12,16,14};
    const auto alternate=ControlEdges::make(reversed,directions,255);
    alternate->buttons({},PhysicalControls{0x5000,0,0,254,255},emit);
    check(seen.size()==3 && seen[0]==ControlToken{ControlSource::triggers,1,ControlEdge::press} &&
        seen[1].code==12 && seen[2].code==14,"generic layout preserves exact identities and threshold without a gameplay profile");
    std::cout<<checks<<" control edge checks passed\n";
}
