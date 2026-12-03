#include "native_contacts.h"
#include "Engine/Game/Skater/contact_requests.h"
#include "Engine/Game/World/contact_provider.h"
#include "Engine/Game/World/contact_owner_read.h"
#include "Engine/Game/World/physics_component_owner.h"
#include "Engine/Core/Hooks/hooks.h"
#include "Engine/Core/Platform/memory.h"
#include "Engine/Game/Build/20260929/arcade_wall_contact.h"
#include "Engine/Game/Build/20260929/arcade_native_probe.h"
#include "Engine/Game/Build/20260929/skater_movement.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Engine/Game/Build/20260929/contact_material.h"
#include "Engine/Game/Build/image_identity.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <Windows.h>

namespace dingosdk::native_contacts {
namespace {
namespace c=game::build::v20260929::arcade_wall_contact;
namespace r=game::build::v20260929::rigid_bodies;
namespace p=game::build::v20260929::physics_bodies;
namespace b=game::build::v20260929::skater_body;
namespace rc=game::build::v20260929::remote_collision;
namespace s=game::build::v20260929::skater_state;
using Handle=body_hit_identity::NativeHandle;
using BoardProcess=void(*)(std::uintptr_t,float,const void*);
BoardProcess original_board{};
std::atomic<bool> ready{},owners_ready{},components_ready{},materials_ready{},requests_ready{};
std::uintptr_t image{};
std::mutex mutex,start_mutex;
using WorldOwner=surface_probe::OwnerStamp;
struct Surface {
    Handle shape{};
    WorldOwner owner{};
    std::uint64_t revision{},sampled_at{};
};
struct Reader {
    std::uint64_t token{};Listener listener{};Snapshot latest{};
    NoBailSkater surface_owner{};
    std::uint64_t surface_time{};
    std::array<Surface,128> surfaces{};
};
std::uint64_t next_surface{};
std::array<Reader,8> readers{};
std::uint64_t next_token{},serial{};
template<class T> bool read(std::uintptr_t at,T& value) noexcept{return memory::peek(at,value);}
std::uintptr_t pointer(std::uintptr_t at) noexcept{std::uintptr_t value{};return read(at,value)?value:0;}
bool finite(Vec v) noexcept {
    for(float x:v)if(!std::isfinite(x)||std::abs(x)>100000)return false;
    return true;
}
}
namespace detail {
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
       pointer(image+c::provider_vtable+c::provider_getter_slot)!=image+c::provider_getter)return 0;
    const auto vector=contact_provider::vector(provider,board,[](auto at,auto& out){return read(at,out);});
    return pointer(board+c::board_provider)==provider ? vector : 0;
}

}
namespace {
struct Dispatch {std::uint64_t token{};Listener listener{};};
using Readers=std::array<Dispatch,8>;
Readers begin() noexcept {
    Readers active{};
    {
        std::lock_guard lock(mutex);
        for(std::size_t i=0;i<readers.size();++i)if(readers[i].token) {
            active[i]={readers[i].token,readers[i].listener};
            readers[i].latest={};
        }
    }
    for(const auto& reader:active)if(reader.token && reader.listener)reader.listener(reader.token,{});
    return active;
}
void publish(Snapshot next,const Readers& active) noexcept {
    Readers notify{};
    {
        std::lock_guard lock(mutex);
        if(serial==UINT64_MAX)return;
        next.serial=next.source_serial=++serial;
        for(std::size_t i=0;i<readers.size();++i)
            if(active[i].token && readers[i].token==active[i].token) {
                readers[i].latest=next;notify[i]=active[i];
            }
    }
    for(const auto& reader:notify)if(reader.token && reader.listener)reader.listener(reader.token,next);
}
void hooked_board(std::uintptr_t board,float seconds,const void* up) {
    const auto active=begin();
    Snapshot next{};bool captured=false;
    if(std::any_of(active.begin(),active.end(),[](const auto& reader){return reader.token!=0;}))try {
        NoBailSkater owner{};
        if(no_bail_skater(owner) && owner.base==image && detail::owned_board(owner)==board &&
           detail::begin_snapshot(next,owner,seconds,Source::board)) {
            const auto vector=detail::board_vector(board);
            captured=detail::capture_raw(next,vector,s::board_body_count) && detail::board_vector(board)==vector;
        }
    } catch(...) {}
    // Exactly one unmodified native processor invocation, including invalid
    // captures and unsubscribed callbacks. This observer never consumes response.
    original_board(board,seconds,up);
    if(!captured)return;
    try {
        NoBailSkater after{};
        if(!no_bail_skater(after)||after!=next.owner||detail::owned_board(after)!=board)return;
        next.after_valid=read(after.context+game::build::v20260929::arcade_native_probe::selected_state,next.state_after)&&
            read(after.context+game::build::v20260929::skater_movement::context_velocity,next.velocity_after)&&finite(next.velocity_after);
        if(next.after_valid)publish(next,active);
    } catch(...) {}
}
bool fingerprint(const game::build::Fingerprint& contract) noexcept {
    std::array<unsigned char,32> actual{};
    return read(image+contract.rva,actual)&&actual==contract.bytes;
}
}
bool start(std::uintptr_t base) noexcept {
    std::lock_guard lock(start_mutex);
    if(ready.load(std::memory_order_acquire))return base==image;
    if(!base||(image&&image!=base)||!supported_build::running_image_matches(base))return false;
    image=base;
    for(const auto& contract:c::board_contracts)if(!fingerprint(contract))return false;
    for(const auto& contract:b::contracts)if(!fingerprint(contract))return false;
    if(!fingerprint(rc::shape_valid)||!fingerprint(rc::body_valid)||
       !fingerprint(r::shape_in_categories)||!fingerprint(c::motion_fixed_contract))return false;
    bool request_contracts=true;
    for(const auto& contract:c::collision_contracts)request_contracts=request_contracts && fingerprint(contract);
    for(const auto& contract:c::impact_contracts)request_contracts=request_contracts && fingerprint(contract);
    for(const auto& contract:game::build::v20260929::no_bail::body_contact_contracts)
        request_contracts=request_contracts && fingerprint(contract);
    // Missing request evidence refuses a physical admission, while unrelated
    // passive contact/material subscribers remain usable.
    requests_ready.store(request_contracts,std::memory_order_release);
    bool owner_contracts=true;
    for(const auto& contract:game::build::v20260929::physics_owner::contracts)
        owner_contracts=owner_contracts && fingerprint(contract);
    owners_ready.store(owner_contracts,std::memory_order_release);
    bool component_contracts=owner_contracts;
    for(const auto& contract:game::build::v20260929::physics_owner::component_contracts)
        component_contracts=component_contracts && fingerprint(contract);
    components_ready.store(component_contracts,std::memory_order_release);
    bool material_contracts=true;
    for(const auto& contract:game::build::v20260929::contact_material::contracts)
        material_contracts=material_contracts && fingerprint(contract);
    // Unavailable material names never disable independent contact observation.
    materials_ready.store(material_contracts,std::memory_order_release);
    void* relay{};
    auto* target=reinterpret_cast<void*>(base+c::board_process);
    if(hook_prepare(target,reinterpret_cast<void*>(&hooked_board),&relay)!=HookOk)return false;
    original_board=reinterpret_cast<BoardProcess>(relay);
    HookBatch batch;
    if(hook_enable(target)!=HookOk)return false;
    ready.store(true,std::memory_order_release);return true;
}
bool motion_uncontested(const NoBailSkater& owner) noexcept {
    if(!ready.load(std::memory_order_acquire) || !requests_ready.load(std::memory_order_acquire) ||
       owner.base!=image)return false;
    NoBailSkater before{},after{};
    return no_bail_skater(before) && before==owner &&
        skater_control::contact_requests_clear([](auto at,auto& value){return read(at,value);},
            owner,pointer(owner.core+c::core_causes)) &&
        no_bail_skater(after) && after==owner;
}
std::uint64_t acquire(Listener listener) noexcept {
    std::lock_guard lock(mutex);
    if(!ready.load(std::memory_order_acquire) || next_token==UINT64_MAX)return 0;
    for(auto& reader:readers)if(!reader.token) {
        reader={};reader.token=++next_token;reader.listener=listener;return reader.token;
    }
    return 0;
}
void release(std::uint64_t subscription) noexcept {
    if(!subscription)return;
    std::lock_guard lock(mutex);
    for(auto& reader:readers)if(reader.token==subscription){reader={};return;}
}
Snapshot completed_response(std::uint64_t subscription,const NoBailSkater& owner,std::uint64_t now) noexcept {
    if(!subscription)return {};
    Snapshot value{};
    {
        std::lock_guard lock(mutex);
        for(const auto& reader:readers)if(reader.token==subscription){value=reader.latest;break;}
    }
    if(!value.valid || !value.after_valid || !value.serial || !value.physics_thread || value.owner!=owner ||
       now<value.sampled_at || now-value.sampled_at>100 || value.state!=value.state_after ||
       (value.state!=100 && value.state!=103 && value.state!=200 && value.state!=201))return {};
    NoBailSkater before{},after{};
    if(!no_bail_skater(before) || before!=owner)return {};
    if(value.physics_thread!=GetCurrentThreadId()) {
        if(value.state!=100 && value.state!=103)return {};
        // Preserve the proven cross-worker rule: the exact completed native
        // contact vector must still exist, not merely nearby geometry or state.
        const auto board=detail::owned_board(owner);
        const auto vector=board?detail::board_vector(board):0;
        Snapshot rechecked;rechecked.owner=owner;rechecked.source=Source::board;
        if(!vector || !read(owner.context+game::build::v20260929::arcade_native_probe::selected_state,rechecked.state) ||
           !detail::capture_raw(rechecked,vector,s::board_body_count))return {};
        rechecked.after_valid=read(owner.context+game::build::v20260929::arcade_native_probe::selected_state,rechecked.state_after);
        if(!same_riding_contact_records(value,rechecked) || detail::board_vector(board)!=vector ||
           detail::owned_board(owner)!=board)return {};
    }
    if(value.state==200 || value.state==201) {
        std::uint32_t current_state{};
        if(!read(owner.context+game::build::v20260929::arcade_native_probe::selected_state,current_state) ||
           current_state!=value.state)return {};
    }
    if(!no_bail_skater(after) || after!=owner)return {};
    const auto checked_at=GetTickCount64();
    std::lock_guard lock(mutex);
    if(checked_at<value.sampled_at || checked_at-value.sampled_at>100)return {};
    for(const auto& reader:readers)if(reader.token==subscription && reader.latest.valid &&
        reader.latest.serial==value.serial)return value;
    return {};
}
Snapshot riding_support(std::uint64_t subscription,const NoBailSkater& owner,std::uint64_t now) noexcept {
    const auto response=completed_response(subscription,owner,now);
    return response.valid && (response.state==100 || response.state==103)?response:Snapshot{};
}
namespace {
bool current(const Contact& contact) noexcept {
    auto again=contact;
    return contact.identity_valid && detail::qualify(again) && again.world_store==contact.world_store &&
        again.body==contact.body && again.static_body==contact.static_body &&
        again.categories_known==contact.categories_known && again.categories==contact.categories;
}
bool world_owner(const Contact& contact,WorldOwner& out) noexcept {
    out={};
    if(!owners_ready.load(std::memory_order_acquire) || !contact.static_body ||
       !contact.categories_known || !current(contact))return false;
    return contact_owner_read::observe(contact.shape,contact.body,contact.world_store,
        [](auto at,auto& value){return read(at,value);},[&]{return current(contact);},out,true);
}
}
SupportMaterial flat_support_material(const Snapshot& snap,const NoBailSkater& owner,std::uint64_t now) noexcept {
    if(!materials_ready.load(std::memory_order_acquire) || !snap.valid || !snap.serial ||
       snap.owner!=owner || owner.base!=image || snap.source!=Source::board ||
       snap.physics_thread!=GetCurrentThreadId() || !snap.after_valid ||
       snap.state!=100 || snap.state_after!=100 || snap.count>snap.contacts.size() ||
       now<snap.sampled_at || now-snap.sampled_at>150)return {};
    namespace material=game::build::v20260929::contact_material;
    const auto world=pointer(owner.base+rc::game_context_global);
    if(!world || pointer(owner.entity+material::entity_world)!=world)return {};
    std::uint32_t packed{};bool found=false;
    for(std::size_t i=0;i<snap.count;++i) {
        const auto& hit=snap.contacts[i];
        if(hit.bone>=4 || hit.normal[1]<.999f)continue;
        if(!hit.identity_valid || !hit.static_body || !hit.categories_known ||
           hit.kind==4 || hit.kind==5 || hit.kind==8 || hit.kind==11 || !current(hit))return {};
        if(found && packed!=hit.packed_material)return {};
        packed=hit.packed_material;found=true;
    }
    if(!found)return {};
    const auto selected=contact_material_read::read(owner.base,world,packed,
        [](auto at,auto& value){return read(at,value);});
    if(!selected || pointer(owner.base+rc::game_context_global)!=world ||
       pointer(owner.entity+material::entity_world)!=world)return {};
    NoBailSkater after{};
    if(!no_bail_skater(after) || after!=owner)return {};
    return {owner,*selected,snap.serial,snap.sampled_at,snap.seconds,true};
}
SupportMaterial support_material(std::uint64_t subscription,const NoBailSkater& owner,std::uint64_t now) noexcept {
    Snapshot original{};
    {
        std::lock_guard lock(mutex);
        for(const auto& reader:readers)if(reader.token==subscription && subscription) {
            original=reader.latest;break;
        }
    }
    const auto result=flat_support_material(original,owner,now);
    if(!result.valid)return {};
    std::lock_guard lock(mutex);
    for(const auto& reader:readers)if(reader.token==subscription && reader.latest.valid &&
        reader.latest.serial==original.serial)return result;
    return {};
}
bool detail::static_world_owner(const surface_probe::Shape& shape,WorldOwner& out) noexcept {
    out={};
    try {
        Contact first{};first.shape=shape;
        return qualify(first) && world_owner(first,out);
    } catch(...) {out={};return false;}
}
bool detail::local_component_owner(const surface_probe::Shape& shape,std::uintptr_t entity,surface_probe::OwnerStamp& out) noexcept {
    out={};
    try {
        if(!components_ready.load(std::memory_order_acquire))return false;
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
        const auto observe=[&](surface_probe::OwnerStamp& stamp) {
            return contact_owner_read::observe(shape,
                surface_probe::Shape{first.body.world,first.body.index,first.body.generation},first.world_store,
                reader,current_owner,stamp) &&
                (physics_component_owner::belongs_to(image,entity,stamp.value,
                    Handle{shape.world,stamp.index,stamp.generation},reader,current_owner) ||
                 physics_component_owner::belongs_to_board(image,entity,stamp.value,
                    Handle{shape.world,stamp.index,stamp.generation},reader,current_owner));
        };
        surface_probe::OwnerStamp before{},after{};
        if(!observe(before) || !observe(after) || before!=after || !current_owner())return false;
        out=before;return true;
    }catch(...){out={};return false;}
}
skater_control::ContactSample sample(std::uint64_t subscription,const NoBailSkater& owner,std::uint64_t now) noexcept {
    const auto unavailable=[&] {
        std::lock_guard lock(mutex);
        for(auto& reader:readers)if(reader.token==subscription)reader.surfaces={};
        return skater_control::ContactSample{};
    };
    const auto raw=completed_response(subscription,owner,now);
    if(!raw.valid || raw.count>raw.contacts.size())return unavailable();
    skater_control::ContactSample result;
    result.known=true;result.publication=raw.serial;result.sampled_at=raw.sampled_at;
    result.seconds=raw.seconds;result.state=raw.state;result.state_after=raw.state_after;result.count=raw.count;
    result.velocity_before=raw.velocity;result.velocity_after=raw.velocity_after;
    std::array<WorldOwner,64> owners{};
    for(std::size_t i=0;i<raw.count;++i) {
        const auto& hit=raw.contacts[i];auto& fact=result.contacts[i];
        fact.point=hit.point;fact.normal=hit.normal;fact.bone=hit.bone;fact.kind=hit.kind;
        fact.categories=hit.categories;fact.categories_known=hit.categories_known;
        fact.packed_material=hit.packed_material;
        fact.identity_valid=current(hit);fact.static_body=fact.identity_valid && hit.static_body;
        if(!fact.identity_valid)continue;
        fact.owner_known=world_owner(hit,owners[i]);
        const auto group=static_cast<std::uint32_t>(i+1);
        fact.world_group=fact.shape_group=fact.body_group=group;
        if(fact.owner_known)fact.owner_group=group;
        for(std::size_t prior=0;prior<i;++prior) {
            const auto& other=raw.contacts[prior];const auto& other_fact=result.contacts[prior];
            if(!other_fact.identity_valid)continue;
            if(other.shape.world==hit.shape.world)fact.world_group=other_fact.world_group;
            if(other.shape==hit.shape)fact.shape_group=other_fact.shape_group;
            if(other.body==hit.body)fact.body_group=other_fact.body_group;
            if(fact.owner_known && other_fact.owner_known && owners[prior]==owners[i])
                fact.owner_group=other_fact.owner_group;
        }
    }
    const auto material=flat_support_material(raw,owner,now);
    if(material.valid)result.support_material=material.material.name;
    // Retain no observation if another original processor invocation or owner
    // replacement superseded it while the complete owner facts were gathered.
    const auto after=completed_response(subscription,owner,now);
    if(!after.valid || after.serial!=raw.serial)return unavailable();
    for(std::size_t i=0;i<raw.count;++i) {
        if(result.contacts[i].identity_valid && !current(raw.contacts[i]))return unavailable();
        WorldOwner checked{};
        if(result.contacts[i].owner_known && (!world_owner(raw.contacts[i],checked) || checked!=owners[i]))return unavailable();
    }
    // IDs are assigned only after the complete authenticated observation.
    // Keep recent incarnations across wheel loss/reordering, never a native
    // pointer or a lifetime extending beyond the existing support history.
    std::lock_guard lock(mutex);
    for(auto& reader:readers)if(reader.token==subscription) {
        if(!reader.latest.valid || reader.latest.serial!=raw.serial){reader.surfaces={};return {};}
        if(reader.surface_owner!=owner || raw.sampled_at<reader.surface_time)reader.surfaces={};
        reader.surface_owner=owner;reader.surface_time=raw.sampled_at;
        for(auto& surface:reader.surfaces)
            if(surface.revision && (raw.sampled_at<surface.sampled_at ||
               raw.sampled_at-surface.sampled_at>100))surface={};
        for(std::size_t i=0;i<raw.count;++i) {
            auto& fact=result.contacts[i];const auto& hit=raw.contacts[i];
            const bool known=fact.identity_valid && fact.static_body && fact.owner_known;
            for(auto& surface:reader.surfaces)
                if(surface.revision && surface.shape.world==hit.shape.world &&
                   surface.shape.index==hit.shape.index &&
                   (!known || surface.shape!=hit.shape || surface.owner!=owners[i]))surface={};
            if(!known)continue;
            Surface* selected=nullptr;
            for(auto& surface:reader.surfaces)
                if(surface.revision && surface.shape==hit.shape && surface.owner==owners[i]) {
                    selected=&surface;break;
                }
            if(!selected && next_surface!=UINT64_MAX)
                for(auto& surface:reader.surfaces)if(!surface.revision) {
                    surface={hit.shape,owners[i],++next_surface,raw.sampled_at};
                    selected=&surface;break;
                }
            // Exhaustion stays unknown instead of evicting another contact
            // mid-publication or reusing an identity from an earlier lease.
            if(selected) {selected->sampled_at=raw.sampled_at;fact.surface_revision=selected->revision;}
        }
        return result;
    }
    return {};
}

}
