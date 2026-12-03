#include "native_animation_jobs.h"
#include "native_pose_transition.h"
#include "Engine/Game/Skater/native_pose_lifetime.h"
#include "Engine/Game/Skater/native_asset_scope.h"
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Game/Abi/native_data.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Game/Build/image_identity.h"
#include <atomic>
#include <intrin.h>
#include <mutex>

namespace dingosdk::native_animation_jobs {
namespace {
namespace a=game::build::v20260929::native_pose;
// The three callbacks use RCX/RDX (and R8 in route0). Preserve all four integer
// argument registers and the native return register through the x64 relay.
using Batch=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,std::uintptr_t,std::uintptr_t);
using Submit=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,std::uintptr_t,
                              std::uintptr_t,std::uintptr_t,std::uintptr_t);
struct Runtime {
    std::mutex install;
    std::uintptr_t base{};
    Client client{};
    NativePoseJobBinding jobs;
    NativePoseSubmissionBinding submission;
    NativePoseLifetime lifetime;
    NativeClipPoseFunctions clips;
    NativeAssetScopeBinding assets;
    NativeBoolCommitFunctions booleans;
    NativeStateFlowMirrorFunctions mirrors;
    GraphEvaluate graph_evaluate{};
    std::atomic<GraphObserver> graph_observer{};
    bool graph_attempted{},graph_ready{};
    std::array<Batch,3> batch{};
    Submit submit{};
    Batch unload{};
    std::atomic<bool> ready{};
    std::atomic<std::uint64_t> serial{};
    bool attempted{};
};
Runtime& runtime() {static auto* value=new Runtime;return *value;}
thread_local NativePoseJobScope* executing{};
thread_local NoBailSkater executing_owner{};
thread_local bool composing{};
thread_local std::uint64_t composing_epoch{};
thread_local const Graph* graph_visiting{};
struct OwnerScope {
    NoBailSkater previous{executing_owner};
    explicit OwnerScope(const NoBailSkater& owner) {executing_owner=owner;}
    ~OwnerScope() {executing_owner=previous;}
};
bool local(std::uintptr_t base,NoBailSkater& owner,std::uintptr_t& view) noexcept {
    std::uintptr_t model{};
    if(!no_bail_skater(owner) || owner.base!=base ||
       !memory::peek(owner.core+a::core_model,model) || !native_tag_binding_detail::pointer(model))return false;
    view=model+a::model_view;return native_tag_binding_detail::pointer(view);
}
bool current_job(const Job& job) noexcept {
    auto& r=runtime();NoBailSkater owner{};std::uintptr_t view{};
    return r.ready.load(std::memory_order_acquire) && (composing || graph_visiting) && executing && r.lifetime.open() &&
        job.level_epoch && job.level_epoch==(graph_visiting?graph_visiting->job.level_epoch:composing_epoch) && job.serial==executing->serial() &&
        job.owner==executing_owner && executing->job()==std::optional{job.native} && r.client.interested() &&
        executing->current([](auto at,auto& value){return memory::peek(at,value);}) &&
        local(r.base,owner,view) && owner==job.owner && view==job.native.view;
}
std::uintptr_t find_resident(const char* name) noexcept {
    if(!name || !*name)return 0;
    const auto find=game::native_data().find_asset;
    return find?find(game::build::v20260929::effects::resident_compartment,name):std::uintptr_t{};
}
template<unsigned Route>
std::uintptr_t batch_hook(std::uintptr_t first,std::uintptr_t batch,std::uintptr_t third,std::uintptr_t fourth) {
    auto& r=runtime();
    const auto incoming=GetLastError();
    NoBailSkater owner{};std::uintptr_t view{};
    std::optional<NativePoseJob> job;
    if(r.ready.load(std::memory_order_acquire) && r.lifetime.open() && !composing && !graph_visiting && r.client.interested() && local(r.base,owner,view))
        job=read_native_pose_job([](auto at,auto& out){return memory::peek(at,out);},batch,view);
    // Always mask an enclosing scope, including when OFF or ownership is unknown.
    NativePoseJobScope scope(executing,job,Route,job?r.serial.fetch_add(1,std::memory_order_relaxed)+1:0);
    OwnerScope owner_scope(owner);
    SetLastError(incoming);
    return r.batch[Route](first,batch,third,fourth);
}
std::uintptr_t dispatch_submission(std::uintptr_t caller,std::uintptr_t output,std::uintptr_t builder,std::uintptr_t pose,
                                  std::uintptr_t destination,std::uintptr_t view,std::uintptr_t profile) {
    const auto incoming=GetLastError();
    auto& r=runtime();auto* scope=executing;
    auto read=[](auto at,auto& out){return memory::peek(at,out);};
    NoBailSkater owner{};std::uintptr_t local_view{};
    if(!r.ready.load(std::memory_order_acquire) || !r.lifetime.open() || composing || graph_visiting || !scope || !r.client.interested() ||
       !local(r.base,owner,local_view) || owner!=executing_owner || view!=local_view ||
       !scope->claim(read,r.jobs,r.base,caller,view)) {
        SetLastError(incoming);return r.submit(output,builder,pose,destination,view,profile);
    }
    NativePoseLifetime::Lease lease(r.lifetime);
    if(!lease.current()) {
        SetLastError(incoming);return r.submit(output,builder,pose,destination,view,profile);
    }
    // Recursive native work forwards unchanged; it cannot acquire this
    // non-recursive lease or drive another owned animation transaction.
    struct CompositionScope {
        explicit CompositionScope(std::uint64_t epoch) {composing=true;composing_epoch=epoch;}
        ~CompositionScope() {composing=false;composing_epoch=0;}
    } composition_scope(lease.epoch());
    const Job job{owner,*scope->job(),scope->serial(),lease.epoch()};
    auto current=[&]() {
        NoBailSkater after{};std::uintptr_t after_view{};
        return lease.current() && r.client.interested() && executing==scope && scope->current(read) &&
            local(r.base,after,after_view) && after==owner && after_view==view;
    };
    DWORD native_error=incoming;
    auto original=[&](auto o,auto b,auto p,auto d,auto v,auto f) {
        SetLastError(incoming);const auto result=r.submit(o,b,p,d,v,f);
        native_error=GetLastError();return result;
    };
    NativePoseContinuation continuation(read,original,current,r.submission,r.base,caller,view,
                                       NativePoseSubmissionArguments{output,builder,pose,destination,view,profile});
    class Adapter final:public Submission {
        decltype(continuation)& value_;
    public:
        explicit Adapter(decltype(continuation)& value):value_(value) {}
        NativePoseSubmissionResult finish(void* context,Compose compose) noexcept override {
            return value_.finish([&](const auto& input,const auto& source)->std::optional<std::uintptr_t> {
                return compose?compose(context,input,source):std::nullopt;
            });
        }
    } adapter(continuation);
    r.client.visit(job,adapter);
    const auto result=continuation.finish();
    SetLastError(native_error);return result.native_result;
}
bool current_graph(const Graph& graph) noexcept {
    return graph_visiting==&graph && graph.observed.view==graph.job.native.view &&
        std::isfinite(graph.delta) && graph.delta>0 && !composing && current_job(graph.job);
}
void visit_graph(std::uintptr_t controller,std::uintptr_t context,float delta) noexcept {
    auto& r=runtime();auto* scope=executing;
    if(!r.ready.load(std::memory_order_acquire) || !r.lifetime.open() || composing || graph_visiting ||
       !scope || !scope->job() || !r.client.graph || !r.client.interested())return;
    NativePoseLifetime::Lease lease(r.lifetime);
    NoBailSkater owner{};std::uintptr_t view{};
    const auto read=[](auto at,auto& out){return memory::peek(at,out);};
    if(!lease.current() || !scope->current(read) || !local(r.base,owner,view) || owner!=executing_owner ||
       view!=scope->job()->view)return;
    const auto observed=read_native_stateflow(read,r.base,controller,context);
    if(!observed)return;
    const Graph graph{{owner,*scope->job(),scope->serial(),lease.epoch()},*observed,context,delta};
    struct Scope {
        explicit Scope(const Graph& value) {graph_visiting=&value;}
        ~Scope() {graph_visiting=nullptr;}
    } visiting(graph);
    // Foreign graph views remain explicitly observable, but current_graph and
    // every graph mutation refuse them. The local job does not attribute a view.
    if(current_job(graph.job))r.client.graph(graph);
    // Release both the borrowed scope and residency lease before original
    // evaluation: its pose submission acquires the same nonrecursive lease.
}
std::uintptr_t graph_hook(std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    const auto incoming=GetLastError();
    auto& r=runtime();visit_graph(controller,context,delta);
    SetLastError(incoming);
    const auto observer=r.graph_observer.load(std::memory_order_acquire);
    return observer?observer(r.graph_evaluate,controller,output,delta,context):
                    r.graph_evaluate(controller,output,delta,context);
}
bool install_graph_locked(std::uintptr_t base) noexcept {
    auto& r=runtime();
    if(r.graph_attempted)return r.graph_ready && r.base==base;
    if((r.base && r.base!=base) || !supported_build::running_image_matches(base))return false;
    r.graph_attempted=true;r.base=base;
    namespace graph=game::build::v20260929::native_actor;
    auto bytes=graph::stateflow_evaluate_prefix;
    if(!memory::peek(base+graph::stateflow_evaluate,bytes) || bytes!=graph::stateflow_evaluate_prefix)return false;
    auto* target=reinterpret_cast<void*>(base+graph::stateflow_evaluate);void* original{};
    if(hook_prepare(target,reinterpret_cast<void*>(&graph_hook),&original)!=HookOk)return false;
    r.graph_evaluate=reinterpret_cast<GraphEvaluate>(original);
    HookStatus status=HookOk;
    {
        HookBatch batch;status=hook_enable(target);
        if(status==HookOk)status=hook_apply_queued();
        if(status!=HookOk)(void)hook_remove(target);
    }
    r.graph_ready=status==HookOk;return r.graph_ready;
}
std::uintptr_t unload_hook(std::uintptr_t output,std::uintptr_t compartment,
                           std::uintptr_t flags,std::uintptr_t fourth) {
    const auto incoming=GetLastError();
    auto& r=runtime();
    // The native wrapper consumes DX. Unrelated streamed compartments do not
    // close the resident lease. Preserve all arguments and the native result.
    r.lifetime.before_asset_unload(static_cast<std::uint16_t>(compartment));
    SetLastError(incoming);
    return r.unload(output,compartment,flags,fourth);
}
std::uintptr_t submit_hook(std::uintptr_t output,std::uintptr_t builder,std::uintptr_t pose,
                          std::uintptr_t destination,std::uintptr_t view,std::uintptr_t profile) {
    return dispatch_submission(reinterpret_cast<std::uintptr_t>(_ReturnAddress()),
                               output,builder,pose,destination,view,profile);
}
}
void before_level_transition(unsigned next) noexcept {
    runtime().lifetime.before_level_transition(next);
}
bool level_available() noexcept {return runtime().lifetime.open();}
NativeClipPoseResult sample_clip(NativeClipPoseSampler& sampler,const Job& job,Submission& submission,
                                const char* name,const NativeClipPoseRequest& request,const char* parent_config_name) noexcept {
    auto& r=runtime();
    if(!name || !*name || !composing || !current_job(job)) {
        NativeClipPoseResult refused;refused.submission=submission.finish();refused.retired=sampler.empty();return refused;
    }
    struct Locks {
        bool try_enter(std::uintptr_t at) noexcept {
            return TryEnterCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(at))!=0;
        }
        void leave(std::uintptr_t at) noexcept {
            const auto incoming=GetLastError();
            LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(at));
            SetLastError(incoming);
        }
    } locks;
    const auto incoming=GetLastError();
    NativeAssetScope assets(locks,[](auto at,auto& value){return memory::peek(at,value);},
        [&]{return current_job(job);},r.assets,r.base,request.lookup_compartment);
    SetLastError(incoming);
    if(!assets.acquired()) {
        NativeClipPoseResult refused;refused.submission=submission.finish();refused.retired=sampler.empty();return refused;
    }
    std::uintptr_t parent_config{};
    if(request.parent_guid!=std::array<std::uint32_t,4>{} && parent_config_name && *parent_config_name) {
        const auto find=game::native_data().find_asset;
        if(current_job(job) && find)parent_config=find(request.lookup_compartment,parent_config_name);
    }
    return sampler.sample([](auto at,auto& value){return memory::peek(at,value);},
        r.clips,r.base,job.native.view,job.native.delta,job.serial,request,submission,[&]() {
            const auto find=game::native_data().find_asset;
            return current_job(job) && find?find(request.lookup_compartment,name):std::uintptr_t{};
        },parent_config);
}
NativePoseLiveReflectionResult reflect_original(NativePoseLiveReflection& operation,
        const Job& job,Submission& submission,const char* parent_config_name,
        const NativePropertyGuid& guid,std::uint16_t lookup_compartment,NativePoseParentPolicy parent_policy) noexcept {
    auto& r=runtime();
    const auto refuse=[&] {
        NativePoseLiveReflectionResult result;
        result.submission=submission.finish();result.retired=operation.empty();return result;
    };
    if(!parent_config_name || !*parent_config_name || !composing || !current_job(job) ||
       !game::build::v20260929::native_asset_scope::clip_lookup_compartment(lookup_compartment))return refuse();
    struct Locks {
        bool try_enter(std::uintptr_t at) noexcept {
            return TryEnterCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(at))!=0;
        }
        void leave(std::uintptr_t at) noexcept {
            const auto incoming=GetLastError();
            LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(at));SetLastError(incoming);
        }
    } locks;
    const auto incoming=GetLastError();
    NativeAssetScope assets(locks,[](auto at,auto& value){return memory::peek(at,value);},
        [&]{return current_job(job);},r.assets,r.base,lookup_compartment);
    SetLastError(incoming);
    if(!assets.acquired())return refuse();
    const auto find=game::native_data().find_asset;
    const auto configuration=current_job(job) && find?find(lookup_compartment,parent_config_name):std::uintptr_t{};
    std::uint16_t compartment{};
    if(!configuration || !memory::peek(configuration+game::build::v20260929::effects::asset_compartment,compartment) ||
       !game::build::v20260929::native_asset_scope::clip_owner(lookup_compartment,compartment))return refuse();
    return operation.compose([](auto at,auto& value){return memory::peek(at,value);},r.clips,
        [&]{return current_job(job);},r.base,job.native.view,job.serial,configuration,guid,submission,parent_policy);
}
ReflectedClipResult sample_clip_from_reflected_original(NativeClipPoseSampler& sampler,
        NativePoseLiveReflection& reflection,const Job& job,Submission& submission,
        const char* name,const NativeClipPoseRequest& request,
        const char* parent_config_name,const NativePropertyGuid& source_parent_guid,NativePoseParentPolicy parent_policy) noexcept {
    return sample_from_reflected_original(submission,
        [&](Submission& source) noexcept {
            // The reflected source and authored destination can use different
            // parent conventions. An absent destination configuration must not
            // suppress the source's independently required conversion.
            return sample_clip(sampler,job,source,name,request,
                request.parent_guid==NativePropertyGuid{}?nullptr:parent_config_name);
        },
        [&](Submission& destination) noexcept {
            return reflect_original(reflection,job,destination,parent_config_name,
                source_parent_guid,request.lookup_compartment,parent_policy);
        });
}
std::optional<NativePoseRotationPair> read_root_rotations(const Job& job,std::uint32_t joint) noexcept {
    const auto read=[](auto at,auto& value){return memory::peek(at,value);};
    if(!current_job(job))return std::nullopt;
    const auto source=read_native_pose_source(read,runtime().base,job.native.view);
    if(!source || source->source_view!=job.native.view || source->inheritance)return std::nullopt;
    const auto current=[&] {
        if(!current_job(job))return false;
        const auto after=read_native_pose_source(read,runtime().base,job.native.view);
        return after && native_pose_submission_detail::same_source(*source,*after);
    };
    return read_native_pose_rotation_pair(read,current,runtime().base,*source,joint);
}
std::optional<bool> read_bool(const Job& job,const char* name,const NativePropertyGuid& guid) noexcept {
    return read_native_resident_bool([](auto at,auto& value){return memory::peek(at,value);},
        [&]{return current_job(job);},[&]{return find_resident(name);},runtime().base,job.native.view,guid);
}
std::optional<NativeBoolObservation> read_occupied_bool(const Job& job,const char* name,const NativePropertyGuid& guid) noexcept {
    return read_native_resident_occupied_bool([](auto at,auto& value){return memory::peek(at,value);},
        [&]{return current_job(job);},[&]{return find_resident(name);},runtime().base,job.native.view,guid);
}
std::optional<NativeFloatObservation> read_occupied_float(const Job& job,const char* name,const NativePropertyGuid& guid) noexcept {
    return read_native_resident_float([](auto at,auto& value){return memory::peek(at,value);},
        [&]{return current_job(job);},[&]{return find_resident(name);},runtime().base,job.native.view,guid);
}
NativeBoolCommitReceipt commit_bool(NativeBoolCommit& commit,const Job& job,const char* name,
        const NativePropertyGuid& guid,std::uint64_t serial,bool source,bool target) noexcept {
    auto& r=runtime();
    return commit_native_resident_bool([](auto at,auto& value){return memory::peek(at,value);},
        r.booleans,[&]{return current_job(job);},[&]{return find_resident(name);},commit,
        r.base,job.native.view,guid,serial,source,target);
}
NativeBoolPairCommitReceipt commit_bool_pair(NativeBoolPairCommit& commit,const Job& job,
        const std::array<const char*,2>& names,const std::array<NativeBoolChange,2>& changes,
        std::uint64_t serial) noexcept {
    auto& r=runtime();
    return commit.publish([](auto at,auto& value){return memory::peek(at,value);},r.booleans,
        [&]{return current_job(job);},[&](std::size_t i){return find_resident(names[i]);},
        r.base,job.native.view,serial,changes);
}
NativeBoolPairCommitReceipt retain_bool_pair(NativeBoolPairCommit& commit,const Job& job,
        const std::array<const char*,2>& names,const std::array<NativeBoolChange,2>& changes,
        std::uint64_t serial) noexcept {
    auto& r=runtime();
    return commit.retain([](auto at,auto& value){return memory::peek(at,value);},r.booleans,
        [&]{return current_job(job);},[&](std::size_t i){return find_resident(names[i]);},
        r.base,job.native.view,serial,changes);
}
bool observe_graphs(std::uintptr_t base,GraphObserver observer) noexcept {
    auto& r=runtime();std::lock_guard lock(r.install);
    const auto existing=r.graph_observer.load(std::memory_order_acquire);
    if(!observer || (existing && existing!=observer) || !install_graph_locked(base))return false;
    r.graph_observer.store(observer,std::memory_order_release);return true;
}
std::optional<NativeStateFlowMirrorBinding> graph_mirroring(const Graph& graph,
        const std::array<std::uint32_t,4>& guid) noexcept {
    if(!current_graph(graph))return std::nullopt;
    return read_native_stateflow_mirror_binding([](auto at,auto& out){return memory::peek(at,out);},
        runtime().base,graph.observed.controller,graph.context,graph.job.native.view,guid);
}
NativeStateFlowMirrorReceipt commit_graph_mirroring(NativeStateFlowMirrorCommit& commit,
        const Graph& graph,const NativeStateFlowMirrorBinding& binding,std::uint64_t serial,bool target) noexcept {
    auto& r=runtime();
    return commit.publish([](auto at,auto& out){return memory::peek(at,out);},r.mirrors,
        [&]{return current_graph(graph) && binding.controller==graph.observed.controller &&
                   binding.context==graph.context && binding.view==graph.job.native.view;},
        r.base,binding,serial,target);
}
bool prepare_properties(std::uintptr_t base) noexcept {
    auto& r=runtime();std::lock_guard lock(r.install);
    if(r.booleans.bound(base))return true;
    if(r.attempted || (r.base && r.base!=base) || !supported_build::running_image_matches(base))return false;
    r.base=base;
    // The trainer later instruments this cell lookup through the hook service.
    // Authenticate the original implementation before that owned hook exists;
    // do not interpret its Detours jump as an unknown native implementation.
    return r.booleans.bind([](auto at,auto& out){return memory::peek(at,out);},base);
}
bool start(std::uintptr_t base,Client client) noexcept {
    auto& r=runtime();std::lock_guard lock(r.install);
    if(r.attempted)return r.ready.load(std::memory_order_acquire) && r.base==base && r.client==client;
    if(!client.interested || !client.visit || !supported_build::running_image_matches(base) ||
       !r.booleans.bound(base))return false;
    r.attempted=true;r.base=base;r.client=client;
    auto read=[](auto at,auto& out){return memory::peek(at,out);};
    if(!r.jobs.bind(read,base) || !r.submission.bind(read,base) || !r.clips.bind(read,base) ||
       !r.assets.bind(read,base) || (client.graph && (!r.mirrors.bind(read,base) || !install_graph_locked(base))))return false;
    auto unload_bytes=a::asset_unload_prefix;
    if(!read(base+a::asset_unload,unload_bytes) || unload_bytes!=a::asset_unload_prefix)return false;
    const std::array<void*,5> replacements{reinterpret_cast<void*>(&batch_hook<0>),
        reinterpret_cast<void*>(&batch_hook<1>),reinterpret_cast<void*>(&batch_hook<2>),
        reinterpret_cast<void*>(&submit_hook),reinterpret_cast<void*>(&unload_hook)};
    const std::array<std::uintptr_t,5> targets{base+a::model_jobs[0],base+a::model_jobs[1],
                                            base+a::model_jobs[2],base+a::submit,base+a::asset_unload};
    for(std::size_t i=0;i<targets.size();++i) {
        void* original{};
        if(hook_prepare(reinterpret_cast<void*>(targets[i]),replacements[i],&original)!=HookOk) {
            for(std::size_t j=0;j<i;++j)(void)hook_remove(reinterpret_cast<void*>(targets[j]));
            return false;
        }
        if(i<r.batch.size())r.batch[i]=reinterpret_cast<Batch>(original);
        else if(i==r.batch.size())r.submit=reinterpret_cast<Submit>(original);
        else r.unload=reinterpret_cast<Batch>(original);
    }
    // Apply inside the required batch so readiness reflects the transaction,
    // not just successful queuing. On failure remove our queued preparations.
    HookStatus status=HookOk;
    {
        HookBatch batch;
        for(auto target:targets) {
            status=hook_enable(reinterpret_cast<void*>(target));
            if(status!=HookOk)break;
        }
        if(status==HookOk)status=hook_apply_queued();
        if(status!=HookOk)
            for(auto target:targets)(void)hook_remove(reinterpret_cast<void*>(target));
    }
    if(status!=HookOk)return false;
    r.ready.store(true,std::memory_order_release);return true;
}
}
