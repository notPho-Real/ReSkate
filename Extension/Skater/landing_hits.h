#pragma once
#include "Engine/Game/Skater/skater_body.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
// Late grabs off a roof end in a fall about 0.35 s after the landing. In the logs of AC392 to
// AC431 the board is knocked about 0.1 s after touchdown in every one of those falls (49 of
// 49) and in none of the rides (107). In 31 of them the game first says that a part of the
// body hit something solid, in 18 it doesn't. The logs don't say which part hit what. This
// writes one line for each physics step from just before a guided landing to a quarter of a
// second after it, in rides too, so that the two can be compared. It only reads.
namespace dingosdk::landing_hits {
struct Step {
    float seconds{};                       // What the step simulated, game time.
    std::uint32_t state{};
    bool contacts_known{},board_known{},pelvis_known{};
    skater_body::Contacts body{};
    std::array<float,8> groups{};          // The hardest hit of each of the game's eight body groups.
    bool solid_known{},solid{};            // The game's own "a sensitive part hit something solid".
    game::Vec3 board{},pelvis{};           // Velocities, metres per second.
};
inline constexpr std::uint64_t window_ms=250;   // From touchdown.
inline constexpr unsigned longest_lines=16;     // For one landing.
inline constexpr std::uint32_t fall_request=0x8000,fall_animation=0x08000000,leave_board=0x100;
// 200 and 201 are the air, 100 to 199 the ground.
inline constexpr bool grounded(std::uint32_t state) noexcept {return state>=100 && state<200;}
// What the bone's hits of this step were, by the game's own kinds.
inline std::string hit_kinds(const skater_body::HitKinds& hit) {
    std::string out;
    const auto add=[&](bool is,const char* name){if(is){if(!out.empty())out+='+';out+=name;}};
    add(hit.world,"world");add(hit.board,"board");add(hit.vehicle,"vehicle");add(hit.kind_5,"kind5");add(hit.kind_11,"kind11");
    return out.empty()?"unknown":out;
}
class Watch {
public:
    // Whether this landing still has lines to write, so that nothing is read for no line.
    bool wants(std::uint64_t sequence,std::uint64_t at) const noexcept {
        return sequence!=sequence_ || (lines_<longest_lines && (!touched_ || at-touch_<=window_ms));
    }
    // A reason the game gave for a fall, as it gives it. Kept for the step's line.
    void reason(std::uint64_t sequence,std::int32_t number,float force) {
        begin(sequence);
        if(reasons_.size()<80)reasons_+=std::format("{}{}:{:.2f}",reasons_.empty()?"":"/",number,force);
    }
    // The request words (context +13c4 and +13d4) and recorded causes before our filters clear
    // them. The step's line is written later, when they are gone.
    void asked(std::uint64_t sequence,std::uint32_t request,std::uint32_t animation,std::uint64_t causes) {
        begin(sequence);
        request_|=request&fall_request;
        animation_|=animation&(fall_animation|leave_board);
        causes_|=causes;
    }
    // One physics step, after its contacts. Empty outside the window.
    std::string step(std::uint64_t sequence,const Step& now,std::uint64_t at) {
        begin(sequence);
        if(!touched_ && grounded(now.state)){touched_=true;touch_=at;}
        std::string line;
        if(wants(sequence,at)) {
            ++lines_;
            line=std::format("sequence={} t={} step={:.1f}ms state={} board=",sequence,
                touched_?std::format("{}",at-touch_):"air",now.seconds*1000,now.state);
            line+=(board_known_?velocity(board_):"unknown")+">"+(now.board_known?velocity(now.board):"unknown");
            line+=" pelvis="+(now.pelvis_known?velocity(now.pelvis):"unknown");
            line+=std::format(" solid={} parts=",now.solid_known?(now.solid?"yes":"no"):"unknown");
            line+=now.contacts_known?parts(now.body):"unknown";
            line+=" groups=";
            for(std::size_t i=0;i<now.groups.size();++i)line+=std::format("{}{:.2f}",i?"/":"",now.groups[i]);
            line+=std::format(" asked={:x}/{:x} reasons={} causes={:x}",request_,animation_,reasons_.empty()?"none":reasons_,causes_);
        }
        board_=now.board;board_known_=now.board_known;
        request_=animation_=0;causes_=0;reasons_.clear();
        return line;
    }
private:
    void begin(std::uint64_t sequence) {
        if(sequence==sequence_)return;
        *this=Watch{};sequence_=sequence;
    }
    static std::string velocity(const game::Vec3& v) {return std::format("{:.2f}/{:.2f}/{:.2f}",v[0],v[1],v[2]);}
    // Every body that touched something: how hard, what it hit, which way the surface faces and where.
    static std::string parts(const skater_body::Contacts& body) {
        std::string out;
        for(std::size_t i=1;i<body.bodies.size();++i) { // Bone 0 is the board's root.
            const auto& b=body.bodies[i];
            if(!b.touching && !(b.impact>0))continue;
            out+=std::format("{}{}>{}:{:.2f}",out.empty()?"":", ",skater_body::names[i],hit_kinds(b.hit),b.impact);
            if(b.normal)out+=" n="+velocity(*b.normal);
            if(b.point)out+=" at="+velocity(*b.point);
        }
        return out.empty()?"none":out;
    }
    std::uint64_t sequence_{},touch_{},causes_{};
    bool touched_{},board_known_{};
    unsigned lines_{};
    std::uint32_t request_{},animation_{};
    game::Vec3 board_{};
    std::string reasons_;
};
}
