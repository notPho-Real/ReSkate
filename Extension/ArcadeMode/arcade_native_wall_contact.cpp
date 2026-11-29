#include "arcade_native_wall_contact.h"
#include "arcade_mode.h"
#include "arcade_wallplant_runtime.h"
#include "Extension/Profile/local_profile_runtime.h"
#include "Extension/Skater/client_source_spawn.h"
#include "Engine/Game/Build/20260929/no_bail.h"
#include "arcade_contact_owner.h"
#include "arcade_static_world_owner.h"
#include "Engine/Game/World/physics_component_owner.h"
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Core/Log/logging.h"
#include "Engine/Game/Build/20260929/arcade_wall_contact.h"
#include "Engine/Game/Build/20260929/arcade_native_probe.h"
#include "Engine/Game/Build/20260929/skater_movement.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Engine/Game/Build/image_identity.h"
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <Windows.h>
#include <algorithm>
#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace dingosdk::arcade_mode::native_wall_contact {
namespace {
namespace c=game::build::v20260929::arcade_wall_contact;
namespace r=game::build::v20260929::rigid_bodies;
namespace p=game::build::v20260929::physics_bodies;
namespace b=game::build::v20260929::skater_body;
namespace rc=game::build::v20260929::remote_collision;
namespace s=game::build::v20260929::skater_state;
using Handle=body_hit_identity::NativeHandle;
using Process=void(*)(std::uintptr_t,std::uintptr_t);
Process original{};
using BoardProcess=void(*)(std::uintptr_t,float,const void*);
BoardProcess original_board{};
using CollisionPredicate=bool(*)(std::uintptr_t,float,float,bool);
CollisionPredicate original_collision{};
using CollectCauses=void(*)(std::uintptr_t,bool);
CollectCauses original_causes{};
using ImpactPredicate=bool(*)(std::uintptr_t,const float*,bool);
ImpactPredicate original_impact{};
using PosePredicate=bool(*)(std::uintptr_t,const float*);
PosePredicate original_pose{};
struct CollisionScope {NoBailSkater owner{};std::uintptr_t collector{};std::uint64_t serial{};};
thread_local CollisionScope collision_scope{};
struct ResponseScope {
    std::uintptr_t collector{};
    CollisionScope collision{};
    Snapshot board{},rig{};
    WallplantCommand command{};
    bool armed{},pose_used{};
};
thread_local ResponseScope* response_scope{};
thread_local ResponseScope publication_response{};
std::atomic<bool> permitted{},material_permitted{},ready{},rig_ready{},materials_ready{};

std::uintptr_t image{};
std::mutex mutex;
Snapshot latest{};
Snapshot latest_board{};
std::uint64_t serial{};
std::array<std::uint64_t,2> source_serials{};
unsigned reports{};
std::array<unsigned,2> air_steps{},step_reports{};
template<class T> bool read(std::uintptr_t at,T& value) noexcept {return memory::peek(at,value);}
std::uintptr_t pointer(std::uintptr_t at) noexcept {std::uintptr_t value{};return read(at,value)?value:0;}
bool finite(Vec v) noexcept {
    for(float x:v)if(!std::isfinite(x)||std::abs(x)>100000)return false;
    return true;
}
bool qualify(Contact& contact) noexcept {
    if(!ready.load(std::memory_order_acquire)||!contact.shape.world||contact.shape.index>=1048576||contact.shape.generation>255)return false;
    const auto world=contact.shape.world;
    const auto state=pointer(world+p::store_offset);
    if(!state)return false;
    auto reader=[](auto at,auto& out){return read(at,out);};
    const auto world_current=[&]{return pointer(world+p::store_offset)==state;};
    const auto shape_current=[&](const Handle& h){
        std::uint8_t bits{},generation{};
        return world_current() && h.world==world && h.index<1048576 && h.generation<=255 &&
            body_hit_identity::element(reader,pointer(state+r::shape_allocated_bits),h.index>>3,bits) &&
            (bits&(1u<<(h.index&7u))) &&
            body_hit_identity::element(reader,pointer(state+r::shape_generations),h.index,generation) && generation==h.generation;
    };
    const auto allocated=[&](std::uint32_t index){
        std::uint32_t capacity{};std::uint8_t bits{};
        const auto array=pointer(state+r::allocated_bits);
        return read(state+r::body_capacity,capacity) && capacity<=1048576 && index<capacity &&
            body_hit_identity::element(reader,array,index>>3,bits) && (bits&(1u<<(index&7u)));
    };
    const auto body_current=[&](const Handle& h){
        std::uint32_t generation{};
        return h.world==world && allocated(h.index) &&
            body_hit_identity::element(reader,pointer(world+r::world_body_generations),h.index,generation) && generation==h.generation;
    };
    Handle body{};
    if(!body_hit_identity::resolve(world,state,contact.shape,body,reader,world_current,shape_current,allocated,body_current))return false;
    std::uint8_t dynamic{},keyframed{},dynamic_after{},keyframed_after{};
    const auto dynamic_array=pointer(state+r::dynamic_bits);
    const auto keyframed_array=pointer(state+c::keyframed_bits);
    if(!body_hit_identity::element(reader,dynamic_array,body.index>>3,dynamic)||
       !body_hit_identity::element(reader,keyframed_array,body.index>>3,keyframed))return false;
    const auto categories=pointer(state+r::shape_categories);
    std::uint32_t mask{},mask_after{};
    const bool known=body_hit_identity::element(reader,categories,contact.shape.index,mask);
    if(!world_current()||!shape_current(contact.shape)||!body_current(body)||
       pointer(state+r::dynamic_bits)!=dynamic_array||pointer(state+c::keyframed_bits)!=keyframed_array||
       !body_hit_identity::element(reader,dynamic_array,body.index>>3,dynamic_after)||dynamic_after!=dynamic||
       !body_hit_identity::element(reader,keyframed_array,body.index>>3,keyframed_after)||keyframed_after!=keyframed||
       pointer(state+r::shape_categories)!=categories||
       (known && (!body_hit_identity::element(reader,categories,contact.shape.index,mask_after)||mask_after!=mask)))return false;
    contact.body=body;contact.world_store=state;contact.identity_valid=true;
    contact.static_body=((dynamic|keyframed)&(1u<<(body.index&7u)))==0;
    contact.categories=mask;contact.categories_known=known;
    return true;
}
bool capture_raw(Snapshot& next,std::uintptr_t vector,std::size_t body_count) noexcept {
    std::array<std::uintptr_t,2> range{},after{};
    if(!vector||!read(vector,range)||range[1]<range[0]||(range[1]-range[0])%c::record_size||
       (range[1]-range[0])/c::record_size>next.contacts.size())return false;
    if(range[1]!=range[0] && !range[0])return false;
    next.count=static_cast<std::size_t>((range[1]-range[0])/c::record_size);
    for(std::size_t i=0;i<next.count;++i) {
        const auto at=range[0]+i*c::record_size;auto& contact=next.contacts[i];
        std::uintptr_t own{},other{},own_entity{};
        if(!read(at+c::normal,contact.normal)||!read(at+c::point,contact.point)||
           !read(at+c::bone,contact.bone)||!read(at+c::shape,contact.shape)||
           !read(at+game::build::v20260929::contact_material::packed_other,contact.packed_material)||
           !read(at+c::own_collidable,own)||!read(at+c::other_collidable,other)||!read(at+c::fallback_kind,contact.kind)||
           contact.bone>=body_count||!finite(contact.normal)||!finite(contact.point))return false;
        if(own==UINTPTR_MAX||other==UINTPTR_MAX)continue;
        if(other) {
            if(!read(other+c::collidable_entity,contact.other_entity))return false;
            if(contact.other_entity && !read(contact.other_entity+c::entity_kind,contact.kind))return false;
        }
        if(own && (!read(own+c::collidable_entity,own_entity)||
           (other && own_entity==contact.other_entity)))continue;
        const float norm=std::hypot(contact.normal[0],contact.normal[1],contact.normal[2]);
        if(norm>=.99f && norm<=1.01f)(void)qualify(contact);
    }
    NoBailSkater again{};
    if(!read(vector,after)||range!=after||!no_bail_skater(again)||again!=next.owner)return false;
    next.valid=true;return true;
}
bool begin_snapshot(Snapshot& next,const NoBailSkater& owner,float seconds,Source source) noexcept {
    next.owner=owner;next.seconds=seconds;next.source=source;
    next.sampled_at=GetTickCount64();next.physics_thread=GetCurrentThreadId();
    return std::isfinite(seconds)&&seconds>0&&seconds<=1&&
        read(owner.context+game::build::v20260929::arcade_native_probe::selected_state,next.state)&&
        read(owner.context+game::build::v20260929::skater_movement::context_velocity,next.velocity)&&finite(next.velocity);
}
void publish(Snapshot next) {
    std::lock_guard lock(mutex);
    if(!permitted.load(std::memory_order_acquire) &&
       !(next.source==Source::board && material_permitted.load(std::memory_order_acquire)))return;
    next.serial=++serial;
    const auto source=static_cast<std::size_t>(next.source);
    next.source_serial=++source_serials[source];
    if(next.source==Source::board)latest_board=next;else latest=next;
    const bool airborne=next.state==200||next.state==201;
    if(!airborne&&next.source!=Source::board)return;
    if(airborne)++air_steps[source];
    if(airborne && step_reports[source]<40 && (air_steps[source]<=8 || air_steps[source]%120==0)) {
        ++step_reports[source];
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALL CONTACT STEP: ms={} serial={} seconds={} state={} raw_contacts={} physics_thread={} source={} source_serial={} state_after={} after_valid={} velocity_after={},{},{}.",
            next.sampled_at,next.serial,next.seconds,next.state,next.count,next.physics_thread,
            next.source==Source::board?"board":"rig",next.source_serial,next.state_after,next.after_valid,
            next.velocity_after[0],next.velocity_after[1],next.velocity_after[2]);
    }
    for(std::size_t i=0;i<next.count && reports<256;++i) {
        const auto& contact=next.contacts[i];
        if(std::abs(contact.normal[1])>.25f)continue;
        ++reports;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALL CONTACT: ms={} serial={} seconds={} state={} bone={} point={},{},{} normal={},{},{} velocity={},{},{} kind={} shape_world={} shape={} generation={} body={} body_generation={} identity={} static={} categories_known={} categories={} source={} source_serial={} state_after={} after_valid={} velocity_after={},{},{} wall_admission=unverified.",
            next.sampled_at,next.serial,next.seconds,next.state,contact.bone,contact.point[0],contact.point[1],contact.point[2],
            contact.normal[0],contact.normal[1],contact.normal[2],next.velocity[0],next.velocity[1],next.velocity[2],
            contact.kind,contact.shape.world,contact.shape.index,contact.shape.generation,contact.body.index,
            contact.body.generation,contact.identity_valid,contact.static_body,contact.categories_known,contact.categories,
            next.source==Source::board?"board":"rig",next.source_serial,next.state_after,next.after_valid,
            next.velocity_after[0],next.velocity_after[1],next.velocity_after[2]);
    }
}
bool capture(Snapshot& next,std::uintptr_t summaries,std::uintptr_t input) {
    if(!permitted.load(std::memory_order_acquire))return false;
    NoBailSkater owner{};
    if(!no_bail_skater(owner)||owner.base!=image)return false;
    const auto holder=pointer(owner.rig+b::contact_holder_offset);
    if(!holder||pointer(holder+b::contact_struct_offset)!=summaries)return false;
    {std::lock_guard lock(mutex);latest={};next.board_serial=latest_board.serial;}
    float seconds{};
    if(!read(input+c::input_seconds,seconds)||!begin_snapshot(next,owner,seconds,Source::rig)||
       !capture_raw(next,pointer(input+c::input_contacts),b::body_bone_count)||
       pointer(holder+b::contact_struct_offset)!=summaries)return false;
    next.summaries=summaries;
    // The outer rig processor rebuilds these after this contact callback.
    // Keep its unmodified preceding pose as the admission baseline.
    next.pose_before_valid=read(owner.rig+c::pose_vectors,next.pose_before);
    return true;
}
void hooked(std::uintptr_t summaries,std::uintptr_t input) {
    Snapshot next{};bool captured=false;
    try {captured=capture(next,summaries,input);} catch(...) {}
    original(summaries,input);
    if(!captured)return;
    try {
        NoBailSkater owner{};
        const auto holder=pointer(next.owner.rig+b::contact_holder_offset);
        if(!no_bail_skater(owner)||owner!=next.owner||!holder||
           pointer(holder+b::contact_struct_offset)!=summaries||
           !read(summaries+c::summary_impacts,next.impacts))return;
        std::uint8_t report{};
        next.body_report_known=read(summaries+c::summary_body_contact,report) && report<=1;
        next.body_report=next.body_report_known && report!=0;
        next.processed=true;
        publish(next);
    } catch(...) {}
}
std::uintptr_t owned_board(const NoBailSkater& owner) noexcept {
    const auto holder=pointer(owner.core+s::board_holder_offset);
    const auto board=holder?pointer(holder+s::board_physics_offset):0;
    if(!board||pointer(board)!=image+s::board_physics_vtable)return 0;
    const auto bodies=pointer(board+s::physics_bodies_offset);
    std::uint32_t count{};
    return bodies&&read(bodies,count)&&count==s::board_body_count&&
        pointer(bodies+s::body_owner_offset)==board ? board : 0;
}
std::uintptr_t board_vector(std::uintptr_t board) noexcept {
    const auto provider=pointer(board+c::board_provider);
    if(!provider||pointer(provider)!=image+c::provider_vtable||
       pointer(image+c::provider_vtable+0x68)!=image+c::provider_getter)return 0;
    const auto vector=contact_owner::vector(provider,board,[](auto at,auto& out){return read(at,out);});
    return pointer(board+c::board_provider)==provider ? vector : 0;
}
bool capture_board(Snapshot& next,std::uintptr_t board,float seconds) {
    if(!permitted.load(std::memory_order_acquire) && !material_permitted.load(std::memory_order_acquire))return false;
    // A failed owner read for this invocation must not leave a prior board
    // collision available to its later classification callback.
    {std::lock_guard lock(mutex);latest_board={};}
    NoBailSkater owner{};
    if(!no_bail_skater(owner)||owner.base!=image||owned_board(owner)!=board)return false;
    if(!begin_snapshot(next,owner,seconds,Source::board))return false;
    const auto vector=board_vector(board);
    return capture_raw(next,vector,s::board_body_count)&&board_vector(board)==vector;
}
void hooked_board(std::uintptr_t board,float seconds,const void* up) {
    Snapshot next{};bool captured=false;
    try {captured=capture_board(next,board,seconds);} catch(...) {}
    // No altered inputs, native state, extra native call, or repeated response.
    original_board(board,seconds,up);
    if(!captured)return;
    try {
        NoBailSkater after{};
        if(!no_bail_skater(after)||after!=next.owner||owned_board(after)!=board)return;
        next.after_valid=read(after.context+game::build::v20260929::arcade_native_probe::selected_state,next.state_after)&&
            read(after.context+game::build::v20260929::skater_movement::context_velocity,next.velocity_after)&&finite(next.velocity_after);
        if(next.after_valid)publish(next);
    } catch(...) {}
}
bool consume_published_report(std::uintptr_t address) noexcept {
    if(address<0x10000 || address>memory::highest_user_address)return false;
    __try {
        return _InterlockedCompareExchange8(reinterpret_cast<volatile char*>(address),0,1)==1;
    } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}
