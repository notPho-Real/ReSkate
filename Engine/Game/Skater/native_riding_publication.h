#pragma once
#include "Engine/Game/Build/20260929/animation_values.h"
#include <optional>

namespace dingosdk {
// Readback of the existing animation-to-physics input publication. These are
// correlated copies, not independent stance confirmations or physical feet.
struct NativeRidingPublication {
    std::uintptr_t packet{};
    bool board_relative{},mirrored{},preferred_mirroring{},fakie{};
    bool matches(bool animation_mirrored,bool board_backwards,bool preferred_goofy,bool riding_fakie) const noexcept {
        return board_relative==(board_backwards!=animation_mirrored) && mirrored==animation_mirrored &&
            preferred_mirroring==(preferred_goofy?animation_mirrored:!animation_mirrored) && fakie==riding_fakie;
    }
};
// The caller supplies the authenticated local owner and original physics-step
// lifetime. Repeated reads reject an observed publication boundary; they do not
// turn an arbitrary external memory poll into an atomic physics observation.
template<class Reader>
std::optional<NativeRidingPublication> read_native_riding_publication(Reader&& read,
        std::uintptr_t core,std::uintptr_t context) noexcept {
    namespace a=game::build::v20260929::animation_values;
    const auto pointer=[](std::uintptr_t p){return p>=0x10000 && p<0x00007fffffff0000ULL && !(p&7);};
    struct Snapshot {
        std::uintptr_t packet{},root{},exported{};
        std::array<std::uint8_t,5> flags{};
        std::array<std::uint8_t,3> exports{};
        std::array<std::uint32_t,4> context{};
        bool operator==(const Snapshot&) const=default;
    } before,after;
    const auto sample=[&](Snapshot& value) {
        return read(core+a::frame_source,value.packet) && pointer(value.packet) &&
            read(core+a::state_root,value.root) && pointer(value.root) &&
            read(value.root+a::export_state,value.exported) && pointer(value.exported) &&
            read(value.packet+a::frame_flags,value.flags) && read(value.exported+a::exported_flags,value.exports) &&
            read(context+a::basis_context,value.context[0]) && read(context+a::mirrored_context,value.context[1]) &&
            read(context+a::preferred_mirroring_context,value.context[2]) && read(context+a::frame_context,value.context[3]);
    };
    if(!pointer(core) || !pointer(context) || !sample(before))return std::nullopt;
    const auto& f=before.flags;const auto& c=before.context;
    if(f[0]>1 || f[2]>1 || f[3]>1 || f[4]>1 ||
       (f[0]!=0)!=((c[0]&a::basis_mask)!=0) || (f[2]!=0)!=((c[1]&a::mirrored_mask)!=0) ||
       (f[3]!=0)!=((c[2]&a::preferred_mirroring_mask)!=0) || (f[4]!=0)!=((c[3]&a::native_mask)!=0) ||
       before.exports!=std::array<std::uint8_t,3>{f[4],f[2],f[3]} || !sample(after) || after!=before)return std::nullopt;
    return NativeRidingPublication{before.packet,f[0]!=0,f[2]!=0,f[3]!=0,f[4]!=0};
}
}
