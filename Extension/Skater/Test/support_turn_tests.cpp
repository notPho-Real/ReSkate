#include "Engine/Game/Skater/balance_execution.h"
#include "Engine/Game/Skater/push_contact.h"
#include <algorithm>
#include <array>
#include <cmath>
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
    Frame step(std::uint64_t at,unsigned phase=100,unsigned contacts=0xc000u,unsigned stance=0,unsigned mode=1,int flip=-1) {
        Sample sample{};sample.valid=true;sample.state=phase;sample.crouch_mode=mode;
        sample.words[0]=stance;sample.words[1]=contacts;
        Selection selector{};selector.valid=true;selector.id=flip;selector.object=6;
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

    // The same gap can open while a Manual asked for in the air waits for its
    // landing (Deck AC290): the packet carries the step before the last one
    // published. The game held the Manual, but it was never credited and was
    // let go when the acquisition time ran out. One step behind is not a break
    // in the flight. An older step, another flight or another press still is.
    enum Behind {level_packet,one_step,every_step,two_steps,other_flight,other_press};
    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1})for(unsigned at_step=2;at_step<=13;++at_step)
        for(unsigned landing:{0u,1u,2u,3u})for(auto behind:{level_packet,one_step,every_step,two_steps,other_flight,other_press}) {
        Native native;native.hz=hz;BalanceAdmission admission(1500,700,400);
        const auto wanted=direction<0?0x4000u:0x8000u;
        const auto ms=1000u/hz;std::uint64_t now=1000;
        BalanceAdmission::Delivery packet{true,true,true,false,true,direction,now,now,{}};
        Frame before{},last{};bool credited=false;
        for(unsigned i=0;i<18;++i,now+=ms) {
            // Straight onto the truck, onto both, through 101, or uneven first.
            const bool settling=i>=10 && i<12 && landing;
            const auto frame=i<10?native.step(now,201,0,0,2):
                native.step(now,settling && landing==2?101:100,settling?(landing==3?wanted^0xc000u:0xc000u):wanted);
            credited|=admission.sample(now,frame,true,true).admitted;
            auto carried=frame;auto command=packet;
            if(i && (behind==every_step || (behind!=level_packet && i==at_step))) {
                carried=behind==two_steps?before:last;
                if(behind==other_flight)++carried.airborne_episode;
                if(behind==other_press)++command.recognized_at;
            }
            admission.observe(now,carried,command,true);
            before=last;last=frame;
        }
        // Once the board is down the ground rules judge an odd packet.
        if(behind>every_step && at_step>=10)continue;
        check(credited==(behind==level_packet || behind==one_step || behind==every_step),
            "a packet one step behind its flight keeps the Manual it carries");
    }

    // Reading a controller packet and delivering it take separate locks, so
    // one physics step can fall between them (Deck AC231). The packet then
    // carries the step before the last one published, or the publication is
    // stamped before the packet. Neither one is a gap in the turn.
    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1})for(int order=0;order<5;++order)for(unsigned hit=1;hit<=hz/2;++hit) {
        Native native;native.hz=hz;
        BalanceExecution execution({1200,700,500},{1500,150});
        const std::uint64_t start=1000,gap=1000/hz;
        auto frame=native.step(start);
        check(execution.start_support_turn(frame,RevertSide::backside,7,start,start),"supported turn starts");
        check(execution.request(frame,direction,start+1,9,start+1,8),"Manual waits for the turn");
        const auto deliver=[&](const Frame& f,std::uint64_t at) {
            const auto output=execution.output(f,at,true,false,false);
            const auto turn=execution.turn_output(f,at,true);
            execution.delivered(f,at,output,0,turn.owns_sticks?turn.right_y:output.y);
            return output.owns_stick || turn.owns_sticks;
        };
        const auto entry=hz/6,finish=hz/2;
        bool lost=false;
        for(unsigned i=1;i<=finish && !lost;++i) {
            const auto at=start+i*gap,poll=at-3;
            const auto prior=frame;
            const auto next=native.step(at,i<entry || i==finish?100:101);
            if(i!=hit || !order) {check(deliver(prior,poll),"turn is delivered");execution.observe(next);}
            else if(order==1) {execution.observe(next);check(deliver(prior,poll),"late packet keeps the turn");}
            else if(order==2) {check(deliver(prior,at+2),"packet after the stamp");execution.observe(next);}
            else if(order==3) {
                execution.observe(next);auto other=prior;++other.owner_generation;(void)deliver(other,poll);lost=true;
            } else {
                execution.observe(next);(void)deliver(prior,prior.sampled_at+151);lost=true;
            }
            frame=next;
        }
        const auto row=execution.receipt(frame.sampled_at);
        check(lost?!row.pending && !execution.support_turn_active():
            row.pending && row.input_sequence==9 && execution.support_turn_active(),
            lost?"another rider or an old packet still ends the turn":"Manual survives the turn");
    }

    // Change-only Deck observations: Nose landed through 196 ms of 101
    // (one truck, both, then one), Manual through 299 ms in switch. Fill the
    // intervals with consecutive physics samples, not one long stale read.
    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1})for(bool pad_first:{false,true}) {
        Native native;native.hz=hz;
        BalanceExecution execution({1200,700,500});
        const auto nose=direction>0;
        const auto stance=nose?0u:0x20u;
        const auto truck=nose?0x8000u:0x4000u;
        const auto start=nose?3488819u:3536784u;
        const auto landed=nose?3489015u:3537083u;
        const auto air=native.step(start-1000/hz,201,0,stance,2);
        check(execution.request(air,direction,air.sampled_at,90,air.sampled_at),"Deck air request");
        auto deliver=[&](const Frame& frame) {
            const auto value=execution.output(frame,frame.sampled_at,true,false,false);
            execution.delivered(frame,frame.sampled_at,value,0,value.y);
        };
        deliver(air);
        const auto frames=((landed-start)*hz+500)/1000;
        for(unsigned i=0;i<=frames;++i) {
            const auto at=start+(landed-start)*i/frames;
            const bool rebound=nose && at>=3488852 && at<3488916;
            const auto frame=native.step(at,i==frames?100:101,rebound?0xc000u:truck,stance);
            if(pad_first)deliver(frame);
            execution.observe(frame);
            if(!pad_first)deliver(frame);
            const auto receipt=execution.receipt(at);
            check(receipt.holding && receipt.direction==direction && receipt.recognized_at==air.sampled_at,
                "original delivery and stance remain live through settlement");
            check(receipt.supported==(i==frames) && receipt.episode==(i==frames?1u:0u),
                "Deck contact supports the requested truck at 100 only");
        }
    }

    // A released direction can stay owned through a real flight longer than
    // the tap deadline. Keep that exact delivery through its first landing
    // only. Pressure alone must not rescue a stale or interrupted request.
    for(unsigned hz:{30u,60u,120u})for(bool pad_first:{false,true})
    for(unsigned flight_ms:{450u,750u})for(int fault=0;fault<6;++fault) {
        Native native;native.hz=hz;
        BalanceExecution execution({1200,700,500});
        const auto airborne_steps=(flight_ms*hz+500)/1000;
        const auto landing_steps=fault==5?0u:hz*3/10;
        const auto finish=airborne_steps+landing_steps;
        for(unsigned i=0;i<=finish;++i) {
            const auto at=100+i*1000/hz;
            const bool flying=i<airborne_steps;
            auto frame=native.step(at,flying?201:i<finish?101:100,flying?0:0x8000,0x20,flying?2:1);
            if(!i)check(execution.request(frame,1,at,90,at),"released preparation");
            if(i==airborne_steps) {
                if(fault==1)++frame.airborne_episode;
                if(fault==2)++frame.owner_generation;
                if(fault==3)++frame.air_departure;
            }
            auto deliver=[&] {
                const auto value=execution.output(frame,at,true,false,false);
                if(fault!=4)execution.delivered(frame,at,value,0,value.y);
            };
            if(pad_first)deliver();
            execution.observe(frame);
            if(!pad_first)deliver();
            const auto receipt=execution.receipt(at);
            const bool supported=i==finish && (fault==0 || fault==5);
            check(receipt.supported==supported && (!supported || (receipt.holding &&
                receipt.input_sequence==90 && receipt.recognized_at==100)),
                "only the original continuously delivered flight may outlast the tap deadline");
        }
    }

    // A completed flip can cycle between native air phases and crouch modes
    // before the first truck contact. Exercise both callback orders using the
    // observed flight and a recognized request with real final-stick delivery.
    {
        enum Fault {clean,unrecognized,overwritten,stale,active,owner,generation,flight,departure,selector,
            selector_epoch,replacement,other_mode,other_state,missing,late,action,contact,
            mode,rail,push,stance,early_contact,no_contact,opposite};
        for(bool pad_first:{false,true})for(int direction:{-1,1})for(auto fault:{clean,
            unrecognized,overwritten,stale,active,owner,generation,flight,departure,selector,selector_epoch,
            replacement,other_mode,other_state,missing,late,action,contact,mode,rail,push,stance,
            early_contact,no_contact,opposite}) {
            Native native;BalanceExecution execution(balance_policy);
            const unsigned truck=direction<0?0x4000u:0x8000u;
            const unsigned landing=fault==no_contact?0xc000u:fault==opposite?0xc000u^truck:truck;
            auto deliver=[&](const Frame& frame) {
                const auto at=frame.sampled_at;
                const auto value=execution.output(frame,at,true,false,false);
                const bool lost=fault==overwritten || (fault==stale && at==100);
                execution.delivered(frame,at,value,0,lost?0:value.y);
            };
            auto sample=[&](Frame frame) {
                if(pad_first)deliver(frame);
                execution.observe(frame);
                if(!pad_first)deliver(frame);
                const auto receipt=execution.receipt(frame.sampled_at);
                const bool expected=frame.state==100 && fault==clean;
                check(receipt.supported==expected && (!expected || (receipt.holding &&
                    receipt.recognized_at==100 && receipt.input_sequence==90 && receipt.direction==direction)),
                    "only delivered, continuously witnessed air preparation admits the requested truck");
            };
            const int flip=fault==active?17:-1;
            const unsigned start=fault==stale?80u:100u;
            auto first=native.step(start,201,0,0,2,flip);
            check(execution.request(first,direction,start,fault==unrecognized?0:90,start)==(fault!=unrecognized),
                "air preparation needs a real input sequence");
            sample(first);
            if(fault==stale)sample(native.step(100,201,0,0,2));
            auto next=native.step(236,201,0,0,1,flip);
            switch(fault) {
            case owner: ++next.owner.rig;break;
            case generation: ++next.owner_generation;break;
            case flight: ++next.airborne_episode;break;
            case departure: ++next.air_departure;break;
            case selector: ++next.selection_object;break;
            case selector_epoch: ++next.selection_generation;break;
            case replacement: next.flip_id=17;break;
            case other_mode: next.mode=3;break;
            case other_state: next.state=101;break;
            case missing: ++next.physics_step;break;
            case late: next.sampled_at=251;break;
            case action: ++next.action_generation;break;
            case contact: ++next.contact_generation;break;
            case mode: ++next.mode_generation;break;
            case rail: next.rail_family=true;break;
            case push: next.stance_and_push=0x40;break;
            case stance: next.stance_and_push=0x20;break;
            case early_contact: next.contacts=truck;break;
            default: break;
            }
            sample(next);
            sample(native.step(270,200,0,0,1));
            sample(native.step(305,200,0,0,2));
            sample(native.step(335,200,0,0,1));
            sample(native.step(368,200,0,0,2));
            sample(native.step(435,200,0,0,2));
            sample(native.step(571,100,landing));
        }
    }

    // The flip selector can retire on a different native step from landing.
    // A replacement trick or selector is never retirement.
    for(int retire:{1,2,3,4,5,6})for(int next:{-1,18}) {
        Native native;BalanceExecution execution({1200,700,500});
        for(int i=0;i<8;++i) {
            const auto at=100u+30u*i;
            const auto frame=native.step(at,i<2?201:i<4?101:100,i<2?0:i>=6?0x4000:0xc000,
                0,i<2?2:1,i>=retire?next:17);
            if(!i)check(execution.request(frame,-1,at,90,at),"selected air request");
            execution.observe(frame);
            const auto value=execution.output(frame,at,true,false,false);
            execution.delivered(frame,at,value,0,value.y);
            check(execution.receipt(at).supported==(i>=6 && next==-1),
                "same-selector flip retirement can precede or follow either phase change");
        }
    }

    // A transition is never an independent entry route. A bad intermediate
    // sample cannot be undone by fresh pressure at the final requested truck.
    enum Fault {clean,late,owner,replaced,kick,wrong_truck,selection,phase,departure,flight,
        dropped_step,missing_delivery,invalid,withdrawn,stance,rail,delayed,changed_contact,changed_mode};
    for(int direction:{-1,1})for(auto fault:{clean,late,owner,replaced,kick,wrong_truck,selection,phase,
            departure,flight,dropped_step,missing_delivery,invalid,withdrawn,stance,rail,delayed,
            changed_contact,changed_mode}) {
        Native native;BalanceAdmission admission(151,700);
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
        const auto ground=native.step(at,100,wanted);
        check(admission.sample(at,ground,true,true).admitted==(fault==clean),
            "settling spends the original acquisition budget and cannot renew it");
    }

    // The first state 100 after 101 may still touch both trucks. It cannot
    // reset elapsed acquisition time, replace the owner or skip an interval.
    for(unsigned fault=0;fault<7;++fault) {
        Native native;BalanceAdmission admission(350,700);
        BalanceAdmission::Delivery packet{true,true,true,false,true,1,100,100,{}};
        admission.observe(100,native.step(100,201,0,0,2),packet,true);
        for(unsigned at:{130u,230u,330u,430u}) {
            const auto frame=native.step(at,at==430?100:101);
            check(!admission.sample(at,frame,true,true).confirmed,"no one-truck support yet");
            if(fault!=6 || at<330)admission.observe(at,frame,packet,true);
        }
        const auto at=fault==1?480u:479u;
        auto ground=native.step(at,100,0x8000);
        if(fault==2)++ground.physics_step;
        if(fault==3)--ground.physics_step;
        if(fault==4)++ground.contact_generation;
        if(fault==5)++ground.owner_generation;
        check(admission.sample(at,ground,true,true).admitted==(fault==0),
            "a single continuous acquisition clock and fresh delivery cover both phases");
    }

    // Exercise the actual Manual/Pivot owner. Only the held endpoint can
    // release early. Measured angles are synthetic, with no implied catch.
    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1})
    for(int sign:{-1,1})for(unsigned fault=0;fault<7;++fault) {
        Native native;native.hz=hz;
        BalanceExecution execution({1200,700,500});
        const auto truck=direction<0?0x4000u:0x8000u;
        auto frame=native.step(100);
        check(execution.request(frame,direction,100,5,100),"endpoint Manual setup");
        auto deliver=[&] {
            const auto at=frame.sampled_at;
            const auto pressure=execution.output(frame,at,true,false,false);
            const auto turn=execution.turn_output(frame,at,true);
            execution.delivered(frame,at,pressure,turn.owns_sticks?turn.right_x:0,
                turn.owns_sticks?turn.right_y:pressure.y);
            return turn;
        };
        const auto forward=[&](float degrees) {
            const float angle=static_cast<float>(sign)*degrees*.01745329252f;
            return std::array<float,3>{std::sin(angle),0,std::cos(angle)};
        };
        const auto publish=[&](std::uint64_t at,unsigned state,float board,float body,bool valid) {
            frame=native.step(at,state,truck);
            frame.orientation={true,false};
            execution.observe(frame,{valid,frame.owner,frame.owner_generation,frame.physics_step,
                at,forward(board),forward(body)});
        };
        deliver();publish(133,100,0,0,true);deliver();
        const auto side=sign<0?RevertSide::backside:RevertSide::frontside;
        check(execution.start_turn(frame,side,10,133,133),"endpoint accepted Manual Pivot");
        check(deliver().owns_sticks,"endpoint setup owns sticks");
        for(unsigned i=1;i<=hz/2;++i) {
            const auto elapsed=i*1000/hz;
            const bool last=i==hz/2;
            const float progress=static_cast<float>(i)/static_cast<float>(hz/2-1);
            const float board=last?(fault==1?164.f:fault==2?145.f:fault==5?177.f:168.f):
                (fault==5?165.f:152.f)*progress;
            const float body=board*(fault==3?-.55f:.55f);
            publish(133+elapsed,elapsed<120?100u:101u,board,body,!(last && fault==4));
            const auto turn=deliver();
            check(turn.owns_sticks && !turn.right_x && turn.right_y==direction*20000,
                  "endpoint retains original Manual lease");
            const bool coast=last && (fault==0 || fault==5 || fault==6);
            check((!turn.left_x && !turn.left_y)==coast,
                  "only a corroborated half-turn projection releases lateral pressure");
            if(coast)check(turn.phase==RevertPhase::settle &&
                          execution.receipt(frame.sampled_at).turn.status==BalanceEpisode::PivotStatus::tracking,
                          "endpoint release cannot establish Pivot evidence");
        }
        if(fault==0 || fault==6) {
            publish(666,101,169.f,98.f,fault==0);
            const auto turn=deliver();
            check(turn.owns_sticks && !turn.left_x && !turn.left_y && turn.right_y==direction*20000,
                "lower speed or motion loss cannot reapply lateral steering");
            execution.stop();
            check(!execution.turn_output(frame,666,true).owns_sticks,"revocation still cancels the endpoint");
        }
    }

    // Reproduce two short turns and then a 5,532 ms state 101 interval
    // with one RT tap per turn and no repeated press or Casper input.
    // Supply synthetic board/body orientations to test independent completion.
    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1}) {
        Native native;native.hz=hz;
        BalanceExecution execution({1200,700,500});
        const auto truck=direction<0?0x4000u:0x8000u;
        auto frame=native.step(100);
        check(execution.request(frame,direction,100,5,100),"pivot Manual setup");
        auto deliver=[&] {
            const auto at=frame.sampled_at;
            const auto pressure=execution.output(frame,at,true,false,false);
            const auto turn=execution.turn_output(frame,at,true);
            execution.delivered(frame,at,pressure,turn.owns_sticks?turn.right_x:0,
                turn.owns_sticks?turn.right_y:pressure.y);
            return turn;
        };
        auto publish=[&](std::uint64_t at,unsigned state,bool fakie,float angle) {
            frame=native.step(at,state,truck);
            frame.orientation={true,fakie};
            const std::array<float,3> forward{std::sin(angle),0,std::cos(angle)};
            execution.observe(frame,{true,frame.owner,frame.owner_generation,frame.physics_step,
                at,forward,forward});
        };
        deliver();publish(133,100,false,0);deliver();
        constexpr float pi=3.14159265358979323846f;
        unsigned completed=0;
        for(unsigned index=0;index<3;++index) {
            const auto started=frame.sampled_at;
            const auto duration=index==0?432u:index==1?367u:5532u;
            check(execution.start_turn(frame,RevertSide::frontside,10+index,started,started),
                "one RT tap on independently admitted Manual");
            check(deliver().owns_sticks,"tap starts native steering");
            for(unsigned i=1;i<=hz*(index==2?6:1);++i) {
                const auto elapsed=i*1000/hz;
                const bool returned=elapsed>=duration;
                const auto angle=pi*(float(index)+(index==2?float(elapsed)/450.f:std::min(1.f,float(elapsed)/float(duration))));
                publish(started+elapsed,returned?100:101,(index==1)!=returned,angle);
                const auto turn=deliver();
                const auto receipt=execution.receipt(frame.sampled_at);
                if(receipt.turn.status==BalanceEpisode::PivotStatus::observed &&
                   receipt.turn.completed_step==frame.physics_step) {
                    check(receipt.supported && receipt.turn.episode==1 && receipt.turn.transition==started &&
                        receipt.turn.completed_at==frame.sampled_at,"completed pivot binds the original step");
                    ++completed;
                }
                if(index==2 && elapsed>1500)
                    check(!receipt.holding && !turn.owns_sticks && !execution.busy() &&
                        !execution.balance_turn_active(),"one tap cannot retain native pressure in an endless slide");
                if(index<2 && returned)check(!turn.left_x && !turn.left_y,
                    "a returned pivot cannot steer sideways into another turn");
            }
            check(completed==std::min(index+1,2u),"one physical completion per successful pivot only");
        }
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
