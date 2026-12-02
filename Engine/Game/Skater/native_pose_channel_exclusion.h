#pragma once
#include "Engine/Game/Skater/native_pose_trajectory.h"

namespace dingosdk {
// Read the actual controller provider after construction and evaluation. Native
// factories may return a different provider from the construction input. A
// successful edit of that input alone cannot authorize the resulting pose.
template<class Reader>
bool native_pose_trajectory_excluded(Reader&& read,std::uintptr_t base,
        const std::array<std::uintptr_t,2>& pair) noexcept {
    namespace a=game::build::v20260929::native_pose;
    const auto sets=read_native_pose_trajectory_sets(read,base,pair,NativePoseTrajectoryActivity::excluded);
    if(!sets || sets->indices[0]==sets->indices[1])return false;
    struct Identity {
        std::uintptr_t table{},definition{};
        std::uint32_t references{},count{},mode{};
        bool operator==(const Identity&) const=default;
    } before,after;
    const auto identity=[&](Identity& value) {
        return read(pair[0],value.table) && value.table==base+a::provider_type &&
            read(pair[0]+a::provider_definition,value.definition) && value.definition==pair[1] &&
            read(pair[0]+a::provider_references,value.references) && value.references>0 &&
            read(pair[0]+a::provider_channel_count,value.count) && value.count>2 && value.count<=4096 &&
            read(pair[0]+a::provider_mode,value.mode) && value.mode==0;
    };
    if(!identity(before))return false;
    for(std::uint32_t i=0;i<before.count;++i) {
        std::uint8_t active{};
        const bool excluded=i==static_cast<std::uint32_t>(sets->indices[0]) ||
                            i==static_cast<std::uint32_t>(sets->indices[1]);
        if(!read(pair[0]+a::provider_channels+i,active) || active!=(excluded?0:0xff))return false;
    }
    return identity(after) && after==before &&
        read_native_pose_trajectory_sets(read,base,pair,NativePoseTrajectoryActivity::excluded)==sets;
}
// Prepare only the newly derived, uniquely owned provider, before any native
// controller or mapping cache receives it. This excludes authored channels;
// it does not write a pose, board transform or persistent animation property.
class NativePoseChannelExclusion {
    std::uintptr_t base_{};
public:
    template<class Reader>
    bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::native_pose;
        base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        auto allocation=a::provider_allocate_prefix;
        auto exclusion=a::provider_exclude_store_prefix;
        if(!read(base+a::provider_allocate,allocation) || allocation!=a::provider_allocate_prefix ||
           !read(base+a::provider_exclude_store,exclusion) || exclusion!=a::provider_exclude_store_prefix)return false;
        auto trajectory=a::trajectory_descriptor_prefix,delta=a::delta_descriptor_prefix;
        if(!read(base+a::trajectory_descriptor,trajectory) || trajectory!=a::trajectory_descriptor_prefix ||
           !read(base+a::delta_descriptor,delta) || delta!=a::delta_descriptor_prefix)return false;
        base_=base;return true;
    }
    template<class Reader,class Writer>
    bool exclude_trajectory(Reader&& read,Writer&& write,std::uintptr_t base,
            const std::array<std::uintptr_t,2>& pair) const noexcept {
        namespace a=game::build::v20260929::native_pose;
        if(!base_ || base_!=base)return false;
        const auto sets=read_native_pose_trajectory_sets(read,base,pair);
        if(!sets || sets->indices[0]==sets->indices[1])return false;
        struct Identity {
            std::uintptr_t table{},definition{};
            std::uint32_t references{},count{},mode{};
            bool operator==(const Identity&) const=default;
        } before,after;
        const auto identity=[&](Identity& value) {
            return read(pair[0],value.table) && value.table==base+a::provider_type &&
                read(pair[0]+a::provider_definition,value.definition) && value.definition==pair[1] &&
                read(pair[0]+a::provider_references,value.references) && value.references==1 &&
                read(pair[0]+a::provider_channel_count,value.count) && value.count>2 && value.count<=4096 &&
                read(pair[0]+a::provider_mode,value.mode) && value.mode==1;
        };
        if(!identity(before))return false;
        // The constructor's all-active profile is a prerequisite. A cached or
        // partially configured provider must never be edited in place.
        for(std::uint32_t i=0;i<before.count;++i) {
            std::uint8_t active{};
            if(!read(pair[0]+a::provider_channels+i,active) || active!=0xff)return false;
        }
        if(!identity(after) || after!=before ||
           read_native_pose_trajectory_sets(read,base,pair)!=sets)return false;
        // Native487e137 clears the all-active summary and the selected set's
        // byte. Mapping-cache equality4880b80 compares all bytes in mode0.
        // Failure belongs to the caller's scoped pair cleanup, before factory
        // publication; never restore a provider after a native cache retains it.
        const std::uint32_t mode=0;
        const std::uint8_t inactive=0;
        if(!write(pair[0]+a::provider_mode,mode))return false;
        for(const auto index:sets->indices)
            if(!write(pair[0]+a::provider_channels+static_cast<std::uintptr_t>(index),inactive))return false;
        std::uint32_t observed_mode{},references{},count{};
        std::uintptr_t definition{},table{};
        if(!read(pair[0]+a::provider_mode,observed_mode) || observed_mode ||
           !read(pair[0]+a::provider_references,references) || references!=1 ||
           !read(pair[0]+a::provider_channel_count,count) || count!=before.count ||
           !read(pair[0]+a::provider_definition,definition) || definition!=pair[1] ||
           !read(pair[0],table) || table!=before.table)return false;
        for(std::uint32_t i=0;i<before.count;++i) {
            std::uint8_t active{};
            const bool excluded=i==static_cast<std::uint32_t>(sets->indices[0]) ||
                                i==static_cast<std::uint32_t>(sets->indices[1]);
            if(!read(pair[0]+a::provider_channels+i,active) || active!=(excluded?0:0xff))return false;
        }
        return true;
    }
};
}
