// Compile and exercise the actual worker adapter. Native functions are replaced
// only at the hook service boundary; no game or controller input is involved.
#include "Extension/Skater/native_animation_jobs.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace fixture {
using namespace dingosdk;
using namespace dingosdk::native_animation_jobs;
unsigned checks{},visits{},submits{},batch_calls{},unload_calls{},mode{},route{};
bool interested=true,owner_available=true,known_image{};
unsigned hook_preparations{};
NoBailSkater owner;
std::uintptr_t expected_batch{},expected_view{},expected_pose{},expected_caller{};
void check(bool value,const char* message) {
    ++checks;if(!value){std::fprintf(stderr,"FAIL animation worker: %s\n",message);std::exit(1);}
}
bool wants() noexcept {return interested;}
void visit(const Job& job,Submission& submission) noexcept {
    ++visits;
    check(job.owner==owner && job.native.view==expected_view && job.native.delta==1.f && job.serial && job.level_epoch,
          "actual adapter binds original local owner, native time and job serial");
    check(current_job(job),"property service authenticates this exact owning job");
    auto stale=job;++stale.serial;check(!current_job(stale),"changed serial refuses a property operation");
    stale=job;++stale.level_epoch;check(!current_job(stale),"changed residency epoch refuses a property operation");
    stale=job;++stale.owner.entity;check(!current_job(stale),"foreign owner refuses a property operation");
    stale=job;stale.native.view+=8;check(!current_job(stale),"foreign animation view refuses a property operation");
    NativeBoolPairCommit pair;
    const std::array<NativeBoolChange,2> changes{{{{1,2,3,4},false,true},{{5,6,7,8},true,false}}};
    auto foreign=job;++foreign.serial;
    const auto refused=commit_bool_pair(pair,foreign,{nullptr,nullptr},changes,1);
    check(!refused.attempted() && !refused.prepared && pair.available(),
          "actual property adapter refuses a foreign pair before lookup or publication");
    check(!commit_bool_pair(pair,job,{nullptr,nullptr},changes,1).attempted(),
          "returning to the current job cannot retry the refused original pair");
    check(!commit_bool_pair(pair,job,{nullptr,nullptr},changes,2).attempted(),
          "missing resident names refuse both writes through the actual adapter");
    NativeBoolPairCommit retained;
    const std::array<NativeBoolChange,2> targets{{{{1,2,3,4},false,false},{{5,6,7,8},true,true}}};
    const auto unowned=retain_bool_pair(retained,foreign,{nullptr,nullptr},targets,1);
    check(!unowned.complete && !unowned.attempted() && !unowned.prepared,
          "read-only pair verification still requires the exact borrowed job");
    check(!retain_bool_pair(retained,job,{nullptr,nullptr},targets,1).complete &&
          !retain_bool_pair(retained,job,{nullptr,nullptr},targets,2).complete,
          "retention cannot replay a serial or invent missing occupied properties");
    struct OriginalOnly final:Submission {
        unsigned calls{};
        NativePoseSubmissionResult finish(void*,Compose) noexcept override {++calls;return {0x90000,false,false};}
    } reflection_original;
    NativePoseLiveReflection reflection;
    const auto no_reflection=reflect_original(reflection,foreign,reflection_original,"configuration",{1,2,3,4});
    check(!no_reflection.prepared && !no_reflection.submission.composed &&
          no_reflection.retired && reflection_original.calls==1,
          "foreign native job cannot enter live pose reflection or retain ownership");
    OriginalOnly transition_original;
    NativeClipPoseSampler transition_sampler;NativePoseLiveReflection transition_reflection;
    NativeClipPoseRequest transition_request;transition_request.lookup_compartment=6;
    const auto no_transition=sample_clip_from_reflected_original(transition_sampler,transition_reflection,
        foreign,transition_original,"clip",transition_request,"configuration",{1,2,3,4});
    check(!no_transition.clip.constructed && !no_transition.clip.submission.composed &&
          !no_transition.source.prepared && !no_transition.source.submission.composed &&
          no_transition.clip.retired && no_transition.source.retired && transition_original.calls==1,
          "foreign reverse transition forwards once without fabricating source or clip composition");
    if(mode==4)interested=false;
    if(mode==4)check(!current_job(job),"OFF closes property access before the original submission");
    if(mode!=5) {
        const auto first=submission.finish();
        check(first.native_result==0x90000 && !first.composed,"unsupported source forwards the original native result");
        check(submission.finish().native_result==first.native_result,"repeated callback finish returns the same native result");
    }
}
unsigned graph_visits{},graph_calls{},graph_observations{},graph_mode{};
std::uintptr_t graph_controller{},graph_context{},graph_output{};
void graph_visit(const Graph& graph) noexcept {
    ++graph_visits;
    if(graph_mode==4) {
        check(!current_graph(graph) && current_job(graph.job) && graph.observed.view!=graph.job.native.view,
              "foreign graph is explicitly unattributed while its outer job remains known");
        check(!graph_mirroring(graph,{1,2,3,4}),"foreign view never acquires graph mutation authority");
        return;
    }
    check(current_graph(graph) && current_job(graph.job),"graph callback borrows authenticated job ownership");
    check(graph.observed.controller==graph_controller && graph.context==graph_context &&
          graph.observed.view==expected_view,"graph keeps the native evaluation view and instance");
    const auto copy=graph;
    check(!current_graph(copy) && !graph_mirroring(copy,{1,2,3,4}),
          "a copied graph cannot retain borrowed callback authority");
    NativeStateFlowMirrorCommit commit;
    NativeStateFlowMirrorBinding binding;binding.controller=graph_controller;
    binding.context=graph_context;binding.view=expected_view;binding.mirrored=true;
    const auto refused=commit_graph_mirroring(commit,copy,binding,1,false);
    check(!refused.attempted && commit.available(),"unborrowed graph cannot invoke native mirroring");
    if(graph_mode==1) {
        SetLastError(51);
        check(graph_hook(graph_controller,graph_output,.5f,graph_context)==0x778899,
              "recursive graph forwards without reacquiring the residency lease");
        check(graph_visits==1,"recursive graph cannot reenter the client");
    }
    if(graph_mode==2) {
        interested=false;
        check(!current_graph(graph) && !current_job(graph.job),"OFF immediately closes graph mutation authority");
    }
    if(graph_mode==3) {
        ++owner.entity;
        check(!current_graph(graph),"owner replacement invalidates the borrowed graph");
    }
}
std::uintptr_t graph_original(std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    ++graph_calls;
    check(controller==graph_controller && output==graph_output && delta==.5f && context==graph_context,
          "shared graph hook preserves all native arguments including floating delta");
    check(GetLastError()==51,"shared graph preserves incoming last-error");
    if(!graph_visiting) {
        NativePoseLifetime::Lease lease(runtime().lifetime);
        check(lease.current(),"pre-evaluation residency lease is released before original graph execution");
    }
    SetLastError(73);return 0x778899;
}
std::uintptr_t graph_observer(GraphEvaluate original,std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    ++graph_observations;
    check(original==&graph_original,"passive observer receives the actual original relay");
    return original(controller,output,delta,context);
}
std::uintptr_t submit(std::uintptr_t output,std::uintptr_t builder,std::uintptr_t pose,
                      std::uintptr_t destination,std::uintptr_t view,std::uintptr_t profile) {
    ++submits;
    check(output==0x90000 && builder==0xa0000 && pose==expected_pose &&
          destination==0xb0000 && view==expected_view && profile==0xc0000,
          "actual adapter preserves all six native arguments when unsupported or cancelled");
    check(GetLastError()==37,"original submit receives its incoming last error");
    SetLastError(91);return output;
}
std::uintptr_t unload(std::uintptr_t output,std::uintptr_t compartment,std::uintptr_t flags,std::uintptr_t fourth) {
    ++unload_calls;
    check(output==0x80000 && compartment==expected_pose && flags==0x90000 && fourth==0xa0000,
          "unload hook preserves all four registers");
    check(GetLastError()==31,"unload original receives the incoming last error");
    check(level_available()!=game::build::v20260929::native_pose::resident_compartment(
              static_cast<std::uint16_t>(compartment)),
          "resident lifetime closes before the original queues native teardown");
    SetLastError(73);return output;
}
std::uintptr_t batch(std::uintptr_t first,std::uintptr_t value,std::uintptr_t third,std::uintptr_t fourth) {
    ++batch_calls;
    check(first==0xd0000 && value==expected_batch && third==0xe0000 && fourth==0xf0000,
          "outer hook preserves all argument registers");
    check(GetLastError()==17,"outer callback preserves incoming last error");
    auto* outer=executing;const auto before_owner=executing_owner;
    check(outer && (outer->job().has_value()==(mode!=1 && mode!=2 && mode!=7)),
          "idle and unavailable owners do not acquire a model job");
    if(mode==3) {
        NativePoseJobScope nested(executing,std::nullopt,route,0);OwnerScope nested_owner({});
        SetLastError(37);
        check(dispatch_submission(expected_caller,0x90000,0xa0000,expected_pose,0xb0000,expected_view,0xc0000)==0x90000,
              "foreign nested submission forwards once");
        check(!visits,"nested callback cannot borrow its parent's local model");
    }
    check(executing==outer && executing_owner==before_owner,"nested callbacks restore both scope and local owner");
    if(mode==6)++owner.entity;
    SetLastError(37);
    dispatch_submission(expected_caller,0x90000,0xa0000,expected_pose,0xb0000,expected_view,0xc0000);
    check(GetLastError()==91,"adapter returns native submission last error");
    const auto once=visits;
    SetLastError(37);
    dispatch_submission(expected_caller,0x90000,0xa0000,expected_pose,0xb0000,expected_view,0xc0000);
    check(visits==once,"second native submission cannot reenter the composer in the same job");
    SetLastError(83);return 0x12345678;
}
}
namespace dingosdk {
bool no_bail_skater(NoBailSkater& out) noexcept {out=fixture::owner;return fixture::owner_available;}
HookStatus WINAPI hook_prepare(void*,void*,void**) {++fixture::hook_preparations;return HookNotInitialized;}
HookStatus WINAPI hook_enable(void*) {return HookNotInitialized;}
HookStatus WINAPI hook_apply_queued() {return HookNotInitialized;}
HookStatus WINAPI hook_remove(void*) {return HookNotInitialized;}
HookBatch::HookBatch() noexcept=default;
HookBatch::~HookBatch()=default;
}
namespace dingosdk::supported_build {bool running_image_matches(std::uintptr_t) noexcept {return fixture::known_image;}}
int main() {
    using namespace fixture;
    namespace p=dingosdk::game::build::v20260929::native_pose;
    std::vector<unsigned char> image(0x1230000),core(0x620),model(0x800),entry(0x70),batch_data(0x20);
    std::array<std::uintptr_t,1> entries{};
    const auto address=[](auto& value){return reinterpret_cast<std::uintptr_t>(value.data());};
    const auto put=[](std::uintptr_t at,const auto& value){std::memcpy(reinterpret_cast<void*>(at),&value,sizeof(value));};
    const auto base=address(image);
    owner={base,0x20000,address(core),0x30000,0x40000};
    put(owner.core+p::core_model,address(model));
    put(address(entry)+p::entry_model,address(model));put(address(entry)+p::entry_delta,1.f);
    entries[0]=address(entry);put(address(batch_data)+p::batch_entries,address(entries));
    put(address(batch_data)+p::batch_count,std::uint32_t{1});
    expected_batch=address(batch_data);expected_view=address(model)+p::model_view;expected_pose=0x50000;
    for(std::size_t i=0;i<p::model_jobs.size();++i)put(base+p::model_jobs[i],p::model_job_prefixes[i]);
    auto& r=runtime();r.base=base;r.client={wants,visit};r.batch={batch,batch,batch};r.submit=submit;
    check(!start(base,r.client) && !r.attempted,"unsupported executable never attempts native hooks");
    namespace property=dingosdk::game::build::v20260929::animation_values;
    const auto read=[](auto at,auto& value){return memory::peek(at,value);};
    put(base+property::bool_setter,property::bool_setter_prefix);
    put(base+property::bool_cell,property::bool_cell_prefix);
    check(!prepare_properties(base) && !r.booleans.bound(base),
          "unsupported executable cannot prepare native publication");
    known_image=true;
    check(!start(base,r.client) && !r.attempted && !hook_preparations,
          "animation hooks require earlier property authentication");
    for(const auto target:{property::bool_setter,property::bool_cell}) {
        r.booleans={};
        put(base+target,std::uint8_t{0xe9});
        check(!prepare_properties(base) && !r.booleans.bound(base),
              "a patched first observation cannot authenticate native property code");
        put(base+property::bool_setter,property::bool_setter_prefix);
        put(base+property::bool_cell,property::bool_cell_prefix);
        check(!prepare_properties(base) && !r.booleans.bound(base),
              "failed startup authentication cannot be repaired by a later observation");
    }
    r.booleans={};
    check(prepare_properties(base) && r.booleans.bound(base) && !r.ready && !hook_preparations,
          "startup preparation authenticates code without hooks or animation ownership");
    // Reproduce S14's ordering: the trainer's owned lookup hook is installed
    // only after its original implementation was authenticated at startup.
    put(base+property::bool_cell,std::uint8_t{0xe9});
    NativeBoolCommitFunctions late;
    check(!late.bind(read,base),"a pristine-byte check after the cell hook reproduces S14 refusal");
    check(prepare_properties(base) && r.booleans.bound(base) && !r.attempted && !hook_preparations,
          "the prepared same-image contract survives subsequent SDK instrumentation");
    check(!prepare_properties(base+8) && r.booleans.bound(base) && !r.booleans.bound(base+8),
          "preparation cannot rebind authenticated code to a different image");
    known_image=false;
    check(r.jobs.bind([](auto at,auto& value){return memory::peek(at,value);},base),"runtime pins bind in real memory");
    r.ready.store(true);before_level_transition(13);
    for(route=0;route<3;++route)for(mode=0;mode<8;++mode) {
        before_level_transition(mode==7?24u:13u);
        visits=submits=batch_calls=0;interested=mode!=1;owner_available=mode!=2;owner.entity=0x20000;
        expected_caller=base+p::submit_call_sites[route]+5;
        SetLastError(17);
        const std::array<Batch,3> hooks{batch_hook<0>,batch_hook<1>,batch_hook<2>};
        const auto result=hooks[route](0xd0000,expected_batch,0xe0000,0xf0000);
        check(result==0x12345678 && GetLastError()==83,"hook preserves the native return register and final last error");
        check(!executing && executing_owner==NoBailSkater{},"callback exit clears borrowed model and owner");
        check(batch_calls==1 && submits==(mode==3?3u:2u),"each original outer and inner call runs exactly once");
        check(visits==((mode==1 || mode==2 || mode==6 || mode==7)?0u:1u),"OFF and owner replacement prevent client execution");
    }
    // Exercise the real shared graph hook while borrowing an authenticated
    // batch. Observer forwarding survives foreign views and unavailable owners.
    namespace g=dingosdk::game::build::v20260929::native_actor;
    namespace e=dingosdk::game::build::v20260929::arcade_held_flip;
    std::array<unsigned char,0xc0> graph_bytes{},asset_bytes{},context_bytes{};
    graph_controller=address(graph_bytes);graph_context=address(context_bytes);graph_output=0x110000;
    put(graph_controller,base+g::stateflow_type);
    put(graph_controller+g::stateflow_asset,address(asset_bytes)+16);
    put(address(asset_bytes)+16,base+g::stateflow_asset_type);
    put(address(asset_bytes),std::array<std::uint32_t,4>{1,2,3,4});
    put(graph_controller+g::stateflow_mirrored,std::uint8_t{1});
    put(graph_context+e::evaluation_view,expected_view);
    r.graph_evaluate=graph_original;r.graph_observer=graph_observer;r.client.graph=graph_visit;
    before_level_transition(13);owner_available=true;interested=true;owner.entity=0x20000;
    for(graph_mode=0;graph_mode<7;++graph_mode) {
        graph_visits=graph_calls=graph_observations=0;interested=true;owner.entity=0x20000;
        put(graph_context+e::evaluation_view,graph_mode==4?expected_view+8:expected_view);
        const auto job=read_native_pose_job(read,expected_batch,expected_view);
        check(job.has_value(),"graph fixture borrows an actual batch contract");
        NativePoseJobScope scope(executing,graph_mode==5?std::nullopt:job,0,101);
        OwnerScope owner_scope(owner);
        if(graph_mode==6)composing=true;
        SetLastError(51);
        check(graph_hook(graph_controller,graph_output,.5f,graph_context)==0x778899 && GetLastError()==73,
              "shared graph returns native value and last-error unchanged");
        composing=false;
        const auto expected=graph_mode<5?1u:0u;
        check(graph_visits==expected && graph_calls==(graph_mode==1?2u:1u) &&
              graph_observations==graph_calls,"foreign and recursive graphs remain observed but cannot mutate");
        check(!graph_visiting,"borrowed graph authority is cleared after callback");
    }
    interested=true;owner.entity=0x20000;graph_visits=0;SetLastError(51);
    check(graph_hook(graph_controller,graph_output,.5f,graph_context)==0x778899 && !graph_visits,
          "graph evaluation outside an owned batch forwards without client authority");
    r.unload=unload;
    for(std::uintptr_t compartment:{0u,1u,4u,5u,6u,3006u,0x10001u,0x10005u}) {
        before_level_transition(13);expected_pose=compartment;
        const auto calls=unload_calls;SetLastError(31);
        check(unload_hook(0x80000,compartment,0x90000,0xa0000)==0x80000 && GetLastError()==73,
              "unload returns the original result and last error");
        check(unload_calls==calls+1,"unload forwards exactly once");
    }
    check(!current_job({}),"no property access outside the original job callback");
    check(!read_root_rotations({},380),"root observation requires the exact serialized job");
    check(!read_occupied_bool({},"Animation/Dingo/Bool.Anim.Mirrored",NativePropertyGuid{1,2,3,4}),
          "occupied Boolean observation cannot resolve outside its original job");
    std::printf("native animation worker: %u checks passed\n",checks);
}
