#pragma once
#include "Engine/Game/Skater/native_animation_transaction_observation.h"
#include <cstring>

namespace dingosdk {
// Native126aec0 uses a scoped base clip parameter object. This API follows its
// construction/initialization/destruction order; it never modifies a live clip.
class NativeClipParameterFunctions {
    std::uintptr_t base_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_actor;
        base_=0;
        if(base<0x10000 || base>=0x00007fffffff0000ULL || (base&7))return false;
        auto construct=a::clip_parameters_construct_prefix,destroy=a::clip_parameters_destroy_prefix;
        auto query=a::clip_parameters_query_prefix;
        if(!read(base+a::clip_parameters_construct,construct) || construct!=a::clip_parameters_construct_prefix ||
           !read(base+a::clip_parameters_destroy,destroy) || destroy!=a::clip_parameters_destroy_prefix ||
           !read(base+a::clip_parameters_query,query) || query!=a::clip_parameters_query_prefix)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    template<class Calls,class Use>
    friend bool with_native_clip_parameters(Calls&,std::uintptr_t,float,Use&&) noexcept;
#if defined(_WIN32)
    std::uintptr_t construct(std::uintptr_t storage) const noexcept {
        namespace a=game::build::v20260929::native_actor;
        using Construct=std::uintptr_t(*)(std::uintptr_t);
        return reinterpret_cast<Construct>(base_+a::clip_parameters_construct)(storage);
    }
    void destroy(std::uintptr_t storage) const noexcept {
        namespace a=game::build::v20260929::native_actor;
        using Destroy=void(*)(std::uintptr_t);
        reinterpret_cast<Destroy>(base_+a::clip_parameters_destroy)(storage);
    }
#else
    std::uintptr_t construct(std::uintptr_t) const=delete;
    void destroy(std::uintptr_t) const=delete;
#endif
};
// start_tick is in native controller time, before the asset's TimeScale. The
// caller checks it against the selected authored range. This does not advance
// animation, own an asset, imply physical support or commit persistent stance.
// use must synchronously consume the parameters and must not retain the address.
template<class Calls,class Use>
bool with_native_clip_parameters(Calls& calls,std::uintptr_t base,float start_tick,Use&& use) noexcept {
    namespace a=game::build::v20260929::native_actor;
    if(!calls.bound(base) || !std::isfinite(start_tick) || start_tick<0)return false;
    alignas(16) std::array<unsigned char,a::clip_parameters_size> storage{};
    const auto address=reinterpret_cast<std::uintptr_t>(storage.data());
    const auto returned=calls.construct(address);
    struct Cleanup {
        Calls& calls;std::uintptr_t address;
        ~Cleanup(){calls.destroy(address);}
    } cleanup{calls,address};
    const auto read=[&](std::uintptr_t at,auto& output) {
        if(at<address || at-address>storage.size() || sizeof(output)>storage.size()-(at-address))return false;
        std::memcpy(&output,storage.data()+(at-address),sizeof(output));return true;
    };
    std::uintptr_t type{},secondary{};
    if(returned!=address || !read(address,type) || type!=base+a::clip_parameters_type ||
       !read(address+a::parameters_interface,secondary) || secondary!=base+a::clip_parameters_interface_type ||
       read_native_clip_parameters(read,base,address).status!=NativeActorParameterStatus::valid)return false;
    std::memcpy(storage.data()+a::clip_parameters_start,&start_tick,sizeof(start_tick));
    return use(address);
}
}
