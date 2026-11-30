#include "arcade_native_stance.h"
#include "arcade_input_dispatch.h"
#include "arcade_native_asset_cache.h"
#include "arcade_stance_transition_scope.h"
#include "Extension/Progression/local_entitlement_trigger_runtime.h"
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Game/Build/image_identity.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Core/Log/logging.h"
#include "Engine/Game/Abi/native_data.h"
#include "Engine/Game/Build/20260929/arcade_stance.h"
#include <atomic>
#include <algorithm>
#include <mutex>
#include <Windows.h>
#if defined(DINGOSDK_DEV_TOOLS)
#include "Engine/Game/Skater/native_bool_default.h"
#include "Engine/Game/Skater/native_blendspace_observation.h"
#include <intrin.h>
#include <string_view>
#endif

namespace dingosdk::arcade_mode::native_stance {
namespace {
namespace contract=game::build::v20260929::arcade_stance;
struct Asset {const char* name{};contract::Guid guid{};std::uintptr_t object{};};
std::array<Asset,1> assets{};
std::mutex mutex;
std::uintptr_t image{};
std::uint64_t retry_at{},last_poll{};
bool permitted{},ready{},hook_attempted{},hook_ready{};
using TransitionConsumer=void(*)(std::uintptr_t,const bool*,const bool*);
TransitionConsumer original_transition{};
std::atomic<bool> awaiting_consumer{};
StanceInputLease input;
InputNativeContext latest_native;
std::uint64_t serial{};
NoBailSkater owner;
#if defined(DINGOSDK_DEV_TOOLS)
namespace animation=game::build::v20260929::animation_values;
constexpr std::array<std::string_view,4> producer_names{
    "Animation/Dingo/Bool.Anim.Mirrored", "Animation/Dingo/Bool.GP.Push.Mongo",
    "Animation/Dingo/Bool.GP.TwoFeetOnBoard", "Animation/Dingo/Bool.Intent.SwitchFromFakie"};
struct BlendspaceScope {
    std::uint64_t epoch{};
    std::uintptr_t controller{},master{},subject{},view{};
};
thread_local BlendspaceScope executing_blendspace;
struct ProducerRow {
    std::uint64_t ms{};
    std::uintptr_t caller{},instance{};
    std::uint32_t expression{},key_before{},key_after{},state{};
    unsigned property{};
    BlendspaceScope blendspace{};
    int before{-1},after{-1};
    std::uint8_t requested{};
    bool owner_current{};
};
struct ActorRow {
    NativeActorObservation sample{};
    std::uint64_t ms{},before_ms{};
    std::uintptr_t parameters{};
    float before_tick{},delta{},start_tick{};
    bool initialized{};
    NativeActorParameters initialization{};
    std::uint32_t content_flags{};
    int actor_mirrored{-1};
    bool content_flags_known{};
};
struct FactoryRow {
    std::uint64_t ms{},before_ms{};
    std::uintptr_t asset{},view{},parameters{},actor{},runtime_type{};
    std::array<std::uint32_t,4> guid{};
    std::uint32_t content_flags{};
    float loop_point{};
    NativeActorParameterStatus parameter_status{NativeActorParameterStatus::unreadable};
    bool local_view{},result_readable{};
};
struct BlendspaceRow {
    NativeBlendspaceObservation before{},after{};
    std::uint64_t ms{},before_ms{};
    float delta{};
    bool local_view{};
};
struct ProducerCapture {
    std::mutex mutex;
    std::atomic<std::uint64_t> until{},dropped{};
    NoBailSkater owner{};
    std::uintptr_t model{};
    std::array<std::uintptr_t,producer_names.size()> descriptors{};
    std::array<ProducerRow,4096> rows{};
    std::size_t count{},drained{};
    std::array<ActorRow,4096> actors{};
    std::size_t actor_count{},actors_drained{};
    std::uint64_t actor_rejected{},actor_started{},actor_paired{},actor_foreign_view{};
    std::array<FactoryRow,1024> factories{};
    std::size_t factory_count{},factories_drained{};
    std::uint64_t factory_started{},factory_paired{},factory_rejected{};
    bool factory_attached{};
    std::array<BlendspaceRow,1024> blendspaces{};
    std::size_t blendspace_count{},blendspaces_drained{};
    std::uint64_t blendspace_started{},blendspace_paired{},blendspace_rejected{};
    bool blendspace_attached{};
    std::uint64_t epoch{};
    bool pending{},attached{};
} producer;
// Preserve the native return register as well as its arguments. Nothing here
// invokes the setter except the original game invocation being observed.
using BoolSetter=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,std::uint8_t);
BoolSetter original_bool_setter{};
int producer_value(std::uintptr_t base,std::uintptr_t descriptor,std::uintptr_t model,
                   std::uint32_t& key) noexcept {
    if(!memory::peek(descriptor+animation::key,key))return -1;
    if(!(key>>24)) {
        const auto value=read_native_bool_default([](auto at,auto& v){return memory::peek(at,v);},base,descriptor);
        return value?static_cast<int>(*value):-1;
    }
    const auto index=(key>>12)&0x7ff;
    std::uintptr_t page{};std::uint32_t occupied{};std::uint8_t value{};
    if(index>animation::last_value ||
       !memory::peek(model+animation::pages+(key&0xfff)*sizeof(std::uintptr_t),page) ||
       page<0x10000 || (page&7) ||
       !memory::peek(page+animation::occupied+(index>>5)*sizeof(std::uint32_t),occupied) ||
       !(occupied&(1u<<(index&31))) || !memory::peek(page+index,value) || value>1)return -1;
    return value;
}
std::uintptr_t observe_bool_setter(std::uintptr_t secondary,std::uintptr_t model,std::uint8_t value) {
    const auto until=producer.until.load(std::memory_order_acquire);
    if(!until)return original_bool_setter(secondary,model,value);
    const auto saved_error=GetLastError();
    const auto now=GetTickCount64();
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()) {
        producer.dropped.fetch_add(1,std::memory_order_relaxed);
        SetLastError(saved_error);return original_bool_setter(secondary,model,value);
    }
    const auto descriptor=secondary>=animation::secondary_type?secondary-animation::secondary_type:0;
    const auto found=std::find(producer.descriptors.begin(),producer.descriptors.end(),descriptor);
    if(now>=until || !producer.until.load(std::memory_order_acquire) || !descriptor ||
       model!=producer.model+animation::model_state || found==producer.descriptors.end()) {
        lock.unlock();SetLastError(saved_error);return original_bool_setter(secondary,model,value);
    }
    NoBailSkater current{};std::uintptr_t current_model{};
    if(!no_bail_skater(current) || current!=producer.owner ||
       !memory::peek(current.core+animation::model,current_model) || current_model!=producer.model) {
        producer.until.store(0,std::memory_order_release);
        producer.dropped.fetch_add(1,std::memory_order_relaxed);
        lock.unlock();SetLastError(saved_error);return original_bool_setter(secondary,model,value);
    }
    ProducerRow row{};row.ms=now;row.property=static_cast<unsigned>(found-producer.descriptors.begin());
    row.requested=value;
    if(executing_blendspace.epoch && executing_blendspace.epoch==producer.epoch)row.blendspace=executing_blendspace;
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
    row.caller=caller>=current.base?caller-current.base:0;
    std::uintptr_t resource{};
    const auto vm=profile_runtime::executing_expression;
    if(vm) {
        namespace expression=game::build::v20260929::arcade_fingerflip;
        memory::peek(vm+expression::vm_instance,row.instance);
        if(memory::peek(vm+expression::vm_resource,resource))memory::peek(resource+expression::resource_key,row.expression);
    }
    row.before=producer_value(current.base,descriptor,producer.model,row.key_before);
    memory::peek(current.context+contract::physics_state,row.state);
    SetLastError(saved_error);
    const auto result=original_bool_setter(secondary,model,value);
    const auto native_error=GetLastError();
    row.after=producer_value(current.base,descriptor,producer.model,row.key_after);
    row.owner_current=no_bail_skater(current) && current==producer.owner;
    if(producer.count<producer.rows.size())producer.rows[producer.count++]=row;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
    SetLastError(native_error);return result;
}
// The observer preserves last-error around reads and locks as well as around
// original setter forwarding. It never invokes or cancels an animation actor.
struct PreserveLastError {
    DWORD value=GetLastError();
    ~PreserveLastError(){SetLastError(value);}
};
using ActorFactory=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,std::uintptr_t);
ActorFactory original_actor_factory{};
// A foreign construction view is reported as foreign, never attributed to the
// local rider. The native factory owns all allocations, parameters and output.
std::uintptr_t observe_actor_factory(std::uintptr_t secondary,std::uintptr_t output,std::uintptr_t context) {
    if(!producer.until.load(std::memory_order_acquire))return original_actor_factory(secondary,output,context);
    FactoryRow row{};std::uint64_t epoch{};
    {
        const PreserveLastError error;
        std::unique_lock lock(producer.mutex,std::try_to_lock);
        if(!lock.owns_lock())producer.dropped.fetch_add(1,std::memory_order_relaxed);
        else if(producer.pending && GetTickCount64()<producer.until.load(std::memory_order_acquire)) {
            namespace layout=game::build::v20260929::native_actor;
            namespace asset_layout=game::build::v20260929::arcade_held_flip;
            NoBailSkater current{};std::uintptr_t model{},type{},interface_type{};
            row.before_ms=GetTickCount64();
            row.asset=secondary>=layout::factory_interface?secondary-layout::factory_interface:0;
            if(!no_bail_skater(current) || current!=producer.owner ||
               !memory::peek(current.core+animation::model,model) || model!=producer.model) {
                producer.until.store(0,std::memory_order_release);++producer.factory_rejected;
            } else if(row.asset>=0x10000 && !(row.asset&7) &&
                      memory::peek(row.asset,type) && type==current.base+asset_layout::actor_type &&
                      memory::peek(secondary,interface_type) && interface_type==current.base+layout::factory_interface_type &&
                      memory::peek(row.asset-asset_layout::asset_guid_prefix,row.guid) &&
                      memory::peek(row.asset+layout::asset_content_flags,row.content_flags) &&
                      memory::peek(row.asset+layout::asset_loop_point,row.loop_point) && std::isfinite(row.loop_point) &&
                      memory::peek(context+layout::construction_view,row.view) &&
                      memory::peek(context+layout::construction_parameters,row.parameters)) {
                row.local_view=row.view==model+animation::model_state;
                row.parameter_status=read_native_actor_parameters([](auto at,auto& v){return memory::peek(at,v);},
                    current.base,row.parameters).status;
                epoch=producer.epoch;++producer.factory_started;
            } else ++producer.factory_rejected;
        }
    }
    const auto result=original_actor_factory(secondary,output,context);
    if(!epoch)return result;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return result;}
    if(!producer.pending || epoch!=producer.epoch)return result;
    NoBailSkater current{};std::uintptr_t model{},view{},asset_type{},interface_type{};
    std::array<std::uint32_t,4> guid{};
    namespace layout=game::build::v20260929::native_actor;
    namespace asset_layout=game::build::v20260929::arcade_held_flip;
    row.ms=GetTickCount64();
    if(row.ms<row.before_ms || row.ms>=producer.until.load(std::memory_order_acquire) ||
       !no_bail_skater(current) || current!=producer.owner ||
       !memory::peek(current.core+animation::model,model) || model!=producer.model ||
       !memory::peek(context+layout::construction_view,view) || view!=row.view ||
       !memory::peek(row.asset,asset_type) || asset_type!=current.base+asset_layout::actor_type ||
       !memory::peek(secondary,interface_type) || interface_type!=current.base+layout::factory_interface_type ||
       !memory::peek(row.asset-asset_layout::asset_guid_prefix,guid) || guid!=row.guid) {
        ++producer.factory_rejected;return result;
    }
    // The ABI returns the supplied smart-pointer slot, not the controller.
    // Preserve an unreadable/null result as such; do not invent an actor.
    row.result_readable=result==output && memory::peek(output,row.actor);
    if(row.result_readable && row.actor) {
        std::uintptr_t type{};
        row.result_readable=!(row.actor&7) && memory::peek(row.actor,type) && type>=current.base;
        if(row.result_readable)row.runtime_type=type-current.base;
    }
    ++producer.factory_paired;
    if(producer.factory_count<producer.factories.size())producer.factories[producer.factory_count++]=row;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
    return result;
}
using BlendspaceEvaluate=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,float,std::uintptr_t);
BlendspaceEvaluate original_blendspace_evaluate{};
std::optional<NativeBlendspaceObservation> blendspace_sample(std::uintptr_t controller,std::uintptr_t context) noexcept {
    NoBailSkater current{};std::uintptr_t model{};
    if(!no_bail_skater(current) || current!=producer.owner ||
       !memory::peek(current.core+animation::model,model) || model!=producer.model) {
        producer.until.store(0,std::memory_order_release);++producer.blendspace_rejected;return std::nullopt;
    }
    namespace layout=game::build::v20260929::native_actor;
    std::uintptr_t asset{};std::array<std::uint32_t,4> guid{};
    if(!memory::peek(controller+layout::blendspace_asset,asset) || asset<0x10000 ||
       !memory::peek(asset-contract::asset_guid_prefix,guid) || guid!=contract::shuffle_blendspace_guid_words)
        return std::nullopt;
    auto result=read_native_blendspace_observation([](auto at,auto& value){return memory::peek(at,value);},
        current.base,controller,context);
    if(!result || result->guid!=guid){++producer.blendspace_rejected;return std::nullopt;}
    return result;
}
std::uintptr_t observe_blendspace_evaluate(std::uintptr_t controller,std::uintptr_t output,float delta,std::uintptr_t context) {
    if(!producer.until.load(std::memory_order_acquire))return original_blendspace_evaluate(controller,output,delta,context);
    BlendspaceRow row{};std::uint64_t epoch{};
    {
        const PreserveLastError error;
        std::unique_lock lock(producer.mutex,std::try_to_lock);
        if(!lock.owns_lock())producer.dropped.fetch_add(1,std::memory_order_relaxed);
        else if(producer.pending && GetTickCount64()<producer.until.load(std::memory_order_acquire)) {
            const auto before=blendspace_sample(controller,context);
            if(before && std::isfinite(delta)) {
                row.before=*before;row.before_ms=GetTickCount64();row.delta=delta;
                row.local_view=before->view==producer.model+animation::model_state;
                epoch=producer.epoch;++producer.blendspace_started;
            } else if(before)++producer.blendspace_rejected;
        }
    }
    std::uintptr_t result{};
    {
        struct Scope {
            BlendspaceScope previous=executing_blendspace;
            ~Scope(){executing_blendspace=previous;}
        } scope;
        // Correlation only. A nested evaluation cannot inherit another graph's
        // identity, and a foreign view never becomes a local ownership proof.
        executing_blendspace={epoch,controller,row.before.master,row.before.subject,row.before.view};
        result=original_blendspace_evaluate(controller,output,delta,context);
    }
    if(!epoch)return result;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return result;}
    if(!producer.pending || producer.epoch!=epoch)return result;
    row.ms=GetTickCount64();
    if(row.ms<row.before_ms || row.ms>=producer.until.load(std::memory_order_acquire)) {
        ++producer.blendspace_rejected;return result;
    }
    const auto after=blendspace_sample(controller,context);
    if(!after)return result;
    if(after->asset!=row.before.asset || after->guid!=row.before.guid || after->view!=row.before.view ||
       after->master!=row.before.master || after->subject!=row.before.subject ||
       after->master_type!=row.before.master_type || after->subject_type!=row.before.subject_type ||
       after->master_known!=row.before.master_known || after->master_asset!=row.before.master_asset ||
       after->master_guid!=row.before.master_guid || after->master_duration!=row.before.master_duration) {
        ++producer.blendspace_rejected;return result;
    }
    row.after=*after;++producer.blendspace_paired;
    if(producer.blendspace_count<producer.blendspaces.size())producer.blendspaces[producer.blendspace_count++]=row;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
    return result;
}
std::optional<NativeActorObservation> actor_sample(std::uintptr_t actor,std::uintptr_t view) noexcept {
    NoBailSkater before{},after{};std::uintptr_t model{};
    if(!no_bail_skater(before) || before!=producer.owner ||
       !memory::peek(before.core+animation::model,model) || model!=producer.model) {
        producer.until.store(0,std::memory_order_release);++producer.actor_rejected;return std::nullopt;
    }
    // A different view is outside this capture. Do not infer ownership through
    // nearby pointers or another animation instance of the same asset.
    if(view!=model+animation::model_state){++producer.actor_foreign_view;return std::nullopt;}
    auto sample=read_native_actor_observation([](auto at,auto& v){return memory::peek(at,v);},
        before.base,actor,view,model+animation::model_state);
    if(!sample || !no_bail_skater(after) || after!=before ||
       !memory::peek(before.core+animation::model,model) || model!=producer.model) {
        ++producer.actor_rejected;return std::nullopt;
    }
    return sample;
}
void append_actor(const ActorRow& row) noexcept {
    if(producer.actor_count<producer.actors.size())producer.actors[producer.actor_count++]=row;
    else producer.dropped.fetch_add(1,std::memory_order_relaxed);
}
void drain_producers() noexcept {
    std::array<ProducerRow,64> rows{};std::array<ActorRow,64> actors{};
    std::array<FactoryRow,16> factories{};
    std::array<BlendspaceRow,16> blendspaces{};
    std::size_t count{},actor_count{},factory_count{},blendspace_count{};
    std::uint64_t epoch{},dropped{},total{},actor_total{},actor_rejected{},actor_unpaired{},foreign_view{};
    std::uint64_t factory_total{},factory_rejected{},factory_unpaired{};
    std::uint64_t blendspace_total{},blendspace_rejected{},blendspace_unpaired{};bool ended{};
    {
        std::lock_guard lock(producer.mutex);
        if(!producer.pending)return;
        epoch=producer.epoch;
        NoBailSkater current{};
        if(GetTickCount64()>=producer.until.load(std::memory_order_acquire) ||
           !no_bail_skater(current) || current!=producer.owner)producer.until.store(0,std::memory_order_release);
        while(count<rows.size() && producer.drained<producer.count)rows[count++]=producer.rows[producer.drained++];
        while(actor_count<actors.size() && producer.actors_drained<producer.actor_count)
            actors[actor_count++]=producer.actors[producer.actors_drained++];
        while(factory_count<factories.size() && producer.factories_drained<producer.factory_count)
            factories[factory_count++]=producer.factories[producer.factories_drained++];
        while(blendspace_count<blendspaces.size() && producer.blendspaces_drained<producer.blendspace_count)
            blendspaces[blendspace_count++]=producer.blendspaces[producer.blendspaces_drained++];
        ended=!producer.until.load(std::memory_order_acquire) && producer.drained==producer.count &&
            producer.actors_drained==producer.actor_count && producer.factories_drained==producer.factory_count && producer.blendspaces_drained==producer.blendspace_count;
        if(ended){actor_total=producer.actor_count;actor_rejected=producer.actor_rejected;
            actor_unpaired=producer.actor_started-producer.actor_paired;foreign_view=producer.actor_foreign_view;
            factory_total=producer.factory_count;factory_rejected=producer.factory_rejected;
            factory_unpaired=producer.factory_started-producer.factory_paired;
            blendspace_total=producer.blendspace_count;blendspace_rejected=producer.blendspace_rejected;
            blendspace_unpaired=producer.blendspace_started-producer.blendspace_paired;}
        if(ended){producer.pending=false;total=producer.count;dropped=producer.dropped.load(std::memory_order_relaxed);}
    }
    for(std::size_t i=0;i<count;++i) {
        const auto& row=rows[i];
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE PRODUCER: epoch={} ms={} property={} requested={} before={} after={} key_before={} key_after={} caller_rva={} expression={} instance={} state={} owner_current={} blendspace={} master={} subject={} blendspace_view={} physical_completion=unverified.",
            epoch,row.ms,row.property,row.requested,row.before,row.after,row.key_before,row.key_after,
            row.caller,row.expression,row.instance,row.state,row.owner_current,
            row.blendspace.controller,row.blendspace.master,row.blendspace.subject,row.blendspace.view);
    }
    for(std::size_t i=0;i<actor_count;++i) {
        const auto& row=actors[i];const auto& a=row.sample;const auto& g=a.guid_words;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE ACTOR: epoch={} ms={} before_ms={} initialized={} actor={} asset={} guid_words_le={:08x},{:08x},{:08x},{:08x} parameters={} start_tick={} before_tick={} tick={} duration={} delta={} physical_completion=unverified.",
            epoch,row.ms,row.before_ms,row.initialized,a.actor,a.asset,g[0],g[1],g[2],g[3],
            row.parameters,row.start_tick,row.before_tick,a.tick,a.duration,row.delta);
        if(row.initialized) {
            const auto& p=row.initialization;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE STANCE ACTOR INIT: epoch={} ms={} actor={} parameter_status={} orientation={},{},{},{} position={},{},{} scale={} parameter_start={} facing={} parameter_mirrored={} orientation_valid={} actor_mirrored={} content_flags_known={} content_flags={} physical_completion=unverified.",
                epoch,row.ms,a.actor,static_cast<unsigned>(p.status),
                p.orientation[0],p.orientation[1],p.orientation[2],p.orientation[3],
                p.position[0],p.position[1],p.position[2],p.scale,p.start_tick,p.facing,
                p.mirrored,p.orientation_valid,row.actor_mirrored,row.content_flags_known,row.content_flags);
        }
    }
    for(std::size_t i=0;i<factory_count;++i) {
        const auto& row=factories[i];const auto& g=row.guid;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE FACTORY: epoch={} ms={} before_ms={} asset={} guid_words_le={:08x},{:08x},{:08x},{:08x} view={} local_view={} parameters={} parameter_status={} content_flags={} loop_point={} actor={} runtime_type_rva={} result_readable={} physical_completion=unverified.",
            epoch,row.ms,row.before_ms,row.asset,g[0],g[1],g[2],g[3],row.view,row.local_view,row.parameters,
            static_cast<unsigned>(row.parameter_status),row.content_flags,row.loop_point,row.actor,row.runtime_type,row.result_readable);
    }
    for(std::size_t i=0;i<blendspace_count;++i) {
        const auto& row=blendspaces[i];const auto& a=row.before;const auto& g=a.master_guid;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE STANCE BLENDSPACE: epoch={} ms={} before_ms={} controller={} asset={} view={} local_view={} master={} subject={} master_type_rva={} subject_type_rva={} master_known={} master_asset={} master_guid_words_le={:08x},{:08x},{:08x},{:08x} master_before={} master_after={} master_duration={} delta={} physical_completion=unverified.",
            epoch,row.ms,row.before_ms,a.controller,a.asset,a.view,row.local_view,a.master,a.subject,a.master_type,a.subject_type,
            a.master_known,a.master_asset,g[0],g[1],g[2],g[3],a.master_tick,row.after.master_tick,a.master_duration,row.delta);
    }
    if(ended)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE PRODUCER END: epoch={} rows={} dropped={} actor_rows={} actor_rejected={} actor_unpaired={} actor_foreign_view={} factory_rows={} factory_rejected={} factory_unpaired={} blendspace_rows={} blendspace_rejected={} blendspace_unpaired={} all_native_producers_covered=false physical_completion=unverified.",
        epoch,total,dropped,actor_total,actor_rejected,actor_unpaired,foreign_view,factory_total,factory_rejected,factory_unpaired,
        blendspace_total,blendspace_rejected,blendspace_unpaired);
}
struct Evidence {std::uint64_t sequence{};bool submitted{},changed{};};
Evidence pending;
struct ArbitrationObservation {
    bool valid{};
    std::uintptr_t scheduler{},state{},action{};
    std::int32_t state_priority{},action_priority{},requested_priority{};
};
ArbitrationObservation arbitration(std::uintptr_t action) noexcept {
    ArbitrationObservation result;std::uintptr_t data{};
    if(!action || !memory::peek(action+contract::action_data,data))return result;
    data&=~std::uintptr_t{4};
    result.valid=data && memory::peek(action+contract::action_scheduler,result.scheduler) && result.scheduler &&
        memory::peek(data+contract::data_priority,result.requested_priority) &&
        memory::peek(result.scheduler+contract::scheduler_pending_state,result.state) &&
        memory::peek(result.scheduler+contract::scheduler_state_priority,result.state_priority) &&
        memory::peek(result.scheduler+contract::scheduler_pending_action,result.action) &&
        memory::peek(result.scheduler+contract::scheduler_action_priority,result.action_priority);
    return result;
}
#endif
std::uintptr_t pointer(std::uintptr_t at) noexcept {
    std::uintptr_t value{};return memory::peek(at,value)?value:0;
}
bool guid_is(std::uintptr_t object,const contract::Guid& expected) noexcept {
    contract::Guid actual{};return object>=0x10000+contract::asset_guid_prefix &&
        memory::peek(object-contract::asset_guid_prefix,actual) && actual==expected;
}
bool assets_current() noexcept {return native_assets_current(std::span{assets},guid_is);}
// Admission and tap delivery require exact live/publication agreement. Only a
// final neutral reservation may await publication of live stance preparation;
// that observation still uses the original frame lease and completion clock.
bool current(const NoBailSkater& skater,const InputNativeContext& native,std::uint64_t now,
             bool neutral_observation=false) noexcept {
    NoBailSkater before{},after{};std::uint32_t state{},stance{};
    return permitted && ready && assets_current() && native.required && native.fresh(now) &&
        no_bail_skater(before) && before==skater && before.base==image &&
        memory::peek(skater.context+contract::physics_state,state) && state==native.flip.state &&
        memory::peek(skater.context+contract::stance_flags,stance) &&
        ((stance&0x60u)==native.flip.stance ||
         (neutral_observation && input.active() && input.was_issued() &&
          ((native.contacts_known && (native.contacts&0xc000u) && !(native.flip.stance&~0x60u)) ||
           ((stance&0x60u)^native.flip.stance)==game::build::v20260929::launches::stance_switch_mask))) &&
        no_bail_skater(after) && after==before;
}
void retire() noexcept {
    awaiting_consumer.store(false,std::memory_order_release);
#if defined(DINGOSDK_DEV_TOOLS)
    if(owner.context && input.sequence())pending={input.sequence(),input.was_issued(),input.observed_request_bit_change()};
#endif
    input.cancel();owner={};latest_native={};last_poll=0;
}
void transition(std::uintptr_t context,const bool* predicate,const bool* flags) {
    if(!awaiting_consumer.load(std::memory_order_acquire)) {
        original_transition(context,predicate,flags);return;
    }
    bool requested=false;
    std::uint64_t sequence{};
    {
        std::unique_lock lock(mutex,std::try_to_lock);
        const auto now=GetTickCount64();
        if(lock.owns_lock() && input.active() && !input.was_issued() &&
           current(owner,latest_native,now) && now>=last_poll &&
           now-last_poll<=InputTiming::native_sample_lease_ms &&
           transition_scope([](auto at,auto& value){return memory::peek(at,value);},image,
               profile_runtime::executing_expression,context,reinterpret_cast<std::uintptr_t>(predicate),
               reinterpret_cast<std::uintptr_t>(flags),owner.entity,assets[0].object) && input.issued(latest_native,now)) {
            requested=true;sequence=input.sequence();
            awaiting_consumer.store(false,std::memory_order_release);
        }
    }
    // Only replace this invocation's input predicate. The original callback
    // retains its branch eligibility, timers and actor lifecycle. Never write a
    // stance bit, animation state, heading or velocity, or call it a second time.
    const bool selected=true;
#if defined(DINGOSDK_DEV_TOOLS)
    const auto action=sequence?pointer(context+contract::consumer_action):0;
    const auto prior_branch=action?pointer(action+contract::action_branch):0;
    const auto prior_arbitration=sequence?arbitration(action):ArbitrationObservation{};
#endif
    original_transition(context,requested?&selected:predicate,flags);
#if defined(DINGOSDK_DEV_TOOLS)
    if(sequence) {
        // Observe the original consumer's result once. Zero authored dwell
        // rules out arbitrary longer input pulses; these fields distinguish
        // branch resolution from arbitration and later actor/foot execution.
        std::uintptr_t branch{};
        std::uint8_t pending_action{},native_flags{};
        float elapsed{},truth_elapsed{},truth_duration{},transition_time{};
        const auto data=action?pointer(action+contract::action_data)&~std::uintptr_t{4}:0;
        const bool observed=action && data && pointer(context+contract::consumer_action)==action &&
            memory::peek(action+contract::action_branch,branch) &&
            memory::peek(action+contract::action_pending,pending_action) &&
            memory::peek(action+contract::action_elapsed,elapsed) &&
            memory::peek(action+contract::action_truth_elapsed,truth_elapsed) &&
            memory::peek(data+contract::data_truth_duration,truth_duration) &&
            memory::peek(data+contract::data_transition_time,transition_time) &&
            memory::peek(reinterpret_cast<std::uintptr_t>(flags),native_flags);
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE STANCE REQUEST: sequence={} native_transition_consumer=true observed={} branch_before={} branch_after={} pending={} flags={} elapsed={} truth_elapsed={} truth_duration={} transition_time={} physical_completion=unverified.",
            sequence,observed,prior_branch,branch,pending_action,native_flags,elapsed,truth_elapsed,truth_duration,transition_time);
        const auto after=observed?arbitration(action):ArbitrationObservation{};
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE NATIVE STANCE ARBITRATION: sequence={} observed={} same_scheduler={} requested_priority={} scheduler={} state_before={} state_priority_before={} state_after={} state_priority_after={} action_before={} action_priority_before={} action_after={} action_priority_after={} physical_completion=unverified.",
            sequence,prior_arbitration.valid && after.valid,
            prior_arbitration.valid && after.valid && prior_arbitration.scheduler==after.scheduler,
            after.requested_priority,after.scheduler,prior_arbitration.state,prior_arbitration.state_priority,
            after.state,after.state_priority,prior_arbitration.action,prior_arbitration.action_priority,after.action,after.action_priority);
    }
