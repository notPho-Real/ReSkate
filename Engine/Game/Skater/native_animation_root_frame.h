#pragma once
#include "Engine/Game/Build/20260929/animation_root_frame.h"
#include "Engine/Game/Skater/native_animation_tag_binding.h"
#include <cmath>
#include <bit>

namespace dingosdk {
// Evaluated animation coordinates, never physical board orientation or stance.
struct NativeAnimationRootFrame {
    using Transform=std::array<float,16>;
    std::uintptr_t skeleton{},records{},record{},view{},matrices{},local_matrices{},parent_node{};
    std::int32_t root{},parent{},count{},mapping_count{};
    Transform evaluated{},local_root{},calibrated{},calibration{};
    std::array<float,3> local_x{},local_y{},local_z{};
    bool operator==(const NativeAnimationRootFrame& other) const noexcept {
        // Preserve and compare all observed bits, including non-coordinate
        // SIMD lanes. Floating equality would reject an unchanged NaN lane.
        const auto same=[](const Transform& a,const Transform& b) {
            return std::bit_cast<std::array<std::uint32_t,16>>(a)==
                std::bit_cast<std::array<std::uint32_t,16>>(b);
        };
        return skeleton==other.skeleton && records==other.records && record==other.record &&
            view==other.view && matrices==other.matrices && local_matrices==other.local_matrices && parent_node==other.parent_node &&
            root==other.root && parent==other.parent && count==other.count && mapping_count==other.mapping_count &&
            same(evaluated,other.evaluated) && same(local_root,other.local_root) &&
            same(calibrated,other.calibrated) && same(calibration,other.calibration) &&
            local_x==other.local_x && local_y==other.local_y && local_z==other.local_z;
    }
};
template<class Reader,class Current>
std::optional<NativeAnimationRootFrame> read_native_animation_root_frame(
        Reader&& read,Current&& current,std::uintptr_t base,std::uintptr_t core,std::uintptr_t rig) noexcept {
    namespace a=game::build::v20260929::animation_root_frame;
    using native_tag_binding_detail::pointer;
    using Transform=NativeAnimationRootFrame::Transform;
    if(!pointer(base) || !pointer(core) || !pointer(rig) || !current())return std::nullopt;
    for(const auto& pin:a::contracts) {
        auto bytes=pin.bytes;
        if(!read(base+pin.rva,bytes) || bytes!=pin.bytes)return std::nullopt;
    }
    const auto transform=[](const Transform& value) {
        // Match Engine/Game/Abi/linear_transform.h: only XYZ are spatial
        // components.476F370 likewise broadcasts XYZ into its calibration
        // product; its fourth lanes do not contribute to these coordinates.
        for(unsigned row=0;row<4;++row)for(unsigned column=0;column<3;++column) {
            const float v=value[row*4+column];
            if(!std::isfinite(v) || std::abs(v)>=100000)return false;
        }
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<=i;++j) {
            float dot{};
            for(unsigned k=0;k<3;++k)dot+=value[i*4+k]*value[j*4+k];
            if(std::abs(dot-(i==j?1.f:0.f))>.002f)return false;
        }
        return true;
    };
    const auto snapshot=[&]()->std::optional<NativeAnimationRootFrame> {
        NativeAnimationRootFrame out;std::uintptr_t type{},method{},begin{},end{};
        std::int32_t skeletal_count{},allocated_count{};std::uintptr_t owned_rig{},input{},writer_map{};
        if(!current() || !read(core+a::core_rig,owned_rig) || owned_rig!=rig ||
           !read(core+a::core_input,input) || !pointer(input) ||
           !read(rig+a::evaluated_view,out.view) || out.view!=input ||
           !read(core+a::core_joint_count,allocated_count) ||
           !read(out.view+a::input_joint_count,out.count) ||
           out.count<1 || out.count>1024 || out.count!=allocated_count ||
           !read(rig+a::skeleton,out.skeleton) || !pointer(out.skeleton) ||
           !read(core+a::core_skeleton,writer_map) || writer_map!=out.skeleton ||
           !read(out.skeleton,type) || type!=base+a::skeleton_type ||
           !read(type+a::skeleton_parent_slot,method) || method!=base+a::skeleton_parent ||
           !read(type+a::skeleton_count_slot,method) || method!=base+a::skeleton_count_getter ||
           !read(out.skeleton+a::skeleton_count,skeletal_count) ||
           !read(rig+a::root_index,out.root) || !read(rig+a::mapping_count,out.mapping_count) ||
           out.mapping_count<1 || out.mapping_count>out.count || out.mapping_count!=skeletal_count ||
           out.root<0 || out.root>=out.count ||
           !read(rig+a::root_record,out.record) || !pointer(out.record) ||
           !read(rig+a::records,out.records) || !pointer(out.records) ||
           !read(out.records,begin) || begin!=out.record ||
           !read(out.records+sizeof(std::uintptr_t),end) || end<begin ||
           (end-begin)%a::record_size || (end-begin)/a::record_size!=24)return std::nullopt;
        std::array<unsigned char,16> name{};
        std::array<float,4> rotation{},translation{};
        if(!read(out.record,name) || name!=a::root_name ||
           !read(out.record+a::record_rotation,rotation) ||
           !read(out.record+a::record_translation,translation) ||
           rotation!=std::array<float,4>{0,0,0,1} ||
           translation!=std::array<float,4>{})return std::nullopt;
        // Read the same bounded key search as the authenticated native parent
        // getter. Never call a borrowed skeletal interface or trust an index
        // based only on a content label.
        std::uintptr_t node{};const auto head=out.skeleton+a::tree_head;
        if(!read(out.skeleton+a::tree_root,node))return std::nullopt;
        auto candidate=head;std::int32_t candidate_key{-1};
        std::array<std::uintptr_t,64> visited{};unsigned visits{};
        while(node) {
            if(!pointer(node) || node==head || visits==visited.size() || visits>=static_cast<unsigned>(out.mapping_count))return std::nullopt;
            for(unsigned i=0;i<visits;++i)if(visited[i]==node)return std::nullopt;
            visited[visits++]=node;std::int32_t key{};
            if(!read(node+a::tree_key,key) || key<0 || key>=out.count)return std::nullopt;
            if(key>=out.root) {
                candidate=node;candidate_key=key;
                if(!read(node+sizeof(std::uintptr_t),node))return std::nullopt;
            } else if(!read(node,node))return std::nullopt;
        }
        if(candidate==head || candidate_key!=out.root ||
           !read(candidate+a::tree_parent,out.parent) || out.parent<0 ||
           out.parent>=out.count || out.parent==out.root)return std::nullopt;
        out.parent_node=candidate;
        if(!read(out.view,out.matrices) || !pointer(out.matrices) ||
           !read(out.matrices+static_cast<std::uintptr_t>(out.root)*a::transform_size,out.evaluated) ||
           !read(out.view+a::input_local_matrices,out.local_matrices) || !pointer(out.local_matrices) ||
           out.local_matrices==out.matrices ||
           !read(out.local_matrices+static_cast<std::uintptr_t>(out.root)*a::transform_size,out.local_root) ||
           !read(rig+a::inverse_calibration,out.calibration) ||
           !read(rig+a::calibrated_root,out.calibrated) ||
           !transform(out.evaluated) || !transform(out.local_root) ||
           !transform(out.calibration) || !transform(out.calibrated))return std::nullopt;
        // This source constructor uses identity calibration. Refuse another
        // convention instead of silently assigning it the same frame.
        for(unsigned i=0;i<4;++i)for(unsigned k=0;k<3;++k) {
            const float expected=i==k?1.f:0.f;
            if(std::abs(out.calibration[i*4+k]-expected)>.00001f ||
               std::abs(out.calibrated[i*4+k]-out.evaluated[i*4+k])>.002f)return std::nullopt;
        }
        // 1016019..10160B8 publishes the local SRT directly in the second
        // array without the composed physics frame or board adjustment.
        // The sparse map need not publish the root's parent in either array.
        const std::array outputs{&out.local_x,&out.local_y,&out.local_z};
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
            (*outputs[i])[j]=out.local_root[i*4+j];
        return out;
    };
    const auto first=snapshot(),second=snapshot();
    return current() && first && second && *first==*second?first:std::nullopt;
}
}
