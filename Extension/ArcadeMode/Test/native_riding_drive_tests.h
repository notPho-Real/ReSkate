#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_riding_drives.h"

namespace dingosdk::arcade_mode::native_riding_drive_test {
namespace a=game::build::v20260929::riding_drives;
namespace d=game::build::v20260929::body_drive;
namespace r=game::build::v20260929::rigid_bodies;
namespace p=game::build::v20260929::physics_bodies;
using Memory=native_actor_execution_test::Memory;
using Handle=NativeRidingDrives::Handle;
constexpr std::uintptr_t base=0x140000000,core=0x21000000,world=0x22000000,state=0x23000000;
constexpr std::uintptr_t joint_gen=0x24000000,body_gen=0x25000000,allocated=0x26000000;
constexpr std::uintptr_t enabled=0x27000000,endpoints=0x28000000,retiring=0x29000000;
inline Memory fixture(unsigned mask=31) {
    Memory m;
    for(const auto& pin:a::contracts)m.put(base+pin.rva,pin.bytes);
    m.put(base+d::joint_valid.rva,d::joint_valid.bytes);
    m.put(core+a::bodies_ready,std::uint8_t{1});
    m.put(core+a::controller+a::owner,core);m.put(core+a::controller+a::world,world);
    m.put(world+p::store_offset,state);m.put(world+d::joint_capacity,std::uint32_t{8});
    m.put(state+r::body_capacity,std::uint32_t{32});m.put(world+a::generations,joint_gen);
    m.put(world+r::world_body_generations,body_gen);m.put(state+r::allocated_bits,allocated);
    m.put(world+d::body_retirement_bits,retiring);m.put(retiring+1,std::uint8_t{0});m.put(retiring+2,std::uint8_t{0});
    m.put(state+a::enabled,enabled);m.put(state+a::endpoints,endpoints);
    m.put(enabled,static_cast<std::uint8_t>(mask));m.put(allocated+1,std::uint8_t{0x7c});
    m.put(allocated+2,std::uint8_t{0x10});m.put(body_gen+20*4,std::uint32_t{71});
    m.put(core+a::controller+a::anchor,Handle{world,20,71});
    for(unsigned i=0;i<5;++i) {
        m.put(core+a::controller+a::joints[i],Handle{world,i,41+i});
        m.put(core+a::driven[i],Handle{world,10+i,51+i});
        m.put(joint_gen+i*4,41+i);m.put(body_gen+(10+i)*4,51+i);
        const auto packed=i+(i&~3u);
        m.put(endpoints+packed*4,10+i);m.put(endpoints+(packed+4)*4,std::uint32_t{20});
    }
    return m;
}
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool ok){++checks;if(!ok)std::abort();};
    for(unsigned mask=0;mask<32;++mask) {
        auto m=fixture(mask);auto read=[&](auto at,auto& out){return m.read(at,out);};
        NativeRidingDriveReader binding;
        check(!binding.observe(read,[]{return true;},base,core));
        check(binding.bind(read,base));
        const auto result=binding.observe(read,[]{return true;},base,core);
        check(result && result->anchor==Handle{world,20,71});
        for(unsigned i=0;i<5;++i)
            check(result->joints[i].enabled==static_cast<bool>(mask&(1u<<i)) &&
                  result->joints[i].driven==Handle{world,10+i,51+i});
    }
    for(const auto& pin:a::contracts) {
        auto m=fixture();m.put(base+pin.rva,std::uint8_t{0});
        auto read=[&](auto at,auto& out){return m.read(at,out);};NativeRidingDriveReader binding;
        check(!binding.bind(read,base));m.put(base+pin.rva,pin.bytes);
        check(!binding.bind(read,base)); // Failed image authentication cannot retry.
    }
    for(unsigned fault=0;fault<31;++fault) {
        auto m=fixture();auto read=[&](auto at,auto& out){return m.read(at,out);};
        NativeRidingDriveReader binding;check(binding.bind(read,base));
        if(fault==0)m.put(core+a::controller,world);
        if(fault==1)m.put(core+a::controller+a::world,std::uintptr_t{0});
        if(fault==2)m.put(world+p::store_offset,std::uintptr_t{1});
        if(fault==3)m.put(world+d::joint_capacity,std::uint32_t{0});
        if(fault==4)m.put(world+d::joint_capacity,std::uint32_t{4});
        if(fault==5)m.put(state+r::body_capacity,std::uint32_t{20});
        if(fault==6)m.put(joint_gen,std::uint32_t{40});
        if(fault==7)m.put(body_gen+20*4,std::uint32_t{70});
        if(fault==8)m.put(body_gen+10*4,std::uint32_t{50});
        if(fault==9)m.put(allocated+2,std::uint8_t{0});
        if(fault==10)m.put(allocated+1,std::uint8_t{0});
        if(fault==11)m.put(endpoints,std::uint32_t{11});
        if(fault==12)m.put(endpoints+4*4,std::uint32_t{19});
        if(fault==13)m.put(core+a::controller+a::joints[0],Handle{core,0,41});
        if(fault==14)m.put(core+a::driven[0],Handle{core,10,51});
        if(fault==15)m.put(core+a::controller+a::anchor,Handle{world,10,51});
        if(fault==16)m.put(core+a::controller+a::joints[1],Handle{world,0,41});
        if(fault==17)m.put(core+a::driven[1],Handle{world,10,51});
        if(fault==18)m.put(state+a::endpoints,std::uintptr_t{0});
        if(fault==19)m.put(world+d::joint_capacity,std::uint32_t{0xffffffffu});
        if(fault==20)m.put(state+r::body_capacity,std::uint32_t{0xffffffffu});
        if(fault==21)m.put(core+a::bodies_ready,std::uint8_t{0});
        if(fault==22)m.put(core+a::bodies_ready,std::uint8_t{2});
        if(fault>=23 && fault<28)m.put(retiring+1,static_cast<std::uint8_t>(1u<<(fault-23+2)));
        if(fault==28)m.put(retiring+2,std::uint8_t{0x10});
        if(fault==29)m.put(world+d::body_retirement_bits,std::uintptr_t{0});
        if(fault==30)m.put(world+d::body_retirement_bits,std::uintptr_t{0x2a000000});
        check(!binding.observe(read,[]{return true;},base,core));
    }
    auto m=fixture();auto read=[&](auto at,auto& out){return m.read(at,out);};
    NativeRidingDriveReader binding;check(binding.bind(read,base));
    m.put(endpoints,std::uint32_t{20});m.put(endpoints+4*4,std::uint32_t{10});
    auto reverse=binding.observe(read,[]{return true;},base,core);
    check(reverse && !reverse->joints[0].driven_first); // Preserve actual native endpoint order.
    check(!binding.observe(read,[]{return false;},base,core));
    check(!binding.observe(read,[]{return true;},base+1,core));
    for(unsigned fault=0;fault<11;++fault) {
        m=fixture();unsigned snapshots{};
        auto changing=[&](auto at,auto& out) {
            if(at==core+a::controller && ++snapshots==2) {
                if(fault==0)m.put(enabled,std::uint8_t{30});
                if(fault==1)m.put(world+a::generations,body_gen);
                if(fault==2)m.put(core+a::controller+a::anchor,Handle{world,20,72});
                if(fault==3)m.put(state+a::endpoints,std::uintptr_t{0});
                if(fault==4)m.put(core+a::controller+a::joints[4],Handle{world,4,46});
                if(fault==5)m.put(allocated+1,std::uint8_t{0});
                if(fault==6)m.put(core+a::controller+a::world,core);
                if(fault==7)m.put(core+a::controller,world);
                if(fault==8)m.put(core+a::bodies_ready,std::uint8_t{0});
                if(fault==9)m.put(retiring+2,std::uint8_t{0x10});
                if(fault==10)m.put(world+d::body_retirement_bits,std::uintptr_t{0});
            }
            return m.read(at,out);
        };
        check(!binding.observe(changing,[]{return true;},base,core));
    }
    m=fixture();unsigned owner_reads{},late_reads{};bool current=true;
    auto guarded=[&](auto at,auto& out){if(!current)++late_reads;return m.read(at,out);};
    check(!binding.observe(guarded,[&]{if(++owner_reads==5)current=false;return current;},base,core));
    check(late_reads==0);
    return checks;
}
}
