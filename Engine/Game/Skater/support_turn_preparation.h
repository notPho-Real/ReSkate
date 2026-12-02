#pragma once
#include <cstdint>

namespace dingosdk::skater_control {
// Read-only lifetime of the native supported-turn preparation (100 -> 101 ->
// 100). A caller must independently authorize the action and original input.
// This grants no stick, balance admission, physical rotation or score evidence.
// Caller policy supplies the wait window; publication remains native-fresh.
template<class Observation>
class SupportTurnPreparation {
public:
    SupportTurnPreparation(std::uint64_t waiting_ms,std::uint64_t publication_ms) noexcept
        : waiting_ms_(waiting_ms),publication_ms_(publication_ms) {}
    void cancel() noexcept { active_=entered_=returned_=false; origin_=last_={};return_at_=0; }
    void start(const Observation& native,std::uint64_t now) noexcept {
        cancel();
        if(!waiting_ms_ || waiting_ms_>2000 || !publication_ms_ || publication_ms_>150 ||
           !native.required || !native.fresh(now) || !native.flip.valid || !native.flip.object ||
           native.flip.id!=-1 || native.flip.state!=100 || native.flip.mode>1 ||
           native.airborne || native.rail_family || (native.flip.stance&0x40u))return;
        origin_=last_=native;started_=last_poll_=now;active_=true;
    }
    bool observe(const Observation& native,std::uint64_t now) noexcept {
        if(!active_)return false;
        if(!native.required || !native.fresh(now) || !native.follows(last_) ||
           now<last_poll_ || now-last_poll_>publication_ms_ ||
           native.generations.owner!=origin_.generations.owner || !native.flip.valid ||
           native.flip.object!=origin_.flip.object || native.flip.id!=origin_.flip.id ||
           native.airborne || native.rail_family || native.air_episode()!=origin_.air_episode() ||
           native.flip.mode>1 || (native.flip.stance&0x40u) ||
           (native.flip.stance&~0x20u)!=(origin_.flip.stance&~0x20u)) {
            cancel();return false;
        }
        if(native.flip.state==100) {
            if(entered_) {
                // A client admission snapshot may trail this native return.
                // Retain only existing partial input through its publication
                // lease. The original return time cannot be renewed.
                const bool same_return=(returned_ || (native.physics_step>last_.physics_step &&
                    native.sampled_at>last_.sampled_at)) && native.generations.action>origin_.generations.action &&
                    native.generations.action-origin_.generations.action==2 && native.flip.mode==1;
                if(!same_return) {cancel();return false;}
                if(!returned_)return_at_=native.sampled_at;
                if(now<return_at_ || now-return_at_>publication_ms_) {cancel();return false;}
                returned_=true;
            } else if(native.generations.action!=origin_.generations.action ||
               now<started_ || now-started_>waiting_ms_) { cancel();return false; }
        } else if(!returned_ && native.flip.state==101 && native.physics_step>origin_.physics_step &&
                  native.sampled_at>origin_.sampled_at &&
                  native.generations.action>origin_.generations.action &&
                  native.generations.action-origin_.generations.action==1) {
            entered_=true;
        } else { cancel();return false; }
        last_=native;last_poll_=now;
        return entered_ && native.flip.mode==1 && native.contacts_known && (native.contacts&0xc000u);
    }
    std::uint64_t started_at() const noexcept { return active_?started_:0; }
    bool returned() const noexcept { return returned_; }
private:
    std::uint64_t waiting_ms_,publication_ms_;
    Observation origin_{},last_{};
    std::uint64_t started_{},last_poll_{},return_at_{};
    bool active_{},entered_{},returned_{};
};
}
