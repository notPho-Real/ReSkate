#pragma once
#include "native_clip_parent_pose_tests.h"
#include "Engine/Game/Skater/native_pose_live_reflection.h"

namespace dingosdk::arcade_mode::native_pose_live_reflection_test {
using namespace native_clip_parent_pose_test;
struct Mirror {
    Memory& memory;
    unsigned mirrors{},fault{};
    bool available=true,valid=true;
    static constexpr std::uintptr_t result_job=0x4f000000;
    bool bound(std::uintptr_t image) const {return available && image==base;}
    bool mirror_generic(std::uintptr_t actual_builder,std::uintptr_t input,
                const NativePoseReflectionProfile& native_profile,std::uintptr_t& result) {
        ++mirrors;valid&=actual_builder==builder && input==original_job &&
            native_profile.trajectory_joint==1 && native_profile.joint_count==16 &&
            native_profile.descriptors[1][3]==43;
        result=fault==2?input:result_job;memory.put(result,std::uint32_t{1});
        if(fault==3)memory.put(0x41000000+p::provider,foreign);
        if(fault==4)memory.put(builder+f::scratch_cursor,builder+8);
        if(fault==5)memory.put(provider+p::provider_channels+1,std::uint8_t{0});
        if(fault==6)memory.put(definition+p::trajectory_descriptor_fields[1],std::array<std::int32_t,5>{2,0,0,44,2});
        return fault!=1;
    }
};
struct Calls {
    native_clip_pose_test::PoseCalls construction;
    BlendCalls blend;
    Mirror mirror;
    ParentCalls parent;
    JobCalls parent_job;
    explicit Calls(Memory& memory):construction{&memory},blend{memory},mirror{memory},
        parent{memory},parent_job{memory} {
        construction.prepare_exclusion=false;
        blend.expected_second=converted_pose;blend.expected_provider=provider;blend.expected_weight=1.f;
        parent_job.expected_input=Mirror::result_job;
    }
    bool bound(std::uintptr_t image) const {return image==base;}
};
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool value,const char* why) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL live pose reflection: %s\n",why);std::exit(1);}
    };
    for(const auto policy:{NativePoseParentPolicy::convert,NativePoseParentPolicy::inherit})
    for(unsigned fault=0;fault<=25;++fault) {
        const bool convert=policy==NativePoseParentPolicy::convert;
        auto memory=seed();
        namespace q=game::build::v20260929::pose_reflection;
        for(const auto& pin:q::contracts)memory.put(base+pin.rva,pin.bytes);
        constexpr std::array slots{q::mirror_map_slot,q::mirror_flags_slot,q::mirror_types_slot,q::rig_slot};
        constexpr std::array methods{q::mirror_map_getter,q::mirror_flags_getter,q::mirror_types_getter,q::rig_getter};
        constexpr std::array fields{q::mirror_map,q::mirror_flags,q::mirror_types,q::rig};
        constexpr std::array<std::uintptr_t,4> targets{0x71000000,0x72000000,0x73000000,0x74000000};
        for(unsigned i=0;i<4;++i) {
            memory.put(base+p::trajectory_definition_type+slots[i],base+methods[i]);
            memory.put(definition+fields[i],targets[i]);
        }
        memory.put(targets[3]+q::rig_trajectory_joint,std::int32_t{1});
        memory.put(targets[3]+q::rig_joint_count,std::int32_t{16});
        for(std::int32_t i=40;i<46;++i)memory.put(targets[0]+static_cast<unsigned>(i)*4,i);
        memory.put(definition+p::trajectory_descriptor_fields[0],std::array<std::int32_t,5>{1,0,0,40,3});
        memory.put(definition+p::trajectory_descriptor_fields[1],std::array<std::int32_t,5>{2,0,0,43,3});
        Calls calls(memory);NativePoseLiveReflection operation;
        if(!convert)calls.blend.expected_second=Mirror::result_job;
        auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePoseSubmissionBinding binding;check(binding.bind(read,base),"native submission pins bind");
        bool active=fault!=1;auto current=[&]{return active;};
        if(fault==2)calls.parent.available=false;
        if(fault==3)calls.parent_job.available=false;
        if(fault==4)calls.mirror.available=false;
        if(fault==5)memory.put(config_asset-c::asset_guid_prefix,std::array<std::uint32_t,4>{});
        if(fault==6)calls.parent.fault=1;
        if(fault>=7 && fault<=11)calls.mirror.fault=fault-6;
        if(fault>=12 && fault<=15)calls.parent_job.fault=fault-11;
        if(fault==16)calls.blend.fail=true;
        if(fault==17)calls.construction.fail=true;
        if(fault==19)memory.put(builder+f::scratch_cursor,builder+8);
        if(fault==20)memory.bytes.erase(base+q::mirror_kernel);
        if(fault==21)memory.put(targets[0]+40*4,std::int32_t{41});
        if(fault==22)memory.put(definition+p::trajectory_descriptor_fields[0],std::array<std::int32_t,5>{1,0,0,15,3});
        if(fault==23)calls.blend.trajectory_available=false;
        if(fault==24)calls.mirror.fault=6;
        for(std::uint64_t serial=1;serial<=(fault?1u:4u);++serial) {
            unsigned originals{};std::uintptr_t submitted{};
            const auto previous_parent_releases=calls.parent.releases;
            const auto previous_pair_releases=calls.construction.pair_releases;
            const auto previous_pose_releases=calls.construction.pose_releases;
            const auto original=[&](auto out,auto actual_builder,auto job,auto actual_owner,auto actual_view,auto actual_profile) {
                ++originals;submitted=job;
                check(out==output && actual_builder==builder && actual_owner==owner &&
                      actual_view==view && actual_profile==profile,"original destination and submission arguments survive");
                if(job!=original_job)check(calls.parent.releases==previous_parent_releases &&
                    calls.construction.pair_releases==previous_pair_releases &&
                    calls.construction.pose_releases==previous_pose_releases,
                    "configuration and derived provider survive until original submission returns");
                if(fault==18)active=false;
                return out;
            };
            NativePoseContinuation continuation(read,original,current,binding,base,
                base+p::submit_call_sites[0]+5,view,{output,builder,original_job,owner,view,profile});
            const auto result=operation.compose(read,calls,current,base,view,serial,
                config_asset,config_guid,continuation,fault==25?static_cast<NativePoseParentPolicy>(99):policy);
            const bool composed=!fault || fault==18 || (!convert && (fault==3 || (fault>=12 && fault<=15)));
            if(result.submission.composed!=composed)std::fprintf(stderr,
                "reflection fault=%u prepared=%u mirrored=%u converted=%u retired=%u\n",
                fault,unsigned(result.prepared),unsigned(result.mirrored),unsigned(result.parent_converted),unsigned(result.retired));
            check(originals==1 && result.submission.composed==composed &&
                  submitted==(composed?calls.blend.output:original_job),"unavailable transformation forwards the original exactly once");
            check(result.retired && operation.empty(),"known native ownership retires after success or cancellation");
            const bool source_current=fault!=1 && fault!=9 && (fault!=13 || !convert) && fault!=18;
            check(result.submission.source_current_after_return==source_current,
                  "original ownership survives a declined transform but not provider or owner replacement");
            check(calls.construction.retains==calls.construction.pose_releases &&
                  calls.construction.derives==calls.construction.pair_releases &&
                  calls.parent.creates==calls.parent.releases,"native ownership is balanced");
            check(calls.construction.arguments_valid && calls.blend.arguments_valid &&
                  calls.mirror.valid && calls.parent.valid && calls.parent_job.valid,
                  "operations use the live original, scoped provider and exact parent configuration");
            if(composed)check(result.parent_policy==policy && result.parent_satisfied() &&
                result.parent_converted==convert,"inherited frames do not fabricate parent conversion");
            if(!convert)check(!calls.parent_job.converts,"inheritance never invokes parent conversion");
            if(!fault) {
                const auto mirrors=calls.mirror.mirrors;
                NativePoseContinuation duplicate(read,original,current,binding,base,
                    base+p::submit_call_sites[0]+5,view,{output,builder,original_job,owner,view,profile});
                const auto again=operation.compose(read,calls,current,base,view,serial,
                    config_asset,config_guid,duplicate,policy);
                check(!again.submission.composed && again.retired && calls.mirror.mirrors==mirrors,
                    "duplicate native job cannot reflect twice");
            }
        }
    }
    return checks;
}
}
