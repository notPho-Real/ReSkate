#pragma once
#include "Engine/Game/Skater/native_riding_targets.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <vector>

namespace dingosdk::arcade_mode::native_riding_target_test {
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool value,const char* message) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL riding targets: %s\n",message);std::exit(1);}
    };
    namespace a=game::build::v20260929::riding_targets;
    namespace v=game::build::v20260929::animation_values;
    namespace r=game::build::v20260929::rigid_bodies;
    constexpr std::uintptr_t base=0x140000000,core=0x100000,context=0x200000,packet=0x300000;
    using Positions=std::array<NativeRidingTargets::Position,2>;
    const Positions positions{{{2,1,4,0},{2,1,3,0}}};
    const std::array<std::int32_t,2> indices{21,37};
    std::map<std::uintptr_t,std::vector<unsigned char>> memory;
    const auto put=[&](std::uintptr_t at,const auto& value) {
        std::vector<unsigned char> bytes(sizeof(value));std::memcpy(bytes.data(),&value,sizeof(value));memory[at]=bytes;
    };
    for(const auto& pin:a::contracts)put(base+pin.rva,pin.bytes);
    put(core+r::core_context,context);put(core+v::frame_source,packet);
    put(core+a::effector_indices,indices);put(packet+a::packet_positions,positions);
    put(context+a::context_positions,positions);
    const auto original=memory;
    std::uintptr_t unavailable{},changed{};std::map<std::uintptr_t,unsigned> reads;
    unsigned owner_calls{},lose_owner{};
    const auto current=[&]{++owner_calls;return !lose_owner || owner_calls<lose_owner;};
    const auto read=[&](std::uintptr_t at,auto& value) {
        ++reads[at];const auto it=memory.find(at);
        if(at==unavailable || it==memory.end() || it->second.size()!=sizeof(value))return false;
        std::memcpy(&value,it->second.data(),sizeof(value));
        if(at==changed && reads[at]>1)reinterpret_cast<unsigned char*>(&value)[0]^=1;
        return true;
    };
    const auto observe=[&]{reads.clear();owner_calls=0;return read_native_riding_targets(read,current,base,core,context);};
    auto observed=observe();
    check(observed && observed->packet==packet && observed->indices==indices && observed->positions==positions,
          "native target provenance and accumulated translations are retained");
    const auto stable_reads=reads;const auto stable_owner_calls=owner_calls;
    for(const auto& [at,bytes]:original) {
        (void)bytes;unavailable=at;
        check(!observe(),"missing owner, byte contract, index or target stays unavailable");
    }
    unavailable=0;
    for(const auto& [at,count]:stable_reads)if(count>1) {
        changed=at;check(!observe(),"changed packet, context, indices or target cannot be combined");
    }
    changed=0;
    for(unsigned i=1;i<=stable_owner_calls;++i) {
        lose_owner=i;check(!observe(),"owner loss at each callback boundary refuses the observation");
    }
    lose_owner=0;
    for(const auto& pin:a::contracts) {
        memory=original;auto bytes=pin.bytes;bytes[0]^=1;put(base+pin.rva,bytes);
        check(!observe(),"wrong native producer or importer fingerprint refuses targets");
    }
    for(unsigned fault=0;fault<11;++fault) {
        memory=original;auto changed_indices=indices;auto changed_positions=positions;
        if(fault==0)put(core+r::core_context,context+8);
        if(fault==1)put(core+v::frame_source,std::uintptr_t{0});
        if(fault==2)changed_indices[0]=-1;
        if(fault==3)changed_indices[1]=4096;
        if(fault==4)changed_indices[1]=changed_indices[0];
        if(fault>=2 && fault<=4)put(core+a::effector_indices,changed_indices);
        if(fault==5)changed_positions[0][0]=std::numeric_limits<float>::quiet_NaN();
        if(fault==6)changed_positions[1][2]=std::numeric_limits<float>::infinity();
        if(fault==7)changed_positions[1][3]=std::numeric_limits<float>::infinity();
        if(fault==8)changed_positions[0][0]=100000;
        if(fault>=5 && fault<=8) {
            put(packet+a::packet_positions,changed_positions);put(context+a::context_positions,changed_positions);
        }
        if(fault==9){changed_positions[0][2]+=.1f;put(context+a::context_positions,changed_positions);}
        if(fault==10){changed_positions[1][2]-=.1f;put(packet+a::packet_positions,changed_positions);}
        check(!observe(),"malformed or partially imported native target is refused");
    }
    memory=original;
    // Targets can legitimately disagree with rigid ankles during a transition.
    // Preserve the disagreement rather than classifying it as physical success.
    auto opposite=positions;std::swap(opposite[0],opposite[1]);
    put(packet+a::packet_positions,opposite);put(context+a::context_positions,opposite);
    observed=observe();check(observed && observed->positions==opposite && observed->indices==indices,
        "target movement does not relabel its effectors or synthesize a physical stance");
    check(!read_native_riding_targets(read,current,0,core,context),"missing image cannot authenticate targets");
    check(!read_native_riding_targets(read,current,base,core+1,context),"misaligned owner is refused");
    check(!read_native_riding_targets(read,current,base,core,context+1),"misaligned context is refused");
    std::printf("riding targets: %u checks passed\n",checks);
    return checks;
}
}
