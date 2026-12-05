#pragma once
#include "Engine/Game/Build/20260929/launch_selection.h"
#include <cmath>
#include <optional>

namespace dingosdk {
using NativeLaunchGuid=game::build::v20260929::launch_selection::Guid;
// The caller owns the original evaluation/commit callback and independently
// authenticates this local view against its original-physics owner receipt.
struct NativeLaunchScope {
    std::uintptr_t ptm{},context{},view{};
    bool operator==(const NativeLaunchScope&) const=default;
};
struct NativeLaunchPtmObservation {
    NativeLaunchScope scope{};
    std::uintptr_t asset{};
    NativeLaunchGuid asset_guid{};
    float tick{},duration{};
    bool operator==(const NativeLaunchPtmObservation&) const=default;
};
// Selection identity only. No CurrentFlip, parent parity, effective pose,
// advancement, completion or consumer-interpretation authority is represented.
struct NativeLaunchSelectionObservation {
    NativeLaunchPtmObservation ptm{};
    std::uintptr_t result{},path{},database{},clips{},clip{},sequence{};
    NativeLaunchGuid database_guid{},sequence_guid{};
    std::uint32_t key{},clip_index{},sample_index{};
    bool selection_mirrored{};
    bool operator==(const NativeLaunchSelectionObservation&) const=default;
};
namespace native_launch_detail {
namespace a=game::build::v20260929::launch_selection;
// Keep room for every bounded field read, including the PTM asset field.
inline bool address(std::uintptr_t value) noexcept {
    return value>=0x10000 && value<0x00007ffffffe0000ULL;
}
inline bool pointer(std::uintptr_t value) noexcept {return address(value) && !(value&7);}
inline bool guid(const NativeLaunchGuid& value) noexcept {
    for(auto byte:value)if(byte)return true;
    return false;
}
template<class Reader>
bool contracts_match(Reader&& read,std::uintptr_t base) noexcept {
    if(!pointer(base) || !address(base+a::sequence_type))return false;
    for(const auto& pin:a::contracts) {
        auto bytes=pin.bytes;
        if(!read(base+pin.rva,bytes) || bytes!=pin.bytes)return false;
    }
    return true;
}
template<class Reader>
std::optional<NativeLaunchPtmObservation> ptm_snapshot(Reader&& read,std::uintptr_t base,
        NativeLaunchScope scope,const NativeLaunchGuid& expected_asset) noexcept {
    if(!pointer(scope.ptm) || !pointer(scope.context) || !pointer(scope.view) || !guid(expected_asset))return {};
    NativeLaunchPtmObservation out;out.scope=scope;
    std::uintptr_t type{},view{};
    if(!read(scope.context+a::evaluation_view,view) || view!=scope.view ||
       !read(scope.ptm,type) || type!=base+a::ptm_type ||
       !read(scope.ptm+a::ptm_asset,out.asset) || !pointer(out.asset) ||
       !read(out.asset-a::guid_prefix,out.asset_guid) || out.asset_guid!=expected_asset ||
       !read(scope.ptm+a::tick,out.tick) || !std::isfinite(out.tick) ||
       !read(scope.ptm+a::duration,out.duration) || !std::isfinite(out.duration))return {};
    // Finite initialization sentinels are retained as observations. No duration
    // threshold or positive tick is promoted into proof of animation execution.
    return out;
}
}
// current() must revalidate the live callback scope AND the local native owner;
// it must not renew the original physics timestamp. Both checks occur without
// this helper taking locks, retaining native objects or invoking native code.
template<class Reader,class Current>
std::optional<NativeLaunchPtmObservation> read_native_launch_ptm(
        Reader&& read,Current&& current,std::uintptr_t base,NativeLaunchScope scope,
        const NativeLaunchGuid& expected_asset) noexcept {
    if(!current() || !native_launch_detail::contracts_match(read,base))return {};
    const auto before=native_launch_detail::ptm_snapshot(read,base,scope,expected_asset);
    const auto after=native_launch_detail::ptm_snapshot(read,base,scope,expected_asset);
    if(!before || !after || *before!=*after || !current())return {};
    return before;
}
template<class Reader,class Current>
std::optional<NativeLaunchSelectionObservation> read_native_launch_selection(
        Reader&& read,Current&& current,std::uintptr_t base,NativeLaunchScope scope,
        std::uintptr_t path,std::uintptr_t result,const NativeLaunchGuid& expected_asset,
        const NativeLaunchGuid& expected_database) noexcept {
    namespace a=game::build::v20260929::launch_selection;
    using native_launch_detail::pointer;
    if(!current() || !native_launch_detail::contracts_match(read,base) ||
       !pointer(scope.ptm) || path!=scope.ptm+a::motion_path || !pointer(result) ||
       !native_launch_detail::guid(expected_database))return {};
    const auto snapshot=[&]() -> std::optional<NativeLaunchSelectionObservation> {
        NativeLaunchSelectionObservation out;
        const auto ptm=native_launch_detail::ptm_snapshot(read,base,scope,expected_asset);
        if(!ptm)return {};
        out.ptm=*ptm;out.path=path;out.result=result;
        std::uintptr_t tagged_clip{},tagged_sequence{},type{};
        if(!read(result+a::result_key,out.key) || out.key==a::no_selection ||
           !read(result+a::result_database,out.database))return {};
        // EF2FF8 loads this pointer and EF3013 dereferences it unchanged.
        // Only the clip and sequence references below carry the EBX tag.
        if(!pointer(out.database) ||
           !read(out.database-a::guid_prefix,out.database_guid) || out.database_guid!=expected_database ||
           !read(out.database+a::database_clips,out.clips) || !native_launch_detail::address(out.clips))return {};
        out.clip_index=(out.key>>a::clip_shift)&a::clip_mask;
        out.sample_index=(out.key>>a::sample_shift)&a::sample_mask;
        out.selection_mirrored=(out.key&a::mirror_mask)!=0;
        // The table address is raw: preserve bit2, unlike tagged EBX objects.
        // Native EF2F70 directly indexes this table with the key. Its length has
        // not been authenticated: read exactly one native-selected slot, never
        // enumerate, invent a count, or treat this as an arbitrary key API.
        if(!read(out.clips+a::clip_stride*out.clip_index,tagged_clip))return {};
        out.clip=tagged_clip&~a::object_tag;
        if(!pointer(out.clip) || !read(out.clip,type) || type!=base+a::clip_type ||
           !read(out.clip+a::clip_sequence,tagged_sequence))return {};
        out.sequence=tagged_sequence&~a::object_tag;
        if(!pointer(out.sequence) || !read(out.sequence,type) || type!=base+a::sequence_type ||
           !read(out.sequence-a::guid_prefix,out.sequence_guid) || !native_launch_detail::guid(out.sequence_guid))return {};
        return out;
    };
    const auto before=snapshot(),after=snapshot();
    if(!before || !after || *before!=*after || !current())return {};
    return before;
}
}
