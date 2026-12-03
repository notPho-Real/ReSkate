#pragma once
#include <algorithm>
#include <cmath>

namespace dingosdk::skater_control {
// Per-original-step scalar resistance accounting. The caller chooses the
// target-speed policy and limits; actual native collision loss is credited
// once and never restored. This model neither owns nor writes a native body.
struct ResistanceCurve {
    float soft_limit{},hard_limit{},linear{},quadratic{},above_limit{};
    bool operator==(const ResistanceCurve&) const = default;
    bool valid() const noexcept {
        return std::isfinite(soft_limit) && soft_limit>0 && soft_limit<=100 &&
            std::isfinite(hard_limit) && hard_limit>=soft_limit && hard_limit<=100 &&
            std::isfinite(linear) && linear>=0 && linear<=100 &&
            std::isfinite(quadratic) && quadratic>=0 && quadratic<=1 &&
            std::isfinite(above_limit) && above_limit>=0 && above_limit<=1;
    }
    float select(float speed,float seconds,bool limits_known) const noexcept {
        if(!limits_known)return speed;
        speed=std::min(speed,hard_limit);
        const auto wind=[seconds](float value,float coefficient) noexcept {
            return std::max(0.f,value-coefficient*seconds*value*value);
        };
        if(speed>soft_limit)speed=wind(speed,above_limit);
        speed=wind(speed,quadratic);
        return std::max(0.f,speed-linear*seconds);
    }
};
class ResistanceBudget {
public:
    void reset() noexcept { primed_=limits_known_=false;previous_=0; }
    void observe(float speed,float soft_limit) noexcept {
        if(!std::isfinite(speed) || speed<0 || speed>=1000) {reset();return;}
        limits_known_=limits_known_ || speed<=soft_limit;
        primed_=true;previous_=speed;
    }
    template<class Select>
    float step(float dt,float speed,float soft_limit,float hard_limit,bool prime_fast,Select select) noexcept {
        if(!std::isfinite(speed) || speed<0 || speed>=1000 ||
           !std::isfinite(dt) || dt<.005f || dt>.04f) {reset();return 0;}
        if(!primed_) {
            limits_known_=speed<=soft_limit;
            if(!limits_known_ && !prime_fast)return 0;
            previous_=speed;primed_=true;return 0;
        }
        if(speed<=soft_limit)limits_known_=true;
        const float baseline=std::max(previous_,speed);
        const float required_loss=std::max(0.f,baseline-select(baseline,limits_known_));
        const float native_loss=std::max(0.f,previous_-speed);
        const float extra_loss=std::max(0.f,required_loss-native_loss);
        const float target=std::min(limits_known_?hard_limit:speed,std::max(0.f,speed-extra_loss));
        previous_=target;
        return target-speed;
    }
private:
    float previous_{};
    bool primed_{},limits_known_{};
};
}
