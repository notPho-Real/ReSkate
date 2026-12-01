#include "Extension/ArcadeMode/arcade_balance_input.h"
#include <cstdio>
#include <limits>
using namespace dingosdk::arcade_mode;
namespace {
const char* b(bool value){return value?"true":"false";}
void number(float value) {
    if(std::isnan(value))std::printf("(0/0)");
    else if(!std::isfinite(value))std::printf("%smath.huge",value<0?"-":"");
    else std::printf("%.9g",static_cast<double>(value));
}
void parameters(const GameplayProfile& profile,unsigned id,unsigned seed) {
    const auto p=profile.balance(PhysicalBalanceKind::manual);
    std::printf("{id=%u,seed=%u,p={",id,seed);
    const char* names[]{"cheese","cheese_frames","gravity","instability_rate","instability_base",
        "minimum_speed","random_speed","repeat_minimum","repeat_multiplier","lean_repeat_multiplier",
        "correction_acceleration","endpoint"};
    const float values[]{p.cheese,p.cheese_frames,p.gravity,p.instability_rate,p.instability_base,
        p.minimum_speed,p.random_speed,p.repeat_minimum,p.repeat_multiplier,p.lean_repeat_multiplier,
        p.correction_acceleration,p.endpoint};
    for(unsigned i=0;i<std::size(values);++i){std::printf("%s=",names[i]);number(values[i]);std::printf(",");}
    std::printf("},rows={\n");
}
void expected(const ManualPhysics& physics,const PhysicalBalanceSample& out,bool action) {
    std::printf("expected={%s,%s,",b(out.valid),b(out.active));
    for(float v:{out.position,out.velocity,out.elapsed,out.repeat_pressure}) {number(v);std::printf(",");}
    std::printf("\"%s\",",out.exit==BalanceExit::bail?"bail":out.exit==BalanceExit::putdown?"putdown":"none");
    number(out.applied_correction);
    std::printf(",%s,%s,%s}},\n",b(physics.nose()),b(physics.closed()),b(action));
}
void begin(ManualPhysics& physics,bool nose) {
    const bool ok=physics.begin(nose);
    std::printf("{op=\"begin\",nose=%s,",b(nose));expected(physics,physics.snapshot(),ok);
}
void adjust(ManualPhysics& physics,ManualBalanceAdjustment a) {
    const bool ok=physics.adjust(a);
    std::printf("{op=\"adjust\",a={");
    for(float value:{a.time_multiplier,a.time_add_seconds,a.lean_multiplier,a.lean_add_signed,a.speed_multiplier,a.speed_add_signed}) {
        number(value);std::printf(",");
    }
    std::printf("},");expected(physics,physics.snapshot(),ok);
}
void sample(ManualPhysics& physics,float dt,PhysicalManualControl control) {
    const auto out=physics.sample(dt,control);
    std::printf("{op=\"sample\",dt=");number(dt);std::printf(",amount=");number(control.amount);
    std::printf(",held=%s,released=%s,elapsed=%llu,",b(control.held),b(control.released),
        static_cast<unsigned long long>(control.elapsed_ms));
    expected(physics,out,true);
}
}
int main() {
    std::printf("return {\n");unsigned fixture{};
    for(unsigned rate:{30u,60u,120u})for(bool nose:{false,true})for(unsigned scenario=0;scenario<3;++scenario) {
        GameplayProfile profile;const unsigned seed=scenario==0?0u:scenario==1?1u:0xffffffffu;
        parameters(profile,++fixture,seed);ManualPhysics physics(profile,seed);begin(physics,nose);
        const auto dt=1.0f/static_cast<float>(rate);
        for(unsigned step=0;step<rate*6;++step) {
            if(scenario==2 && step==rate*2) {
                physics.transfer(!nose);std::printf("{op=\"transfer\",nose=%s,",b(!nose));
                expected(physics,physics.snapshot(),true);
            }
            const auto before=physics.snapshot();
            const float correction=scenario==0?0.f:
                (before.position+before.velocity*8>0?-1.f:1.f);
            sample(physics,dt,{correction,scenario!=0,true,static_cast<std::uint64_t>(step)*1000/rate});
        }
        begin(physics,nose);
        physics.stop();std::printf("{op=\"stop\",");expected(physics,physics.snapshot(),true);
        begin(physics,nose);adjust(physics,{1,0,0,0,0,0});sample(physics,dt,{0,false,true,1000});
        physics.reset();std::printf("{op=\"reset\",");expected(physics,physics.snapshot(),true);
        begin(physics,!nose);adjust(physics,{1,0,0,0,0,0});sample(physics,dt,{0,false,true,1000});
        adjust(physics,{.5f,-1,.8f,15,1.2f,-2});sample(physics,dt,{1,true,true,999});
        sample(physics,dt,{-1,true,true,1000});
        adjust(physics,{1,0,1,0,std::numeric_limits<float>::infinity(),0});
        sample(physics,0,{0,false,true,1000});
        begin(physics,nose);sample(physics,.251f,{0,false,true,1000});
        begin(physics,nose);sample(physics,dt,{std::numeric_limits<float>::quiet_NaN(),true,true,1000});
        std::printf("}},\n");
    }
    for(bool nose:{false,true})for(float lean:{-3999.f,3999.f})for(unsigned age:{0u,999u,1000u,1001u}) {
        GameplayProfile profile;parameters(profile,++fixture,1);ManualPhysics physics(profile);
        begin(physics,nose);adjust(physics,{1,0,0,lean,0,0});
        sample(physics,.017f,{lean<0?-1.f:1.f,true,true,age});
        std::printf("}},\n");
    }
    for(bool nose:{false,true}) {
        GameplayProfile profile;parameters(profile,++fixture,1);ManualPhysics physics(profile);begin(physics,nose);
        BalanceControl controls;
        for(unsigned at:{0u,0u,1u,500u,999u,1000u,1001u,6000u})for(unsigned mask=0;mask<4;++mask) {
            const bool available=mask!=0;const auto lean=physics.snapshot().position;
            controls.begin_manual(at);
            const auto effective=controls.poll_manual(at,lean,{(mask&1u)!=0,(mask&2u)!=0},available);
            const auto input=controls.manual_input();
            const auto out=physics.sample(1.0f/60,input);
            std::printf("{op=\"controlled_sample\",now=%u,buttons=%u,available=%s,lean=",at,mask,b(available));number(lean);
            std::printf(",control={");number(input.amount);
            std::printf(",%s,%s,%llu,",b(input.held),b(input.released),static_cast<unsigned long long>(input.elapsed_ms));
            number(effective);std::printf("},");expected(physics,out,true);
        }
        std::printf("}},\n");
    }
    std::printf("}\n");
}
