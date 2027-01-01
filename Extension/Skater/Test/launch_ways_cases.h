#pragma once
#include "lost_press_cases.h"
#include "Engine/Game/Skater/launch_ways.h"
#include <cstring>
#include <map>
// The ways out of a jump's launch, tried in the game's order with the conditions read
// from its assets. In the Deck's logs the launch out of a Manual ended about 0.2 s
// after the takeoff, 64 of 64 times, while it was held, and a flip pressed at that
// moment was lost. The assets say why: that jump leaves by an exit of its own.
namespace survey {
namespace ways=dingosdk::skater_control::launch_ways;
namespace way_out=ways::exits;
// Flags of the game's state while the launch runs, as its exits ask for them.
struct LaunchState {
    bool landing{true},from_manual{},other{},held_flip{},underflip{},can_grab{true},danger{},doing_trick{},special{};
    int tick{};
};
struct Way {const char* name;way_out::Guid guid;bool (*open)(const LaunchState&);};
inline constexpr int early_tick=26,late_tick=48; // The high Ollie clip.
inline const std::array<Way,9>& launch_way_table() {
    static const std::array<Way,9> all{{
        {"ground",way_out::ground,[](const LaunchState& s){return s.tick>=early_tick && s.landing && !s.from_manual && !s.held_flip && !s.other && !s.underflip;}},
        {"ground, other state",way_out::ground_other,[](const LaunchState& s){return s.tick>=early_tick && s.landing && s.other && !s.from_manual && !s.held_flip && !s.underflip;}},
        {"held flip",way_out::held_flip,[](const LaunchState& s){return s.tick>=early_tick && s.held_flip;}},
        {"underflip",way_out::underflip,[](const LaunchState& s){return s.tick>=early_tick && s.underflip;}},
        {"out of a Manual",way_out::manual,[](const LaunchState& s){return s.tick>=early_tick && s.landing && s.from_manual;}},
        {"done",way_out::done,[](const LaunchState& s){return s.can_grab && !s.danger && !s.doing_trick;}},
        {"done, late",way_out::done_late,[](const LaunchState& s){return s.tick>=late_tick && !s.danger && !s.doing_trick;}},
        {"trick",way_out::trick,[](const LaunchState& s){return s.tick>=early_tick && s.special && !s.landing;}},
        {"trick, other",way_out::trick_other,[](const LaunchState& s){return s.tick>=early_tick && !s.special && !s.landing;}}}};
    return all;
}
// The node as it lies in the game's memory: made up addresses, the real layout.
struct LaunchNode {
    std::map<std::uintptr_t,std::vector<unsigned char>> cells;
    static constexpr std::uintptr_t context=0x20000,node=0x30000,entries=0x40000,assets=0x50000;
    template<class T> void put(std::uintptr_t at,const T& value) {
        auto& bytes=cells[at];bytes.resize(sizeof(T));std::memcpy(bytes.data(),&value,sizeof(T));
    }
    LaunchNode() {
        namespace layout=ways::layout;
        put(context+layout::context_node,node);put(node+layout::node_entries,entries);
        put(entries-layout::entries_count_before,static_cast<std::uint32_t>(launch_way_table().size())|0x80000000u);
        for(std::uintptr_t i=0;i<launch_way_table().size();++i) {
            const auto asset=assets+0x100*i;
            put(entries+layout::entry_stride*i+layout::entry_transition,asset|layout::transition_tag);
            put(asset-layout::asset_guid_before,launch_way_table()[i].guid);
        }
    }
    auto reader() const {
        return [this](std::uintptr_t at,auto& value) noexcept {
            const auto found=cells.find(at);
            if(found==cells.end() || found->second.size()!=sizeof(value))return false;
            std::memcpy(&value,found->second.data(),sizeof(value));return true;
        };
    }
};
// What was held before: one exit of the jump from the ground, and the end of the trick.
inline bool held_before(const way_out::Guid& way,ways::Wait) {return way==way_out::ground || way==way_out::done;}
// The tick at which the launch ends, with a flip asked for at `pressed`. 60 ticks a
// second. The flip starts two ticks after it was asked for, which keeps the launch.
// Nothing is held any more from `top` on, where the rider falls too fast for a flip.
template<class Held> int launch_ends(const LaunchNode& memory,LaunchState s,int pressed,int top,Held&& held,bool& flipped) {
    flipped=false;
    for(s.tick=14;s.tick<90;++s.tick) {
        const bool asked=s.tick>=pressed && pressed<top;
        if(asked && s.tick>=pressed+2){flipped=true;return s.tick;}
        for(std::uint32_t i=0;i<launch_way_table().size();++i) {
            if(!launch_way_table()[i].open(s))continue;
            const auto way=ways::way_at(memory.reader(),LaunchNode::context,i);
            if(!way || s.tick>=top || !held(*way,asked?ways::Wait::asked:ways::Wait::may_come))return s.tick;
        }
    }
    return s.tick;
}
struct JumpKind {const char* name;LaunchState state;bool was_held;};
inline void launch_ways_read_cases() {
    const LaunchNode memory;
    for(std::uint32_t i=0;i<launch_way_table().size();++i) {
        const auto way=ways::way_at(memory.reader(),LaunchNode::context,i);
        check(way && *way==launch_way_table()[i].guid,"each way out is read from its place in the node");
    }
    check(!ways::way_at(memory.reader(),LaunchNode::context,9) && !ways::way_at(memory.reader(),LaunchNode::context,255),
        "a place past the end names no way out");
    for(const auto& cell:memory.cells) {
        auto broken=memory;broken.cells.erase(cell.first);
        unsigned named=0;
        for(std::uint32_t i=0;i<9;++i)if(ways::way_at(broken.reader(),LaunchNode::context,i))++named;
        check(named==0 || named==8,"what can't be read is never taken for an exit");
    }
    check(way_out::ground==ways::layout::exit_early && way_out::done==ways::layout::exit_done,
        "the two exits held since the first build are still the same ones");
    for(const auto wait:{ways::Wait::may_come,ways::Wait::asked})
        check(!ways::held(way_out::held_flip,wait) && !ways::held(way_out::underflip,wait) && !ways::held({},wait),
            "held flips, underflips and unknown ways are never shut");
}
inline void launch_ways_cases() {
    launch_ways_read_cases();
    const LaunchNode memory;
    LaunchState ground,manual,other,doing;
    manual.from_manual=true;other.other=true;doing.doing_trick=true;
    auto manual_doing=manual;manual_doing.doing_trick=true;
    const std::array<JumpKind,5> kinds{{{"from the ground",ground,true},{"from the ground, trick not over",doing,true},
        {"out of a Manual",manual,false},{"out of a Manual, trick not over",manual_doing,false},{"in the other ground state",other,false}}};
    constexpr int top=44; // A full Ollie falls faster than 1.5 m/s about half a second after the takeoff.
    unsigned lost_before=0;
    for(const auto& kind:kinds)for(int pressed=14;pressed<60;++pressed) {
        bool flipped{},flipped_before{};
        const auto why=std::string(kind.name)+", pressed at tick "+std::to_string(pressed);
        const int ends=launch_ends(memory,kind.state,pressed,top,ways::held,flipped);
        (void)launch_ends(memory,kind.state,pressed,top,held_before,flipped_before);
        // The flip two ticks later has to fit in before the top as well.
        check(flipped==(pressed+2<=top),("a flip comes while the jump still has the air for it: "+why).c_str());
        check(flipped || ends==top || ends==early_tick || ends>=late_tick,("a launch without a flip ends at the top: "+why).c_str());
        if(kind.was_held)check(flipped_before==flipped,("nothing changes for a jump that was held already: "+why).c_str());
        else if(flipped && !flipped_before)++lost_before;
    }
    check(lost_before>=3*15,"held the old way, late flips out of a Manual are lost as on the Deck");
    // No landing expected, as in every jump from a short crouch. That launch ended early
    // whatever was pressed after it, 8 of 8 in AC409. Now it stays open like the others.
    for(const bool special:{false,true}) {
        LaunchState drop;drop.landing=false;drop.special=special;drop.doing_trick=true;
        unsigned lost=0;
        for(int pressed=14;pressed+2<=top;++pressed) {
            bool flipped{};
            (void)launch_ends(memory,drop,pressed,top,held_before,flipped);
            lost+=flipped?0u:1u;
            (void)launch_ends(memory,drop,pressed,top,ways::held,flipped);
            check(flipped,"a flip comes as late in a low jump as in a full one");
        }
        check(lost>=15,"held the old way, late flips of a short crouch are lost as on the Deck");
        bool flipped{};
        check(launch_ends(memory,drop,99,top,ways::held,flipped)==top && !flipped,"without a flip that launch ends at the top, like any other");
    }
    // Held flips and underflips leave as they always did.
    for(const bool under:{false,true}) {
        LaunchState own;own.doing_trick=true;(under?own.underflip:own.held_flip)=true;
        bool flipped{};
        check(launch_ends(memory,own,99,top,ways::held,flipped)==early_tick,"a held flip or underflip leaves by its own exit");
    }
}
}
