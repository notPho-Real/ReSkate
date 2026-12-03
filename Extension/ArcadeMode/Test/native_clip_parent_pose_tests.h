#pragma once
#include "native_clip_pose_tests.h"
#include "native_clip_parent_activity_tests.h"

namespace dingosdk::arcade_mode::native_clip_parent_pose_test {
using namespace native_actor_execution_test;
namespace p=game::build::v20260929::native_pose;
namespace f=game::build::v20260929::pose_parent_frame;
inline constexpr std::uintptr_t config_asset=0x61000000,config_controller=0x62000000,
    configuration=0x63000000,fixups=0x64000000,node=0x65000000,converted_pose=0x66000000,
    profile=0x47000000,output=0x48000000,original_job=0x39000000;
inline constexpr std::array<std::uint32_t,4> config_guid{9,8,7,6};
struct ParentCalls {
    Memory& m;
    unsigned creates{},releases{},destroys{},fault{};
    bool available=true,valid=true;
    bool bound(std::uintptr_t image) const {return available && image==base;}
    template<class T> static void local(void* at,std::uintptr_t offset,const T& value) {
        std::memcpy(static_cast<unsigned char*>(at)+offset,&value,sizeof(value));
    }
    bool construct_asset(void* at) {
        local(at,0,base+f::asset_type);local(at,a::factory_interface,base+f::asset_interface_type);return true;
    }
    bool retain_config(void* at,std::uintptr_t value) {
        valid&=value==config_asset;local(at,f::asset_config,value);return true;
    }
    bool create(void* at,std::uintptr_t context_address,std::uintptr_t& result) {
        ++creates;std::array<std::uintptr_t,5> args{};
        std::memcpy(args.data(),reinterpret_cast<const void*>(context_address),sizeof(args));
        valid&=args==std::array<std::uintptr_t,5>{owner,provider,definition,0,view};
        m.put(config_controller,base+f::controller_type);m.put(config_controller+a::references,std::int32_t{1});
        m.put(config_controller+f::controller_asset,reinterpret_cast<std::uintptr_t>(at));
        m.put(config_controller+f::controller_child,std::uintptr_t{});
        m.put(config_controller+a::controller_owner,owner);m.put(config_controller+a::controller_provider,provider);
        m.put(config_controller+a::controller_definition,definition);
        m.put(config_controller+f::controller_config,configuration);
        m.put(configuration,base+f::configuration_type);m.put(configuration+a::references,std::int32_t{1});
        m.put(configuration+f::config_parent,std::int32_t{5});
        m.put(configuration+f::config_activity,std::int32_t{30});
        m.put(configuration+f::config_child_count,std::uint32_t{1});
        const auto head=configuration+f::config_children;
        m.put(head+f::child_next,node);m.put(head+f::child_previous,node);
        m.put(node+f::child_previous,head);m.put(node+f::child_next,head);
        m.put(node+f::child_joint,std::int32_t{7});
        if(fault==1)m.put(configuration+f::config_parent,std::int32_t{-1});
        result=config_controller;return true;
    }
    void release(std::uintptr_t value) {++releases;valid&=value==config_controller;}
    void destroy_asset(void*) {++destroys;valid&=releases==destroys;}
};
struct JobCalls {
    Memory& m;
    unsigned converts{},fault{};
    bool available=true,valid=true;
    std::uintptr_t expected_input=pose;
    bool bound(std::uintptr_t image) const {return available && image==base;}
    bool convert(std::uintptr_t actual_builder,std::uintptr_t input,std::uintptr_t config,std::uintptr_t& out) {
        ++converts;valid&=actual_builder==builder && input==expected_input && config==configuration;
        out=converted_pose;m.put(out,std::uint32_t{1});
        if(fault==2)m.put(0x41000000+p::provider,foreign);
        if(fault==3)out=input;
        if(fault==4)m.put(configuration+f::config_parent,std::int32_t{6});
        return fault!=1;
    }
};
struct ActorCalls:native_clip_pose_test::ActorCalls {
    explicit ActorCalls(Memory& memory):native_clip_pose_test::ActorCalls{memory} {}
    bool create(std::uintptr_t function,std::uintptr_t input,std::uintptr_t context_address,std::uintptr_t& out) {
        native_clip_mapping_test::mapping(memory,native_clip_mapping_test::old_map,true);
        memory.put(actor+a::clip_mapping_slot,native_clip_mapping_test::old_map);
        return native_clip_pose_test::ActorCalls::create(function,input,context_address,out);
    }
};
struct Calls {
    ActorCalls actor;
    ClipParameterCalls parameters;
    native_clip_pose_test::PoseCalls construction;
    BlendCalls blend;
    MirrorCalls mirror;
    native_clip_parent_activity_test::Calls mapping;
    ParentCalls parent;
    JobCalls parent_job;
    explicit Calls(Memory& m):actor{m},construction{&m},blend{m},mirror{m},mapping{m},parent{m},parent_job{m} {
        construction.prepare_exclusion=true;blend.expected_second=converted_pose;
    }
    bool bound(std::uintptr_t image) const {return image==base;}
};
inline Memory seed() {
    namespace e=game::build::v20260929::effects;
    namespace map=native_clip_mapping_test;
    auto m=clip_fixture();physical_pose(m);trajectory_sets(m);map::seed(m,false);
    native_clip_parent_activity_test::seed_activity(m);
    m.put(0x41000000+p::provider,definition);
    m.put(asset+a::asset_tag_collection,std::uintptr_t{});m.put(asset+e::asset_compartment,std::uint16_t{6});
    m.put(map::data,base+0x1000);m.put(map::resource_mapping,base+0x2000);
    m.put(map::resource+a::clip_resource_runtime,std::uintptr_t{0x54000000});
    m.put(0x54000000,base+0x3000);
    m.put(base+p::submit,p::submit_prefix);
    for(std::size_t i=0;i<p::submit_call_sites.size();++i)m.put(base+p::submit_call_sites[i],p::submit_call_prefixes[i]);
    m.put(profile,std::array<unsigned char,p::submit_profile_size>{});m.put(profile,base+p::submit_profile_type);
    m.put(0x46000000,std::uint32_t{1});m.put(builder+f::scratch_cursor,std::uintptr_t{});
    m.put(config_asset,base+f::config_asset_type);m.put(config_asset-c::asset_guid_prefix,config_guid);
    m.put(config_asset+f::config_deck,std::uintptr_t{0x67000000});
    m.put(config_asset+f::config_fixups,fixups);m.put(fixups-f::array_count_prefix,std::uint32_t{1});
    m.put(fixups,std::uintptr_t{0x68000000});
    m.put(base+f::controller_type+f::destroy_slot,base+f::controller_destroy);
    return m;
}
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool value,const char* why) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL parent clip transaction: %s\n",why);std::exit(1);}
    };
    for(unsigned hz:{30u,60u,120u})for(bool mirrored:{false,true})for(bool hold_sample:{false,true})for(bool bounded:{false,true})for(unsigned fault=0;fault<=14;++fault) {
        auto m=seed();Calls calls(m);NativeClipPoseSampler sampler;
        auto read=[&](auto at,auto& value){return m.read(at,value);};
        NativePoseSubmissionBinding binding;
        check(binding.bind(read,base),"real submission boundary binds");
        calls.parent_job.expected_input=mirrored?calls.mirror.output:pose;
        if(fault==1)calls.parent.available=false;
        if(fault==2)calls.parent_job.available=false;
        if(fault==3)m.put(config_asset-c::asset_guid_prefix,std::array<std::uint32_t,4>{1,1,1,1});
        if(fault==4)calls.parent.fault=1;
        if(fault==5)calls.mapping.fault=11;
        if(fault==6)calls.actor.fault=hold_sample?7:2;
        if(fault>=7 && fault<=10)calls.parent_job.fault=fault-6;
        if(fault==11)calls.blend.fail=true;
        if(fault==12)m.put(builder+f::scratch_cursor,builder+8);
        float phase=hold_sample?34.f:10.f;
        for(std::uint64_t serial=1;serial<=(fault?1u:3u);++serial) {
            auto actor_releases=calls.actor.releases,parent_releases=calls.parent.releases;
            unsigned originals{};std::uintptr_t submitted{};
            bool active=true;auto current=[&]{return active;};
            const auto original=[&](auto out,auto actual_builder,auto job,auto actual_owner,auto actual_view,auto actual_profile) {
                ++originals;submitted=job;
                check(calls.actor.releases==actor_releases && calls.parent.releases==parent_releases,
                      "both native controllers survive through the original physical submission");
                check(out==output && actual_builder==builder && actual_owner==owner && actual_view==view && actual_profile==profile,
                      "submission preserves all original arguments except its composed job");
                if(fault==13)active=false;
                return out;
            };
            NativePoseContinuation continuation(read,original,current,binding,base,
                base+p::submit_call_sites[0]+5,view,{output,builder,original_job,owner,view,profile});
            NativeClipPoseRequest request{{1,2,3,4},phase,.5f,mirrored,6,false,true,true,config_guid};
            request.hold_sample=hold_sample;
            const float clip_delta=hold_sample?0.f:(bounded?.25f:60.f/static_cast<float>(hz));
            if(bounded)request.end_tick=phase+clip_delta;
            if(fault==14)request.authored_channels_only=false;
            const float delta=60.f/static_cast<float>(hz);
            const auto result=sampler.sample(read,calls,base,view,delta,serial,request,continuation,
                []{return asset;},config_asset);
            const bool composed=fault==0 || fault==13;
            if(originals!=1 || result.submission.composed!=composed || submitted!=(composed?calls.blend.output:original_job))
                std::fprintf(stderr,"parent sampler case: hz=%u mirror=%u fault=%u serial=%llu stage=%u prepared=%u converted=%u composed=%u originals=%u\n",
                    hz,unsigned(mirrored),fault,static_cast<unsigned long long>(serial),result.stage,unsigned(result.parent_prepared),
                    unsigned(result.parent_converted),unsigned(result.submission.composed),originals);
            check(originals==1 && result.submission.composed==composed &&
                  submitted==(composed?calls.blend.output:original_job),"failure forwards the unchanged original job exactly once");
            check(result.retired && sampler.empty(),"all known ownership retires after the original returns, including owner loss");
            check(result.submission.source_current_after_return==(fault!=8 && fault!=13),
                  "unchanged original ownership is distinct from successful clip composition");
            check(calls.actor.arguments_valid && calls.construction.arguments_valid && calls.blend.arguments_valid &&
                  calls.mirror.arguments_valid && calls.mapping.valid && calls.parent.valid && calls.parent_job.valid,
                  "construction and conversion use the same source definition, owner and native inputs");
            if(!fault) {
                check(result.parent_prepared && result.parent_converted && result.parent_index==5 &&
                      result.constructed && result.advanced==!hold_sample && result.held==hold_sample &&
                      result.tagless && result.after==phase+clip_delta && calls.actor.evaluated_delta==clip_delta,
                      "native conversion follows the verified advancing or held clip before submission");
                check(calls.parent.creates==serial && calls.parent.releases==serial && calls.parent.destroys==serial &&
                      calls.parent_job.converts==serial && calls.construction.derives==2*serial,
                      "every job owns and retires its configuration without persistent native pointers");
                const auto before=calls.parent_job.converts;
                actor_releases=calls.actor.releases;parent_releases=calls.parent.releases;
                NativePoseContinuation duplicate(read,original,current,binding,base,
                    base+p::submit_call_sites[0]+5,view,{output,builder,original_job,owner,view,profile});
                const auto repeated=sampler.sample(read,calls,base,view,delta,serial,request,duplicate,
                    []{return asset;},config_asset);
                check(!repeated.submission.composed && repeated.retired && calls.parent_job.converts==before,
                      "duplicate native polling cannot repeat the owned clip transaction");
            }
            if(!fault)phase=result.after;
        }
    }
    for(unsigned fault=0;fault<3;++fault) {
        auto m=seed();auto read=[&](auto at,auto& value){return m.read(at,value);};
        native_actor_execution_test::Calls actor_calls{m};NativeActorExecution execution;
        native_clip_parent_activity_test::Calls maps(m);ParentCalls parent_calls{m};JobCalls jobs{m};
        NativePoseParentFrameConfiguration parent;
        const std::array<std::uintptr_t,5> construction{owner,provider,definition,0,view};
        const auto address=reinterpret_cast<std::uintptr_t>(construction.data());
        auto constructing=[&](auto at,auto& value) {
            return native_clip_pose_detail::local_read(at,value,address,sizeof(construction)) || read(at,value);
        };
        auto current=[](){return true;};
        check(parent.open(constructing,parent_calls,current,base,config_asset,config_guid,address,view),
              "direct actor fixture initializes the native configuration");
        check(execution.create(read,actor_calls,base,asset,context,view) &&
              execution.use_authored_clip_channels(read,maps,16) &&
              execution.evaluate(read,actor_calls,evaluation,1.f,1).has_value(),
              "direct actor fixture evaluates with selective parent activity");
        BlendCalls blend{m};
        check(!execution.blend_original(read,blend,evaluation,1,original_job,.5f) && !blend.blends,
              "selective parent activity cannot bypass its required conversion");
        if(fault==1) {
            m.put(evaluation+a::evaluation_builder,foreign);m.put(foreign+f::scratch_cursor,std::uintptr_t{});
        }
        if(fault==2)m.put(evaluation+a::evaluation_view,foreign);
        const auto converted=execution.convert_parent_current(read,jobs,parent,evaluation,1);
        check(converted.has_value()==(fault==0) && jobs.converts==(fault==0?1u:0u),
              "conversion uses the exact builder and view that evaluated its clip");
        if(!fault) {
            MirrorCalls mirror{m};
            check(!execution.mirror_current(read,mirror,evaluation,1) && !mirror.mirrors,
                  "mirroring cannot reorder a completed parent conversion");
            check(!execution.convert_parent_current(read,jobs,parent,evaluation,1) && jobs.converts==1,
                  "an evaluated actor cannot convert its parent twice");
            blend.expected_second=converted_pose;
            check(execution.blend_original(read,blend,evaluation,1,original_job,.5f).has_value() && blend.arguments_valid,
                  "the converted opaque result reaches the original blend");
        }
        execution.stop();check(execution.release_reference(read,actor_calls) && parent.close(read,parent_calls),
                              "direct actor fixture retires known ownership after submission scope");
    }
    std::printf("parent clip transaction: %u checks passed\n",checks);return checks;
}
}
