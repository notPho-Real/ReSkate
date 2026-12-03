#pragma once
#include "Engine/Game/Skater/native_actor_execution.h"
#include "Engine/Game/Skater/native_actor_parameters.h"
#include "Engine/Game/Skater/native_clip_parameters.h"
#include "Engine/Game/Skater/native_pose_source.h"
#include "Engine/Game/Skater/native_pose_submission.h"
#include "Engine/Game/Skater/native_pose_construction.h"
#include <map>
#include <limits>
#include <cstdio>
#include <cstdlib>

namespace dingosdk::arcade_mode::native_actor_execution_test {
namespace a=game::build::v20260929::native_actor;
namespace c=game::build::v20260929::arcade_held_flip;
inline constexpr std::uintptr_t base=0x10000000,asset=0x20000000,context=0x21000000,
    view=0x22000000,owner=0x23000000,provider=0x24000000,actor=0x25000000,
    evaluation=0x26000000,builder=0x27000000,pose=0x28000000,empty_pose=0x29000000,
    bundle=0x30000000,entries=0x31000000,collection=0x32000000,tag_asset=0x33000000,
    flags=0x34000001,previous=0x34000000,queue=0x35000000,foreign=0x36000000,parameters=0x37000000,definition=0x38000000;
struct Memory {
    std::map<std::uintptr_t,unsigned char> bytes;
    template<class T> void put(std::uintptr_t at,const T& value) {
        const auto* data=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(T);++i)bytes[at+i]=data[i];
    }
    template<class T> bool read(std::uintptr_t at,T& value) const {
        auto* data=reinterpret_cast<unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(T);++i) {
            auto found=bytes.find(at+i);if(found==bytes.end())return false;data[i]=found->second;
        }
        return true;
    }
};
inline Memory fixture(bool optimized=false) {
    Memory m;
    m.put(base+a::factory,a::factory_prefix);m.put(base+a::ordinary_evaluate,a::ordinary_evaluate_prefix);
    m.put(base+a::optimized_evaluate,a::optimized_evaluate_prefix);m.put(base+a::destroy,a::destroy_prefix);
    m.put(asset,base+c::actor_type);m.put(asset-c::asset_guid_prefix,std::array<std::uint32_t,4>{1,2,3,4});
    m.put(asset+a::factory_interface,base+a::factory_interface_type);
    m.put(base+a::factory_interface_type+a::factory_slot,base+a::factory);
    m.put(context+a::construction_owner,owner);m.put(context+a::construction_provider,provider);
    m.put(context+a::construction_definition,definition);
    m.put(context+a::construction_view,view);m.put(context+a::construction_parameters,std::uintptr_t{});
    m.put(evaluation+a::evaluation_view,view);m.put(evaluation+a::evaluation_builder,builder);
    m.put(base+a::null_pose,empty_pose);
    const auto type=base+a::actor_runtime_types[optimized?2:0];
    m.put(actor,type);m.put(actor+a::references,std::int32_t{1});m.put(actor+c::actor_asset,asset);
    m.put(actor+a::controller_owner,owner);m.put(actor+a::controller_provider,provider);
    m.put(actor+a::controller_definition,definition);
    m.put(actor+c::actor_time,0.f);m.put(actor+a::controller_tag_bundle,std::uintptr_t{});
    m.put(type+a::evaluate_slot,base+(optimized?a::optimized_evaluate:a::ordinary_evaluate));
    m.put(type+a::destroy_slot,base+a::destroy);return m;
}
inline Memory clip_fixture(bool extended=false) {
    auto m=fixture();
    m.put(base+a::clip_factory,a::clip_factory_prefix);m.put(base+a::clip_evaluate,a::clip_evaluate_prefix);
    m.put(base+a::extended_clip_evaluate,a::extended_clip_evaluate_prefix);
    m.put(asset,base+a::clip_asset_type);m.put(asset+a::factory_interface,base+a::clip_factory_interface_type);
    m.put(base+a::clip_factory_interface_type+a::factory_slot,base+a::clip_factory);
    const auto type=base+a::clip_runtime_types[extended?1:0];
    m.put(actor,type);m.put(type+a::evaluate_slot,base+(extended?a::extended_clip_evaluate:a::clip_evaluate));
    m.put(type+a::destroy_slot,base+a::destroy);return m;
}
inline void tags(Memory& m) {
    m.put(actor+a::controller_tag_bundle,bundle);m.put(bundle+a::tag_bundle_begin,entries);
    m.put(bundle+a::tag_bundle_end,entries+sizeof(std::uintptr_t));m.put(entries,collection);
    m.put(bundle+a::tag_bundle_queue,queue);m.put(bundle+a::tag_bundle_alternative_queue,std::uintptr_t{});
    m.put(collection,base+a::tag_collection_type);m.put(collection+a::tag_collection_asset,tag_asset);
    m.put(tag_asset,base+a::tag_collection_asset_type);m.put(collection+a::tag_collection_queue,queue);
    m.put(collection+a::tag_collection_count,std::uint32_t{1});m.put(collection+a::tag_previous_flags,previous);
    m.put(collection+a::tag_collection_flags,flags);m.put(previous,std::uint8_t{});m.put(flags,std::uint8_t{});
    m.put(collection+a::tag_advanced,std::uint8_t{});m.put(collection+a::tag_queued_next,std::uintptr_t{});
    m.put(collection+a::tag_active_next,std::uintptr_t{});
    for(auto offset:{a::tag_queue_queued,a::tag_queue_queued_tail,a::tag_queue_active,a::tag_queue_active_tail})
        m.put(queue+offset,std::uintptr_t{});
}
struct Calls {
    Memory& memory;
    unsigned creates{},evaluates{},releases{};
    bool fail_create{},fail_evaluate{},no_advance{};
    std::uintptr_t produced_pose{pose},called_function{},factory_function{},input_context_expected{context};
    bool arguments_valid{true};
    float received_start{};
    bool bound(std::uintptr_t value) const {return value==base;}
    bool create(std::uintptr_t function,std::uintptr_t input,std::uintptr_t input_context,std::uintptr_t& output) {
        ++creates;factory_function=function;arguments_valid&=input==asset && input_context==input_context_expected;
        if(function==base+a::clip_factory) {
            std::uintptr_t init{};
            if(memory.read(input_context+a::construction_parameters,init) && init) {
                const auto value=read_native_clip_parameters([&](auto at,auto& out){return memory.read(at,out);},base,init);
                arguments_valid&=value.status==NativeActorParameterStatus::valid;
                received_start=value.start;memory.put(actor+c::actor_time,received_start);
            }
        }
        output=fail_create?0:actor;return true;
    }
    bool evaluate(std::uintptr_t function,std::uintptr_t instance,std::uintptr_t input_context,float delta,std::uintptr_t& output) {
        ++evaluates;arguments_valid&=instance==actor && input_context==evaluation;called_function=function;
        float tick{};memory.read(actor+c::actor_time,tick);
        if(!no_advance)memory.put(actor+c::actor_time,tick+delta);
        output=produced_pose;return !fail_evaluate;
    }
    void release(std::uintptr_t instance) {++releases;arguments_valid&=instance==actor;}
};
inline void physical_pose(Memory& m) {
    namespace p=game::build::v20260929::native_pose;
    constexpr std::uintptr_t page=0x40000000,runtime=0x41000000,feature=0x42000000;
    constexpr std::uint32_t key=0x08080001,offset=0x80;
    const auto descriptor=base+p::descriptor;
    m.put(descriptor,base+p::descriptor_type);
    m.put(descriptor+p::descriptor_secondary,base+p::descriptor_secondary_type);
    m.put(base+p::descriptor_type+p::get_slot,base+p::get);m.put(descriptor+p::key,key);
    m.put(view+p::pages+sizeof(std::uintptr_t),page);
    m.put(page+p::occupied+(offset>>5)*sizeof(std::uint32_t),std::uint32_t{1});
    m.put(page+offset,runtime);m.put(runtime,base+p::runtime_type);
    m.put(runtime+p::feature,feature);m.put(runtime+p::provider,provider+0x1000);
    m.put(runtime+p::pose,owner);m.put(owner+p::pose_definition,definition);
    m.put(pose,std::uint32_t{1});m.put(0x39000000,std::uint32_t{1});
}
inline void trajectory_sets(Memory& m) {
    namespace p=game::build::v20260929::native_pose;
    m.put(definition,base+p::trajectory_definition_type);
    m.put(base+p::trajectory_definition_type+p::trajectory_descriptor_slots[0],base+p::trajectory_descriptor);
    m.put(base+p::trajectory_definition_type+p::trajectory_descriptor_slots[1],base+p::delta_descriptor);
    m.put(provider+p::provider_channel_count,std::uint32_t{4});
    m.put(provider+p::provider_channels,std::array<std::uint8_t,4>{0xff,0xff,0xff,0xff});
    m.put(definition+p::trajectory_descriptor_fields[0],std::array<std::int32_t,5>{1,0,0,0,0});
    m.put(definition+p::trajectory_descriptor_fields[1],std::array<std::int32_t,5>{2,0,0,0,0});
}
struct BlendCalls {
    Memory& memory;
    unsigned blends{},masked_blends{};
    bool trajectory_available{true},change_trajectory{};
    bool arguments_valid{true},fail{},change_view{},change_owner{},change_pair{},change_physical{};
    std::uintptr_t output{0x46000000},expected_second{pose},expected_provider{provider};float expected_weight{0.5f};
    bool bound(std::uintptr_t value) const {return value==base;}
    bool trajectory_bound(std::uintptr_t value) const {return bound(value) && trajectory_available;}
    bool blend_preserving_trajectory(std::uintptr_t input_builder,const std::array<std::uintptr_t,2>& pair,
            std::uintptr_t first,std::uintptr_t second,float weight,const NativePoseTrajectorySets& sets,
            std::uintptr_t& result) {
        ++masked_blends;arguments_valid&=sets.indices==std::array<std::int32_t,2>{1,2};
        const bool returned=blend(input_builder,pair,first,second,weight,result);
        --blends;
        if(change_trajectory)memory.put(definition+game::build::v20260929::native_pose::trajectory_descriptor_fields[0],
            std::array<std::int32_t,5>{3,0,0,0,0});
        return returned;
    }
    bool blend(std::uintptr_t input_builder,const std::array<std::uintptr_t,2>& pair,
               std::uintptr_t first,std::uintptr_t second,float weight,std::uintptr_t& result) {
        ++blends;arguments_valid&=input_builder==builder && pair==std::array<std::uintptr_t,2>{expected_provider,definition} &&
            first==0x39000000 && second==expected_second && weight==expected_weight;
        if(change_view)memory.put(evaluation+a::evaluation_view,foreign);
        if(change_owner)memory.put(actor+a::controller_owner,foreign);
        if(change_pair)memory.put(actor+a::controller_definition,foreign);
        if(change_physical)memory.put(0x41000000+game::build::v20260929::native_pose::provider,foreign);
        result=output;return !fail;
    }
};
struct MirrorCalls {
    Memory& memory;
    unsigned mirrors{},fault{};
    bool available{true},arguments_valid{true};
    std::uintptr_t output{0x4f000000},expected_provider{provider};
    bool bound(std::uintptr_t value) const {return available && value==base;}
    bool mirror(std::uintptr_t input_builder,const std::array<std::uintptr_t,2>& pair,
                std::uintptr_t input,std::uintptr_t& result) {
        ++mirrors;arguments_valid&=input_builder==builder && input==pose &&
            pair==std::array<std::uintptr_t,2>{expected_provider,definition};
        result=fault==2?empty_pose:fault==3?pose:fault==4?output+1:output;
        if(fault!=5)memory.put(result,std::uint32_t{1});
        if(fault==6)memory.put(evaluation+a::evaluation_view,foreign);
        if(fault==7)memory.put(actor+a::controller_owner,foreign);
        if(fault==8)memory.put(actor+a::controller_provider,foreign);
        if(fault==9)memory.put(0x41000000+game::build::v20260929::native_pose::provider,foreign);
        if(fault==10)memory.put(evaluation+a::evaluation_builder,foreign);
        return fault!=1;
    }
};
struct ParameterCalls {
    unsigned constructs{},destroys{};
    bool available{true},wrong_type{},wrong_return{};
    std::uintptr_t constructed{},destroyed{};
    bool bound(std::uintptr_t value) const {return available && value==base;}
    std::uintptr_t construct(std::uintptr_t storage) {
        ++constructs;constructed=storage;
        const auto put=[&](std::size_t offset,const auto& value) {
            std::memcpy(reinterpret_cast<void*>(storage+offset),&value,sizeof(value));
        };
        put(0,base+a::parameters_type+(wrong_type?8u:0u));
        put(a::parameters_interface,base+a::parameters_interface_type);
        put(a::orientation,std::array<float,4>{0,0,0,1});put(a::scale,1.f);
        return storage+(wrong_return?8u:0u);
    }
    void destroy(std::uintptr_t storage) {++destroys;destroyed=storage;}
};
struct ConstructionCalls {
    Memory& memory;
    unsigned retained{},derived{},pairs_released{},poses_released{};
    bool available{true},fail{},empty{},wrong_definition{},change_source{},arguments_valid{true};
    bool bound(std::uintptr_t value) const {return available && value==base;}
    void retain_pose(std::uintptr_t value){++retained;arguments_valid&=value==owner;}
    bool derive(std::uintptr_t input,std::array<std::uintptr_t,2>& pair) {
        ++derived;arguments_valid&=input==definition && retained==1 && !poses_released;
        pair={empty?0:provider,wrong_definition?foreign:definition};
        if(change_source)memory.put(0x41000000+game::build::v20260929::native_pose::provider,foreign);
        return !fail;
    }
    void release_pair(std::array<std::uintptr_t,2>&){++pairs_released;arguments_valid&=!poses_released;}
    void release_pose(std::uintptr_t value){++poses_released;arguments_valid&=value==owner && pairs_released==1;}
};
struct ClipParameterCalls {
    unsigned constructs{},destroys{};bool available{true},wrong_type{},wrong_return{};
    std::uintptr_t constructed{},destroyed{};
    bool bound(std::uintptr_t value) const {return available && value==base;}
    std::uintptr_t construct(std::uintptr_t storage) {
        ++constructs;constructed=storage;
        const auto put=[&](std::size_t offset,const auto& value) {
            std::memcpy(reinterpret_cast<void*>(storage+offset),&value,sizeof(value));
        };
        put(0,base+a::clip_parameters_type+(wrong_type?8u:0u));
        put(a::parameters_interface,base+a::clip_parameters_interface_type);
        put(a::clip_parameters_start,0.f);return storage+(wrong_return?8u:0u);
    }
    void destroy(std::uintptr_t storage) {++destroys;destroyed=storage;}
};
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool valid,const char* message) {
        ++checks;if(!valid){std::fprintf(stderr,"FAIL native actor execution: %s\n",message);std::exit(1);}
    };
    {
        namespace p=game::build::v20260929::native_pose;
        auto m=fixture();m.put(base+p::mirror_job,p::mirror_job_prefix);
        const auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativePoseMirrorFunctions functions;
        check(functions.bind(read,base) && functions.bound(base),"native pose mirror entry authenticates");
        for(std::size_t i=0;i<p::mirror_job_prefix.size();++i) {
            m.bytes[base+p::mirror_job+i]^=1;
            check(!functions.bind(read,base) && !functions.bound(base),"changed mirror entry clears the binding");
            m.bytes[base+p::mirror_job+i]^=1;
        }
        for(unsigned family=0;family<4;++family)for(float delta:{0.5f,1.f,2.f}) {
            auto memory=family<2?fixture(family==1):clip_fixture(family==3);physical_pose(memory);
            const auto r=[&](auto at,auto& value){return memory.read(at,value);};
            Calls calls{memory};MirrorCalls mirror{memory};BlendCalls blend{memory};NativeActorExecution execution;
            check(execution.create(r,calls,base,asset,context,view),"mirror path owns the native factory result");
            check(!execution.mirror_current(r,mirror,evaluation,1),"no mirroring before native evaluation");
            for(std::uint64_t step=1;step<=3;++step) {
                check(execution.evaluate(r,calls,evaluation,delta,step).has_value(),"mirror path advances on the native step");
                check(!execution.mirror_current(r,mirror,evaluation,step+1) &&
                      !execution.mirror_current(r,mirror,evaluation+8,step),"foreign step or context cannot mirror the current job");
                const auto result=execution.mirror_current(r,mirror,evaluation,step);
                check(result==mirror.output && mirror.mirrors==step && mirror.arguments_valid,
                      "native mirroring receives the current job and retained rig pair once");
                check(!execution.mirror_current(r,mirror,evaluation,step) && mirror.mirrors==step,
                      "duplicate calls cannot mirror the pose a second time");
                blend.expected_second=mirror.output;
                check(execution.blend_original(r,blend,evaluation,step,0x39000000,0.5f).has_value() && blend.arguments_valid,
                      "original physical blend consumes the mirrored job");
            }
            execution.stop();check(!execution.mirror_current(r,mirror,evaluation,3),"OFF prevents further mirroring");
            check(execution.release_reference(r,calls) && calls.releases==1,"mirror path retains normal native reference retirement");
        }
        for(unsigned fault=1;fault<=10;++fault) {
            auto memory=clip_fixture();physical_pose(memory);
            const auto r=[&](auto at,auto& value){return memory.read(at,value);};
            Calls calls{memory};MirrorCalls mirror{memory};mirror.fault=fault;NativeActorExecution execution;
            check(execution.create(r,calls,base,asset,context,view) &&
                  execution.evaluate(r,calls,evaluation,1.f,1).has_value(),"negative mirror fixture owns a current native job");
            check(!execution.mirror_current(r,mirror,evaluation,1) && mirror.mirrors==1 &&
                  execution.state()==NativeActorExecutionState::fault,"invalid output or changed owner cannot publish a mirrored job");
            check(!execution.mirror_current(r,mirror,evaluation,1) && mirror.mirrors==1,"failed native mirroring cannot be retried");
        }
        for(unsigned fault=0;fault<4;++fault) {
            auto memory=fixture();physical_pose(memory);
            const auto r=[&](auto at,auto& value){return memory.read(at,value);};
            Calls calls{memory};MirrorCalls mirror{memory};BlendCalls blend{memory};NativeActorExecution execution;
            check(execution.create(r,calls,base,asset,context,view) &&
                  execution.evaluate(r,calls,evaluation,1.f,1).has_value(),"mirror admission fixture owns a current native job");
            if(fault==0)mirror.available=false;
            if(fault==1)memory.put(actor+a::controller_definition,foreign);
            if(fault==2)memory.put(owner+p::pose_definition,foreign);
            if(fault==3)check(execution.blend_original(r,blend,evaluation,1,0x39000000,0.5f).has_value(),"final composition precedes late mirror refusal");
            check(!execution.mirror_current(r,mirror,evaluation,1) && !mirror.mirrors,
                  "unbound, foreign, changed or already composed jobs never invoke native mirroring");
        }
    }
    {
        namespace p=game::build::v20260929::native_pose;
        constexpr std::uintptr_t profile=0x47000000,output=0x48000000,composed=0x46000000,original_job=0x39000000;
        const auto submission_fixture=[&]() {
            auto memory=fixture();physical_pose(memory);
            memory.put(base+p::submit,p::submit_prefix);
            for(std::size_t i=0;i<p::submit_call_sites.size();++i)
                memory.put(base+p::submit_call_sites[i],p::submit_call_prefixes[i]);
            memory.put(profile,std::array<unsigned char,p::submit_profile_size>{});
            memory.put(profile,base+p::submit_profile_type);
            memory.put(profile+p::submit_queued,std::uint8_t{});
            memory.put(composed,std::uint32_t{1});return memory;
        };
        {
            auto memory=submission_fixture();const auto read=[&](auto at,auto& value){return memory.read(at,value);};
            NativePoseSubmissionBinding binding;
            check(binding.bind(read,base),"physical submission and each original caller authenticate");
            for(std::size_t i=0;i<p::submit_prefix.size();++i) {
                memory.bytes[base+p::submit+i]^=1;
                check(!binding.bind(read,base),"changed physical submission entry refuses composition");
                memory.bytes[base+p::submit+i]^=1;
            }
            for(auto site:p::submit_call_sites)for(std::size_t i=0;i<5;++i) {
                memory.bytes[base+site+i]^=1;
                check(!binding.bind(read,base),"changed direct physical caller refuses composition");
                memory.bytes[base+site+i]^=1;
            }
        }
        for(auto site:p::submit_call_sites) {
            auto memory=submission_fixture();const auto read=[&](auto at,auto& value){return memory.read(at,value);};
            NativePoseSubmissionBinding binding;check(binding.bind(read,base),"submission fixture binds");
            Calls actor_calls{memory};BlendCalls blend_calls{memory};NativeActorExecution execution;
            check(execution.create(read,actor_calls,base,asset,context,view),"submission owns its actor before evaluation");
            const NativePoseSubmissionArguments args{output,builder,original_job,owner,view,profile};
            unsigned originals{};std::uintptr_t submitted{};
            const auto original=[&](auto slot,auto job_builder,auto job,auto destination,auto model_view,auto native_profile) {
                ++originals;submitted=job;
                check(slot==output && job_builder==builder && destination==owner && model_view==view && native_profile==profile,
                      "physical submission preserves every native argument except the composed job");return slot;
            };
            const auto compose=[&](const auto& input,const NativePoseSource& source)->std::optional<std::uintptr_t> {
                check(source.pose==owner && input.job==original_job,"composer receives the authenticated physical destination");
                if(!execution.evaluate(read,actor_calls,evaluation,1.f,1))return std::nullopt;
                return execution.blend_original(read,blend_calls,evaluation,1,input.job,0.5f);
            };
            auto result=with_native_pose_submission(read,binding,base,base+site+5,view,args,compose,original);
            check(result.native_result==output && result.composed && result.source_current_after_return && submitted==composed &&
                  originals==1 && actor_calls.evaluates==1 && blend_calls.blends==1,
                  "owned actor evaluation and blend flow through the original physical submission exactly once");
            result=with_native_pose_submission(read,binding,base,base+site+5,view,args,compose,original);
            check(!result.composed && result.source_current_after_return && submitted==original_job && originals==2 &&
                  actor_calls.evaluates==1 && blend_calls.blends==1,"declined duplicate preserves current original submission without advancing owned actor twice");
        }
        for(unsigned variant=0;variant<19;++variant) {
            auto memory=submission_fixture();const auto read=[&](auto at,auto& value){return memory.read(at,value);};
            NativePoseSubmissionBinding binding;check(binding.bind(read,base),"negative submission fixture binds");
            NativePoseSubmissionArguments args{output,builder,original_job,owner,view,profile};
            auto caller=base+p::submit_call_sites[0]+5;auto local_view=view;
            if(variant==0)caller++;
            if(variant==1)local_view=foreign;
            if(variant==2)args.destination=foreign;
            if(variant==3)memory.put(profile+p::submit_queued,std::uint8_t{1});
            if(variant==4)memory.put(profile,foreign);
            if(variant==5)args.job=empty_pose;
            if(variant==6)args.builder=0;
            if(variant==7)memory.put(0x41000000+p::pose,foreign);
            if(variant==8)args.output=0;
            if(variant==9)memory.bytes.erase(original_job);
            unsigned originals{},compositions{};std::uintptr_t submitted{};
            const auto compose=[&](const auto&,const auto&)->std::optional<std::uintptr_t> {
                ++compositions;
                if(variant==10)return std::nullopt;
                if(variant==11)return empty_pose;
                if(variant==12)return foreign;
                if(variant==13)memory.put(0x41000000+p::provider,foreign);
                if(variant==14)memory.put(profile+p::submit_queued,std::uint8_t{1});
                if(variant==15)return original_job;
                if(variant==18)memory.put(profile+sizeof(std::uintptr_t),foreign);
                return composed;
            };
            const auto original=[&](auto slot,auto job_builder,auto job,auto destination,auto model_view,auto native_profile) {
                ++originals;submitted=job;
                check(slot==args.output && job_builder==args.builder && destination==args.destination && model_view==args.view &&
                      native_profile==args.profile,"unsupported submission preserves original native arguments");
                if(variant==16)memory.put(0x41000000+p::provider,foreign);
                return variant==17?foreign:slot;
            };
            const auto result=with_native_pose_submission(read,binding,base,caller,local_view,args,compose,original);
            check(originals==1 && compositions==(variant<10?0u:1u),"invalid inputs skip composition and original always runs once");
            const bool untouched_source=variant==10 || variant==11 || variant==12 || variant==15;
            check(result.composed==(variant==16 || variant==17) && result.source_current_after_return==untouched_source &&
                  submitted==((variant==16 || variant==17)?composed:args.job),
                  "only authenticated unchanged original or composed sources can report current ownership");
            check(result.native_result==(variant==17?foreign:args.output),"original native return is preserved without fabricated success");
        }
    }
    {
        namespace p=game::build::v20260929::native_pose;
        auto m=fixture();physical_pose(m);m.put(base+p::blend_pair,p::blend_pair_prefix);
        const auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativePoseBlendFunctions functions;
        check(functions.bind(read,base) && functions.bound(base),"native two-pose blend entry authenticates");
        for(std::size_t i=0;i<p::blend_pair_prefix.size();++i) {
            m.bytes[base+p::blend_pair+i]^=1;
            check(!functions.bind(read,base) && !functions.bound(base),"changed blend entry refuses native invocation");
            m.bytes[base+p::blend_pair+i]^=1;
        }
        for(float weight:{0.f,0.25f,0.5f,0.75f,1.f}) {
            auto memory=fixture();physical_pose(memory);Calls actor_calls{memory};BlendCalls blend_calls{memory};
            blend_calls.expected_weight=weight;
            const auto r=[&](auto at,auto& value){return memory.read(at,value);};NativeActorExecution execution;
            check(execution.create(r,actor_calls,base,asset,context,view),"composition owns an authenticated native actor");
            check(!execution.blend_original(r,blend_calls,evaluation,1,0x39000000,weight),"no blend before native evaluation");
            check(execution.evaluate(r,actor_calls,evaluation,1.f,1).has_value(),"owned pose produced on current native job");
            check(execution.blend_original(r,blend_calls,evaluation,1,0x39000000,weight)==blend_calls.output &&
                  blend_calls.blends==1 && blend_calls.arguments_valid,"native blend receives both jobs, typed pair and exact weight");
            check(!execution.blend_original(r,blend_calls,evaluation,1,0x39000000,weight) && blend_calls.blends==1,
                  "duplicate polling cannot compose twice in one step");
            check(execution.evaluate(r,actor_calls,evaluation,1.f,2).has_value(),"next native step advances actor");
            check(!execution.blend_original(r,blend_calls,evaluation,1,0x39000000,weight),"old step cannot reuse previous pose job");
            check(execution.blend_original(r,blend_calls,evaluation,2,0x39000000,weight).has_value(),"new step composes its own job");
            execution.stop();check(!execution.blend_original(r,blend_calls,evaluation,2,0x39000000,weight),"stopped actor cannot compose");
            check(execution.release_reference(r,actor_calls),"composition preserves existing explicit native retirement");
        }
        for(unsigned variant=0;variant<15;++variant) {
            auto memory=fixture();physical_pose(memory);Calls actor_calls{memory};BlendCalls blend_calls{memory};
            const auto r=[&](auto at,auto& value){return memory.read(at,value);};NativeActorExecution execution;
            check(execution.create(r,actor_calls,base,asset,context,view) &&
                  execution.evaluate(r,actor_calls,evaluation,1.f,1).has_value(),"negative blend fixture advances natively");
            std::uintptr_t original=0x39000000;float weight=0.5f;std::uint64_t step=1;
            if(variant==0)original=empty_pose;
            if(variant==1)original=0;
            if(variant==2)weight=-0.1f;
            if(variant==3)weight=1.1f;
            if(variant==4)weight=std::numeric_limits<float>::quiet_NaN();
            if(variant==5)step=2;
            if(variant==6)memory.put(evaluation+a::evaluation_builder,foreign);
            if(variant==7)memory.put(owner+p::pose_definition,foreign);
            if(variant==8)memory.put(0x41000000+p::pose,foreign);
            if(variant==9)blend_calls.fail=true;
            if(variant==10)blend_calls.output=empty_pose;
            if(variant==11)blend_calls.change_view=true;
            if(variant==12)blend_calls.change_owner=true;
            if(variant==13)blend_calls.change_pair=true;
            if(variant==14)blend_calls.change_physical=true;
            check(!execution.blend_original(r,blend_calls,evaluation,step,original,weight),"invalid or changed native composition cannot publish success");
            check(blend_calls.blends==(variant>=9?1u:0u),"admission errors avoid native calls; post-call errors do not repeat them");
            if(variant>=9)check(execution.state()==NativeActorExecutionState::fault &&
                !execution.blend_original(r,blend_calls,evaluation,1,0x39000000,0.5f) && blend_calls.blends==1,
                "failed native composition faults closed without fabricating cancellation or retry");
        }
    }
    {
        auto m=fixture();m.put(base+a::parameters_construct,a::parameters_construct_prefix);
        m.put(base+a::parameters_destroy,a::parameters_destroy_prefix);
        const auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativeActorParameterFunctions functions;
        check(functions.bind(read,base) && functions.bound(base),"native parameter entry points authenticate");
        for(auto entry:{a::parameters_construct,a::parameters_destroy}) {
            for(std::size_t i=0;i<a::parameters_construct_prefix.size();++i) {
                m.bytes[base+entry+i]^=1;
                check(!functions.bind(read,base) && !functions.bound(base),"changed parameter entry disables native calls");
                m.bytes[base+entry+i]^=1;
            }
        }
        for(bool mirrored:{false,true}) {
            ParameterCalls calls;NativeActorParameterValues values;
            values.mirrored=mirrored;values.orientation_valid=true;
            values.position={1,2,3};values.scale=1.13f;values.start_tick=2;values.facing=-1.5f;
            unsigned uses{};
            const auto use=[&](std::uintptr_t at) {
                ++uses;
                const auto local=[](std::uintptr_t location,auto& output) {
                    std::memcpy(&output,reinterpret_cast<const void*>(location),sizeof(output));return true;
                };
                const auto seen=read_native_actor_parameters(local,base,at);
                check(calls.constructs==1 && calls.destroys==0 && !(at&15),"parameter lifetime covers callback on aligned storage");
                check(seen.status==NativeActorParameterStatus::valid && seen.orientation==values.orientation &&
                      seen.position==values.position && seen.scale==values.scale && seen.start_tick==values.start_tick &&
                      seen.facing==values.facing && seen.mirrored==static_cast<std::uint8_t>(mirrored) && seen.orientation_valid==1,
                      "native initialization receives explicit typed values for either mirror direction");
                return mirrored;
            };
            check(with_native_actor_parameters(calls,base,values,use)==mirrored,"callback result preserved");
            check(uses==1 && calls.destroys==1 && calls.destroyed==calls.constructed,
                  "success and failed factory callback both destroy exactly the constructed object");
        }
        for(unsigned variant=0;variant<9;++variant) {
            ParameterCalls calls;NativeActorParameterValues values;unsigned uses{};
            if(variant==0)calls.available=false;
            if(variant==1)values.scale=0;
            if(variant==2)values.start_tick=-1;
            if(variant==3)values.facing=std::numeric_limits<float>::infinity();
            if(variant==4)values.position[1]=std::numeric_limits<float>::quiet_NaN();
            if(variant==5)values.orientation[2]=std::numeric_limits<float>::quiet_NaN();
            if(variant==6){values.orientation_valid=true;values.orientation={0,0,0,0};}
            if(variant==7)calls.wrong_type=true;
            if(variant==8)calls.wrong_return=true;
            check(!with_native_actor_parameters(calls,base,values,[&](auto){++uses;return true;}) && !uses,
                  "unsupported parameter binding, values or native result never reach factory");
            check(calls.constructs==(variant>=7?1u:0u) && calls.destroys==calls.constructs,
                  "rejection preserves constructor/destructor pairing without destroying uninitialized storage");
        }
    }
    {
        namespace p=game::build::v20260929::native_pose;
        constexpr std::uintptr_t descriptor=base+p::descriptor,page=0x40000000,source=0x41000000,
            feature=0x42000000,parent_view=0x43000000;
        constexpr std::uint32_t key=0x08080001,offset=0x80;
        const auto make=[&] {
            Memory m;m.put(descriptor,base+p::descriptor_type);
            m.put(descriptor+p::descriptor_secondary,base+p::descriptor_secondary_type);
            m.put(base+p::descriptor_type+p::get_slot,base+p::get);m.put(descriptor+p::key,key);
            m.put(view+p::pages+sizeof(std::uintptr_t),page);
            m.put(page+p::occupied+(offset>>5)*sizeof(std::uint32_t),std::uint32_t{1});
            m.put(page+offset,source);m.put(source,base+p::runtime_type);
            m.put(source+p::feature,feature);m.put(source+p::provider,provider);m.put(source+p::pose,pose);
            m.put(pose+p::pose_definition,definition);return m;
        };
        auto m=make();
        const auto sample=read_native_pose_source([&](auto at,auto& value){return m.read(at,value);},base,view);
        check(sample && sample->runtime==source && sample->feature==feature && sample->provider==provider &&
            sample->pose==pose && sample->definition==definition && sample->view==view && sample->source_view==view &&
            !sample->inheritance,"physical pose source preserves native provider and occupied local view identity");
        for(unsigned fault=0;fault<16;++fault) {
            auto invalid=make();
            if(fault==0)invalid.put(descriptor,base+p::descriptor_type+8);
            if(fault==1)invalid.put(descriptor+p::descriptor_secondary,base+p::descriptor_secondary_type+8);
            if(fault==2)invalid.put(base+p::descriptor_type+p::get_slot,base+p::get+1);
            if(fault==3)invalid.put(descriptor+p::key,std::uint32_t{});
            if(fault==4)invalid.put(descriptor+p::key,std::uint32_t{0x08718001});
            if(fault==5)invalid.put(descriptor+p::key,key+0x1000);
            if(fault==6)invalid.put(view+p::pages+sizeof(std::uintptr_t),page+1);
            if(fault==7)invalid.put(page+offset,std::uintptr_t{});
            if(fault==8)invalid.put(source,base+p::runtime_type+8);
            if(fault==9)invalid.put(source+p::feature,std::uintptr_t{});
            if(fault==10)invalid.put(source+p::provider,std::uintptr_t{});
            if(fault==11)invalid.put(source+p::pose,std::uintptr_t{});
            if(fault==12)invalid.put(pose+p::pose_definition,std::uintptr_t{});
            if(fault==13)invalid.put(page+p::occupied+(offset>>5)*sizeof(std::uint32_t),std::uint32_t{});
            if(fault==14)invalid.put(page+offset,source+1);
            if(fault==15)invalid.put(source+p::pose,pose+1);
            check(!read_native_pose_source([&](auto at,auto& value){return invalid.read(at,value);},base,view),
                "untyped, missing, default or malformed physical pose source remains unavailable");
        }
        m.put(parent_view+p::pages+sizeof(std::uintptr_t),page);
        m.put(view+p::pages+sizeof(std::uintptr_t),std::uintptr_t{});m.put(view+p::parent,parent_view);
        const auto inherited=read_native_pose_source([&](auto at,auto& value){return m.read(at,value);},base,view);
        check(inherited && inherited->view==view && inherited->source_view==parent_view && inherited->inheritance==1,
            "inherited source stays explicitly attributed to its actual view");
        unsigned reads{};
        check(read_native_pose_source([&](auto at,auto& value){++reads;return m.read(at,value);},base,view).has_value(),
            "record inherited production read path");
        for(unsigned fail=1;fail<=reads;++fail) {
            unsigned count{};
            check(!read_native_pose_source([&](auto at,auto& value){return ++count!=fail && m.read(at,value);},base,view),
                "every unreadable physical source identity remains unknown");
        }
        for(auto at:{descriptor,descriptor+p::descriptor_secondary,base+p::descriptor_type+p::get_slot,
                     descriptor+p::key,view+p::pages+sizeof(std::uintptr_t),view+p::parent,
                     parent_view+p::pages+sizeof(std::uintptr_t),page+p::occupied+(offset>>5)*sizeof(std::uint32_t),
                     page+offset,source,source+p::feature,source+p::provider,source+p::pose,pose+p::pose_definition}) {
            auto changing=m;unsigned visits{};
            check(!read_native_pose_source([&](auto address,auto& value){
                if(address==at && ++visits==2)changing.put(at,std::uint8_t{0xff});
                return changing.read(address,value);
            },base,view),"changed repeated source or inheritance identity remains unknown");
        }
        m.put(parent_view+p::pages+sizeof(std::uintptr_t),std::uintptr_t{});
        m.put(parent_view+p::parent,view);
        check(!read_native_pose_source([&](auto at,auto& value){return m.read(at,value);},base,view),
            "cyclic inherited views cannot authorize a physical pose");
        m.put(parent_view+p::parent,std::uintptr_t{});
        check(!read_native_pose_source([&](auto at,auto& value){return m.read(at,value);},base,view),
            "missing occupied cell never falls back to the shared default");
    }
    {
        auto m=clip_fixture();m.put(base+a::clip_parameters_construct,a::clip_parameters_construct_prefix);
        m.put(base+a::clip_parameters_destroy,a::clip_parameters_destroy_prefix);
        m.put(base+a::clip_parameters_query,a::clip_parameters_query_prefix);
        NativeClipParameterFunctions functions;
        const auto read=[&](auto at,auto& out){return m.read(at,out);};
        check(functions.bind(read,base),"base clip parameter constructor, query and cleanup authenticate");
        for(auto entry:{a::clip_parameters_construct,a::clip_parameters_destroy,a::clip_parameters_query})
            for(std::uintptr_t byte=0;byte<16;++byte) {
                m.bytes[base+entry+byte]^=1;
                check(!functions.bind(read,base),"changed clip parameter code refuses scoped initialization");
                m.bytes[base+entry+byte]^=1;
            }
        for(float start:{0.f,0.5f,15.f,35.25f})for(bool fail:{false,true}) {
            auto memory=clip_fixture();Calls calls{memory};calls.fail_create=fail;
            ClipParameterCalls parameters_calls;NativeActorExecution execution;unsigned uses{};
            const auto read_clip=[&](auto at,auto& out){return memory.read(at,out);};
            const auto use=[&](std::uintptr_t at) {
                ++uses;
                std::array<unsigned char,a::clip_parameters_size> copy{};
                std::memcpy(copy.data(),reinterpret_cast<const void*>(at),copy.size());memory.put(at,copy);
                memory.put(context+a::construction_parameters,at);
                const auto init=read_native_clip_parameters(read_clip,base,at);
                check(!(at&15) && parameters_calls.constructs==1 && !parameters_calls.destroys &&
                      init.status==NativeActorParameterStatus::valid && init.start==start && !init.count,
                      "base clip initialization has bounded aligned lifetime and no ND array reads");
                return execution.create(read_clip,calls,base,asset,context,view);
            };
            check(with_native_clip_parameters(parameters_calls,base,start,use)==!fail,
                  "scoped initialization preserves actual native factory result");
            check(uses==1 && parameters_calls.destroys==1 && parameters_calls.constructed==parameters_calls.destroyed &&
                  calls.received_start==start && calls.arguments_valid,
                  "clip start is consumed synchronously and initialization storage is always destroyed");
            if(!fail) {
                const auto result=execution.evaluate(read_clip,calls,evaluation,0.5f,1);
                check(result && result->before_tick==start && result->after_tick==start+0.5f && result->advanced,
                      "clip initialization does not substitute for subsequent native advancement");
                execution.stop();check(execution.release_reference(read_clip,calls),"initialized clip closes through normal native retirement");
            }
        }
        for(unsigned fault=0;fault<6;++fault) {
            ClipParameterCalls calls;float start=1;unsigned uses{};
            if(fault==0)start=-1;
            if(fault==1)start=std::numeric_limits<float>::quiet_NaN();
            if(fault==2)start=std::numeric_limits<float>::infinity();
            if(fault==3)calls.available=false;
            if(fault==4)calls.wrong_type=true;
            if(fault==5)calls.wrong_return=true;
            check(!with_native_clip_parameters(calls,base,start,[&](auto){++uses;return true;}) && !uses &&
                  calls.constructs==(fault<4?0u:1u) && calls.destroys==calls.constructs,
                  "invalid clip initialization avoids factory use and pairs any constructed lifetime");
        }
        auto memory=clip_fixture();Calls calls{memory};NativeActorExecution execution;
        memory.put(context+a::construction_parameters,parameters);
        memory.put(parameters,base+a::parameters_type);
        memory.put(parameters+a::parameters_interface,base+a::parameters_interface_type);
        check(!execution.create([&](auto at,auto& out){return memory.read(at,out);},calls,base,asset,context,view) && !calls.creates,
              "actor-only parameters cannot be silently consumed as a clip stance request");
    }
    {
        namespace p=game::build::v20260929::native_pose;
        const auto setup=[] {
            auto memory=clip_fixture();physical_pose(memory);memory.put(0x41000000+p::provider,definition);
            memory.put(base+p::construction_pair,p::construction_pair_prefix);
            memory.put(base+p::construction_pair_release,p::construction_pair_release_prefix);
            memory.put(base+p::construction_pose_retain,p::construction_pose_retain_prefix);
            memory.put(base+p::construction_pose_release,p::construction_pose_release_prefix);return memory;
        };
        auto memory=setup();const auto read=[&](auto at,auto& out){return memory.read(at,out);};
        NativePoseConstructionFunctions functions;
        check(functions.bind(read,base),"native construction derivation and distinct reference interfaces authenticate");
        for(auto entry:{p::construction_pair,p::construction_pair_release,p::construction_pose_retain,p::construction_pose_release}) {
            const auto size=entry==p::construction_pose_retain?13u:16u;
            for(std::uintptr_t byte=0;byte<size;++byte) {
                memory.bytes[base+entry+byte]^=1;
                check(!functions.bind(read,base),"changed physical construction entry prevents invocation");
                memory.bytes[base+entry+byte]^=1;
            }
        }
        for(unsigned fault=0;fault<10;++fault) {
            auto m=setup();const auto r=[&](auto at,auto& out){return m.read(at,out);};
            auto source=read_native_pose_source(r,base,view);check(source.has_value(),"physical construction fixture observed");
            ConstructionCalls calls{m};unsigned uses{};std::uintptr_t init{};
            if(fault==1)calls.available=false;
            if(fault==2)source->provider=foreign;
            if(fault==3)init=1;
            if(fault==4)calls.fail=true;
            if(fault==5)calls.empty=true;
            if(fault==6)calls.wrong_definition=true;
            if(fault==7)calls.change_source=true;
            const auto use=[&](std::uintptr_t at) {
                ++uses;std::array<std::uintptr_t,5> values{};
                std::memcpy(values.data(),reinterpret_cast<const void*>(at),sizeof(values));
                check(values==std::array<std::uintptr_t,5>{owner,provider,definition,init,view},
                      "factory receives native derived provider, physical owner, definition and exact view");
                if(fault==9)m.put(0x41000000+p::provider,foreign);
                return fault!=8;
            };
            check(with_native_pose_construction(r,calls,base,*source,init,use)==(fault==0),
                  "physical construction propagates admitted callback result only");
            const unsigned invoked=(fault>=1 && fault<=3)?0u:1u;
            check(calls.retained==invoked && calls.derived==invoked && calls.pairs_released==invoked &&
                  calls.poses_released==invoked && calls.arguments_valid && uses==((fault==0 || fault>=8)?1u:0u),
                  "every acquired construction reference closes once in native order even on failure");
        }
        auto m=setup();const auto r=[&](auto at,auto& out){return m.read(at,out);};
        const auto source=read_native_pose_source(r,base,view);ConstructionCalls construction{m};Calls calls{m};
        NativeActorExecution execution;
        const auto create=[&](std::uintptr_t at) {
            std::array<std::uintptr_t,5> context_values{};
            std::memcpy(context_values.data(),reinterpret_cast<const void*>(at),sizeof(context_values));
            m.put(at,context_values);calls.input_context_expected=at;
            return execution.create(r,calls,base,asset,at,view);
        };
        check(source && with_native_pose_construction(r,construction,base,*source,0,create),
              "scoped physical construction transfers an actual owned controller through the production factory path");
        check(construction.pairs_released==1 && construction.poses_released==1 && calls.arguments_valid &&
              execution.evaluate(r,calls,evaluation,1.f,1).has_value(),
              "owned controller remains evaluable after temporary construction references close");
        execution.stop();check(execution.release_reference(r,calls),"controller retains its separate normal retirement lifecycle");
    }
    // Exercise standalone asset dispatch through the same owned execution and
    // physical blend path, including native tag retirement after cancellation.
    for(bool extended:{false,true})for(float delta:{0.5f,1.f,2.f}) {
        auto m=clip_fixture(extended);physical_pose(m);tags(m);
        const auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativeActorFunctions functions;NativeActorExecution execution;Calls calls{m};BlendCalls blend{m};
        check(functions.bind_clip(read,base),"standalone clip functions authenticate independently");
        check(execution.create(read,calls,base,asset,context,view) && calls.factory_function==base+a::clip_factory,
              "standalone clip uses its actual factory rather than the actor factory");
        for(std::uint64_t step=1;step<=4;++step) {
            const auto result=execution.evaluate(read,calls,evaluation,delta,step);
            check(result && result->advanced && result->pose==pose &&
                  calls.called_function==base+(extended?a::extended_clip_evaluate:a::clip_evaluate),
                  "native clip time and pose result remain independently observed");
            check(execution.blend_original(read,blend,evaluation,step,0x39000000,0.5f).has_value(),
                  "clip job composes with original physical source in the owning job");
            check(!execution.evaluate(read,calls,evaluation,delta,step) &&
                  !execution.blend_original(read,blend,evaluation,step,0x39000000,0.5f),
                  "duplicate native polling cannot evaluate or compose the clip again");
        }
        m.put(flags,std::uint8_t{1});execution.stop();
        check(!execution.evaluate(read,calls,evaluation,delta,5) && !execution.release_reference(read,calls),
              "cancelled clip cannot evaluate or release pending native tags");
        m.put(flags,std::uint8_t{});
        check(execution.release_reference(read,calls) && calls.releases==1 && calls.arguments_valid && blend.arguments_valid,
              "retired clip releases precisely its factory reference");
    }
    for(auto entry:{a::clip_factory,a::clip_evaluate,a::extended_clip_evaluate,a::destroy}) {
        for(std::uintptr_t byte=0;byte<16;++byte) {
            auto m=clip_fixture();m.bytes[base+entry+byte]^=1;
            NativeActorFunctions functions;
            check(!functions.bind_clip([&](auto at,auto& value){return m.read(at,value);},base),
                  "every changed native clip entry byte refuses the binding");
        }
    }
    for(unsigned fault=0;fault<6;++fault) {
        auto m=clip_fixture();Calls calls{m};NativeActorExecution execution;
        if(fault==0)m.put(asset+a::factory_interface,base+a::factory_interface_type);
        if(fault==1)m.put(base+a::clip_factory_interface_type+a::factory_slot,base+a::factory);
        if(fault==2)m.put(context+a::construction_parameters,parameters);
        if(fault==3)m.put(context+a::construction_view,foreign);
        if(fault==4)m.put(actor,base+a::actor_runtime_types[0]);
        if(fault==5)m.put(base+a::clip_runtime_types[0]+a::evaluate_slot,base+a::ordinary_evaluate);
        const auto read=[&](auto at,auto& value){return m.read(at,value);};
        check(!execution.create(read,calls,base,asset,context,view),
              "wrong factory family, parameters, owner or returned runtime cannot make a clip ready");
        check(calls.creates==(fault<4?0u:1u) && !execution.evaluate(read,calls,evaluation,1.f,1),
              "rejected clip contracts never invoke native evaluation");
    }
    for(bool optimized:{false,true})for(float delta:{0.5f,1.f,2.f}) {
        auto m=fixture(optimized);Calls calls{m};NativeActorExecution execution;
        auto read=[&](auto at,auto& value){return m.read(at,value);};NativeActorFunctions functions;
        check(functions.bind(read,base) && functions.bound(base),"supported entry bytes bind native calls");
        check(execution.create(read,calls,base,asset,context,view),"factory transfers one owned instance");
        check(!execution.create(read,calls,base,asset,context,view) && calls.creates==1,"an owned instance cannot be overwritten");
        for(std::uint64_t step=1;step<=4;++step) {
            const auto result=execution.evaluate(read,calls,evaluation,delta,step);
            check(result && result->pose==pose && result->advanced && result->after_tick==delta*static_cast<float>(step),
                "native tick and opaque pose propagate at 30/60/120 cadence");
            check(!execution.evaluate(read,calls,evaluation,delta,step) && calls.evaluates==step,"duplicate original step cannot double advance");
        }
        check(calls.called_function==base+(optimized?a::optimized_evaluate:a::ordinary_evaluate),"actual returned runtime selects evaluator");
        check(!execution.release_reference(read,calls),"active execution cannot release");
        execution.stop();check(!execution.evaluate(read,calls,evaluation,delta,5),"stop prevents further native evaluation");
        check(execution.release_reference(read,calls) && calls.releases==1 && !execution.controller(),"stopped tagless instance releases its own reference");
        check(!execution.release_reference(read,calls) && calls.releases==1 && calls.arguments_valid,"release is exactly once and uses native arguments");
        check(execution.create(read,calls,base,asset,context,view),"new transaction can own a fresh factory result");
        execution.stop();check(execution.release_reference(read,calls),"repeated transaction closes");
    }
    for(unsigned kind=0;kind<3;++kind) {
        auto m=fixture();Calls calls{m};NativeActorExecution execution;
        m.put(context+a::construction_parameters,parameters);
        if(kind<2) {
            m.put(parameters,base+a::parameters_type);m.put(parameters+a::parameters_interface,base+a::parameters_interface_type);
            m.put(parameters+a::orientation,std::array<float,4>{0,0,0,1});m.put(parameters+a::position,std::array<float,3>{});
            m.put(parameters+a::scale,1.f);m.put(parameters+a::start_tick,0.f);m.put(parameters+a::facing,0.f);
            m.put(parameters+a::mirrored,static_cast<std::uint8_t>(kind));m.put(parameters+a::orientation_valid,std::uint8_t{});
        } else {
            m.put(parameters,base+a::nd_parameters_type);m.put(parameters+a::parameters_interface,base+a::nd_parameters_interface_type);
            m.put(parameters+a::nd_start,0.f);m.put(parameters+a::nd_count,std::uint32_t{});
        }
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        check(execution.create(read,calls,base,asset,context,view),"authenticated native source parameters pass unchanged");
        execution.stop();check(execution.release_reference(read,calls),"typed-parameter instance closes");
    }
    for(unsigned fault=0;fault<16;++fault) {
        auto m=fixture();Calls calls{m};NativeActorExecution execution;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        if(fault==0)m.put(asset,std::uintptr_t{});
        if(fault==1)m.put(asset+a::factory_interface,base+a::parameters_type);
        if(fault==2)m.put(base+a::factory_interface_type+a::factory_slot,base+a::factory+1);
        if(fault==3)m.put(context+a::construction_owner,std::uintptr_t{});
        if(fault==4)m.put(context+a::construction_provider,std::uintptr_t{});
        if(fault==5)m.put(context+a::construction_view,view+8);
        if(fault==6)m.bytes.erase(context+a::construction_parameters);
        if(fault==7)m.put(context+a::construction_parameters,parameters);
        if(fault==8)m.bytes.erase(asset-c::asset_guid_prefix);
        if(fault==9)m.put(context+a::construction_owner,owner+1);
        if(fault==10)m.put(context+a::construction_provider,provider+1);
        if(fault==11)m.put(context+a::construction_parameters,parameters+1);
        if(fault==12)m.bytes.erase(context+a::construction_view);
        if(fault==13)m.put(context+a::construction_definition,std::uintptr_t{});
        if(fault==14)m.put(context+a::construction_definition,definition+1);
        if(fault==15)m.bytes.erase(context+a::construction_definition);
        check(!execution.create(read,calls,base,asset,context,view) && !calls.creates,"invalid factory context never invokes native code");
    }
    for(unsigned fault=0;fault<14;++fault) {
        auto m=fixture();Calls calls{m};NativeActorExecution execution;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        check(execution.create(read,calls,base,asset,context,view),"evaluation negative owns factory reference");
        if(fault==0)m.put(evaluation+a::evaluation_view,view+8);
        if(fault==1)m.put(evaluation+a::evaluation_builder,std::uintptr_t{});
        if(fault==2)m.put(actor,base+a::actor_runtime_types[2]);
        if(fault==3)m.put(actor+c::actor_asset,asset+8);
        if(fault==4)m.put(actor+a::controller_owner,owner+8);
        if(fault==5)m.put(actor+a::controller_provider,provider+8);
        if(fault==6)m.put(actor+a::references,std::int32_t{});
        if(fault==7)m.put(asset-c::asset_guid_prefix,std::array<std::uint32_t,4>{1,2,3,5});
        if(fault==8)m.put(base+a::actor_runtime_types[0]+a::evaluate_slot,base+a::ordinary_evaluate+1);
        if(fault==9)m.put(base+a::actor_runtime_types[0]+a::destroy_slot,base+a::destroy+1);
        if(fault==10)m.put(actor+c::actor_time,std::numeric_limits<float>::quiet_NaN());
        if(fault==11)m.bytes.erase(base+a::null_pose);
        if(fault==12)m.put(actor+a::controller_definition,definition+8);
        if(fault==13)m.bytes.erase(actor+a::controller_definition);
        check(!execution.evaluate(read,calls,evaluation,1.f,1) && !calls.evaluates,"foreign or stale owner cannot advance native pose");
    }
    {
        auto m=fixture(true);Calls calls{m};NativeActorExecution execution;
        m.put(actor+a::controller_provider,provider+8);m.put(actor+a::controller_definition,definition+8);
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        check(execution.create(read,calls,base,asset,context,view),"optimized factory may return a derived provider pair");
        check(execution.evaluate(read,calls,evaluation,1.f,1).has_value(),"derived provider pair evaluates under its retained identity");
        execution.stop();check(execution.release_reference(read,calls),"derived provider pair closes normally");
    }
    for(auto offset:{a::construction_owner,a::construction_provider,a::construction_definition}) {
        auto m=fixture();Calls calls{m};NativeActorExecution execution;unsigned visits{};
        auto read=[&](auto at,auto& value){
            if(at==context+offset && ++visits==2)m.put(at,std::uintptr_t{owner+8});
            return m.read(at,value);
        };
        check(!execution.create(read,calls,base,asset,context,view) && !calls.creates,
            "changed construction pair or owner refuses the factory call");
    }
    for(auto offset:{a::factory,a::ordinary_evaluate,a::optimized_evaluate,a::destroy}) {
        auto m=fixture();m.put(base+offset,std::uint8_t{});NativeActorFunctions functions;
        check(!functions.bind([&](auto at,auto& value){return m.read(at,value);},base),"changed entry prefix refuses invocation binding");
    }
    {
        auto m=fixture();Calls calls{m};NativeActorExecution execution;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        calls.fail_create=true;check(!execution.create(read,calls,base,asset,context,view) && !execution.controller(),"allocation failure leaves no invented instance");
        calls.fail_create=false;check(execution.create(read,calls,base,asset,context,view),"retry can construct after allocation failure");
        calls.no_advance=true;
        auto result=execution.evaluate(read,calls,evaluation,1.f,1);
        check(result && !result->advanced,"pose availability does not fabricate animation advancement");
        calls.produced_pose=empty_pose;check(!execution.evaluate(read,calls,evaluation,1.f,2),"native empty pose is unavailable");
        calls.fail_evaluate=true;check(!execution.evaluate(read,calls,evaluation,1.f,3),"bad native return quarantines instance");
        check(execution.state()==NativeActorExecutionState::fault,"failed evaluation never reports readiness");
        check(execution.release_reference(read,calls) && calls.releases==1,"a known intact reference can retire after failed evaluation");
    }
    for(unsigned scenario=0;scenario<9;++scenario) {
        auto m=fixture();tags(m);Calls calls{m};NativeActorExecution execution;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        check(execution.create(read,calls,base,asset,context,view),"tagged actor owns lifetime");execution.stop();
        if(scenario==0)m.put(flags,std::uint8_t{2});
        if(scenario==1)m.put(previous,std::uint8_t{2});
        if(scenario==2)m.put(collection+a::tag_advanced,std::uint8_t{1});
        if(scenario==3 || scenario==4) {
            m.put(queue+(scenario==3?a::tag_queue_queued:a::tag_queue_active),collection);
            m.put(queue+(scenario==3?a::tag_queue_queued_tail:a::tag_queue_active_tail),collection);
        }
        if(scenario==5)m.put(collection+a::tag_queued_next,foreign);
        if(scenario==6)m.put(collection+a::tag_active_next,foreign);
        if(scenario==7)m.put(flags,std::uint8_t{3}); // Native exit can re-arm kind2 tags.
        if(scenario==8)m.put(flags,std::uint8_t{4});
        check(native_actor_tag_retirement(read,base,actor)==NativeTagRetirement::pending,"native tag work remains pending after stop");
        check(!execution.release_reference(read,calls) && !calls.releases,"pending tag work retains actor for commitment attribution");
        tags(m);check(execution.release_reference(read,calls) && calls.releases==1,"native retirement allows release without flag writes");
    }
    {
        auto m=fixture();tags(m);m.put(queue+a::tag_queue_active,foreign);m.put(queue+a::tag_queue_active_tail,foreign);
        m.put(foreign+a::tag_active_next,std::uintptr_t{});
        check(native_actor_tag_retirement([&](auto at,auto& value){return m.read(at,value);},base,actor)==NativeTagRetirement::retired,
            "unrelated active events do not require draining another actor");
        m.put(foreign+a::tag_active_next,foreign);
        check(native_actor_tag_retirement([&](auto at,auto& value){return m.read(at,value);},base,actor)==NativeTagRetirement::unknown,"cyclic queue cannot prove retirement");
    }
    {
        auto m=fixture();tags(m);std::size_t reads{};
        check(native_actor_tag_retirement([&](auto at,auto& value){++reads;return m.read(at,value);},base,actor)==NativeTagRetirement::retired,"empty owned queues are retired");
        for(std::size_t failure=1;failure<=reads;++failure) {
            std::size_t call{};
            check(native_actor_tag_retirement([&](auto at,auto& value){return ++call!=failure && m.read(at,value);},base,actor)==NativeTagRetirement::unknown,
                "every interrupted retirement read remains unknown");
        }
    }
    for(unsigned fault=0;fault<9;++fault) {
        auto m=fixture();tags(m);
        if(fault==0)m.put(bundle+a::tag_bundle_alternative_queue,foreign);
        if(fault==1)m.put(bundle+a::tag_bundle_end,entries+65*sizeof(std::uintptr_t));
        if(fault==2)m.put(bundle+a::tag_bundle_end,entries+1);
        if(fault==3)m.put(collection+a::tag_collection_queue,foreign);
        if(fault==4)m.put(collection+a::tag_collection_count,std::uint32_t{65});
        if(fault==5)m.put(flags,std::uint8_t{8});
        if(fault==6)m.put(collection+a::tag_advanced,std::uint8_t{2});
        if(fault==7)m.put(queue+a::tag_queue_queued_tail,collection);
        if(fault==8){m.put(bundle+a::tag_bundle_end,entries+2*sizeof(std::uintptr_t));m.put(entries+sizeof(std::uintptr_t),collection);}
        check(native_actor_tag_retirement([&](auto at,auto& value){return m.read(at,value);},base,actor)==NativeTagRetirement::unknown,
            "unsupported queues, malformed lists and phases cannot prove retirement");
    }
    {
        auto m=fixture();tags(m);std::map<std::uintptr_t,unsigned> reads;
        native_actor_tag_retirement([&](auto at,auto& value){++reads[at];return m.read(at,value);},base,actor);
        for(const auto& entry:reads)if(entry.second>1) {
            const auto target=entry.first;unsigned count{};
            check(native_actor_tag_retirement([&](auto at,auto& value){
                const bool valid=m.read(at,value);
                if(valid && at==target && ++count==2)*reinterpret_cast<unsigned char*>(&value)^=1;
                return valid;
            },base,actor)==NativeTagRetirement::unknown,"changed repeated retirement identity stays unknown");
        }
    }
    {
        namespace p=game::build::v20260929::native_pose;
        for(unsigned fault=0;fault<15;++fault) {
            auto memory=fixture();physical_pose(memory);trajectory_sets(memory);
            Calls calls{memory};BlendCalls blend{memory};
            const auto read=[&](auto at,auto& value){return memory.read(at,value);};
            NativeActorExecution execution;
            check(execution.create(read,calls,base,asset,context,view) &&
                  execution.evaluate(read,calls,evaluation,1.f,1).has_value(),"masked composition owns current native job");
            if(fault==1)memory.put(definition,base+p::trajectory_definition_type+8);
            if(fault==2)memory.put(provider+p::provider_channel_count,std::uint32_t{4097});
            if(fault==3)memory.put(provider+p::provider_channel_count,std::uint32_t{0});
            if(fault==4)memory.put(definition+p::trajectory_descriptor_fields[0],std::int32_t{-1});
            if(fault==5)memory.put(definition+p::trajectory_descriptor_fields[1],std::int32_t{4});
            if(fault==6)memory.put(provider+p::provider_channels+1,std::uint8_t{0});
            if(fault==7)memory.put(provider+p::provider_channels+2,std::uint8_t{1});
            if(fault==8)memory.put(base+p::trajectory_definition_type+p::trajectory_descriptor_slots[1],foreign);
            if(fault==9)memory.bytes.erase(definition+p::trajectory_descriptor_fields[0]+19);
            if(fault==10)blend.trajectory_available=false;
            if(fault==11)blend.change_trajectory=true;
            if(fault==12)blend.change_owner=true;
            if(fault==13)blend.change_physical=true;
            if(fault==14)blend.fail=true;
            const auto output=execution.blend_original(read,blend,evaluation,1,0x39000000,.5f,true);
            check(output.has_value()==(fault==0),"only authenticated unchanged trajectory composition succeeds");
            check(!blend.blends && blend.masked_blends==((fault==0 || fault>=11)?1u:0u),
                  "masked request never falls back to unrestricted composition");
            check(blend.arguments_valid,"masked job receives exact owned inputs and native set indices");
            check(!execution.blend_original(read,blend,evaluation,1,0x39000000,.5f,true),
                  "duplicate polling cannot retry masked construction or refusal");
        }
        auto memory=fixture();trajectory_sets(memory);
        unsigned reads{};
        const auto changing=[&](auto at,auto& value) {
            const bool ok=memory.read(at,value);
            if(at==definition+p::trajectory_descriptor_fields[1] && ++reads==1)
                memory.put(definition+p::trajectory_descriptor_fields[0],std::int32_t{3});
            return ok;
        };
        check(!read_native_pose_trajectory_sets(changing,base,{provider,definition}),
              "descriptor replacement between snapshots refuses");
        const std::array mask_entries{p::blend_masked,p::mask_construct,p::mask_destroy,p::mask_evaluate,
            p::mask_kernel,p::trajectory_descriptor,p::delta_descriptor};
        const std::array prefixes{p::blend_masked_prefix,p::mask_construct_prefix,p::mask_destroy_prefix,
            p::mask_evaluate_prefix,p::mask_kernel_prefix,p::trajectory_descriptor_prefix,p::delta_descriptor_prefix};
        memory.put(base+p::mask_type+p::mask_evaluate_slot,base+p::mask_evaluate);
        memory.put(base+p::mask_type+p::mask_kind_slot,base+p::mask_kind);
        memory.put(base+p::mask_kind,p::mask_kind_prefix);
        memory.put(base+p::blend_pair,p::blend_pair_prefix);
        for(std::size_t i=0;i<mask_entries.size();++i)memory.put(base+mask_entries[i],prefixes[i]);
        const auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePoseBlendFunctions functions;
        check(functions.bind(read,base) && functions.trajectory_bound(base),"complete masked path authenticates");
        for(auto slot:{p::mask_evaluate_slot,p::mask_kind_slot}) {
            memory.bytes[base+p::mask_type+slot]^=1;
            check(functions.bind(read,base) && !functions.trajectory_bound(base),
                  "changed native mask virtual dispatch refuses");
            memory.bytes[base+p::mask_type+slot]^=1;
        }
        for(std::size_t byte=0;byte<p::mask_kind_prefix.size();++byte) {
            memory.bytes[base+p::mask_kind+byte]^=1;
            check(functions.bind(read,base) && !functions.trajectory_bound(base),"changed mask output kind refuses");
            memory.bytes[base+p::mask_kind+byte]^=1;
        }
        for(auto entry:mask_entries)for(std::size_t byte=0;byte<16;++byte) {
            memory.bytes[base+entry+byte]^=1;
            check(functions.bind(read,base) && !functions.trajectory_bound(base),
                  "every changed optional native byte disables masked calls but preserves ordinary blending");
            memory.bytes[base+entry+byte]^=1;
        }
    }
    return checks;
}
}
