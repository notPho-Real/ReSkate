#pragma once
#include "native_actor_execution_tests.h"
#include "Engine/Game/Skater/native_pose_job.h"
#include "Extension/Skater/native_pose_mirror_session.h"
#include <set>

namespace dingosdk::arcade_mode::native_pose_job_test {
inline unsigned run() {
    using namespace native_actor_execution_test;
    namespace p=game::build::v20260929::native_pose;
    constexpr std::uintptr_t batch=0x50000000,list=0x51000000,entry=0x52000000,
        other_entry=0x53000000,model=view-p::model_view,profile=0x47000000,
        output=0x48000000,original_job=0x39000000,composed=0x46000000;
    unsigned checks{};
    const auto check=[&](bool value,const char* message) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL native job: %s\n",message);std::exit(1);}
    };
    const auto seed=[&](float delta=1.f) {
        auto m=fixture();physical_pose(m);
        m.put(batch+p::batch_entries,list);m.put(batch+p::batch_count,std::uint32_t{2});
        m.put(list,other_entry);m.put(list+sizeof(std::uintptr_t),entry);
        m.put(other_entry+p::entry_model,foreign);m.put(entry+p::entry_model,model);m.put(entry+p::entry_delta,delta);
        for(std::size_t i=0;i<p::model_jobs.size();++i) {
            m.put(base+p::model_jobs[i],p::model_job_prefixes[i]);
            m.put(base+p::submit_call_sites[i],p::submit_call_prefixes[i]);
        }
        m.put(base+p::submit,p::submit_prefix);
        m.put(profile,std::array<unsigned char,p::submit_profile_size>{});
        m.put(profile,base+p::submit_profile_type);m.put(composed,std::uint32_t{1});
        return m;
    };
    {
        auto m=seed();auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativePoseJobBinding binding;check(binding.bind(read,base),"all outer native entries authenticate");
        for(std::size_t i=0;i<p::model_jobs.size();++i)for(std::size_t j=0;j<p::model_job_prefixes[i].size();++j) {
            m.bytes[base+p::model_jobs[i]+j]^=1;
            check(!binding.bind(read,base) && !binding.accepts(base,0,base+p::submit_call_sites[0]+5),
                  "every changed outer entry invalidates the binding");
            m.bytes[base+p::model_jobs[i]+j]^=1;
        }
    }
    for(unsigned fault=0;fault<17;++fault) {
        auto m=seed();auto read=[&](auto at,auto& value){return m.read(at,value);};
        if(fault==1)m.put(batch+p::batch_count,std::uint32_t{});
        if(fault==2)m.put(batch+p::batch_count,std::uint32_t{257});
        if(fault==3)m.put(batch+p::batch_entries,list+1);
        if(fault==4)m.put(list+sizeof(std::uintptr_t),std::uintptr_t{});
        if(fault==5)m.put(other_entry+p::entry_model,model);
        if(fault==6)m.put(entry+p::entry_model,foreign);
        if(fault==7)m.put(entry+p::entry_delta,-1.f);
        if(fault==8)m.put(entry+p::entry_delta,8.01f);
        if(fault==9)m.put(entry+p::entry_delta,std::numeric_limits<float>::infinity());
        if(fault==10)m.put(entry+p::entry_delta,std::numeric_limits<float>::quiet_NaN());
        if(fault==11)m.bytes.erase(other_entry+p::entry_model);
        if(fault==12)m.put(other_entry+p::entry_model,foreign+1);
        if(fault==13)m.put(list+sizeof(std::uintptr_t),entry+1);
        if(fault==14)m.put(batch+p::batch_entries,std::uintptr_t{});
        if(fault==15)m.bytes.erase(entry+p::entry_delta);
        const auto job=read_native_pose_job(read,batch,fault==16?view+1:view);
        check(job.has_value()==(fault==0),"only a unique readable current model and finite bounded delta admit");
        if(job)check(job->index==1 && job->model==model && job->entry==entry &&
                     job->delta==1.f,"native delta follows the matched model, never array position zero");
    }
    {
        auto m=seed();std::set<std::uintptr_t> touched;
        const auto job=read_native_pose_job([&](auto at,auto& value) {
            touched.insert(at);return m.read(at,value);
        },batch,view);
        check(job.has_value(),"record actual reader accesses");
        for(auto target:touched) {
            check(!read_native_pose_job([&](auto at,auto& value) {
                return at!=target && m.read(at,value);
            },batch,view),"every unreadable ownership or timing field rejects");
        }
        for(auto target:{batch+p::batch_count,batch+p::batch_entries,list+sizeof(std::uintptr_t),
                         entry+p::entry_model,entry+p::entry_delta}) {
            unsigned reads{};
            check(!read_native_pose_job([&](auto at,auto& value) {
                if(!m.read(at,value))return false;
                if(at==target && ++reads==2)*reinterpret_cast<unsigned char*>(&value)^=1;
                return true;
            },batch,view),"changed repeated native membership refuses the job");
        }
    }
    for(unsigned route=0;route<3;++route)for(float delta:{.5f,1.f,2.f}) {
        auto m=seed(delta);auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativePoseJobBinding binding;NativePoseSubmissionBinding submission;
        check(binding.bind(read,base) && submission.bind(read,base),"native caller and job bind together");
        NativePoseJobScope* head{};
        const auto job=read_native_pose_job(read,batch,view);
        NativePoseJobScope scope(head,job,route,1);
        check(!scope.claim(read,binding,base,base+p::submit_call_sites[(route+1)%3]+5,view),
              "one native route cannot borrow another route's batch");
        {
            NativePoseJobScope nested(head,std::nullopt,route,2);
            check(!scope.current(read) && !nested.claim(read,binding,base,base+p::submit_call_sites[route]+5,view),
                  "invalid nested callback masks the enclosing owner");
        }
        check(head==&scope && scope.claim(read,binding,base,base+p::submit_call_sites[route]+5,view),
              "return from nested callback restores the exact outer scope");
        check(!scope.claim(read,binding,base,base+p::submit_call_sites[route]+5,view),
              "one model submission is claimed only once per native callback");
        Calls calls{m};BlendCalls blend{m};NativeActorExecution execution;
        check(execution.create(read,calls,base,asset,context,view),"native factory owns the controller reference");
        unsigned originals{},compositions{};std::uintptr_t submitted{};
        auto original=[&](auto o,auto b,auto j,auto d,auto v,auto f) {
            ++originals;submitted=j;
            check(o==output && b==builder && d==owner && v==view && f==profile,"all native arguments preserved");
            return o;
        };
        bool enabled=true;
        auto current=[&](){return enabled && scope.current(read);};
        {
            NativePoseContinuation continuation(read,original,current,submission,base,
                base+p::submit_call_sites[route]+5,view,NativePoseSubmissionArguments{output,builder,original_job,owner,view,profile});
            auto compose=[&](const auto& input,const auto&)->std::optional<std::uintptr_t> {
                ++compositions;
                const auto result=execution.evaluate(read,calls,evaluation,job->delta,scope.serial());
                check(result && result->advanced && result->after_tick==delta,"actor uses the exact native evaluation delta");
                return execution.blend_original(read,blend,evaluation,scope.serial(),input.job,.5f);
            };
            auto result=continuation.finish(compose);
            check(result.composed && result.source_current_after_return && submitted==composed,
                  "owned actor evaluates, blends and submits in one authenticated job");
            check(continuation.finish(compose).native_result==output && originals==1 && compositions==1,
                  "duplicate finish does not evaluate, blend or submit twice");
        }
        check(originals==1,"scope destruction does not submit a finished job again");
        execution.stop();check(execution.release_reference(read,calls),"tagless controller retires on its owning job");
    }
    for(unsigned fault=0;fault<5;++fault) {
        auto m=seed();auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"fallback binds original");
        bool current=true;unsigned originals{},compositions{};std::uintptr_t submitted{};
        const auto admitted=read_native_pose_job(read,batch,view);
        auto valid=[&]{return current && read_native_pose_job(read,batch,view)==admitted;};
        auto original=[&](auto o,auto,auto j,auto,auto,auto){++originals;submitted=j;if(fault==4)current=false;return o;};
        {
            NativePoseContinuation continuation(read,original,valid,binding,base,base+p::submit_call_sites[0]+5,view,
                NativePoseSubmissionArguments{output,builder,original_job,owner,view,profile});
            if(fault==1)current=false;
            if(fault) {
                const auto result=continuation.finish([&](const auto&,const auto&)->std::optional<std::uintptr_t> {
                    ++compositions;if(fault==2)current=false;
                    if(fault==3)m.put(entry+p::entry_delta,2.f);
                    return fault==3?std::nullopt:std::optional<std::uintptr_t>{composed};
                });
                check(result.composed==(fault==4) && !result.source_current_after_return,
                      "OFF before/during composition or owner loss after return never reports current physical completion");
            }
        }
        check(originals==1 && submitted==(fault==4?composed:original_job),"declined/cancelled callback preserves exactly one original submission");
        if(fault==1)check(!compositions,"OFF before composition never invokes native actor operations");
    }
    // Exercise the retained pose's actual unmodified handback through the real
    // submission algorithm. A fixture returning "current=true" would miss a
    // composition-only gate in the native adapter.
    for(unsigned route=0;route<3;++route)for(unsigned fault=0;fault<8;++fault) {
        auto m=seed();auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"original handback binds native entry");
        bool current=fault!=1;unsigned originals{};
        const auto admitted=read_native_pose_job(read,batch,view);
        auto valid=[&]{return current && read_native_pose_job(read,batch,view)==admitted;};
        auto original=[&](auto o,auto b,auto j,auto d,auto v,auto f) {
            ++originals;
            check(o==output && b==builder && j==original_job && d==owner && v==view && f==profile,
                  "handback preserves every original native submission argument");
            if(fault==2)current=false;
            if(fault==3)m.put(0x41000000+p::provider,foreign);
            if(fault==4)m.put(profile+sizeof(std::uintptr_t),foreign);
            if(fault==6)m.put(entry+p::entry_delta,2.f);
            return fault==5?std::uintptr_t{}:o;
        };
        if(fault==7)m.bytes.erase(original_job);
        NativePoseContinuation continuation(read,original,valid,binding,base,base+p::submit_call_sites[route]+5,view,
            NativePoseSubmissionArguments{output,builder,original_job,owner,view,profile});
        struct Adapter final:native_animation_jobs::Submission {
            decltype(continuation)& native;
            explicit Adapter(decltype(continuation)& value):native(value){}
            NativePoseSubmissionResult finish(void*,native_animation_jobs::Compose) noexcept override {
                return native.finish();
            }
        } adapter(continuation);
        native_animation_jobs::Job job;job.owner={base,0x10000,0x20000,0x30000,0x40000};
        job.serial=1;job.level_epoch=1;job.native.view=view;
        NativeStateFlowMirrorReceipt commit;commit.serial=1;
        commit.before={0x71000,0x72000,0x73000,0x74000,0,0x75000,view,{1,2,3,4},true,false,0x76000};
        commit.after=commit.before;commit.after.mirrored=false;
        commit.attempted=commit.owner_current=commit.graph_and_node_updated=true;
        native_animation_jobs::MirrorPoseSession session;
        check(session.adopt(job,commit,1,1000,1000),"explicit return receipt admits the original convention");
        unsigned reflections{};
        const auto result=session.submit(job,adapter,1000,[&](auto&) {
            ++reflections;return NativePoseLiveReflectionResult{};
        });
        check(result.route==native_animation_jobs::MirrorPoseRoute::original && !result.submission.composed &&
              result.current==(fault==0) && result.submission.source_current_after_return==(fault==0) &&
              result.retired && !reflections && originals==1,
              "only actual current unmodified native return completes original pose handback");
        const auto repeated=adapter.finish(nullptr,nullptr);
        check(repeated.native_result==result.submission.native_result && originals==1,
              "cached original handback never submits twice");
    }
    return checks;
}
}
