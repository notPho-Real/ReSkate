#pragma once
#include "Engine/Game/Skater/native_pose_source.h"
#include <cmath>
#include <cstring>
#include <string_view>

namespace dingosdk {
// Evaluated channel activity and values, not rigid-body pose or support.
// The caller owns the serialized native job and its retained source definition.
enum class NativePoseTrajectoryReadStage : unsigned { source=1,definition,layout,channel,changed,complete };
struct NativePoseTrajectoryObservation {
    struct Channel {
        std::uint32_t index{},offset{},components{};
        std::uint8_t activity{};
        std::array<float,4> value{};
        bool operator==(const Channel&) const=default;
    };
    std::uintptr_t pose{},definition{},layout{},data{};
    // Native set order: translation, rotation, landing height. No scale channel.
    std::array<Channel,3> channels{};
    bool operator==(const NativePoseTrajectoryObservation&) const=default;
};
template<class Reader>
std::optional<NativePoseTrajectoryObservation> read_native_pose_trajectory_observation(
        Reader&& read,std::uintptr_t base,const NativePoseSource& source,
        NativePoseTrajectoryReadStage* stage=nullptr) noexcept {
    namespace a=game::build::v20260929::native_pose;
    using native_tag_binding_detail::pointer;
    const auto mark=[&](NativePoseTrajectoryReadStage value){if(stage)*stage=value;};
    mark(NativePoseTrajectoryReadStage::source);
    if(!pointer(base) || !pointer(source.pose) || !pointer(source.definition))return std::nullopt;
    // No cached offsets: resolve the current native definition and check the
    // channel names. A different rig or a partial trajectory remains unknown.
    const auto snapshot=[&]()->std::optional<NativePoseTrajectoryObservation> {
        mark(NativePoseTrajectoryReadStage::definition);
        NativePoseTrajectoryObservation out;out.pose=source.pose;out.definition=source.definition;
        std::uintptr_t definition{},table{},getter{};
        std::uint16_t relative{};std::uint64_t tagged{};
        std::array<std::int32_t,5> trajectory{};
        auto prefix=a::definition_layout_get_prefix;
        if(!read(out.pose+a::pose_definition,definition) || definition!=out.definition ||
           !read(definition,table) || table!=base+a::trajectory_definition_type ||
           !read(table+a::definition_layout_slot,getter) || getter!=base+a::definition_layout_get ||
           !read(getter,prefix) || prefix!=a::definition_layout_get_prefix ||
           !read(definition+a::trajectory_descriptor_fields[0],trajectory) ||
           trajectory[3]<0 || trajectory[3]>4093 || trajectory[4]!=3 ||
           !read(definition+a::definition_layout,out.layout) || !pointer(out.layout) ||
           !read(out.pose+a::pose_data_relative,relative) || !relative)return std::nullopt;
        // The pose owns the same global layout, encoded as an absolute or
        // field-relative signed 60-bit pointer (24f3a30). Never reinterpret
        // another pose layout using this definition's channel indices.
        if(!read(out.pose+a::pose_layout,tagged) || (tagged>>60)>1)return std::nullopt;
        const auto low=static_cast<std::int64_t>(tagged<<4)>>4;
        const auto field=out.pose+a::pose_layout;
        const auto resolved=(tagged>>60)?static_cast<std::int64_t>(field)+low:low;
        if(resolved<0 || static_cast<std::uintptr_t>(resolved)!=out.layout)return std::nullopt;
        out.data=out.pose+relative;
        if(!pointer(out.data))return std::nullopt;
        mark(NativePoseTrajectoryReadStage::layout);
        std::array<std::int32_t,8> header{};
        std::uint32_t count{};
        if(!read(out.layout,header) || header[0]<-1 || header[1]<header[0] ||
           header[1]>4095 || header[2]<16 || header[2]>1048576 ||
           header[4]!=static_cast<std::int32_t>(a::layout_entries+
               a::layout_entry_size*static_cast<unsigned>(header[1]-header[0]+1)) ||
           header[5]<1 || header[5]>65536 ||
           !read(out.data,count) || count!=static_cast<unsigned>(header[1]+1) ||
           trajectory[3]+2>header[1] || trajectory[3]<header[0])return std::nullopt;
        mark(NativePoseTrajectoryReadStage::channel);
        constexpr std::array<std::string_view,3> names{"AITrajectory.t","AITrajectory.q","AITrajectory.LandingY"};
        constexpr std::array<std::uint32_t,3> sizes{16,16,4};
        for(unsigned i=0;i<out.channels.size();++i) {
            auto& channel=out.channels[i];channel.index=static_cast<unsigned>(trajectory[3])+i;
            const auto entry=out.layout+a::layout_entries+a::layout_entry_size*
                static_cast<unsigned>(static_cast<std::int32_t>(channel.index)-header[0]);
            std::uint32_t bytes{},name{};std::uint16_t elements{};
            const auto name_bytes=names[i].size()+1;
            if(!read(entry+a::layout_entry_bytes,bytes) || bytes!=sizes[i] ||
               !read(entry+a::layout_entry_count,elements) || elements>1 ||
               !read(entry+a::layout_entry_offset,channel.offset) ||
               channel.offset<a::pose_activity+count || channel.offset%4 ||
               channel.offset>static_cast<unsigned>(header[2])-bytes ||
               !read(entry+a::layout_entry_name,name) ||
               name>static_cast<unsigned>(header[5]) || name_bytes>static_cast<unsigned>(header[5])-name ||
               !read(out.data+a::pose_activity+channel.index,channel.activity))return std::nullopt;
            for(std::size_t j=0;j<name_bytes;++j) {
                char actual{};
                if(!read(out.layout+static_cast<unsigned>(header[4])+name+j,actual) ||
                   actual!=(j<names[i].size()?names[i][j]:'\0'))return std::nullopt;
            }
            channel.components=bytes/static_cast<std::uint32_t>(sizeof(float));
            for(unsigned j=0;j<channel.components;++j)
                if(!read(out.data+channel.offset+j*sizeof(float),channel.value[j]) ||
                   !std::isfinite(channel.value[j]))return std::nullopt;
        }
        return out;
    };
    const auto first=snapshot();
    if(!first)return std::nullopt;
    const auto second=snapshot();
    if(!second)return std::nullopt;
    if(*first!=*second){mark(NativePoseTrajectoryReadStage::changed);return std::nullopt;}
    mark(NativePoseTrajectoryReadStage::complete);return first;
}
}
