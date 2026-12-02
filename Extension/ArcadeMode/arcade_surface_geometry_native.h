#pragma once
#include "arcade_surface_geometry.h"
#include "arcade_vert_air.h"
#include <span>
#include "Extension/World/surface_probe.h"

namespace dingosdk::arcade_mode {
// The existing runtime owner supplies fingerprint-validated APIs and the live
// callback guard. No TLS resolution, hook installation or competing callback.
using SurfaceGeometryNativeApi = surface_probe::Api<SurfaceGeometryContext>;
VertPatch query_vert_patch(const SurfaceGeometryNativeApi&,const SurfaceGeometryContext&,
    SurfaceGeometryVector point,SurfaceGeometryVector normal,float reach,SurfaceGeometryTrace* = nullptr) noexcept;
bool query_vert_clearance(const SurfaceGeometryNativeApi&,const SurfaceGeometryContext&,
    SurfaceGeometryVector point,SurfaceGeometryVector velocity,float gravity,float seconds,
    SurfaceGeometryVector direction={}) noexcept;
// Ground patches retain exact-shape admission unless static_world_owner proves
// each contributing shape's static body incarnation. Independent bodies also
// require fingerprinted native hit vectors agreeing with the measured plane.
SurfaceGeometrySample query_surface_geometry(const SurfaceGeometryNativeApi&, const SurfaceGeometryContext&,
                                             const SurfaceGeometryRequest&, SurfaceGeometryTrace* = nullptr) noexcept;
// Bounded forward travel at a native motion-preparation boundary, followed by
// broad-wall corroboration around the same hit in its measured plane. Requires
// the existing contact-vector fingerprints. Query evidence is not a fabricated
// rigid-body contact or collision response.
SurfaceGeometrySample query_motion_wall(const SurfaceGeometryNativeApi&,const SurfaceGeometryContext&,
    SurfaceGeometryVector board,SurfaceGeometryVector up,SurfaceGeometryVector velocity,float seconds,
    SurfaceGeometryTrace* = nullptr) noexcept;
// Corroborates the broad vertical face around a qualified collision or native
// ray hit. This is geometry only; it must never create a wall-contact event.
// Coplanar static pieces retain individual authenticated shape/body/owner
// stamps. Independent pieces require matching native hit normals; every
// contributing shape is retained and revalidated with the sample.
// Motion must come from that retained collision's validated original step.
// It bounds the first ray's inward search, never predicts or moves a contact.
SurfaceGeometrySample query_wall_geometry(const SurfaceGeometryNativeApi&, const SurfaceGeometryContext&,
    SurfaceGeometryBody contacted_body, SurfaceGeometryVector point, SurfaceGeometryVector normal,
    SurfaceGeometryVector approach_velocity, float native_seconds,
    SurfaceGeometryTrace* = nullptr) noexcept;
// Finite native support-ray clearance, not a capsule/volume sweep. The caller
// supplies verified native support positions relative to root (at most 32),
// from the same guarded owner observation. The live caller currently proves
// deck part0 only, not articulated shape extents. Native collision remains enabled.
// No missing-support fallback and no transform/position write occurs here.
// board_offset is the separately validated part0 origin relative to the entity
// root. The wall distance applies to that body; target is the entity translation
// which preserves this offset. Clearance always checks both origins.
struct SurfaceGeometryAnchor {
    SurfaceGeometryVector target{};
    float displacement{};
    unsigned checked_rays{};
    bool valid{};
};
SurfaceGeometryAnchor query_wallplant_anchor(const SurfaceGeometryNativeApi&, const SurfaceGeometryContext&,
    SurfaceGeometryBody contacted_shape, SurfaceGeometryVector contact_point, SurfaceGeometryVector normal,
    SurfaceGeometryVector root, SurfaceGeometryVector board_offset,
    std::span<const SurfaceGeometryVector> body_offsets,
    SurfaceGeometryTrace* = nullptr) noexcept;
// Call only in the same supported client/park callback or same-thread scoped
// collision response contract. Never renews
// queried_at; physics/input consumers receive the copied publication only.
bool revalidate_surface_geometry(const SurfaceGeometryNativeApi&, const SurfaceGeometryContext&,
                                 const SurfaceGeometrySample&) noexcept;
}
