#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_resident_float.h"
#include <limits>

namespace dingosdk::arcade_mode::native_resident_float_test {
inline unsigned run() {
    using Memory=native_actor_execution_test::Memory;
    namespace a=game::build::v20260929::animation_values;
    namespace n=game::build::v20260929::native_actor;
    namespace c=game::build::v20260929::arcade_held_flip;
    namespace e=game::build::v20260929::effects;
    constexpr std::uintptr_t base=0x140000000,asset=0x71000000,local=0x72000000,parent=0x73000000,page=0x74000000;
    constexpr std::uint32_t key=0x04008000;
    const NativePropertyGuid guid{1,2,3,4};
    unsigned checks{};
    const auto check=[&](bool value,const char* message) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL Float observation: %s\n",message);std::exit(1);}
    };
    for(auto compartment:std::array<std::uint16_t,2>{1,5})for(bool inherited:{false,true})for(unsigned fault=0;fault<20;++fault) {
        Memory memory;
        memory.put(asset-c::asset_guid_prefix,guid);
        memory.put(asset+e::asset_compartment,compartment);
        memory.put(asset+a::type,base+a::float_type);memory.put(asset+a::secondary_type,base+a::float_secondary);
        memory.put(asset+a::key,key);
        memory.put(local+n::view_parent,parent);memory.put(parent+n::view_parent,std::uintptr_t{});
        memory.put(local+n::view_pages,inherited?std::uintptr_t{}:page);
        memory.put(parent+n::view_pages,page);
        memory.put(page+a::occupied,std::uint32_t{1u<<8});memory.put(page+8,.75f);
        if(fault==1)memory.put(asset-c::asset_guid_prefix,NativePropertyGuid{1,2,3,5});
        if(fault==2)memory.put(asset+e::asset_compartment,std::uint16_t{4});
        if(fault==3)memory.put(asset+a::type,base+a::bool_type);
        if(fault==4)memory.put(asset+a::secondary_type,base+a::bool_secondary);
        if(fault==5)memory.put(asset+a::key,std::uint32_t{});
        if(fault==6)memory.put(asset+a::key,std::uint32_t{0x01008000});
        if(fault==7)memory.put(asset+a::key,std::uint32_t{0x04009000});
        if(fault==8)memory.put(asset+a::key,std::uint32_t{0x0471c000});
        if(fault==9)memory.put(page+8,std::numeric_limits<float>::quiet_NaN());
        if(fault==10)memory.put(page+a::occupied,std::uint32_t{});
        if(fault==11){memory.put(local+n::view_pages,std::uintptr_t{});memory.put(parent+n::view_pages,std::uintptr_t{});memory.put(parent+n::view_parent,local);}
        if(fault==12)memory.put(local+n::view_pages,std::uintptr_t{3});
        unsigned lookups{},current_calls{};
        const auto resolve=[&]{++lookups;return asset;};
        const auto current=[&]{++current_calls;return fault!=13 && !(fault==14 && current_calls==3);};
        const auto read=[&](auto at,auto& value) {
            const auto result=memory.read(at,value);
            if(at==page+8) {
                if(fault==15)memory.put(asset+a::key,key+1);
                if(fault==16)memory.put((inherited?parent:local)+n::view_pages,page+0x1000);
                if(fault==17)memory.put(page+a::occupied,std::uint32_t{});
                if(fault==18)memory.put(asset-c::asset_guid_prefix,NativePropertyGuid{});
                if(fault==19)memory.put(local+n::view_parent,std::uintptr_t{});
            }
            return result;
        };
        const auto result=read_native_resident_float(read,current,resolve,base,local,guid);
        const bool valid=fault==0 || (fault==19 && !inherited);
        check(result.has_value()==valid,"foreign, absent, stale or malformed values are unavailable");
        if(valid)check(result->value==.75f && result->view==(inherited?parent:local),"value retains its supplying native view");
        if(fault==13)check(lookups==0,"an expired job cannot resolve a borrowed asset");
    }
    return checks;
}
}
