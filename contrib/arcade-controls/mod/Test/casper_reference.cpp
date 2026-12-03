#include "Extension/ArcadeMode/arcade_custom_flatland.h"
#include <cstdio>
#include <limits>
using namespace dingosdk::arcade_mode;
namespace {
const char* boolean(bool value){return value?"true":"false";}
void id(const char* key,std::uint64_t value) {
    std::printf("%s='%llu',",key,static_cast<unsigned long long>(value));
}
void number(float value) {
    if(std::isnan(value))std::printf("(0/0)");
    else if(std::isinf(value))std::printf(value>0?"math.huge":"-math.huge");
    else std::printf("%.9g",static_cast<double>(value));
}
}
int main() {
    const char* names[]{"unknown","ordinary","rough","sealed","slick"};
    std::puts("return {admission={");
    for(const bool nose:{false,true})for(const bool large:{false,true})
    for(unsigned fault=0;fault<27;++fault)for(unsigned material=0;material<5;++material) {
        const std::uint64_t base=large?9007199254740993ULL:1;
        CustomFlatlandContext c;c.now=1000;c.manual_episode=base;
        c.enabled=c.manual_admitted=c.balance_active=true;c.balance=.25f;
        c.manual_pose=nose?SkatePose::nose_manual:SkatePose::manual;
        auto& n=c.frame;n.valid=true;n.owner={1,2,3,4,5};
        n.owner_generation=base;n.contact_generation=2;n.action_generation=3;n.physics_step=base;
        n.sampled_at=1000;n.state=100;n.mode=1;n.contacts=nose?0x8000u:0x4000u;
        FlatlandSurfaceEvidence surface{static_cast<FlatlandSurface>(material),n.owner,
            n.owner_generation,n.contact_generation,n.physics_step,true};
        switch(fault) {
        case 1:c.enabled=false;break;
        case 2:c.manual_admitted=false;break;
        case 3:c.balance_active=false;break;
        case 4:c.competing_owner=true;break;
        case 5:c.ollie=true;break;
        case 6:c.manual_episode=0;break;
        case 7:n.valid=false;break;
        case 8:c.now=999;break;
        case 9:c.now=1150;break;
        case 10:c.now=1151;break;
        case 11:n.state=103;break;
        case 12:n.mode=2;break;
        case 13:n.contacts=0xc000;break;
        case 14:n.contacts=0;break;
        case 15:n.stance_and_push=0x20;break;
        case 16:n.stance_and_push=0x40;break;
        case 17:n.airborne=true;break;
        case 18:n.rail_family=true;break;
        case 19:c.balance=std::numeric_limits<float>::quiet_NaN();break;
        case 20:c.manual_pose=nose?SkatePose::manual:SkatePose::nose_manual;break;
        case 21:surface.verified_support_material=false;break;
        case 22:++surface.owner_generation;break;
        case 23:++surface.contact_generation;break;
        case 24:++surface.physics_step;break;
        case 25:n.action_generation=0;break;
        case 26:n.physics_step=0;break;
        }
        std::printf("{context={now=%llu,",static_cast<unsigned long long>(c.now));id("manual_episode",c.manual_episode);
        std::printf("enabled=%s,manual_admitted=%s,balance_active=%s,competing_owner=%s,ollie=%s,balance=",
            boolean(c.enabled),boolean(c.manual_admitted),boolean(c.balance_active),boolean(c.competing_owner),boolean(c.ollie));
        number(c.balance);std::printf(",manual_pose='%s',native={",c.manual_pose==SkatePose::manual?"manual":"nose_manual");
        id("owner_episode",n.owner_generation);id("contact_revision",n.contact_generation);
        id("action_revision",n.action_generation);id("step",n.physics_step);
        std::printf("valid=%s,sampled_at=%llu,state=%u,mode=%u,contacts=%u,request_flags=%u,airborne=%s,rail_family=%s}},",
            boolean(n.valid),static_cast<unsigned long long>(n.sampled_at),n.state,n.mode,n.contacts,n.stance_and_push,
            boolean(n.airborne),boolean(n.rail_family));
        std::printf("surface={verified_support_material=%s,kind='%s',",
            boolean(surface.verified_support_material),names[material]);
        id("owner_episode",surface.owner_generation);id("contact_revision",surface.contact_generation);id("step",surface.physics_step);
        std::printf("},supported=%s,friction=",boolean(c.valid()));
        number(flatland_friction(n,surface).rolling);
        std::puts("},");
    }
    std::puts("},drag={");
    for(const unsigned rate:{30u,60u,120u})for(unsigned material=0;material<5;++material)
    for(unsigned scenario=0;scenario<9;++scenario) {
        GroundResistance resistance;
        NativeInputFrame native{};native.valid=true;native.owner={1,2,3,4,5};
        native.owner_generation=1;native.contact_generation=2;native.physics_step=3;
        FlatlandSurfaceEvidence surface{static_cast<FlatlandSurface>(material),native.owner,1,2,3,true};
        const auto friction=flatland_friction(native,surface);
        std::puts("{");
        float speed=scenario==1?30.f:scenario==2?0.f:scenario==3?22.85f:5.f;
        for(unsigned step=0;step<24;++step) {
            const bool reset=step==15 && scenario==8;
            if(reset)resistance.reset();
            float dt=1.f/static_cast<float>(rate);
            if(step==5 && scenario==4)dt=.1f;
            if(step==5 && scenario==5)speed=std::numeric_limits<float>::quiet_NaN();
            if(step==5 && scenario==6)speed=1000.f;
            if(step==5 && scenario==7)dt=.004f;
            const auto delta=resistance.step(dt,speed,false,false,true,friction);
            std::printf("{reset=%s,seconds=",boolean(reset));number(dt);
            std::printf(",speed=");number(speed);
            std::printf(",rolling=");number(friction.rolling);
            std::printf(",delta=");number(delta);std::puts("},");
            if(!std::isfinite(speed) || speed>=1000)speed=5;
            else if(scenario==1)speed=std::max(0.f,speed-1.f); // Fast arrival establishes its own limits.
            else if(scenario==2)speed=step%3==0?0.f:1.f; // Starts and complete native stops.
            else speed=std::max(0.f,speed+delta+(step%4==0?-.7f:step%4==1?.2f:0.f));
        }
        std::puts("},");
    }
    std::puts("}}");
}
