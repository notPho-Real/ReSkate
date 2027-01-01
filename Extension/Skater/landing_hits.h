#pragma once
#include "Engine/Game/Skater/skater_body.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <utility>
#include <vector>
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
inline std::string velocity(const game::Vec3& v) {return std::format("{:.2f}/{:.2f}/{:.2f}",v[0],v[1],v[2]);}
// Every body that touched something: how hard, what it hit, which way the surface faces and where.
inline std::string parts(const skater_body::Contacts& body) {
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
// What the game asked for and why, kept until the step it belongs to is told.
struct Asked {
    std::uint32_t request{},animation{};
    std::uint64_t causes{};
    std::string reasons;
    // A reason the game gave for a fall, as it gives it.
    void reason(std::int32_t number,float force) {
        if(reasons.size()<80)reasons+=std::format("{}{}:{:.2f}",reasons.empty()?"":"/",number,force);
    }
    void add(std::uint32_t words,std::uint32_t words_animation,std::uint64_t set) {
        request|=words&fall_request;
        animation|=words_animation&(fall_animation|leave_board);
        causes|=set;
    }
};
inline std::string tell(std::uint64_t sequence,const std::string& time,const std::string& before,const Step& now,const Asked& asked) {
    auto line=std::format("sequence={} t={} step={:.1f}ms state={} board=",sequence,time,now.seconds*1000,now.state);
    line+=before+">"+(now.board_known?velocity(now.board):"unknown");
    line+=" pelvis="+(now.pelvis_known?velocity(now.pelvis):"unknown");
    line+=std::format(" solid={} parts=",now.solid_known?(now.solid?"yes":"no"):"unknown");
    line+=now.contacts_known?parts(now.body):"unknown";
    line+=" groups=";
    for(std::size_t i=0;i<now.groups.size();++i)line+=std::format("{}{:.2f}",i?"/":"",now.groups[i]);
    line+=std::format(" asked={:x}/{:x} reasons={} causes={:x}",asked.request,asked.animation,asked.reasons.empty()?"none":asked.reasons,asked.causes);
    return line;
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
        asked_.reason(number,force);
    }
    // The request words (context +13c4 and +13d4) and recorded causes before our filters clear
    // them. The step's line is written later, when they are gone.
    void asked(std::uint64_t sequence,std::uint32_t request,std::uint32_t animation,std::uint64_t causes) {
        begin(sequence);
        asked_.add(request,animation,causes);
    }
    // One physics step, after its contacts. Empty outside the window.
    std::string step(std::uint64_t sequence,const Step& now,std::uint64_t at) {
        begin(sequence);
        if(!touched_ && grounded(now.state)){touched_=true;touch_=at;}
        std::string line;
        if(wants(sequence,at)) {
            ++lines_;
            line=tell(sequence,touched_?std::format("{}",at-touch_):"air",board_known_?velocity(board_):"unknown",now,asked_);
        }
        board_=now.board;board_known_=now.board_known;
        asked_={};
        return line;
    }
private:
    void begin(std::uint64_t sequence) {
        if(sequence==sequence_)return;
        *this=Watch{};sequence_=sequence;
    }
    std::uint64_t sequence_{},touch_{};
    bool touched_{},board_known_{};
    unsigned lines_{};
    game::Vec3 board_{};
    Asked asked_;
};
// Twice in about 200 logged roof drops the game wiped him out high in the air, just as a grab
// began: AC433 at 11:15:41, 16 m above the ramp, and AC431 at 10:55:24. The map has nothing
// near him there, and the logs don't say what the game saw. An air flight writes nothing until
// the game asks for a fall, then the steps before it and after it. It only reads.
class Flight {
public:
    // One of our flights steered this skater in this step: a drop, a transfer or a ride round a wall.
    void steered(std::uintptr_t core,std::uint64_t sequence,std::uint64_t now) noexcept {
        if(!core || !sequence)return;
        core_.store(0,std::memory_order_release);
        sequence_.store(sequence,std::memory_order_relaxed);
        until_.store(now+gap_ms,std::memory_order_relaxed);
        core_.store(core,std::memory_order_release);
    }
    bool open(std::uint64_t now) const noexcept {return core_.load(std::memory_order_acquire) && now<until_.load(std::memory_order_relaxed);}
    // The flight's sequence, or zero when none of ours steers this skater. A wipeout ends the
    // steering, so the flight counts a little longer.
    std::uint64_t covers(std::uintptr_t core,std::uint64_t now) const noexcept {
        return core && core_.load(std::memory_order_acquire)==core && now<until_.load(std::memory_order_relaxed)?
            sequence_.load(std::memory_order_relaxed):0;
    }
    static constexpr std::uint64_t gap_ms=250;
private:
    std::atomic<std::uintptr_t> core_{};
    std::atomic<std::uint64_t> sequence_{},until_{};
};
inline Flight& flight() noexcept {static Flight value;return value;}
inline constexpr std::uint32_t wiped_out=300,off_board=504;
class AirFall {
public:
    static constexpr std::size_t steps_before=3;
    static constexpr unsigned steps_after=3;
    void reason(std::uint64_t sequence,std::int32_t number,float force) {begin(sequence);asked_.reason(number,force);}
    void asked(std::uint64_t sequence,std::uint32_t request,std::uint32_t animation,std::uint64_t causes) {
        begin(sequence);
        asked_.add(request,animation,causes);
    }
    // One physics step, after its contacts. The lines to write now, oldest first: none until the fall.
    std::vector<std::string> step(std::uint64_t sequence,const Step& now,std::uint64_t at) {
        begin(sequence);
        std::vector<std::string> out;
        // A landing has its own log, so the flight is over once he touches down.
        landed_=landed_ || (!fall_ && grounded(now.state));
        if(landed_)return out;
        const bool fell=asked_.request || asked_.animation || now.state==wiped_out || now.state==off_board;
        if(!fall_ && fell) {
            fall_=at?at:1;left_=steps_after+1;
            for(std::size_t i=0;i<kept_;++i)out.push_back(line(sequence,before_[i]));
            kept_=0;
        }
        const Kept current{now,std::move(asked_),board_known_?velocity(board_):"unknown",at};
        asked_={};
        board_=now.board;board_known_=now.board_known;
        if(fall_) {
            if(left_){--left_;out.push_back(line(sequence,current));}
            return out;
        }
        if(kept_==before_.size()){std::move(before_.begin()+1,before_.end(),before_.begin());--kept_;}
        before_[kept_++]=current;
        return out;
    }
private:
    struct Kept {Step step;Asked asked;std::string before;std::uint64_t at{};};
    // Milliseconds from the step in which the fall was asked for.
    std::string line(std::uint64_t sequence,const Kept& kept) const {
        return tell(sequence,std::format("{:+}",static_cast<std::int64_t>(kept.at)-static_cast<std::int64_t>(fall_)),kept.before,kept.step,kept.asked);
    }
    void begin(std::uint64_t sequence) {
        if(sequence==sequence_)return;
        *this=AirFall{};sequence_=sequence;
    }
    std::uint64_t sequence_{},fall_{};
    std::array<Kept,steps_before> before_{};
    std::size_t kept_{};
    unsigned left_{};
    bool landed_{},board_known_{};
    game::Vec3 board_{};
    Asked asked_;
};
}
