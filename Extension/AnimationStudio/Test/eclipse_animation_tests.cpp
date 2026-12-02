#include "Extension/AnimationStudio/eclipse_animation.h"
#include <cstdio>
#include <cstdlib>

namespace {
using namespace dingosdk::anim_studio::game_clips::detail;
unsigned checks{};
void check(bool value,const char* why) {
    ++checks;
    if(!value){std::fprintf(stderr,"FAIL animation decode: %s\n",why);std::exit(1);}
}
template<class T>
void put(std::vector<std::byte>& bytes,std::size_t at,T value) {
    if(at>bytes.size() || sizeof(T)>bytes.size()-at)std::abort();
    std::memcpy(bytes.data()+at,&value,sizeof(T));
}
void big(std::vector<std::byte>& bytes,std::size_t at,std::uint16_t value) {
    put(bytes,at,static_cast<std::uint8_t>(value>>8));
    put(bytes,at+1,static_cast<std::uint8_t>(value&255));
}
std::vector<std::byte> fixture(bool vector,unsigned format,unsigned time_format,bool inline_keys=false) {
    std::vector<std::byte> bytes(192);
    put(bytes,vector?12:24,std::uint32_t{1});
    put(bytes,vector?16:28,std::uint32_t{80});
    put(bytes,vector?40:44,static_cast<std::uint32_t>(format));
    put(bytes,48,static_cast<std::uint32_t>(time_format));
    put(bytes,56,std::uint32_t{64});put(bytes,60,std::uint32_t{128});
    put(bytes,80,std::uint32_t{inline_keys?2u:3u});
    if(inline_keys) {
        put(bytes,84,std::uint32_t{3});put(bytes,88,std::uint32_t{9});
        for(unsigned d=0;d<(vector?3u:1u);++d) {
            put(bytes,80+(vector?16u:12u)+d*4,-2.f+static_cast<float>(d));
            put(bytes,80+(vector?32u:16u)+d*4,7.f+static_cast<float>(d));
        }
        return bytes;
    }
    put(bytes,84,std::uint32_t{});put(bytes,88,std::uint32_t{8});
    constexpr std::array<float,3> bias{-2.f,3.f,-.25f},range{3.f,2.f,.75f};
    for(unsigned d=0;d<(vector?3u:1u);++d) {
        put(bytes,80+(vector?16u:12u)+d*4,bias[d]);
        put(bytes,80+(vector?32u:16u)+d*4,range[d]);
    }
    const unsigned width=format==0?1u:format==1?2u:4u;
    for(unsigned k=0;k<3;++k) {
        if(time_format)big(bytes,128+k*2,static_cast<std::uint16_t>(k*6));
        else put(bytes,128+k,static_cast<std::uint8_t>(k*6));
        for(unsigned d=0;d<(vector?3u:1u);++d) {
            const auto at=136+(k*(vector?3u:1u)+d)*width;
            if(format==0)put(bytes,at,static_cast<std::uint8_t>(k==0?0:k==1?128:255));
            else if(format==1)big(bytes,at,static_cast<std::uint16_t>(k==0?0:k==1?32768:65535));
            else put(bytes,at,bias[d]+range[d]*static_cast<float>(k)*.5f);
        }
    }
    return bytes;
}
void close(float actual,float expected) {
    check(std::abs(actual-expected)<2e-6f,"decoded value matches the native bias/range contract");
}
}
int main() {
    constexpr std::array<float,3> bias{-2.f,3.f,-.25f},range{3.f,2.f,.75f};
    for(bool vector:{false,true})for(unsigned format=0;format<3;++format)for(unsigned time=0;time<2;++time) {
        const auto decoded=read_eclipse(fixture(vector,format,time));
        const auto& channels=vector?decoded.vectors:decoded.scalars;
        check(channels.size()==1,"one channel is decoded");
        const auto& channel=channels.front();
        check(channel.frames==std::vector<std::uint16_t>{0,6,12},"both native time formats preserve key positions");
        check(channel.values.size()==3,"all key values survive");
        for(unsigned d=0;d<(vector?3u:1u);++d) {
            close(channel.values[0][d],bias[d]);
            const float middle=format==0?128.f/255.f:format==1?32768.f/65535.f:.5f;
            close(channel.values[1][d],bias[d]+range[d]*middle);
            close(channel.values[2][d],bias[d]+range[d]);
        }
        const auto inlined=read_eclipse(fixture(vector,format,time,true));
        const auto& pair=(vector?inlined.vectors:inlined.scalars).front();
        check(pair.frames==std::vector<std::uint16_t>{3,9},"inline key times remain endpoints");
        for(unsigned d=0;d<(vector?3u:1u);++d) {
            close(pair.values[0][d],-2.f+static_cast<float>(d));
            close(pair.values[1][d],7.f+static_cast<float>(d));
        }
    }
    // A compressed nonzero minimum must not shrink a control's upper endpoint.
    auto control=fixture(false,0,0);
    put(control,92,.4f);put(control,96,.6f);
    close(read_eclipse(control).scalars.front().values.back()[0],1.f);
    for(unsigned fault=0;fault<3;++fault) {
        auto broken=fixture(false,0,0);
        if(fault==0)broken.resize(191);
        if(fault==1)put(broken,44,std::uint32_t{3});
        if(fault==2)put(broken,129,std::uint8_t{0});
        bool rejected{};
        try{(void)read_eclipse(broken);}catch(const std::runtime_error&){rejected=true;}
        check(rejected,"truncation, unsupported format and duplicate keys refuse");
    }
    std::printf("animation channel decoding: %u checks passed\n",checks);
}