#else
    (void)sequence;
#endif
}
bool install_transition(std::uintptr_t base) noexcept {
    if(!supported_build::running_image_matches(base))return false;
    std::array<unsigned char,32> bytes{};
    if(!memory::peek(base+contract::transition_consumer,bytes) || bytes!=contract::transition_consumer_prefix)return false;
    auto* target=reinterpret_cast<void*>(base+contract::transition_consumer);
    void* original{};
    if(hook_prepare(target,reinterpret_cast<void*>(&transition),&original)!=HookOk)return false;
    original_transition=reinterpret_cast<TransitionConsumer>(original);
    HookBatch batch;
    return hook_enable(target)==HookOk;
}
}
void tick(std::uintptr_t base,bool gameplay) noexcept {
#if defined(DINGOSDK_DEV_TOOLS)
    drain_producers();
    Evidence evidence{};
#endif
    {
        std::lock_guard lock(mutex);const auto now=GetTickCount64();
        permitted=gameplay && base && (!image || image==base);
        if(!permitted || (input.active() && (now<last_poll || now-last_poll>InputTiming::native_sample_lease_ms)))retire();
        if(permitted) {
            if(!hook_attempted){hook_attempted=true;hook_ready=install_transition(base);}
            if(!image) {
                image=base;
                assets[0]={contract::transition_asset.name,contract::transition_asset.guid,0};
            }
            if(ready && !assets_current()){ready=false;retire();}
            if(!ready && now>=retry_at) {
                retry_at=now+1000;
                const auto find=game::native_data().find_asset;
                if(find) {
                    for(auto& asset:assets) {
                        if(guid_is(asset.object,asset.guid))continue;
                        asset.object=0;
                        for(std::uint16_t domain=0;domain<0xbbf;++domain) {
                            if(!pointer(image+contract::domain_owners+8ULL*domain))continue;
                            const auto object=find(domain,asset.name);
                            if(guid_is(object,asset.guid)){asset.object=object;break;}
                        }
                    }
                    ready=assets_current();
                }
            }
        }
#if defined(DINGOSDK_DEV_TOOLS)
        evidence=pending;pending={};
#endif
    }
#if defined(DINGOSDK_DEV_TOOLS)
    if(evidence.sequence)logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE NATIVE STANCE END: sequence={} transition_submitted={} request_bit20_changed={} physical_stance_verified=false physical_heading_momentum_acceptance=unverified.",
        evidence.sequence,evidence.submitted,evidence.changed);
