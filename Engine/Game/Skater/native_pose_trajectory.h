#pragma once
#include "Engine/Game/Skater/native_pose_source.h"

namespace dingosdk {
// These are native definition indices, never asset-catalog or skeletal indices.
// Read only while the owning job retains the provider/definition pair.
struct NativePoseTrajectorySets {
    std::array<std::int32_t,2> indices{};
    bool operator==(const NativePoseTrajectorySets&) const=default;
};
enum class NativePoseTrajectoryActivity : std::uint8_t { excluded=0,active=0xff };
template<class Reader>
std::optional<NativePoseTrajectorySets> read_native_pose_trajectory_sets(
        Reader&& read,std::uintptr_t base,const std::array<std::uintptr_t,2>& pair,
        NativePoseTrajectoryActivity expected=NativePoseTrajectoryActivity::active) noexcept {
    namespace a=game::build::v20260929::native_pose;
    if(!native_tag_binding_detail::pointer(base) ||
       !native_tag_binding_detail::pointer(pair[0]) ||
       !native_tag_binding_detail::pointer(pair[1]))return std::nullopt;
    const auto snapshot=[&]()->std::optional<NativePoseTrajectorySets> {
        std::uintptr_t table{},function{};std::uint32_t count{};
        if(!read(pair[1],table) || table!=base+a::trajectory_definition_type ||
           !read(pair[0]+a::provider_channel_count,count) || !count || count>4096)return std::nullopt;
        NativePoseTrajectorySets result;
        const std::array getters{a::trajectory_descriptor,a::delta_descriptor};
        for(std::size_t i=0;i<2;++i) {
            std::array<std::int32_t,5> descriptor{};std::uint8_t active{};
            if(!read(table+a::trajectory_descriptor_slots[i],function) ||
               function!=base+getters[i] ||
               !read(pair[1]+a::trajectory_descriptor_fields[i],descriptor) ||
               descriptor[0]<0 || static_cast<std::uint32_t>(descriptor[0])>=count ||
               !read(pair[0]+a::provider_channels+static_cast<std::uintptr_t>(descriptor[0]),active) ||
               active!=static_cast<std::uint8_t>(expected))return std::nullopt;
            result.indices[i]=descriptor[0];
        }
        return result;
    };
    const auto first=snapshot(),second=snapshot();
    // Partial descriptors are legal elsewhere in native code, but insufficient
    // to identify both native trajectory sets with the requested activity here.
    return first && second && *first==*second?first:std::nullopt;
}
}
