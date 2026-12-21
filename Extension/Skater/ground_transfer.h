#pragma once
#include "rail_entry.h"
#include "Engine/Game/Skater/contact_sample.h"
#include <cmath>

namespace dingosdk::control_program {
// Experimental rear Manual handoff. No gameplay state or target is written.
// Replace only the existing rear pressure for one published step after
// physical deck contact with the interior of one allowed, level segment.
struct GroundTransfer {
    using Vector=std::array<float,3>;
    RailEntrySnapshot offer{};
    Vector a{},b{};
    std::uint64_t observed{},spent_session{},spent_press{},spent_step{};
    static float dot(const Vector& x,const Vector& y) noexcept {
        return x[0]*y[0]+x[1]*y[1]+x[2]*y[2];
    }
    static Vector delta(const Vector& x,const Vector& y) noexcept {
        return {x[0]-y[0],x[1]-y[1],x[2]-y[2]};
    }
    static bool allowed(const RailEntrySnapshot& p) noexcept {
        return p.decision==RailEntryDecision::allow && p.state==100 && p.controller<4 &&
            p.session && p.owner_generation && p.sequence && p.step && p.at;
    }
    bool top(const skater_control::ContactSample& c,const Vector& v) const noexcept {
        if(!c.known || !c.publication || c.state!=100 || c.state_after!=100 ||
           !c.count || c.count>c.contacts.size())return false;
        const auto axis=delta(b,a);
        const float len=dot(axis,axis),speed=dot(v,v),travel=dot(axis,v);
        if(!(len>=.25f && len<=10000.f && axis[1]*axis[1]<=.01f*len &&
             speed>=1.f && speed<=400.f && travel*travel>=.75f*speed*len))return false;
        unsigned matches=0;
        for(std::size_t i=0;i<c.count;++i) {
            const auto& point=c.contacts[i];
            if(point.bone!=8)continue;
            const float norm=dot(point.normal,point.normal);
            if(!(point.identity_valid && point.static_body && point.normal[1]>=.90f &&
                 norm>.95f && norm<1.05f))return false;
            auto residual=delta(point.point,a);
            const float t=dot(residual,axis)/len;
            if(!(t>0 && t<1 && t*t*len>.04f && (1-t)*(1-t)*len>.04f))return false;
            for(unsigned j=0;j<3;++j)residual[j]-=axis[j]*t;
            if(!(dot(residual,residual)<=.0025f))return false;
            ++matches;
        }
        return matches==1;
    }
    bool pulse(const RailEntrySnapshot& live,std::uint64_t now,std::uint64_t past,
               std::uint64_t published,const skater_control::ContactSample& c,const Vector& v) noexcept {
        if(!allowed(offer) || !allowed(live) || live.session!=offer.session ||
           live.owner_generation!=offer.owner_generation || live.sequence!=offer.sequence ||
           live.controller!=offer.controller || live.step<=offer.step || live.step-offer.step!=1 ||
           !past || observed<past || observed>published || offer.at>observed || observed-offer.at>40 ||
           live.at!=now || now<published || now-observed>65 || c.sampled_at<=past || c.sampled_at<observed ||
           c.sampled_at>published || !top(c,v))return false;
        if(spent_session==live.session && spent_press==live.sequence)return spent_step==live.step;
        spent_session=live.session;spent_press=live.sequence;spent_step=live.step;
        return true;
    }
};
}
