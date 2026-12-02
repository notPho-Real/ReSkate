#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_pose_trajectory_observation.h"

namespace dingosdk::arcade_mode::native_pose_trajectory_observation_test {
using namespace native_actor_execution_test;
namespace p=game::build::v20260929::native_pose;
inline constexpr std::uintptr_t layout=0x39000000,data=pose+0x40;
inline Memory seed() {
    Memory m;
    m.put(pose+p::pose_definition,definition);
    m.put(pose+p::pose_layout,layout);
    m.put(pose+p::pose_data_relative,std::uint16_t{0x40});
    m.put(definition,base+p::trajectory_definition_type);
    m.put(base+p::trajectory_definition_type+p::definition_layout_slot,base+p::definition_layout_get);
    m.put(base+p::definition_layout_get,p::definition_layout_get_prefix);
    m.put(definition+p::definition_layout,layout);
    m.put(definition+p::trajectory_descriptor_fields[0],std::array<std::int32_t,5>{1,0,128,3,3});
    m.put(layout,std::array<std::int32_t,8>{-1,8,512,16,352,64,0,0});
    m.put(data,std::uint32_t{9});
    constexpr std::array names{"AITrajectory.t","AITrajectory.q","AITrajectory.LandingY"};
    for(unsigned i=0;i<3;++i) {
        const auto entry=layout+p::layout_entries+(i+4)*p::layout_entry_size;
        m.put(entry+p::layout_entry_bytes,std::uint32_t{i==2?4u:16u});
        m.put(entry+p::layout_entry_offset,std::uint32_t{128+16*i});
        m.put(entry+p::layout_entry_name,std::uint32_t{1+15*i});
        m.put(entry+p::layout_entry_count,std::uint16_t{1});
        for(unsigned j=0;j<std::strlen(names[i])+1;++j)m.put(layout+352+1+15*i+j,names[i][j]);
        m.put(data+p::pose_activity+3+i,std::uint8_t{static_cast<unsigned char>(i==1?0:255)});
        m.put(data+128+16*i,std::array<float,4>{0,0,0,1});
    }
    return m;
}
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool ok,const char* why) {
        ++checks;if(!ok){std::fprintf(stderr,"FAIL trajectory observation: %s\n",why);std::exit(1);}
    };
    NativePoseSource source;source.pose=pose;source.definition=definition;
    for(unsigned fault=0;fault<25;++fault) {
        auto m=seed();
        const auto entry=layout+p::layout_entries+5*p::layout_entry_size;
        if(fault==1)m.put(pose+p::pose_definition,foreign);
        if(fault==2)m.put(definition,base+p::trajectory_definition_type+8);
        if(fault==3)m.put(base+p::trajectory_definition_type+p::definition_layout_slot,base+p::definition_layout_get+1);
        if(fault==4)m.put(pose+p::pose_data_relative,std::uint16_t{0});
        if(fault==5)m.put(layout,std::int32_t{-2});
        if(fault==6)m.put(layout+4,std::int32_t{4096});
        if(fault==7)m.put(layout+8,std::int32_t{1048577});
        if(fault==8)m.put(layout+16,std::int32_t{351});
        if(fault==9)m.put(layout+20,std::int32_t{65537});
        if(fault==10)m.put(data,std::uint32_t{8});
        if(fault==11)m.put(definition+p::trajectory_descriptor_fields[0]+12,std::int32_t{4094});
        if(fault==12)m.put(definition+p::trajectory_descriptor_fields[0]+16,std::int32_t{2});
        if(fault==13)m.put(entry+p::layout_entry_bytes,std::uint32_t{4});
        if(fault==14)m.put(entry+p::layout_entry_count,std::uint16_t{2});
        if(fault==15)m.put(entry+p::layout_entry_offset,std::uint32_t{16});
        if(fault==16)m.put(entry+p::layout_entry_offset,std::uint32_t{500});
        if(fault==17)m.put(entry+p::layout_entry_name,std::uint32_t{64});
        if(fault==18)m.put(layout+352+16,'X');
        if(fault==19)m.put(data+144,std::numeric_limits<float>::quiet_NaN());
        if(fault==20)m.bytes.erase(data+144);
        if(fault==23)m.put(pose+p::pose_layout,foreign);
        if(fault==24)m.put(pose+p::pose_layout,std::uint64_t{0x2000000000000000ULL|layout});
        const auto before=m.bytes;unsigned reads{};
        const auto read=[&](auto at,auto& value) {
            if(fault==21 && at==data+144 && ++reads==2)m.put(data+144,1.f);
            if(fault==22 && at==definition+p::definition_layout && ++reads==2)m.put(at,foreign);
            return m.read(at,value);
        };
        NativePoseTrajectoryReadStage stage{};
        const auto result=read_native_pose_trajectory_observation(read,base,source,&stage);
        check(result.has_value()==(fault==0),"malformed, foreign or changing pose remains unavailable");
        check((stage==NativePoseTrajectoryReadStage::complete)==result.has_value(),
              "refusal stage never claims a complete observation");
        if(fault<21)check(m.bytes==before,"observation never edits native data");
        if(result)check(result->channels[1].activity==0 && result->channels[1].value[3]==1 &&
                        result->channels[2].activity==255,"inactive values stay explicitly distinct from active channels");
    }
    auto m=seed();
    m.put(pose+p::pose_layout,std::uint64_t{0x1000000000000000ULL|(layout-(pose+p::pose_layout))});
    check(read_native_pose_trajectory_observation([&](auto at,auto& out){return m.read(at,out);},base,source).has_value(),
          "native field-relative layout encoding retains the same definition");
    auto relocated=seed();
    constexpr std::uintptr_t later_pose=0x40000000;
    for(const auto& [at,value]:m.bytes)
        if(at>=pose && at<pose+512)relocated.bytes[later_pose+(at-pose)]=value;
    relocated.put(later_pose+p::pose_layout,std::uint64_t{0x1000000000000000ULL|
        ((layout-(later_pose+p::pose_layout))&0x0fffffffffffffffULL)});
    auto later_source=source;later_source.pose=later_pose;
    check(read_native_pose_trajectory_observation([&](auto at,auto& out){return relocated.read(at,out);},base,later_source).has_value(),
          "negative field-relative layout displacement is sign extended");
    for(std::size_t i=0;i<p::definition_layout_get_prefix.size();++i) {
        m.bytes[base+p::definition_layout_get+i]^=1;
        check(!read_native_pose_trajectory_observation([&](auto at,auto& out){return m.read(at,out);},base,source),
              "changed getter bytes refuse");
        m.bytes[base+p::definition_layout_get+i]^=1;
    }
    auto old_order=seed();old_order.put(layout+352+1+13,'s');
    check(!read_native_pose_trajectory_observation([&](auto at,auto& value){return old_order.read(at,value);},base,source),
          "invented scale channel is not accepted as the native trajectory set");
    auto scalar=seed();
    for(unsigned i=4;i<16;++i)scalar.bytes.erase(data+160+i);
    const auto exact=read_native_pose_trajectory_observation([&](auto at,auto& value){return scalar.read(at,value);},base,source);
    check(exact && exact->channels[2].components==1 && exact->channels[2].value[1]==0 &&
          exact->channels[0].components==4,"LandingY reads only its scalar bytes and never adjoining pose data");
    return checks;
}
}
