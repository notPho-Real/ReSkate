#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_bool_pair_commit.h"

namespace dingosdk::arcade_mode::native_bool_pair_commit_test {
namespace a=game::build::v20260929::animation_values;
namespace n=game::build::v20260929::native_actor;
namespace c=game::build::v20260929::arcade_held_flip;
namespace e=game::build::v20260929::effects;
using Memory=native_actor_execution_test::Memory;
constexpr std::uintptr_t base=0x140000000,view=0x72000000,page=0x74000000,parent=0x75000000;
constexpr std::array<std::uintptr_t,2> descriptors{0x71000000,0x71001000};
constexpr std::array<NativePropertyGuid,2> guids{{{1,2,3,4},{5,6,7,8}}};
struct Calls {
    Memory& memory;bool& owned;unsigned count{},fault{};bool bound_value{true};
    bool bound(std::uintptr_t image) const {return bound_value && image==base;}
    std::uintptr_t publish(std::uintptr_t secondary,std::uintptr_t local,bool target) {
        ++count;
        const unsigned index=secondary==descriptors[0]+a::secondary_type?0u:1u;
        if(secondary!=descriptors[index]+a::secondary_type || local!=view)std::abort();
        memory.put(page+5+index,static_cast<std::uint8_t>(target));
        if((fault==3 && count==1) || (fault==4 && count==2))owned=false;
        if(fault==5 && count==1)memory.put(page+6,std::uint8_t{1});
        if(fault==6 && count==2)memory.put(page+5,std::uint8_t{0});
        if(fault==7 && count==1)memory.put(descriptors[1]+a::key,std::uint32_t{0x01007000});
        if(fault==8 && count==1)memory.put(page+a::occupied,std::uint32_t{1u<<6});
        if(fault==9 && count==1)memory.put(view+n::view_pages,parent);
        return (fault==1 && count==1) || (fault==2 && count==2)?parent:page+5+index;
    }
};
inline Memory fixture(bool first=false,bool second=false) {
    Memory m;
    m.put(base+a::bool_secondary+a::bool_setter_slot,base+a::bool_setter);
    m.put(view+n::view_pages,page);m.put(view+n::view_parent,parent);
    m.put(parent+n::view_pages,page);m.put(parent+n::view_parent,std::uintptr_t{});
    m.put(page+a::occupied,std::uint32_t{(1u<<5)|(1u<<6)});
    for(unsigned i=0;i<2;++i) {
        m.put(descriptors[i]-c::asset_guid_prefix,guids[i]);
        m.put(descriptors[i]+e::asset_compartment,std::uint16_t{e::resident_compartment});
        m.put(descriptors[i]+a::type,base+a::bool_type);
        m.put(descriptors[i]+a::secondary_type,base+a::bool_secondary);
        m.put(descriptors[i]+a::key,std::uint32_t{0x01000000|((5+i)<<12)});
        m.put(page+5+i,static_cast<std::uint8_t>(i?second:first));
    }
    return m;
}
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool condition,const char* message) {
        ++checks;if(!condition){std::fprintf(stderr,"FAIL Boolean pair: %s\n",message);std::exit(1);}
    };
    for(bool first:{false,true})for(bool second:{false,true}) {
        auto m=fixture(first,second);bool owned=true;Calls calls{m,owned};NativeBoolPairCommit pair;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        auto resolve=[](std::size_t i){return descriptors[i];};
        for(unsigned serial=1;serial<=8;++serial) {
            const std::array<NativeBoolChange,2> change{{{guids[0],first,!first},{guids[1],second,!second}}};
            const auto r=pair.publish(read,calls,[&]{return owned;},resolve,base,view,serial,change);
            check(r.prepared && r.complete && r.owner_current && !r.quarantined && pair.available(),
                  "both independently named properties commit for all source polarities and repeated round trips");
            check(r.properties[0].cell==page+5 && r.properties[1].cell==page+6 && calls.count==serial*2,
                  "receipt retains each exact local native publication");
            check(!pair.publish(read,calls,[&]{return owned;},resolve,base,view,serial,change).attempted() &&
                  calls.count==serial*2,"duplicate original serial cannot repeat either setter");
            first=!first;second=!second;
        }
    }
    for(unsigned fault=1;fault<=9;++fault) {
        auto m=fixture();bool owned=true;Calls calls{m,owned};calls.fault=fault;NativeBoolPairCommit pair;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        const std::array<NativeBoolChange,2> change{{{guids[0],false,true},{guids[1],false,true}}};
        const auto r=pair.publish(read,calls,[&]{return owned;},[](std::size_t i){return descriptors[i];},
                                  base,view,1,change);
        check(r.prepared && r.attempted() && !r.complete && r.quarantined && !pair.available(),
              "partial, changed-owner or corrupted readback is explicit and permanently quarantined");
        check(calls.count==((fault==2 || fault==4 || fault==6)?2u:1u),
              "a failed first publication or changed second source prevents the second setter");
        const auto count=calls.count;owned=true;calls.fault=0;
        check(!pair.publish(read,calls,[&]{return owned;},[](std::size_t i){return descriptors[i];},
              base,view,2,change).attempted() && calls.count==count,
              "recovered ownership never silently retries or rolls back an indeterminate pair");
    }
    for(unsigned fault=0;fault<15;++fault) {
        auto m=fixture();bool owned=fault!=0;Calls calls{m,owned};NativeBoolPairCommit pair;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        std::array<NativeBoolChange,2> change{{{guids[0],false,true},{guids[1],false,true}}};
        if(fault==1)calls.bound_value=false;
        if(fault==2)change[1].guid=change[0].guid;
        if(fault==4)m.put(descriptors[1]+a::key,std::uint32_t{0x01005000});
        if(fault==5)m.put(view+n::view_pages,std::uintptr_t{});
        if(fault==6)m.put(descriptors[1]-c::asset_guid_prefix,NativePropertyGuid{});
        if(fault==7)m.put(descriptors[1]+a::key,std::uint32_t{0x02006000});
        if(fault==8)change[1].source=true;
        if(fault==9){change[0].target=false;change[1].target=false;}
        if(fault==10)m.put(base+a::bool_secondary+a::bool_setter_slot,base+a::bool_setter+1);
        if(fault==11)m.put(descriptors[1]+a::key,std::uint32_t{0x017ff000});
        if(fault==12)m.put(page+6,std::uint8_t{2});
        if(fault==13) {
            m.put(descriptors[1]+a::key,std::uint32_t{0x01005001});
            m.put(view+n::view_pages+sizeof(std::uintptr_t),page);
        }
        const auto r=pair.publish(read,calls,[&]{return owned;},
            [&](std::size_t i){return descriptors[fault==3?0:i];},base,view,fault==14?0u:1u,change);
        check(!r.prepared && !r.attempted() && !r.complete && calls.count==0 && pair.available(),
              "preflight rejects an unsupported pair before either native write");
        if(fault!=14) {
            owned=true;calls.bound_value=true;
            check(!pair.publish(read,calls,[&]{return owned;},[](std::size_t i){return descriptors[i];},
                  base,view,1,change).attempted() && !calls.count,
                  "preflight failure consumes the original serial even if ownership returns");
        }
    }
    // A retained property is authenticated before and after the real setter.
    // It cannot be synthesized as another successful native publication.
    for(unsigned retained=0;retained<2;++retained)for(bool source:{false,true})
        for(bool invariant:{false,true}) {
        const unsigned changed=1-retained;
        auto m=fixture(retained?source:invariant,retained?invariant:source);
        bool owned=true;Calls calls{m,owned};NativeBoolPairCommit pair;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        for(unsigned serial=1;serial<=8;++serial) {
            std::array<NativeBoolChange,2> change{};
            change[retained]={guids[retained],invariant,invariant};
            change[changed]={guids[changed],source,!source};
            const auto r=pair.publish(read,calls,[&]{return owned;},[](std::size_t i){return descriptors[i];},base,view,serial,change);
            check(r.complete && !r.quarantined && r.retained[retained] && !r.retained[changed] &&
                  r.target_verified[0] && r.target_verified[1],"one setter and one retained invariant establish distinct postconditions");
            check(calls.count==serial && r.properties[changed].published &&
                  !r.properties[retained].attempted && !r.properties[retained].published,
                  "retained invariant never invokes a setter or fabricates a publication receipt");
            check(!pair.publish(read,calls,[&]{return owned;},[](std::size_t i){return descriptors[i];},base,view,serial,change).attempted() &&
                  calls.count==serial,"duplicate request cannot repeat the single setter");
            source=!source;
        }
    }
    for(unsigned retained=0;retained<2;++retained)for(unsigned fault=0;fault<5;++fault) {
        auto m=fixture();bool owned=true;NativeBoolPairCommit pair;
        struct GuardCalls:Calls {
            unsigned retained{},guard_fault{};
            std::uintptr_t publish(std::uintptr_t secondary,std::uintptr_t local,bool target) {
                const auto cell=Calls::publish(secondary,local,target);
                if(guard_fault==0)memory.put(page+5+retained,std::uint8_t{1});
                if(guard_fault==1)memory.put(descriptors[retained]+a::key,std::uint32_t{0x01007000});
                if(guard_fault==2)memory.put(page+a::occupied,std::uint32_t{1u<<(6-retained)});
                if(guard_fault==3)owned=false;
                return guard_fault==4?parent:cell;
            }
        } calls{{m,owned}};
        calls.retained=retained;calls.guard_fault=fault;
        std::array<NativeBoolChange,2> change{{{guids[0],false,true},{guids[1],false,true}}};
        change[retained].target=false;
        const auto r=pair.publish([&](auto at,auto& value){return m.read(at,value);},calls,[&]{return owned;},
            [](std::size_t i){return descriptors[i];},base,view,1,change);
        check(r.attempted() && calls.count==1 && !r.complete && r.quarantined && !pair.available(),
              "changed or unreadable retained invariant after the setter quarantines without a compensating write");
    }
    // A preceding native operation may already have supplied both values.
    // Retention uses the real cell/occupancy/owner checks and never calls publish.
    for(bool first:{false,true})for(bool second:{false,true}) {
        auto m=fixture(first,second);bool owned=true;Calls calls{m,owned};NativeBoolPairCommit pair;
        const std::array<NativeBoolChange,2> values{{{guids[0],first,first},{guids[1],second,second}}};
        for(unsigned serial=1;serial<=8;++serial) {
            const auto r=pair.retain([&](auto at,auto& value){return m.read(at,value);},calls,
                [&]{return owned;},[](std::size_t i){return descriptors[i];},base,view,serial,values);
            check(r.prepared && r.complete && r.owner_current && !r.quarantined &&
                  r.retained[0] && r.retained[1] && r.target_verified[0] && r.target_verified[1],
                  "explicit retention authenticates both occupied targets for each polarity");
            check(!r.attempted() && !r.properties[0].published && !r.properties[1].published && !calls.count,
                  "read-only retention never manufactures a native setter receipt");
            check(!pair.retain([&](auto at,auto& value){return m.read(at,value);},calls,
                [&]{return owned;},[](std::size_t i){return descriptors[i];},base,view,serial,values).complete,
                  "retention consumes the original request serial");
        }
    }
    for(unsigned fault=0;fault<11;++fault) {
        auto m=fixture();bool owned=fault!=0;Calls calls{m,owned};NativeBoolPairCommit pair;
        std::array<NativeBoolChange,2> values{{{guids[0],false,false},{guids[1],false,false}}};
        if(fault==1)values[0].target=true;
        if(fault==2)values[1].guid=values[0].guid;
        if(fault==3)m.put(view+n::view_pages,std::uintptr_t{});
        if(fault==4)m.put(page+a::occupied,std::uint32_t{1u<<5});
        if(fault==5)m.put(page+6,std::uint8_t{1});
        if(fault==6)m.put(descriptors[1]+a::key,std::uint32_t{0x01005000});
        if(fault==7)calls.bound_value=false;
        const auto r=pair.retain([&](auto at,auto& value){return m.read(at,value);},calls,
            [&]{return owned;},[&](std::size_t i) {
                if(i==1) {
                    if(fault==8)owned=false;
                    if(fault==9)m.put(page+5,std::uint8_t{1});
                    if(fault==10)m.put(descriptors[0]+a::key,std::uint32_t{0x01007000});
                }
                return descriptors[i];
            },base,view,1,values);
        check(!r.complete && !r.attempted() && !calls.count,
              "unowned, inherited, changed or aliased retention cannot establish a target");
        check(!pair.retain([&](auto at,auto& value){return m.read(at,value);},calls,
            []{return true;},[](std::size_t i){return descriptors[i];},base,view,1,values).complete,
              "retention refusal cannot replay a consumed serial");
    }
    return checks;
}
}
