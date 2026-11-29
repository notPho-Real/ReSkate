#pragma once
#include "Engine/Game/Build/20260929/animation_values.h"
#include <optional>

namespace dingosdk {
// Only the native zero-key-type path is established here. An allocated but
// unoccupied property may inherit a value from a parent model; absence there
// must not be replaced by an asset default. This never executes native code.
template<class Reader>
std::optional<bool> read_native_bool_default(Reader&& read, std::uintptr_t base,
                                             std::uintptr_t descriptor) noexcept {
    namespace layout=game::build::v20260929::animation_values;
    const auto pointer=[](std::uintptr_t p) { return p>=0x10000 && p<0x00007fffffff0000ULL && !(p&7); };
    std::uintptr_t type{},secondary{},table{},getter{};
    std::uint32_t key{},after{};
    std::uint8_t value{};
    std::array<unsigned char,5> prefix{};
    if(!pointer(base) || !pointer(descriptor) ||
       !read(descriptor+layout::type,type) || type!=base+layout::bool_type ||
       !read(descriptor+layout::secondary_type,secondary) || secondary!=base+layout::bool_secondary ||
       !read(descriptor+layout::key,key) || (key>>24) ||
       !read(descriptor,table) || !pointer(table) ||
       !read(table+layout::bool_default_slot,getter) || getter!=base+layout::bool_default_getter ||
       !read(getter,prefix) || prefix!=layout::bool_default_getter_prefix ||
       !read(descriptor+layout::bool_default,value) || value>1 ||
       !read(descriptor+layout::key,after) || after!=key) return std::nullopt;
    return value!=0;
}
}
