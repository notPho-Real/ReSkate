#pragma once
#include "Engine/Game/Skater/native_actor_observation.h"
#include <cstring>

namespace dingosdk {
struct NativeActorParameterValues {
    std::array<float,4> orientation{0,0,0,1};
    std::array<float,3> position{};
    float scale{1},start_tick{},facing{};
    bool mirrored{},orientation_valid{};
    bool valid() const noexcept {
        for(auto value:orientation)if(!std::isfinite(value))return false;
        for(auto value:position)if(!std::isfinite(value))return false;
        if(!std::isfinite(scale) || scale<=0 || !std::isfinite(start_tick) || start_tick<0 ||
           !std::isfinite(facing))return false;
        if(orientation_valid) {
            float squared{};for(auto value:orientation)squared+=value*value;
            if(!std::isfinite(squared) || std::abs(squared-1.f)>0.001f)return false;
        }
        return true;
    }
};
// The caller authenticates the supported image and owns the native animation
// job. Parameters live only for a synchronous factory/initialization call, as in
// the native f40790 caller. The callback must not retain their address.
class NativeActorParameterFunctions {
    std::uintptr_t base_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_actor;
        base_=0;
        if(base<0x10000 || base>=0x00007fffffff0000ULL || (base&7))return false;
        auto construct=a::parameters_construct_prefix,destroy=a::parameters_destroy_prefix;
        if(!read(base+a::parameters_construct,construct) || construct!=a::parameters_construct_prefix ||
           !read(base+a::parameters_destroy,destroy) || destroy!=a::parameters_destroy_prefix)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    template<class Calls,class Use>
    friend bool with_native_actor_parameters(Calls&,std::uintptr_t,const NativeActorParameterValues&,Use&&) noexcept;
#if defined(_WIN32)
    std::uintptr_t construct(std::uintptr_t storage) const noexcept {
        namespace a=game::build::v20260929::native_actor;
        using Construct=std::uintptr_t(*)(std::uintptr_t);
        return reinterpret_cast<Construct>(base_+a::parameters_construct)(storage);
    }
    void destroy(std::uintptr_t storage) const noexcept {
        namespace a=game::build::v20260929::native_actor;
        using Destroy=void(*)(std::uintptr_t);
        reinterpret_cast<Destroy>(base_+a::parameters_destroy)(storage);
    }
#else
    std::uintptr_t construct(std::uintptr_t) const=delete;
    void destroy(std::uintptr_t) const=delete;
#endif
};
// Only owned initialization fields are written. This does not write an actor,
// animation view, physical pose, or persistent stance. Mirrored is an input to
// the native clip, not proof of the resulting riding stance.
template<class Calls,class Use>
bool with_native_actor_parameters(Calls& calls,std::uintptr_t base,
                                  const NativeActorParameterValues& values,Use&& use) noexcept {
    namespace a=game::build::v20260929::native_actor;
    if(!calls.bound(base) || !values.valid())return false;
    alignas(16) std::array<unsigned char,a::parameters_size> storage{};
    const auto address=reinterpret_cast<std::uintptr_t>(storage.data());
    const auto returned=calls.construct(address);
    // The authenticated constructor has run even if the following observation
    // fails. Always pair it with its non-deleting destructor on this same job.
    struct Cleanup {
        Calls& calls;std::uintptr_t address;
        ~Cleanup(){calls.destroy(address);}
    } cleanup{calls,address};
    const auto read=[&](std::uintptr_t at,auto& output) {
        if(at<address || at-address>storage.size() || sizeof(output)>storage.size()-(at-address))return false;
        std::memcpy(&output,storage.data()+(at-address),sizeof(output));return true;
    };
    if(returned!=address || read_native_actor_parameters(read,base,address).status!=NativeActorParameterStatus::valid)
        return false;
    const auto put=[&](std::size_t offset,const auto& value) {
        std::memcpy(storage.data()+offset,&value,sizeof(value));
    };
    put(a::orientation,values.orientation);put(a::position,values.position);
    put(a::scale,values.scale);put(a::start_tick,values.start_tick);put(a::facing,values.facing);
    put(a::mirrored,static_cast<std::uint8_t>(values.mirrored));
    put(a::orientation_valid,static_cast<std::uint8_t>(values.orientation_valid));
    return use(address);
}
}
