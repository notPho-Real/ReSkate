#include "Engine/Game/Skater/balance_execution.h"
#include "Engine/Game/Skater/push_contact.h"
#include <cstdlib>
#include <iostream>
using namespace dingosdk::skater_control;
namespace {
unsigned checks{};
void check(bool value,const char* why) {
    ++checks;
    if(!value) {std::cerr<<why<<'\n';std::exit(1);}
}
struct Native {
    State state;
    unsigned hz=60;
    Owner owner{1,2,3,4,5};
    Frame step(std::uint64_t at,unsigned phase=100,unsigned contacts=0xc000u,unsigned stance=0,unsigned mode=1) {
        Sample sample{};sample.valid=true;sample.state=phase;sample.crouch_mode=mode;
        sample.words[0]=stance;sample.words[1]=contacts;
        Selection selector{};selector.valid=true;selector.id=-1;selector.object=6;
        return state.observe(at,owner,sample,selector,false,1.f/hz);
    }
};
constexpr BalancePolicy balance_policy{350,700,500};
}
int main() {
    // A recognized air request may land before its first output packet.
    // It then needs a fresh ground delivery and subsequent truck admission.
    for(int fault=0;fault<4;++fault) {
        Native native;BalanceExecution execution(balance_policy);
        (void)native.step(100);
        auto air=native.step(120,201,0);
        check(execution.request(air,-1,120,7,120),"air request recognized");
        auto landed=native.step(140);
        if(fault==1)++landed.airborne_episode;
        if(fault==2)++landed.air_departure;
        if(fault==3)landed.sampled_at=900;
        const auto now=fault==3?900u:140u;
        execution.observe(landed);
        const auto output=execution.output(landed,now,true,false,false);
        check(output.owns_stick==(fault==0),"only same-flight timely landing retains request");
        check(!execution.supported(now),"request is not physical Manual admission");
        if(fault==0) {
            execution.delivered(landed,now,output,0,output.y);
            for(unsigned at=160;at<=240;at+=20) {
                const auto contact=native.step(at,100,0x4000);
                execution.observe(contact);
                const auto held=execution.output(contact,at,true,false,false);
                execution.delivered(contact,at,held,0,held.y);
            }
            check(execution.supported(240),"subsequent actual truck contact admits Manual");
        }
    }


    // Deck recorded one direct AIR->100 entry, then AIR->101 (one truck,
    // both trucks)->100 (both trucks, one truck) on the opposite Manual.
    // Drive the actual frame generations, controller delivery and episode.
    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1})for(bool pad_first:{false,true}) {
        Native native;native.hz=hz;
        BalanceExecution execution({1200,700,500});
        const auto wanted=direction<0?0x4000u:0x8000u;
        const auto air=native.step(100,201,0,0,2);
        check(execution.request(air,-direction,100,80,100),"first airborne entry");
        auto deliver=[&](const Frame& frame) {
            const auto output=execution.output(frame,frame.sampled_at,true,false,false);
            execution.delivered(frame,frame.sampled_at,output,0,output.y);
        };
        deliver(air);
        auto first=native.step(134,100,wanted^0xc000u);
        execution.observe(first);deliver(first);
        check(execution.receipt(134).supported && execution.receipt(134).episode==1,"direct entry admitted");
        execution.stop();deliver(first);
        for(unsigned t=150;t<=300;t+=50)execution.observe(native.step(t));
        auto next=native.step(320,201,0,0,2);
        execution.observe(next);
        check(execution.request(next,direction,320,90,320),"successor air entry");
        deliver(next);
        for(unsigned i=1;i<=hz/5+1;++i) {
            const auto at=320+i*1000/hz;
            const bool settling=at<455;
            const bool both=i>1 && at<515;
            const auto frame=native.step(at,settling?101:100,both?0xc000u:wanted);
            if(pad_first)deliver(frame);
            execution.observe(frame);
            if(!pad_first)deliver(frame);
            const auto receipt=execution.receipt(at);
            check(receipt.input_sequence==90 && receipt.recognized_at==320,"cannot renew the input");
            if(settling || both)check(!receipt.supported && receipt.episode==1,"settling is not support");
            else check(receipt.supported && receipt.episode==2 && receipt.direction==direction,
                "same-flight 101 bridge admits the second Manual only on original truck support");
        }
    }

    // A transition is never an independent entry route. A bad intermediate
    // sample cannot be undone by fresh pressure at the final requested truck.
    enum Fault {clean,late,owner,replaced,kick,wrong_truck,selection,phase,departure,flight,
        dropped_step,missing_delivery,invalid,withdrawn,stance,rail,delayed,changed_contact,changed_mode};
    for(int direction:{-1,1})for(auto fault:{clean,late,owner,replaced,kick,wrong_truck,selection,phase,
            departure,flight,dropped_step,missing_delivery,invalid,withdrawn,stance,rail,delayed,
            changed_contact,changed_mode}) {
        Native native;BalanceAdmission admission(1200,700);
        const auto wanted=direction<0?0x4000u:0x8000u;
        BalanceAdmission::Delivery packet{true,true,true,false,true,direction,100,100,{}};
        const auto air=native.step(100,201,0,0,2);
        if(fault!=missing_delivery)admission.observe(100,air,packet,true);
        const auto landing=native.step(130,101,wanted);
        check(!admission.sample(130,landing,true,true).confirmed,"one truck during 101 is preparation only");
        admission.observe(130,landing,packet,true);
        auto middle=native.step(190,101);
        switch(fault) {
        case owner: ++middle.owner.rig; break;
        case replaced: ++middle.owner_generation; break;
        case kick: middle.stance_and_push|=0x40; break;
        case wrong_truck: middle.contacts=wanted^0xc000u; break;
        case selection: ++middle.selection_object; break;
        case phase: ++middle.action_generation; break;
        case departure: ++middle.air_departure; break;
        case flight: ++middle.airborne_episode; break;
        case dropped_step: ++middle.physics_step; break;
        case invalid: middle.valid=false; break;
        case stance: middle.stance_and_push^=0x20; break;
        case rail: middle.rail_family=true; break;
        case delayed: middle.sampled_at=129; break;
        case changed_contact: ++middle.contact_generation; break;
        case changed_mode: ++middle.mode_generation; break;
        default: break;
        }
        check(!admission.sample(190,middle,true,true).confirmed,"101 cannot confirm");
        admission.observe(190,middle,packet,fault!=withdrawn);
        const auto at=fault==late?281u:280u;
        const auto ground=native.step(at,100);
        check(!admission.sample(at,ground,true,true).confirmed,"two trucks cannot confirm");
        admission.observe(at,ground,packet,true);
        const auto supported=native.step(at+33,100,wanted);
        check(admission.sample(at+33,supported,true,true).admitted==(fault==clean),
            "only fresh uninterrupted 101 through the inclusive 150ms limit may finish admission");
    }

    // AC17: a push already queued before the direction reversal publishes its
    // opposite truck after balance delivery. That kick is not a failed Manual.
    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1}) {
        Native native;NativePushContact push;
        BalanceExecution execution({1200,700,500});
        auto frame=native.step(100);
        check(execution.request(frame,direction,100,1,100),"fresh ground balance request");
        const auto opposite=direction<0?0x8000u:0x4000u;
        bool admitted{};
        for(unsigned i=0;i<hz*4;++i) {
            const auto at=100+static_cast<std::uint64_t>(i)*1000/hz;
            const bool kicking=at>=133 && at<267;
            const bool recovering=at>=267 && at<367;
            const auto contacts=kicking || recovering?opposite:
                at<467?0xc000u:(direction<0?0x4000u:0x8000u);
            frame=native.step(at,100,contacts,kicking?0x40u:0);
            execution.observe(frame);
            const auto pushing=push.poll(at,true,100,1,contacts,kicking,execution.established());
            const auto value=execution.output(frame,at,true,false,false,pushing);
            check(value.owns_stick && value.y==direction*20000,
                "native push and bounded recovery cannot cancel initial balance pressure");
            execution.delivered(frame,at,value,0,value.y);
            if(at<467)check(!execution.supported(at),"push recovery never admits physical balance");
            if(at>=600) {
                check(execution.supported(at),"actual subsequent requested truck admits balance");
                admitted=true;
            }
            check(execution.receipt(at).input_sequence==1 && execution.receipt(at).recognized_at==100,
                "push recovery preserves original input identity and deadline");
        }
        check(admitted,"push handoff reaches genuine balance beyond three seconds");
    }

    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1})for(auto side:{RevertSide::frontside,RevertSide::backside}) {
        Native native;
        BalanceExecution execution(balance_policy,{1500,150});
        auto frame=native.step(100);
        check(execution.start_support_turn(frame,side,1,100,100),"original supported turn starts");
        check(!execution.request(frame,direction,100,2,100),"same trigger time is not a successor gesture");
        check(!execution.start_support_turn(frame,side,1,100,100),"one native turn owner");
        std::uint64_t recognized{},returned{};
        bool prepared{},admitted{};
        for(unsigned i=1;i<=hz*4;++i) {
            const auto at=100+static_cast<std::uint64_t>(i)*1000/hz;
            const bool turning=i<hz/2;
            const auto phase=i==1?100u:turning?101u:100u;
            const auto contacts=turning?0xc000u:(direction<0?0x4000u:0x8000u);
            frame=native.step(at,phase,contacts,turning?0:0x20);
            execution.observe(frame);
            if(i==1) {
                recognized=at;
                check(execution.request(frame,direction,at,2,at),"original Manual recognition queues behind turn");
            }
            const auto value=execution.output(frame,at,true,false,true);
            const auto turn=execution.turn_output(frame,at,true);
            if(i==1)check(!value.owns_stick,"preparation waits for actual101");
            if(phase==101) {
                check(value.owns_stick && value.y==direction*20000 && !value.confirmed,
                    "native101 permits only partial preparation");
                check(turn.owns_sticks && turn.right_y==value.y,"same turn writer preserves partial RS");
                check(!execution.established() && !execution.supported(at),
                    "request and partial output cannot admit Manual support");
                prepared=true;
            } else if(!turning) {
                if(!returned) {
                    returned=at;
                    check(!turn.owns_sticks || (!turn.left_x && !turn.left_y),
                        "native return retires lateral turn input immediately");
                    check(!execution.supported(at),"return contact alone cannot prove successor support");
                }
                check(value.owns_stick && value.y==direction*20000,
                    "one-truck return retains original balance pressure");
                if(at-returned>=100) {
                    check(execution.supported(at),"subsequent original support admits and sustains balance");
                    admitted=true;
                }
            }
            (void)execution.turn_output(frame,at+2,true);
            execution.observe(frame); // Delayed identical publication cannot cancel the input owner.
            execution.delivered(frame,at+2,value,0,value.y);
            const auto receipt=execution.receipt(at);
            check(receipt.input_sequence==2 && receipt.recognized_at==recognized,
                "successor input identity and timestamp never renew");
        }
        check(prepared && admitted && execution.supported(frame.sampled_at),
            "balance outlasts the three-second acceptance minimum");
        execution.stop();
        auto neutral=execution.output(frame,frame.sampled_at,true,false,false);
        check(neutral.owns_stick && !neutral.y,"OFF retires owned pressure with neutral");
        execution.delivered(frame,frame.sampled_at,neutral,1,0);
        check(execution.output(frame,frame.sampled_at,true,false,false).owns_stick,
            "overwritten neutral cannot acknowledge OFF retirement");
        execution.delivered(frame,frame.sampled_at,neutral,0,neutral.y);
        check(!execution.output(frame,frame.sampled_at,true,false,false).owns_stick,
            "neutral retirement cannot restart an old request");
    }

    // An unexplained opposite truck still cancels. Push recovery is bounded,
    // and its recognition timestamp cannot renew on every physics sample.
    for(bool expired:{false,true}) {
        Native native;NativePushContact push;BalanceExecution execution({1200,700,500});
        auto frame=native.step(100);
        check(execution.request(frame,-1,100,1,100),"negative push fixture requests balance");
        auto value=execution.output(frame,100,true,false,false);
        execution.delivered(frame,100,value,0,value.y);
        if(expired)check(push.poll(100,true,100,1,0x8000,true,false),"original native push recorded");
        frame=native.step(301,100,0x8000);
        execution.observe(frame);
        const auto proof=push.poll(301,true,100,1,0x8000,false,false);
        check(!proof,"absent or expired native push cannot explain opposite support");
        value=execution.output(frame,301,true,false,false,proof);
        check(!value.y && !execution.busy() && !execution.supported(301),
            "genuine opposite contact still cancels instead of extending acquisition");
    }

    // Admission failures do not start a native trajectory.
    for(unsigned fault=0;fault<13;++fault) {
        Native native;auto frame=native.step(100);
        BalanceExecution execution(balance_policy,fault==0?SupportTurnPolicy{}:SupportTurnPolicy{1500,150});
        if(fault==1)frame.valid=false;
        if(fault==2)frame.owner={};
        if(fault==3)frame.state=101;
        if(fault==4)frame.contacts=0x4000;
        if(fault==5)frame.airborne=true;
        if(fault==6)frame.rail_family=true;
        if(fault==7)frame.mode=2;
        if(fault==8)frame.flip_known=false;
        if(fault==9)frame.flip_id=1;
        if(fault==10)frame.selection_object=0;
        if(fault==11)frame.stance_and_push=0x40;
        if(fault==12)frame.sampled_at=0;
        check(!execution.start_support_turn(frame,RevertSide::frontside,1,100,fault==12?151:100),
            "unsupported or unconfigured turn refuses without output");
        check(!execution.turn_output(frame,151,true).owns_sticks,"refused turn emits no synthetic trajectory");
    }
    for(unsigned fault=0;fault<11;++fault) {
        Native native;BalanceExecution execution(balance_policy,{1500,150});
        auto frame=native.step(100);
        check(execution.start_support_turn(frame,RevertSide::frontside,1,100,100),"negative control begins");
        frame=native.step(120,101);
        execution.observe(frame);
        check(execution.request(frame,-1,120,2,120),"negative control has original successor request");
        auto output=execution.output(frame,120,true,false,true);
        execution.delivered(frame,120,output,0,output.y);
        frame=native.step(140,101);
        if(fault==0)frame.owner.entity++;
        if(fault==1)frame.owner_generation++;
        if(fault==2)frame.selection_object++;
        if(fault==3)frame.flip_id=2;
        if(fault==4)frame.stance_and_push=0x40;
        if(fault==5)frame.airborne=true;
        if(fault==6)frame.rail_family=true;
        if(fault==7)frame.action_generation++;
        if(fault==8)frame.sampled_at=119;
        if(fault==9)frame.physics_step--;
        if(fault==10)frame.valid=false;
        execution.observe(frame);
        check(!execution.turn_output(frame,140,true).owns_sticks,"broken native episode withdraws turn");
        check(!execution.supported(140),"broken episode cannot claim balance support");
        auto stopped=execution.output(frame,140,true,false,true);
        check(!stopped.owns_stick || !stopped.y,"broken episode retires partial preparation");
        frame=native.step(160,100);
        execution.observe(frame);
        check(!execution.output(frame,160,true,false,true).y,
            "later ordinary ground cannot resurrect the cancelled successor");
    }
    for(bool conflict:{false,true}) {
        Native native;BalanceExecution execution(balance_policy,{1500,150});
        auto frame=native.step(100);
        check(execution.start_support_turn(frame,RevertSide::frontside,1,100,100),"interrupted turn starts");
        frame=native.step(120,101);execution.observe(frame);
        check(execution.request(frame,-1,120,2,120),"interrupted successor recognizes");
        const auto value=execution.output(frame,120,true,false,true);
        execution.delivered(frame,120,value,0,value.y);
        const auto cancelled=execution.output(frame,120,!conflict,conflict,true);
        if(!conflict)(void)execution.turn_output(frame,120,false);
        check((!conflict || !cancelled.y) && !execution.turn_output(frame,120,true).owns_sticks,
            "permission loss or conflicting input retires the sole turn owner");
        frame=native.step(140,100);execution.observe(frame);
        check(!execution.output(frame,140,true,false,true).y,"interrupted request never replays after return");
    }
    // Partial preparation must actually win a controller packet before an
    // already-present one-truck return is attributable to this request.
    for(unsigned replacement=0;replacement<4;++replacement) {
        Native native;BalanceExecution execution(balance_policy,{1500,150});
        auto frame=native.step(100);
        check(execution.start_support_turn(frame,RevertSide::frontside,1,100,100),"undelivered turn starts");
        frame=native.step(120,101);execution.observe(frame);
        check(execution.request(frame,-1,120,2,120),"undelivered successor recognizes");
        const auto preparation=execution.output(frame,120,true,false,true);
        if(replacement)execution.delivered(frame,120,preparation,
            static_cast<std::int16_t>(replacement==1?1:0),
            static_cast<std::int16_t>(replacement==1?-20000:replacement==2?0:20000));
        for(unsigned i=0;i<8;++i) {
            frame=native.step(140+i*20,100,0x4000,0x20);execution.observe(frame);
            auto value=execution.output(frame,frame.sampled_at,true,false,true);
            execution.delivered(frame,frame.sampled_at,value,0,value.y);
            check(!execution.supported(frame.sampled_at),"undelivered preparation cannot attribute existing contact");
        }
    }
    std::cout<<checks<<" supported-turn checks passed\n";
}
