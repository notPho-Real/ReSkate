#pragma once
#include "arcade_custom_flatland.h"
#include "arcade_native_wall_contact.h"
#include <string_view>
namespace dingosdk::arcade_mode {
inline FlatlandSurface flatland_surface_kind(std::string_view name) noexcept {
    if(name=="Asphalt" || name=="Roofing_Asphalt" || name=="Earth" || name=="Grass" ||
       name=="Gravel" || name=="Sand" || name=="Concrete_Rough" || name=="Rubber" ||
       name=="Wood_Thin_Rough" || name=="Wood_Thick_Rough" || name=="Metal_Grate" ||
       name=="Metal_DiamondPlate")return FlatlandSurface::rough;
    if(name=="Wood_Thin_Smooth" || name=="Wood_Thick_Smooth" || name=="Plastic")return FlatlandSurface::sealed;
    if(name=="Metal" || name=="Metal_Thin" || name=="Metal_Rail" || name=="Marble" || name=="Glass")
        return FlatlandSurface::slick;
    if(name=="Default" || name=="Concrete" || name=="Brick" || name=="Bedrock")return FlatlandSurface::ordinary;
    return FlatlandSurface::unknown;
}
class FlatlandSurfaceJoin {
    NativeInputFrame previous_{};
    std::uint64_t serial_{};
public:
    FlatlandSurfaceEvidence observe(const NativeInputFrame& frame,
            const native_wall_contact::SupportMaterial& support) noexcept {
        if(frame.owner!=previous_.owner || frame.owner_generation!=previous_.owner_generation){previous_={};serial_=0;}
        if(!frame.valid || frame.physics_step<=previous_.physics_step) return {};
        const auto previous=previous_;const auto serial=serial_;
        previous_=frame;serial_=support.serial;
        if(!native_contacts::same_material_step(support,previous,frame,serial))return {};
        const auto kind=flatland_surface_kind(support.material.label());
        return {kind,frame.owner,frame.owner_generation,frame.contact_generation,frame.physics_step,
            kind!=FlatlandSurface::unknown};
    }
};
}
