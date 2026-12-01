#pragma once
#include "native_bool_commit.h"
#include "Engine/Game/Build/20260929/arcade_held_flip.h"
#include "Engine/Game/Build/20260929/effects.h"
#include "Engine/Game/Build/20260929/native_pose.h"

namespace dingosdk {
using NativePropertyGuid=std::array<std::uint32_t,4>;
// The caller holds the guarded resident-compartment lease and original local animation job.
// Lookup names alone cannot identify a writable per-player property. Require
// the exported GUID, own resident compartment and exact Boolean descriptor.
template<class Reader>
bool native_resident_bool_identity(Reader&& read,std::uintptr_t base,
        std::uintptr_t descriptor,const NativePropertyGuid& expected) noexcept {
    namespace a=game::build::v20260929::animation_values;
    namespace c=game::build::v20260929::arcade_held_flip;
    namespace e=game::build::v20260929::effects;
    NativePropertyGuid guid{};std::uint16_t compartment{};std::uintptr_t type{},secondary{};
    return native_tag_binding_detail::pointer(base) && native_tag_binding_detail::pointer(descriptor) &&
        expected!=NativePropertyGuid{} && read(descriptor-c::asset_guid_prefix,guid) && guid==expected &&
        read(descriptor+e::asset_compartment,compartment) && game::build::v20260929::native_pose::resident_compartment(compartment) &&
        read(descriptor+a::type,type) && type==base+a::bool_type &&
        read(descriptor+a::secondary_type,secondary) && secondary==base+a::bool_secondary;
}
template<class Reader,class Current,class Resolve>
std::optional<bool> read_native_resident_bool(Reader&& read,Current&& current,Resolve&& resolve,
        std::uintptr_t base,std::uintptr_t view,const NativePropertyGuid& expected) noexcept {
    if(!current())return std::nullopt;
    const auto descriptor=resolve();
    if(!current() || !native_resident_bool_identity(read,base,descriptor,expected))return std::nullopt;
    const auto result=read_native_bool_view(read,base,descriptor,view);
    if(!current() || !native_resident_bool_identity(read,base,descriptor,expected))return std::nullopt;
    return result;
}
template<class Reader,class Calls,class Current,class Resolve>
NativeBoolCommitReceipt commit_native_resident_bool(Reader&& read,Calls& calls,Current&& current,
        Resolve&& resolve,NativeBoolCommit& commit,std::uintptr_t base,std::uintptr_t view,
        const NativePropertyGuid& expected,std::uint64_t serial,bool source,bool target) noexcept {
    // NativeBoolCommit consumes the serial even when the current job or asset
    // refuses. A failed request must not become a delayed write on a later job.
    const auto descriptor=current()?resolve():std::uintptr_t{};
    return commit.publish(read,calls,[&] {
        return current() && native_resident_bool_identity(read,base,descriptor,expected);
    },base,descriptor,view,serial,source,target);
}
}