#endif
}
bool available() noexcept {
    std::lock_guard lock(mutex);return permitted && hook_ready && ready && assets_current();
}
bool request(const NoBailSkater& skater,const InputRequest& request,const InputNativeContext& native,std::uint64_t now) noexcept {
    std::lock_guard lock(mutex);
    // A replacement local skater can dispatch its first physical RT before
    // final_controls retires the old owner. Retire only that stale lease here.
    if(input.active() && (skater!=owner || !current(skater,native,now,true) ||
       now<last_poll || now-last_poll>InputTiming::native_sample_lease_ms ||
       !input.observe(native,now,true)))retire();
    if(!hook_ready || request.action!=InputAction::switch_stance || request.input_sequence!=request.trigger.press.sequence ||
       !current(skater,native,now) || !input.start(request.trigger,native,now))return false;
    owner=skater;latest_native=native;last_poll=now;++serial;
    awaiting_consumer.store(true,std::memory_order_release);return true;
}
StanceControl controls(const NoBailSkater& skater,const InputNativeContext& native,std::uint64_t now,std::uint64_t tick) noexcept {
    std::lock_guard lock(mutex);
    if(!input.active())return {};
    if(skater!=owner || !current(skater,native,now,true)){retire();return {};}
    (void)tick;
    last_poll=now;latest_native=native;
    if(!input.observe(native,now,true)){retire();return {};}
    // Reserve neutral face output while native EAT consumes the request and
    // attempts its transition. Delivery is not proof of a physical foot change.
    return {true,0,serial,5};
}
void delivered(const NoBailSkater& skater,const InputNativeContext& native,StanceControl control,
               std::uint16_t final_buttons,std::uint64_t now,std::uint64_t tick) noexcept {
    std::lock_guard lock(mutex);
    (void)tick;
    const bool neutral_observation=control.owned && control.phase==5 && !control.buttons && !final_buttons;
    if(skater!=owner || !current(skater,native,now,neutral_observation) ||
       !input.active() || control.serial!=serial || !neutral_observation)retire();
}
void cancel() noexcept {std::lock_guard lock(mutex);retire();}
#if defined(DINGOSDK_DEV_TOOLS)
void observed_actor_initialized(std::uintptr_t actor,float start_tick,
                                std::uintptr_t view,std::uintptr_t parameters) noexcept {
    if(!producer.until.load(std::memory_order_acquire))return;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return;}
    const auto now=GetTickCount64();
    if(!producer.pending || now>=producer.until.load(std::memory_order_acquire))return;
    const auto sample=actor_sample(actor,view);if(!sample)return;
    if(!std::isfinite(start_tick)){++producer.actor_rejected;return;}
    ActorRow row{*sample,now,now,parameters,sample->tick,0,start_tick,true};
    row.initialization=read_native_actor_parameters([](auto at,auto& v){return memory::peek(at,v);},
        producer.owner.base,parameters);
    namespace layout=game::build::v20260929::native_actor;
    std::uint8_t mirrored{};
    if(memory::peek(actor+layout::actor_mirrored,mirrored) && mirrored<=1)row.actor_mirrored=mirrored;
    row.content_flags_known=memory::peek(sample->asset+layout::asset_content_flags,row.content_flags);
    append_actor(row);
}
ActorProbeTicket before_actor_evaluate(std::uintptr_t actor,std::uintptr_t context,float delta) noexcept {
    if(!producer.until.load(std::memory_order_acquire))return {};
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return {};}
    const auto now=GetTickCount64();
    if(!producer.pending || now>=producer.until.load(std::memory_order_acquire))return {};
    std::uintptr_t view{};
    if(!memory::peek(context+game::build::v20260929::arcade_held_flip::evaluation_view,view))return {};
    const auto sample=actor_sample(actor,view);if(!sample)return {};
    if(!std::isfinite(delta)){++producer.actor_rejected;return {};}
    ++producer.actor_started;
    return {*sample,producer.epoch,now,delta};
}
void after_actor_evaluate(const ActorProbeTicket& ticket,std::uintptr_t context) noexcept {
    if(!ticket.epoch || !producer.until.load(std::memory_order_acquire))return;
    const PreserveLastError error;
    std::unique_lock lock(producer.mutex,std::try_to_lock);
    if(!lock.owns_lock()){producer.dropped.fetch_add(1,std::memory_order_relaxed);return;}
    const auto now=GetTickCount64();
    if(!producer.pending || ticket.epoch!=producer.epoch)return;
    if(now<ticket.ms || now>=producer.until.load(std::memory_order_acquire)) {
        ++producer.actor_rejected;return;
    }
    std::uintptr_t view{};
    if(!memory::peek(context+game::build::v20260929::arcade_held_flip::evaluation_view,view)) {
        ++producer.actor_rejected;return;
    }
    const auto sample=actor_sample(ticket.before.actor,view);if(!sample)return;
    if(sample->asset!=ticket.before.asset || sample->guid_words!=ticket.before.guid_words ||
       sample->duration!=ticket.before.duration){++producer.actor_rejected;return;}
    ++producer.actor_paired;
    append_actor({*sample,now,ticket.ms,0,ticket.before.tick,ticket.delta,0,false});
}
bool capture_producers(unsigned milliseconds) noexcept {
    std::lock_guard lock(producer.mutex);
    if(!milliseconds) {
        if(!producer.pending)return false;
        producer.until.store(0,std::memory_order_release);return true;
    }
    if(milliseconds>5000 || producer.pending)return false;
    NoBailSkater skater{};std::uintptr_t model{},provider{};
    if(!no_bail_skater(skater) || !supported_build::running_image_matches(skater.base) ||
       !memory::peek(skater.core+animation::model,model) || model<0x10000 || (model&7) ||
       !memory::peek(skater.core+animation::provider,provider) || provider<0x10000 || (provider&7))return false;
    std::array<std::uintptr_t,producer_names.size()> descriptors{};
    for(const auto offset:{animation::input,animation::output}) {
        std::uintptr_t graph{};
        if(!memory::peek(provider+offset,graph))continue;
        graph&=~std::uintptr_t{4};
        if(graph<0x10000 || (graph&7))continue;
        for(std::uintptr_t slot=0;slot<animation::graph_bytes;slot+=sizeof(std::uintptr_t)) {
            std::uintptr_t descriptor{},type{},secondary{};char name[96]{};
            if(!memory::peek(graph+slot,descriptor))break;
            descriptor&=~std::uintptr_t{4};
            if(descriptor<0x10000 || (descriptor&7) ||
               !memory::peek(descriptor+animation::type,type) || type!=skater.base+animation::bool_type ||
               !memory::peek(descriptor+animation::secondary_type,secondary) || secondary!=skater.base+animation::bool_secondary ||
               memory::peek_cstring(descriptor+animation::bool_name,name,sizeof(name))<0)continue;
            for(std::size_t i=0;i<producer_names.size();++i)
                if(!descriptors[i] && producer_names[i]==name)descriptors[i]=descriptor;
        }
    }
    // Mirroring is the positive-control producer. Missing other properties
    // are recorded by the mask, never inferred false or force-initialized.
    if(!descriptors[0])return false;
    if(!producer.attached) {
        auto bytes=animation::bool_setter_prefix;
        if(!memory::peek(skater.base+animation::bool_setter,bytes) || bytes!=animation::bool_setter_prefix)return false;
        auto* target=reinterpret_cast<void*>(skater.base+animation::bool_setter);void* original{};
        if(hook_prepare(target,reinterpret_cast<void*>(&observe_bool_setter),&original)!=HookOk)return false;
        original_bool_setter=reinterpret_cast<BoolSetter>(original);
        HookBatch batch;
        if(hook_enable(target)!=HookOk)return false;
        producer.attached=true;
    }
    if(!producer.factory_attached) {
        namespace layout=game::build::v20260929::native_actor;
        auto bytes=layout::factory_prefix;
        if(!memory::peek(skater.base+layout::factory,bytes) || bytes!=layout::factory_prefix)return false;
        auto* target=reinterpret_cast<void*>(skater.base+layout::factory);void* original{};
        if(hook_prepare(target,reinterpret_cast<void*>(&observe_actor_factory),&original)!=HookOk)return false;
        original_actor_factory=reinterpret_cast<ActorFactory>(original);
        HookBatch batch;
        if(hook_enable(target)!=HookOk)return false;
        producer.factory_attached=true;
    }
    if(!producer.blendspace_attached) {
        namespace layout=game::build::v20260929::native_actor;
        auto bytes=layout::blendspace_evaluate_prefix;
        if(!memory::peek(skater.base+layout::blendspace_evaluate,bytes) || bytes!=layout::blendspace_evaluate_prefix)return false;
        auto* target=reinterpret_cast<void*>(skater.base+layout::blendspace_evaluate);void* original{};
        if(hook_prepare(target,reinterpret_cast<void*>(&observe_blendspace_evaluate),&original)!=HookOk)return false;
        original_blendspace_evaluate=reinterpret_cast<BlendspaceEvaluate>(original);
        HookBatch batch;
        if(hook_enable(target)!=HookOk)return false;
        producer.blendspace_attached=true;
    }
    producer.owner=skater;producer.model=model;producer.descriptors=descriptors;
    producer.count=producer.drained=0;
    producer.actor_count=producer.actors_drained=0;producer.actor_rejected=0;
    producer.actor_started=producer.actor_paired=producer.actor_foreign_view=0;
    producer.factory_count=producer.factories_drained=0;
    producer.factory_started=producer.factory_paired=producer.factory_rejected=0;
    producer.blendspace_count=producer.blendspaces_drained=0;
    producer.blendspace_started=producer.blendspace_paired=producer.blendspace_rejected=0;
    producer.dropped.store(0,std::memory_order_relaxed);
    producer.pending=true;++producer.epoch;
    unsigned mask{};for(unsigned i=0;i<descriptors.size();++i)if(descriptors[i])mask|=1u<<i;
    const auto now=GetTickCount64();
    logging::log(logging::Level::info,logging::Channel::skater,
        "ARCADE STANCE PRODUCER BEGIN: epoch={} ms={} duration={} property_mask={} observational=true physical_completion=unverified.",
        producer.epoch,now,milliseconds,mask);
    producer.until.store(now+milliseconds,std::memory_order_release);
    return true;
}
#endif
}
