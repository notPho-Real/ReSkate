#pragma once
#include "Engine/Game/Skater/native_animation_tag_binding.h"
#include "Engine/Game/Build/20260929/native_actor.h"
#include "Engine/Game/Skater/native_clip_parent_activity.h"
#include <cstring>
#if defined(_WIN32)
#include <intrin.h>
#endif

namespace dingosdk {
// Only for a newly constructed, privately owned clip, before its first
// evaluation, on its serialized animation job with the asset/source lease held.
// No shared asset, cached mapping or evaluated pose is edited.
class NativeClipMappingFunctions {
    std::uintptr_t base_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_actor;
        base_=0;
        const auto code=[&](auto at,const auto& expected) {
            auto actual=expected;return read(at,actual) && actual==expected;
        };
        std::uintptr_t destructor{},disposer{};
        if(!native_tag_binding_detail::pointer(base) ||
           !code(base+a::clip_construct,a::clip_construct_prefix) ||
           !code(base+a::clip_mapping_build,a::clip_mapping_build_prefix) ||
           !code(base+a::clip_mapping_uncached,a::clip_mapping_uncached_prefix) ||
           !code(base+a::clip_mapping_destroy,a::clip_mapping_destroy_prefix) ||
           !code(base+a::clip_mapping_dispose,a::clip_mapping_dispose_prefix) ||
           !read(base+a::clip_mapping_type,destructor) || destructor!=base+a::clip_mapping_destroy ||
           !read(base+a::clip_mapping_type+sizeof(std::uintptr_t),disposer) ||
           disposer!=base+a::clip_mapping_dispose)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    friend class NativeClipMappingTransaction;
#if defined(_WIN32)
    bool build(const std::array<std::uintptr_t,2>& pair,std::uintptr_t resource,
               std::uintptr_t mapping,bool delta,std::uintptr_t& result) const noexcept {
        namespace a=game::build::v20260929::native_actor;
        using Build=std::uintptr_t*(*)(std::uintptr_t*,const std::uintptr_t*,
            std::uintptr_t,std::uintptr_t,bool,bool,std::uint32_t,std::uintptr_t,std::uint32_t);
        // Same resource/provider/mapping as the constructor, only authored
        // defaults policy changes. Mode1 returns an uncached retained mapping.
        return reinterpret_cast<Build>(base_+a::clip_mapping_build)(
            &result,pair.data(),resource,mapping,delta,true,0,0,1)==&result;
    }
    bool build_defaults(const std::array<std::uintptr_t,2>& pair,std::uintptr_t resource,
                        std::uintptr_t mapping,bool delta,std::uintptr_t& result) const noexcept {
        namespace a=game::build::v20260929::native_actor;
        using Build=std::uintptr_t*(*)(std::uintptr_t*,const std::uintptr_t*,
            std::uintptr_t,std::uintptr_t,bool,bool,std::uint32_t,std::uintptr_t,std::uint32_t);
        return reinterpret_cast<Build>(base_+a::clip_mapping_build)(
            &result,pair.data(),resource,mapping,delta,false,0,0,1)==&result;
    }
    bool activity(std::uintptr_t at,std::uint8_t value) const noexcept {
        // The transaction validates the entire private allocation and unique
        // ownership before this scoped write; shared maps are never accepted.
        std::memcpy(reinterpret_cast<void*>(at),&value,sizeof(value));return true;
    }
    bool exchange(std::uintptr_t controller,std::uintptr_t expected,std::uintptr_t replacement) const noexcept {
        namespace a=game::build::v20260929::native_actor;
        return _InterlockedCompareExchangePointer(
            reinterpret_cast<void* volatile*>(controller+a::clip_mapping_slot),
            reinterpret_cast<void*>(replacement),reinterpret_cast<void*>(expected))==
            reinterpret_cast<void*>(expected);
    }
    void release(std::uintptr_t mapping) const noexcept {
        namespace a=game::build::v20260929::native_actor;
        static_assert(sizeof(long)==sizeof(std::int32_t));
        if(_InterlockedExchangeAdd(reinterpret_cast<volatile long*>(mapping+a::mapping_references),-1)==1) {
            using Dispose=void(*)(std::uintptr_t);
            reinterpret_cast<Dispose>(base_+a::clip_mapping_dispose)(mapping);
        }
    }
#else
    bool build(const std::array<std::uintptr_t,2>&,std::uintptr_t,std::uintptr_t,bool,std::uintptr_t&) const=delete;
    bool build_defaults(const std::array<std::uintptr_t,2>&,std::uintptr_t,std::uintptr_t,bool,std::uintptr_t&) const=delete;
    bool activity(std::uintptr_t,std::uint8_t) const=delete;
    bool exchange(std::uintptr_t,std::uintptr_t,std::uintptr_t) const=delete;
    void release(std::uintptr_t) const=delete;
#endif
};

class NativeClipMappingTransaction {
    // An unrecognized native result remains quarantined. Destruction on an
    // arbitrary thread must not call a native function or guess its ownership.
    std::uintptr_t pending_{},authored_{};
public:
    NativeClipMappingTransaction()=default;
    NativeClipMappingTransaction(const NativeClipMappingTransaction&)=delete;
    NativeClipMappingTransaction& operator=(const NativeClipMappingTransaction&)=delete;
    bool empty() const noexcept {return pending_==0 && authored_==0;}
    template<class Reader,class Calls,class Current>
    bool apply(Reader&& read,Calls& calls,std::uintptr_t base,std::uintptr_t controller,
               std::uintptr_t asset,const std::array<std::uintptr_t,2>& pair,Current&& current,
               std::optional<std::uint32_t> parent_rotation=std::nullopt,
               std::optional<std::uint32_t> inactive_channel=std::nullopt) noexcept {
        namespace a=game::build::v20260929::native_actor;
        using native_tag_binding_detail::pointer;
        if(!empty() || !calls.bound(base) || !pointer(controller) || !pointer(asset) ||
           !pointer(pair[0]) || !pointer(pair[1]) || !current() ||
           (inactive_channel && parent_rotation && *inactive_channel==*parent_rotation))return false;
        struct Inputs {
            std::uintptr_t type{},asset{},provider{},definition{},data{},resource{},mapping{},old{};
            std::uint8_t flags{};
            bool operator==(const Inputs&) const=default;
        };
        const auto inputs=[&](Inputs& out) {
            std::int32_t references{};
            if(!read(controller,out.type) ||
               (out.type!=base+a::clip_runtime_types[0] && out.type!=base+a::clip_runtime_types[1]) ||
               !read(controller+a::references,references) || references!=1 ||
               !read(controller+game::build::v20260929::arcade_held_flip::actor_asset,out.asset) ||
               out.asset!=asset || !read(controller+a::controller_provider,out.provider) || out.provider!=pair[0] ||
               !read(controller+a::controller_definition,out.definition) || out.definition!=pair[1] ||
               !read(controller+a::clip_mapping_slot,out.old) || !pointer(out.old) ||
               !read(asset+a::clip_primary_data,out.data))return false;
            out.data&=~std::uintptr_t{4};
            if(!pointer(out.data) || !read(out.data+a::clip_data_resource,out.resource) ||
               !read(out.data+a::clip_data_mapping,out.mapping) ||
               !read(out.data+a::clip_data_flags,out.flags))return false;
            out.resource&=~std::uintptr_t{4};out.mapping&=~std::uintptr_t{4};
            return pointer(out.resource) && pointer(out.mapping);
        };
        const auto valid_mapping=[&](std::uintptr_t mapping,bool unique) {
            std::uintptr_t type{},cache{},destroy{},dispose{};
            std::uint32_t size{},offset{},bytes{};std::int32_t references{};
            return pointer(mapping) && read(mapping,type) && type==base+a::clip_mapping_type &&
                read(type,destroy) && destroy==base+a::clip_mapping_destroy &&
                read(type+sizeof(std::uintptr_t),dispose) && dispose==base+a::clip_mapping_dispose &&
                read(mapping+a::mapping_references,references) && references>0 && (!unique || references==1) &&
                read(mapping+a::mapping_cache_owner,cache) && (!unique || !cache) &&
                read(mapping+a::mapping_size,size) && size>=a::mapping_header_size && size<=16*1024*1024 &&
                read(mapping+a::mapping_activity_offset,offset) && offset>=a::mapping_header_size && offset<=size &&
                read(mapping+a::mapping_activity_size,bytes) && bytes>=a::mapping_activity_header_size && bytes<=size-offset;
        };
        Inputs before{},after{};
        if(!inputs(before) || !valid_mapping(before.old,false) || !current() ||
           !inputs(after) || after!=before)return false;
        bool returned{};
        if(parent_rotation) {
            // Declare the capability operands explicitly. An unevaluated
            // requirement must not depend on an enclosing lambda capture.
            if constexpr(requires(Calls& api,const std::array<std::uintptr_t,2>& input,
                                  std::uintptr_t& output) {
                api.build_defaults(input,std::uintptr_t{},std::uintptr_t{},false,output);
            }) returned=calls.build_defaults(pair,before.resource,before.mapping,(before.flags&1)!=0,pending_);
        } else returned=calls.build(pair,before.resource,before.mapping,(before.flags&1)!=0,pending_);
        if(!pending_)return false;
        // Even a known cached or aliased result is not ours to release under
        // the uncached allocation contract. Quarantine instead of guessing.
        if(pending_==before.old || !valid_mapping(pending_,true))return false;
        const auto abandon=[&] {
            if(authored_) {const auto value=authored_;authored_=0;calls.release(value);}
            const auto value=pending_;pending_=0;calls.release(value);return false;
        };
        if(!returned || !current() || !inputs(after) || after!=before ||
           !valid_mapping(before.old,false))return abandon();
        if(parent_rotation) {
            if constexpr(requires {calls.activity(std::uintptr_t{},std::uint8_t{});}) {
                const bool built=calls.build(pair,before.resource,before.mapping,(before.flags&1)!=0,authored_);
                if(!authored_)return abandon();
                // Neither a cached result nor an alias grants a second owned
                // reference. Preserve the quarantine instead of guessing.
                if(authored_==pending_ || authored_==before.old || !valid_mapping(authored_,true))return false;
                if(!built || !current() || !inputs(after) || after!=before ||
                   !select_native_clip_parent_activity(read,[&](auto at,auto value){return calls.activity(at,value);},
                       current,base,pending_,authored_,*parent_rotation))return abandon();
                const auto reference=authored_;authored_=0;calls.release(reference);
                if(!current() || !inputs(after) || after!=before || !valid_mapping(pending_,true))return abandon();
            } else return abandon();
        }
        // This is an observation of the new private mapping, not a request
        // to clear an authored channel. The caller separately authenticates
        // mirroring and the physical result; inactivity alone proves neither.
        const auto inactive=[&](std::uintptr_t mapping) {
            if(!inactive_channel)return true;
            struct Activity {
                std::uint32_t size{},offset{},bytes{},count{};std::uint8_t value{};
                bool operator==(const Activity&) const=default;
            } first,second;
            const auto snapshot=[&](Activity& out) {
                return valid_mapping(mapping,true) &&
                    read(mapping+a::mapping_size,out.size) &&
                    read(mapping+a::mapping_activity_offset,out.offset) &&
                    read(mapping+a::mapping_activity_size,out.bytes) &&
                    out.size>=a::mapping_header_size && out.size<=16*1024*1024 &&
                    out.offset>=a::mapping_header_size && out.offset<=out.size &&
                    out.bytes>=a::mapping_activity_header_size && out.bytes<=out.size-out.offset &&
                    read(mapping+out.offset,out.count) && out.count>0 && out.count<=16384 &&
                    out.count<=out.bytes-a::mapping_activity_header_size && *inactive_channel<out.count &&
                    read(mapping+out.offset+a::mapping_activity_header_size+*inactive_channel,out.value) && !out.value;
            };
            return snapshot(first) && current() && snapshot(second) && first==second;
        };
        const auto replacement=pending_;
        if(!inactive(replacement) || !current() || !inputs(after) || after!=before ||
           !inactive(replacement))return abandon();
        if(!calls.exchange(controller,before.old,replacement))return abandon();
        pending_=0; // Transfer our retained reference to the owned controller.
        calls.release(before.old); // Exact constructor ownership transfer.
        std::uintptr_t installed{};
        return current() && read(controller+a::clip_mapping_slot,installed) && installed==replacement &&
            valid_mapping(replacement,true) && inactive(replacement);
    }
};
}
