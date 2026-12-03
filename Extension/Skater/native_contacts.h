#pragma once
#include "no_bail.h"
#include "Engine/Game/Skater/contact_sample.h"
#include "Engine/Game/Skater/native_control_state.h"
#include "Engine/Game/World/body_hit_identity.h"
#include "Engine/Game/World/surface_probe.h"
#include "Engine/Game/World/contact_material_read.h"
#include <array>

// Authenticated native contact observations. No action, collision response,
// controller replacement or plugin memory access belongs to this service.
namespace dingosdk::native_contacts {
// Local request/impact observation, independent of any gameplay mode or subscription.
// Does not override a cause, contact, animation request or collision result.
bool motion_uncontested(const NoBailSkater&) noexcept;
using Vec=std::array<float,3>;
enum class Source : std::uint8_t { rig, board };
struct Contact {
    body_hit_identity::NativeHandle shape{},body{};
    Vec point{},normal{};
    std::uintptr_t other_entity{},world_store{};
    std::uint32_t bone{},kind{},categories{},packed_material{};
    bool identity_valid{},categories_known{},static_body{};
    bool operator==(const Contact&) const = default;
    // Static body is a native mobility fact. It does not exclude rails, prove
    // a wall-sized surface, or authorize a rebound by itself.
};
struct Snapshot {
    NoBailSkater owner{};
    std::uint64_t serial{},sampled_at{},source_serial{};
    std::uint32_t state{};
    std::uint32_t physics_thread{};
    Source source{Source::rig};
    std::uint32_t state_after{};
    Vec velocity_after{};
    bool after_valid{};
    float seconds{};
    Vec velocity{};
    std::array<Contact,64> contacts{};
    std::size_t count{};
    bool valid{};
    // Rig summaries are reset and rebuilt by the original contact processor.
    // Link its completed publication to the board publication it followed.
    std::uint64_t board_serial{};
    std::uintptr_t summaries{};
    std::array<float,8> impacts{};
    bool processed{};
    bool body_report_known{},body_report{};
    std::array<std::array<float,4>,24> pose_before{};
    bool pose_before_valid{};
};
struct SupportMaterial {
    NoBailSkater owner{};
    contact_material_read::Material material{};
    std::uint64_t serial{},sampled_at{};
    float seconds{};
    bool valid{};
};
// Internal, read-only resolver for a completed original board publication.
// The caller fences its subscription/publication before and after this read.
// Only current static flat wheel support on the producing physics thread is
// eligible; labels are resolved through the live world's authenticated grid.
SupportMaterial flat_support_material(const Snapshot&,const NoBailSkater&,std::uint64_t now) noexcept;
SupportMaterial support_material(std::uint64_t subscription,const NoBailSkater&,std::uint64_t now) noexcept;
inline bool same_material_step(const SupportMaterial& support,const skater_control::Frame& previous,
        const skater_control::Frame& current,std::uint64_t previous_serial) noexcept {
    const auto& owner=support.owner;
    return previous.valid && current.valid && current.physics_step>previous.physics_step &&
        previous.owner==current.owner && previous.owner_generation==current.owner_generation &&
        support.valid && support.serial && support.serial!=previous_serial &&
        skater_control::Owner{owner.base,owner.entity,owner.core,owner.context,owner.rig}==current.owner &&
        support.sampled_at>=previous.sampled_at && support.sampled_at<=current.sampled_at &&
        current.sampled_at>=previous.sampled_at && current.sampled_at-previous.sampled_at<=150 &&
        std::isfinite(support.seconds) && std::abs(support.seconds-current.physics_seconds)<=1e-6f;
}
inline bool same_riding_contact_records(const Snapshot& published,const Snapshot& current) noexcept {
    if(!published.valid || !published.after_valid || !current.valid || !current.after_valid ||
       published.source!=Source::board || current.source!=Source::board ||
       published.owner!=current.owner || published.state!=published.state_after ||
       current.state!=current.state_after || current.state!=published.state ||
       (published.state!=100 && published.state!=103) ||
       !published.count || published.count>published.contacts.size() || current.count!=published.count)return false;
    for(std::size_t i=0;i<published.count;++i)
        if(published.contacts[i]!=current.contacts[i])return false;
    return true;
}

using Listener=void (*)(std::uint64_t,const Snapshot&) noexcept;
// Native C++ consumers only. An empty snapshot invalidates a previous board
// publication before the original processor runs. Callbacks run outside the
// service lock; consumers must reject a callback from their retired token.
// At most eight readers. Zero means unavailable/exhausted; tokens never reuse.
// All subscriptions must be released on consumer shutdown or owner replacement.
bool start(std::uintptr_t image_base) noexcept;
std::uint64_t acquire(Listener listener=nullptr) noexcept;
void release(std::uint64_t subscription) noexcept;
Snapshot riding_support(std::uint64_t subscription,const NoBailSkater&,std::uint64_t now) noexcept;
// Completed board response facts for riding or AIR. AIR publications retain
// producing-thread affinity; only riding has the verified passive cross-worker
// readback contract. This observation grants no contact-response ownership.
Snapshot completed_response(std::uint64_t subscription,const NoBailSkater&,std::uint64_t now) noexcept;
// Copied facts for original physics history; native pointers never cross this
// boundary. Not an admission token or a substitute for current support checks.
skater_control::ContactSample sample(std::uint64_t subscription,const NoBailSkater&,std::uint64_t now) noexcept;

// Internal shared authenticated readers, also used by the rig-contact adapter.
namespace detail {
bool qualify(Contact&) noexcept;
// Internal query readers: copied native identities only, never plugin handles.
// Every call requalifies shape/body generations and the complete owner stamp.
// Local exclusions additionally require fingerprinted reciprocal component ownership.
bool static_world_owner(const surface_probe::Shape&,surface_probe::OwnerStamp&) noexcept;
bool local_component_owner(const surface_probe::Shape&,std::uintptr_t entity,
    surface_probe::OwnerStamp&) noexcept;
bool capture_raw(Snapshot&,std::uintptr_t vector,std::size_t body_count) noexcept;
bool begin_snapshot(Snapshot&,const NoBailSkater&,float seconds,Source) noexcept;
std::uintptr_t owned_board(const NoBailSkater&) noexcept;
std::uintptr_t board_vector(std::uintptr_t board) noexcept;
}
}
