#pragma once
#include "Engine/Game/Build/20260929/native_asset_scope.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"

namespace dingosdk {
class NativeAssetScopeBinding {
    std::uintptr_t image_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_asset_scope;
        image_=0;
        const auto matches=[&](auto rva,const auto& expected) {
            auto bytes=expected;return read(base+rva,bytes) && bytes==expected;
        };
        if(!base || !matches(a::resource_guard,a::resource_guard_prefix) ||
           !matches(a::root_guard,a::root_guard_prefix) ||
           !matches(a::prepare_guard_call,a::prepare_guard_call_prefix) ||
           !matches(a::release_guard_call,a::release_guard_call_prefix))return false;
        image_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return image_ && image_==base;}
};
// Borrow an explicitly selected compartment only within a live local model job.
// These are native recursive critical sections, not a new streaming authority.
// A busy lock refuses the frame; successful acquisition ends after synchronous
// native submission and controller retirement. No asset escapes this scope.
template<class Locks>
class NativeAssetScope {
    Locks& locks_;
    std::uintptr_t resource_{},root_{},owner_{},registry_{};
    void release() noexcept {
        if(root_)locks_.leave(root_);
        if(resource_)locks_.leave(resource_);
        root_=resource_=owner_=registry_=0;
    }
public:
    template<class Reader,class Current>
    NativeAssetScope(Locks& locks,Reader&& read,Current&& current,
            const NativeAssetScopeBinding& binding,std::uintptr_t base,std::uint16_t compartment) noexcept
        :locks_(locks) {
        namespace a=game::build::v20260929::native_asset_scope;
        if(!binding.bound(base) || !a::clip_lookup_compartment(compartment) || !current())return;
        if(!locks_.try_enter(base+a::resource_lock))return;
        resource_=base+a::resource_lock;
        if(!locks_.try_enter(base+a::root_lock)){release();return;}
        root_=base+a::root_lock;
        std::uint16_t id{};
        std::uintptr_t owner{},registry{};
        if(!current() || !read(base+a::roots+sizeof(std::uintptr_t)*compartment,owner) ||
           !native_tag_binding_detail::pointer(owner) || !read(owner+a::owner_id,id) || id!=compartment ||
           !read(owner+a::owner_registry,registry) || !native_tag_binding_detail::pointer(registry)){release();return;}
        owner_=owner;registry_=registry;
    }
    NativeAssetScope(const NativeAssetScope&)=delete;
    NativeAssetScope& operator=(const NativeAssetScope&)=delete;
    ~NativeAssetScope() {release();}
    bool acquired() const noexcept {return owner_ && registry_;}
    std::uintptr_t owner() const noexcept {return owner_;}
    std::uintptr_t registry() const noexcept {return registry_;}
};
}
