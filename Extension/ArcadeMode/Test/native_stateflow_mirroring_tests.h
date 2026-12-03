#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_stateflow_mirroring.h"

namespace dingosdk::arcade_mode::native_stateflow_mirroring_test {
namespace a=game::build::v20260929::stateflow_mirroring;
namespace n=game::build::v20260929::native_actor;
using Memory=native_actor_execution_test::Memory;
constexpr std::uintptr_t image=0x140000000,graph=0x71000000,asset=0x72000000,
    node=0x73000000,child=0x74000000,context=0x75000000,view=0x76000000;
constexpr std::array<std::uint32_t,4> guid{1,2,3,4};
inline Memory fixture(bool source) {
    Memory m;
    m.put(image+a::graph_setter,a::graph_setter_prefix);m.put(image+a::node_setter,a::node_setter_prefix);
    m.put(graph,image+n::stateflow_type);m.put(graph+n::stateflow_asset,asset);
    m.put(graph+n::stateflow_child,node);m.put(graph+n::stateflow_mirrored,static_cast<std::uint8_t>(source));
    m.put(asset,image+n::stateflow_asset_type);m.put(asset-16,guid);
    m.put(asset+a::asset_signal,std::uintptr_t{});m.put(asset+a::asset_output,std::uintptr_t{});
    m.put(context+8,view);
    m.put(graph+a::interface_offset,image+a::graph_interface_type);
    m.put(image+a::graph_interface_type+a::setter_slot,image+a::graph_setter);
    m.put(node,image+a::node_type);m.put(node+a::interface_offset,image+a::node_interface_type);
    m.put(image+a::node_interface_type+a::setter_slot,image+a::node_setter);
    m.put(node+a::node_mirrored,static_cast<std::uint8_t>(source));
    m.put(node+a::node_evaluation_mirrored,static_cast<std::uint8_t>(source));
    m.put(child,image+0x61b9a98);
    m.put(node+a::node_suppressed,std::uint8_t{});
    m.put(node+a::node_controller,child);m.put(node+a::node_pipeline,std::uintptr_t{});
    return m;
}
struct Calls {
    Memory& memory;unsigned count{},fault{};bool available{true},arguments{true};
    bool bound(std::uintptr_t base) const {return available && base==image;}
    void publish(std::uintptr_t graph_interface,std::uintptr_t model_view,bool target) {
        ++count;arguments&=graph_interface==graph+a::interface_offset && model_view==view;
        memory.put(graph+n::stateflow_mirrored,static_cast<std::uint8_t>(fault==1?!target:target));
        memory.put(node+a::node_mirrored,static_cast<std::uint8_t>(fault==2?!target:target));
        if(fault==3)memory.put(graph+n::stateflow_child,node+0x1000);
        if(fault==4)memory.put(node+a::node_controller,child+0x1000);
        if(fault==5)memory.put(node+a::node_suppressed,std::uint8_t{1});
        if(fault==6)memory.put(context+8,view+0x1000);
        if(fault==7)memory.put(node+a::node_pipeline,child+0x1000);
        if(fault==10)memory.put(node+a::node_evaluation_mirrored,static_cast<std::uint8_t>(target));
        if(fault==11)memory.put(child,image+0x61b9a98+8);
    }
};
inline unsigned run() {
    unsigned checks{};const auto check=[&](bool value,const char* message) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL graph mirror: %s\n",message);std::exit(1);}
    };
    for(bool source:{false,true}) {
        auto memory=fixture(source);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativeStateFlowMirrorFunctions functions;
        check(functions.bind(read,image) && functions.bound(image),"exact graph and node operations authenticate");
        check(!functions.bind(read,image+8),"authenticated functions cannot switch images");
        auto binding=read_native_stateflow_mirror_binding(read,image,graph,context,view,guid);
        check(binding && binding->mirrored==source && binding->child==child,"exact local graph and child borrowed");
        Calls calls{memory};NativeStateFlowMirrorCommit commit;
        for(std::uint64_t serial=1;serial<=4;++serial) {
            const auto result=commit.publish(read,calls,[]{return true;},image,*binding,serial,!binding->mirrored);
            check(result.attempted && result.graph_and_node_updated && result.owner_current && !result.quarantined,
                  "both polarities can update the graph and active node repeatedly");
            check(calls.count==serial && calls.arguments,"native operation receives graph interface and evaluation view once");
            check(result.after.evaluation_mirrored==source && result.after.child_type==image+0x61b9a98,
                  "requested mirror readback never implies changed evaluation mirror or child implementation");
            auto next=result.after;
            const auto duplicate=commit.publish(read,calls,[]{return true;},image,next,serial,!next.mirrored);
            check(!duplicate.attempted && calls.count==serial,"duplicate poll cannot republish");
            binding=next;
        }
    }
    for(unsigned fault=0;fault<3;++fault) {
        auto memory=fixture(false);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        if(fault<2)memory.put(image+(fault?a::node_setter:a::graph_setter),std::uint8_t{0xcc});
        NativeStateFlowMirrorFunctions functions;
        check(!functions.bind(read,fault==2?image+1:image),"wrong native bytes or unaligned image refuse");
        memory=fixture(false);
        check(!functions.bind(read,image),"rejected binding cannot later be revived");
    }
    for(unsigned fault=0;fault<21;++fault) {
        auto memory=fixture(false);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        const auto binding=read_native_stateflow_mirror_binding(read,image,graph,context,view,guid);
        check(binding.has_value(),"negative case starts with authenticated binding");
        if(fault==0)memory.put(graph,image+n::stateflow_type+8);
        if(fault==1)memory.put(asset,image+n::stateflow_asset_type+8);
        if(fault==2)memory.put(asset-16,std::array<std::uint32_t,4>{1,2,3,5});
        if(fault==3)memory.put(context+8,view+0x1000);
        if(fault==4)memory.put(graph+n::stateflow_child,node+0x1000);
        if(fault==5)memory.put(graph+a::interface_offset,image+a::graph_interface_type+8);
        if(fault==6)memory.put(image+a::graph_interface_type+a::setter_slot,image+a::graph_setter+1);
        if(fault==7)memory.put(asset+a::asset_signal,asset+0x1000);
        if(fault==8)memory.put(asset+a::asset_output,asset+0x1000);
        if(fault==9)memory.put(node,image+a::node_type+8);
        if(fault==10)memory.put(node+a::interface_offset,image+a::node_interface_type+8);
        if(fault==11)memory.put(image+a::node_interface_type+a::setter_slot,image+a::node_setter+1);
        if(fault==12)memory.put(node+a::node_mirrored,std::uint8_t{1});
        if(fault==13)memory.put(node+a::node_suppressed,std::uint8_t{1});
        if(fault==14)memory.put(node+a::node_controller,child+1);
        if(fault==15)memory.put(node+a::node_pipeline,child+1);
        if(fault==16)memory.put(graph+n::stateflow_mirrored,std::uint8_t{2});
        if(fault==17)memory.put(node+a::node_evaluation_mirrored,std::uint8_t{2});
        if(fault==18)memory.put(node+a::node_evaluation_mirrored,std::uint8_t{1});
        if(fault==19)memory.put(child,std::uintptr_t{});
        if(fault==20)memory.put(child,image+0x61b9a98+8);
        Calls calls{memory};NativeStateFlowMirrorCommit commit;
        const auto result=commit.publish(read,calls,[]{return true;},image,*binding,1,true);
        check(!result.attempted && !calls.count && commit.available(),"changed or unsupported graph refuses before native call");
    }
    for(unsigned fault=0;fault<12;++fault) {
        auto memory=fixture(true);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        const auto binding=read_native_stateflow_mirror_binding(read,image,graph,context,view,guid);
        Calls calls{memory};NativeStateFlowMirrorCommit commit;
        calls.fault=(fault<8 || fault>=10)?fault:0;
        bool departed{};unsigned read_after_departure{};
        auto guarded_read=[&](auto at,auto& value){if(departed)++read_after_departure;return memory.read(at,value);};
        auto current=[&]{if(fault==8 && calls.count)departed=true;return !departed;};
        if(fault==9)calls.available=false;
        const auto result=commit.publish(guarded_read,calls,current,image,*binding,1,false);
        if(fault==0)check(result.graph_and_node_updated && !result.quarantined,"baseline native readback");
        else if(fault==9)check(!result.attempted && !calls.count && commit.available(),"unbound operation stays unavailable");
        else {
            check(result.attempted && !result.graph_and_node_updated && result.quarantined && !commit.available(),
                  "partial graph, child or owner change quarantines attempted operation");
            const auto again=commit.publish(read,calls,[]{return true;},image,*binding,2,false);
            check(!again.attempted && calls.count==1,"failed native propagation never synthesizes rollback or retries");
        }
        check(!read_after_departure,"departed graph is never inspected after failed owner check");
    }
    {
        auto memory=fixture(false);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        auto binding=read_native_stateflow_mirror_binding(read,image,graph,context,view,guid);
        Calls calls{memory};NativeStateFlowMirrorCommit commit;
        check(!commit.publish(read,calls,[]{return false;},image,*binding,1,true).attempted,"OFF or cancelled owner refuses");
        check(!commit.publish(read,calls,[]{return true;},image,*binding,2,false).attempted,"unchanged target refuses");
        check(!commit.publish(read,calls,[]{return true;},image,*binding,0,true).attempted,"zero serial refuses");
        check(!calls.count,"no refused request invokes native operation");
        unsigned snapshots{};
        auto changing=[&](auto at,auto& value) {
            if(at==graph && ++snapshots==3)memory.put(node+a::node_controller,child+0x1000);
            return memory.read(at,value);
        };
        check(!commit.publish(changing,calls,[]{return true;},image,*binding,3,true).attempted && !calls.count,
              "graph child replacement between pre-call snapshots refuses");
    }
    return checks;
}
}
