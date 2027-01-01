#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
// After some guided landings the game's animation asks for a fall with no cause on
// record (AC365, AC366: 67 to 75 ms after a roof drop, only in tries with a grab and a
// Revert). The guard's own line shows the request, not what came before it. This keeps
// what the game's request words, the animation's inputs and the recorded causes were at
// the last look, and names what changed and where in the step. It only reads.
namespace dingosdk::landing_watch {
struct Look {
    std::array<std::uint32_t,6> requests{};  // context +13c4 to +13d8
    std::uint32_t flags{};                   // what the animation gave back, context +9c0
    std::array<std::uint8_t,0x21> told{};    // what it was told, its block's +80 to +a0
    std::uint64_t causes{};                  // one bit for each recorded cause
    std::uint32_t state{};
    bool operator==(const Look&) const=default;
};
inline constexpr unsigned longest_lines=60;  // For one landing.
// Our own wall touches use the shield too, with the top bit set. They are no landings.
inline constexpr bool landing(std::uint64_t sequence) noexcept {return sequence && !(sequence>>63);}
class Watch {
public:
    // The line to log, or nothing when nothing changed since the last look.
    std::string look(std::uint64_t sequence,const char* point,const Look& now,std::uint64_t at) {
        if(!landing(sequence))return {};
        const bool first=sequence!=sequence_;
        if(first){sequence_=sequence;from_=at;lines_=0;last_={};}
        if((!first && now==last_) || lines_>=longest_lines)return {};
        ++lines_;
        auto line=std::format("sequence={} t={} at={} state={} requests=",sequence,at-from_,point,now.state);
        for(std::size_t i=0;i<now.requests.size();++i)line+=std::format("{}{:08x}",i?",":"",now.requests[i]);
        line+=" changed=";
        for(std::size_t i=0;i<now.requests.size();++i)line+=std::format("{}{:x}",i?",":"",now.requests[i]^last_.requests[i]);
        line+=std::format(" flags={:08x}/{:x} causes={:x} told=",now.flags,now.flags^last_.flags,now.causes);
        bool any=false;
        for(std::size_t i=0;i<now.told.size();++i)if(now.told[i]!=last_.told[i]) {
            line+=std::format("{}{:x}:{}>{}",any?"/":"",0x80+i,last_.told[i],now.told[i]);any=true;
        }
        if(!any)line+="same";
        last_=now;
        return line;
    }
private:
    Look last_{};
    std::uint64_t sequence_{},from_{};
    unsigned lines_{};
};
}
