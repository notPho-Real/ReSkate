#pragma once
#include "arcade_input_policy.h"
#include "Engine/Game/World/surface_patch.h"
#include <array>
#include <cmath>
#include <cstdint>

namespace dingosdk::arcade_mode {
using SurfaceGeometryVector = surface_probe::Vec;
using SurfaceGeometryBody = surface_probe::Shape;
using SurfaceGeometryWorldOwner = surface_probe::OwnerStamp;
using SurfaceGeometryPhase = surface_probe::Phase;
using SurfaceGeometryContext = surface_probe::Context<InputNativeContext>;
using SurfaceGeometrySegment = surface_probe::Segment;
// Center, left, right, back, front. Only downward segment intersections count.
struct SurfaceGeometryRequest { std::array<SurfaceGeometrySegment, 5> segments; };
using SurfaceGeometrySample=surface_patch::Sample<SurfaceGeometryContext>;
using SurfaceGeometryTrace=surface_patch::Trace;
namespace surface_geometry_detail=surface_patch::detail;
}
