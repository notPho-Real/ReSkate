#pragma once
#include "Extension/ArcadeMode/arcade_stance_transaction.h"
#include <cstdio>
#include <cstdlib>

namespace dingosdk::arcade_mode::stance_transaction_test {
inline unsigned checks{};
inline void require(bool value,const char* message) {
    ++checks;if(!value){std::fprintf(stderr,"stance transaction: %s\n",message);std::exit(1);}
}
// This port models receipts to exercise the production coordinator. It cannot
// validate a game interface, physical animation, or native stance acceptance.
struct Port {
    StanceNativeOperations capabilities{true,true,true,true,true,true,true,2000,200};
    StanceNativeObservation observation{};
    StanceTransactionPlan submitted{};
    StanceCleanup cleanup=StanceCleanup::restored;
    unsigned requests{},observes{},cancels{},releases{},cleanup_polls{};
    bool accepted=true;
    std::uint64_t cancel_requested_at{},native_now{},native_cleanup_started_at{};
    StanceNativeOperations operations() const noexcept {return capabilities;}
    bool request(const StanceTransactionPlan& plan) noexcept {++requests;submitted=plan;return accepted;}
    StanceNativeObservation observe(const StanceTransactionPlan& plan) noexcept {
        ++observes;require(plan.serial==submitted.serial && plan.owner==submitted.owner,"observation keeps original owner and serial");
        return observation;
    }
    StanceCleanup cancel(const StanceTransactionPlan& plan,StanceStop,std::uint64_t requested_at=0) noexcept {
        cancel_requested_at=requested_at;
        // Match the adapter's fallback clock only to detect a lost original
        // cancellation timestamp. This does not model native restoration.
        native_cleanup_started_at=requested_at?requested_at:native_now;
        ++cancels;require(plan.owner==submitted.owner,"cancellation uses original owner, never replacement");return cleanup;
    }
    StanceCleanup release(const StanceTransactionPlan& plan) noexcept {
        ++releases;require(plan.target==submitted.target,"release retains destination stance");return cleanup;
    }
    StanceCleanup poll_cleanup(const StanceTransactionPlan&) noexcept {++cleanup_polls;return cleanup;}
};
struct Fixture {
    StanceTransaction transaction;
    Port port;
    StanceTransactionFrame current{};
    TriggerPress trigger{};
    std::uint64_t now=100,sequence=1;
    explicit Fixture(PreferredRidingStance preferred=PreferredRidingStance::regular,
                     RelativeRidingStance relative=RelativeRidingStance::natural) {
        current.native={true,true,{1,1,1},1,now};
        current.native.flip={true,-1,0x10000,100,1,0,1,1,1};
        current.owner={0x10000,0x20000,0x30000,0x40000,1};
        current.stance=current.interpretation={preferred,relative};
        current.stance_authoritative=current.interpretation_authoritative=true;
        current.ordinary_forward=current.gameplay=current.enabled=true;
        current.verified_consumers=stance_all_consumers;
        current.physical.travel_velocity={0,0,4};current.physical.board_axis={0,0,1};current.physical.board_up={0,1,0};
        current.physical.nose={0,0,0.4f};current.physical.tail={0,0,-0.4f};current.physical.hips_axis_z={1,0,0};
        current.physical.native_support=current.physical.rigid_body_pose_known=current.physical.nose_tail_known=true;
        current.physical.board_reference_known=true;current.physical.board_center={0,0,0};
        current.push_frame=NativePushFrame{};current.push_frame->board_axis={0,0,1};
        current.push_frame->push_axis={0,0,1};current.push_frame->direction_sign=1;
        current.physical.physics_step=1;pose(current.stance.leading());edge();
    }
    void pose(RidingFoot foot) {
        const float z=foot==RidingFoot::left?0.2f:-0.2f;
        current.physical.left_foot={0,0.2f,z};current.physical.right_foot={0,0.2f,-z};
    }
    void edge() {
        trigger={{{InputSource::triggers,1,InputEdge::press},now,sequence},{},InputContext::ground,
                 current.native,TriggerOwner::switch_stance,now+TriggerJournal::context_window_ms};
    }
    bool start() {return transaction.request(trigger,current,now,port);}
    void sample(unsigned dt,float tick,bool active=true,bool commit=false,bool exit=false) {
        now+=dt;++current.native.physics_step;current.native.sampled_at=now;current.physical.physics_step=current.native.physics_step;
        port.observation={current.owner,transaction.plan().serial,current.native.physics_step,now,0x50000,0x60000,tick,
            transaction.plan().source,transaction.plan().target,active,commit,exit,false};
        if(commit)port.observation.committed_physical=current.physical;
    }
    void poll() {transaction.update(current,now,port);}
    void advance(unsigned dt,float tick,bool active=true,bool commit=false,bool exit=false) {sample(dt,tick,active,commit,exit);poll();}
    void reach_exit(unsigned dt=16) {
        require(start(),"valid original RT is admitted");advance(dt,0);advance(dt,1);
        current.stance=current.interpretation=transaction.plan().target;
        pose(transaction.plan().target.leading());advance(dt,2,true,true);advance(dt,3,true,false,true);
        require(transaction.phase()==StanceTransactionPhase::settling,"native exit still requires persistent physical/consumer evidence");
    }
};
inline unsigned run() {
    checks=0;
    // The admitted placement supplies only an endpoint envelope. It is not a
    // deck outline and does not assign either foot to a fixed board-local side.
    {
        Fixture f;auto source=f.current.physical,target=source;
        source.left_foot={-.106f,.111f,-.274f};source.right_foot={-.088f,.104f,.070f};
        target.left_foot={.107f,.111f,.275f};target.right_foot={.088f,.104f,-.068f};
        require(target.same_riding_footprint(source) && source.same_riding_footprint(target),
                "measured source and reflected native endpoint fit in both directions");
        for(unsigned signs=0;signs<4;++signs)for(unsigned swap=0;swap<2;++swap) {
            auto reflected=target;
            for(auto* foot:{&reflected.left_foot,&reflected.right_foot}) {
                if(signs&1)(*foot)[0]=-(*foot)[0];
                if(signs&2)(*foot)[2]=-(*foot)[2];
            }
            if(swap)std::swap(reflected.left_foot,reflected.right_foot);
            require(reflected.same_riding_footprint(source),"footprint permits both sign reflections and foot reassignment");
        }
        const auto translate=[](StancePhysicalObservation& value) {
            for(auto* point:{&value.board_center,&value.left_foot,&value.right_foot}) {
                (*point)[0]+=7;(*point)[1]-=3;(*point)[2]+=11;
            }
        };
        auto moved=target;translate(moved);
        require(moved.same_riding_footprint(source),"whole board and feet translation does not change footprint");
        const auto rotate=[](StancePhysicalObservation& value) {
            for(auto* vector:{&value.board_center,&value.left_foot,&value.right_foot,&value.board_axis,&value.board_up})
                *vector={(*vector)[2],(*vector)[0],(*vector)[1]};
        };
        rotate(moved);
        require(moved.same_riding_footprint(source),"own normalized board frame preserves rigid world rotation");
        auto scaled=target;
        for(float& value:scaled.board_axis)value*=3;
        for(float& value:scaled.board_up)value*=2;
        require(scaled.same_riding_footprint(source),"basis length cannot change world-unit footprint bounds");
        for(unsigned fault=0;fault<8;++fault) {
            auto displaced=target;
            if(fault<2)displaced.left_foot[fault?2:0]+=1;
            if(fault>=2 && fault<4)displaced.right_foot[fault==3?2:0]-=1;
            if(fault>=4 && fault<6)for(auto* foot:{&displaced.left_foot,&displaced.right_foot})(*foot)[fault==5?2:0]+=1;
            if(fault==6)displaced.board_center[0]+=1;
            if(fault==7)displaced.left_foot[0]=std::numeric_limits<float>::quiet_NaN();
            require(!displaced.same_riding_footprint(source),"either foot and shared sideways drift remain bounded");
        }
        auto within=source,outside=source;
        within.left_foot[0]-=.049f;outside.left_foot[0]-=.051f;
        require(within.same_riding_footprint(source) && !outside.same_riding_footprint(source),
                "endpoint tolerance is bounded in world units");
        const auto immutable=source;
        auto gradual=source;gradual.left_foot[0]-=.03f;
        require(gradual.same_riding_footprint(immutable),"first small endpoint displacement fits admitted envelope");
        gradual.left_foot[0]-=.03f;
        require(!gradual.same_riding_footprint(immutable),"candidate observations cannot ratchet the admitted footprint");
    }
    for(unsigned fault=0;fault<5;++fault) {
        Fixture f;
        if(fault==0)f.current.physical.board_reference_known=false;
        if(fault==1)f.current.physical.board_up={};
        if(fault==2)f.current.physical.board_axis={};
        if(fault==3)f.current.physical.board_up=f.current.physical.board_axis;
        if(fault==4)f.current.physical.board_up={0,.000001f,1};
        require(!f.current.physical.same_riding_footprint(f.current.physical) && !f.start() && !f.port.requests,
                "missing or degenerate measured footprint refuses source admission");
    }
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<4;++fault) {
        Fixture f(preferred,relative);const auto dt=1000/hz;
        require(f.start(),"footprint endpoint fixture admits measured source");
        f.advance(dt,0);f.advance(dt,1);f.pose(f.transaction.plan().target.leading());
        f.current.stance=f.current.interpretation=f.transaction.plan().target;
        f.sample(dt,2,true,true);
        if(fault==0)f.port.observation.committed_physical->left_foot[0]+=1;
        if(fault==1)f.port.observation.committed_physical->right_foot[2]+=1;
        if(fault==2)for(auto* foot:{&f.current.physical.left_foot,&f.current.physical.right_foot})(*foot)[0]+=1;
        f.poll();
        if(fault<3)require(f.port.cancels==1 && !f.port.releases,"actual commitment witness and current footprint must both fit");
        else {
            f.advance(dt,3,true,false,true);
            for(auto* foot:{&f.current.physical.left_foot,&f.current.physical.right_foot})(*foot)[0]+=1;
            f.advance(dt,3,false);
            require(f.port.cancels==1 && !f.port.releases,"settled destination cannot drift sideways after native exit");
        }
    }
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto source:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u}) {
        Fixture f(preferred,source);const unsigned dt=1000/hz;
        for(unsigned toggle=0;toggle<3;++toggle) {
            const auto initial=f.current.stance;const auto request_count=f.port.requests;
            f.reach_exit(dt);
            require(f.transaction.plan().source==initial && f.transaction.plan().target==initial.opposite(),"explicit bidirectional source and target");
            const auto observed=f.port.observes;
            for(unsigned duplicate=0;duplicate<8;++duplicate)f.poll();
            require(f.port.observes==observed && f.port.requests==request_count+1,"duplicate input polls neither reinvoke nor advance native boundaries");
            for(unsigned step=0;step<30 && f.transaction.owns_input();++step)f.advance(dt,3,false);
            require(f.transaction.phase()==StanceTransactionPhase::completed && f.port.releases==toggle+1,"rate-independent persistence completes and releases exactly once");
            require(!f.start(),"retired physical RT cannot start another transaction");
            ++f.sequence;f.edge();
        }
    }
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto source:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance}) {
        Fixture f(preferred,source);f.reach_exit();f.port.cleanup=StanceCleanup::owned_pose_retained;
        for(unsigned step=0;step<8 && f.transaction.owns_input();++step)f.advance(16,3,false);
        require(f.transaction.phase()==StanceTransactionPhase::completed && !f.transaction.owns_input() &&
                f.port.releases==1,"verified pose-owner handoff releases RT without asserting native ownership vanished");
        const auto destination=f.current.stance;
        ++f.sequence;f.edge();require(f.start() && f.transaction.plan().source==destination,
            "a new original RT can reverse a committed pose still owned by the native service");
        f.transaction.cancel(StanceStop::off,f.now,f.port);
        require(f.transaction.phase()==StanceTransactionPhase::faulted,
            "retained pose ownership cannot masquerade as completed OFF restoration");
    }
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const auto reason:{StanceStop::off,StanceStop::menu,StanceStop::owner_changed})
    for(unsigned outcome=0;outcome<4;++outcome) {
        Fixture f(preferred,relative);f.reach_exit();f.port.cleanup=StanceCleanup::owned_pose_retained;
        for(unsigned step=0;step<8 && f.transaction.owns_input();++step)f.advance(16,3,false);
        require(f.transaction.retains_pose(),"completed RT retains its native restoration owner");
        const auto completed=f.transaction.plan();const auto calls=f.port.cancels;
        f.transaction.cancel(StanceStop::manual_or_action,f.now,f.port);
        require(f.transaction.retains_pose() && f.port.cancels==calls,
                "a subsequent native action does not withdraw the completed pose");
        // A refused reverse acquired nothing and cannot overwrite the owner
        // that still needs restoration on OFF or controller withdrawal.
        ++f.sequence;f.edge();f.port.accepted=false;
        require(!f.start() && f.transaction.plan().serial==completed.serial &&
                f.transaction.plan().original.press.sequence==completed.original.press.sequence &&
                f.transaction.retains_pose(),"refused next RT preserves exact retained restoration plan");
        f.port.submitted=completed;
        f.port.cleanup=outcome==0?StanceCleanup::restored:outcome==1?StanceCleanup::pending:
            outcome==2?StanceCleanup::owned_pose_retained:StanceCleanup::unavailable;
        f.transaction.restore(reason,f.now,f.port);
        require(!f.transaction.owns_input() && !f.transaction.retains_pose() && f.port.cancels==calls+1 &&
                f.transaction.stop_reason()==reason,"withdrawal reaches completed native owner exactly once");
        f.transaction.restore(reason,f.now,f.port);
        require(f.port.cancels==calls+1,"duplicate withdrawal cannot repeat native restoration");
        if(outcome==1) {
            require(f.transaction.phase()==StanceTransactionPhase::cleanup,"native restoration remains pending");
            f.port.cleanup=StanceCleanup::native_owner_released;++f.now;f.poll();
        }
        require(f.transaction.phase()==(outcome<2?StanceTransactionPhase::cancelled:StanceTransactionPhase::faulted),
                "only an actual restoration or owner-release receipt closes retained-pose cleanup");
    }
    // The selected sampler releases its real clip controller within each native
    // job. Address reuse or replacement is not a persistent actor lifetime.
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance}) {
        Fixture f(preferred,relative);require(f.start(),"scoped native clip fixture admits original RT");
        const auto sample=[&](float tick,std::uint64_t serial,std::uintptr_t instance,bool commit=false,bool exit=false) {
            f.sample(16,tick,true,commit,exit);f.port.observation.clip_asset=0x70000;
            f.port.observation.job_serial=serial;f.port.observation.instance_retired=true;
            f.port.observation.actor=instance;f.poll();
        };
        sample(10,20,0x60000);sample(11,22,0x61000);
        f.current.stance=f.current.interpretation=f.transaction.plan().target;
        f.pose(f.transaction.plan().target.leading());sample(12,24,0x60000,true);sample(13,26,0x62000,false,true);
        require(f.transaction.phase()==StanceTransactionPhase::settling,"retired native instances keep one clip transaction without inventing a persistent actor");
        for(unsigned i=0;i<8 && f.transaction.owns_input();++i)f.advance(16,13,false);
        require(f.transaction.phase()==StanceTransactionPhase::completed,"scoped execution still requires persistent physical and consumer proof");
    }
    // Endpoint sampling keeps native ownership until fresh physical evidence
    // reaches the commit boundary. Holding alone never supplies progress.
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u}) {
        Fixture f(preferred,relative);const auto dt=1000/hz;
        require(f.start(),"held endpoint admits original request");
        const auto sample=[&](float tick,std::uint64_t serial,bool held,bool commit=false,bool exit=false) {
            f.sample(dt,tick,true,commit,exit);f.port.observation.clip_asset=0x70000;
            f.port.observation.job_serial=serial;f.port.observation.instance_retired=true;
            f.port.observation.held_sample=held;f.poll();
        };
        sample(33,20,false);sample(34,21,false);sample(34,22,true);
        const auto held=f.port.observation;
        f.now+=dt;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
        f.current.physical.physics_step=f.current.native.physics_step;f.poll();
        require(f.port.observation==held && f.transaction.phase()==StanceTransactionPhase::animating,
                "duplicate held receipt retains its actual native source and cannot commit");
        f.current.stance=f.current.interpretation=f.transaction.plan().target;
        f.pose(f.transaction.plan().target.leading());sample(34,23,true,true);sample(34,24,true,false,true);
        require(f.transaction.phase()==StanceTransactionPhase::settling,"held endpoint commits only with measured target stance and real exit");
        for(unsigned i=0;i<30 && f.transaction.owns_input();++i) {
            f.now+=dt;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
            f.current.physical.physics_step=f.current.native.physics_step;f.poll();
        }
        require(f.transaction.phase()==StanceTransactionPhase::completed && f.port.releases==1,
                "held endpoint still requires persistent physical support and downstream consumers");
    }
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<3;++fault) {
        Fixture f;const auto dt=1000/hz;require(f.start(),"held cancellation fixture admits request");
        for(unsigned i=0;i<3;++i) {
            f.sample(dt,i?34.f:33.f);f.port.observation.clip_asset=0x70000;
            f.port.observation.job_serial=20+i;f.port.observation.instance_retired=true;
            f.port.observation.held_sample=i==2;f.poll();
        }
        if(fault==0)f.current.enabled=false;
        if(fault==1)++f.current.owner.generation;
        if(fault==2)f.current.stance=f.transaction.plan().target;
        f.now+=dt;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
        f.current.physical.physics_step=f.current.native.physics_step;f.poll();
        require(f.port.cancels==1 && !f.port.releases &&
            f.transaction.stop_reason()==(fault==0?StanceStop::off:fault==1?StanceStop::owner_changed:StanceStop::premature_publication),
            "holding does not prevent OFF or owner cancellation or authorize premature stance publication");
    }
    for(unsigned fault=0;fault<6;++fault) {
        Fixture f;require(f.start(),"invalid hold fixture admits request");
        const auto setup=[&](float tick,std::uint64_t serial) {
            f.sample(16,tick);f.port.observation.clip_asset=0x70000;
            f.port.observation.job_serial=serial;f.port.observation.instance_retired=true;
        };
        if(fault!=0){setup(33,20);f.poll();}
        if(fault>1){setup(34,21);f.poll();}
        setup(fault==2?35.f:fault==1?33.f:34.f,22);f.port.observation.held_sample=true;
        if(fault==3)f.port.observation.job_serial=21;
        if(fault==4){f.port.observation.job_serial=0;f.port.observation.clip_asset=0;f.port.observation.instance_retired=false;}
        if(fault==5){f.port.observation.animation_active=false;f.port.observation.animation_exited=true;}
        f.poll();
        require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence && f.port.cancels==1,
                "initial, unadvanced, jumped, relabelled, unscoped or forged exit holds are refused");
    }
    for(unsigned fault=0;fault<8;++fault) {
        Fixture f;require(f.start(),"scoped identity negative admits original RT");
        f.sample(16,10);f.port.observation.clip_asset=0x70000;f.port.observation.job_serial=20;
        f.port.observation.instance_retired=true;f.poll();
        f.sample(16,11);f.port.observation.clip_asset=0x70000;f.port.observation.job_serial=21;
        f.port.observation.instance_retired=true;
        if(fault==0)f.port.observation.instance_retired=false;
        if(fault==1)f.port.observation.clip_asset=0x71000;
        if(fault==2)f.port.observation.job_serial=19;
        if(fault==3)f.port.observation.job_serial=20;
        if(fault==4)f.port.observation.graph=0x51000;
        if(fault==5)f.port.observation.job_serial=0;
        if(fault==6)f.port.observation.animation_tick=9;
        if(fault==7){f.port.observation.animation_active=false;f.port.observation.animation_exited=true;}
        f.poll();require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence && f.port.cancels==1,
                        "unretired, foreign, rewound, duplicate-advanced or forged exit receipts cannot continue a scoped clip transaction");
    }
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u})for(unsigned physical=0;physical<3;++physical) {
        Fixture f(preferred,relative);const unsigned dt=1000/hz;
        require(f.start(),"physical commitment boundary admits the original source");
        f.advance(dt,10);f.advance(dt,11);
        f.current.stance=f.current.interpretation=f.transaction.plan().target;
        if(physical==1)f.current.physical.left_foot=f.current.physical.right_foot;
        if(physical==2)f.pose(f.transaction.plan().target.leading());
        f.advance(dt,12,true,true);
        require(physical==2 ? f.transaction.phase()==StanceTransactionPhase::committed :
            f.transaction.stop_reason()==StanceStop::invalid_native_evidence && f.port.cancels==1 && !f.port.releases,
            "a native commit requires measured target feet; a label or side-by-side feet cannot supply it");
    }
    // Polling can arrive after a physical exchange. It must not certify an
    // earlier commitment made while the original source foot still led.
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<7;++fault) {
        Fixture f(preferred,relative);const auto dt=1000/hz;
        require(f.start(),"commit-source fixture admits one original RT");f.advance(dt,10);f.advance(dt,11);
        const auto source_pose=f.current.physical;
        f.pose(f.transaction.plan().target.leading());f.current.stance=f.current.interpretation=f.transaction.plan().target;
        f.sample(dt,12,true,true);
        auto& receipt=f.port.observation.committed_physical;
        if(fault==0)receipt.reset();
        if(fault==1){receipt=source_pose;f.port.observation.physics_step=source_pose.physics_step;}
        if(fault==2)--receipt->physics_step;
        if(fault==3)receipt->native_support=false;
        if(fault==4)receipt->left_foot=receipt->right_foot;
        if(fault==5)for(auto& x:receipt->board_axis)x=-x;
        if(fault==5)std::swap(receipt->nose,receipt->tail);
        if(fault==6)for(auto& x:receipt->travel_velocity)x=-x;
        // Fresh target geometry at the later polling step cannot repair this receipt.
        f.now+=dt;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
        f.current.physical.physics_step=f.current.native.physics_step;f.poll();
        require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence &&
            f.port.cancels==1 && !f.port.releases,"missing, backdated or incoherent commit-source geometry is refused");
    }
    // Native jobs borrow the most recent original physics observation. Polls
    // after the next physics callback must not relabel that source or cancel it.
    for(const unsigned hz:{30u,60u,120u})for(unsigned gap:{1u,2u,3u}) {
        Fixture f;const unsigned dt=1000/hz;require(f.start(),"independent native clock fixture");
        const auto physical_step=[&] {
            f.now+=dt;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
            f.current.physical.physics_step=f.current.native.physics_step;
        };
        const auto job=[&](float tick,bool commit=false,bool exit=false) {
            f.port.observation={f.current.owner,f.transaction.plan().serial,f.current.native.physics_step,f.now,
                0x50000,0x60000,tick,f.transaction.plan().source,f.transaction.plan().target,true,commit,exit};
            if(commit)f.port.observation.committed_physical=f.current.physical;
            f.port.observation.clip_asset=0x70000;
            // Each actual job gets a new serial; consumer polls keep it unchanged.
            f.port.observation.job_serial=static_cast<std::uint64_t>(tick)+1;
            f.port.observation.instance_retired=true;
        };
        job(10);for(unsigned i=0;i<gap;++i){physical_step();f.poll();}
        require(f.transaction.phase()==StanceTransactionPhase::animating,"earlier source step remains a valid native receipt");
        const auto first=f.port.observation;
        require(first.physics_step==f.transaction.plan().start_step && first.observed_at==f.transaction.plan().requested_at,
                "polling does not renew a retained native receipt");
        job(12);physical_step();f.poll();
        f.pose(f.transaction.plan().target.leading());f.current.stance=f.current.interpretation=f.transaction.plan().target;
        job(14,true);physical_step();f.poll();job(16,false,true);physical_step();f.poll();
        const auto exit_receipt=f.port.observation;
        for(unsigned i=0;i<20 && f.transaction.owns_input();++i){physical_step();f.poll();}
        require(f.transaction.phase()==StanceTransactionPhase::completed && f.port.releases==1,
                "fresh physical persistence completes without inventing animation jobs after native exit");
        require(f.port.observation.observed_at==exit_receipt.observed_at && f.port.observation.physics_step==exit_receipt.physics_step,
                "persistence preserves the real native exit source and timestamp");
    }
    // A delayed client poll cannot supply time that the original physical
    // observations did not span. Keep the accepted native exit unchanged.
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u}) {
        Fixture f(preferred,relative);const auto dt=1000/hz;f.reach_exit(dt);
        const auto exit=f.port.observation;
        const auto first_source=f.current.native.sampled_at+dt;
        const auto physical=[&](std::uint64_t at,std::uint64_t polled) {
            ++f.current.native.physics_step;f.current.physical.physics_step=f.current.native.physics_step;
            f.current.native.sampled_at=at;f.now=polled;f.poll();
        };
        physical(first_source,first_source+32);
        physical(first_source+dt,f.now+50);
        require(f.transaction.phase()==StanceTransactionPhase::settling && !f.port.releases,
                "poll delay cannot complete a shorter physical persistence interval");
        for(unsigned i=0;i<8;++i)f.poll();
        require(!f.port.releases && f.port.observation==exit,
                "duplicate polls preserve the original physical interval and native exit");
        // A later coherent original source reaches the boundary without any
        // new animation job or rewritten receipt timestamp.
        physical(first_source+49,f.now+1);
        require(!f.port.releases,"49ms of original physical evidence cannot complete");
        physical(first_source+50,f.now+1);
        require(f.transaction.phase()==StanceTransactionPhase::completed && f.port.releases==1 &&
                f.port.observation==exit,"50ms of original physical evidence completes once");
    }
    // An exit can arrive late but still inside its original source lease.
    // After accepting that immutable fact, persistence is proved by new physical
    // and native-state frames, not by fictional animation jobs after exit.
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<6;++fault) {
        Fixture f;const unsigned dt=1000/hz;require(f.start(),"delayed exit fixture");
        f.advance(16,10);f.advance(16,12);
        f.pose(f.transaction.plan().target.leading());
        f.current.stance=f.current.interpretation=f.transaction.plan().target;
        f.advance(16,14,true,true);f.sample(16,16,true,false,true);
        f.now+=100;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
        f.current.physical.physics_step=f.current.native.physics_step;f.poll();
        require(f.transaction.phase()==StanceTransactionPhase::settling,"freshly received delayed exit is authenticated");
        const auto exit=f.port.observation;
        if(fault==1)f.current.physical.native_support=false;
        if(fault==2)f.current.stance=f.transaction.plan().source;
        if(fault==3)f.current.verified_consumers=0;
        if(fault==4)f.current.owner.core+=8;
        if(fault==5)++f.port.observation.observed_at; // A different receipt cannot inherit the accepted exit lease.
        for(unsigned i=0;i<30 && f.transaction.owns_input();++i) {
            f.now+=dt;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
            f.current.physical.physics_step=f.current.native.physics_step;f.poll();
        }
        require(fault ? f.port.cancels==1 && !f.port.releases :
            f.transaction.phase()==StanceTransactionPhase::completed && f.port.releases==1,
            "accepted exit survives its observation lease only with fresh physical, stance, consumer and owner evidence");
        require(f.port.observation.observed_at==exit.observed_at+(fault==5?1u:0u) &&
                f.port.observation.physics_step==exit.physics_step,"completed fact keeps its original clock");
    }
    for(unsigned fault=0;fault<5;++fault) {
        Fixture f;require(f.start(),"native receipt clock rejection fixture");f.advance(16,10);
        f.sample(16,12);
        if(fault==0)f.port.observation.physics_step=f.current.native.physics_step+1;
        if(fault==1)f.port.observation.physics_step=f.transaction.plan().start_step;
        if(fault==2)f.port.observation.observed_at=f.now+1;
        if(fault==3)f.port.observation.observed_at=f.transaction.plan().requested_at;
        if(fault==4)f.port.observation.physics_step=0;
        f.poll();require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence && f.port.cancels==1,
                        "future or rewound native receipt time/source is refused");
    }
    {Fixture f;require(f.start(),"native receipt expiry fixture");f.advance(16,10);
     const auto receipt=f.port.observation;
     for(unsigned i=0;i<20 && f.transaction.owns_input();++i) {
         f.now+=16;++f.current.native.physics_step;f.current.native.sampled_at=f.now;
         f.current.physical.physics_step=f.current.native.physics_step;f.poll();
     }
     require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence && f.port.cancels==1 &&
             f.port.observation.observed_at==receipt.observed_at,"fresh input cannot renew an expired animation receipt");}
    for(unsigned unavailable=0;unavailable<9;++unavailable) {
        Fixture f;
        if(unavailable==0)f.port.capabilities.request=false;
        if(unavailable==1)f.port.capabilities.cancel=false;
        if(unavailable==2)f.port.capabilities.restore=false;
        if(unavailable==3)f.port.capabilities.animation=false;
        if(unavailable==4)f.port.capabilities.commit=false;
        if(unavailable==5)f.port.capabilities.support=false;
        if(unavailable==6)f.port.capabilities.interpretation=false;
        if(unavailable==7)f.port.capabilities.transaction_limit_ms=0;
        if(unavailable==8)f.port.capabilities.cleanup_limit_ms=1001;
        require(!f.start() && f.port.requests==0,"incomplete native operation remains unavailable");
        f.port.capabilities={true,true,true,true,true,true,true,2000,200};
        require(!f.start(),"unsupported original edge is retired, not replayed when capability appears");
    }
    for(unsigned conflict=0;conflict<9;++conflict) {
        Fixture f;
        if(conflict==0)f.trigger.owner=TriggerOwner::manual_pivot;
        if(conflict==1)f.trigger.owner=TriggerOwner::landing_revert;
        if(conflict==2)f.current.competing_action=true;
        if(conflict==3)f.current.native.airborne=true;
        if(conflict==4)f.current.native.rail_family=true;
        if(conflict==5)f.current.stance_authoritative=false;
        if(conflict==6)f.current.physical.native_support=false;
        if(conflict==7)f.current.ordinary_forward=false;
        if(conflict==8)f.current.owner.animation=0;
        require(!f.start() && !f.port.requests,"ground admission preserves contextual priorities and authenticated physical owner");
    }
    for(unsigned interruption=0;interruption<8;++interruption) {
        Fixture f;require(f.start(),"cancellation fixture admitted");f.advance(16,0);
        if(interruption==0)f.current.enabled=false;
        if(interruption==1)f.current.gameplay=false;
        if(interruption==2)++f.current.owner.generation;
        if(interruption==3)f.current.native.airborne=true;
        if(interruption==4)f.current.native.rail_family=true;
        if(interruption==5)f.current.competing_action=true;
        if(interruption==6)f.current.native.flip.state=0;
        if(interruption==7)f.now+=InputTiming::native_sample_lease_ms+1;
        f.poll();f.poll();f.transaction.cancel(StanceStop::off,f.now,f.port);
        require(f.port.cancels==1 && f.transaction.phase()==StanceTransactionPhase::cancelled && !f.transaction.owns_input(),
                "OFF/menu/owner/air/grind/action/bail/stale interrupts once and releases input");
    }
    {Fixture f;require(f.start(),"early publication fixture");f.advance(16,0);f.current.stance=f.transaction.plan().target;f.advance(16,1);
     require(f.transaction.stop_reason()==StanceStop::premature_publication && !f.port.releases,"a stance publication without native commit never completes");}
    {Fixture f;require(f.start(),"unadvanced commit fixture");f.advance(16,0,true,true);
     require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence,"commit before positive native advancement is rejected");}
    {Fixture f;require(f.start(),"exit without commit fixture");f.advance(16,0);f.advance(16,1,true,false,true);
     require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence,"animation exit is not stance commitment");}
    for(unsigned mismatch=0;mismatch<5;++mismatch) {
        Fixture f;require(f.start(),"native identity fixture");f.advance(16,0);f.sample(16,1,true,true);
        if(mismatch==0)++f.port.observation.serial;
        if(mismatch==1)++f.port.observation.owner.core;
        if(mismatch==2)++f.port.observation.actor;
        if(mismatch==3)f.port.observation.source_snapshot=f.transaction.plan().target;
        if(mismatch==4)f.port.observation.committed_stance=f.transaction.plan().source;
        f.poll();require(f.port.cancels==1 && !f.port.releases,"foreign or mismatched native receipt cannot commit");
    }
    for(unsigned missing=0;missing<4;++missing) {
        Fixture f;f.reach_exit();
        if(missing==0)f.pose(f.transaction.plan().source.leading());
        if(missing==1)f.current.verified_consumers&=~stance_nollie;
        if(missing==2)f.current.interpretation=f.transaction.plan().source;
        if(missing==3)f.current.stance_authoritative=false;
        f.advance(16,3,false);
        require(f.transaction.stop_reason()==StanceStop::publication_mismatch && !f.port.releases,
                "physical target, authoritative stance and all downstream consumers are independently required");
    }
    {Fixture f;f.current.physical.board_axis={0,0,-1};std::swap(f.current.physical.nose,f.current.physical.tail);
     require(f.start(),"board-local axis polarity does not define world-travel riding lead");}
    {Fixture f;f.reach_exit();std::swap(f.current.physical.nose,f.current.physical.tail);
     f.current.physical.board_axis={0,0,-1};f.advance(16,3,false);
     require(f.port.cancels==1 && !f.port.releases && !f.transaction.owns_input(),
             "a physical board half-turn cannot complete a forward stance toggle");}
    {Fixture f;f.current.physical.board_reference_known=false;
     const auto source=f.current.physical;f.current.physical.board_axis={0,0,-1};
     require(f.current.physical.same_board_direction(source) &&
             !f.current.physical.same_riding_footprint(source),
             "legacy axis convention preserves named direction without inventing a measured footprint");}
    for(unsigned fault=0;fault<6;++fault) {
        Fixture f;f.current.physical.nose_tail_known=false;f.current.physical.nose=f.current.physical.tail={};
        f.current.physical.board_reference_known=true;f.reach_exit();
        if(fault==1)f.current.physical.board_axis={0,0,-1};
        if(fault==2)f.current.physical.board_reference_known=false;
        if(fault==3)f.current.physical.hips_axis_z={};
        if(fault==4)f.current.physical.board_up={0,-1,0};
        if(fault==5)f.current.physical.board_up={};
        for(unsigned i=0;i<8 && f.transaction.owns_input();++i)f.advance(16,3,false);
        require(fault==0 ? f.transaction.phase()==StanceTransactionPhase::completed :
                f.port.cancels==1 && !f.port.releases,
                "a fixed physical board reference checks direction without fabricated nose/tail or anatomical forward");
    }
    for(unsigned degenerate=0;degenerate<3;++degenerate) {
        Fixture f;
        if(degenerate==0)f.current.physical.nose=f.current.physical.tail;
        if(degenerate==1)f.current.physical.board_axis={};
        if(degenerate==2)f.current.physical.hips_axis_z={};
        require(!f.start() && !f.port.requests,"unknown physical directions cannot establish stance support");
    }
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u}) {
        Fixture f(preferred,relative);f.current.physical.board_reference_known=true;
        f.reach_exit(1000/hz);f.current.physical.board_up={0,-1,0};f.advance(1000/hz,3,false);
        require(f.transaction.stop_reason()==StanceStop::board_direction_changed && !f.port.releases,
                "unchanged heading and correct target feet cannot hide an inverted physical board");
    }
    {
        Fixture f;f.current.physical.board_reference_known=true;require(f.start(),"board roll commitment fixture");
        f.advance(16,0);f.advance(16,1);f.pose(f.transaction.plan().target.leading());f.sample(16,2,true,true);
        f.port.observation.committed_physical->board_up={0,-1,0};f.poll();
        require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence && !f.port.releases,
                "a later upright board cannot repair an inverted commitment-boundary witness");
    }
    // A correct lead and support label cannot hide feet above/below the
    // measured deck-relative source range, including at the actual commit.
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<5;++fault) {
        Fixture f(preferred,relative);f.current.physical.board_reference_known=true;
        const auto dt=1000/hz;
        require(f.start(),"physical height fixture admits source");
        f.advance(dt,0);f.advance(dt,1);f.pose(f.transaction.plan().target.leading());
        f.current.stance=f.current.interpretation=f.transaction.plan().target;
        f.sample(dt,2,true,true);
        if(fault==0)f.port.observation.committed_physical->left_foot[1]+=1.f;
        if(fault==1)f.port.observation.committed_physical->right_foot[1]-=1.f;
        if(fault==2)f.current.physical.left_foot[1]+=1.f;
        // Translation of board and feet together is not a support change.
        if(fault==3)for(auto* pose:{&f.current.physical,&*f.port.observation.committed_physical}) {
            pose->board_center[1]+=3.f;pose->left_foot[1]+=3.f;pose->right_foot[1]+=3.f;
        }
        f.poll();
        if(fault<3)require(f.port.cancels==1 && !f.port.releases,"bad endpoint height cannot commit");
        else {
            f.advance(dt,3,true,false,true);
            if(fault==4)f.current.physical.right_foot[1]+=1.f;
            for(unsigned i=0;i<30 && f.transaction.owns_input();++i)f.advance(dt,3,false);
            require(fault==3 ? f.transaction.phase()==StanceTransactionPhase::completed :
                    f.port.cancels==1 && !f.port.releases,
                    "fresh persistence retains measured riding height while allowing common world translation");
        }
    }
    // S28 retained board/travel and correct ankle order while the native rig
    // motion target turned. Check the original source, including the exact
    // commitment witness; a later corrected pose cannot repair that event.
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<5;++fault) {
        Fixture f(preferred,relative);const auto dt=1000/hz;
        f.current.physical.motion_target_known=true;f.current.physical.motion_target_axis={0,0,1};
        require(f.start(),"motion target fixture admits original source");
        f.advance(dt,0);f.advance(dt,1);
        f.pose(f.transaction.plan().target.leading());f.current.stance=f.current.interpretation=f.transaction.plan().target;
        f.sample(dt,2,true,true);
        if(fault==0)f.current.physical.motion_target_axis={1,0,0};
        if(fault==1)f.current.physical.motion_target_axis={0,0,-1};
        if(fault==2)f.current.physical.motion_target_known=false;
        if(fault==3)f.port.observation.committed_physical->motion_target_axis={0,0,-1};
        f.poll();
        if(fault<4)require(f.port.cancels==1 && !f.port.releases,
            "turned or missing motion target refuses commitment despite unchanged board and travel");
        else {
            f.advance(dt,3,true,false,true);f.current.physical.motion_target_axis={0,0,-1};
            f.advance(dt,3,false);
            require(f.port.cancels==1 && !f.port.releases,"retained destination cannot rotate its motion target");
        }
    }
    // A positive direction dot product alone can accept a severe slowdown,
    // acceleration or sideways turn. Keep momentum and both fixed board axes
    // coherent during the owned transition and its persistence interval.
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<7;++fault) {
        Fixture f(preferred,relative);f.current.physical.board_reference_known=true;
        f.reach_exit(1000/hz);
        if(fault==0)f.current.physical.travel_velocity={0,0,.5f};
        if(fault==1)f.current.physical.travel_velocity={0,0,8};
        if(fault==2)f.current.physical.travel_velocity={3,0,2.6457513f};
        if(fault==3)f.current.physical.board_axis={.75f,0,.6614378f};
        if(fault==4)f.current.physical.board_up={.75f,.6614378f,0};
        if(fault==5){f.current.physical.nose={.3f,0,.2645751f};f.current.physical.tail={-.3f,0,-.2645751f};}
        if(fault==6)f.current.physical.travel_velocity={.2f,0,3.95f};
        for(unsigned i=0;i<30 && f.transaction.owns_input();++i)f.advance(1000/hz,3,false);
        require(fault==6 ? f.transaction.phase()==StanceTransactionPhase::completed :
                f.port.cancels==1 && !f.port.releases,
                "small travel variation is allowed; a large speed, travel or physical board change cannot complete");
    }
    for(unsigned fault=0;fault<3;++fault) {
        Fixture f;f.current.physical.board_reference_known=true;require(f.start(),"commit momentum fixture");
        f.advance(16,1);f.pose(f.transaction.plan().target.leading());f.sample(16,2,true,true);
        auto& witness=*f.port.observation.committed_physical;
        if(fault==0)witness.travel_velocity={0,0,.5f};
        if(fault==1)witness.travel_velocity={0,0,8};
        if(fault==2)witness.board_up={.75f,.6614378f,0};
        f.poll();require(f.transaction.stop_reason()==StanceStop::invalid_native_evidence && !f.port.releases,
            "a coherent later poll cannot repair incoherent physical evidence at the commit boundary");
    }
    for(const unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<3;++fault) {
        Fixture f;f.reach_exit(1000/hz);
        if(fault==0)f.current.push_frame.reset();
        if(fault==1)f.current.push_frame->push_axis={0,0,-1};
        if(fault==2)f.current.push_frame->push_axis={1,0,0};
        f.advance(1000/hz,3,false);
        require(f.transaction.stop_reason()==StanceStop::publication_mismatch && !f.port.releases,
                "missing, reversed or sideways native push inputs cannot complete a physical stance change");
    }
    {Fixture f;require(f.start(),"support loss fixture");f.current.physical.native_support=false;f.advance(16,0);
     require(f.transaction.stop_reason()==StanceStop::support_lost,"support loss cancels without fabricating actor completion");}
    {Fixture f;require(f.start(),"travel reversal fixture");f.current.physical.travel_velocity={0,0,-4};f.advance(16,0);
     require(f.transaction.stop_reason()==StanceStop::support_lost,"world travel reversal cannot masquerade as the requested toggle");}
    {Fixture f;f.reach_exit();f.port.cleanup=StanceCleanup::pending;
     for(unsigned i=0;i<10 && f.transaction.owns_input();++i)f.advance(16,3,false);
     require(f.transaction.phase()==StanceTransactionPhase::cleanup && !f.transaction.owns_input() && f.port.releases==1,
             "native exit does not declare clean completion while override restoration is pending");
     const auto polls=f.port.cleanup_polls;f.poll();require(f.port.cleanup_polls==polls,"duplicate cleanup poll does not repeat work");
     f.port.cleanup=StanceCleanup::restored;++f.now;f.poll();
     require(f.transaction.phase()==StanceTransactionPhase::completed,"verified restoration closes completion");}
    // Cleanup owns the original coordinator clock. A delayed adapter must not
    // start a new interval, including escalation after an action cancellation.
    for(const auto preferred:{PreferredRidingStance::regular,PreferredRidingStance::goofy})
    for(const auto relative:{RelativeRidingStance::natural,RelativeRidingStance::switch_stance})
    for(const auto dt:{8u,16u,33u})
    for(const auto reason:{StanceStop::off,StanceStop::menu,StanceStop::owner_changed}) {
        Fixture f(preferred,relative);
        require(f.start(),"original cancellation clock fixture");
        f.port.cleanup=StanceCleanup::pending;
        const auto requested=f.now;
        f.port.native_now=f.now+dt;
        f.transaction.cancel(StanceStop::manual_or_action,f.now,f.port);
        require(f.port.cancel_requested_at==requested && f.port.native_cleanup_started_at==requested,
                "first cancellation supplies its clock despite delayed adapter entry");
        f.now+=dt;f.port.native_now=f.now+dt;
        f.transaction.restore(reason,f.now,f.port);
        require(f.port.cancels==2 && f.port.cancel_requested_at==requested &&
                f.port.native_cleanup_started_at==requested &&
                f.transaction.phase()==StanceTransactionPhase::cleanup && f.transaction.stop_reason()==reason,
                "OFF escalation retains the original action cleanup clock");
        f.now+=dt;f.transaction.restore(reason,f.now,f.port);
        require(f.port.cancels==2,"duplicate OFF cannot refresh cancellation time");
        f.now=requested+f.port.capabilities.cleanup_limit_ms+1;f.port.native_now=f.now+dt;f.poll();
        require(f.transaction.phase()==StanceTransactionPhase::faulted && f.port.cancels==3 &&
                f.port.cancel_requested_at==requested && f.port.native_cleanup_started_at==requested,
                "cleanup expires from the same first clock despite escalation and adapter delay");

        Fixture retained(preferred,relative);retained.reach_exit(dt);
        retained.port.cleanup=StanceCleanup::owned_pose_retained;
        for(unsigned step=0;step<16 && retained.transaction.owns_input();++step)
            retained.advance(dt,3,false);
        require(retained.transaction.retains_pose(),"delayed retained restoration clock fixture");
        retained.port.cleanup=StanceCleanup::pending;
        const auto withdrawn=retained.now;
        retained.port.native_now=withdrawn+dt;
        retained.transaction.restore(reason,withdrawn,retained.port);
        require(retained.port.cancels==1 && retained.port.cancel_requested_at==withdrawn &&
                retained.port.native_cleanup_started_at==withdrawn,
                "completed pose restoration supplies its original withdrawal clock");
        retained.now+=dt;retained.transaction.restore(reason,retained.now,retained.port);
        require(retained.port.cancels==1,"completed pose withdrawal keeps one cleanup request");

        Fixture active(preferred,relative);require(active.start(),"active OFF clock fixture");
        active.port.cleanup=StanceCleanup::pending;active.port.native_now=active.now+dt;
        active.transaction.restore(reason,active.now,active.port);
        require(active.port.cancel_requested_at==active.now && active.port.native_cleanup_started_at==active.now,
                "active restoration delegates the original clock to cancellation");
    }
    {Fixture f;require(f.start(),"bounded cleanup fixture");f.port.cleanup=StanceCleanup::pending;
     const auto requested=f.now;
     f.transaction.cancel(StanceStop::off,f.now,f.port);f.now+=201;f.poll();
     require(f.port.cancels==2 && f.port.cancel_requested_at==requested,
             "coordinator timeout delivers original cleanup time even without worker callbacks");
     f.poll();require(f.port.cancels==2,"faulted cleanup cannot repeatedly enqueue expiration");
     require(f.transaction.phase()==StanceTransactionPhase::faulted && f.transaction.busy() && !f.transaction.owns_input(),
             "cleanup timeout blocks reuse and releases input without inventing restoration");}
    {Fixture f;require(f.start(),"request deadline fixture");
     for(unsigned i=0;i<40 && f.transaction.owns_input();++i)f.advance(16,0,false);
     require(f.transaction.stop_reason()==StanceStop::expired && f.port.requests==1,"waiting cannot renew original RT deadline");}
    for(unsigned phase=0;phase<4;++phase) {
        Fixture f;require(f.start(),"OFF lifecycle fixture");
        if(phase>=1){f.advance(16,0);f.advance(16,1);}
        if(phase>=2){f.current.stance=f.current.interpretation=f.transaction.plan().target;
            f.pose(f.transaction.plan().target.leading());f.advance(16,2,true,true);}
        if(phase>=3){f.pose(f.transaction.plan().target.leading());f.advance(16,3,true,false,true);}
        const auto stance=f.current.stance;f.port.cleanup=StanceCleanup::native_owner_released;
        f.transaction.cancel(StanceStop::off,f.now,f.port);
        require(f.port.cancels==1 && !f.port.releases && f.current.stance==stance &&
                f.transaction.phase()==StanceTransactionPhase::cancelled,
                "OFF releases each lifecycle phase without restoring stale source stance bits");
    }
    return checks;
}
}
