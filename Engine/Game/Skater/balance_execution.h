#pragma once
#include "balance_admission.h"
#include "balance_episode.h"
#include "balance_input.h"
#include "balance_release.h"
#include "balance_turn_link.h"
#include "revert_input.h"
#include "support_turn_preparation.h"
#include "control_observation.h"

namespace dingosdk::skater_control {
// One native output owner composed from the existing delivery, admission and
// episode contracts. The caller supplies recognized original input, policy
// windows and conflicts; neither a script label nor elapsed time admits support.
struct BalancePolicy {
    std::uint64_t acquisition_ms{},air_request_ms{},airborne_retention_ms{};
    std::uint16_t entry_cancel_buttons{},cancel_buttons{};
    std::uint8_t entry_cancel_triggers{},cancel_triggers{};
    // How long a request made in the air may wait for its own landing. Without
    // it the air request limit applies. A long drop outlasts that limit.
    static constexpr std::uint64_t maximum_flight_ms=60000;
    std::uint64_t flight_ms{};
    // How long the board may take to level out after that landing. Zero wants
    // its first step on the ground to be level already.
    std::uint64_t level_ms{};
    std::uint64_t in_flight() const noexcept {return flight_ms?flight_ms:air_request_ms;}
    bool valid() const noexcept {
        return acquisition_ms>0 && acquisition_ms<=2000 && air_request_ms>0 && air_request_ms<=2000 &&
            airborne_retention_ms>0 && airborne_retention_ms<=2000 &&
            level_ms<=1000 && (!flight_ms || (flight_ms>=air_request_ms && flight_ms<=maximum_flight_ms)) &&
            entry_cancel_triggers<=3 && cancel_triggers<=3;
    }
};
struct SupportTurnPolicy {
    std::uint64_t waiting_ms{},publication_ms{};
    // 18 accepts either captured trigger for a native caller. Plugin policy
    // names the trigger it actually resolves.
    unsigned direct_control{18};
    bool valid() const noexcept {return direct_control>=16 && direct_control<=18 && waiting_ms>0 && waiting_ms<=2000 && publication_ms>0 && publication_ms<=150;}
};
struct BalanceReceipt {
    bool pending{},holding{},supported{},airborne{},ended{};
    int direction{};
    std::uint64_t input_sequence{},recognized_at{},episode{},integration_step{};
    bool releasing{};
    BalanceEpisode::PivotEvidence turn{}; // Independent original board/body evidence, not native score.
};
class BalanceExecution {
public:
    explicit BalanceExecution(BalancePolicy policy,SupportTurnPolicy support={}) noexcept : policy_(policy),
        input_(policy.acquisition_ms,policy.in_flight()),
        admission_(policy.acquisition_ms,policy.in_flight(),policy.level_ms),
        episode_(policy.airborne_retention_ms),
        support_preparation_(support.waiting_ms,support.publication_ms) {}
    bool request(const Frame& frame,int direction,std::uint64_t at,std::uint64_t sequence,
                 std::uint64_t now,std::uint64_t first_sequence=0) noexcept {
        // An entire throw must follow the consumed edge. Native start can
        // trail recognition. Sequence breaks ties on the same controller ms.
        if(support_sequence_ && (!same_owner(frame) || at<support_pressed_at_ ||
           sequence<=support_sequence_ || (first_sequence?
               (first_sequence<=support_sequence_ || first_sequence>sequence):at==support_pressed_at_)))return false;
        if(!policy_.valid() || busy() || release_.pending() || episode_.established() || !sequence ||
           (direction!=-1 && direction!=1) || at>now || now-at>policy_.air_request_ms ||
           !fresh(frame,now) || !eligible(frame))return false;
        origin_=frame;direction_=direction;at_=at;sequence_=sequence;pending_=true;
        admission_.reset();episode_.reset();input_.cancel();shaken_=false;
        return true;
    }
    // The new pair authorizes one side change after a physical Pivot. Keep
    // the lease ID used for meter state, endpoints and combo deduplication.
    bool switch_after_pivot(const Frame& f,int target,std::uint64_t first_at,
                            std::uint64_t terminal_at,std::uint64_t now) noexcept {
        const auto& pivot=episode_.pivot_evidence();
        if(!input_.busy() || !episode_.owned() || !supported(f,now) || target!=-direction_ ||
           !switch_ground(f) || pending_ || release_.pending() || support_sequence_ ||
           pivot.status!=BalanceEpisode::PivotStatus::observed || pivot.episode!=episode_.serial() ||
           pivot.successor!=episode_.pose() || first_at<=pivot.completed_at ||
           first_at>=terminal_at || terminal_at>now || now-terminal_at>150 ||
           f.physics_step<=pivot.completed_step)return false;
        turn_.cancel();turn_link_={};admission_.reset();
        change_={f,now};
        change_.begin_step=f.physics_step;
        return true;
    }
    bool switching() const noexcept {return change_.started!=0;}
    // A closed meter can have its original endpoint waiting in a client page.
    // Only advance from neutral after the owner drains a suspended row and
    // positively renews the same hold. No new pressure while that is unknown.
    void read_switch(const Frame& f,const BalanceReceipt& row) noexcept {
        if(switching() && f.valid && same_owner(f) && f.physics_step>change_.begin_step &&
           f.physics_step<=change_.last.physics_step && row.episode==episode_.serial() &&
           row.input_sequence==sequence_ && row.holding && !row.supported)change_.read=true;
    }
    void renew_switch() noexcept {if(switching() && change_.read)change_.renewed=true;}
    bool contact_publication(const Frame& f,unsigned contacts,std::uint64_t now) const noexcept {
        if(!switching() || !current_switch(f,now) || !change_.neutral)return false;
        if(!change_.both)return contacts==0xc000u;
        return delivered_ && contacts==(direction_<0?0x8000u:0x4000u);
    }
    bool start_turn(const Frame& frame,RevertSide side,std::uint64_t sequence,
                    std::uint64_t pressed_at,std::uint64_t now) noexcept {
        if(!sequence || !pressed_at || pressed_at>now || now-pressed_at>150 ||
           !input_.busy() || !supported(now) || !fresh(frame,now) ||
           !same_owner(frame) || !frame.orientation.valid || frame.airborne || frame.rail_family ||
           frame.state!=100 || frame.mode!=1 || (frame.stance_and_push&0x40u) ||
           turn_.busy() || release_.pending())return false;
        cancel_support_turn();
        const bool mirror=!(frame.stance_and_push&game::build::v20260929::launches::stance_switch_mask);
        if(!turn_.start(now,side,{direction_>0,mirror,false,
            static_cast<std::int16_t>(direction_*20000),false},true))return false;
        turn_link_={direction_,now,0,frame.owner_generation,frame.stance_and_push&0x20u,
            sequence,frame.physics_step,frame.contact_generation,false};
        turn_link_.orientation=frame.orientation;
        // One press must not maintain stick pressure indefinitely in state 101.
        turn_link_.limit_native_duration=true;
        pivot_coasting_=false;
        (void)episode_.begin_pivot(now,frame,motion_,now);
        return true;
    }
    // Generic supported turn. The caller must already own the original input
    // and qualify its gameplay context. The existing native trajectory remains
    // the sole stick writer; no physical turn or successor support is inferred.
    bool start_support_turn(const Frame& frame,RevertSide side,std::uint64_t sequence,
                            std::uint64_t pressed_at,std::uint64_t now) noexcept {
        if(!policy_.valid() || !sequence || !pressed_at || pressed_at>now ||
           now-pressed_at>policy_.air_request_ms || busy() || episode_.established() ||
           release_.pending() || turn_.busy() || !fresh(frame,now) || frame.airborne ||
           frame.rail_family || frame.state!=100 || frame.mode!=1 || frame.contacts!=0xc000u ||
           !frame.flip_known || !frame.selection_object || frame.flip_id!=-1 ||
           (frame.stance_and_push&0x40u))return false;
        support_preparation_.start(ControlObservation::from_frame(frame),now);
        if(!support_preparation_.started_at())return false;
        const bool mirror=!(frame.stance_and_push&game::build::v20260929::launches::stance_switch_mask);
        if(!turn_.start(now,side,{false,mirror,false,0,true},true)) {
            support_preparation_.cancel();return false;
        }
        origin_=support_origin_=support_last_=frame;support_sequence_=sequence;support_pressed_at_=pressed_at;support_polled_at_=now;
        support_delivered_=false;support_ready_=false;support_transition_={};
        return true;
    }
    // Native phase admission only. Physical board/body rotation remains the
    // independent BalanceEpisode evidence contract, never this input receipt.
    std::uint64_t pending_turn(const Frame& frame,std::uint64_t now) const noexcept {
        return turn_link_.pending(now,BalanceTurnLink::Observation::from_frame(frame));
    }
    RevertPlayback::Output turn_output(const Frame& frame,std::uint64_t now,bool permitted) noexcept {
        if(support_sequence_) {
            update_support_turn(frame,now);
            if(!permitted || !same_owner(frame) || !fresh(frame,now)) {
                if(pending_)stop();else cancel_support_turn();return {};
            }
            if(support_preparation_.returned() && pending_ &&
               sequence_>support_sequence_) {
                turn_.cancel();return {true,0,0,0,static_cast<std::int16_t>(direction_*20000)};
            }
            auto value=turn_.sample(now,support_preparation_.started_at()!=0);
            if(value.owns_sticks && pending_ && support_ready_ &&
               sequence_>support_sequence_ && now>=at_ &&
               now-at_<=policy_.air_request_ms)
                value.right_y=static_cast<std::int16_t>(direction_*20000);
            return value;
        }
        auto value=turn_.sample(now,permitted && same_owner(frame) && pending_turn(frame,now)!=0);
        // Native return can precede the recipe's held lateral endpoint.
        // Finish neutral on LS while preserving the original Manual pressure.
        if(turn_link_.returned_at || (pivot_coasting_ && value.phase==RevertPhase::settle))
            value.left_x=value.left_y=0;
        return value;
    }
    bool balance_turn_active() const noexcept {return turn_link_.direction!=0;}
    bool support_turn_active() const noexcept {return support_sequence_!=0;}
    // A step was published after this packet was read. The turn outlives it.
    bool overtaken(const Frame& frame,std::uint64_t now) const noexcept {
        return support_sequence_ && support_last_.valid && frame.physics_step<support_last_.physics_step &&
            same_owner(frame) && fresh(frame,now);
    }
    bool needs_motion() const noexcept {return busy() || episode_.grounded();}
    bool busy() const noexcept {return pending_ || input_.busy();}
    // Recognized in the air and still waiting for the ground. It has no wheel
    // to balance on yet, so a flight that turns the board may carry on.
    bool prepares_landing() const noexcept {
        return busy() && origin_.airborne && !support_sequence_ && !switching() &&
            (pending_ || input_.from_air()) && !input_.confirmed();
    }
    bool established() const noexcept {return episode_.established();}
    bool supported(std::uint64_t now) const noexcept {return !change_.started && episode_.actuatable(now);}
    bool retains_pressure(const Frame& frame,std::uint64_t now) const noexcept {
        return !change_.started && input_.busy() && same_owner(frame) && episode_.retains_pressure(frame,now);
    }
    bool supported(const Frame& frame,std::uint64_t now) const noexcept {
        return supported(now) && fresh(frame,now) && same_owner(frame) && !frame.airborne &&
            !frame.rail_family && frame.state==100 && frame.mode==1 && !(frame.stance_and_push&0x40u) &&
            frame.contacts==(direction_<0?0x4000u:0x8000u);
    }
    bool reserve_vertical() const noexcept {return busy() || neutral_pending_ || release_.pending() || turn_.busy();}
    void stop() noexcept {
        if(change_.started) {
            if(change_.neutral)episode_.release_delivery(change_.last,true);
            admission_.reset();change_={};
        }
        neutral_pending_=neutral_pending_ || delivered_;
        pending_=false;input_.cancel();turn_.cancel();turn_link_={};cancel_support_turn();
        episode_.observe_pivot({}, {}, 0);
    }
    void depart() noexcept {if(!busy())episode_.depart();}
    void putdown(const Frame& frame,std::uint64_t now) noexcept {
        stop();
        (void)release_.step(now,frame.owner_generation,fresh(frame,now),contact(frame),true,frame.physics_step);
    }
    void observe(const Frame& frame,const BalanceEpisode::PivotMotion& motion={}) noexcept {
        motion_=motion;
        shake(frame);
        update_support_turn(frame,frame.sampled_at,true);
        release_.retire_observed(frame.sampled_at,frame);
        turn_link_.observe(BalanceTurnLink::Observation::from_frame(frame));
        if(change_.started) {
            if(frame==change_.last)return;
            if(!advance_switch(frame))stop();
        }
        (void)episode_.observe(frame,pending_turn(frame,frame.sampled_at),frame.state==300,admission_.levelling(frame));
        const float prior_angle=episode_.pivot_evidence().board_radians;
        episode_.observe_pivot(frame,motion,pending_turn(frame,frame.sampled_at));
        // Stop holding the lateral endpoint when the last measured step
        // projects the board through a half-turn. Keep the original sweep,
        // RS pressure and return proof. Never reapply LS on a slower sample.
        const auto& pivot=episode_.pivot_evidence();
        if(frame.state==101 && turn_link_.native_started && pivot.transition==turn_link_.started &&
           pivot.status==BalanceEpisode::PivotStatus::tracking) {
            constexpr float half_turn=3.14159265358979323846f;
            const float delta=pivot.board_radians-prior_angle;
            if(pivot.board_radians*delta>0 && pivot.board_radians*pivot.body_radians>0 &&
               std::abs(pivot.board_radians+delta)>=half_turn)pivot_coasting_=true;
        }
        if(episode_.ended())stop();
        const auto admitted=admission_.sample(frame.sampled_at,frame,frame.valid,input_.busy());
        episode_.admit(frame,admitted);
    }
    BalanceInput::Output output(const Frame& frame,std::uint64_t now,bool permitted,
                               bool conflict,bool held_direction,bool native_push_contact=false) noexcept {
        if(!permitted || conflict || (frame.valid && !same_owner(frame))) {
            stop();release_.reset();
        }
        if(release_.pending()) {
            (void)release_.step(now,frame.owner_generation,fresh(frame,now),contact(frame),false,frame.physics_step);
            if(release_.pending())return {true,false,0,false};
        }
        if(change_.started) {
            if(!current_switch(frame,now))stop();
            else return {true,false,switch_pressure(),false};
        }
        update_support_turn(frame,now);
        if(turn_link_.direction) {
            if(!pending_turn(frame,now)) {turn_link_={};turn_.cancel();}
            else if(!turn_link_.issued && turn_link_.confirmed_at && frame.state==100 && frame.mode==1) {
                // Reattribute the same RS pressure only after original native
                // 101->100 and corroborated fakie change. Successor contact
                // still requires its independent original observation pair.
                input_.cancel();
                if(input_.request(now,direction_,false,true,false,turn_link_.started,sequence_))
                    turn_link_.issued=true;
            }
        }
        if(pending_) {
            if(now<at_ || now-at_>(origin_.airborne?policy_.in_flight():policy_.air_request_ms) ||
               (frame.valid && !eligible(frame)))stop();
            else if(fresh(frame,now) && frame.state!=101 && !(frame.stance_and_push&0x40u) &&
                    (!support_sequence_ || support_preparation_.returned())) {
                const bool air=origin_.airborne;
                const bool flight=air && frame.airborne && same_flight(frame);
                // Ground preparation cannot borrow a later flight; AIR
                // preparation cannot borrow a different landing/flight.
                const bool landed=air && !frame.airborne && frame.state==100 && frame.mode==1 &&
                    frame.airborne_episode==origin_.airborne_episode && frame.air_departure>origin_.air_departure &&
                    frame.air_departure-origin_.air_departure==1 && (frame.contacts==0xc000u || frame.contacts==0x4000u || frame.contacts==0x8000u);
                // Landing can precede the first output packet of a request
                // recognized in air. Keep its original deadline and flight;
                // physical support still requires subsequent delivery/admission.
                if((!air && frame.airborne) || (air && !flight && !landed))stop();
                else if(input_.request(now,direction_,frame.airborne,true,air && !landed,at_,sequence_,
                    air && held_direction,flight))pending_=false;
            }
        }
        // Partial pressure during native101 is preparation only. The same
        // recognized request waits for100; neither delivery nor a label can
        // admit a physical balance episode here.
        if(pending_ && support_ready_ && support_sequence_ &&
           sequence_>support_sequence_ && frame.state==101)
            return {true,false,static_cast<std::int16_t>(direction_*20000),false};
        auto support=contact(frame);
        // A native push can publish the opposite truck after this request
        // began. Reuse its bounded native contact proof during acquisition;
        // that kick is neither balance confirmation nor an opposite Manual.
        // Established episodes and independent admission keep actual contact.
        if(!episode_.established() && native_push_contact &&
           (support==BalanceInput::Support::rear_truck || support==BalanceInput::Support::front_truck))
            support=BalanceInput::Support::riding;
        // Neither truck counts for or against the Manual while it levels out.
        if(admission_.levelling(frame))support=BalanceInput::Support::unknown;
        // Nor while a curb or a bump has the board, before the Manual has begun.
        shake(frame);
        if(shaken_) {
            if(now<at_ || now-at_>shaken_ms)stop();
            support=BalanceInput::Support::unknown;
        }
        // Original episode ownership retains pressure through native contact
        // rebound. Only its independent support predicate permits integration.
        if(episode_.established() && episode_.owned() && frame.valid &&
           frame.state==100 && frame.mode==1 && !frame.airborne)
            support=episode_.pose();
        const bool was=input_.busy();
        auto value=input_.sample(now,support,false,false,episode_.established(),false,
            held_direction,same_flight(frame) || admission_.landing_continues(frame,now),
            pending_turn(frame,now)!=0);
        if(was && !input_.busy())neutral_pending_=neutral_pending_ || delivered_;
        if(!value.owns_stick && neutral_pending_)return {true,false,0,false};
        return value;
    }
    // Called only after this exact output won the final controller packet.
    // Sampling or requesting a hold never counts as native delivery.
    void delivered(const Frame& frame,std::uint64_t now,const BalanceInput::Output& output,
                   std::int16_t final_x,std::int16_t final_y) noexcept {
        // A later native writer can replace the sampled preparation or neutral.
        // Only the exact final RS packet acknowledges delivery to the game.
        if(!output.owns_stick || final_x || final_y!=output.y)return;
        if(change_.started) {
            if(!current_switch(frame,now) || output.y!=switch_pressure())return;
            change_.delivered_at=now;
            if(!output.y) {
                change_.neutral=true;delivered_=false;return;
            }
            delivered_=true;
            admission_.observe(now,frame,{true,true,false,false,false,-direction_,change_.started,at_,{}},true);
            (void)episode_.delivery(frame,{true,true,-direction_,change_.started,{}},true);
            return;
        }
        if(!output.y) {
            episode_.release_delivery(frame,true);neutral_pending_=delivered_=false;return;
        }
        if(pending_ && support_sequence_ && support_ready_ && frame.state==101 &&
           output.y==direction_*20000 && fresh(frame,now)) {
            support_delivered_=delivered_=true;return;
        }
        if(!input_.busy() || output.y!=input_.requested()*20000 || !fresh(frame,now))return;
        delivered_=true;
        const BalanceAdmission::Transition successor=turn_link_.issued?
            BalanceAdmission::Transition{turn_link_.owner,turn_link_.step,turn_link_.contact,turn_link_.confirmed_at}:
            support_transition_;
        const BalanceAdmission::Delivery delivery{true,true,input_.from_air(),input_.held_air(),
            input_.air_episode_owned(),input_.requested(),input_.requested_at(),input_.recognized_at(),successor};
        admission_.observe(now,frame,delivery,true);
        (void)episode_.delivery(frame,{true,true,input_.requested(),input_.requested_at(),successor},true);
    }
    BalanceReceipt receipt(std::uint64_t now) const noexcept {
        return {pending_,input_.busy(),supported(now),episode_.airborne(),episode_.ended(),
            direction_,sequence_,at_,episode_.serial(),episode_.integration_step(),release_.pending(),episode_.pivot_evidence()};
    }
private:
    // A Manual flicked on the ground takes about 0.2 s to lift its truck. A curb or a
    // bump in that time throws the board up, and it comes down one truck at a time.
    // The other truck first looked like the wrong Manual, and the flick was dropped
    // (AC497, 2 of 3 up a curb). So the trucks say nothing until all four wheels are
    // down again. A flick is kept for 0.7 s, as one made during a Revert.
    static constexpr std::uint64_t shaken_ms=700;
    void shake(const Frame& frame) noexcept {
        if(!input_.busy() || input_.from_air() || input_.confirmed() || episode_.established() ||
           support_sequence_ || turn_link_.direction || switching()) {shaken_=false;return;}
        if(!fresh(frame,frame.sampled_at) || !same_owner(frame))return;
        if(frame.airborne || !frame.contacts)shaken_=true;
        else if(frame.state==100 && frame.mode==1 && frame.contacts==0xc000u)shaken_=false;
    }
    bool shaken_{};
    struct TruckSwitch {
        Frame last{};
        std::uint64_t started{},delivered_at{};
        std::uint64_t begin_step{};
        bool neutral{},both{},read{},renewed{};
        Frame previous{}; // The step before the last one, once there is one.
    } change_;
    static bool switch_ground(const Frame& f) noexcept {
        return f.state==100 && f.mode==1 && !f.airborne && !f.rail_family &&
            !(f.stance_and_push&0x40u) && f.flip_known && f.flip_id==-1 && f.selection_object;
    }
    bool within_switch(std::uint64_t now) const noexcept {
        const auto last=change_.delivered_at?change_.delivered_at:change_.started;
        return now>=last && now-last<=150 && now-change_.started<policy_.acquisition_ms;
    }
    bool current_switch(const Frame& f,std::uint64_t now) const noexcept {
        // Reading a controller packet and delivering it take separate locks. A
        // step published in between leaves the packet one step behind. The
        // change has already followed that step, so the packet stays current.
        const bool behind=change_.previous.valid && f==change_.previous &&
            f.physics_step+1==change_.last.physics_step;
        return fresh(f,now) && (f==change_.last || behind) && within_switch(now);
    }
    std::int16_t switch_pressure() const noexcept {
        return static_cast<std::int16_t>(change_.both && change_.renewed?-direction_*20000:0);
    }
    bool advance_switch(const Frame& f) noexcept {
        const auto& last=change_.last;
        if(!fresh(f,f.sampled_at) || !same_owner(f) || !switch_ground(f) ||
           f.action_generation!=last.action_generation || f.mode_generation!=last.mode_generation ||
           f.selection_generation!=last.selection_generation ||
           f.stance_and_push!=last.stance_and_push || f.selection_object!=last.selection_object ||
           f.physics_step!=last.physics_step+1 || f.sampled_at<=last.sampled_at ||
           f.sampled_at-last.sampled_at>150 || !within_switch(f.sampled_at) ||
           f.contact_generation!=last.contact_generation+(f.contacts!=last.contacts))return false;
        if(!change_.both) {
            if(f.contacts==0xc000u && change_.neutral)change_.both=true;
            else if(f.contacts!=last.contacts)return false;
        } else if(f.contacts!=0xc000u) {
            const auto next=admission_.sample(f.sampled_at,f,true,true);
            if(!episode_.switch_truck(f,next,-direction_))return false;
            direction_=-direction_;
            input_.cancel();
            input_.resume({true,direction_,change_.started,at_,sequence_,false});
            change_={};
            return true;
        }
        change_.previous=last;
        change_.last=f;
        return true;
    }
    void cancel_support_turn() noexcept {
        if(support_sequence_)turn_.cancel();
        support_preparation_.cancel();support_sequence_=support_pressed_at_=0;support_ready_=support_delivered_=false;
        support_transition_={};
    }
    void update_support_turn(const Frame& frame,std::uint64_t now,bool publication=false) noexcept {
        if(!support_sequence_)return;
        // An original physics frame can reach input before listener dispatch.
        // Only the identical already-consumed frame is idempotent here; this
        // cannot renew its timestamp or excuse a backward controller clock.
        if(publication && now<support_polled_at_ && frame==support_last_)return;
        // Reading and delivering a controller packet take separate locks. A step
        // published in between leaves the packet one frame behind, which adds
        // nothing and breaks nothing. A new step can also be stamped before the
        // packet that beat it here, so judge it by the later clock.
        if(!publication && overtaken(frame,now))return;
        if(publication && now<support_polled_at_ && frame.physics_step>support_last_.physics_step)
            now=support_polled_at_;
        support_ready_=support_preparation_.observe(ControlObservation::from_frame(frame),now);
        if(!support_preparation_.started_at()) {if(pending_)stop();else cancel_support_turn();return;}
        support_last_=frame;support_polled_at_=now;
        if(support_preparation_.returned() && pending_ && sequence_>support_sequence_) {
            // Native return owns the stop time. Client balance publication may
            // trail it; a consumed entry throw must not prolong native steering.
            turn_.cancel();
            if(support_delivered_ && !support_transition_.ack_at)
                support_transition_={support_origin_.owner_generation,support_origin_.physics_step,
                    support_origin_.contact_generation,frame.sampled_at};
        }
    }
    static bool fresh(const Frame& frame,std::uint64_t now) noexcept {
        return frame.valid && frame.owner.valid() && frame.owner_generation && frame.contact_generation &&
            frame.action_generation && frame.physics_step && now>=frame.sampled_at && now-frame.sampled_at<=150;
    }
    static bool eligible(const Frame& frame) noexcept {
        return !frame.rail_family && (frame.airborne?
            ((frame.state==200 || frame.state==201) && (frame.mode==1 || frame.mode==2) &&
             !frame.contacts && frame.airborne_episode && frame.flip_known):
            ((frame.state==100 || frame.state==101) && frame.mode==1));
    }
    bool same_owner(const Frame& frame) const noexcept {
        return frame.owner==origin_.owner && frame.owner_generation==origin_.owner_generation;
    }
    bool same_flight(const Frame& frame) const noexcept {
        return frame.valid && same_owner(frame) && origin_.airborne && frame.airborne &&
            frame.airborne_episode==origin_.airborne_episode && frame.air_departure==origin_.air_departure;
    }
    static BalanceInput::Support contact(const Frame& frame) noexcept {
        using Support=BalanceInput::Support;
        if(!frame.valid)return Support::unknown;
        if(frame.state==300)return Support::bail;
        if(frame.rail_family || frame.state==701)return Support::rail;
        if(frame.airborne)return Support::air;
        if(frame.state!=100 || frame.mode!=1)return Support::unknown;
        return frame.contacts==0x4000u?Support::rear_truck:frame.contacts==0x8000u?Support::front_truck:
            frame.contacts==0xc000u?Support::riding:Support::unknown;
    }
    BalancePolicy policy_;
    BalanceInput input_;
    BalanceAdmission admission_;
    BalanceEpisode episode_;
    BalanceRelease release_;
    BalanceTurnLink turn_link_;
    BalanceEpisode::PivotMotion motion_{};
    RevertPlayback turn_;
    SupportTurnPreparation<ControlObservation> support_preparation_;
    Frame support_origin_{},support_last_{};
    BalanceAdmission::Transition support_transition_{};
    std::uint64_t support_sequence_{},support_pressed_at_{},support_polled_at_{};
    bool support_ready_{},support_delivered_{};
    Frame origin_{};
    int direction_{};
    std::uint64_t at_{},sequence_{};
    bool pending_{},delivered_{},neutral_pending_{},pivot_coasting_{};
};
}
