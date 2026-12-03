#pragma once
#include "Engine/Game/Build/20260929/pose_root_frame.h"
#include "Engine/Game/Skater/native_pose_source.h"
#include <cmath>

namespace dingosdk {
// The actual definition default used by clip mapping and the current animation
// channel are distinct from the physics input and the final render skeleton.
// These observations neither authorize composition nor establish physical stance.
struct NativePoseRotationPair {
    struct Rotation {
        std::uintptr_t pose{},data{};
        std::uint32_t channel{},offset{};
        std::uint8_t activity{};
        std::array<char,96> name{};
        std::array<float,4> value{};
        bool operator==(const Rotation&) const=default;
    };
    std::uintptr_t definition{},layout{};
    Rotation current{},defaults{};
    bool operator==(const NativePoseRotationPair&) const=default;
};
// The caller owns the serialized source/definition and resolves the joint from
// that definition's native configuration. No native method or pose write runs.
template<class Reader,class Current>
std::optional<NativePoseRotationPair> read_native_pose_rotation_pair(
        Reader&& read,Current&& current,std::uintptr_t base,
        const NativePoseSource& source,std::uint32_t joint) noexcept {
    namespace a=game::build::v20260929::native_pose;
    namespace r=game::build::v20260929::pose_root_frame;
    using native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(source.pose) || !pointer(source.definition) || joint>1023 || !current())
        return std::nullopt;
    for(const auto& pin:r::contracts) {
        auto bytes=pin.bytes;
        if(!read(base+pin.rva,bytes) || bytes!=pin.bytes)return std::nullopt;
    }
    const auto snapshot=[&]()->std::optional<NativePoseRotationPair> {
        NativePoseRotationPair out;out.definition=source.definition;out.current.pose=source.pose;
        std::uintptr_t type{},getter{},definition{};
        auto default_prefix=r::default_pose_get_prefix;auto layout_prefix=a::definition_layout_get_prefix;
        if(!current() || !read(source.pose+a::pose_definition,definition) || definition!=source.definition ||
           !read(definition,type) || type!=base+a::trajectory_definition_type ||
           !read(type+r::default_pose_slot,getter) || getter!=base+r::default_pose_get ||
           !read(getter,default_prefix) || default_prefix!=r::default_pose_get_prefix ||
           !read(type+a::definition_layout_slot,getter) || getter!=base+a::definition_layout_get ||
           !read(getter,layout_prefix) || layout_prefix!=a::definition_layout_get_prefix ||
           !read(definition+r::default_pose,out.defaults.pose) || !pointer(out.defaults.pose) ||
           out.defaults.pose==out.current.pose ||
           !read(definition+a::definition_layout,out.layout) || !pointer(out.layout))return std::nullopt;
        std::array<std::int32_t,8> header{};
        const auto index=joint*r::joint_channels+r::rotation_channel;
        if(!read(out.layout,header) || header[0]<-1 || header[1]<header[0] || header[1]>4095 ||
           header[2]<16 || header[2]>1048576 ||
           header[4]!=static_cast<std::int32_t>(a::layout_entries+a::layout_entry_size*
               static_cast<unsigned>(header[1]-header[0]+1)) ||
           header[5]<1 || header[5]>65536 ||
           static_cast<std::int32_t>(index)<header[0] || static_cast<std::int32_t>(index)>header[1])return std::nullopt;
        for(auto* rotation:{&out.current,&out.defaults}) {
            std::uint64_t tagged{};std::uint16_t relative{};
            // 487C35C stores the owning definition in every native pose,
            // including the default constructed by 487FA80. A shared layout
            // alone does not establish that ownership.
            if(!read(rotation->pose+a::pose_definition,definition) || definition!=source.definition ||
               !read(rotation->pose+a::pose_layout,tagged) || (tagged>>60)>1 ||
               !read(rotation->pose+a::pose_data_relative,relative) || !relative)return std::nullopt;
            const auto low=static_cast<std::int64_t>(tagged<<4)>>4;
            const auto resolved=(tagged>>60)?static_cast<std::int64_t>(rotation->pose+a::pose_layout)+low:low;
            if(resolved<0 || static_cast<std::uintptr_t>(resolved)!=out.layout)return std::nullopt;
            rotation->data=rotation->pose+relative;rotation->channel=index;
            std::uint32_t count{},bytes{},name{};std::uint16_t elements{};
            const auto entry=out.layout+a::layout_entries+a::layout_entry_size*
                static_cast<unsigned>(static_cast<std::int32_t>(index)-header[0]);
            if(!pointer(rotation->data) || !read(rotation->data,count) ||
               count!=static_cast<unsigned>(header[1]+1) ||
               !read(entry+a::layout_entry_bytes,bytes) || bytes!=sizeof(rotation->value) ||
               !read(entry+a::layout_entry_count,elements) || elements>1 ||
               !read(entry+a::layout_entry_offset,rotation->offset) || rotation->offset%4 ||
               rotation->offset<a::pose_activity+count ||
               rotation->offset>static_cast<unsigned>(header[2])-bytes ||
               !read(entry+a::layout_entry_name,name) || name>=static_cast<unsigned>(header[5]) ||
               !read(rotation->data+a::pose_activity+index,rotation->activity) ||
               (rotation->activity!=0 && rotation->activity!=0xff))return std::nullopt;
            // Names are optional metadata in the runtime layout. Ownership,
            // channel index, size and offset authenticate the rotation itself.
            bool terminated{};
            for(unsigned i=0;i<rotation->name.size() && i<static_cast<unsigned>(header[5])-name;++i) {
                if(!read(out.layout+static_cast<unsigned>(header[4])+name+i,rotation->name[i]))return std::nullopt;
                if(!rotation->name[i]){terminated=true;break;}
            }
            if(!terminated || !read(rotation->data+rotation->offset,rotation->value))return std::nullopt;
            float norm{};
            for(float value:rotation->value) {
                if(!std::isfinite(value))return std::nullopt;
                norm+=value*value;
            }
            if(std::abs(norm-1.f)>.002f)return std::nullopt;
        }
        return current()?std::optional{out}:std::nullopt;
    };
    const auto first=snapshot(),second=snapshot();
    return first && second && *first==*second && current()?first:std::nullopt;
}
}
