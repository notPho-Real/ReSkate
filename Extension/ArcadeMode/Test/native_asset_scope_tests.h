#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_asset_scope.h"
#include <future>
#include <mutex>
#include <thread>
#include <vector>

namespace dingosdk::arcade_mode::native_asset_scope_test {
inline unsigned run() {
    using native_actor_execution_test::Memory;
    namespace a=game::build::v20260929::native_asset_scope;
    constexpr std::uintptr_t base=0x140000000,owner=0x30000000,registry=0x40000000;
    unsigned checks{};
    const auto check=[&](bool value,const char* text) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL asset scope: %s\\n",text);std::exit(1);}
    };
    struct Locks {
        std::recursive_mutex resources,roots;
        std::vector<std::uintptr_t> entered,left;
        bool try_enter(std::uintptr_t at) {
            auto& mutex=at==base+a::resource_lock?resources:roots;
            if(!mutex.try_lock())return false;
            entered.push_back(at);return true;
        }
        void leave(std::uintptr_t at) {
            left.push_back(at);(at==base+a::resource_lock?resources:roots).unlock();
        }
    };
    const auto seed=[&] {
        Memory m;
        m.put(base+a::resource_guard,a::resource_guard_prefix);
        m.put(base+a::root_guard,a::root_guard_prefix);
        m.put(base+a::prepare_guard_call,a::prepare_guard_call_prefix);
        m.put(base+a::release_guard_call,a::release_guard_call_prefix);
        m.put(base+a::roots+6*sizeof(std::uintptr_t),owner);
        m.put(owner+a::owner_id,std::uint16_t{6});
        m.put(owner+a::owner_registry,registry);return m;
    };
    for(unsigned fault=0;fault<10;++fault) {
        auto m=seed();auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativeAssetScopeBinding binding;
        check(binding.bind(read,base),"supported lifetime barriers bind");
        if(fault==1)m.put(owner+a::owner_id,std::uint16_t{7});
        if(fault==2)m.put(owner+a::owner_registry,std::uintptr_t{});
        if(fault==3)m.put(base+a::roots+6*sizeof(std::uintptr_t),std::uintptr_t{});
        if(fault==4)m.put(owner+a::owner_registry,registry+1);
        if(fault==5)m.put(base+a::resource_guard,std::uint8_t{0});
        if(fault==5)check(!binding.bind(read,base),"changed native barrier invalidates binding");
        Locks locks;unsigned current_reads{};
        {
            const auto compartment=static_cast<std::uint16_t>(fault==6?1507:6);
            NativeAssetScope scope(locks,read,[&]{return ++current_reads!=(fault==7?1u:fault==8?2u:0u);},
                                   binding,fault==9?base+1:base,compartment);
            check(scope.acquired()==(fault==0),"only the exact live compartment can be borrowed");
            if(scope.acquired())check(scope.owner()==owner && scope.registry()==registry,
                                      "lease retains explicit registry ownership, not view attribution");
            else check(locks.entered.size()==locks.left.size(),"failed acquisition releases immediately");
        }
        check(locks.entered.size()==locks.left.size(),"all successful lock entries are paired");
        if(locks.left.size()==2)check(locks.left[0]==base+a::root_lock && locks.left[1]==base+a::resource_lock,
                                    "native locks release in reverse acquisition order");
    }
    for(auto rva:{a::resource_guard,a::root_guard,a::prepare_guard_call,a::release_guard_call}) {
        auto m=seed();m.put(base+rva,std::uint8_t{0});
        NativeAssetScopeBinding binding;
        check(!binding.bind([&](auto at,auto& value){return m.read(at,value);},base),"every native barrier is byte authenticated");
    }
    for(bool root_busy:{false,true}) {
        auto m=seed();NativeAssetScopeBinding binding;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        check(binding.bind(read,base),"busy fixture binds");
        Locks locks;std::promise<void> acquired,release;auto done=release.get_future();
        std::thread native([&] {
            std::unique_lock lock(root_busy?locks.roots:locks.resources);
            acquired.set_value();done.wait();
        });
        acquired.get_future().wait();
        {
            NativeAssetScope scope(locks,read,[]{return true;},binding,base,6);
            check(!scope.acquired(),"an already running native unload refuses sampling without waiting");
            check(locks.entered.size()==locks.left.size(),"busy second barrier releases the first immediately");
        }
        release.set_value();native.join();
    }
    {
        auto m=seed();auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativeAssetScopeBinding binding;check(binding.bind(read,base),"teardown fixture binds");
        Locks locks;std::thread teardown;std::promise<void> started,finished;
        auto done=finished.get_future();
        {
            NativeAssetScope scope(locks,read,[]{return true;},binding,base,6);
            check(scope.acquired(),"native job owns resources through synchronous submission");
            teardown=std::thread([&] {
                started.set_value();
                std::lock_guard resource(locks.resources);std::lock_guard root(locks.roots);
                finished.set_value();
            });
            started.get_future().wait();
            check(done.wait_for(std::chrono::milliseconds(10))==std::future_status::timeout,
                  "queued native teardown cannot release a borrowed clip");
        }
        teardown.join();
        check(done.wait_for(std::chrono::milliseconds(0))==std::future_status::ready,
              "controller retirement releases native teardown without changing compartment state");
    }
    check(a::clip_owner(5,1) && a::clip_owner(5,5) && a::clip_owner(6,6) &&
          !a::clip_owner(5,6) && !a::clip_owner(6,1) && !a::clip_owner(6,7),
          "explicit sublevel lookup cannot silently borrow a different compartment");
    return checks;
}
}
