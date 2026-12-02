#pragma once
#include "native_clip_mapping_tests.h"

namespace dingosdk::arcade_mode::native_clip_parent_activity_test {
using namespace native_clip_mapping_test;
inline constexpr std::uintptr_t authored_map=0x58000000;
inline void activity(Memory& m,std::uintptr_t at,bool defaults) {
    mapping(m,at);m.put(at+0x80,std::uint32_t{32});
    for(unsigned i=0;i<32;++i)m.put(at+0x90+i,std::uint8_t(defaults || i==7 || i==9?0xff:0));
}
inline void seed_activity(Memory& m) {
    for(const auto& pin:game::build::v20260929::pose_parent_frame::activity_contracts)m.put(base+pin.rva,pin.bytes);
}
struct Calls:MapCalls {
    unsigned default_builds{},authored_releases{},writes{};
    explicit Calls(Memory& memory):MapCalls{memory} {}
    bool build_defaults(const std::array<std::uintptr_t,2>& pair,std::uintptr_t res,
                        std::uintptr_t map,bool delta,std::uintptr_t& out) {
        ++default_builds;valid&=pair==std::array<std::uintptr_t,2>{provider,definition} &&
            res==resource && map==resource_mapping && delta==expected_delta;
        native_clip_parent_activity_test::activity(m,new_map,true);out=new_map;return true;
    }
    bool build(const std::array<std::uintptr_t,2>& pair,std::uintptr_t res,
               std::uintptr_t map,bool delta,std::uintptr_t& out) {
        ++builds;valid&=pair==std::array<std::uintptr_t,2>{provider,definition} &&
            res==resource && map==resource_mapping && delta==expected_delta;
        native_clip_parent_activity_test::activity(m,authored_map,false);out=authored_map;
        if(fault==1)out=0;
        if(fault==2)out=new_map;
        if(fault==3)out=old_map;
        if(fault==4)m.put(authored_map+a::mapping_cache_owner,foreign);
        if(fault==5)m.put(authored_map+a::mapping_references,std::int32_t{2});
        if(fault==6)m.put(authored_map,foreign);
        if(fault==7)m.put(authored_map+0x90+8,std::uint8_t{0xff});
        if(fault==8)m.put(new_map+0x90+8,std::uint8_t{0});
        if(fault==9)m.put(authored_map+0x80,std::uint32_t{31});
        if(fault==10)m.put(actor+a::references,std::int32_t{2});
        return fault!=11;
    }
    bool activity(std::uintptr_t at,std::uint8_t value) {
        ++writes;if(fault==12 && writes==2)return false;
        if(at<new_map+0x90 || at>=new_map+0xb0) {valid=false;return false;}
        m.put(at,value);return true;
    }
    void release(std::uintptr_t value) {
        if(value==authored_map)++authored_releases;
        else MapCalls::release(value);
    }
};
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool value,const char* why) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL parent activity: %s\n",why);std::exit(1);}
    };
    for(bool extended:{false,true})for(bool delta:{false,true})for(unsigned fault=0;fault<=12;++fault) {
        auto m=clip_fixture(extended);seed(m,delta);seed_activity(m);
        auto read=[&](auto at,auto& out){return m.read(at,out);};
        native_actor_execution_test::Calls actor_calls{m};Calls calls(m);calls.fault=fault;calls.expected_delta=delta;
        NativeActorExecution execution;
        check(execution.create(read,actor_calls,base,asset,context,view),"owned native clip created");
        const bool applied=execution.use_authored_clip_channels(read,calls,8);
        if(applied!=(fault==0) || !calls.valid || calls.default_builds!=1 || calls.builds!=1)
            std::fprintf(stderr,"parent activity case: extended=%u delta=%u fault=%u applied=%u valid=%u defaults=%u authored=%u writes=%u\n",
                unsigned(extended),unsigned(delta),fault,unsigned(applied),unsigned(calls.valid),calls.default_builds,calls.builds,calls.writes);
        check(applied==(fault==0) && calls.valid && calls.default_builds==1 && calls.builds==1,
              "selective native construction outcome");
        check(!execution.use_authored_clip_channels(read,calls,8) && calls.default_builds==1,
              "one parent initialization attempt per clip");
        const bool quarantine=fault>=2 && fault<=6;
        if(!fault) {
            for(unsigned i=0;i<32;++i) {
                std::uint8_t value{},source{};
                check(m.read(new_map+0x90+i,value) && value==(i==7 || i==8 || i==9?0xff:0),
                      "only authored channels and native parent default remain active");
                check(m.read(authored_map+0x90+i,source) && source==(i==7 || i==9?0xff:0),
                      "native authored source is unchanged");
            }
        }
        check(calls.old_releases==(!fault?1u:0u),"constructor mapping transfers only after complete profile validation");
        check(calls.new_releases==(!fault || quarantine?0u:1u),"known unpublished defaults release after refusal");
        check(calls.authored_releases==(fault==1 || quarantine?0u:1u),"authored template releases exactly once when owned");
        execution.stop();check(execution.release_reference(read,actor_calls),"known clip ownership retires");
        check(execution.reusable()==!quarantine,"aliased or foreign native mappings prevent reuse");
    }
    for(unsigned fault=0;fault<15;++fault) {
        auto m=clip_fixture();seed(m,false);seed_activity(m);activity(m,new_map,true);activity(m,authored_map,false);
        auto read=[&](auto at,auto& out){return m.read(at,out);};
        unsigned writes{};bool current=true;
        if(fault==0)current=false;
        if(fault==1)m.put(new_map+a::mapping_references,std::int32_t{2});
        if(fault==2)m.put(authored_map+a::mapping_cache_owner,foreign);
        if(fault==3)m.put(new_map+a::mapping_size,std::uint32_t{0x20});
        if(fault==4)m.put(new_map+a::mapping_activity_offset,std::uint32_t{0x101});
        if(fault==5)m.put(new_map+a::mapping_activity_size,std::uint32_t{0x200});
        if(fault==6)m.put(new_map+0x80,std::uint32_t{0});
        if(fault==7)m.put(new_map+0x80,std::uint32_t{16385});
        if(fault==8)m.put(new_map+0x80,std::uint32_t{49});
        if(fault==9)m.put(new_map+0x90,std::uint8_t{1});
        if(fault==10)m.put(authored_map+0x90,std::uint8_t{1});
        if(fault==11)m.put(new_map+0x90+7,std::uint8_t{0});
        if(fault==12)m.put(base+game::build::v20260929::pose_parent_frame::activity_contracts[0].rva,std::uint8_t{0});
        const auto destination=fault==13?authored_map:new_map;
        check(!select_native_clip_parent_activity(read,[&](auto at,auto value){++writes;m.put(at,value);return true;},
                  [&]{return current;},base,destination,authored_map,fault==14?32u:8u) && !writes,
              "invalid ownership, layout, bytes or index is rejected before writing");
    }
    std::printf("parent activity: %u checks passed\n",checks);return checks;
}
}
