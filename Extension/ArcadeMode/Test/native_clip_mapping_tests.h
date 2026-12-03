#pragma once
#include "native_actor_execution_tests.h"

namespace dingosdk::arcade_mode::native_clip_mapping_test {
using namespace native_actor_execution_test;
inline constexpr std::uintptr_t data=0x51000000,resource=0x52000000,
    resource_mapping=0x53000000,old_map=0x56000000,new_map=0x57000000;
inline void mapping(Memory& m,std::uintptr_t at,bool cached=false) {
    m.put(at,base+a::clip_mapping_type);m.put(at+a::mapping_references,std::int32_t{1});
    m.put(at+a::mapping_cache_owner,cached?foreign:std::uintptr_t{});
    m.put(at+a::mapping_size,std::uint32_t{0x100});
    m.put(at+a::mapping_activity_offset,std::uint32_t{0x80});
    m.put(at+a::mapping_activity_size,std::uint32_t{0x40});
}
inline void seed(Memory& m,bool delta) {
    m.put(base+a::clip_construct,a::clip_construct_prefix);
    m.put(base+a::clip_mapping_build,a::clip_mapping_build_prefix);
    m.put(base+a::clip_mapping_uncached,a::clip_mapping_uncached_prefix);
    m.put(base+a::clip_mapping_destroy,a::clip_mapping_destroy_prefix);
    m.put(base+a::clip_mapping_dispose,a::clip_mapping_dispose_prefix);
    m.put(base+a::clip_mapping_type,base+a::clip_mapping_destroy);
    m.put(base+a::clip_mapping_type+sizeof(std::uintptr_t),base+a::clip_mapping_dispose);
    m.put(actor+a::clip_mapping_slot,old_map);
    m.put(asset+a::clip_primary_data,data|4);
    m.put(data+a::clip_data_resource,resource|4);
    m.put(data+a::clip_data_mapping,resource_mapping|4);
    m.put(data+a::clip_data_flags,std::uint8_t(delta?0x81:0x80));
    mapping(m,old_map,true);
}
struct MapCalls {
    Memory& m;
    unsigned builds{},exchanges{},old_releases{},new_releases{},fault{};
    bool expected_delta{},valid{true},available{true};
    bool bound(std::uintptr_t image) const {return available && image==base;}
    bool build(const std::array<std::uintptr_t,2>& pair,std::uintptr_t res,
               std::uintptr_t map,bool delta,std::uintptr_t& out) {
        ++builds;valid&=pair==std::array<std::uintptr_t,2>{provider,definition} &&
            res==resource && map==resource_mapping && delta==expected_delta;
        mapping(m,new_map);out=new_map;
        m.put(new_map+0x80,std::uint32_t{9});
        m.put(new_map+0x80+a::mapping_activity_header_size+4,std::uint8_t{});
        if(fault==12)m.put(new_map+0x80+a::mapping_activity_header_size+4,std::uint8_t{0xff});
        if(fault==13)m.put(new_map+0x80,std::uint32_t{4});
        if(fault==14)m.put(new_map+0x80,std::uint32_t{49});
        if(fault==1)out=0;
        if(fault==2)m.put(new_map,foreign);
        if(fault==3)m.put(new_map+a::mapping_cache_owner,foreign);
        if(fault==4)m.put(new_map+a::mapping_references,std::int32_t{2});
        if(fault==5)out=old_map;
        if(fault==6)m.put(data+a::clip_data_resource,foreign);
        if(fault==7)m.put(actor+a::references,std::int32_t{2});
        if(fault==8)m.put(actor+a::clip_mapping_slot,foreign);
        if(fault==9)m.put(new_map+a::mapping_activity_size,std::uint32_t{0x100});
        return fault!=10;
    }
    bool exchange(std::uintptr_t at,std::uintptr_t expected,std::uintptr_t replacement) {
        ++exchanges;std::uintptr_t actual{};
        valid&=at==actor && expected==old_map && replacement==new_map;
        if(fault==11 || !m.read(at+a::clip_mapping_slot,actual) || actual!=expected)return false;
        m.put(at+a::clip_mapping_slot,replacement);
        if(fault==15)m.put(new_map+0x80+a::mapping_activity_header_size+4,std::uint8_t{0xff});
        return true;
    }
    void release(std::uintptr_t value) {
        if(value==old_map)++old_releases;
        else if(value==new_map)++new_releases;
        else valid=false;
    }
};
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool value,const char* why) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL authored clip mapping: %s\n",why);std::exit(1);}
    };
    {
        auto m=clip_fixture();seed(m,false);
        auto read=[&](auto at,auto& out){return m.read(at,out);};
        NativeClipMappingFunctions calls;
        check(calls.bind(read,base),"exact native entries and disposal bind");
        for(auto address:{base+a::clip_construct,base+a::clip_mapping_build,
             base+a::clip_mapping_uncached,base+a::clip_mapping_destroy,base+a::clip_mapping_dispose,
             base+a::clip_mapping_type,base+a::clip_mapping_type+sizeof(std::uintptr_t)}) {
            auto broken=m;broken.put(address,std::uint8_t{0});
            check(!calls.bind([&](auto at,auto& out){return broken.read(at,out);},base) && !calls.bound(base),
                  "each altered code/table contract disables native mapping");
        }
    }
    for(bool extended:{false,true})for(bool delta:{false,true})for(unsigned fault=0;fault<=11;++fault) {
        auto m=clip_fixture(extended);seed(m,delta);
        auto read=[&](auto at,auto& out){return m.read(at,out);};
        native_actor_execution_test::Calls actor_calls{m};
        MapCalls map_calls{m};map_calls.fault=fault;map_calls.expected_delta=delta;
        NativeActorExecution execution;
        check(execution.create(read,actor_calls,base,asset,context,view),"owned clip constructed");
        const bool applied=execution.use_authored_clip_channels(read,map_calls);
        check(applied==(fault==0) && map_calls.builds==1 && map_calls.valid,"native mapping outcome");
        check(!execution.use_authored_clip_channels(read,map_calls) && map_calls.builds==1,"single pre-evaluation attempt");
        check(map_calls.old_releases==(fault==0?1u:0u),"old mapping released only after reference transfer");
        const bool quarantined=fault==2 || fault==3 || fault==4 || fault==5 || fault==9;
        const bool abandoned=fault==6 || fault==7 || fault==8 || fault==10 || fault==11;
        check(map_calls.new_releases==(abandoned?1u:0u),"known rejected result released once; unknown retained");
        if(applied) {
            const auto evaluated=execution.evaluate(read,actor_calls,evaluation,1.f,1);
            check(evaluated.has_value(),"successful transfer permits first native evaluation");
            check(!execution.use_authored_clip_channels(read,map_calls),"cannot rewrite after evaluation");
        } else check(!execution.evaluate(read,actor_calls,evaluation,1.f,1),"failed mapping cannot evaluate");
        // Reference count growth does not invalidate owned actor release.
        execution.stop();
        check(execution.release_reference(read,actor_calls),"known actor reference retires after failed mapping");
        check(execution.reusable()==!quarantined,"unknown mapping prevents sampler reuse");
    }
    for(unsigned fault=0;fault<10;++fault) {
        auto m=clip_fixture();seed(m,false);
        auto read=[&](auto at,auto& out){return m.read(at,out);};
        native_actor_execution_test::Calls actor_calls{m};MapCalls map_calls{m};NativeActorExecution execution;
        check(execution.create(read,actor_calls,base,asset,context,view),"negative fixture creates owned clip");
        if(fault==0)m.put(actor+a::references,std::int32_t{2});
        if(fault==1)m.put(old_map,foreign);
        if(fault==2)m.put(old_map+a::mapping_references,std::int32_t{0});
        if(fault==3)m.put(old_map+a::mapping_size,std::uint32_t{0x20});
        if(fault==4)m.put(old_map+a::mapping_activity_offset,std::uint32_t{0x200});
        if(fault==5)m.put(old_map+a::mapping_activity_size,std::uint32_t{0x200});
        if(fault==6)m.put(data+a::clip_data_resource,std::uintptr_t{4});
        if(fault==7)m.put(data+a::clip_data_mapping,std::uintptr_t{4});
        if(fault==8)map_calls.available=false;
        if(fault==9)check(execution.evaluate(read,actor_calls,evaluation,1.f,1).has_value(),"evaluation precedes denied rewrite");
        check(!execution.use_authored_clip_channels(read,map_calls) && !map_calls.builds && !map_calls.exchanges,
              "invalid ownership/layout/resource or prior evaluation never invokes builder");
    }
    for(unsigned fault=0;fault<7;++fault) {
        auto m=clip_fixture();seed(m,false);
        unsigned activity_reads{};
        auto read=[&](auto at,auto& out) {
            if(fault==5 && at==new_map+0x80+a::mapping_activity_header_size+4 && ++activity_reads==2)
                m.put(at,std::uint8_t{0xff});
            return m.read(at,out);
        };
        native_actor_execution_test::Calls actor_calls{m};MapCalls map_calls{m};NativeActorExecution execution;
        if(fault>=1 && fault<=4)map_calls.fault=11+fault;
        check(execution.create(read,actor_calls,base,asset,context,view),"inherited channel fixture creates owned actor");
        const bool applied=execution.use_authored_clip_channels(read,map_calls,
            fault==6?std::optional<std::uint32_t>{4}:std::nullopt,4);
        check(applied==(fault==0),"inherited channel requires observed stable zero native activity");
        check(map_calls.exchanges==((fault==0 || fault==4)?1u:0u),
              "active, out-of-range, changing and conflicting channels refuse publication");
        check(map_calls.builds==(fault==6?0u:1u),"conflicting parent policies never allocate a mapping");
        check(map_calls.new_releases==((fault>=1 && fault<=3) || fault==5?1u:0u),
              "pre-publication rejection releases only its exact private mapping");
        if(!applied)check(!execution.evaluate(read,actor_calls,evaluation,1.f,1),
                         "rejected activity cannot evaluate even after an observed exchange change");
        execution.stop();
        check(execution.release_reference(read,actor_calls) && execution.reusable(),
              "owned actor and mapping retire after inactive-channel refusal");
    }
    return checks;
}
}
