#pragma once
#include "native_gesture_playback.h"
#include "Engine/Game/Skater/grab_lease.h"
#include <optional>

namespace dingosdk::skater_actions::grabs {
constexpr unsigned finger_gesture(int native_flip) noexcept {
    return native_flip==2?2u:native_flip==3?4u:native_flip==4?8u:native_flip==7?16u:0u;
}
constexpr const FingerflipRow* fingerflip_row(int family,int native_flip) noexcept {
    const auto gesture=finger_gesture(native_flip);
    for(const auto& row:fingerflips) if(row.family==family && (row.gestures&gesture))return &row;
    return nullptr;
}
struct FingerflipObservation {
    bool valid{},in_fingerflip{},grabbing{},can_grab{};
    int identity{},family{};
    bool state_known{},identity_known{};
};
// Into proves the established hand/family needed by the native fingerflip
// CDB, not a detailed tweak pose or its later hold loop.
struct GrabFamilyEntryObservation {
    int family{};
    bool initialized{},exact{};
    float delta{},before{},after{};
    std::uint64_t advanced_at{};
    bool eligible(const Profile& parent,const RetargetObservation& observed,std::uint64_t now) const noexcept {
        return !parent.one_footer && family==parent.family && observed.eligible(&parent) &&
            initialized && exact && std::isfinite(delta) && delta>0 &&
            std::isfinite(before) && std::isfinite(after) && after>before &&
            now>=advanced_at && now-advanced_at<=Lease::heartbeat_ms;
    }
};
// The native fingerflip state and identity are created by entry. A first
// gesture can prepare them, but unread fields cannot prove entry or catch.
template<class Read>
FingerflipObservation sample_fingerflip_state(Read&& read) noexcept {
    FingerflipObservation out{};
    out.valid=read(4,out.grabbing) && read(6,out.family) && read(7,out.can_grab);
    out.state_known=read(9,out.in_fingerflip);
    out.identity_known=read(10,out.identity);
    return out;
}
// The option was already on in every recording. Waiting for the game to read our
// hold of it as well cost 13 to 60 ms of a flight with little to spare.
constexpr bool finger_setting_ready(std::optional<bool> original,std::optional<bool> sampled) noexcept {
    return original.value_or(false) || sampled.value_or(false);
}
// True from the game starting the asked fingerflip until its grab service is done
// with it, whether or not the hand takes the board again.
bool fingerflip_started() noexcept;
// Own only the original gesture and hand inputs. EAT owns its late-flip
// buffer, the CDB owns the identity/destination, and StateFlow owns the actor.
class FingerflipInput {
public:
    static constexpr std::uint64_t entry_ms=800, lifetime_ms=2500, heartbeat_ms=150;
    bool start(const Profile& parent,bool parent_established,const RetargetObservation& observed,
               int flip,std::span<const StickStep> steps,std::uint64_t now,std::uint64_t tick,bool mirror) noexcept {
        if(active() || parent.one_footer || !parent_established || !observed.eligible(&parent))return false;
        const auto* row=fingerflip_row(parent.family,flip);
        if(!row || !playback_.start(steps,tick,false,mirror,true))return false;
        std::copy(steps.begin(),steps.end(),steps_.begin());size_=steps.size();mirror_=mirror;
        playback_.cancel();row_=row;parent_=&parent;began_=last_=now;last_tick_=tick;
        control_={parent.hands,0,0,0,true};return true;
    }
    bool acknowledge(const FingerflipObservation& observed,bool initialized,bool exact,float delta,float before,float after) noexcept {
        if(!row_ || !observed.valid || !observed.state_known || !observed.in_fingerflip ||
            !observed.identity_known || observed.identity!=row_->identity || !initialized || !exact ||
            !std::isfinite(delta) || delta<=0 || !std::isfinite(before) || !std::isfinite(after) || after<=before)return false;
        acknowledged_=true;return true;
    }
    Control poll(std::uint64_t now,std::uint64_t tick,bool settings,const FingerflipObservation& observed) noexcept {
        if(!row_)return {};
        if(!observed.valid || (entered_ && !observed.state_known) ||
            now<last_ || now-last_>heartbeat_ms || tick<last_tick_ ||
            now-began_>lifetime_ms || (!acknowledged_ && now-began_>entry_ms)) {cancel();return {};}
        last_=now;last_tick_=tick;
        if(observed.state_known && observed.in_fingerflip)entered_=true;
        if(started_ && !entered_ && !settings) {cancel();return {};}
        if(observed.state_known && observed.in_fingerflip && observed.identity_known &&
            observed.identity && observed.identity!=row_->identity) {cancel();return {};}
        // Stop the gesture as soon as the native actor accepts it, avoiding
        // another buffer entry. Neutral is explicitly owned during the catch.
        if(entered_)playback_.cancel();
        if(acknowledged_ && observed.family==row_->destination)destination_seen_=true;
        if(entered_ && acknowledged_ && destination_seen_ && observed.state_known && !observed.in_fingerflip &&
            observed.grabbing && observed.can_grab)completed_=true;
        const auto* hold=destination_seen_?family_profile(row_->destination):parent_;
        Control out{};out.hands=hold->hands;out.transition=true;
        if(settings && !entered_) {
            if(!started_) {playback_.start({steps_.data(),size_},tick,false,mirror_,true);started_=true;}
            const auto stick=playback_.sample(tick,now);
            out.x=stick.x;out.y=stick.y;
        }
        control_=out;return out;
    }
    bool active()const noexcept{return row_!=nullptr;}
    bool acknowledged()const noexcept{return acknowledged_;}
    bool completed()const noexcept{return completed_;}
    // The game refuses a late fingerflip without a word. Until it starts one, the
    // grab it was asked from is still what the hand is doing, and still counts.
    bool keeps_parent()const noexcept{return row_ && !entered_;}
    const FingerflipRow* row()const noexcept{return row_;}
    Control control()const noexcept{return control_;}
    void cancel()noexcept{*this={};}
private:
    const FingerflipRow* row_{};const Profile* parent_{};StickPlayback playback_{};
    std::array<StickStep,128> steps_{};std::size_t size_{};
    Control control_{};
    std::uint64_t began_{},last_{},last_tick_{};
    bool entered_{},acknowledged_{},destination_seen_{},completed_{},started_{},mirror_{};
};
}
