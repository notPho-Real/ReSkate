#include "Extension/ArcadeMode/arcade_wallplant_hold.h"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace dingosdk::arcade_mode;
namespace {
unsigned checks{};
void check(bool value,const char* why) {++checks;if(!value){std::cerr<<why<<'\n';std::exit(1);}}
WallplantCommand command() {
    WallplantCommand c;c.motion.ready=true;c.input_sequence=7;c.contact=3;c.issued_at=1000;
    auto& f=c.native;f.valid=f.airborne=true;f.owner={1,2,3,4,5};f.owner_generation=2;
    f.action_generation=4;f.state=201;f.sampled_at=990;f.physics_step=100;
    f.physics_seconds=1.0f/30;f.airborne_episode=6;f.air_departure=8;return c;
}
NativeInputFrame next(const WallplantCommand& c,std::uint64_t at,std::uint32_t state) {
    auto f=c.native;f.physics_step+=1+(at-1000)/33;f.sampled_at=at;f.state=state;
    f.airborne=state==200||state==201;
    if(state==100)++f.air_departure;
    if(state!=c.native.state)++f.action_generation;
    return f;
}
void relaunch_steps() {
    const auto c=command();WallplantHoldContinuity hold;auto tracked=c;NativeRequestSample sample{};sample.valid=true;
    NativeInputState reverse_tracker;sample.state=201;sample.crouch_mode=2;
    tracked.native=reverse_tracker.observe(1000,c.native.owner,sample,{true,-1,0x1234},false,1.f/30);
    check(hold.begin(tracked,1000),"real tracker reverse-state setup");
    sample.state=200;
    // AC331 pack7: the board had just come through a one-sided wall from behind, and the game went back to
    // its launch state for two steps in the same flight, 191 ms into the hold. The plant was dropped one step before its bounce.
    const auto relaunch=reverse_tracker.observe(1033,c.native.owner,sample,{true,-1,0x1234},false,1.f/30);
    check(hold.observe(relaunch,1033),"the game's own launch state in the same flight keeps the hold");
    check(hold.observe(reverse_tracker.observe(1066,c.native.owner,sample,{true,-1,0x1234},false,1.f/30),1066),
        "for as long as it lasts");
    sample.state=201;
    check(hold.observe(reverse_tracker.observe(1099,c.native.owner,sample,{true,-1,0x1234},false,1.f/30),1099),
        "and back in the air");
    sample.state=200;
    check(!hold.observe(reverse_tracker.observe(1132,c.native.owner,sample,{true,-1,0x1234},false,1.f/30),1132),
        "once for each hold");
}
void relaunch_faults() {
    const auto c=command();WallplantHoldContinuity hold;
    for(unsigned fault=0;fault<4;++fault) {
        auto o=c;o.native.flip_known=true;o.native.flip_id=-1;
        check(hold.begin(o,1000),"relaunch fault setup");
        auto f=next(o,1033,200);
        if(fault==0)++f.airborne_episode;
        if(fault==1)++f.air_departure;
        if(fault==2)++f.action_generation;
        if(fault==3)f.flip_id=2;
        check(!hold.observe(f,1033),"another flight or a trick is not that launch state");
    }
}
void late_steps() {
    const auto c=command();WallplantHoldContinuity hold;
    // The steps of AC331 pack3 and pack7, and what a step 9 ms late did: nothing was let go at all.
    for(const std::uint64_t due:{165u,179u,191u,194u,195u,203u,234u}) {
        check(hold.begin(c,1000),"recorded cadence setup");
        for(std::uint64_t at=1033;at<1160;at+=33)check(hold.observe(next(c,at,201),at),"held");
        check(hold.observe(next(c,1000+due,201),1000+due) && hold.release_due(1000+due),"the first step after the hold lets go");
    }
}
}
int main() {
    const auto c=command();WallplantHoldContinuity hold;
    check(hold.begin(c,1000),"valid consumed AIR command begins one phase");
    check(hold.deadline()==1160,"hold uses fixed160ms original start");
    check(hold.observe(c.native,1000),"same immutable original observation is reusable");
    auto ground=next(c,1033,100);
    check(hold.observe(ground,1033),"native contact100 carries original episode");
    check(hold.observe(ground,1040),"same-step target callbacks do not mint frames");
    check(hold.target_active(1159)&&!hold.release_due(1159),"release cannot precede160ms");
    auto later=next(c,1159,100);
    check(hold.observe(later,1159),"fresh native ground observation maintains contact hold");
    check(hold.release_due(1160)&&hold.target_active(1160),"due release retains target until the body callback consumes it");
    check(hold.target_expiry()==1260 && hold.target_active(1185),"185ms release keeps the final original motion callback anchored");
    check(hold.target_active(1260)&&!hold.target_active(1261),"target lasts as long as a late release may take");
    check(hold.release_due(1195)&&hold.release_due(1260)&&!hold.release_due(1261),"a step that comes late still lets go");
    check(!hold.observe(next(c,1261,100),1261)&&!hold.active(),"a stall cancels instead of a late release");
    check(hold.begin(c,1000),"new phase independent of previous cancellation");
    check(hold.observe(ground,1033),"ground handoff re-established");
    auto resumed=next(c,1066,200);++resumed.airborne_episode;++resumed.air_departure;++resumed.action_generation;
    check(hold.observe(resumed,1066),"single observed resumedAIR permitted");
    auto final_ground=next(c,1099,100);++final_ground.airborne_episode;++final_ground.air_departure;
    check(!hold.observe(final_ground,1099),"new landing cannot retain wall hold");
    // AC328 pack2: an Ollie's selection goes none, none, 0, none, and that 0 came in the hold's first step.
    for(unsigned fault=0;fault<8;++fault) {
        auto o=c;o.native.flip_known=true;o.native.flip_id=-1;o.native.selection_object=9;
        check(hold.begin(o,1000),"a plant early in the jump begins");
        auto zero=next(o,1010,201);zero.flip_id=fault==1?2:0;++zero.action_generation;
        if(fault==2)++zero.action_generation;
        if(fault==3)++zero.selection_object;
        if(fault==4)++zero.airborne_episode;
        const bool kept=hold.observe(zero,1010);
        check(kept==(fault==0 || fault>4),"only the game's own one unsettled step is let through");
        if(!kept)continue;
        auto none=zero;++none.physics_step;none.sampled_at=1043;none.flip_id=fault==5?2:-1;++none.action_generation;
        check(hold.observe(none,1043)==(fault!=5),"and only back to nothing selected");
        if(fault==5)continue;
        auto again=none;++again.physics_step;again.sampled_at=1076;
        if(fault>5){again.flip_id=fault==6?0:16;++again.action_generation;}
        check(hold.observe(again,1076)==(fault==0),"once for each hold; a trick still ends it");
        if(fault==0)check(hold.release_due(1160),"the hold runs its whole time");
    }
    for(unsigned fault=0;fault<14;++fault) {
        check(hold.begin(c,1000),"negative starts from valid phase");
        auto bad=next(c,1033,100);std::uint64_t now=1033;
        switch(fault) {
        case 0:++bad.owner.core;break;
        case 1:++bad.owner_generation;break;
        case 2:++bad.action_generation;break;
        case 3:bad.rail_family=true;break;
        case 4:bad.valid=false;break;
        case 5:bad.state=504;break;
        case 6:bad.state=103;break;
        case 7:++bad.airborne_episode;break;
        case 8:++bad.air_departure;break;
        case 9:bad.physics_step=99;break;
        case 10:bad.sampled_at=989;break;
        case 11:now=999;break;
        case 12:bad.sampled_at=1034;break;
        case 13:bad.physics_step=100;break;
        }
        check(!hold.observe(bad,now)&&!hold.active(),"changed authority/order/state cancels without release");
    }
    for(unsigned fault=0;fault<7;++fault) {
        auto bad=c;
        switch(fault) {
        case 0:bad.native.physics_seconds=0;break;
        case 1:bad.native.physics_seconds=std::numeric_limits<float>::quiet_NaN();break;
        case 2:bad.native.physics_seconds=.11f;break;
        case 3:bad.input_sequence=0;break;
        case 4:bad.contact=0;break;
        case 5:bad.native.airborne=false;break;
        case 6:bad.native.sampled_at=849;break;
        }
        check(!hold.begin(bad,1000),"malformed command cannot own hold");
    }
    check(hold.begin(c,1000),"cancellation setup");hold.cancel("off");
    check(!hold.target_active(1001)&&!hold.release_due(1160),"OFF cancellation grants neither target nor release");
    check(hold.begin(c,1000)&&hold.observe(next(c,1160,100),1160),"release bridge starts with observed contact100");
    auto bridge=hold;
    check(bridge.release_bridge(1190),"actual late scheduled release grants one original step of combo provenance");
    check(!bridge.target_active(1190)&&!bridge.release_due(1190),"combo copy never grants physical target or repeated release");
    check(bridge.observe(next(c,1224,100),1224),"combo grace measured from actual release, not original deadline");
    check(!bridge.observe(next(c,1225,100),1225),"combo grace expires after one original step");
    check(hold.release_due(1190)&&hold.release_due(1260)&&!hold.release_due(1261),"copy bridge cannot alter physical expiry");
    check(hold.begin(c,1000)&&hold.observe(ground,1033)&&hold.observe(resumed,1066),"resumed phase setup");
    check(!hold.release_bridge(1160),"already resumed AIR cannot leave a later ground-preservation receipt");
    NativeInputState tracker;
    NativeRequestSample sample{};sample.valid=true;sample.state=201;sample.crouch_mode=2;
    auto tracked=c;tracked.native=tracker.observe(1000,c.native.owner,sample,{true,-1,0x1234},false,1.f/30);
    check(hold.begin(tracked,1000),"real native tracker establishes AIR hold origin");
    for(const auto state:{100u,200u,201u}) {
        sample.state=state;sample.crouch_mode=state==100?1u:2u;
        const auto at=1000u+(state==100?33u:state==200?66u:99u);
        const auto actual=tracker.observe(at,c.native.owner,sample,{true,-1,0x1234},false,1.f/30);
        check(hold.observe(actual,at),"real tracker state increments preserve exact contact and resumed AIR");
    }
    const auto changed=tracker.observe(1132,c.native.owner,sample,{true,2,0x1234},false,1.f/30);
    check(!hold.observe(changed,1132),"real tracker new same-state trick cancels hold");
    for(unsigned fault=0;fault<4;++fault) {
        NativeInputState other;sample.state=201;sample.crouch_mode=2;
        tracked.native=other.observe(1000,c.native.owner,sample,{true,-1,0x1234},false,1.f/30);
        check(hold.begin(tracked,1000),"real tracker competing selection setup");
        sample.state=100;sample.crouch_mode=1;
        NativeFlipSelection selected{true,-1,0x1234};
        if(fault==0)sample.words[0]=0x20;
        if(fault==1)selected.valid=false;
        if(fault==2)selected.id=2;
        if(fault==3)selected.object=0x5678;
        const auto actual=other.observe(1033,c.native.owner,sample,selected,false,1.f/30);
        check(!hold.observe(actual,1033),"real tracker simultaneous state and competing selection cannot hide in single generation increment");
        sample.words[0]=0;
    }
    relaunch_steps();relaunch_faults();late_steps();
    auto anchored=c;anchored.anchor_verified=true;anchored.anchor={0,0,0};
    check(wallplant_hold_anchor_current(anchored,{.90f,0,0}),"entry root accepts the longest adjustment");
    check(!wallplant_hold_anchor_current(anchored,{.90001f,0,0}),"entry root rejects stale farther anchor before brake");
    check(!wallplant_hold_anchor_current(anchored,{.7f,.7f,0}),"entry bound is full three-dimensional displacement");
    check(!wallplant_hold_anchor_current(anchored,{std::numeric_limits<float>::quiet_NaN(),0,0}),"nonfinite root rejects");
    anchored.anchor_verified=false;
    check(!wallplant_hold_anchor_current(anchored,{0,0,0}),"unverified anchor rejects");
    // Callers choose bounded hold duration; the native ownership proof stays
    // identical. The historical wallplant wrapper continues to choose 160 ms.
    for(const auto duration:{50ULL,160ULL,300ULL})for(const auto hz:{30,60,120}) {
        dingosdk::skater_control::ContactHoldContinuity generic;
        auto receipt=dingosdk::skater_control::ContactHoldReceipt{true,c.native,c.input_sequence,c.contact,c.issued_at};
        receipt.native.physics_seconds=1.f/static_cast<float>(hz);
        check(generic.begin(receipt,1000,duration),"bounded caller-selected duration");
        check(generic.deadline()==1000+duration,"native service does not choose gameplay duration");
        auto selected=c;selected.hold_duration_ms=duration;selected.native.physics_seconds=receipt.native.physics_seconds;
        WallplantHoldContinuity owned;
        check(owned.begin(selected,1000) && owned.deadline()==generic.deadline(),
            "physical command and generic continuity share the same selected deadline");
        check(owned.command().hold_duration_ms==duration,"hold retains immutable command timing");
        selected.hold_duration_ms=0;
        check(!owned.begin(selected,1000),"zero command duration never starts physical hold");
        selected.hold_duration_ms=1001;
        check(!owned.begin(selected,1000),"unbounded command duration never starts physical hold");
        const auto grace=static_cast<std::uint64_t>(std::ceil(receipt.native.physics_seconds*1000.0));
        check(generic.target_expiry()==1000+duration+generic.late_ms && generic.late_ms>=grace,"a late step is waited for at any cadence");
        // Renew observation, never the fixed deadline, throughout a longer hold.
        auto frame=receipt.native;
        for(std::uint64_t offset=25;offset<=duration;offset+=25) {
            frame.physics_step++;frame.sampled_at=1000+offset;
            check(generic.observe(frame,1000+offset),"current original owner during hold");
            check(generic.deadline()==1000+duration,"observation cannot renew target duration");
        }
        check(generic.release_due(1000+duration),"one original release boundary");
        generic.cancel("off");check(!generic.active()&&!generic.command(),"cancel clears generic receipt");
        check(!generic.begin(receipt,1000,0)&&!generic.begin(receipt,1000,1001),"unbounded duration refused");
        receipt.submitted=false;check(!generic.begin(receipt,1000,duration),"no hold from an unsubmitted request");
    }
    check(hold.begin(c,1000),"legacy command cleanup setup");
    auto wrong=c.native;wrong.owner.entity++;
    check(!hold.observe(wrong,1000)&&!hold.command(),"legacy receipt clears on generic rejection");
    std::cout<<checks<<" wallplant hold checks passed\n";
}
