#pragma once
#include "Extension/ArcadeMode/arcade_stance_physics.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <vector>

namespace dingosdk::arcade_mode::stance_physics_test {
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool value,const char* message) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}
    };
    namespace s=game::build::v20260929::skater_state;
    namespace b=game::build::v20260929::skater_body;
    constexpr std::uintptr_t base=0x140000000,core=0x100000,rig=0x200000;
    constexpr std::uintptr_t rp=0x300000,rb=0x400000,bh=0x500000,bp=0x600000,bb=0x700000;
    std::map<std::uintptr_t,std::vector<unsigned char>> memory;
    const auto put=[&](std::uintptr_t at,const auto& value) {
        std::vector<unsigned char> bytes(sizeof(value));std::memcpy(bytes.data(),&value,sizeof(value));memory[at]=bytes;
    };
    put(rig+s::rig_physics_offset,rp);put(rp,base+s::rig_physics_vtable);
    put(rp+s::physics_bodies_offset,rb);put(rb,s::rig_body_count);
    put(core+s::board_holder_offset,bh);put(bh+s::board_physics_offset,bp);
    put(bp,base+s::board_physics_vtable);put(bp+s::physics_bodies_offset,bb);put(bb,s::board_body_count);
    const auto matrix=[](float x,float z) {NativeRidingPose::Transform t{};t[0]=t[5]=t[10]=t[15]=1;t[12]=x;t[14]=z;return t;};
    const auto pose=[&](std::uintptr_t pool,std::uintptr_t owner,unsigned index,const auto& transform) {
        put(pool+index*s::physics_body_size+s::body_owner_offset,owner);
        put(pool+index*s::physics_body_size+b::body_transform_offset,transform);
    };
    pose(rb,rp,16,matrix(-.1f,.3f));pose(rb,rp,20,matrix(.1f,-.3f));
    pose(rb,rp,23,matrix(0,0));pose(bb,bp,8,matrix(0,0));
    put(bb+s::body_owner_offset,bp);put(bb+s::body_velocity_offset,std::array<float,3>{0,0,4});
    const auto original=memory;
    std::uintptr_t unavailable{},changed{};std::map<std::uintptr_t,unsigned> reads;
    const auto read=[&](std::uintptr_t at,auto& value) {
        ++reads[at];const auto found=memory.find(at);
        if(at==unavailable || found==memory.end() || found->second.size()!=sizeof(value))return false;
        std::memcpy(&value,found->second.data(),sizeof(value));
        if(at==changed && reads[at]>1)reinterpret_cast<unsigned char*>(&value)[0]^=1;
        return true;
    };
    auto result=read_native_riding_pose(read,base,core,rig);
    check(result && result->board_physics==bp && result->rig_physics==rp,"physical pools preserve native ownership");
    check(result->left_foot[14]==.3f && result->right_foot[14]==-.3f && result->travel_velocity[2]==4,
          "anatomical feet, board reference8 and motion-root travel remain distinct");
    check(!reads.contains(bb+b::body_transform_offset),"motion-root orientation never substitutes for board reference8");
    for(const auto& [at,bytes]:original) {
        (void)bytes;unavailable=at;reads.clear();
        check(!read_native_riding_pose(read,base,core,rig),"incomplete native body observation is unavailable");
    }
    unavailable=0;
    reads.clear();(void)read_native_riding_pose(read,base,core,rig);const auto stable_reads=reads;
    for(const auto& [at,count]:stable_reads)if(count>1) {
        changed=at;reads.clear();
        check(!read_native_riding_pose(read,base,core,rig),"owner/pool/count change during native read is refused");
    }
    changed=0;
    for(unsigned fault=0;fault<8;++fault) {
        memory=original;auto transform=matrix(0,0);
        if(fault==0)transform[0]=0;
        if(fault==1)transform[1]=1;
        if(fault==2)transform[12]=std::numeric_limits<float>::quiet_NaN();
        if(fault<3)put(rb+16*s::physics_body_size+b::body_transform_offset,transform);
        if(fault==3)put(bb+s::body_velocity_offset,std::array<float,3>{0,0,std::numeric_limits<float>::infinity()});
        if(fault==4)put(rb,std::uint32_t{24});
        if(fault==5)put(bp,base+s::rig_physics_vtable);
        if(fault==6)put(rb+20*s::physics_body_size+s::body_owner_offset,bp);
        if(fault==7)put(bb+8*s::physics_body_size+s::body_owner_offset,rp);
        check(!read_native_riding_pose(read,base,core,rig),"malformed transforms and foreign physical bodies are refused");
    }
    memory=original;reads.clear();result=read_native_riding_pose(read,base,core,rig);
    check(result && !result->world_motion_target,"missing rig target does not replace or invalidate physical pose");
    namespace source=game::build::v20260929::client_source_spawn;
    const auto target_at=rig+source::rig_world_motion_target;
    auto target=matrix(3,7);target[0]=target[10]=-1;
    put(target_at,target);reads.clear();result=read_native_riding_pose(read,base,core,rig);
    check(result && result->world_motion_target==target && result->hips[10]==1 &&
          result->board_reference[10]==1,"native target preserves its own coordinate frame independently of body and board");
    for(unsigned fault=0;fault<5;++fault) {
        auto invalid=target;unavailable=changed=0;reads.clear();
        if(fault==0)unavailable=target_at;
        if(fault==1)changed=target_at;
        if(fault==2)invalid[12]=std::numeric_limits<float>::quiet_NaN();
        if(fault==3)invalid[0]=0;
        if(fault==4)invalid[1]=1;
        put(target_at,invalid);const auto observed=read_native_riding_pose(read,base,core,rig);
        check(observed && !observed->world_motion_target,"unreadable, changing or malformed target remains unavailable");
    }
    unavailable=changed=0;memory=original;put(target_at,target);reads.clear();
    result=read_native_riding_pose(read,base,core,rig);
    const NativeInputOwner owner{base,0x800000,core,0x900000,rig};
    const auto context=[](std::uint64_t at,std::uint64_t step) {
        InputNativeContext n{true,true,{1,1,1},step,at};n.flip={true,-1,0xa00000,100,0,0,step};return n;
    };
    for(unsigned interval:{8u,17u,33u}) for(unsigned mode:{0u,1u}) {
        const NativeRidingPublication publication{0xb00000,false,false,true,false};
        StancePhysicsSource source;auto n=context(100,1);n.flip.mode=mode;source.publish(owner,n,result,publication);
        check(source.publication(owner,n,100)->matches(false,false,false,false),"native publication keeps the original physics step");
        check(source.current(owner,n,100)!=nullptr,"physics source accepts the original input step");
        check(source.current(owner,n,100)->world_motion_target==target,"native rig target stays on the original physics source clock");
        auto duplicate=*result;duplicate.left_foot[14]=9;source.publish(owner,n,duplicate,NativeRidingPublication{0xc00000,true,true,false,false});
        check(source.publication(owner,n,100)->packet==publication.packet,"duplicate poll cannot replace original publication");
        check(source.current(owner,n,100)->left_foot[14]==.3f,"duplicate publication cannot replace original-step physical evidence");
        check(!source.current(owner,n,100+InputTiming::native_sample_lease_ms+1),"input polls cannot renew a physics source lease");
        auto next=context(100+interval,2);next.flip.mode=mode;
        check(!source.current(owner,next,next.sampled_at),"a later input frame cannot borrow an earlier body pose");
        source.publish(owner,next,result);check(source.current(owner,next,next.sampled_at)!=nullptr,"30/60/120Hz source uses the original physics serial");
        for(unsigned fault=0;fault<9;++fault) {
            StancePhysicsSource selected;selected.publish(owner,next,result);auto other=next;auto other_owner=owner;
            if(fault==0)++other_owner.entity;
            if(fault==1)++other_owner.core;
            if(fault==2)++other_owner.rig;
            if(fault==3)++other.generations.owner;
            if(fault==4)++other.generations.contact;
            if(fault==5)++other.generations.action;
            if(fault==6)++other.physics_step;
            if(fault==7)++other.sampled_at;
            if(fault==8)other.valid=false;
            check(!selected.current(other_owner,other,next.sampled_at),"body source cannot rebind to different input/owner identity");
        }
        for(unsigned fault=0;fault<7;++fault) {
            StancePhysicsSource selected;selected.publish(owner,next,result);auto other=context(100+2*interval,3);
            if(fault==0)other.airborne=true;
            if(fault==1)other.rail_family=true;
            if(fault==2)other.flip.state=602;
            if(fault==3)other.flip.mode=2;
            if(fault==4)other.flip.valid=false;
            if(fault==5)other.valid=false;
            selected.publish(owner,other,fault==6?std::nullopt:result);
            check(!selected.current(owner,next,next.sampled_at),"unreadable or competing native context revokes the prior source");
        }
        check(!source.publication(owner,n,100+InputTiming::native_sample_lease_ms+1),"publication cannot outlive the physics source lease");
        source.clear();check(!source.publication(owner,next,next.sampled_at),"OFF clears publication with physical evidence");
        check(!source.current(owner,next,next.sampled_at),"OFF/menu cancellation clears physical observation");
    }
    // Persistent stance ownership uses the existing physics clock even when
    // an action makes ground support unavailable. It cannot renew from polls.
    for(unsigned interval:{8u,17u,33u}) {
        StancePhysicsSource source;
        auto ground=context(100,1);source.publish(owner,ground,result);
        auto action=context(100+interval,2);action.airborne=true;action.flip.state=200;
        source.publish(owner,action,result);
        check(source.owner_observation(owner,1,action.sampled_at)==action,
              "native flight retains original owner and clock without ground authority");
        check(!source.current(owner,action,action.sampled_at) &&
              !source.publication(owner,action,action.sampled_at) &&
              !source.board_contact(owner,action,action.sampled_at),
              "action owner receipt cannot stand in for ground pose, publication or contact");
        for(unsigned poll=0;poll<200;++poll)
            check(source.owner_observation(owner,1,action.sampled_at)==action,
                  "duplicate consumer polls keep the original physics timestamp");
        check(!source.owner_observation(owner,1,action.sampled_at+InputTiming::native_sample_lease_ms+1),
              "native owner observation expires without an original successor");
        check(!source.owner_observation(owner,2,action.sampled_at),
              "new owner generation cannot borrow a retained stance clock");
        auto changed_owner=owner;++changed_owner.context;
        check(!source.owner_observation(changed_owner,1,action.sampled_at),
              "changed local context cannot borrow a retained stance clock");
        auto landing=context(100+2*interval,3);
        check(source.publish_owner(owner,landing),"original landing refreshes owner receipt");
        source.publish(owner,landing,result);
        check(source.current(owner,landing,landing.sampled_at)!=nullptr,
              "same original landing callback can add its separately measured ground pose");
        {
            StancePhysicsSource catch_up;catch_up.publish(owner,landing,result);
            auto next=landing;++next.physics_step;next.flip.step=next.physics_step;
            check(catch_up.publish_owner(owner,next),
                  "new original physics step may share the prior millisecond");
            check(catch_up.owner_observation(owner,1,next.sampled_at)==next &&
                  !catch_up.current(owner,landing,landing.sampled_at) && !catch_up.current(owner,next,next.sampled_at),
                  "same-millisecond successor preserves ownership without borrowing the prior pose");
            const NativeRidingPublication publication{0xb00000,false,false,true,false};
            catch_up.publish(owner,next,result,publication);
            check(catch_up.current(owner,next,next.sampled_at) &&
                  catch_up.owner_board(owner,next,next.sampled_at)==result->board_physics &&
                  catch_up.publication(owner,next,next.sampled_at) &&
                  catch_up.publication(owner,next,next.sampled_at)->packet==publication.packet,
                  "same-millisecond successor retains its own complete pose and publication");
            check(catch_up.publish_owner(owner,next) &&
                  catch_up.current(owner,next,next.sampled_at),
                  "exact duplicate retains the same-millisecond successor cache");
        }
        for(unsigned fault=0;fault<8;++fault) {
            StancePhysicsSource rejected;rejected.publish(owner,landing,result);
            auto bad=landing;
            if(fault==0)--bad.physics_step;
            if(fault==1)--bad.sampled_at;
            if(fault==2)++bad.sampled_at;
            if(fault==3){++bad.physics_step;--bad.sampled_at;}
            if(fault==4)bad.generations.owner=0;
            if(fault==5)bad.required=false;
            if(fault==6)bad.valid=false;
            if(fault==7)++bad.generations.action;
            check(!rejected.publish_owner(owner,bad),"invalid original owner clock refuses publication");
            check(!rejected.owner_observation(owner,1,landing.sampled_at) &&
                  !rejected.current(owner,landing,landing.sampled_at),
                  "invalid clock withdraws both retained ownership and ground evidence");
        }
        ++landing.physics_step;landing.sampled_at+=interval;++landing.generations.owner;
        source.publish_owner(changed_owner,landing);
        check(!source.owner_observation(owner,1,landing.sampled_at) &&
              source.owner_observation(changed_owner,2,landing.sampled_at)==landing,
              "fresh owner publication never extends the prior owner's transaction");
        source.clear();
        check(!source.owner_observation(changed_owner,2,landing.sampled_at),
              "OFF clears owner clock independently of ground state");
    }
    // Actual native board contacts retain their own source clock. They are
    // observation inputs, not a substitute for physical stance/support proof.
    for(unsigned hz:{30u,60u,120u}) {
        const float seconds=1.f/static_cast<float>(hz);
        const NoBailSkater skater{owner.base,owner.entity,owner.core,owner.context,owner.rig};
        auto n=context(100,1);
        native_contacts::Snapshot contact;
        contact.owner=skater;contact.source=native_contacts::Source::board;
        contact.serial=contact.source_serial=7;contact.sampled_at=90;contact.physics_thread=11;
        contact.seconds=seconds;contact.state=contact.state_after=100;
        contact.valid=contact.after_valid=true;contact.count=1;
        contact.contacts[0].identity_valid=contact.contacts[0].static_body=contact.contacts[0].categories_known=true;
        contact.contacts[0].bone=1;contact.contacts[0].shape={0x100000,3,5};
        contact.contacts[0].normal={0,1,0};
        const auto observed=observe_stance_board_contact(contact,skater,n,seconds,11);
        check(observed && observed->source_serial==7 && observed->sampled_at==90 &&
              observed->observed_step==1 && observed->contact==contact.contacts[0],
              "board contact keeps exact native record, original source clock and borrowing physics step");
        for(unsigned fault=0;fault<26;++fault) {
            auto bad=contact;auto input=n;auto thread=11u;float dt=seconds;
            if(fault==0)bad.valid=false;
            if(fault==1)bad.after_valid=false;
            if(fault==2)++bad.owner.entity;
            if(fault==3)bad.source=native_contacts::Source::rig;
            if(fault==4)bad.serial=0;
            if(fault==5)bad.source_serial=0;
            if(fault==6)thread=12;
            if(fault==7)bad.state_after=200;
            if(fault==8)bad.sampled_at=101;
            if(fault==9){input.sampled_at=200;bad.sampled_at=1;}
            if(fault==10)dt=std::numeric_limits<float>::quiet_NaN();
            if(fault==11)dt=0;
            if(fault==12)bad.seconds=seconds/2;
            if(fault==13)bad.count=0;
            if(fault==14)bad.count=65;
            if(fault==15)bad.contacts[0].bone=4;
            if(fault==16)bad.contacts[0].identity_valid=false;
            if(fault==17)bad.contacts[0].static_body=false;
            if(fault==18)bad.contacts[0].categories_known=false;
            if(fault>=19 && fault<=22)bad.contacts[0].kind=std::array<unsigned,4>{4,5,8,11}[fault-19];
            if(fault==23)input.airborne=true;
            if(fault==24)input.rail_family=true;
            if(fault==25)input.flip.object=0;
            check(!observe_stance_board_contact(bad,skater,input,dt,thread),
                  "foreign, stale, cross-worker, different-step clock and non-riding contacts stay unavailable");
        }
        StanceContactPhysicsSource original_step{skater,n.physics_step,n.sampled_at,n.flip.state,11,seconds};
        check(observe_stance_board_contact(contact,original_step)==observed,
              "OFF physics observer uses the same contact qualification without fabricating an input frame");
        for(unsigned fault=0;fault<7;++fault) {
            auto bad=original_step;
            if(fault==0)bad.step=0;
            if(fault==1)bad.state=200;
            if(fault==2)bad.thread=0;
            if(fault==3)++bad.owner.core;
            if(fault==4)bad.sampled_at=contact.sampled_at-1;
            if(fault==5)bad.sampled_at=contact.sampled_at+InputTiming::native_sample_lease_ms+1;
            if(fault==6)bad.seconds=seconds/2;
            check(!observe_stance_board_contact(contact,bad),"original contact join rejects missing, stale and foreign physics identity");
        }
        StancePhysicsSource source;source.publish(owner,n,result,{},observed);
        check(source.board_contact(owner,n,100)==observed,"physics cache retains qualified board contact");
        auto replacement=*observed;replacement.contact_serial=8;
        source.publish(owner,n,result,{},replacement);
        check(source.board_contact(owner,n,100)==observed,"duplicate physics publication cannot replace contact evidence");
        check(!source.board_contact(owner,n,90+InputTiming::native_sample_lease_ms+1),
              "newer input physics lease cannot extend the original contact lease");
        auto next=context(101,2);source.publish(owner,next,result,{},observed);
        check(!source.board_contact(owner,next,101),"earlier borrowing step cannot be attached to a later physical frame");
        replacement.observed_step=3;++replacement.owner.core;
        source.publish(owner,context(102,3),result,{},replacement);
        check(!source.board_contact(owner,context(102,3),102),"foreign contact owner cannot be retained with physical pose");
        source.clear();check(!source.board_contact(owner,n,100),"OFF releases retained board evidence");
    }
    return checks;
}
}
