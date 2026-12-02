#pragma once
#include "Engine/Game/Skater/native_pose_parent_frame.h"
#include "Engine/Game/Skater/native_pose_parent_job.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>

namespace dingosdk::arcade_mode::native_pose_parent_frame_test {
namespace a=game::build::v20260929::pose_parent_frame;
namespace c=game::build::v20260929::native_actor;
namespace h=game::build::v20260929::arcade_held_flip;
struct Fixture {
    static constexpr std::uintptr_t base=0x140000000,asset=0x100000,context=0x200000,
        owner=0x300000,provider=0x400000,definition=0x500000,view=0x600000,
        controller=0x700000,configuration=0x800000,children=0x900000,node=0xa00000;
    static constexpr std::array<std::uint32_t,4> guid{1,2,3,4};
    std::map<std::uintptr_t,std::vector<unsigned char>> memory;
    std::vector<unsigned> operations;
    unsigned fail{},fault{},constructs{},retains{},creates{},releases{},destroys{};
    bool active=true,available=true;
    template<class T> void put(std::uintptr_t at,const T& value) {
        std::vector<unsigned char> bytes(sizeof(T));std::memcpy(bytes.data(),&value,sizeof(T));memory[at]=bytes;
    }
    template<class T> bool read(std::uintptr_t at,T& value) {
        const auto i=memory.find(at);
        if(i==memory.end() || i->second.size()!=sizeof(T))return false;
        std::memcpy(&value,i->second.data(),sizeof(T));return true;
    }
    template<class T> static void local(void* storage,std::uintptr_t offset,const T& value) {
        std::memcpy(static_cast<unsigned char*>(storage)+offset,&value,sizeof(T));
    }
    Fixture() {
        for(const auto& pin:a::contracts)put(base+pin.rva,pin.bytes);
        put(base+a::asset_interface_type+c::factory_slot,base+a::factory);
        put(base+a::controller_type+a::destroy_slot,base+a::controller_destroy);
        put(base+a::controller_type+a::asset_getter_slot,base+a::asset_getter);
        put(asset,base+a::config_asset_type);put(asset-h::asset_guid_prefix,guid);
        put(asset+a::config_deck,std::uintptr_t{0xb00000});put(asset+a::config_fixups,children);
        put(children-a::array_count_prefix,std::uint32_t{2});
        put(children,std::uintptr_t{0xc00000});put(children+sizeof(std::uintptr_t),std::uintptr_t{0xd00000});
        put(context+c::construction_owner,owner);put(context+c::construction_provider,provider);
        put(context+c::construction_definition,definition);put(context+c::construction_view,view);
        put(context+c::construction_parameters,std::uintptr_t{0});
    }
    bool bound(std::uintptr_t image) const {return available && image==base;}
    bool construct_asset(void* storage) {
        ++constructs;operations.push_back(1);
        local(storage,0,base+a::asset_type);local(storage,c::factory_interface,base+a::asset_interface_type);
        return fail!=1;
    }
    bool retain_config(void* storage,std::uintptr_t config) {
        ++retains;operations.push_back(2);
        if(fail==2)return false;
        local(storage,a::asset_config,config);return true;
    }
    bool create(void* storage,std::uintptr_t input,std::uintptr_t& output) {
        ++creates;operations.push_back(3);
        if(input!=context)std::abort();
        output=controller;
        put(controller,base+a::controller_type);put(controller+c::references,std::int32_t{1});
        put(controller+a::controller_asset,reinterpret_cast<std::uintptr_t>(storage));
        put(controller+a::controller_child,std::uintptr_t{0});
        put(controller+c::controller_owner,owner);put(controller+c::controller_provider,provider);
        put(controller+c::controller_definition,definition);put(controller+a::controller_config,configuration);
        put(configuration,base+a::configuration_type);put(configuration+c::references,std::int32_t{1});
        put(configuration+a::config_parent,std::int32_t{5});
        put(configuration+a::config_activity,std::int32_t{30});
        put(configuration+a::config_child_count,std::uint32_t{2});
        const auto head=configuration+a::config_children;
        put(head+a::child_next,node);put(head+a::child_previous,node+0x100);
        put(node+a::child_previous,head);put(node+a::child_next,node+0x100);put(node+a::child_joint,std::int32_t{7});
        put(node+0x100+a::child_previous,node);put(node+0x100+a::child_next,head);
        put(node+0x100+a::child_joint,std::int32_t{8});
        if(fail==4)active=false;
        if(fault==1)put(configuration+a::config_parent,std::int32_t{-1});
        if(fault==2)put(configuration+a::config_activity,std::int32_t{-1});
        if(fault==3)put(configuration+a::config_child_count,std::uint32_t{1});
        if(fault==4)put(node+a::child_next,node);
        if(fault==5)put(node+0x100+a::child_previous,head);
        if(fault==6)put(node+0x100+a::child_joint,std::int32_t{7});
        if(fault==7)put(node+a::child_joint,std::int32_t{5});
        if(fault==8)put(node+a::child_joint,std::int32_t{4096});
        if(fault==9)put(configuration+a::config_parent,std::int32_t{4096});
        if(fault==10)put(configuration+a::config_activity,std::int32_t{16384});
        if(fault==11)put(configuration,base+a::configuration_type+8);
        if(fault==12)put(configuration+c::references,std::int32_t{0});
        if(fault==13)put(head+a::child_previous,node);
        if(fault==14)put(node+0x100+a::child_next,node);
        if(fault==15)put(controller,base+a::controller_type+8);
        return fail!=3;
    }
    void release(std::uintptr_t value) {
        if(value!=controller)std::abort();
        ++releases;operations.push_back(4);
    }
    void destroy_asset(void*) {++destroys;operations.push_back(5);}
};
struct JobCalls {
    Fixture& f;
    unsigned calls{},fault{};
    bool available=true,valid=true;
    static constexpr std::uintptr_t builder=0xe00000,input=0xf00000,output=0x1100000,evaluation=0x1200000;
    bool bound(std::uintptr_t base) const {return available && base==Fixture::base;}
    void seed() {
        f.put(evaluation+c::evaluation_builder,builder);f.put(evaluation+c::evaluation_view,Fixture::view);
        f.put(Fixture::base+c::null_pose,std::uintptr_t{0x1300000});
        f.put(builder+a::scratch_cursor,std::uintptr_t{});
        f.put(input,std::uint32_t{1});f.put(output,std::uint32_t{1});
    }
    bool convert(std::uintptr_t actual_builder,std::uintptr_t actual_input,std::uintptr_t config,
                 std::uintptr_t& out) {
        ++calls;valid&=actual_builder==builder && actual_input==input && config==Fixture::configuration;
        out=fault==2?input:fault==3?0:output;
        if(fault==4)f.put(evaluation+c::evaluation_builder,builder+8);
        if(fault==5)f.put(evaluation+c::evaluation_view,Fixture::view+8);
        if(fault==6)f.put(builder+a::scratch_cursor,builder+8);
        if(fault==7)f.put(Fixture::configuration+a::config_parent,std::int32_t{6});
        if(fault==8)f.active=false;
        if(fault==9)f.memory.erase(output);
        return fault!=1;
    }
};
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool value,const char* why) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL parent frame: %s\n",why);std::exit(1);}
    };
    using F=Fixture;
    {
        F f;NativePoseParentFrameFunctions native;
        auto read=[&](auto at,auto& value){return f.read(at,value);};
        check(native.bind(read,F::base),"supported constructor/destructor contracts bind");
        for(const auto& pin:a::contracts) {
            auto bytes=pin.bytes;bytes[0]^=1;f.put(F::base+pin.rva,bytes);
            check(!native.bind(read,F::base),"each wrong byte contract rejects native calls");
            f.put(F::base+pin.rva,pin.bytes);
        }
        f.put(F::base+a::asset_interface_type+c::factory_slot,F::base+a::factory+8);
        check(!native.bind(read,F::base),"factory table must match the authenticated call");
    }
    {
        F f;NativePoseParentFrameConfiguration owned;
        auto read=[&](auto at,auto& value){return f.read(at,value);};
        auto current=[&]{return f.active;};
        check(owned.open(read,f,current,F::base,F::asset,F::guid,F::context,F::view),"native configuration initializes");
        const auto b=owned.binding(read,current);
        check(b && b->parent==5 && b->children[0]==7 && b->children[1]==8 && b->count==2 &&
              b->activity==30 && b->configuration==F::configuration && b->view==F::view,
              "configuration retains native indices and its exact construction owner");
        check(!owned.open(read,f,current,F::base,F::asset,F::guid,F::context,F::view) && f.creates==1,
              "an owned configuration cannot initialize twice");
        f.active=false;check(!owned.binding(read,current),"owner change prevents further composition");
        check(owned.close(read,f) && owned.reusable(),"cancelled ownership still closes the retained native configuration");
        check(f.operations==std::vector<unsigned>({1,2,3,4,5}),"controller releases before its retained asset descriptor");
        check(owned.close(read,f) && f.releases==1 && f.destroys==1,"duplicate cleanup has no native side effect");
    }
    for(unsigned fail=1;fail<=4;++fail) {
        F f;f.fail=fail;NativePoseParentFrameConfiguration owned;
        auto read=[&](auto at,auto& value){return f.read(at,value);};
        auto current=[&]{return f.active;};
        check(!owned.open(read,f,current,F::base,F::asset,F::guid,F::context,F::view),"failed construction or cancellation cannot authorize conversion");
        check(!owned.binding(read,current),"partial initialization has no usable binding");
        check(owned.close(read,f) && f.destroys==1 && f.releases==(fail>=3?1u:0u),
              "known partial ownership is released exactly once");
    }
    for(unsigned fault=1;fault<=15;++fault) {
        F f;f.fault=fault;NativePoseParentFrameConfiguration owned;
        auto read=[&](auto at,auto& value){return f.read(at,value);};
        auto current=[&]{return f.active;};
        check(!owned.open(read,f,current,F::base,F::asset,F::guid,F::context,F::view),"malformed native configuration is unavailable");
        check(owned.close(read,f)==(fault!=15),"only the authenticated controller can be destroyed");
        check(f.releases==(fault==15?0u:1u) && f.destroys==(fault==15?0u:1u),
              "foreign runtime ownership stays quarantined");
    }
    for(unsigned fault=0;fault<8;++fault) {
        F f;NativePoseParentFrameConfiguration owned;
        auto read=[&](auto at,auto& value){return f.read(at,value);};
        auto current=[&]{return f.active;};
        if(fault==0)f.active=false;
        if(fault==1)f.available=false;
        if(fault==2)f.put(F::asset,F::base+a::config_asset_type+8);
        if(fault==3)f.put(F::asset-h::asset_guid_prefix,std::array<std::uint32_t,4>{5,6,7,8});
        if(fault==4)f.put(F::children-a::array_count_prefix,std::uint32_t{33});
        if(fault==5)f.put(F::context+c::construction_view,F::view+8);
        if(fault==6)f.put(F::context+c::construction_parameters,std::uintptr_t{0xe00000});
        if(fault==7)f.put(F::children,std::uintptr_t{0});
        check(!owned.open(read,f,current,F::base,F::asset,F::guid,F::context,F::view) && owned.reusable() &&
              f.operations.empty(),"unsupported source is rejected before any native ownership changes");
    }
    {
        F f;NativePoseParentJobFunctions native;
        for(const auto& pin:a::job_contracts)f.put(F::base+pin.rva,pin.bytes);
        f.put(F::base+a::job_type,F::base+a::job_type_name);
        auto read=[&](auto at,auto& value){return f.read(at,value);};
        check(native.bind(read,F::base),"exact native job ABI binds");
        for(const auto& pin:a::job_contracts) {
            auto bytes=pin.bytes;bytes[0]^=1;f.put(F::base+pin.rva,bytes);
            check(!native.bind(read,F::base) && !native.bound(F::base),"each job ABI mismatch clears the binding");
            f.put(F::base+pin.rva,pin.bytes);
        }
        f.put(F::base+a::job_type,F::base+a::job_type_name+8);
        check(!native.bind(read,F::base),"typed native result contract rejects an unknown type");
    }
    for(unsigned fault=0;fault<=9;++fault) {
        F f;JobCalls jobs{f};jobs.seed();jobs.fault=fault;NativePoseParentFrameConfiguration owned;
        auto read=[&](auto at,auto& value){return f.read(at,value);};auto current=[&]{return f.active;};
        check(owned.open(read,f,current,F::base,F::asset,F::guid,F::context,F::view),"compose fixture owns native configuration");
        const auto result=owned.compose(read,jobs,current,JobCalls::evaluation,JobCalls::input,1);
        check(result.has_value()==(fault==0) && jobs.calls==1 && jobs.valid,"conversion requires a distinct owned result and stable native identities");
        check(!owned.compose(read,jobs,current,JobCalls::evaluation,JobCalls::input,1) && jobs.calls==1,
              "a serial cannot construct a second conversion job");
        if(fault)check(!owned.compose(read,jobs,current,JobCalls::evaluation,JobCalls::input,2) && jobs.calls==1,
                       "failed native composition cannot retry through the same configuration");
        check(owned.close(read,f) && f.releases==1 && f.destroys==1,"failed or completed composition retires known ownership once");
    }
    for(unsigned fault=0;fault<7;++fault) {
        F f;JobCalls jobs{f};jobs.seed();NativePoseParentFrameConfiguration owned;
        auto read=[&](auto at,auto& value){return f.read(at,value);};auto current=[&]{return f.active;};
        check(owned.open(read,f,current,F::base,F::asset,F::guid,F::context,F::view),"admission fixture initializes");
        if(fault==0)jobs.available=false;
        if(fault==1)f.active=false;
        if(fault==2)f.put(JobCalls::evaluation+c::evaluation_view,F::view+8);
        if(fault==3)f.put(JobCalls::builder+a::scratch_cursor,JobCalls::builder+8);
        if(fault==4)f.memory.erase(JobCalls::input);
        if(fault==5)f.put(F::base+c::null_pose,JobCalls::input);
        check(!owned.compose(read,jobs,current,JobCalls::evaluation,JobCalls::input,fault==6?0:1) && !jobs.calls,
              "foreign, stale, unavailable or busy native builders never receive a conversion");
        check(owned.close(read,f),"admission refusal retains normal cleanup");
    }
    std::printf("parent frame configuration: %u checks passed\n",checks);return checks;
}
}
