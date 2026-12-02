#pragma once
#include "Engine/Game/Skater/native_animation_transaction_observation.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"

namespace dingosdk {
class NativeBoolCommitFunctions {
    std::uintptr_t base_{};
    bool attempted_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::animation_values;
        // Bind once before SDK hooks instrument the shared cell lookup. Later
        // callers use that authenticated same-image contract; they cannot treat
        // an arbitrary patched entry as a new implementation or retry a failure.
        if(attempted_)return bound(base);
        attempted_=true;base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        auto setter=a::bool_setter_prefix;auto cell=a::bool_cell_prefix;
        if(!read(base+a::bool_setter,setter) || setter!=a::bool_setter_prefix ||
           !read(base+a::bool_cell,cell) || cell!=a::bool_cell_prefix)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    friend class NativeBoolCommit;
#if defined(_WIN32)
    std::uintptr_t publish(std::uintptr_t secondary,std::uintptr_t view,bool value) const noexcept {
        using Setter=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,std::uint8_t);
        return reinterpret_cast<Setter>(base_+game::build::v20260929::animation_values::bool_setter)(
            secondary,view,static_cast<std::uint8_t>(value));
    }
#else
    std::uintptr_t publish(std::uintptr_t,std::uintptr_t,bool) const=delete;
#endif
};
struct NativeBoolCommitReceipt {
    std::uint64_t serial{};
    std::uintptr_t descriptor{},view{},cell{};
    bool attempted{},published{},owner_current{},source{},target{};
};
// One explicit change per owning transaction, through the same native setter
// used by Boolean animation tags. The caller holds descriptor residency and the
// authenticated local animation job through this call and serializes competing
// native actions. current() validates that same owner/job; it is not a pose or
// stance predicate. No raw flag write, authored event or physical success is
// inferred here. A committed native property is not a temporary override to undo.
class NativeBoolCommit {
    std::uint64_t last_serial_{};
public:
    template<class Reader,class Calls,class Current>
    NativeBoolCommitReceipt publish(Reader&& read,Calls& calls,Current&& current,
            std::uintptr_t base,std::uintptr_t descriptor,std::uintptr_t view,
            std::uint64_t serial,bool source,bool target) noexcept {
        namespace a=game::build::v20260929::animation_values;
        namespace n=game::build::v20260929::native_actor;
        using native_tag_binding_detail::pointer;
        NativeBoolCommitReceipt result{serial,descriptor,view,0,false,false,false,source,target};
        if(!serial || serial<=last_serial_)return result;
        last_serial_=serial;
        std::uintptr_t secondary{},setter{};
        if(source==target || !calls.bound(base) || !pointer(descriptor) || !pointer(view) || !current() ||
           !read(descriptor+a::secondary_type,secondary) || secondary!=base+a::bool_secondary ||
           !read(secondary+a::bool_setter_slot,setter) || setter!=base+a::bool_setter)return result;
        const auto before=read_native_bool_view(read,base,descriptor,view);
        if(!before || *before!=source || !current())return result;
        result.attempted=true;
        result.cell=calls.publish(descriptor+a::secondary_type,view,target);
        result.owner_current=current();
        if(!result.owner_current)return result; // Never inspect a departed model.
        std::uint32_t key{},occupied{},after_key{};std::uintptr_t page{},after_page{},type{};
        std::uint8_t value{};
        if(!read(descriptor+a::type,type) || type!=base+a::bool_type ||
           !read(descriptor+a::secondary_type,secondary) || secondary!=base+a::bool_secondary ||
           !read(descriptor+a::key,key) || !(key>>24))return result;
        const auto index=(key>>12)&0x7ff;
        // Proof must come from this exact local view, never an inherited/default
        // readback that could conceal an unsuccessful setter or wrong target.
        if(index>a::last_value || !read(view+n::view_pages+(key&0xfff)*sizeof(std::uintptr_t),page) ||
           !pointer(page) || result.cell!=page+index ||
           !read(page+a::occupied+(index>>5)*sizeof(std::uint32_t),occupied) || !(occupied&(1u<<(index&31))) ||
           !read(result.cell,value) || value!=static_cast<std::uint8_t>(target) ||
           !read(descriptor+a::key,after_key) || after_key!=key ||
           !read(view+n::view_pages+(key&0xfff)*sizeof(std::uintptr_t),after_page) || after_page!=page)return result;
        result.owner_current=current();result.published=result.owner_current;return result;
    }
};
}
