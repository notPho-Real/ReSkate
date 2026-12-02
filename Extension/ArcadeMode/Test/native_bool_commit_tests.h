#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_resident_bool.h"

namespace dingosdk::arcade_mode::native_bool_commit_test {
namespace a=game::build::v20260929::animation_values;
namespace n=game::build::v20260929::native_actor;
using Memory=native_actor_execution_test::Memory;
constexpr std::uintptr_t image=0x140000000,descriptor=0x71000000,local_view=0x72000000,
    parent_view=0x73000000,local_page=0x74000000,parent_page=0x75000000,table=0x76000000;
constexpr std::uint32_t allocated_key=0x01005000;
struct Calls {
    Memory& memory;unsigned count{},fault{};bool available{true},arguments{true};
    bool bound(std::uintptr_t base) const {return available && base==image;}
    std::uintptr_t publish(std::uintptr_t secondary,std::uintptr_t view,bool target) {
        ++count;arguments&=secondary==descriptor+a::secondary_type && view==local_view;
        memory.put(descriptor+a::key,allocated_key);
        memory.put(local_view+n::view_pages,local_page);
        memory.put(local_page+a::occupied,std::uint32_t{fault==2?0u:1u<<5});
        memory.put(local_page+5,static_cast<std::uint8_t>(fault==3?!target:target));
        if(fault==4)memory.put(descriptor+a::type,image+a::float_type);
        return fault==1?parent_page+5:local_page+5;
    }
};
inline unsigned run() {
    unsigned checks{};const auto check=[&](bool value,const char* message) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL Boolean commit: %s\n",message);std::exit(1);}
    };
    const auto fixture=[](unsigned origin,bool source) {
        Memory memory;
        memory.put(image+a::bool_setter,a::bool_setter_prefix);memory.put(image+a::bool_cell,a::bool_cell_prefix);
        memory.put(image+a::bool_secondary+a::bool_setter_slot,image+a::bool_setter);
        memory.put(descriptor,table);memory.put(descriptor+a::type,image+a::bool_type);
        memory.put(descriptor+a::secondary_type,image+a::bool_secondary);
        memory.put(descriptor+a::key,origin==2?std::uint32_t{}:allocated_key);
        memory.put(table+a::bool_default_slot,image+a::bool_default_getter);
        memory.put(image+a::bool_default_getter,a::bool_default_getter_prefix);
        memory.put(descriptor+a::bool_default,static_cast<std::uint8_t>(source));
        memory.put(local_view+n::view_parent,parent_view);memory.put(parent_view+n::view_parent,std::uintptr_t{});
        memory.put(local_view+n::view_pages,origin?std::uintptr_t{}:local_page);
        memory.put(parent_view+n::view_pages,parent_page);
        memory.put(local_page+a::occupied,std::uint32_t{1u<<5});memory.put(parent_page+a::occupied,std::uint32_t{1u<<5});
        memory.put(local_page+5,static_cast<std::uint8_t>(source));memory.put(parent_page+5,static_cast<std::uint8_t>(source));
        return memory;
    };
    {
        auto memory=fixture(0,false);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativeBoolCommitFunctions prepared;
        check(prepared.bind(read,image),"property startup authenticates original supported bytes");
        memory.put(image+a::bool_cell,std::uint8_t{0xe9});
        NativeBoolCommitFunctions late;
        check(!late.bind(read,image),"late binding reproduces refusal after cell lookup instrumentation");
        check(prepared.bind(read,image) && prepared.bound(image),
              "earlier authenticated implementation remains available through the SDK hook");
        check(!prepared.bind(read,image+8) && prepared.bound(image),
              "an authenticated contract cannot rebind to another image");
        memory.put(image+a::bool_cell,a::bool_cell_prefix);
        check(!late.bind(read,image) && !late.bound(image),
              "a rejected first implementation cannot be retried later");
    }
    for(unsigned origin=0;origin<3;++origin)for(bool source:{false,true}) {
        auto memory=fixture(origin,source);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativeBoolCommitFunctions binding;check(binding.bind(read,image),"setter and cell ownership bytes authenticate");
        Calls calls{memory};NativeBoolCommit commit;
        const auto receipt=commit.publish(read,calls,[]{return true;},image,descriptor,local_view,1,source,!source);
        check(receipt.attempted && receipt.published && receipt.owner_current && receipt.cell==local_page+5 && calls.arguments,
              "native publication proves its exact local occupied cell for either target and all source origins");
        std::uint8_t inherited{},default_value{};
        check(memory.read(parent_page+5,inherited) && inherited==static_cast<std::uint8_t>(source) &&
              memory.read(descriptor+a::bool_default,default_value) && default_value==static_cast<std::uint8_t>(source),
              "parent and authored default remain untouched");
        check(!commit.publish(read,calls,[]{return true;},image,descriptor,local_view,1,!source,source).attempted && calls.count==1,
              "duplicate transaction serial cannot publish a second change");
        check(commit.publish(read,calls,[]{return true;},image,descriptor,local_view,2,!source,source).published && calls.count==2,
              "a separately owned later transaction can return through the same native interface");
    }
    for(unsigned fault=0;fault<14;++fault) {
        auto memory=fixture(0,false);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        Calls calls{memory};NativeBoolCommit commit;unsigned current_calls{};
        auto current=[&]{++current_calls;return fault!=0 && !(fault==1 && calls.count);};
        if(fault==2)calls.available=false;
        if(fault==3)memory.put(descriptor+a::secondary_type,image+a::bool_secondary+8);
        if(fault==4)memory.put(image+a::bool_secondary+a::bool_setter_slot,image+a::bool_setter+1);
        if(fault==5)memory.put(descriptor+a::type,image+a::float_type);
        if(fault==6)memory.put(local_page+5,std::uint8_t{1});
        if(fault>=7 && fault<=10)calls.fault=fault-6;
        if(fault==13)memory.put(local_page+5,std::uint8_t{2});
        const auto receipt=commit.publish(read,calls,current,image,descriptor,local_view,fault==11?0u:1u,false,fault!=12);
        check(!receipt.published,"changed owner, unsupported descriptor, incorrect source or unproven local publication cannot be verified");
        const auto count=calls.count;
        check(!commit.publish(read,calls,[]{return true;},image,descriptor,local_view,1,false,true).attempted || fault==11,
              "failed transaction cannot retry the same serial");
        if(fault!=11)check(calls.count==count,"repeated failed publication invokes no native setter");
        if(fault==1)check(receipt.attempted && !receipt.owner_current && current_calls==3,
                          "loss after native setter is explicit and never touches the departed model again");
    }
    for(unsigned fault=0;fault<2;++fault) {
        auto memory=fixture(0,false);memory.put(image+(fault?a::bool_cell:a::bool_setter),std::uint8_t{});
        NativeBoolCommitFunctions binding;
        check(!binding.bind([&](auto at,auto& value){return memory.read(at,value);},image),"unsupported function bytes refuse native publication");
    }
    for(auto compartment:std::array<std::uint16_t,2>{1,5})for(unsigned fault=0;fault<9;++fault) {
        auto memory=fixture(0,false);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        namespace e=game::build::v20260929::effects;
        namespace c=game::build::v20260929::arcade_held_flip;
        const NativePropertyGuid guid{1,2,3,4};
        memory.put(descriptor-c::asset_guid_prefix,fault==1?NativePropertyGuid{1,2,3,5}:guid);
        memory.put(descriptor+e::asset_compartment,static_cast<std::uint16_t>(fault==2?4:compartment));
        unsigned lookups{};bool owned=fault!=3;
        auto current=[&]{return owned;};
        auto resolve=[&]{++lookups;if(fault==4)owned=false;return fault==5?std::uintptr_t{}:descriptor;};
        if(fault==6)memory.put(descriptor+a::type,image+a::float_type);
        if(fault==7)memory.put(descriptor+a::secondary_type,image+a::bool_secondary+8);
        const auto expected=fault==8?NativePropertyGuid{}:guid;
        const auto value=read_native_resident_bool(read,current,resolve,image,local_view,expected);
        check(fault? !value.has_value():value==std::optional{false},
              "only the current resident Boolean with the exact GUID supplies an observation");
        Calls calls{memory};NativeBoolCommit commit;
        const auto receipt=commit_native_resident_bool(read,calls,current,resolve,commit,
            image,local_view,expected,1,false,true);
        check(receipt.published==(fault==0) && calls.count==(fault==0?1u:0u),
              "foreign asset, compartment or expired job cannot reach native publication");
        if(fault==3)check(!lookups,"no borrowed asset lookup outside its owning job");
        owned=true;memory.put(descriptor-c::asset_guid_prefix,guid);
        memory.put(descriptor+e::asset_compartment,static_cast<std::uint16_t>(e::resident_compartment));
        memory.put(descriptor+a::type,image+a::bool_type);memory.put(descriptor+a::secondary_type,image+a::bool_secondary);
        check(!commit_native_resident_bool(read,calls,current,[]{return descriptor;},commit,
            image,local_view,guid,1,false,true).attempted,
              "a refused property request cannot turn into a delayed write after ownership recovers");
    }
    return checks;
}
}
