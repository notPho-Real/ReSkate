#pragma once
#include "native_actor_execution_tests.h"

namespace dingosdk::arcade_mode::native_pose_channel_exclusion_test {
using namespace native_actor_execution_test;
inline void seed(Memory& memory) {
    namespace p=game::build::v20260929::native_pose;
    trajectory_sets(memory);
    memory.put(provider,base+p::provider_type);
    memory.put(provider+p::provider_definition,definition);
    memory.put(provider+p::provider_references,std::uint32_t{1});
    memory.put(provider+p::provider_mode,std::uint32_t{1});
    memory.put(base+p::provider_allocate,p::provider_allocate_prefix);
    memory.put(base+p::provider_exclude_store,p::provider_exclude_store_prefix);
    memory.put(base+p::trajectory_descriptor,p::trajectory_descriptor_prefix);
    memory.put(base+p::delta_descriptor,p::delta_descriptor_prefix);
}
inline unsigned run() {
    namespace p=game::build::v20260929::native_pose;
    unsigned checks{};
    const auto check=[&](bool ok,const char* why) {
        ++checks;if(!ok){std::fprintf(stderr,"FAIL provider exclusion: %s\n",why);std::exit(1);}
    };
    for(unsigned fault=0;fault<12;++fault) {
        Memory memory;seed(memory);unsigned writes{};
        if(fault==1)memory.put(provider+p::provider_references,std::uint32_t{2});
        if(fault==2)memory.put(provider+p::provider_definition,foreign);
        if(fault==3)memory.put(provider,base+p::provider_type+8);
        if(fault==4)memory.put(provider+p::provider_mode,std::uint32_t{0});
        if(fault==5)memory.put(provider+p::provider_channels+3,std::uint8_t{0});
        if(fault==6)memory.put(provider+p::provider_channel_count,std::uint32_t{4097});
        if(fault==7)memory.put(definition+p::trajectory_descriptor_fields[1],std::array<std::int32_t,5>{1,0,0,0,0});
        if(fault==8)memory.put(provider+p::provider_references,std::uint32_t{0});
        const auto read=[&](auto at,auto& out){return memory.read(at,out);};
        const auto write=[&](auto at,const auto& value) {
            ++writes;
            if(fault==9 && writes==2)return false;
            if(fault!=10)memory.put(at,value);
            return true;
        };
        NativePoseChannelExclusion filter;
        check(filter.bind(read,base),"supported native exclusion bytes bind");
        const auto before=memory.bytes;
        check(filter.exclude_trajectory(read,write,fault==11?base+0x1000:base,{provider,definition})==(fault==0),
              "only a fully authenticated unique all-active provider is edited");
        if(fault && fault!=9 && fault!=10)
            check(!writes && memory.bytes==before,"unavailable ownership or channels never write");
        if(!fault) {
            std::array<std::uint8_t,4> channels{};std::uint32_t mode{};
            check(memory.read(provider+p::provider_channels,channels) &&
                  channels==std::array<std::uint8_t,4>{0xff,0,0,0xff} &&
                  memory.read(provider+p::provider_mode,mode) && !mode && writes==3,
                  "only native set bytes and all-active summary change");
            check(!filter.exclude_trajectory(read,write,base,{provider,definition}) && writes==3,
                  "a configured provider cannot be edited a second time");
        }
    }
    Memory memory;seed(memory);
    const auto read=[&](auto at,auto& out){return memory.read(at,out);};
    NativePoseChannelExclusion filter;
    for(const auto& [entry,size]:std::array<std::pair<std::uintptr_t,std::size_t>,4>{{
            {p::provider_allocate,p::provider_allocate_prefix.size()},
            {p::provider_exclude_store,p::provider_exclude_store_prefix.size()},
            {p::trajectory_descriptor,p::trajectory_descriptor_prefix.size()},
            {p::delta_descriptor,p::delta_descriptor_prefix.size()}}}) {
        for(std::size_t i=0;i<size;++i) {
            memory.bytes[base+entry+i]^=1;
            check(!filter.bind(read,base),"every changed native contract byte refuses exclusion");
            memory.bytes[base+entry+i]^=1;
        }
    }
    return checks;
}
}