bool requests_uncontested(const NoBailSkater& owner,std::uintptr_t collector) noexcept {
    namespace bail=game::build::v20260929::no_bail;
    std::array<std::uint8_t,c::collector_flag_count> flags{};
    std::uint32_t count{},impact{},animation{};
    return collector && pointer(owner.core+c::core_causes)==collector &&
        pointer(collector+c::collector_context)==owner.context &&
        read(collector+c::collector_flags,flags) &&
        std::all_of(flags.begin(),flags.end(),[](auto flag){return flag==0;}) &&
        read(collector+c::collector_count,count) && count==0 &&
        read(owner.context+bail::body_contact_context_offset,impact) &&
        !(impact&(bail::body_contact_context_mask|bail::impact_request_mask)) &&
        read(owner.context+bail::animation_request_offset,animation) && !(animation&bail::animation_request_mask);
}
bool collision_uncontested(const CollisionScope& scope) noexcept {
    return scope.serial && requests_uncontested(scope.owner,scope.collector);
}
bool hooked_collision(std::uintptr_t collector,float first,float second,bool mode) {
#if defined(_MSC_VER)
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    const bool result=original_collision(collector,first,second,mode);
    if(response_scope)response_scope->armed=false;
    if(!result || caller!=image+c::collision_return || !ready.load(std::memory_order_acquire) ||
       !permitted.load(std::memory_order_acquire) || collision_scope.serial)return result;
    NoBailSkater owner{};
    if(!no_bail_skater(owner))return result;
    Snapshot source{};
    {std::lock_guard lock(mutex);source=latest_board;}
    const auto now=GetTickCount64();
    if(!source.valid || !source.after_valid || source.owner!=owner ||
       source.physics_thread!=GetCurrentThreadId() || now<source.sampled_at || now-source.sampled_at>150 ||
       (source.state!=200 && source.state!=201) || source.state_after!=source.state)return result;
    const CollisionScope scope{owner,collector,source.serial};
    if(!collision_uncontested(scope))return result;
    collision_scope=scope;
    struct Reset {~Reset(){collision_scope={};}} reset;
    bool entered=false;
    try {
        const NativeInputOwner input_owner{owner.base,owner.entity,owner.core,owner.context,owner.rig};
        std::uint64_t at{};
        const auto execution=native_wallplant_context(input_owner,at);
        if(execution.native.valid && native_wallplant_execution_authorized(execution.native,at) &&
           wallplant_runtime::retain_collision_before_response(execution.native,at)) {
            query_arcade_wallplant_collision_geometry();
            if(claim_native_wallplant_contact(execution.native))
                entered=apply_arcade_wallplant_at_collision(execution,source.serial);
        }
    } catch(...) {}
    if(entered && response_scope && response_scope->collector==collector) {
        try {
            auto& response=*response_scope;
            response.collision=scope;response.board=source;
            {std::lock_guard lock(mutex);response.rig=latest;}
            response.command=wallplant_runtime::held_command();
            response.armed=response.command && same_wall_contacts(source,response.rig,
                response.command.body,response.command.contact_normal);
        } catch(...) {response_scope->armed=false;}
    }
    try {
        static unsigned reported{};
        if(reported<64){
            ++reported;
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE WALLPLANT COLLISION: ms={} raw={} owner={} thread={} original_result={} hold_entered={} state={} state_after={} threshold1={} threshold2={} mode={} response_armed={} rig_raw={} rig_count={}.",
                GetTickCount64(),source.serial,owner.core,source.physics_thread,result,entered,
                source.state,source.state_after,first,second,mode,
                response_scope && response_scope->armed,response_scope?response_scope->rig.serial:0,
                response_scope?response_scope->rig.count:0);
        }
    } catch(...) {}
    // The original predicate and contact processors ran. Only this
    // producer yields to a committed, qualified plant; no flags/causes are
    // erased. The same invocation may also consume its matching rig response;
    // other causes and every later invocation retain their native decisions.
    return entered?false:result;
}
void hooked_causes(std::uintptr_t collector,bool mode) {
    const auto pending=wallplant_runtime::held_command();
    publication_response={};
    ResponseScope scope{};scope.collector=collector;
    auto* previous=response_scope;response_scope=&scope;
    struct Reset {ResponseScope* previous;~Reset(){response_scope=previous;}} reset{previous};
    original_causes(collector,mode);
    // Keep authority only for this completed, uncontested contact transaction.
    // Every subsequent collector invalidates it, including an unrelated owner.
    if(!mode && scope.command && scope.rig.body_report_known && scope.rig.body_report &&
       collision_uncontested(scope.collision) && same_wall_contacts(scope.board,scope.rig,
           scope.command.body,scope.command.contact_normal))publication_response=scope;
    // Observe the complete native decision before selection can clear or
    // replace it. Polling after a wipeout cannot identify its first cause.
    const auto command=scope.command?scope.command:pending;
    if(command && ready.load(std::memory_order_acquire) && permitted.load(std::memory_order_acquire)) {
        try {
            NoBailSkater owner{};
            std::array<std::uint8_t,c::collector_flag_count> flags{};
            std::uint32_t count{};
            if(no_bail_skater(owner) && owner.core==command.native.owner.core &&
               owner.context==command.native.owner.context && owner.rig==command.native.owner.rig &&
               pointer(owner.core+c::core_causes)==collector &&
               pointer(collector+c::collector_context)==owner.context &&
               read(collector+c::collector_flags,flags) && read(collector+c::collector_count,count)) {
                std::uint64_t mask{};
                for(std::size_t i=0;i<flags.size();++i)if(flags[i])mask|=std::uint64_t{1}<<i;
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE WALLPLANT COLLECTOR: ms={} input={} owner={} thread={} mode={} count={} flags={} admitted_here={}.",
                    GetTickCount64(),command.input_sequence,owner.core,GetCurrentThreadId(),mode,count,mask,bool(scope.command));
            }
        } catch(...) {}
    }
}
bool contact_response_current(const ResponseScope& response,std::uintptr_t rig,
        Snapshot& board,Snapshot& body,WallplantCommand& command,std::uint64_t& now) {
    if(rig!=response.collision.owner.rig || !ready.load(std::memory_order_acquire) ||
       !permitted.load(std::memory_order_acquire) || !collision_uncontested(response.collision))return false;
    NoBailSkater owner{};command=wallplant_runtime::held_command();
    if(!no_bail_skater(owner)||owner!=response.collision.owner||!command ||
       command.input_sequence!=response.command.input_sequence || command.contact!=response.command.contact ||
       !wallplant_same_observation(command.native,response.command.native))return false;
    {std::lock_guard lock(mutex);board=latest_board;body=latest;}
    if(board.serial!=response.board.serial || body.serial!=response.rig.serial ||
       board.physics_thread!=GetCurrentThreadId() ||
       !same_wall_contacts(board,body,command.body,command.contact_normal))return false;
    for(std::size_t i=0;i<body.count;++i)
        if(!current(body.contacts[i],command.body.world))return false;
    const auto execution=native_wallplant_context(command.native.owner,now);
    return native_wallplant_execution_authorized(execution.native,now) &&
        wallplant_runtime::hold_current(command,now,execution.native);
}
// A contact may displace a limb before the new anchor can drive it away. Only
// that step's newly introduced displacement can join the admitted response.
// Existing pose faults and motion greater than the measured impact can explain
// remain native; neither pose vectors nor collision observations are changed.
bool consume_plant_pose(std::uintptr_t rig,const float* thresholds,
        std::uintptr_t caller,bool result) noexcept {
    if(!response_scope || !response_scope->armed || response_scope->pose_used)return result;
    auto& response=*response_scope;response.pose_used=true;
    if(caller!=image+c::pose_return)return result;
    try {
        Snapshot board{},body{};WallplantCommand command{};std::uint64_t now{};
        if(!contact_response_current(response,rig,board,body,command,now))return result;
        std::array<float,5> limits{};
        std::array<float,8> before{},after{},allowance{};
        std::array<std::array<float,4>,24> pose{};
        const auto magnitude=[](const std::array<float,4>& value) {
            for(float x:value)if(!std::isfinite(x))return -1.f;
            return std::hypot(value[0],value[1],value[2]);
        };
        bool justified=body.pose_before_valid && read(rig+c::pose_vectors,pose) &&
            read(reinterpret_cast<std::uintptr_t>(thresholds),limits);
        for(float limit:limits)justified=justified && std::isfinite(limit) && limit>=0;
        const auto holder=pointer(rig+b::contact_holder_offset);
        std::array<float,8> impacts{};
        justified=justified && holder && pointer(holder+b::contact_struct_offset)==body.summaries &&
            read(body.summaries+c::summary_impacts,impacts) && impacts==body.impacts;
        bool exceeded=false;
        for(std::size_t i=0;i<after.size();++i) {
            const auto bone=c::pose_group_bones[i];
            std::array<float,4> group{};
            if(!read(rig+c::pose_group_vectors[i],group)){justified=false;continue;}
            before[i]=magnitude(body.pose_before[bone]);after[i]=magnitude(group);
            const auto limit=limits[c::pose_threshold_groups[i]];
            justified=justified && before[i]>=0 && after[i]>=0 && before[i]<=limit;
            if(after[i]<=limit)continue;
            exceeded=true;
            bool touched=false;
            for(std::size_t j=0;j<body.count;++j)touched=touched || body.contacts[j].bone==bone;
            // Use this body's measured ordinary/tracked normal impact, not
            // another limb's peak or the requested exit velocity.
            std::array<float,2> peaks{};
            const bool peaks_valid=read(body.summaries+b::bone_records_offset+
                bone*b::bone_record_size+b::bone_peak_offset,peaks) &&
                std::isfinite(peaks[0]) && std::isfinite(peaks[1]) && peaks[0]>=0 && peaks[1]>=0;
            allowance[i]=std::max(peaks[0],peaks[1])*body.seconds;
            justified=justified && peaks_valid;
            justified=justified && touched && group==pose[bone] && std::isfinite(allowance[i]) &&
                allowance[i]>0 && after[i]<=before[i]+allowance[i];
        }
        const bool consumed=result && justified && exceeded;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALLPLANT POSE RESPONSE: ms={} raw={} rig_raw={} input={} original={} consumed={} before={},{},{},{},{},{},{},{} after={},{},{},{},{},{},{},{} allowance={},{},{},{},{},{},{},{} thresholds={},{},{},{},{}.",
            now,board.serial,body.serial,command.input_sequence,result,consumed,
            before[0],before[1],before[2],before[3],before[4],before[5],before[6],before[7],
            after[0],after[1],after[2],after[3],after[4],after[5],after[6],after[7],
            allowance[0],allowance[1],allowance[2],allowance[3],allowance[4],allowance[5],allowance[6],allowance[7],
            limits[0],limits[1],limits[2],limits[3],limits[4]);
        return consumed?false:result;
    } catch(...) {return result;}
}
bool hooked_pose(std::uintptr_t rig,const float* thresholds) {
#if defined(_MSC_VER)
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    const bool result=original_pose(rig,thresholds);
    return consume_plant_pose(rig,thresholds,caller,result);
}
bool consume_plant_impact(std::uintptr_t rig,const float* thresholds,bool mode,
        std::uintptr_t caller,bool result) noexcept {
    if(!response_scope || !response_scope->armed)return result;
    auto& response=*response_scope;
    response.armed=false;
    const auto reject=[&](const char* reason) noexcept {
        try {
            static std::atomic<unsigned> refusals{};
            if(refusals.fetch_add(1,std::memory_order_relaxed)<64)
                logging::log(logging::Level::info,logging::Channel::skater,
                    "ARCADE WALLPLANT CONTACT REFUSAL: raw={} rig_raw={} input={} reason={} original_impact={}.",
                    response.board.serial,response.rig.serial,response.command.input_sequence,reason,result);
        } catch(...) {}
        return result;
    };
    if(!result || mode || caller!=image+c::impact_return || rig!=response.collision.owner.rig ||
       !ready.load(std::memory_order_acquire) || !permitted.load(std::memory_order_acquire) ||
       !collision_uncontested(response.collision))return reject("native_scope");
    try {
        Snapshot board{},body{};WallplantCommand command{};std::uint64_t now{};
        if(!contact_response_current(response,rig,board,body,command,now))return reject("contact_authority");
        const auto holder=pointer(rig+b::contact_holder_offset);
        std::array<float,8> impacts{};std::array<float,5> limits{};
        if(!holder || pointer(holder+b::contact_struct_offset)!=body.summaries ||
           !read(body.summaries+c::summary_impacts,impacts) || impacts!=body.impacts ||
           !read(reinterpret_cast<std::uintptr_t>(thresholds),limits))return reject("summary_changed");
        for(float limit:limits)if(!std::isfinite(limit)||limit<0)return reject("threshold_invalid");
        // Corroborate the predicate's exact eight-summary/five-threshold inputs.
        bool measured_impact=false;
        for(std::size_t i=0;i<impacts.size();++i)
            measured_impact=measured_impact || impacts[i]>limits[c::impact_threshold_groups[i]];
        if(!measured_impact)return reject("impact_not_corroborated");
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALLPLANT CONTACT RESPONSE: ms={} raw={} rig_raw={} input={} original_impact={} consumed=true impacts={},{},{},{},{},{},{},{} thresholds={},{},{},{},{}.",
            now,board.serial,body.serial,command.input_sequence,result,
            impacts[0],impacts[1],impacts[2],impacts[3],impacts[4],impacts[5],impacts[6],impacts[7],
            limits[0],limits[1],limits[2],limits[3],limits[4]);
        return false;
    } catch(...) {return reject("exception");}
}
bool hooked_impact(std::uintptr_t rig,const float* thresholds,bool mode) {
#if defined(_MSC_VER)
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    const bool result=original_impact(rig,thresholds,mode);
    return consume_plant_impact(rig,thresholds,mode,caller,result);
}
// Consume only the semantic report produced by the already-admitted contact.
// Raw contacts, per-bone histories, impulses, causes and request words stay native.
bool finish_contact_publication(std::uintptr_t core) noexcept {
    const auto response=publication_response;publication_response={};
    if(!response.command || core!=response.collision.owner.core)return false;
    try {
        Snapshot board{},body{};WallplantCommand command{};std::uint64_t now{};
        if(!contact_response_current(response,response.collision.owner.rig,board,body,command,now) ||
           !body.body_report_known || !body.body_report)return false;
        const auto holder=pointer(body.owner.rig+b::contact_holder_offset);
        std::uint8_t summary{},published{};
        namespace bail=game::build::v20260929::no_bail;
        const auto trick=pointer(core+s::trick_state_offset);
        const auto contacts=trick?pointer(trick+c::trick_contacts):0;
        if(!holder || pointer(holder+b::contact_struct_offset)!=body.summaries || !contacts ||
           !read(body.summaries+c::summary_body_contact,summary) || summary!=1 ||
           !read(contacts+bail::body_contact_output_offset,published) || published!=1)return false;
        if(!consume_published_report(contacts+bail::body_contact_output_offset))return false;
        logging::log(logging::Level::info,logging::Channel::skater,
            "ARCADE WALLPLANT CONTACT PUBLICATION: ms={} input={} raw={} rig_raw={} original_body_report=true consumed=true.",
            now,command.input_sequence,board.serial,body.serial);
        return true;
    } catch(...) {return false;}
}
bool fingerprint(const game::build::Fingerprint& contract) noexcept {
    std::array<unsigned char,32> actual{};
    return read(image+contract.rva,actual)&&actual==contract.bytes;
}
bool start_board(std::uintptr_t base) noexcept {
    if(ready.load(std::memory_order_acquire))return base==image;
    if(!base||(image&&image!=base)||!supported_build::running_image_matches(base))return false;
    image=base;
    for(const auto& contract:c::board_contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:b::contracts)if(!fingerprint(contract))return false;
    if(!fingerprint(rc::shape_valid)||!fingerprint(rc::body_valid)||
       !fingerprint(r::shape_in_categories)||!fingerprint(c::motion_fixed_contract))return false;
    bool material_contracts=true;
    for(const auto& contract:game::build::v20260929::contact_material::contracts)
        material_contracts=material_contracts && fingerprint(contract);
    materials_ready.store(material_contracts,std::memory_order_release);
    void* relay{};
    auto* target=reinterpret_cast<void*>(base+c::board_process);
    if(hook_prepare(target,reinterpret_cast<void*>(&hooked_board),&relay)!=HookOk)return false;
    original_board=reinterpret_cast<BoardProcess>(relay);
    HookBatch batch;
    if(hook_enable(target)!=HookOk)return false;
    ready.store(true,std::memory_order_release);return true;
}
}
void finish_publication(std::uintptr_t core) noexcept { (void)finish_contact_publication(core); }
bool start(std::uintptr_t base) noexcept {
    if(!start_board(base))return false;
    if(rig_ready.load(std::memory_order_acquire))return true;
    for(const auto& contract:c::contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:game::build::v20260929::physics_owner::contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:game::build::v20260929::physics_owner::component_contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:c::collision_contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:c::impact_contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:c::pose_contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:c::body_report_contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:game::build::v20260929::no_bail::body_contact_contracts)
        if(!fingerprint(contract))return false;
    void* relay{};auto* target=reinterpret_cast<void*>(base+c::process);
    if(hook_prepare(target,reinterpret_cast<void*>(&hooked),&relay)!=HookOk)return false;
    original=reinterpret_cast<Process>(relay);
    auto* collision_target=reinterpret_cast<void*>(base+c::collision_predicate);
    if(hook_prepare(collision_target,reinterpret_cast<void*>(&hooked_collision),&relay)!=HookOk)return false;
    original_collision=reinterpret_cast<CollisionPredicate>(relay);
    auto* causes_target=reinterpret_cast<void*>(base+c::collect_causes);
    if(hook_prepare(causes_target,reinterpret_cast<void*>(&hooked_causes),&relay)!=HookOk)return false;
    original_causes=reinterpret_cast<CollectCauses>(relay);
    auto* impact_target=reinterpret_cast<void*>(base+c::impact_predicate);
    if(hook_prepare(impact_target,reinterpret_cast<void*>(&hooked_impact),&relay)!=HookOk)return false;
    original_impact=reinterpret_cast<ImpactPredicate>(relay);
    auto* pose_target=reinterpret_cast<void*>(base+c::pose_predicate);
    if(hook_prepare(pose_target,reinterpret_cast<void*>(&hooked_pose),&relay)!=HookOk)return false;
    original_pose=reinterpret_cast<PosePredicate>(relay);
    HookBatch batch;
    if(hook_enable(target)!=HookOk)return false;
    if(hook_enable(collision_target)!=HookOk)return false;
    if(hook_enable(causes_target)!=HookOk)return false;
    if(hook_enable(impact_target)!=HookOk)return false;
    if(hook_enable(pose_target)!=HookOk)return false;
    rig_ready.store(true,std::memory_order_release);return true;
}
bool start_materials(std::uintptr_t base) noexcept {
    return start_board(base) && materials_ready.load(std::memory_order_acquire);
}
void enable(bool enabled) noexcept {
    permitted.store(enabled,std::memory_order_release);
    if(!enabled){
        std::lock_guard lock(mutex);latest={};
        if(!material_permitted.load(std::memory_order_acquire))latest_board={};
    }
}
void enable_materials(bool enabled) noexcept {
    material_permitted.store(enabled,std::memory_order_release);
    if(!enabled && !permitted.load(std::memory_order_acquire)){
        std::lock_guard lock(mutex);latest_board={};
    }
}
bool motion_uncontested(const NoBailSkater& owner) noexcept {
    NoBailSkater current_owner{};
    return rig_ready.load(std::memory_order_acquire) && permitted.load(std::memory_order_acquire) &&
        owner.base==image && no_bail_skater(current_owner) && current_owner==owner &&
        requests_uncontested(owner,pointer(owner.core+c::core_causes));
}
bool collision_current(std::uint64_t expected_serial,const NoBailSkater& owner) noexcept {
    if(!expected_serial || collision_scope.serial!=expected_serial || collision_scope.owner!=owner ||
       !permitted.load(std::memory_order_acquire) || !collision_uncontested(collision_scope))return false;
    const auto source=observe(owner,GetTickCount64());
    return source.valid && source.serial==expected_serial && source.source==Source::board && source.after_valid &&
        source.state_after==source.state && (source.state==200 || source.state==201);
}
Snapshot observe(const NoBailSkater& owner,std::uint64_t now) noexcept {
    std::lock_guard lock(mutex);
    if(!permitted.load(std::memory_order_acquire))return {};
    const auto usable=[&](const Snapshot& value) {
        return value.valid&&value.owner==owner&&value.physics_thread==GetCurrentThreadId()&&
            now>=value.sampled_at&&now-value.sampled_at<=150;
    };
    // Preserve the original board path when the later rig path has only empty
    // or self contacts. Native AIR and same-step checks remain in the runtime.
    if(usable(latest_board)&&(latest_board.state==200||latest_board.state==201)) {
        for(std::size_t i=0;i<latest_board.count;++i) {
            const auto& hit=latest_board.contacts[i];
            if(hit.identity_valid&&hit.static_body&&hit.categories_known&&
               hit.kind!=4&&hit.kind!=5&&hit.kind!=8&&hit.kind!=11&&
               std::isfinite(hit.normal[1])&&std::abs(hit.normal[1])<=.1f)return latest_board;
        }
    }
    if(usable(latest))return latest;
    return usable(latest_board)?latest_board:Snapshot{};
}
Snapshot riding_support(const NoBailSkater& owner,std::uint64_t now) noexcept {
    Snapshot value{};
    {
        std::lock_guard lock(mutex);
        if(!material_permitted.load(std::memory_order_acquire) && !permitted.load(std::memory_order_acquire))return {};
        value=latest_board;
    }
    if(!value.valid || !value.after_valid || !value.serial || !value.physics_thread || value.owner!=owner ||
       now<value.sampled_at || now-value.sampled_at>100 || value.state!=value.state_after ||
       (value.state!=100 && value.state!=103))return {};
    if(value.physics_thread!=GetCurrentThreadId()) {
        // P15 publishes valid lip contacts on worker960, then observes the
        // same skater on worker972. Thread affinity alone loses that landing.
        // Re-read the actual board vector; a cached snapshot, matching state
        // or nearby surface alone cannot authorize this passive handoff.
        NoBailSkater before{},after{};
        if(!no_bail_skater(before) || before!=owner)return {};
        const auto board=owned_board(owner);
        const auto vector=board?board_vector(board):0;
        Snapshot rechecked;rechecked.owner=owner;rechecked.source=Source::board;
        if(!vector || !read(owner.context+game::build::v20260929::arcade_native_probe::selected_state,rechecked.state) ||
           !capture_raw(rechecked,vector,s::board_body_count))return {};
        rechecked.after_valid=read(owner.context+game::build::v20260929::arcade_native_probe::selected_state,rechecked.state_after);
        if(!same_riding_contact_records(value,rechecked) || board_vector(board)!=vector ||
           !no_bail_skater(after) || after!=owner || owned_board(after)!=board)return {};
        const auto checked_at=GetTickCount64();
        std::lock_guard lock(mutex);
        if((!material_permitted.load(std::memory_order_acquire) && !permitted.load(std::memory_order_acquire)) ||
           !latest_board.valid || latest_board.serial!=value.serial ||
           checked_at<value.sampled_at || checked_at-value.sampled_at>100)return {};
#if defined(DINGOSDK_DEV_TOOLS)
        static std::atomic<std::uint64_t> reported_at{};
        auto prior=reported_at.load(std::memory_order_relaxed);
        if(checked_at>=prior && checked_at-prior>=500 &&
           reported_at.compare_exchange_strong(prior,checked_at,std::memory_order_relaxed))
            logging::log(logging::Level::info,logging::Channel::skater,
                "ARCADE RIDING SUPPORT HANDOFF: ms={} serial={} source_thread={} observer_thread={} state={} records={} age={} current_records_match=true passive_only=true.",
                checked_at,value.serial,value.physics_thread,GetCurrentThreadId(),value.state,value.count,checked_at-value.sampled_at);
#endif
    }
    return value;
}
SupportMaterial board_material(const NoBailSkater& owner,std::uint64_t now) noexcept {
    if(!materials_ready.load(std::memory_order_acquire))return {};
    Snapshot snap{};
    {
        std::lock_guard lock(mutex);
        if(!material_permitted.load(std::memory_order_acquire))return {};
        snap=latest_board;
    }
    if(!snap.valid || snap.owner!=owner || snap.physics_thread!=GetCurrentThreadId() ||
       !snap.after_valid || snap.state!=100 || snap.state_after!=100 ||
       now<snap.sampled_at || now-snap.sampled_at>150)return {};
    namespace m=game::build::v20260929::contact_material;
    const auto world=pointer(owner.base+rc::game_context_global);
    if(!world || pointer(owner.entity+m::entity_world)!=world)return {};
    std::uint32_t packed{};bool found=false;
    for(std::size_t i=0;i<snap.count;++i) {
        const auto& hit=snap.contacts[i];
        if(hit.bone>=4 || hit.normal[1]<.999f)continue;
        if(!hit.identity_valid || !hit.static_body || !hit.categories_known ||
           hit.kind==4 || hit.kind==5 || hit.kind==8 || hit.kind==11 ||
           !current(hit,hit.shape.world))return {};
        if(found && packed!=hit.packed_material)return {};
        packed=hit.packed_material;found=true;
    }
    if(!found)return {};
    const auto material=contact_material_read::read(owner.base,world,packed,
        [](auto at,auto& value){return read(at,value);});
    if(!material || pointer(owner.base+rc::game_context_global)!=world ||
       pointer(owner.entity+m::entity_world)!=world)return {};
    NoBailSkater after{};
    if(!no_bail_skater(after) || after!=owner)return {};
    std::lock_guard lock(mutex);
    if(!material_permitted.load(std::memory_order_acquire) || latest_board.serial!=snap.serial)return {};
    return {owner,*material,snap.serial,snap.sampled_at,snap.seconds,true};
}
bool current(const Contact& contact,std::uintptr_t expected_world) noexcept {
    if(!contact.identity_valid||contact.shape.world!=expected_world||contact.body.world!=expected_world)return false;
    auto again=contact;
    return qualify(again)&&again.world_store==contact.world_store&&again.body==contact.body&&again.static_body==contact.static_body&&
        again.categories_known==contact.categories_known&&again.categories==contact.categories;
}
bool static_world_owner(const SurfaceGeometryBody& shape,SurfaceGeometryWorldOwner& out) noexcept {
    out={};
    try {
        Contact first{};first.shape={shape.world,shape.index,shape.generation};
        if(!qualify(first) || !first.static_body || !first.categories_known)return false;
        const auto current_owner=[&] {
            auto again=first;
            return qualify(again) && again.static_body && again.categories_known &&
                again.world_store==first.world_store && again.body==first.body && again.categories==first.categories;
        };
        return static_world_owner_detail::observe(shape,
            SurfaceGeometryBody{first.body.world,first.body.index,first.body.generation},first.world_store,
            [](auto at,auto& value){return read(at,value);},current_owner,out,true);
    } catch(...) {out={};return false;}
}
bool local_component_owner(const SurfaceGeometryBody& shape,std::uintptr_t entity,SurfaceGeometryWorldOwner& out) noexcept {
    out={};
    try {
        NoBailSkater local{};
        if(!no_bail_skater(local) || local.base!=image || local.entity!=entity)return false;
        Contact first{};first.shape={shape.world,shape.index,shape.generation};
        if(!qualify(first))return false;
        const auto current_owner=[&] {
            NoBailSkater again{};auto contact=first;
            return no_bail_skater(again) && again==local && qualify(contact) &&
                contact.world_store==first.world_store && contact.body==first.body &&
                contact.categories_known==first.categories_known && contact.categories==first.categories;
        };
        const auto reader=[](auto at,auto& value){return read(at,value);};
        const auto observe=[&](SurfaceGeometryWorldOwner& stamp) {
            return static_world_owner_detail::observe(shape,
                SurfaceGeometryBody{first.body.world,first.body.index,first.body.generation},first.world_store,
                reader,current_owner,stamp) &&
                (physics_component_owner::belongs_to(image,entity,stamp.value,
                    Handle{shape.world,stamp.index,stamp.generation},reader,current_owner) ||
                 physics_component_owner::belongs_to_board(image,entity,stamp.value,
                    Handle{shape.world,stamp.index,stamp.generation},reader,current_owner));
        };
        SurfaceGeometryWorldOwner before{},after{};
        if(!observe(before) || !observe(after) || before!=after || !current_owner())return false;
        out=before;return true;
    }catch(...){out={};return false;}
}
}
