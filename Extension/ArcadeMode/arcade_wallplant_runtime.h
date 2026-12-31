#pragma once
#include "arcade_wallplant.h"
#include "arcade_input_dispatch.h"
#include "arcade_wallplant_geometry_admission.h"
#include <cmath>

namespace dingosdk::surface_probe { template<class Context> struct Api; }
namespace dingosdk::control_program { struct PreparedMotionRequest; }
namespace dingosdk::prepared_contact_motion { struct Prepared;struct Request; }
namespace dingosdk::arcade_mode { using SurfaceGeometryNativeApi = surface_probe::Api<SurfaceGeometryContext>; }

namespace dingosdk::arcade_mode::wallplant_runtime {
// Private migration bridge into the one existing physical hold. Only the
// fixed original-preparation consumer may supply this authenticated result;
// plugins cannot construct native geometry or invoke these functions.
bool external_active() noexcept;
bool external_input(control_program::PreparedMotionRequest&) noexcept;
std::uint64_t adopt_prepared(const prepared_contact_motion::Prepared&,
    const prepared_contact_motion::Request&) noexcept;
void observe_external(const NativeInputFrame&) noexcept;
void cancel_external() noexcept;
// Observation only. The caller fills this receipt without logging or taking a
// diagnostic lock; enqueue only after its admission decision and scope teardown.
struct MotionDiagnostic {
    NativeInputFrame native{};
    std::uint64_t started{},finished{},token{};
    std::uint32_t request_word{},animation{};
    const char* reason{"exception"};
    const char* geometry_reason{"not_queried"};
    SurfaceGeometryTrace trace{};
};
void motion_diagnostic(const MotionDiagnostic&) noexcept;
void tick(std::uintptr_t base,bool gameplay) noexcept;
void observe_physics(const NativeInputFrame&) noexcept;
// Admission lives only on the native AIR position-preparation call stack.
// End discards unconsumed evidence; another thread or later callback cannot
// borrow it. A successful hold retains its own independently checked owner.
std::uint64_t begin_motion(const NativeInputFrame&,std::uint64_t now) noexcept;
bool motion_current(std::uint64_t,const NativeInputFrame&) noexcept;
void end_motion(std::uint64_t) noexcept;
void publish_motion_geometry(std::uint64_t,const SurfaceGeometryNativeApi&,const SurfaceGeometryContext&,
    const NativeInputFrame&,SurfaceGeometryVector root,SurfaceGeometryVector up,SurfaceGeometryVector velocity,
    const SurfaceGeometrySample& ground,std::span<const SurfaceGeometryVector> supports,
    MotionDiagnostic* diagnostic=nullptr) noexcept;
// Kept for the native observer callback: this alternative refuses late
// collision admission and enters exclusively through the motion scope.
bool retain_collision_before_response(const NativeInputFrame&,std::uint64_t now) noexcept;
// First support must be the revalidated native board part0 origin relative to
// root; remaining entries, if any, are additional measured support positions.
void publish_geometry(const SurfaceGeometryNativeApi&,const SurfaceGeometryContext&,
    const NativeInputFrame&,SurfaceGeometryVector root,const SurfaceGeometrySample& ground,
    std::span<const SurfaceGeometryVector> verified_support_offsets) noexcept;
InputSurfaceState surface(std::uint64_t now,const NativeInputFrame&) noexcept;
InputDisposition request(const InputRequest&,std::uint64_t now,const NativeInputFrame&) noexcept;
// How the board stands on the wall for a prepared contact: upright, still facing the way the
// skater flew in. The game keeps its own heading for the flight and puts the board back on it
// once it is let go. A board turned to the way out was spun back half a turn in two steps, at
// up to 50 rad/s: 27 recorded plants survived that, AC327 pack19 was thrown off the board.
inline SurfaceGeometryVector planted_facing(SurfaceGeometryVector forward,SurfaceGeometryVector outgoing) noexcept {
    const float level=std::hypot(forward[0],forward[2]);
    return std::isfinite(level) && level>=.35f && level<1.1f?
        SurfaceGeometryVector{forward[0]/level,0,forward[2]/level}:outgoing;
}
WallplantCommand consume(std::uint64_t now,const NativeInputFrame&,SurfaceGeometryVector velocity,
    std::uint64_t expected_input=0,const WallplantReconstructionProof* reconstruction=nullptr,
    const WallplantCollisionResponseProof* collision=nullptr,SurfaceGeometryVector forward={}) noexcept;
bool current(const WallplantCommand&,std::uint64_t now,const NativeInputFrame&,SurfaceGeometryVector velocity) noexcept;
void completed(const WallplantCommand&,bool applied) noexcept;
WallplantCommand latest_completed() noexcept;
bool begin_hold(const WallplantCommand&,std::uint64_t& now) noexcept;
bool hold_current(const WallplantCommand&,std::uint64_t& now,const NativeInputFrame&,
    bool* stale_query=nullptr) noexcept;
void finish_hold(const WallplantCommand&,bool released,std::uint64_t now) noexcept;
WallplantCommand held_command() noexcept;
std::uint64_t hold_started_at() noexcept;
bool preserves_combo(const NativeInputFrame&,std::uint64_t now) noexcept;
bool excludes_grind(const NativeInputFrame&,std::uint64_t now) noexcept;
// Read-only pending-work receipt. A zero token avoids runtime locking and all
// native reads/logging on ordinary physics updates; it grants no write rights.
struct WriterProbe {
    std::uint64_t input{},contact{},raw{};
    NativeInputFrame native{};
    std::uint64_t motion{};
};
WriterProbe writer_probe() noexcept;
// Diagnostic scope only: a retained collision can be observed before any input
// request exists. Never use this snapshot as command or selection authority.
WriterProbe retained_writer_probe() noexcept;
void retained_writer_event(const WriterProbe&,unsigned stage,const char* reason,
    std::uint32_t state,bool state_known,std::uintptr_t callback_core) noexcept;
void writer_event(const WriterProbe&,unsigned stage,const char* reason,
    std::uint32_t state,bool state_known,std::uintptr_t callback_core) noexcept;
// Retained-contact diagnostics only. This snapshot grants no geometry or input
// admission; events are ignored after its actual collision identity changes.
struct GeometryProbe {
    std::uint64_t contact{},raw{};
    NativeInputFrame native{};
};
GeometryProbe geometry_probe() noexcept;
bool geometry_probe_current(const GeometryProbe&,const NativeInputFrame&) noexcept;
void geometry_event(const GeometryProbe&,unsigned stage,const char* reason) noexcept;
// XInput/physics callers only signal; animation API remains client-thread-only.
void interrupt_animation() noexcept;
void cancel() noexcept;
}
