#pragma once
#include "physics_state_read.h"
#include "Engine/Game/Build/20260929/flip_motion_entry.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace dingosdk::skater_control::flip_motion {
template<class ReadState,class SameOwner>
bool sample_airborne(ReadState&& read_state,SameOwner&& same_owner) noexcept {
    // The ordinary bridge shares the grab/held-flip current-read contract.
    // A transient zero must not retire its already-airborne lease before the
    // queued immediate flip reaches the native selection callback.
    const auto phase=game::skater::read_current_physics_state(read_state,same_owner);
    return phase.known() && (phase.state==200 || phase.state==201);
}
using Guid = std::array<std::uint8_t, 16>;
namespace entry_layout = game::build::v20260929::flip_motion_entry;
inline constexpr auto pop_guid=entry_layout::pop_guid;
inline constexpr auto jump_guid=entry_layout::jump_guid;
struct MotionEntry {
    std::uint32_t key{};
    float tick{};
    float pop_end{};
    std::uintptr_t clip{};
};
inline bool ordinary_flip(std::int32_t id) noexcept {
    switch (id) {
    case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
    case 10: case 11: case 12: case 13: case 14: case 15:
    case 17: case 18: case 19: case 20: case 21: case 22: case 23: case 24:
    case 25: case 26: case 27: case 28: case 29: case 30:
    case 36: case 37: case 38: case 39: return true;
    default: return false;
    }
}

// The caller owns a newly selected, local TrickLaunch PTM evaluation. Preserve
// its database, selected sequence and mirror bit. Change only the sample used
// by the native motion commit, before it initializes path, pose and actor tags.
// RVA ef2f70 uses these samples to initialize/reuse and release native actors;
// setting the controller's phase afterward is overwritten by its motion path.
template<class Reader>
std::optional<MotionEntry> post_pop_entry(Reader&& read, std::uintptr_t base,
                                        std::uintptr_t result) noexcept {
    auto pointer = [&](std::uintptr_t at, std::uintptr_t& value) {
        if (!read(at,value)) return false;
        value &= ~entry_layout::object_tag_mask;
        return value >= 0x10000 && value < 0x00007fffffff0000ULL;
    };
    auto array = [&](std::uintptr_t at, std::uintptr_t& data, std::uint32_t& count,
                     std::uint32_t maximum) {
        // Array payloads may be only four-byte aligned; bit 2 belongs to
        // their address, unlike tagged EBX object references.
        if (!read(at,data) || data<0x10000 || data>=0x00007fffffff0000ULL ||
            !read(data-entry_layout::array_count_back,count)) return false;
        count &= entry_layout::array_count_mask;
        return count && count <= maximum;
    };
    std::uint32_t key{}; std::uintptr_t database{}, clips{}, clip{}, vtable{}, sequence{};
    if (!read(result,key) || key==entry_layout::invalid_key || !pointer(result+entry_layout::result_database,database) ||
        !pointer(database+entry_layout::database_clips,clips) || !pointer(clips+entry_layout::pointer_stride*((key>>entry_layout::clip_key_shift)&entry_layout::clip_key_mask),clip) ||
        !read(clip,vtable) || vtable!=base+entry_layout::clip_vtable || !pointer(clip+entry_layout::clip_sequence,sequence) ||
        !read(sequence,vtable) || vtable!=base+entry_layout::sequence_vtable) return {};
    std::uintptr_t actors{}; std::uint32_t actor_count{};
    if (!array(sequence+entry_layout::sequence_actors,actors,actor_count,4)) return {};
    float end=0; unsigned found=0;
    for (std::uint32_t a=0;a<actor_count;++a) {
        std::uintptr_t actor{}, set{}, collections{}; std::uint32_t collection_count{};
        if (!pointer(actors+entry_layout::pointer_stride*a,actor) || !read(actor,vtable) || vtable!=base+entry_layout::actor_vtable ||
            !pointer(actor+entry_layout::actor_set,set) || !array(set+entry_layout::set_collections,collections,collection_count,16)) return {};
        for (std::uint32_t c=0;c<collection_count;++c) {
            std::uintptr_t collection{}, tags{}; std::uint32_t tag_count{};
            if (!pointer(collections+entry_layout::pointer_stride*c,collection) || !array(collection+entry_layout::collection_tags,tags,tag_count,128)) return {};
            for (std::uint32_t t=0;t<tag_count;++t) {
                std::uintptr_t tag{}, state{}; Guid guid{};
                if (!pointer(tags+entry_layout::pointer_stride*t,tag) || !read(tag,vtable)) return {};
                if (vtable!=base+entry_layout::boolean_tag_vtable) continue; // BoolGameStateTagAsset
                if (!pointer(tag+entry_layout::tag_state,state)) continue; // Unbound tag.
                if (!read(state-entry_layout::asset_guid_back,guid)) return {};
                const unsigned bit=guid==pop_guid ? 1u : guid==jump_guid ? 2u : 0u;
                if (!bit) continue;
                float start{}, duration{}; std::uint16_t flags{};
                std::uint32_t value{}; std::uintptr_t enable{};
                if (!read(tag+entry_layout::tag_start,start) || !read(tag+entry_layout::tag_duration,duration) || !read(tag+entry_layout::tag_flags,flags) ||
                    !read(tag+entry_layout::tag_enable,enable) || !read(tag+entry_layout::tag_value,value) || enable || value!=1 ||
                    (flags&entry_layout::scaled_tag_flags) || !std::isfinite(start) || !std::isfinite(duration) ||
                    start<0 || start>=60 || duration<=0 || duration>=15) return {};
                // Native tag helpers 11f6410/11f6250: unscaled start and duration.
                if (start+duration>end) end=start+duration;
                found|=bit;
            }
        }
    }
    if (found!=3) return {};
    std::uintptr_t samples{}; std::uint32_t count{};
    if (!array(clip+entry_layout::clip_samples,samples,count,1024)) return {};
    const auto selected=(key>>entry_layout::sample_key_shift)&entry_layout::sample_key_mask;
    float selected_tick{};
    if (selected>=count || !read(samples+entry_layout::sample_stride*selected+entry_layout::sample_tick,selected_tick) ||
        !std::isfinite(selected_tick)) return {};
    if (selected_tick>end) return {}; // Native selection already passed pop.
    float previous=-1;
    for (std::uint32_t i=0;i<count;++i) {
        float tick{};
        if (!read(samples+entry_layout::sample_stride*i+entry_layout::sample_tick,tick) || !std::isfinite(tick) || tick<previous) return {};
        previous=tick;
        // The ending tick is inclusive: starting at end re-fires Pop/Jump.
        if (tick>end) {
            if (tick>end+4) return {};
            return MotionEntry{(key&~entry_layout::sample_key_field)|(i<<entry_layout::sample_key_shift),tick,end,clip};
        }
    }
    return {};
}
}
