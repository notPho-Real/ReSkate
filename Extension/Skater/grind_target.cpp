#include "grind_target.h"
#include "no_bail.h"
#include "rail_selection.h"
#include "rail_probe.h"
#include <intrin.h>
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Game/Build/addresses.h"
#include "Engine/Game/Build/20260929/grind_target.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Engine/Game/Build/20260929/arcade_grind_transition.h"
#include "Extension/UI/Overlay/overlay.h"
#include "Extension/UI/NativeMenu/throwdown_menu.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <mutex>

namespace dingosdk::grind_target {
namespace {
namespace layout = addr::grind_target;
using Select = void (*)(std::uintptr_t, std::uintptr_t);
struct State {
    std::mutex mutex; std::atomic<Select> original{}; std::atomic<bool> ready{};
    std::string owner; std::uint64_t expires{}; std::uintptr_t core{}, context{};
    int type{}, cached_type{}; bool negative{}, cached_negative{};
    std::uintptr_t cached_object{}; std::uint64_t cached_at{};
    std::array<std::uint8_t,5> cache{};
};
State& state() { static auto* value = new State; return *value; }
bool store(std::uintptr_t at, const void* bytes, std::size_t size) {
    SIZE_T count{};
    return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(at), bytes, size, &count) && count == size;
}
bool targeted(const NoBailSkater& skater, Target& value) {
    std::uintptr_t root{}, target{}, again{}; std::uint8_t active{};
    if (!memory::peek(skater.core + layout::root, root) || !memory::peek(root + layout::target, target) ||
        !memory::peek(target + layout::targeting, active) || active > 1 ||
        !memory::peek(target + layout::direction, value.direction) || !memory::peek(root + layout::target, again) || again != target) return false;
    for (const auto v : value.direction) if (!std::isfinite(v) || std::abs(v) > 100) return false;
    value.targeting = active != 0;
    return true;
}
void native_select(std::uintptr_t object, std::uintptr_t output) {
    auto& s = state(); const auto original = s.original.load(std::memory_order_acquire);
    const auto saved_error = GetLastError();
    std::unique_lock lock(s.mutex, std::try_to_lock);
    NoBailSkater skater{}; Target target{}; std::uintptr_t context{}; std::uint32_t physics{}, flags{};
    int old_type{}; float gate{}; std::array<std::uint8_t,5> old_cache{};
    const auto now = GetTickCount64();
    const bool eligible = lock.owns_lock() && !s.owner.empty() && now < s.expires &&
        !overlay::interface_open() && multiplayer::native_throwdown_gameplay_input_allowed() &&
        no_bail_skater(skater) && skater.core == s.core && skater.context == s.context &&
        memory::peek(object + layout::context, context) && context == skater.context &&
        memory::peek(context + addr::skater_state::physics_state_offset, physics) && physics == 201 &&
        targeted(skater, target) && target.targeting &&
        memory::peek(object + layout::request_gate, gate) && std::isfinite(gate) && gate < 5 &&
        memory::peek(context + layout::requested, old_type) && old_type >= 0 && old_type <= 7 &&
        memory::peek(context + layout::request_flags, flags) &&
        memory::peek(object + layout::alignment, old_cache) && old_cache[4] <= 1;
    if (!eligible) { SetLastError(saved_error); original(object, output); return; }
    if (s.cached_object != object || s.cached_type != s.type || s.cached_negative != s.negative ||
        now < s.cached_at || now - s.cached_at > 60) s.cache = {};
    s.cached_object = object; s.cached_type = s.type; s.cached_negative = s.negative; s.cached_at = now;
    const auto requested_flags = flags | layout::requested_mask;
    const bool applied = store(object + layout::alignment, s.cache.data(), s.cache.size()) &&
        store(context + layout::requested, &s.type, sizeof(s.type)) &&
        store(context + layout::request_flags, &requested_flags, sizeof(requested_flags));
    if (!applied) {
        store(object + layout::alignment, old_cache.data(), old_cache.size());
        store(context + layout::requested, &old_type, sizeof(old_type));
        store(context + layout::request_flags, &flags, sizeof(flags));
        s.owner.clear(); s.cached_at = 0;
    }
    SetLastError(saved_error); original(object, output); const auto returned_error = GetLastError();
    if (applied) {
        float angle{};
        if (!memory::peek(object + layout::alignment, s.cache) || s.cache[4] > 1 ||
            !memory::peek(object + layout::alignment, angle) || !std::isfinite(angle) || std::abs(angle) > 180) s.cached_at = 0;
        if (!store(object + layout::alignment, old_cache.data(), old_cache.size())) s.owner.clear();
        int after{}; std::uint32_t after_flags{};
        if (memory::peek(context + layout::requested, after) && after == s.type) {
            if (!store(context + layout::requested, &old_type, sizeof(old_type))) s.owner.clear();
            if (memory::peek(context + layout::request_flags, after_flags) && (after_flags & layout::requested_mask)) {
                after_flags = (after_flags & ~layout::requested_mask) | (flags & layout::requested_mask);
                if (!store(context + layout::request_flags, &after_flags, sizeof(after_flags))) s.owner.clear();
            }
        }
    }
    SetLastError(returned_error);
}
std::atomic<std::uintptr_t> air_consumer{};
AirProposal proposal(std::uintptr_t object,std::uintptr_t output,std::uintptr_t base) noexcept {
    NoBailSkater owner{};
    namespace actors=addr::arcade_grind_transition;
    std::uintptr_t bound{},context{},actor{},table{};
    unsigned state_id{},family_id{};
    std::uint8_t selected{},active{};
    if(!object || !output || !no_bail_skater(owner) || owner.base!=base ||
       !memory::peek(owner.core+actors::active_actor,actor) || !actor ||
       !memory::peek(actor,table) || table<=base || table==base+actors::transition_vtable ||
       !memory::peek(owner.rig+layout::rig_selector,bound) || bound!=object ||
       !memory::peek(object+layout::context,context) || context!=owner.context ||
       !memory::peek(context+addr::skater_state::physics_state_offset,state_id) ||
       !memory::peek(context+layout::family,family_id) ||
       !memory::peek(object+layout::selected,selected) || selected>1 ||
       !memory::peek(output+layout::output_active,active) || active>1)return {};
    for(const auto entry:actors::contact_vtables)if(table==base+entry)return {};
    return {owner,control_program::rail_entry(owner,GetTickCount64()),state_id,family_id,selected,active,actor};
}
void select(std::uintptr_t object,std::uintptr_t output) {
    const auto base=air_consumer.load(std::memory_order_acquire);
    if(!base || reinterpret_cast<std::uintptr_t>(_ReturnAddress())!=base+layout::select_return)
        return native_select(object,output);
    const auto initial_error=GetLastError();
    const auto before=proposal(object,output,base);
#if defined(DINGOSDK_DEV_TOOLS)
    static std::atomic<std::uint64_t> selections{};
    const auto pair=selections.fetch_add(1,std::memory_order_relaxed)+1;
    if(before.owner.core)rail_probe::selection(before.owner,false,before.selected,pair,false);
#endif
    SetLastError(initial_error);
    native_select(object,output);
    const auto result_error=GetLastError();
    if(before.owner.core) {
        const auto after=proposal(object,output,base);
        bool withheld=false;
        if(deny_new_air_proposal(before,after)) {
            const std::uint8_t empty{};
            withheld=store(object+layout::selected,&empty,sizeof empty);
        }
#if defined(DINGOSDK_DEV_TOOLS)
        if(after.owner==before.owner)rail_probe::selection(after.owner,true,after.selected,pair,withheld);
#else
        (void)withheld;
#endif
    }
    SetLastError(result_error);
}
template<std::size_t N>
bool matches(std::uintptr_t location,const std::array<std::uint8_t,N>& expected) noexcept {
    std::array<std::uint8_t,N> bytes{};
    return memory::peek(location,bytes) && bytes==expected;
}
bool prepare(std::uintptr_t base) {
    auto& s = state(); if (s.ready.load(std::memory_order_acquire)) return true;
    std::array<std::uint8_t,layout::select_prefix.size()> actual{};
    if (!memory::peek(base + layout::select, actual) || actual != layout::select_prefix) return false;
    HookBatch batch;
    void* original{}; auto* target = reinterpret_cast<void*>(base + layout::select);
    if (hook_prepare(target, reinterpret_cast<void*>(&select), &original) != HookOk) return false;
    s.original.store(reinterpret_cast<Select>(original), std::memory_order_release);
    if (hook_enable(target) != HookOk) return false;
    s.ready.store(true, std::memory_order_release); return true;
}
}
bool start_air_selection(std::uintptr_t base) noexcept {
    if(!base || !matches(base+layout::selector_load,layout::selector_load_prefix) ||
        !matches(base+layout::clear_output,layout::clear_output_prefix) ||
        !matches(base+layout::clear_selection,layout::clear_selection_prefix) ||
        !matches(base+layout::select_return,layout::consume_prefix) || !prepare(base))return false;
    air_consumer.store(base,std::memory_order_release);
    return true;
}
std::optional<Target> read() {
    NoBailSkater skater{}; Target value{};
    if (!no_bail_skater(skater) || !targeted(skater, value)) return std::nullopt;
    value.available = state().ready.load(std::memory_order_acquire); return value;
}
std::string request(std::string_view owner, std::optional<int> type, bool negative) {
    auto& s = state();
    if (!type) { release(owner); return {}; }
    NoBailSkater skater{};
    if (!no_bail_skater(skater) || !prepare(skater.base)) return "rail candidate selection is unavailable";
    std::lock_guard lock(s.mutex); const auto now = GetTickCount64();
    if (!s.owner.empty() && s.owner != owner && now < s.expires) return s.owner + " selects rail targets";
    if (s.owner != owner || s.core != skater.core || s.context != skater.context) s.cached_at = 0;
    s.owner = owner; s.expires = now + 100; s.type = *type; s.negative = negative;
    s.core = skater.core; s.context = skater.context; return {};
}
void release(std::string_view owner) {
    auto& s = state(); std::lock_guard lock(s.mutex);
    if (s.owner == owner) { s.owner.clear(); s.cached_at = 0; }
}
}
