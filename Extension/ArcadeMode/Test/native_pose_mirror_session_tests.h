#pragma once
#include "Extension/Skater/native_pose_mirror_session.h"
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace dingosdk::arcade_mode::native_pose_mirror_session_test {
inline unsigned run() {
    using namespace native_animation_jobs;
    unsigned checks{};
    const auto check=[&](bool value,const char* why) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL native pose ownership: %s\n",why);std::exit(1);}
    };
    const NoBailSkater owner{0x10000,0x20000,0x30000,0x40000,0x50000};
    const auto make_job=[&](std::uint64_t serial) {
        Job job;job.owner=owner;job.serial=serial;job.level_epoch=1;job.native.view=0x60000;return job;
    };
    const auto commitment=[&](std::uint64_t serial,bool source) {
        NativeStateFlowMirrorReceipt result;result.serial=serial;
        result.before={0x70000,0x80000,0x90000,0xa0000,0,0xb0000,0x60000,{1,2,3,4},source,source,0xc0000};
        result.after=result.before;result.after.mirrored=!source;
        result.attempted=result.owner_current=result.graph_and_node_updated=true;return result;
    };
    struct Original final:Submission {
        unsigned calls{};
        bool current=true;
        NativePoseSubmissionResult finish(void*,Compose) noexcept override {++calls;return {0xd0000,false,current};}
    };
    for(const auto policy:{NativePoseParentPolicy::convert,NativePoseParentPolicy::inherit})
    for(unsigned hz:{30u,60u,120u})for(bool source:{false,true}) {
        MirrorPoseSession session;
        auto commit=commitment(1,source);auto job=make_job(1);
        check(session.adopt(job,commit,1,1000,1000,policy),"verified native mirror commit acquires exact pose owner");
        check(session.parent_policy()==policy,"pose lease retains its explicit parent-frame policy");
        check(!session.adopt(job,commit,1,1000,1000),"one request cannot reacquire an active pose owner");
        unsigned reflected{};
        for(unsigned step=1;step<=hz;++step) {
            job.serial=step;const auto now=1000+1000*step/hz;
            check(session.renew(job,step+1,now,now),"fresh original physics renews the short pose lease");
            check(session.renew(job,step+1,now,now),"duplicate poll does not change the source token");
            auto graph=commit.after;graph.context+=step*8;
            check(session.observe_graph(job,graph,now),"each job independently authenticates its graph and child");
            Original original;
            const auto receipt=session.submit(job,original,now,[&](Submission& output) {
                ++reflected;NativePoseLiveReflectionResult result;result.submission=output.finish();
                result.submission.composed=true;result.prepared=result.mirrored=result.retired=true;
                result.parent_policy=policy;result.parent_converted=policy==NativePoseParentPolicy::convert;
                return result;
            });
            check(receipt.current && receipt.retired && original.calls==1,
                "persistent pose ownership submits once and retires all per-job native ownership");
            check(receipt.route==(MirrorPoseRoute::reflected),
                "desired graph mirror and actual evaluation basis choose the physical operation");
        }
        check(reflected==hz,"only independently owned native jobs retain the reflected physical configuration");
        session.withdraw();
        check(!session.active(),"withdrawal closes future composition without a native write");
        auto reverse=commitment(2,!source);job.serial+=1;
        check(session.adopt(job,reverse,hz+2,2100,2100),"opposite destination can acquire a new original request");
    }
    // S36: the next physical sample existed before the previous sample's
    // lease expired, but its graph callback arrived after that old expiry.
    // Renewal must check continuity between original samples and current age.
    for(bool source:{false,true})for(unsigned lag:{0u,53u,100u}) {
        MirrorPoseSession session;auto job=make_job(22);const auto commit=commitment(1,source);
        check(session.adopt(job,commit,4111,2735205648,2735205693),
              "captured S36 owner starts with the actual fresh physical token");
        ++job.serial;
        check(session.renew(job,4112,2735205697,2735205697+lag),
              "an overlapping original successor renews despite an older cached expiry");
        check(session.observe_graph(job,commit.after,2735205697+lag),
              "renewed sample still needs the same owned graph");
        check(!session.renew(job,4112,2735205697,2735205798) && !session.active(),
              "duplicate polling cannot extend the successor beyond its own expiry");
    }
    for(unsigned hz:{30u,60u,120u}) {
        MirrorPoseSession session;auto job=make_job(1);const auto commit=commitment(1,false);
        check(session.adopt(job,commit,1,1000,1090),"delayed callback fixture starts inside the source lease");
        for(unsigned step=1;step<=hz;++step) {
            const auto at=1000+1000*step/hz;job.serial=step+1;
            check(session.renew(job,step+1,at,at+95),"fresh overlapping samples retain a fixed physics age bound");
            check(session.observe_graph(job,commit.after,at+95),"graph identity remains independently authenticated");
        }
        check(!session.renew(job,hz+2,2101,2101) && !session.active(),
              "a gap between original observations cannot revive ownership");
    }
    for(unsigned fault=0;fault<12;++fault) {
        MirrorPoseSession session;auto job=make_job(1);auto commit=commitment(1,false);
        if(fault==0)commit.attempted=false;
        if(fault==1)commit.owner_current=false;
        if(fault==2)commit.graph_and_node_updated=false;
        if(fault==3)commit.quarantined=true;
        if(fault==4)commit.after.view+=8;
        if(fault==5)commit.after.child+=8;
        if(fault==6)commit.after.evaluation_mirrored=!commit.after.evaluation_mirrored;
        if(fault==7)commit.after.child_type=0;
        if(fault==8)job.owner.entity=0;
        if(fault==9)job.level_epoch=0;
        if(fault==10)commit.after.mirrored=commit.before.mirrored;
        check(!session.adopt(job,commit,1,1000,fault==11?1101:1000),
            "incomplete, foreign or stale commitment never acquires a persistent pose owner");
    }
    for(unsigned fault=0;fault<12;++fault) {
        MirrorPoseSession session;auto job=make_job(1);const auto commit=commitment(1,false);
        check(session.adopt(job,commit,1,1000,1000),"fault fixture has a verified initial owner");
        auto graph=commit.after;
        if(fault==0)++job.owner.entity;
        if(fault==1)++job.native.view;
        if(fault==2)++job.level_epoch;
        if(fault==3)++graph.controller;
        if(fault==4)++graph.node;
        if(fault==5)++graph.child;
        if(fault==6)++graph.child_type;
        if(fault==7)graph.mirrored=!graph.mirrored;
        if(fault<8)check(!session.observe_graph(job,graph,1000),"replacement owners and children refuse without an inferred pose convention");
        if(fault==8)check(!session.renew(job,1,1050,1050),"duplicate physics cannot publish a new timestamp");
        if(fault==9)check(!session.renew(job,2,1000,1000),"new sequence cannot manufacture elapsed physical time");
        if(fault==10)check(!session.renew(job,1,1000,1101),"duplicate polling cannot renew a stale lease");
        if(fault==11)session.withdraw();
        Original original;unsigned calls{};
        const auto receipt=session.submit(job,original,1101,[&](Submission& output) {
            ++calls;NativePoseLiveReflectionResult result;result.submission=output.finish();return result;
        });
        check(!receipt.current && receipt.route==MirrorPoseRoute::unavailable && original.calls==1 && !calls && !session.active(),
            "cancelled pose ownership forwards once without running reflection");
    }
    {
        MirrorPoseSession session;const auto job=make_job(1);const auto commit=commitment(1,false);
        check(session.adopt(job,commit,1,1000,1000),"expiry fixture acquires owner");
        check(!session.renew(job,2,1200,1200) && !session.active(),
            "a new physics sample cannot revive an expired pose owner");
    }
    {
        MirrorPoseSession session;const auto job=make_job(1);const auto commit=commitment(1,false);
        check(session.adopt(job,commit,1,1000,1000),"basis-change fixture owns the original child");
        auto changed=commit.after;changed.evaluation_mirrored=changed.mirrored;
        check(!session.observe_graph(job,changed,1000) && !session.active(),
              "a node flag change cannot prove the child's separate construction basis or physical handback");
    }
    for(unsigned fault=0;fault<6;++fault) {
        MirrorPoseSession session;const auto job=make_job(1);const auto commit=commitment(1,false);
        check(session.adopt(job,commit,1,1000,1000),"submission fixture acquires owner");
        Original original;original.current=fault!=4;
        const auto receipt=session.submit(job,original,1000,[&](Submission& output) {
            NativePoseLiveReflectionResult result;result.submission=output.finish();
            result.prepared=fault!=0;result.mirrored=fault!=1;result.parent_converted=fault!=2;
            result.submission.composed=fault!=3;result.retired=fault!=5;return result;
        });
        check(!receipt.current && !session.active() && original.calls==1,
            "failed native composition or post-return owner loss cannot retain the pose lease");
    }
    for(bool native_basis:{false,true})for(unsigned fault=0;fault<7;++fault) {
        MirrorPoseSession session;const auto job=make_job(1);auto commit=commitment(1,native_basis);
        // Original-route receipt represents the explicit verified return to
        // the unchanged construction basis, not a changed evaluation flag.
        commit.before.evaluation_mirrored=commit.after.evaluation_mirrored=false;
        check(session.adopt(job,commit,1,1000,1000),"reverse fixture starts with a verified owned configuration");
        const auto graph=commit.after;
        check(session.observe_graph(job,graph,1000),"reverse source authenticates the current evaluation basis");
        Original original;unsigned direct{},reflected{};
        const auto clip=[&](Submission& destination) {
            NativeClipPoseResult value;value.submission=destination.finish();
            value.submission.composed=fault!=1;value.submission.source_current_after_return=fault!=2;
            value.retired=fault!=3;return value;
        };
        const auto receipt=session.transition(job,original,1000,
            [&](Submission& destination){++direct;return clip(destination);},
            [&](Submission& destination) {
                ++reflected;ReflectedClipResult value;value.clip=clip(destination);
                value.source.prepared=fault!=4;value.source.mirrored=value.source.parent_converted=true;
                value.source.submission=value.clip.submission;value.source.retired=fault!=5;
                if(fault==6)value.source.submission.source_current_after_return=false;
                return value;
            });
        check(original.calls==1 && direct==(native_basis?1u:0u) && reflected==(native_basis?0u:1u),
              "the reverse clip samples exactly once from the current physical basis");
        check(receipt.current==(fault==0 || (native_basis && fault>=4)),
              "refused source or clip cannot retain native return ownership");
        const auto duplicate=session.transition(job,original,1000,
            [&](Submission& destination){++direct;return clip(destination);},
            [&](Submission& destination){++reflected;ReflectedClipResult value;value.clip=clip(destination);return value;});
        check(!duplicate.current && direct+reflected==1 && !session.active(),
              "a duplicated native job cannot sample a second return clip");
    }
    for(const auto policy:{NativePoseParentPolicy::convert,NativePoseParentPolicy::inherit}) {
        MirrorPoseSession session;const auto job=make_job(1);const auto commit=commitment(1,false);
        check(!session.adopt(job,commit,1,1000,1000,static_cast<NativePoseParentPolicy>(99)),
            "an unknown parent policy cannot acquire ownership");
        check(session.adopt(job,commit,1,1000,1000,policy),"policy mismatch fixture acquires owner");
        Original original;
        const auto receipt=session.submit(job,original,1000,[&](Submission& output) {
            NativePoseLiveReflectionResult result;result.submission=output.finish();
            result.submission.composed=result.prepared=result.mirrored=result.retired=true;
            result.parent_policy=policy==NativePoseParentPolicy::convert?
                NativePoseParentPolicy::inherit:NativePoseParentPolicy::convert;
            result.parent_converted=result.parent_policy==NativePoseParentPolicy::convert;
            return result;
        });
        check(!receipt.current && !session.active() && original.calls==1,
            "a successful operation in the wrong parent frame cannot renew the pose lease");
    }
    return checks;
}
}
