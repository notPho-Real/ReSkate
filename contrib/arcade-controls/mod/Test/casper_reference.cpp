#include "Extension/ArcadeMode/arcade_custom_flatland.h"
#include "Extension/ArcadeMode/arcade_casper_motion.inl"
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
    std::puts("},selection={");
    const char* phases[]{"manual","entry","hold","flip_exit","direct_exit"};
    const char* actions[]{"balance_branch_one","balance_variant","balance_return","flip"};
    const InputAction action_values[]{InputAction::balance_branch_one,InputAction::balance_variant,
        InputAction::balance_return,InputAction::flip};
    struct Playback {
        std::uint64_t serial{},live{};
        CustomTrickPlayback adapter() {
            return {this,
                [](void* p,std::shared_ptr<const dingosdk::anim_studio::Clip>)->std::uint64_t {
                    auto& self=*static_cast<Playback*>(p);return self.live=++self.serial;
                },
                [](void* p,std::uint64_t value){return static_cast<Playback*>(p)->live==value;},
                [](void* p,std::uint64_t value){auto& self=*static_cast<Playback*>(p);if(self.live==value)self.live=0;}
            };
        }
    };
    for(unsigned initial=0;initial<5;++initial)for(unsigned command=0;command<4;++command)
    for(unsigned variant:{0u,2u,42u})for(unsigned fault=0;fault<12;++fault) {
        CustomFlatlandContext c;c.now=1000;c.manual_episode=9007199254740993ULL;
        c.enabled=c.manual_admitted=c.balance_active=true;c.manual_pose=SkatePose::manual;
        auto& n=c.frame;n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=9007199254740993ULL;
        n.contact_generation=2;n.action_generation=3;n.physics_step=4;n.sampled_at=c.now;
        n.physics_seconds=.02f;n.state=100;n.mode=1;n.contacts=0x4000u;
        const auto clip=[](float duration) {
            auto value=std::make_shared<dingosdk::anim_studio::Clip>();
            value->joints=1;value->times={0,duration};value->frames.resize(2);return value;
        };
        auto entry=clip(15),flip=clip(.5f),direct=clip(.3f);
        if(fault==10){entry->times.clear();entry->frames.clear();}
        CustomTrickClips selected{fault==7?nullptr:entry,fault==8?nullptr:flip,fault==9?nullptr:direct};
        Playback playback;auto service=playback.adapter();if(fault==11)service.begin=nullptr;
        CustomFlatland model(selected,service);
        model.observe(c);
        const auto ask=[&](InputAction action,unsigned value) {
            InputRequest r;r.action=action;r.variant=static_cast<std::uint8_t>(value);
            r.context=InputContext::balance;r.balance_origin=static_cast<std::uint8_t>(model.branch());
            r.generations=InputNativeContext::from_frame(n).generations;
            const auto adapter=model.adapter();return adapter.request(adapter.state,r);
        };
        if(initial>0)(void)ask(InputAction::balance_branch_one,2);
        if(initial>1)for(unsigned i=0;i<17;++i) {
            c.now+=20;n.sampled_at=c.now;++n.physics_step;
            (void)model.step(c,{0,0,5});
        }
        if(initial==3)(void)ask(InputAction::balance_variant,42);
        if(initial==4)(void)ask(InputAction::balance_return,0);
        if(fault==1){c.enabled=false;model.observe(c);}
        const auto before=model.phase();
        InputRequest r;r.action=action_values[command];r.variant=static_cast<std::uint8_t>(variant);
        r.context=fault==2?InputContext::ground:InputContext::balance;
        r.balance_origin=static_cast<std::uint8_t>(model.branch()+(fault==3?1u:0u));
        r.generations=InputNativeContext::from_frame(n).generations;
        if(fault==4)++r.generations.owner;
        if(fault==5)++r.generations.contact;
        if(fault==6)++r.generations.action;
        const auto adapter=model.adapter();
        const auto result=adapter.request(adapter.state,r);
        std::printf("{phase='%s',context={now=%llu,manual_episode='9007199254740993',",
            phases[static_cast<unsigned>(before)],static_cast<unsigned long long>(c.now));
        std::printf("enabled=%s,manual_admitted=true,balance_active=true,competing_owner=false,ollie=false,balance=0,manual_pose='manual',playback_available=%s,native={",
            boolean(c.enabled),boolean(service.available()));
        id("owner_episode",n.owner_generation);id("contact_revision",n.contact_generation);id("action_revision",n.action_generation);id("step",n.physics_step);
        std::printf("valid=true,sampled_at=%llu,state=100,mode=1,contacts=16384,request_flags=0,airborne=false,rail_family=false}},",
            static_cast<unsigned long long>(n.sampled_at));
        std::printf("request={action='%s',variant=%u,context='%s',balance_origin=%u,",
            actions[command],variant,fault==2?"grounded":"balance",r.balance_origin);
        id("owner_episode",r.generations.owner);id("contact_revision",r.generations.contact);id("action_revision",r.generations.action);
        std::printf("},clips={");
        const auto metadata=[](const char* name,const std::shared_ptr<const dingosdk::anim_studio::Clip>& value) {
            if(value)std::printf("%s={duration=%.9g,frames=%llu,joints=%u},",name,static_cast<double>(value->duration()),
                static_cast<unsigned long long>(value->times.size()),value->joints);
        };
        metadata("entry",selected.entry_hold);metadata("flip_exit",selected.flip_exit);metadata("direct_exit",selected.direct_exit);
        std::printf("},result='%s',selected='%s'},\n",result==InputDisposition::started?"selected":
            result==InputDisposition::cancelled?"cancelled":"unsupported",phases[static_cast<unsigned>(model.phase())]);
    }

    std::puts("},clock={");
    struct ClockPlayer {
        std::uint64_t serial{},live{};
        float at{},rendered{};
        bool acknowledged{true};
        CustomTrickPlayback adapter() {
            return {this,
                [](void* p,std::shared_ptr<const dingosdk::anim_studio::Clip>)->std::uint64_t {
                    auto& self=*static_cast<ClockPlayer*>(p);self.at=0;return self.live=++self.serial;
                },
                [](void* p,std::uint64_t ticket){return static_cast<ClockPlayer*>(p)->live==ticket;},
                [](void* p,std::uint64_t ticket){auto& self=*static_cast<ClockPlayer*>(p);if(self.live==ticket)self.live=0;},
                [](void* p,std::uint64_t ticket,float at){auto& self=*static_cast<ClockPlayer*>(p);if(self.live==ticket)self.at=at;},
                [](void* p,std::uint64_t ticket,float at){const auto& self=*static_cast<ClockPlayer*>(p);
                    return self.live==ticket && self.acknowledged && self.rendered+1e-5f>=at;}
            };
        }
    };
    const auto context_row=[](const CustomFlatlandContext& c) {
        const auto& n=c.frame;
        std::printf("context={now=%llu,",static_cast<unsigned long long>(c.now));
        id("manual_episode",c.manual_episode);
        std::printf("enabled=%s,manual_admitted=true,balance_active=true,competing_owner=false,ollie=%s,balance=",
            boolean(c.enabled),boolean(c.ollie));number(c.balance);
        std::printf(",manual_pose='manual',playback_available=true,spin_direction=%d,native={",c.spin_direction);
        id("owner_episode",n.owner_generation);id("contact_revision",n.contact_generation);
        id("action_revision",n.action_generation);id("mode_revision",n.mode_generation);id("step",n.physics_step);
        std::printf("valid=true,sampled_at=%llu,state=%u,mode=%u,contacts=%u,request_flags=%u,airborne=false,rail_family=false}},",
            static_cast<unsigned long long>(n.sampled_at),n.state,n.mode,n.contacts,n.stance_and_push);
    };
    for(const unsigned rate:{30u,60u,120u})for(unsigned scenario=0;scenario<10;++scenario) {
        const auto make_clip=[](float duration) {
            auto clip=std::make_shared<dingosdk::anim_studio::Clip>();
            clip->joints=1;clip->times={0,duration};clip->frames.resize(2);return clip;
        };
        CustomTrickClips clips{make_clip(15),make_clip(.5f),make_clip(.3f),.3f,.7f,{.02f,.04f}};
        ClockPlayer player;
        CustomFlatland model(clips,player.adapter());
        CustomFlatlandContext c;c.now=1000;c.manual_episode=9007199254740993ULL;
        c.enabled=c.manual_admitted=c.balance_active=true;c.manual_pose=SkatePose::manual;
        auto& n=c.frame;n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=9007199254740993ULL;
        n.contact_generation=2;n.action_generation=3;n.mode_generation=4;n.physics_step=9007199254740993ULL;
        n.sampled_at=c.now;n.physics_seconds=1.f/static_cast<float>(rate);n.state=100;n.mode=1;n.contacts=0x4000u;
        const auto request=[&](bool flip) {
            InputRequest command;command.action=flip?InputAction::balance_variant:
                model.active()?InputAction::balance_return:InputAction::balance_branch_one;
            command.variant=flip?42: model.active()?0:2;command.context=InputContext::balance;
            command.balance_origin=static_cast<std::uint8_t>(model.branch());
            command.generations=InputNativeContext::from_frame(n).generations;
            const auto adapter=model.adapter();return adapter.request(adapter.state,command);
        };
        model.observe(c);(void)request(false);
        std::printf("{");context_row(c);
        std::printf("events={\n");
        const unsigned count=(scenario==0?6u:4u)*rate;
        for(unsigned index=1;index<=count;++index) {
            const bool duplicate=scenario==8 && index==rate+1;
            if(!duplicate) {
                ++n.physics_step;c.now=1000+(1000u*index)/rate;n.sampled_at=c.now;
            }
            c.balance=static_cast<float>(static_cast<int>(index%17)-8)*.1f;
            c.spin_direction=index<rate?1:index<rate*2?-1:0;
            const bool ask=(scenario==1 || scenario==2 || scenario==4) && index==rate*3;
            bool requested{};
            if(ask){model.observe(c);requested=request(scenario!=2)==InputDisposition::started;}
            if(scenario==5 && index==rate)++n.owner_generation;
            if(scenario==6 && index==rate)n.contacts=0xc000u;
            if(scenario==7 && index==rate)c.now+=151;
            if(scenario==9 && index==rate)c.ollie=true;
            player.acknowledged=!(scenario==3 && index<rate) && !(scenario==4 && index>=rate*3);
            player.rendered=player.at;
            std::printf("{");context_row(c);
            std::printf("seconds=");number(n.physics_seconds);
            std::printf(",ask='%s',requested=%s,ack=%s,rendered=",
                ask?(scenario==2?"direct_exit":"flip_exit"):"none",boolean(requested),boolean(player.acknowledged));
            number(player.rendered);
            const auto result=model.step(c,{0,0,5});
            std::printf(",phase='%s',at=",phases[static_cast<unsigned>(model.phase())]);number(model.active()?player.at:0);
            std::printf(",turn=");number(model.display_radians());
            std::printf(",admitted=%s,performed='%s',held=",boolean(result.admitted),
                result.performed==ArcadeTrick::casper?"casper":result.performed==ArcadeTrick::casper_flip?"casper_flip":"none");
            number(result.held_seconds);std::printf(",drag=");number(result.z);
            std::puts("},");
        }
        std::puts("}},");
    }
    std::puts("},motion={");
    const auto motion_phase=[](const char* name,std::span<const casper_motion::Key> keys) {
        std::printf("%s={",name);
        for(const auto& key:keys) {
            std::printf("{");
            std::printf("time=");number(key.time);std::printf(",");
            std::printf("roll=");number(key.roll);std::printf(",");
            std::printf("pitch=");number(key.pitch);std::printf(",");
            std::printf("yaw=");number(key.yaw);std::printf(",");
            std::printf("lift=");number(key.lift);std::printf(",");
            std::printf("hip_drop=");number(key.hip_drop);std::printf(",");
            std::printf("hip_back=");number(key.hip_back);std::printf(",");
            std::printf("contact=");number(key.contact);std::printf(",");
            std::printf("front_lift=");number(key.front_lift);std::printf(",");
            std::printf("back_lift=");number(key.back_lift);std::printf(",");
            std::printf("front_side=");number(key.front_side);std::printf(",");
            std::printf("back_side=");number(key.back_side);std::printf(",");
            std::printf("upper=");number(key.upper);std::printf(",");
            std::printf("weight=");number(key.weight);std::printf(",");
            std::printf("},");
        }
        std::puts("},");
    };
    motion_phase("entry",casper_motion::entry);motion_phase("hold",casper_motion::hold);motion_phase("flip",casper_motion::flip);
    std::puts("}}");
}
