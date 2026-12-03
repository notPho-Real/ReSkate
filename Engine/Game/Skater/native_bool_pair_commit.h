#pragma once
#include "native_resident_bool.h"

namespace dingosdk {
struct NativeBoolChange {
    NativePropertyGuid guid{};
    bool source{},target{};
};
struct NativeBoolPairCommitReceipt {
    std::uint64_t serial{};
    std::array<NativeBoolCommitReceipt,2> properties{};
    std::array<bool,2> retained{},target_verified{};
    bool prepared{},complete{},owner_current{},quarantined{};
    bool attempted() const noexcept {return properties[0].attempted || properties[1].attempted;}
};
// Two dependent native properties checked in one caller-owned animation job.
// An unchanged source/target is a retained invariant, never a setter call. At
// least one property must change in publish; retain is an explicit read-only check.
// This is not an atomic setter: an incomplete attempt is explicit and quarantines
// this publisher. It never compensates by copying old bits or retries a partial
// change. The caller must retain the receipt through its native recovery path.
class NativeBoolPairCommit {
    std::array<NativeBoolCommit,2> commits_;
    std::uint64_t last_serial_{};
    bool quarantined_{};
public:
    bool available() const noexcept {return !quarantined_;}
    template<class Reader,class Calls,class Current,class Resolve>
    NativeBoolPairCommitReceipt publish(Reader&& read,Calls& calls,Current&& current,Resolve&& resolve,
            std::uintptr_t base,std::uintptr_t view,std::uint64_t serial,
            const std::array<NativeBoolChange,2>& changes) noexcept {
        return evaluate<false>(read,calls,current,resolve,base,view,serial,changes);
    }
    // Verify two already occupied target values without invoking either setter.
    // This receipt observes native state; it does not attribute its producer.
    template<class Reader,class Calls,class Current,class Resolve>
    NativeBoolPairCommitReceipt retain(Reader&& read,Calls& calls,Current&& current,Resolve&& resolve,
            std::uintptr_t base,std::uintptr_t view,std::uint64_t serial,
            const std::array<NativeBoolChange,2>& changes) noexcept {
        return evaluate<true>(read,calls,current,resolve,base,view,serial,changes);
    }
private:
    template<bool Retain,class Reader,class Calls,class Current,class Resolve>
    NativeBoolPairCommitReceipt evaluate(Reader&& read,Calls& calls,Current&& current,Resolve&& resolve,
            std::uintptr_t base,std::uintptr_t view,std::uint64_t serial,
            const std::array<NativeBoolChange,2>& changes) noexcept {
        namespace a=game::build::v20260929::animation_values;
        namespace n=game::build::v20260929::native_actor;
        NativeBoolPairCommitReceipt result;result.serial=serial;result.quarantined=quarantined_;
        if(quarantined_ || !serial || serial<=last_serial_)return result;
        last_serial_=serial;
        const bool both_retained=changes[0].source==changes[0].target && changes[1].source==changes[1].target;
        if(!current() || !calls.bound(base) || changes[0].guid==changes[1].guid ||
           (Retain?!both_retained:both_retained))return result;
        std::array<std::uintptr_t,2> descriptors{},cells{};
        std::array<std::uint32_t,2> keys{};
        for(std::size_t i=0;i<2;++i) {
            if(!current())return result;
            descriptors[i]=resolve(i);
            const auto observed=read_native_resident_occupied_bool(read,current,[&]{return descriptors[i];},
                base,view,changes[i].guid);
            std::uintptr_t page{};
            if(!observed || observed->view!=view || observed->value!=changes[i].source ||
               !read(descriptors[i]+a::key,keys[i]) || (keys[i]>>24)!=1 ||
               !read(view+n::view_pages+(keys[i]&0xfff)*sizeof(std::uintptr_t),page) ||
               !native_tag_binding_detail::pointer(page))return result;
            cells[i]=page+((keys[i]>>12)&0x7ff);
        }
        std::uintptr_t setter{};
        if(descriptors[0]==descriptors[1] || keys[0]==keys[1] || cells[0]==cells[1] ||
           !read(base+a::bool_secondary+a::bool_setter_slot,setter) || setter!=base+a::bool_setter)return result;
        const auto identity=[&] {
            if(!current())return false;
            for(std::size_t i=0;i<2;++i) {
                std::uint32_t key{};std::uintptr_t page{};
                if(!native_resident_bool_identity(read,base,descriptors[i],changes[i].guid) ||
                   !read(descriptors[i]+a::key,key) || key!=keys[i] ||
                   !read(view+n::view_pages+(key&0xfff)*sizeof(std::uintptr_t),page) ||
                   !native_tag_binding_detail::pointer(page) || page+((key>>12)&0x7ff)!=cells[i])return false;
            }
            return current();
        };
        const auto matches=[&](std::size_t i,bool value) {
            const auto observed=read_native_resident_occupied_bool(read,identity,[&]{return descriptors[i];},
                base,view,changes[i].guid);
            return observed && observed->view==view && observed->value==value;
        };
        // Recheck both sources before the first setter. Neither inherited values
        // nor descriptor defaults may stand in for the exact local source pair.
        if(!identity() || !matches(0,changes[0].source) || !matches(1,changes[1].source))return result;
        result.prepared=true;
        for(std::size_t i=0;i<2;++i)result.retained[i]=changes[i].source==changes[i].target;
        for(std::size_t i=0;i<2;++i) {
            if(!identity() || !matches(i,changes[i].source) ||
               (i && !matches(0,changes[0].target)))break;
            if(result.retained[i])continue;
            result.properties[i]=commits_[i].publish(read,calls,identity,base,descriptors[i],view,
                serial,changes[i].source,changes[i].target);
            if(!result.properties[i].published)break;
        }
        result.owner_current=current();
        if(result.owner_current && identity())
            for(std::size_t i=0;i<2;++i)result.target_verified[i]=matches(i,changes[i].target);
        result.complete=(Retain || result.attempted()) && result.owner_current &&
            (result.retained[0] || result.properties[0].published) &&
            (result.retained[1] || result.properties[1].published) &&
            result.target_verified[0] && result.target_verified[1] && identity();
        if(result.attempted() && !result.complete)quarantined_=true;
        result.quarantined=quarantined_;
        return result;
    }
};
}
