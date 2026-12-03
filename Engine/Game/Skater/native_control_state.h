#pragma once
#include "native_control_types.h"
#include "native_orientation.h"
#include "Engine/Game/Build/20260929/launches.h"
#include <cmath>
#include <cstdint>

// Native observation and correlation, shared by controller/action services.
// The caller serializes access and provides authenticated physics observations.
// Reading a frame never advances its clock or grants execution authority.
namespace dingosdk::skater_control {
// Internal owner identity, never serialized. Each field comes from the existing
// local owner resolver before and after the native reads.
struct Owner {
    std::uintptr_t base{}, entity{}, core{}, context{}, rig{};
    bool operator==(const Owner&) const = default;
    bool valid() const noexcept { return base && entity && core && context && rig; }
};
struct Frame {
    bool operator==(const Frame&) const = default;
    bool valid{}, rail_family{}, flip_known{};
    Owner owner{};
    std::uint64_t owner_generation{}, contact_generation{}, action_generation{}, physics_step{}, sampled_at{};
    std::uint32_t state{}, mode{}, contacts{}, stance_and_push{};
    std::int32_t flip_id{-1};
    std::uintptr_t selection_object{}; // Internal identity, not a native action occurrence.
    // Continuous verified flight identity, independent of selection changes.
    // Departure means leaving verified AIR, not proof of landing/completion.
    bool airborne{};
    std::uint64_t airborne_episode{}, air_departure{};
    // Original first observed physical AIR step, never animation time.
    std::uint64_t airborne_started_at{};
    bool airborne_started_known{};
    // Software continuity for observed mode changes, independent of wheel contacts.
    std::uint64_t mode_generation{};
    // Continuity of the ordinary airborne jump-to-idle wait. Every physics
    // observation can revoke it, including excursions missed by input polls.
    std::uint64_t flip_wait_generation{};
    // Copied from this original physics callback, never a cached body clock
    // or a timestamp-derived interval. Zero means no qualified clock supplied.
    float physics_seconds{};
    NativeOrientation orientation{};
    // Opaque continuity of the authenticated selection object. Trick changes,
    // contact and mode publication do not replace that object. Missing reads,
    // owner boundaries and object replacements break continuity.
    std::uint64_t selection_generation{};
    // Generations invalidate correlation; they are not action occurrences.
    // Rail family does not establish a named grind, slide, Lip, early/established
    // phase or geometry. Grab initialization/ForceInit remains unknown.
};
// Copied evidence only. The mask names every failed correlation predicate;
// no diagnostic field supplies authority or modifies the original frame.
struct Correlation {
    enum : std::uint32_t { invalid_frame=1,invalid_sample=2,owner_changed=4,
        future_frame=8,expired_frame=16,state_changed=32,mode_changed=64,
        contacts_changed=128,stance_changed=256 };
    Frame observed{};
    std::uint32_t mismatches{};
};
enum class BindingFailure { none, unpublished, sample, owner, replaced, future, expired };
// Consumers share these read-only checks; they cannot advance native history.
class FrameReader {
public:
    Frame correlate(std::uint64_t now, Owner owner, Sample sample,
            Correlation* diagnostic=nullptr) const noexcept {
        if(diagnostic) {
            *diagnostic={frame_,0};
            using D=Correlation;
            diagnostic->mismatches=(!frame_.valid?D::invalid_frame:0u)|(!sample.valid?D::invalid_sample:0u)|
                (owner!=frame_.owner?D::owner_changed:0u)|(now<frame_.sampled_at?D::future_frame:0u)|
                (now>=frame_.sampled_at&&now-frame_.sampled_at>150?D::expired_frame:0u)|
                (sample.state!=frame_.state?D::state_changed:0u)|(sample.crouch_mode!=frame_.mode?D::mode_changed:0u)|
                ((sample.words[1]&0xc000u)!=frame_.contacts?D::contacts_changed:0u)|
                ((sample.words[0]&0x60u)!=frame_.stance_and_push?D::stance_changed:0u);
        }
        if (!frame_.valid || !sample.valid || owner != frame_.owner || now < frame_.sampled_at ||
            now-frame_.sampled_at > 150 || sample.state != frame_.state || sample.crouch_mode != frame_.mode ||
            (sample.words[1] & 0xc000u) != frame_.contacts ||
            (sample.words[0] & 0x60u) != frame_.stance_and_push) return {};
        return frame_;
    }
    // Controller transport is bound to an original-physics owner episode. A
    // client read may already show the next native phase before that callback
    // observes it; this cannot grant gameplay authority for the newer phase.
    // Return the unchanged original frame only while its actual owner remains
    // current and fresh. Gameplay continues to use full correlate() above.
    // AC20 observed a successfully read zero selector between valid native
    // publications with the same owner. Like any other phase mismatch, this
    // withholds action authority; it does not prove transport ownership loss.
    // A zero selector in the original physics callback still invalidates State.
    Frame binding_owner_proof(std::uint64_t now, Owner owner,
            Sample sample, BindingFailure* failure=nullptr) const noexcept {
        const auto reason=!frame_.valid?BindingFailure::unpublished:
            !sample.valid?BindingFailure::sample:
            !owner.valid()?BindingFailure::owner:owner!=frame_.owner?BindingFailure::replaced:
            now<frame_.sampled_at?BindingFailure::future:
            now-frame_.sampled_at>150?BindingFailure::expired:BindingFailure::none;
        if(failure)*failure=reason;
        return reason==BindingFailure::none?frame_:Frame{};
    }

protected:
    Frame frame_{};
};
// A session sees copies of the sole producer's frames. Cancellation does not
// invalidate other consumers; the same physical step cannot revive a session.
class View : public FrameReader {
public:
    void invalidate() noexcept { frame_.valid = false; }
    Frame publish(const Frame& original) noexcept {
        if (!original.valid || !original.owner.valid() || !original.owner_generation ||
            !original.contact_generation || !original.action_generation ||
            !original.physics_step || original.physics_step <= seen_step_) {
            invalidate();
            return {};
        }
        seen_step_ = original.physics_step;
        frame_ = original;
        return frame_;
    }
private:
    std::uint64_t seen_step_{};
};
// The caller serializes access. Only a validated native physics step produces
// frames; client ticks and input polls can only consume them.
class State : public FrameReader {
public:
    void invalidate() noexcept { frame_.valid = false; continuity_ = false; }
    Frame observe(std::uint64_t now, Owner owner,
            Sample sample, Selection flip, bool wipeout = false,
            float seconds = 0, NativeOrientation orientation = {}) noexcept {
        if (!owner.valid() || !sample.valid || !sample.state) { invalidate(); return {}; }
        const bool boundary = !continuity_ || owner != frame_.owner || wipeout ||
            now < frame_.sampled_at || now-frame_.sampled_at > 150;
        if ((boundary || flip.valid != frame_.flip_known ||
             (flip.valid && flip.object != frame_.selection_object)) &&
            !increment(selection_generation_)) return {};
        const auto contacts = sample.words[1] & 0xc000u;
        const auto stance_and_push = sample.words[0] & 0x60u;
        const bool same_selection = flip.valid && frame_.flip_known && flip.object &&
            flip.object == frame_.selection_object &&
            (flip.id == frame_.flip_id || (frame_.flip_id == 1 && flip.id == -1));
        const bool waiting_selection = (frame_.flip_id == 1 || frame_.flip_id == -1) &&
            (flip.id == 1 || flip.id == -1);
        const bool forward_air = frame_.airborne && (sample.state == frame_.state ||
            (frame_.state == 200 && sample.state == 201));
        const bool continues_wait = !boundary && forward_air && same_selection && waiting_selection &&
            sample.crouch_mode == 2 && frame_.mode == 2 && stance_and_push == frame_.stance_and_push;
        const bool changed = boundary || sample.state != frame_.state || sample.crouch_mode != frame_.mode ||
            stance_and_push != frame_.stance_and_push || flip.valid != frame_.flip_known ||
            (flip.valid && (flip.id != frame_.flip_id || flip.object != frame_.selection_object));
        if (changed && !continues_wait && !increment(flip_wait_generation_)) return {};
        if ((boundary || sample.crouch_mode != frame_.mode) && !increment(mode_generation_)) return {};
        if (boundary) {
            if (!increment(owner_generation_) || !increment(contact_generation_) || !increment(action_generation_)) return {};
        } else {
            if ((sample.state != frame_.state || sample.crouch_mode != frame_.mode || contacts != frame_.contacts) &&
                !increment(contact_generation_)) return {};
            if ((sample.state != frame_.state || stance_and_push != frame_.stance_and_push || flip.valid != frame_.flip_known ||
                 (flip.valid && (flip.id != frame_.flip_id || flip.object != frame_.selection_object))) && !increment(action_generation_)) return {};
        }
        const bool airborne = sample.state == 200 || sample.state == 201;
        if (airborne && (boundary || !frame_.airborne)) {
            if(!increment(airborne_episode_))return {};
            airborne_started_at_=now;
        }
        // Invalid reads/owner changes already break owner continuity. They do
        // not manufacture a physical departure or landing observation.
        if (!boundary && frame_.airborne && !airborne && !increment(air_departure_)) return {};
        if (!increment(step_)) return {};
        namespace rail = game::build::v20260929::launches;
        frame_ = {true, sample.state >= rail::grind_states_first && sample.state < rail::grind_states_end,
            flip.valid, owner, owner_generation_, contact_generation_, action_generation_, step_, now,
            sample.state, sample.crouch_mode, contacts, stance_and_push, flip.valid ? flip.id : -1, flip.valid ? flip.object : 0, airborne, airborne_episode_, air_departure_,airborne_started_at_,airborne,mode_generation_,flip_wait_generation_};
        if (std::isfinite(seconds) && seconds >= .001f && seconds <= .1f) frame_.physics_seconds = seconds;
        frame_.orientation=orientation;
        frame_.selection_generation=flip.valid && flip.object ? selection_generation_ : 0;
        continuity_ = true;
        return frame_;
    }

private:
    bool increment(std::uint64_t& value) noexcept {
        if (exhausted_ || value == UINT64_MAX) { exhausted_ = true; invalidate(); return false; }
        ++value; return true;
    }
    std::uint64_t owner_generation_{}, contact_generation_{}, action_generation_{}, step_{}, airborne_episode_{}, air_departure_{},airborne_started_at_{};
    std::uint64_t mode_generation_{}, flip_wait_generation_{}, selection_generation_{};
    bool continuity_{}, exhausted_{};
};
}
