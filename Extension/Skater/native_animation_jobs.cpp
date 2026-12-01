#include "native_animation_jobs.h"
#include "Engine/Core/Hooks/hooks.h"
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
    std::array<Batch,3> batch{};
    Submit submit{};
    std::atomic<bool> ready{};
    std::atomic<std::uint64_t> serial{};
    bool attempted{};
};
Runtime& runtime() {static auto* value=new Runtime;return *value;}
thread_local NativePoseJobScope* executing{};
thread_local NoBailSkater executing_owner{};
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
template<unsigned Route>
std::uintptr_t batch_hook(std::uintptr_t first,std::uintptr_t batch,std::uintptr_t third,std::uintptr_t fourth) {
    auto& r=runtime();
    const auto incoming=GetLastError();
    NoBailSkater owner{};std::uintptr_t view{};
    std::optional<NativePoseJob> job;
    if(r.ready.load(std::memory_order_acquire) && r.client.interested() && local(r.base,owner,view))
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
    if(!r.ready.load(std::memory_order_acquire) || !scope || !r.client.interested() ||
       !local(r.base,owner,local_view) || owner!=executing_owner || view!=local_view ||
       !scope->claim(read,r.jobs,r.base,caller,view)) {
        SetLastError(incoming);return r.submit(output,builder,pose,destination,view,profile);
    }
    const Job job{owner,*scope->job(),scope->serial()};
    auto current=[&]() {
        NoBailSkater after{};std::uintptr_t after_view{};
        return r.client.interested() && executing==scope && scope->current(read) &&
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
std::uintptr_t submit_hook(std::uintptr_t output,std::uintptr_t builder,std::uintptr_t pose,
                          std::uintptr_t destination,std::uintptr_t view,std::uintptr_t profile) {
    return dispatch_submission(reinterpret_cast<std::uintptr_t>(_ReturnAddress()),
                               output,builder,pose,destination,view,profile);
}
}
bool start(std::uintptr_t base,Client client) noexcept {
    auto& r=runtime();std::lock_guard lock(r.install);
    if(r.attempted)return r.ready.load(std::memory_order_acquire) && r.base==base && r.client==client;
    if(!client.interested || !client.visit || !supported_build::running_image_matches(base))return false;
    r.attempted=true;r.base=base;r.client=client;
    auto read=[](auto at,auto& out){return memory::peek(at,out);};
    if(!r.jobs.bind(read,base) || !r.submission.bind(read,base))return false;
    const std::array<void*,4> replacements{reinterpret_cast<void*>(&batch_hook<0>),
        reinterpret_cast<void*>(&batch_hook<1>),reinterpret_cast<void*>(&batch_hook<2>),
        reinterpret_cast<void*>(&submit_hook)};
    const std::array<std::uintptr_t,4> targets{base+a::model_jobs[0],base+a::model_jobs[1],
                                            base+a::model_jobs[2],base+a::submit};
    for(std::size_t i=0;i<targets.size();++i) {
        void* original{};
        if(hook_prepare(reinterpret_cast<void*>(targets[i]),replacements[i],&original)!=HookOk) {
            for(std::size_t j=0;j<i;++j)(void)hook_remove(reinterpret_cast<void*>(targets[j]));
            return false;
        }
        if(i<r.batch.size())r.batch[i]=reinterpret_cast<Batch>(original);
        else r.submit=reinterpret_cast<Submit>(original);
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
