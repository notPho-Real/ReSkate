#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_resident_bool.h"

namespace dingosdk::arcade_mode::native_resident_bool_observation_test {
inline unsigned run() {
    using Memory=native_actor_execution_test::Memory;
    namespace a=game::build::v20260929::animation_values;
    namespace n=game::build::v20260929::native_actor;
    namespace c=game::build::v20260929::arcade_held_flip;
    namespace e=game::build::v20260929::effects;
    constexpr std::uintptr_t base=0x140000000,asset=0x71000000,local=0x72000000,parent=0x73000000,
        page=0x74000000,empty=0x75000000;
    constexpr std::uint32_t key=0x01008000;
    const NativePropertyGuid guid{1,2,3,4};
    unsigned checks{};
    const auto check=[&](bool value,const char* message) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL Boolean observation: %s\n",message);std::exit(1);}
    };
    for(auto compartment:std::array<std::uint16_t,2>{1,5})for(bool inherited:{false,true})
    for(bool value:{false,true})for(unsigned fault=0;fault<23;++fault) {
        Memory memory;
        memory.put(asset-c::asset_guid_prefix,guid);
        memory.put(asset+e::asset_compartment,compartment);
        memory.put(asset+a::type,base+a::bool_type);memory.put(asset+a::secondary_type,base+a::bool_secondary);
        memory.put(asset+a::key,key);
        memory.put(local+n::view_parent,parent);memory.put(parent+n::view_parent,std::uintptr_t{});
        memory.put(local+n::view_pages,inherited?empty:page);memory.put(parent+n::view_pages,page);
        memory.put(empty+a::occupied,std::uint32_t{});
        memory.put(page+a::occupied,std::uint32_t{1u<<8});memory.put(page+8,static_cast<std::uint8_t>(value));
        if(fault==1)memory.put(asset-c::asset_guid_prefix,NativePropertyGuid{1,2,3,5});
        if(fault==2)memory.put(asset+e::asset_compartment,std::uint16_t{4});
        if(fault==3)memory.put(asset+a::type,base+a::float_type);
        if(fault==4)memory.put(asset+a::secondary_type,base+a::float_secondary);
        if(fault==5)memory.put(asset+a::key,std::uint32_t{});
        if(fault==6)memory.put(asset+a::key,std::uint32_t{0x04008000});
        if(fault==7)memory.put(asset+a::key,std::uint32_t{0x0171c000});
        if(fault==8)memory.put(page+8,std::uint8_t{2});
        if(fault==9)memory.put(page+a::occupied,std::uint32_t{});
        if(fault==10){memory.put(local+n::view_pages,std::uintptr_t{});memory.put(parent+n::view_pages,std::uintptr_t{});memory.put(parent+n::view_parent,local);}
        if(fault==11)memory.put(local+n::view_pages,std::uintptr_t{3});
        unsigned lookups{},current_calls{},value_reads{};
        const auto resolve=[&]{++lookups;return asset;};
        const auto current=[&]{++current_calls;return fault!=12 && !(fault==13 && current_calls==3);};
        const auto read=[&](auto at,auto& out) {
            const auto result=memory.read(at,out);
            if(at==page+8 && ++value_reads==1) {
                if(fault==14)memory.put(asset+a::key,key+1);
                if(fault==15)memory.put((inherited?parent:local)+n::view_pages,page+0x1000);
                if(fault==16)memory.put(page+a::occupied,std::uint32_t{});
                if(fault==17)memory.put(asset-c::asset_guid_prefix,NativePropertyGuid{});
                if(fault==18)memory.put(local+n::view_parent,std::uintptr_t{});
                if(fault==19)memory.put(local+n::view_pages,empty+0x1000);
                if(fault==20)memory.put(empty+a::occupied,std::uint32_t{1u<<8});
                if(fault==21)memory.put(page+8,static_cast<std::uint8_t>(!value));
                if(fault==22)memory.put(page+a::occupied,std::uint32_t{(1u<<8)|(1u<<9)});
            }
            return result;
        };
        const auto result=read_native_resident_occupied_bool(read,current,resolve,base,local,guid);
        const bool valid=fault==0 || fault==22 || (!inherited && (fault==18 || fault==20));
        check(result.has_value()==valid,"changed ownership, defaults, malformed cells and new shadows refuse");
        if(valid)check(result->value==value && result->view==(inherited?parent:local),"both Boolean values retain their actual supplying view");
        if(fault==12)check(lookups==0,"an expired native job cannot resolve an asset");
    }
    // Exercise occupancy-word boundaries and the final supported byte without
    // using the same index to address both the cell and its occupancy bitmap.
    for(std::uint32_t index:{31u,32u,static_cast<std::uint32_t>(a::last_value)}) {
        Memory memory;
        constexpr std::uint32_t page_slot=3;
        const auto boundary_key=0x01000000u|(index<<12)|page_slot;
        memory.put(asset-c::asset_guid_prefix,guid);memory.put(asset+e::asset_compartment,std::uint16_t{5});
        memory.put(asset+a::type,base+a::bool_type);memory.put(asset+a::secondary_type,base+a::bool_secondary);
        memory.put(asset+a::key,boundary_key);
        memory.put(local+n::view_pages+page_slot*sizeof(std::uintptr_t),page);
        memory.put(page+a::occupied+(index>>5)*sizeof(std::uint32_t),std::uint32_t{1u<<(index&31)});
        memory.put(page+index,std::uint8_t{1});
        const auto result=read_native_resident_occupied_bool([&](auto at,auto& out){return memory.read(at,out);},
            []{return true;},[&]{return asset;},base,local,guid);
        check(result && result->value && result->view==local,"occupied byte boundaries retain the local source");
    }
    return checks;
}
}
