#include "Extension/ArcadeMode/arcade_setup_selection.h"
#include <cstdio>
using namespace dingosdk::arcade_mode;
namespace {
const char* boolean(bool value) { return value ? "true" : "false"; }
const char* context(InputContext value) {
    switch (value) {
    case InputContext::ground:return "ground"; case InputContext::air:return "air";
    case InputContext::balance:return "balance"; case InputContext::rail:return "rail";
    case InputContext::foot:return "foot"; default:return "unknown";
    }
}
const char* stance(SetupStance value) {
    switch(value) {
    case SetupStance::normal:return "normal"; case SetupStance::nollie:return "nollie";
    case SetupStance::pressure:return "pressure"; default:return "unknown";
    }
}
void native(const InputNativeContext& n) {
    std::printf("{required=%s,valid=%s,owner='%llu',contact='%llu',action='%llu',step='%llu',sampled_at=%llu,airborne=%s,episode='%llu',departure='%llu'}",
        boolean(n.required),boolean(n.valid),(unsigned long long)n.generations.owner,
        (unsigned long long)n.generations.contact,(unsigned long long)n.generations.action,
        (unsigned long long)n.physics_step,(unsigned long long)n.sampled_at,boolean(n.airborne),
        (unsigned long long)n.airborne_episode,(unsigned long long)n.air_departure);
}
struct Fixture {
    PhysicalSetupSelection selection;
    InputEvents events;
    TriggerJournal journal;
    SetupSelectionContext frame;
    std::uint64_t owner{1},step{},epoch{};
    unsigned id{};
    explicit Fixture(unsigned value):id(value){ frame.context=InputContext::ground;frame.enabled=true; }
    void poll(std::uint64_t at,unsigned lt,unsigned operation=0,TriggerOwner route=TriggerOwner::setup) {
        frame.native={true,true,{owner,1,1},++step,at,frame.context==InputContext::rail,
            frame.context==InputContext::air,frame.context==InputContext::air?epoch:0,0};
        events.sample(at,{0,0,0,static_cast<std::uint8_t>(lt),0},{},true,{});
        journal.observe(events.history(),frame.context,frame.native);
        if(journal.get(0).owner==TriggerOwner::none)
            journal.claim(0,{route,at+500},events.history(),at);
        const auto& t=journal.get(0);
        selection.sample(at,t,frame);
        bool frozen{};
        if(operation==1)frozen=selection.freeze_launch(at);
        else if(operation==2)selection.cancel_launch();
        else if(operation==3)selection.landed();
        std::printf("{id=%u,now=%llu,operation=%u,frame={enabled=%s,context='%s',native=",id,
            (unsigned long long)at,operation,boolean(frame.enabled),context(frame.context));
        native(frame.native);
        std::printf("},trigger={sequence='%llu',at=%llu,channel=%u,owner='%s',context='%s',press_valid=%s,native=",
            (unsigned long long)t.press.sequence,(unsigned long long)t.press.at,t.channel(),
            t.owner==TriggerOwner::setup?"setup":"other",context(t.context),
            boolean(t.press.token==InputToken{InputSource::triggers,0,InputEdge::press}));
        native(t.native);
        std::printf(",released=%s,release_sequence='%llu',release_at=%llu,release_valid=%s},expected={'%s','%s','%s','%s',%s,%s}},\n",
            boolean(t.released),(unsigned long long)t.release.sequence,(unsigned long long)t.release.at,
            boolean(t.release.token==InputToken{InputSource::triggers,0,InputEdge::release}),
            stance(selection.desired()),stance(selection.desired(true)),stance(selection.remembered()),
            stance(selection.launch()),boolean(selection.trigger_held()),boolean(frozen));
    }
};
}
int main() {
    std::puts("return {");
    unsigned id{};
    for(auto ctx:{InputContext::ground,InputContext::balance,InputContext::rail})
    for(unsigned duration:{0u,1u,199u,200u,201u,1000u}) {
        Fixture f(++id);f.frame.context=ctx;f.poll(0,0);f.poll(10,255);f.poll(10+duration,0);
        f.poll(30+duration,0,1);f.poll(40+duration,255);f.poll(50+duration,0);
        f.frame.context=InputContext::air;f.epoch=1;f.poll(60+duration,255);
        f.poll(80+duration,0);f.frame.context=ctx;f.poll(100+duration,0,3);
    }
    for(unsigned cadence:{8u,16u,17u,33u,34u}) {
        Fixture f(++id);f.poll(0,0);f.poll(10,255);f.poll(20,0);f.poll(30,255);
        for(unsigned elapsed=0;elapsed<=500;elapsed+=cadence)f.poll(30+elapsed,255);
        f.poll(600,0);f.poll(610,255,1);f.poll(620,255,2);
        f.owner=2;f.poll(630,255);f.poll(640,0);
        f.frame.enabled=false;f.poll(650,255);f.frame.enabled=true;f.poll(660,255);f.poll(670,0);
        f.frame.context=InputContext::foot;f.poll(680,255);f.frame.context=InputContext::ground;f.poll(690,255);f.poll(700,0);
        f.poll(1,255);f.poll(2,0);
    }
    for(auto route:{TriggerOwner::transfer,TriggerOwner::landing_revert,TriggerOwner::cancelled}) {
        Fixture f(++id);f.poll(0,0);f.poll(10,255,0,route);f.poll(20,0,0,route);
        f.poll(30,0,1);
    }
    std::puts("}");
}
