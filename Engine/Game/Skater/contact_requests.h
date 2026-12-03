#pragma once
#include "Engine/Game/Build/20260929/arcade_wall_contact.h"
#include "Engine/Game/Build/20260929/no_bail.h"
#include <algorithm>
#include <array>

// Read-only native request eligibility. The caller authenticates the supported
// image/contracts and current local owner; this grants no input or physics write.
namespace dingosdk::skater_control {
template<class Read,class Owner>
bool contact_requests_clear(Read&& read,const Owner& owner,std::uintptr_t collector) noexcept {
    namespace c=game::build::v20260929::arcade_wall_contact;
    namespace bail=game::build::v20260929::no_bail;
    std::uintptr_t current{},context{};
    std::array<std::uint8_t,c::collector_flag_count> flags{};
    std::uint32_t count{},impact{},animation{};
    return collector && read(owner.core+c::core_causes,current) && current==collector &&
        read(collector+c::collector_context,context) && context==owner.context &&
        read(collector+c::collector_flags,flags) &&
        std::all_of(flags.begin(),flags.end(),[](auto flag){return flag==0;}) &&
        read(collector+c::collector_count,count) && count==0 &&
        read(owner.context+bail::body_contact_context_offset,impact) &&
        !(impact&(bail::body_contact_context_mask|bail::impact_request_mask)) &&
        read(owner.context+bail::animation_request_offset,animation) && !(animation&bail::animation_request_mask);
}
}
