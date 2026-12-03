#pragma once
#include "native_actor_execution_tests.h"
#include "native_clip_mapping_tests.h"
#include "native_pose_channel_exclusion_tests.h"
#include "Engine/Game/Skater/native_clip_pose.h"
#include "Engine/Game/Skater/native_pose_job.h"
#include "Engine/Game/Skater/native_pose_lifetime.h"
#include <future>
#include <thread>

namespace dingosdk::arcade_mode::native_clip_pose_test {
using namespace native_actor_execution_test;
struct ActorCalls {
    Memory& memory;
    unsigned creates{},evaluates{},releases{},fault{};
    bool arguments_valid{true};
    float initialized{},evaluated_delta{};
    std::uintptr_t replacement_provider{};
    bool bound(std::uintptr_t value) const {return value==base;}
    bool create(std::uintptr_t function,std::uintptr_t input,std::uintptr_t at,std::uintptr_t& out) {
        ++creates;std::array<std::uintptr_t,5> values{};
        std::memcpy(values.data(),reinterpret_cast<const void*>(at),sizeof(values));
        arguments_valid&=function==base+a::clip_factory && input==asset && values[0]==owner &&
            values[1]==provider && values[2]==definition && values[4]==view && values[3]!=0;
        std::memcpy(&initialized,reinterpret_cast<const void*>(values[3]+a::clip_parameters_start),sizeof(initialized));
        memory.put(actor+a::references,std::int32_t{1});memory.put(actor+c::actor_time,initialized);
        if(replacement_provider) {
            if(fault==6) {
                namespace p=game::build::v20260929::native_pose;
                for(std::uintptr_t i=0;i<p::provider_channels+4;++i) {
                    const auto found=memory.bytes.find(provider+i);
                    if(found!=memory.bytes.end())memory.bytes[replacement_provider+i]=found->second;
                }
            }
            memory.put(actor+a::controller_provider,replacement_provider);
        }
        if(fault==4)memory.put(provider+game::build::v20260929::native_pose::provider_channels+1,std::uint8_t{0xff});
        out=fault==1?0:actor;return fault!=1;
    }
    bool evaluate(std::uintptr_t function,std::uintptr_t instance,std::uintptr_t at,float delta,std::uintptr_t& out) {
        ++evaluates;evaluated_delta=delta;std::array<std::uintptr_t,3> values{};
        std::memcpy(values.data(),reinterpret_cast<const void*>(at),sizeof(values));
        arguments_valid&=(function==base+a::clip_evaluate || function==base+a::extended_clip_evaluate) &&
            instance==actor && values==std::array<std::uintptr_t,3>{builder,view,0};
        memory.put(actor+c::actor_time,initialized+(fault==2?0.f:delta)+(fault==7?1.f:0.f));
        if(fault==3)memory.put(asset+a::asset_tag_collection,bundle);
        if(fault==5)memory.put(provider+game::build::v20260929::native_pose::provider_channels+2,std::uint8_t{0xff});
        out=pose;return true;
    }
    void release(std::uintptr_t value) {++releases;arguments_valid&=value==actor;}
};
struct PoseCalls {
    Memory* memory{};
    bool prepare_exclusion{};
    unsigned exclusions{},fail_exclusion_write{};
    unsigned retains{},derives{},pair_releases{},pose_releases{};
    bool arguments_valid{true},fail{};
    bool bound(std::uintptr_t value) const {return value==base;}
    void retain_pose(std::uintptr_t value){++retains;arguments_valid&=value==owner;}
    bool derive(std::uintptr_t input,std::array<std::uintptr_t,2>& pair) {
        ++derives;arguments_valid&=input==definition && retains==pose_releases+1;
        pair={provider,definition};
        if(prepare_exclusion)native_pose_channel_exclusion_test::seed(*memory);
        return !fail;
    }
    template<class Reader>
    bool exclude_trajectory(Reader&& read,std::uintptr_t image,
            const std::array<std::uintptr_t,2>& pair) {
        ++exclusions;
        NativePoseChannelExclusion filter;unsigned writes{};
        const auto write=[&](auto at,const auto& value) {
            if(++writes==fail_exclusion_write)return false;
            memory->put(at,value);return true;
        };
        return memory && filter.bind(read,image) && filter.exclude_trajectory(read,write,image,pair);
    }
    void release_pair(std::array<std::uintptr_t,2>& pair) {
        ++pair_releases;arguments_valid&=pair==std::array<std::uintptr_t,2>{provider,definition};
    }
    void release_pose(std::uintptr_t value) {
        ++pose_releases;arguments_valid&=value==owner && pair_releases==pose_releases;
    }
};
struct Calls {
    ActorCalls actor;
    ClipParameterCalls parameters;
    PoseCalls construction;
    BlendCalls blend;
    MirrorCalls mirror;
    native_clip_mapping_test::MapCalls mapping;
    bool available{true};
    explicit Calls(Memory& memory):actor{memory},construction{&memory},blend{memory},mirror{memory},mapping{memory} {}
    bool bound(std::uintptr_t value) const {return available && value==base;}
};
inline unsigned run() {
    namespace p=game::build::v20260929::native_pose;
    namespace e=game::build::v20260929::effects;
    unsigned checks{};
    const auto check=[&](bool valid,const char* message) {
        ++checks;if(!valid){std::fprintf(stderr,"FAIL clip transaction: %s\n",message);std::exit(1);}
    };
    {
        NativePoseLifetime lifetime;
        check(!lifetime.open(),"an unobserved level cannot supply an asset lifetime");
        {NativePoseLifetime::Lease lease(lifetime);check(!lease.current() && !lease.epoch(),"closed lifetime supplies no usable lease");}
        lifetime.before_level_transition(13);
        std::uint64_t epoch{};
        {
            NativePoseLifetime::Lease lease(lifetime);epoch=lease.epoch();
            check(lease.current() && epoch,"active native level supplies a job lease");
        }
        lifetime.before_level_transition(13);
        {NativePoseLifetime::Lease lease(lifetime);check(lease.epoch()==epoch,"duplicate active publication does not replace the level");}
        std::thread closer;std::promise<void> returned;auto finished=returned.get_future();
        {
            NativePoseLifetime::Lease lease(lifetime);
            closer=std::thread([&]{lifetime.before_level_transition(24);returned.set_value();});
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
            while(lifetime.open() && std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
            check(!lifetime.open() && !lease.current(),"shutdown immediately cancels composition admission");
            check(finished.wait_for(std::chrono::milliseconds(10))==std::future_status::timeout,
                  "native asset teardown cannot proceed while the current job still owns a clip");
        }
        closer.join();check(finished.wait_for(std::chrono::seconds(0))==std::future_status::ready,"retirement releases the teardown barrier");
        lifetime.before_level_transition(21);
        {NativePoseLifetime::Lease lease(lifetime);check(lease.current() && lease.epoch()>epoch,"next active level gets a new asset lifetime");}
        for(unsigned state:{3u,14u,22u,24u,25u}) {
            lifetime.before_level_transition(state);check(!lifetime.open(),"every known departure closes asset admission");
            lifetime.before_level_transition(13);
        }
    }
    for(auto compartment:std::array<std::uint16_t,11>{0,1,2,3,4,5,6,1507,3006,3007,65535}) {
        NativePoseLifetime lifetime;lifetime.before_level_transition(13);
        const bool guarded=p::resident_compartment(compartment);
        std::thread closer;std::promise<void> returned;auto finished=returned.get_future();
        {
            NativePoseLifetime::Lease lease(lifetime);
            closer=std::thread([&]{lifetime.before_asset_unload(compartment);returned.set_value();});
            if(guarded) {
                const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
                while(lifetime.open() && std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
                check(!lifetime.open() && !lease.current(),"resident unload cancels the current animation job");
                check(finished.wait_for(std::chrono::milliseconds(10))==std::future_status::timeout,
                      "resident unload waits for native controller retirement before queuing teardown");
            } else {
                check(finished.wait_for(std::chrono::seconds(2))==std::future_status::ready,
                      "unrelated compartment unload does not wait for this job");
                check(lifetime.open() && lease.current(),"unrelated unload preserves resident ownership");
            }
        }
        closer.join();check(!guarded || !lifetime.open(),"unload return cannot reopen admission");
    }
    constexpr std::uintptr_t profile=0x47000000,output=0x48000000,original_job=0x39000000;
    constexpr std::uintptr_t clip_data=0x51000000,clip_resource=0x52000000,clip_mapping=0x53000000,clip_runtime=0x54000000;
    const auto seed=[&](bool extended=false) {
        auto memory=clip_fixture(extended);physical_pose(memory);trajectory_sets(memory);
        memory.put(0x41000000+p::provider,definition);
        memory.put(asset+a::asset_tag_collection,std::uintptr_t{});
        memory.put(asset+a::clip_primary_data,clip_data|4);
        memory.put(clip_data,base+0x1000);
        memory.put(clip_data+a::clip_data_resource,clip_resource|4);
        memory.put(clip_data+a::clip_data_mapping,clip_mapping|4);
        memory.put(clip_mapping,base+0x2000);
        memory.put(clip_resource+a::clip_resource_runtime,clip_runtime);
        memory.put(clip_runtime,base+0x3000);
        memory.put(asset+e::asset_compartment,e::resident_compartment);
        memory.put(base+p::submit,p::submit_prefix);
        for(std::size_t i=0;i<p::submit_call_sites.size();++i)
            memory.put(base+p::submit_call_sites[i],p::submit_call_prefixes[i]);
        memory.put(profile,std::array<unsigned char,p::submit_profile_size>{});
        memory.put(profile,base+p::submit_profile_type);
        memory.put(0x46000000,std::uint32_t{1});memory.put(0x49000000,std::uint32_t{1});return memory;
    };
    for(auto compartment:std::array<std::uint16_t,3>{1,5,6})for(bool extended:{false,true})for(bool mirrored:{false,true})for(unsigned channel_profile:{0u,1u,2u})for(float delta:{.5f,1.f,2.f})for(bool hold_sample:{false,true}) {
        const bool preserve_trajectory=channel_profile==1,exclude_trajectory=channel_profile==2;
        auto memory=seed(extended);memory.put(asset+e::asset_compartment,compartment);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"physical submission authenticates");
        Calls calls(memory);NativeClipPoseSampler sampler;
        calls.construction.prepare_exclusion=exclude_trajectory;
        calls.blend.expected_second=mirrored?calls.mirror.output:pose;
        float phase=hold_sample?34.f:10.f;
        for(std::uint64_t serial=1;serial<=3;++serial) {
            if(exclude_trajectory && serial==2) {
                calls.actor.replacement_provider=foreign;calls.actor.fault=6;
            } else {
                calls.actor.replacement_provider=0;calls.actor.fault=0;
                memory.put(actor+a::controller_provider,provider);
            }
            calls.blend.expected_provider=calls.mirror.expected_provider=
                calls.actor.replacement_provider?calls.actor.replacement_provider:provider;
            unsigned originals{},resolves{};const auto releases_before=calls.actor.releases;
            auto original=[&](auto o,auto b,auto job,auto d,auto v,auto f) {
                ++originals;check(calls.actor.releases==releases_before,"actor stays owned until physical submission returns");
                check(o==output && b==builder && job==calls.blend.output && d==owner && v==view && f==profile,
                      "only the composed native job changes");return o;
            };
            auto current=[](){return true;};
            NativePoseContinuation continuation(read,original,current,binding,base,base+p::submit_call_sites[0]+5,view,
                NativePoseSubmissionArguments{output,builder,original_job,owner,view,profile});
            NativeClipPoseRequest request{{1,2,3,4},phase,.5f,mirrored,static_cast<std::uint16_t>(compartment==6?6:5),preserve_trajectory,exclude_trajectory};
            request.hold_sample=hold_sample;
            const auto result=sampler.sample(read,calls,base,view,delta,serial,request,continuation,[&]{++resolves;return asset;});
            check(result.constructed && result.tagless && result.advanced==!hold_sample && result.held==hold_sample && result.retired && sampler.empty() &&
                  result.submission.composed && result.submission.source_current_after_return,
                  "complete native clip transaction retires all owned references within the job");
            check(result.before==phase && result.after==phase+(hold_sample?0.f:delta) &&
                  calls.actor.evaluated_delta==(hold_sample?0.f:delta) && originals==1 && resolves==1 &&
                  calls.actor.releases==releases_before+1,"native phase advances or holds exactly as requested and releases after physical submission");
            check(calls.actor.arguments_valid && calls.construction.arguments_valid && calls.blend.arguments_valid &&
                  calls.parameters.constructs==serial && calls.parameters.destroys==serial,
                  "native construction, typed parameters, pose and provider use their verified lifecycles");
            check(calls.blend.masked_blends==(preserve_trajectory?serial:0) &&
                  calls.blend.blends==(preserve_trajectory?0:serial),
                  "clip request selects exactly the requested native composition profile");
            check(calls.construction.exclusions==(exclude_trajectory?serial:0),
                  "the requested provider exclusion occurs before each new clip factory");
            if(exclude_trajectory) {
                std::array<std::uint8_t,4> active{};
                check(memory.read(provider+p::provider_channels,active) &&
                      active==std::array<std::uint8_t,4>{0xff,0,0,0xff},
                      "clip construction receives only the selected authored channels");
            }
            phase=result.after;
        }
    }
    // A native step need not land exactly on the authored endpoint. Limit the
    // clip's last advance, then hold its observed phase without a clock jump.
    for(bool extended:{false,true})for(float delta:{.5f,1.f,2.f}) {
        auto memory=seed(extended);auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"endpoint submission authenticates");
        Calls calls(memory);NativeClipPoseSampler sampler;float phase=10.f;
        unsigned originals{},holds{};
        for(std::uint64_t serial=1;serial<=8;++serial) {
            auto original=[&](auto o,auto,auto job,auto,auto,auto) {
                ++originals;check(job==calls.blend.output,"bounded endpoint submits native composition");return o;
            };
            auto current=[](){return true;};
            NativePoseContinuation continuation(read,original,current,binding,base,base+p::submit_call_sites[0]+5,view,
                NativePoseSubmissionArguments{output,builder,original_job,owner,view,profile});
            NativeClipPoseRequest request{{1,2,3,4},phase,1.f,false};
            request.end_tick=12.25f;request.hold_sample=phase==*request.end_tick;
            const auto result=sampler.sample(read,calls,base,view,delta,serial,request,continuation,[]{return asset;});
            const auto expected=request.hold_sample?0.f:std::min(delta,*request.end_tick-phase);
            check(result.submission.composed && result.retired && sampler.empty() &&
                result.before==phase && result.after==phase+expected && calls.actor.evaluated_delta==expected,
                "native fractional final step reaches but never skips the selected endpoint");
            check(result.held==request.hold_sample && result.advanced==!request.hold_sample,
                "endpoint advancement and held samples remain distinct");
            holds+=result.held?1u:0u;phase=result.after;
        }
        check(phase==12.25f && holds>0 && originals==8 && calls.actor.releases==8,
            "all cadences reach one endpoint and retire each repeated held instance");
    }
    for(unsigned fault=0;fault<5;++fault) {
        auto memory=seed();auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"endpoint negative authenticates");
        Calls calls(memory);NativeClipPoseSampler sampler;unsigned originals{};
        auto original=[&](auto o,auto,auto job,auto,auto,auto) {
            ++originals;check(job==original_job,"invalid endpoint forwards original job");return o;
        };
        auto current=[](){return true;};
        NativePoseContinuation continuation(read,original,current,binding,base,base+p::submit_call_sites[0]+5,view,
            NativePoseSubmissionArguments{output,builder,original_job,owner,view,profile});
        NativeClipPoseRequest request{{1,2,3,4},10.f,1.f,false};request.end_tick=10.25f;
        if(fault==0)request.end_tick=std::numeric_limits<float>::quiet_NaN();
        if(fault==1)request.end_tick=std::numeric_limits<float>::infinity();
        if(fault==2)request.end_tick=9.f;
        if(fault==3)request.end_tick=10.f;
        if(fault==4)calls.actor.fault=7;
        const auto result=sampler.sample(read,calls,base,view,1.f,1,request,continuation,[]{return asset;});
        check(!result.submission.composed && result.retired && sampler.empty() && originals==1 &&
            calls.actor.creates==(fault==4?1u:0u),"invalid range or native endpoint overshoot cannot compose");
    }
    // Exercise the actual sampler boundary at each supported native cadence.
    // Mapping failures must forward the original job and retire the actor;
    // an unknown allocation must additionally prevent later sampler reuse.
    for(bool mirrored:{false,true})for(float delta:{.5f,1.f,2.f})for(unsigned fault:{0u,1u,2u,6u,10u,11u}) {
        auto memory=seed();native_clip_mapping_test::seed(memory,false);
        auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"mapping sampler binds physical submission");
        Calls calls(memory);calls.mapping.fault=fault;NativeClipPoseSampler sampler;
        calls.blend.expected_second=mirrored?calls.mirror.output:pose;
        unsigned originals{};
        auto original=[&](auto o,auto,auto job,auto,auto,auto) {
            ++originals;check(job==(fault?original_job:calls.blend.output),
                "mapping refusal forwards the original physical job");
            check(calls.actor.releases==0,"mapping path holds actor through synchronous submission");return o;
        };
        auto current=[](){return true;};
        NativePoseContinuation continuation(read,original,current,binding,base,base+p::submit_call_sites[0]+5,view,
            NativePoseSubmissionArguments{output,builder,original_job,owner,view,profile});
        NativeClipPoseRequest request{{1,2,3,4},10,.5f,mirrored};
        request.authored_channels_only=true;
        const auto result=sampler.sample(read,calls,base,view,delta,1,request,continuation,[]{return asset;});
        check(result.submission.composed==(fault==0) && result.advanced==(fault==0) &&
              originals==1 && result.retired==(fault!=2) && calls.actor.releases==1,
              "native mapping completes or refuses before evaluation with exact cleanup");
        check(calls.actor.evaluates==(fault?0u:1u) && calls.mapping.builds==1 &&
              sampler.empty()==(fault!=2),"quarantined native mapping cannot be reused");
    }
    for(bool hold_sample:{false,true})for(unsigned fault=0;fault<34;++fault) {
        auto memory=seed();auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"negative submission binds");
        Calls calls(memory);NativeClipPoseSampler sampler;NativeClipPoseRequest request{{1,2,3,4},10,.5f,false};
        request.hold_sample=hold_sample;
        if(fault==0)memory.put(asset+e::asset_compartment,std::uint16_t{6});
        if(fault==1)memory.put(asset+a::asset_tag_collection,bundle);
        if(fault==2)++request.guid[0];
        if(fault==3)request.start=-1;
        if(fault==4)request.weight=0;
        if(fault==5)request.weight=1.01f;
        if(fault==6)calls.available=false;
        if(fault==7)calls.actor.fault=1;
        if(fault==8)calls.actor.fault=hold_sample?7:2;
        if(fault==9)calls.actor.fault=3;
        if(fault==10)calls.construction.fail=true;
        if(fault==11)calls.parameters.wrong_type=true;
        if(fault==12)request.start=std::numeric_limits<float>::quiet_NaN();
        if(fault==14)request.lookup_compartment=6;
        if(fault==15)request.lookup_compartment=1507;
        if(fault==16){request.lookup_compartment=6;memory.put(asset+e::asset_compartment,std::uint16_t{7});}
        if(fault==17){request.lookup_compartment=6;memory.put(asset+e::asset_compartment,std::uint16_t{1});}
        if(fault==18)memory.put(asset+a::clip_primary_data,std::uintptr_t{4});
        if(fault==19)memory.put(asset+a::clip_primary_data,foreign);
        if(fault==20)memory.put(clip_data+a::clip_data_resource,std::uintptr_t{4});
        if(fault==21)memory.put(clip_data+a::clip_data_resource,foreign);
        if(fault==22)memory.put(clip_data,std::uintptr_t{});
        if(fault==23)memory.put(clip_runtime,std::uintptr_t{});
        if(fault==24)memory.put(clip_data+a::clip_data_mapping,std::uintptr_t{4});
        if(fault==25)memory.put(clip_data+a::clip_data_mapping,foreign);
        if(fault==26)memory.put(clip_resource+a::clip_resource_runtime,std::uintptr_t{});
        if(fault==27)memory.put(clip_resource+a::clip_resource_runtime,foreign);
        if(fault==28)request.preserve_trajectory=request.exclude_trajectory=true;
        if(fault==29)request.exclude_trajectory=true;
        if(fault==30) {
            request.exclude_trajectory=true;calls.construction.prepare_exclusion=true;
            calls.construction.fail_exclusion_write=2;
        }
        if(fault>=31) {
            request.exclude_trajectory=true;calls.construction.prepare_exclusion=true;
            if(fault==31)calls.actor.fault=4;
            if(fault==32)calls.actor.fault=5;
            if(fault==33)calls.actor.replacement_provider=foreign;
        }
        unsigned originals{};
        auto original=[&](auto o,auto,auto job,auto,auto,auto) {
            ++originals;check(job==original_job,"unavailable clip operation preserves the original physical pose");return o;
        };
        auto current=[](){return true;};
        NativePoseContinuation continuation(read,original,current,binding,base,base+p::submit_call_sites[0]+5,view,
            NativePoseSubmissionArguments{output,builder,original_job,owner,view,profile});
        const auto result=sampler.sample(read,calls,base,view,fault==13?0.f:1.f,1,request,continuation,[]{return asset;});
        check(!result.submission.composed && originals==1 && result.retired && sampler.empty(),
              "invalid input, streamed/tagged/stale asset and failed advancement cannot become a pose transaction");
        if(fault>=18 && fault<=28)check(!calls.actor.creates && !calls.actor.evaluates &&
              !calls.construction.retains,"incomplete clip dependencies never enter native construction");
        if(fault==29 || fault==30)check(!calls.actor.creates && !calls.actor.evaluates,
            "unavailable or failed exclusion never publishes a clip controller");
        if(fault>=31)check(calls.actor.creates==1 && calls.actor.releases==1 &&
            calls.actor.evaluates==(fault==32?1u:0u) && !calls.blend.blends,
            "factory or evaluation cannot silently restore excluded channels; owned actors still retire");
        check(calls.parameters.constructs==calls.parameters.destroys &&
              calls.construction.retains==calls.construction.pose_releases &&
              calls.construction.derives==calls.construction.pair_releases,
              "every failure pairs native stack and construction cleanup");
    }
    for(unsigned fault=0;fault<4;++fault) {
        auto memory=seed();native_clip_mapping_test::seed(memory,false);
        auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"inactive channel submission binds");
        Calls calls(memory);NativeClipPoseSampler sampler;
        if(fault==1)calls.mapping.fault=12;
        calls.blend.expected_second=pose;
        NativeClipPoseRequest request{{1,2,3,4},10.f,.5f,false};
        request.authored_channels_only=fault!=2;request.inactive_channel=4;
        if(fault==3)request.parent_guid={1,2,3,4};
        unsigned originals{};
        const auto original=[&](auto out,auto,auto job,auto,auto,auto) {
            ++originals;
            check(job==(fault?original_job:calls.blend.output),"inactive channel failure forwards original native job");
            return out;
        };
        auto current=[]{return true;};
        NativePoseContinuation continuation(read,original,current,binding,base,base+p::submit_call_sites[0]+5,
            view,{output,builder,original_job,owner,view,profile});
        const auto result=sampler.sample(read,calls,base,view,1.f,1,request,continuation,[]{return asset;});
        check(result.submission.composed==(fault==0) && originals==1 && result.retired && sampler.empty(),
              "native sampler enforces and retires its requested inactive-channel mapping");
        check(calls.actor.evaluates==(fault==0?1u:0u),"active or conflicting inherited channel never evaluates");
        if(fault>=2)check(calls.actor.creates==0,"unsupported channel policy refuses before construction");
    }
    return checks;
}
}
