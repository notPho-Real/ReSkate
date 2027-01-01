#pragma once
#include "native_control_state.h"

namespace dingosdk::skater_control {
// Correlate owned native balance input with subsequent physical truck support.
// This receipt does not identify animation, a scoring action or a gameplay
// balance meter. Recognition windows and acquisition limits come from the caller.
class BalanceAdmission {
public:
    enum class Support { unknown,rear_truck,front_truck };
    struct Result {Support support{};bool confirmed{},admitted{};};
    struct Transition {
        std::uint64_t owner{},step{},contact{},ack_at{};
    };
    // Produced only by the owned native output path, never by a plugin's
    // claimed completion or presentation label.
    struct Delivery {
        bool owns{},safe{},from_air{},held_air{},air_episode_owned{};
        int request{};
        std::uint64_t request_at{},recognized_at{};
        Transition transition{};
    };
    BalanceAdmission(std::uint64_t acquisition_ms,std::uint64_t air_request_ms,std::uint64_t level_ms=0) noexcept
        : acquisition_ms_(acquisition_ms),air_request_ms_(air_request_ms),level_ms_(level_ms) {}
    void reset() noexcept { retire_air(); pending_ = confirmed_ = clocked_ = air_origin_ = held_air_ = landed_ = flight_owned_ = false; uneven_ = {}; }
    // The board is down from this request's flight but not level yet: on the
    // other truck, or still crouched. It can also touch down level and rock
    // onto the other truck, even after it had touched the wanted one first. It
    // has no support to judge until it settles. Nor while it springs off again.
    bool levelling(const Frame& frame) const noexcept {
        return level_ms_ && (pending_ || confirmed_) && air_origin_ && flight_owned_ && same_owner(frame) && ((landed_?rocking(frame):uneven(frame)) || bounced(frame));
    }
    void observe(std::uint64_t now, const Frame& frame,
                 const Delivery& command, bool eligible) noexcept {
        // Once acquired, physical contact owns continuation and terminal display.
        // Withdrawing the pad at a hop/endpoint must not invent physical exit.
        if (confirmed_) return;
        if (behind_flight(now,frame,command,eligible)) { delivered_at_ = now; return; }
        if (frame.airborne && !levelling(frame)) {
            observe_air(now,frame,command,eligible);
            return;
        }
        // Pad delivery can precede or follow the corresponding physics callback.
        // Only sample() advances the landing observations and their deadline.
        if (frame.state==101 && pending_ && air_origin_) {
            if (!eligible || !fresh(now,frame) || !same_owner(frame) || !command.owns || !command.safe ||
                !command.from_air || command.recognized_at!=began_ || command.request!=direction_ ||
                command.request_at!=began_ || now<delivered_at_ || now-delivered_at_>150 ||
                !settling(frame)) {reset();return;}
            delivered_at_=now;
            return;
        }
        if (levelling(frame) && eligible && fresh(now,frame) && command.owns && command.safe && command.from_air &&
            command.recognized_at==began_ && command.request==direction_ && now>=delivered_at_ && now-delivered_at_<=150) {
            delivered_at_=now;
            return;
        }
        if (!eligible || !fresh(now,frame) || !command.owns || !command.safe ||
            (command.request != -1 && command.request != 1) || command.request_at > now ||
            frame.state != 100 || frame.mode != 1 || (frame.stance_and_push & 0x40u)) {
            reset(); return;
        }
        const auto identity_at = command.from_air ? command.recognized_at : command.request_at;
        if (spent_ && frame.owner == spent_owner_ && frame.owner_generation == spent_generation_ &&
            identity_at == spent_at_ && command.request == spent_direction_) {
            pending_ = false; return;
        }
        if (pending_ && same_owner(frame) && command.from_air == air_origin_ &&
            identity_at == began_ && command.request == direction_) {
            delivered_at_ = now; return;
        }
        retire_air();
        pending_ = false;
        // Existing one-wheel contact, including a kick, is never a new entry.
        // Unattributed air preparations retain their independent history route.
        const auto& revert=command.transition;
        const bool linked = revert.owner && revert.owner==frame.owner_generation && revert.ack_at &&
            now>=revert.ack_at && now-revert.ack_at<=1100 && command.request_at>=revert.ack_at &&
            frame.physics_step>revert.step && frame.contact_generation>revert.contact &&
            frame.contacts==(command.request<0?0x4000u:0x8000u);
        if (command.from_air || (frame.contacts != 0xc000u && !linked)) return;
        owner_ = frame.owner; generation_ = frame.owner_generation;
        step_ = frame.physics_step; contact_generation_ = frame.contact_generation;
        // Already-present matching contact is attributable only to this
        // observed native transition link. Still require a subsequent real
        // physics step after owned RS delivery before admitting balance.
        if(linked) contact_generation_=revert.contact;
        began_ = acquisition_at_ = command.request_at; first_delivery_at_ = delivered_at_ = now;
        direction_ = command.request; pending_ = true; clocked_ = false;
        air_origin_ = false; landed_ = true;
    }
    // The original delivered flight can hand off to landing before or after
    // the physics callback. This read-only check never acquires support or
    // refreshes delivery. The input still owns its original deadline otherwise.
    bool landing_continues(const Frame& frame,std::uint64_t now) const noexcept {
        if (!air_origin_ || !flight_owned_ || (!pending_ && !confirmed_) ||
            !fresh(now,frame) || !same_owner(frame) || now<delivered_at_ || now-delivered_at_>150)
            return false;
        if (levelling(frame))return true;
        if (frame.state==101)return settling(frame);
        return frame.state==100 && (landed_ ? frame==air_frame_ : matching_landing(frame));
    }
    Result sample(std::uint64_t now, const Frame& frame,
                                   bool valid, bool may_begin, bool continuous = false) noexcept {
        if (!pending_ && !confirmed_) return {};
        if (pending_ && air_origin_) {
            const bool live = valid && fresh(now,frame) && same_owner(frame) &&
                now >= began_ && (landed_ || now-began_ <= air_request_ms_ || held_air_ || flight_owned_) &&
                now >= delivered_at_ && now-delivered_at_ <= 150;
            if (live && may_begin && levelling(frame)) {
                // A step that was seen leaves no hole in the observations.
                if (clocked_) { last_at_ = now; last_step_ = frame.physics_step; }
                if (landed_) air_frame_=frame;
                else if (bounced(frame)) {
                    // It was down. What follows is judged as after any landing.
                    acquisition_at_=uneven_at_; landed_=true; air_frame_=frame; uneven_={};
                } else {
                    if (!uneven_.valid) uneven_at_=frame.sampled_at;
                    uneven_=frame;
                }
                return {};
            }
            if (live && may_begin && frame.state==101 && settling(frame)) {
                if (air_frame_.state!=101) acquisition_at_=frame.sampled_at;
                air_frame_=frame;
                return {};
            }
            if (!live || (frame.airborne ? landed_ || !same_air(frame) : !matching_landing(frame))) {
                retire_air(); reset(); return {};
            }
            if (frame.airborne) { air_frame_ = frame; return {}; } // Retain the latest proved phase, not a new intent.
            // State 101 and the subsequent 100 spend the same acquisition
            // budget. Fresh deliveries keep the lease, never restart the clock.
            if (!landed_) {
                via_settling_=air_frame_.state==101;
                if (!via_settling_) acquisition_at_=frame.sampled_at;
                if (!uneven_.valid) uneven_at_=frame.sampled_at;
                landed_=true;
            }
            air_frame_=frame;uneven_={};
        }
        if (!valid || !fresh(now,frame) || !same_owner(frame) ||
            frame.state != 100 || frame.mode != 1 || (frame.stance_and_push & 0x40u) ||
            (clocked_ && (now < last_at_ || (!continuous && now-last_at_ > 150) || frame.physics_step < last_step_))) {
            reset(); return {};
        }
        clocked_ = true; last_at_ = now; last_step_ = frame.physics_step;
        const auto wanted = direction_ < 0 ? Support::rear_truck : Support::front_truck;
        const auto contacts = direction_ < 0 ? 0x4000u : 0x8000u;
        if (confirmed_) {
            const bool rocks = may_begin && levelling(frame);
            if (level_ms_ && air_origin_) air_frame_ = frame;
            if (frame.contacts == contacts || rocks) contact_at_ = frame.sampled_at;
            else if (!may_begin || frame.contacts != 0xc000u || now < contact_at_ || now-contact_at_ >= 100) {
                reset(); return {};
            }
            return {wanted,true,false};
        }
        if (!may_begin || now < acquisition_at_ || now-acquisition_at_ >= acquisition_ms_ ||
            now < delivered_at_ || now-delivered_at_ > 150) {
            reset(); return {};
        }
        if (frame.contacts == 0xc000u) return {};
        if (frame.contacts != contacts) { reset(); return {}; }
        // A later client poll of the same physics frame is not a new contact.
        if (frame.physics_step <= step_ || frame.contact_generation <= contact_generation_ ||
            frame.sampled_at < first_delivery_at_) return {};
        confirmed_ = true; pending_ = false; contact_at_ = frame.sampled_at;
        spent_ = true; spent_owner_ = owner_; spent_generation_ = generation_;
        spent_at_ = began_; spent_direction_ = direction_;
        return {wanted,true,true};
    }
private:
    std::uint64_t acquisition_ms_{},air_request_ms_{},level_ms_{},uneven_at_{};
    Frame uneven_{};
    static bool level(const Frame& frame,int direction) noexcept {
        return frame.state==100 && frame.mode==1 &&
            (frame.contacts==0xc000u || frame.contacts==(direction<0?0x4000u:0x8000u));
    }
    bool same_touchdown(const Frame& frame) const noexcept {
        if (frame.airborne || frame.rail_family || !frame.contacts || (frame.state!=100 && frame.state!=101) ||
            (frame.mode!=1 && frame.mode!=2) || (frame.stance_and_push & 0x40u) ||
            frame.airborne_episode!=air_frame_.airborne_episode || air_frame_.air_departure==UINT64_MAX ||
            frame.air_departure!=air_frame_.air_departure+1 || !same_selection(frame))return false;
        const auto& prior=uneven_.valid?uneven_:air_frame_;
        return frame.physics_step>=prior.physics_step && frame.physics_step-prior.physics_step<=1 &&
            frame.sampled_at>=prior.sampled_at && frame.sampled_at-prior.sampled_at<=150 &&
            (!uneven_.valid || frame.sampled_at-uneven_at_<=level_ms_);
    }
    bool uneven(const Frame& frame) const noexcept {
        // An ordinary landing through a turn keeps its own, exact rule.
        return air_frame_.airborne && !level(frame,direction_) && (uneven_.valid || !settling(frame)) && same_touchdown(frame);
    }
    bool rocking(const Frame& frame) const noexcept {
        if (frame.airborne || frame.rail_family || frame.state!=100 || frame.mode!=1 || (frame.stance_and_push & 0x40u) ||
            frame.contacts!=(direction_<0?0x8000u:0x4000u) || frame.sampled_at<uneven_at_ ||
            frame.sampled_at-uneven_at_>level_ms_)return false;
        return frame==air_frame_ || (frame.airborne_episode==air_frame_.airborne_episode &&
            frame.air_departure==air_frame_.air_departure && frame.mode_generation==air_frame_.mode_generation &&
            same_selection(frame) && frame.physics_step==air_frame_.physics_step+1 &&
            frame.sampled_at>=air_frame_.sampled_at && frame.sampled_at-air_frame_.sampled_at<=150);
    }
    // Right after touchdown the board can touch nothing for a step, or hop for a
    // few, while the game goes on into the Manual. AC347 on a Steam Deck: 33 ms
    // without contact in four landings, a hop of 100 ms in a fifth. Follow it step
    // by step until it stands again, no longer than it may take to level out.
    static constexpr std::uint64_t bounce_ms=200;
    static bool loose(const Frame& frame) noexcept {
        return frame.airborne || !frame.contacts || frame.state!=100 || frame.mode!=1;
    }
    bool bounced(const Frame& frame) const noexcept {
        const auto& prior=landed_?air_frame_:uneven_;
        if (!pending_ || !prior.valid || frame.rail_family || (frame.stance_and_push & 0x40u) || !same_selection(frame) ||
            (frame.state!=100 && frame.state!=101 && !frame.airborne) || (frame.mode!=1 && frame.mode!=2) ||
            frame.sampled_at<uneven_at_ || frame.sampled_at-uneven_at_>level_ms_)return false;
        if (frame==prior)return loose(frame);
        const bool leaves=frame.airborne && !prior.airborne;
        if (!(loose(prior) || leaves || !frame.contacts) || frame.physics_step!=prior.physics_step+1 ||
            frame.sampled_at<prior.sampled_at || frame.sampled_at-prior.sampled_at>150 ||
            frame.airborne_episode!=prior.airborne_episode+(leaves?1u:0u) ||
            frame.air_departure!=prior.air_departure+(prior.airborne && !frame.airborne?1u:0u))return false;
        return !frame.airborne || (frame.sampled_at>=frame.airborne_started_at && frame.sampled_at-frame.airborne_started_at<=bounce_ms);
    }
    bool same_air(const Frame& frame) const noexcept {
        // After a flip retires, the same airborne skater can return from
        // 201 to 200 and alternate crouch modes while approaching the ground.
        // Only retain an already delivered, flight-bound preparation. Check
        // each such step against State::observe's exact revision increments.
        const bool mode_changed=frame.mode!=air_frame_.mode;
        const bool phase_changed=frame.state!=air_frame_.state;
        if(mode_changed || (air_frame_.state==201 && frame.state==200)) {
            if(!flight_owned_ || !air_frame_.airborne || !frame.airborne || frame.rail_family || frame.contacts ||
               (frame.state!=200 && frame.state!=201) || (frame.mode!=1 && frame.mode!=2) ||
               frame.flip_id!=-1 || !same_selection(frame) || !frame.selection_object ||
               !frame.selection_generation || frame.selection_generation!=air_frame_.selection_generation ||
               frame.airborne_episode!=air_frame_.airborne_episode || frame.air_departure!=air_frame_.air_departure ||
               frame.physics_step<=air_frame_.physics_step || frame.physics_step-air_frame_.physics_step!=1 ||
               frame.sampled_at<air_frame_.sampled_at || frame.sampled_at-air_frame_.sampled_at>150 ||
               (frame.sampled_at>delivered_at_ && frame.sampled_at-delivered_at_>150))return false;
            return frame.contact_generation>air_frame_.contact_generation &&
                frame.contact_generation-air_frame_.contact_generation==1 &&
                frame.mode_generation>=air_frame_.mode_generation &&
                frame.mode_generation-air_frame_.mode_generation==(mode_changed?1u:0u) &&
                frame.action_generation>=air_frame_.action_generation &&
                frame.action_generation-air_frame_.action_generation==((phase_changed || frame.flip_id!=air_frame_.flip_id)?1u:0u);
        }
        const bool next_phase = air_frame_.state==200 && frame.state==201 &&
            air_frame_.action_generation!=UINT64_MAX && air_frame_.contact_generation!=UINT64_MAX;
        return frame.airborne && frame.contacts == 0 && (frame.state == air_frame_.state || next_phase) &&
            frame.mode == air_frame_.mode && frame.airborne_episode == air_frame_.airborne_episode &&
            frame.air_departure == air_frame_.air_departure && frame.action_generation == air_frame_.action_generation+((next_phase || frame.flip_id!=air_frame_.flip_id)?1u:0u) &&
            frame.contact_generation == air_frame_.contact_generation+(next_phase?1u:0u) && frame.mode_generation == air_frame_.mode_generation && same_selection(frame) &&
            frame.physics_step >= air_frame_.physics_step && frame.sampled_at >= air_frame_.sampled_at;
    }
    bool same_selection(const Frame& frame) const noexcept {
        return frame.flip_known && (frame.flip_id == air_frame_.flip_id ||
            (air_frame_.flip_id >= 0 && frame.flip_id == -1)) && frame.selection_object == air_frame_.selection_object &&
            frame.stance_and_push == air_frame_.stance_and_push;
    }
    // A landing can visit state 101 briefly before riding. Follow the same
    // physical flight through consecutive steps, without counting a turn,
    // a kick or delayed input as an admitted section.
    bool settling(const Frame& frame) const noexcept {
        if (landed_ || frame.airborne || frame.rail_family || frame.mode!=1 ||
            frame.sampled_at<air_frame_.sampled_at || frame.sampled_at-air_frame_.sampled_at>150 ||
            frame.airborne_episode!=air_frame_.airborne_episode || !same_selection(frame) ||
            (frame.contacts!=0xc000u && frame.contacts!=(direction_<0?0x4000u:0x8000u)))return false;
        const bool first=air_frame_.state!=101;
        if (!first && frame.sampled_at-acquisition_at_>=acquisition_ms_)return false;
        if (!first && frame==air_frame_)return true;
        return frame.physics_step==air_frame_.physics_step+1 &&
            frame.air_departure==air_frame_.air_departure+first &&
            frame.action_generation==air_frame_.action_generation+(first || frame.flip_id!=air_frame_.flip_id) &&
            frame.mode_generation==air_frame_.mode_generation+(air_frame_.mode!=1) &&
            frame.contact_generation==air_frame_.contact_generation+(frame.contacts!=air_frame_.contacts);
    }
    bool matching_landing(const Frame& frame) const noexcept {
        // It came down unevenly and has levelled out since, step after step.
        if (!landed_ && uneven_.valid)return level(frame,direction_) && same_touchdown(frame);
        if (frame.airborne || frame.rail_family || frame.state!=100 || frame.mode!=1 ||
            frame.airborne_episode!=air_frame_.airborne_episode || !same_selection(frame) ||
            (frame.contacts!=0xc000u && frame.contacts!=(direction_<0?0x4000u:0x8000u)))return false;
        // Native State advances the action revision once per step if either
        // state or selection changes. Retirement to -1 may instead arrive
        // on a later two-truck or first supported step.
        if (landed_)return frame==air_frame_ || (frame.air_departure==air_frame_.air_departure &&
            frame.mode_generation==air_frame_.mode_generation &&
            frame.physics_step>air_frame_.physics_step && frame.sampled_at>=air_frame_.sampled_at &&
            (!via_settling_ || (frame.physics_step==air_frame_.physics_step+1 &&
                frame.sampled_at-air_frame_.sampled_at<=150)) &&
            frame.contact_generation==air_frame_.contact_generation+(frame.contacts!=air_frame_.contacts) &&
            frame.action_generation==air_frame_.action_generation+(frame.flip_id!=air_frame_.flip_id));
        const bool settled=air_frame_.state==101;
        if (settled && (frame.sampled_at<air_frame_.sampled_at ||
            frame.sampled_at-air_frame_.sampled_at>150 || frame.sampled_at-acquisition_at_>=acquisition_ms_ ||
            frame.physics_step!=air_frame_.physics_step+1 ||
            frame.contact_generation!=air_frame_.contact_generation+1))return false;
        return air_frame_.air_departure!=UINT64_MAX &&
            frame.air_departure==air_frame_.air_departure+(settled?0u:1u) &&
            air_frame_.action_generation!=UINT64_MAX && frame.action_generation==air_frame_.action_generation+1 &&
            air_frame_.contact_generation!=UINT64_MAX && frame.contact_generation>=air_frame_.contact_generation+1 &&
            frame.contact_generation-air_frame_.contact_generation<=2 &&
            frame.mode_generation>=air_frame_.mode_generation &&
            frame.mode_generation-air_frame_.mode_generation==(air_frame_.mode==1?0u:1u) &&
            frame.physics_step>air_frame_.physics_step;
    }
    // Reading a controller packet and delivering it take separate locks. A step
    // published in between leaves the packet one step behind, in the same
    // flight or on its landing. That step was judged when it was published, so
    // the packet proves the delivery and nothing about the board.
    bool behind_flight(std::uint64_t now, const Frame& frame, const Delivery& command, bool eligible) const noexcept {
        const auto& last = uneven_.valid ? uneven_ : air_frame_;
        return pending_ && air_origin_ && eligible && fresh(now,frame) && same_owner(frame) &&
            command.owns && command.safe && command.from_air && command.recognized_at == began_ &&
            command.request == direction_ && now >= delivered_at_ && now-delivered_at_ <= 150 &&
            frame.airborne_episode == last.airborne_episode && (frame.airborne || !last.airborne) &&
            frame.air_departure+(frame.airborne && !last.airborne) == last.air_departure && same_selection_object(frame) &&
            frame.physics_step+1 == last.physics_step && frame.sampled_at <= last.sampled_at;
    }
    bool same_selection_object(const Frame& frame) const noexcept {
        return frame.flip_known && frame.selection_object == air_frame_.selection_object &&
            frame.stance_and_push == air_frame_.stance_and_push;
    }
    void retire_air() noexcept {
        if (!pending_ || !air_origin_) return;
        spent_ = true; spent_owner_ = owner_; spent_generation_ = generation_;
        spent_at_ = began_; spent_direction_ = direction_;
    }
    void observe_air(std::uint64_t now, const Frame& frame,
                     const Delivery& command, bool eligible) noexcept {
        const bool continuing_hold = pending_ && air_origin_ && !landed_ && held_air_ && command.held_air &&
            same_owner(frame) && began_ == command.recognized_at && direction_ == command.request;
        const bool continuing_flight = pending_ && air_origin_ && !landed_ && flight_owned_ && command.air_episode_owned &&
            same_owner(frame) && began_ == command.recognized_at && direction_ == command.request && same_air(frame);
        if ((pending_ && landed_) || !eligible || !fresh(now,frame) || !command.owns || !command.safe || !command.from_air ||
            !command.recognized_at || command.request_at != command.recognized_at ||
            (command.request != -1 && command.request != 1) || now < command.recognized_at ||
            (now-command.recognized_at > air_request_ms_ && !continuing_hold && !continuing_flight) ||
            (frame.state != 200 && frame.state != 201) || (frame.mode != 1 && frame.mode != 2) ||
            !frame.airborne_episode || !frame.mode_generation || frame.contacts || (frame.stance_and_push & 0x40u) ||
            !frame.flip_known || frame.flip_id < -1) {
            retire_air(); pending_ = air_origin_ = false; return;
        }
        if (spent_ && frame.owner == spent_owner_ && frame.owner_generation == spent_generation_ &&
            command.recognized_at == spent_at_ && command.request == spent_direction_) return;
        if (pending_ && air_origin_ && same_owner(frame) && began_ == command.recognized_at && direction_ == command.request) {
            if (!same_air(frame)) { retire_air(); pending_ = air_origin_ = false; return; }
            air_frame_ = frame;
            held_air_ = held_air_ && command.held_air;
            flight_owned_ = flight_owned_ && command.air_episode_owned;
            delivered_at_ = now; return; // Only delivery freshness renews, never intent lifetime.
        }
        owner_ = frame.owner; generation_ = frame.owner_generation;
        step_ = frame.physics_step; contact_generation_ = frame.contact_generation;
        began_ = command.recognized_at; first_delivery_at_ = delivered_at_ = now;
        direction_ = command.request; air_frame_ = frame; uneven_ = {};
        pending_ = air_origin_ = true; held_air_ = command.held_air; flight_owned_ = command.air_episode_owned; clocked_ = landed_ = false;
    }
    static bool fresh(std::uint64_t now, const Frame& frame) noexcept {
        return frame.valid && frame.owner.valid() && frame.owner_generation && frame.contact_generation &&
            frame.action_generation && frame.physics_step && frame.sampled_at <= now && now-frame.sampled_at <= 150;
    }
    bool same_owner(const Frame& frame) const noexcept {
        return frame.owner == owner_ && frame.owner_generation == generation_;
    }
    Owner owner_{}, spent_owner_{};
    Frame air_frame_{};
    std::uint64_t generation_{}, began_{}, acquisition_at_{}, first_delivery_at_{}, delivered_at_{}, step_{}, contact_generation_{};
    std::uint64_t contact_at_{}, last_at_{}, last_step_{}, spent_generation_{}, spent_at_{};
    int direction_{}, spent_direction_{};
    bool pending_{}, confirmed_{}, clocked_{}, spent_{}, air_origin_{}, held_air_{}, landed_{}, via_settling_{}, flight_owned_{};
};
}
