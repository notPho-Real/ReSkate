#pragma once
#include "Engine/Game/Build/20260929/pose_parent_frame.h"
#include "Engine/Game/Skater/native_pose_source.h"
#include "Engine/Game/Build/20260929/native_actor.h"
#if defined(_WIN32)
#include <intrin.h>
#endif
#include <cstring>

namespace dingosdk {
// The native wrapper's retained configuration describes a parent-frame change
// and the children whose model-space transforms must be preserved. It is not a
// persistent stance owner, a pose result, or an animation completion signal.
struct NativePoseParentFrameBinding {
    std::uintptr_t configuration{},owner{},provider{},definition{},view{};
    std::int32_t parent{},activity{};
    std::array<std::int32_t,32> children{};
    std::uint32_t count{};
    bool operator==(const NativePoseParentFrameBinding&) const=default;
};
class NativePoseParentFrameFunctions {
    std::uintptr_t base_{};
public:
    template<class Reader> bool bind(Reader&& read,std::uintptr_t base) noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        base_=0;
        if(!native_tag_binding_detail::pointer(base))return false;
        for(const auto& contract:a::contracts) {
            auto bytes=contract.bytes;
            if(!read(base+contract.rva,bytes) || bytes!=contract.bytes)return false;
        }
        std::uintptr_t factory{},destroy{},getter{};
        if(!read(base+a::asset_interface_type+game::build::v20260929::native_actor::factory_slot,factory) || factory!=base+a::factory ||
           !read(base+a::controller_type+a::destroy_slot,destroy) || destroy!=base+a::controller_destroy ||
           !read(base+a::controller_type+a::asset_getter_slot,getter) || getter!=base+a::asset_getter)return false;
        base_=base;return true;
    }
    bool bound(std::uintptr_t base) const noexcept {return base_ && base_==base;}
private:
    friend class NativePoseParentFrameConfiguration;
#if defined(_WIN32)
    bool construct_asset(void* storage) const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        using Construct=void*(*)(void*);
        return reinterpret_cast<Construct>(base_+a::asset_construct)(storage)==storage;
    }
    bool retain_config(void* storage,std::uintptr_t config) const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        auto field=static_cast<unsigned char*>(storage)+a::asset_config;
        using Retain=void*(*)(void*,std::uintptr_t);
        return reinterpret_cast<Retain>(base_+a::asset_retain)(field,config)==field;
    }
    bool create(void* storage,std::uintptr_t context,std::uintptr_t& controller) const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        namespace c=game::build::v20260929::native_actor;
        using Factory=std::uintptr_t*(*)(void*,std::uintptr_t*,std::uintptr_t);
        return reinterpret_cast<Factory>(base_+a::factory)(
            static_cast<unsigned char*>(storage)+c::factory_interface,&controller,context)==&controller;
    }
    void release(std::uintptr_t controller) const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        static_assert(sizeof(long)==sizeof(std::int32_t));
        if(_InterlockedExchangeAdd(reinterpret_cast<volatile long*>(
                controller+game::build::v20260929::native_actor::references),-1)==1) {
            using Release=void(*)(std::uintptr_t);
            reinterpret_cast<Release>(base_+a::release)(controller);
        }
    }
    void destroy_asset(void* storage) const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        using Destroy=void*(*)(void*,unsigned);
        (void)reinterpret_cast<Destroy>(base_+a::asset_destroy)(storage,0);
    }
#else
    bool construct_asset(void*) const=delete;
    bool retain_config(void*,std::uintptr_t) const=delete;
    bool create(void*,std::uintptr_t,std::uintptr_t&) const=delete;
    void release(std::uintptr_t) const=delete;
    void destroy_asset(void*) const=delete;
#endif
};
// Owns a native-constructed, unpublished node descriptor and its real controller.
// Keep this object at a stable address until all consuming native jobs retire.
// No child is attached, so initialization resolves the native configuration but
// cannot evaluate the stock controller's Boolean toggle event. In particular,
// this does not set its event parity, request a board turn, or fabricate a pose.
class NativePoseParentFrameConfiguration {

    alignas(16) std::array<unsigned char,game::build::v20260929::pose_parent_frame::asset_size> asset_{};
    std::uintptr_t base_{},controller_{},source_config_{};
    std::array<std::uint32_t,4> guid_{};
    NativePoseParentFrameBinding binding_{};
    std::uint32_t expected_children_{};
    bool asset_live_{},ready_{};
    std::uint64_t last_serial_{};
    template<class Value> bool local(std::uintptr_t at,Value& value) const noexcept {
        const auto begin=reinterpret_cast<std::uintptr_t>(asset_.data());
        if(at<begin || at-begin>asset_.size() || sizeof(Value)>asset_.size()-(at-begin))return false;
        std::memcpy(&value,asset_.data()+(at-begin),sizeof(Value));return true;
    }
    bool descriptor() const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        namespace c=game::build::v20260929::native_actor;
        const auto at=reinterpret_cast<std::uintptr_t>(asset_.data());
        std::uintptr_t type{},factory_type{},child{},tags{},config{};
        return asset_live_ && local(at,type) && type==base_+a::asset_type &&
            local(at+c::factory_interface,factory_type) && factory_type==base_+a::asset_interface_type &&
            local(at+a::asset_child,child) && !child && local(at+a::asset_tags,tags) && !tags &&
            local(at+a::asset_config,config) && config==source_config_;
    }
    template<class Reader> bool controller_owned(Reader& read) const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        namespace c=game::build::v20260929::native_actor;
        std::uintptr_t value{},destroy{};std::int32_t references{};
        return native_tag_binding_detail::pointer(controller_) && descriptor() &&
            read(controller_,value) && value==base_+a::controller_type &&
            read(value+a::destroy_slot,destroy) && destroy==base_+a::controller_destroy &&
            read(controller_+c::references,references) && references==1 &&
            read(controller_+a::controller_asset,value) && value==reinterpret_cast<std::uintptr_t>(asset_.data()) &&
            read(controller_+a::controller_child,value) && !value &&
            read(controller_+c::controller_owner,value) && value==binding_.owner &&
            read(controller_+c::controller_provider,value) && value==binding_.provider &&
            read(controller_+c::controller_definition,value) && value==binding_.definition;
    }
    template<class Reader> std::optional<NativePoseParentFrameBinding> snapshot(Reader& read) const noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        namespace c=game::build::v20260929::native_actor;
        using native_tag_binding_detail::pointer;
        std::uintptr_t asset_type{};std::array<std::uint32_t,4> guid{};
        if(!controller_owned(read) || !read(source_config_,asset_type) || asset_type!=base_+a::config_asset_type ||
           !read(source_config_-game::build::v20260929::arcade_held_flip::asset_guid_prefix,guid) ||
           guid!=guid_)return std::nullopt;
        auto out=binding_;std::uintptr_t type{},node{},previous{};std::int32_t references{};
        if(!read(controller_+a::controller_config,out.configuration) || !pointer(out.configuration) ||
           !read(out.configuration,type) || type!=base_+a::configuration_type ||
           !read(out.configuration+c::references,references) || references<1 ||
           !read(out.configuration+a::config_parent,out.parent) || out.parent<0 || out.parent>4095 ||
           !read(out.configuration+a::config_activity,out.activity) || out.activity<0 || out.activity>16383 ||
           !read(out.configuration+a::config_child_count,out.count) || out.count!=expected_children_)return std::nullopt;
        const auto head=out.configuration+a::config_children;
        if(!read(head+a::child_next,node) || !read(head+a::child_previous,previous))return std::nullopt;
        auto last=head;
        for(std::uint32_t i=0;i<out.count;++i) {
            std::uintptr_t back{},next{};
            if(node==head || !pointer(node) || !read(node+a::child_previous,back) || back!=last ||
               !read(node+a::child_joint,out.children[i]) || out.children[i]<0 || out.children[i]>4095 ||
               out.children[i]==out.parent || !read(node+a::child_next,next))return std::nullopt;
            for(std::uint32_t j=0;j<i;++j)if(out.children[j]==out.children[i])return std::nullopt;
            last=node;node=next;
        }
        if(node!=head || previous!=last)return std::nullopt;
        return out;
    }
public:
    NativePoseParentFrameConfiguration()=default;
    NativePoseParentFrameConfiguration(const NativePoseParentFrameConfiguration&)=delete;
    NativePoseParentFrameConfiguration& operator=(const NativePoseParentFrameConfiguration&)=delete;
    bool reusable() const noexcept {return !base_ && !asset_live_ && !controller_;}
    template<class Reader,class Calls,class Current>
    bool open(Reader&& read,Calls& calls,Current&& current,std::uintptr_t base,
            std::uintptr_t config,const std::array<std::uint32_t,4>& guid,
            std::uintptr_t context,std::uintptr_t view) noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        namespace c=game::build::v20260929::native_actor;
        namespace h=game::build::v20260929::arcade_held_flip;
        using native_tag_binding_detail::pointer;
        if(!reusable() || !calls.bound(base) || !pointer(base) || !pointer(config) || !pointer(context) ||
           !pointer(view) || guid==std::array<std::uint32_t,4>{} || !current())return false;
        std::uintptr_t type{},deck{},children{};std::array<std::uint32_t,4> actual_guid{};
        std::uint32_t count{};
        const auto source=[&] {
            if(!read(config,type) || type!=base+a::config_asset_type ||
               !read(config-h::asset_guid_prefix,actual_guid) || actual_guid!=guid ||
               !read(config+a::config_deck,deck) || !pointer(deck&~std::uintptr_t{4}) ||
               !read(config+a::config_fixups,children) || !pointer(children) ||
               !read(children-a::array_count_prefix,count))return false;
            count&=a::array_count_mask;
            if(!count || count>binding_.children.size())return false;
            for(std::uint32_t i=0;i<count;++i) {
                std::uintptr_t child{};
                if(!read(children+i*sizeof(child),child) || !pointer(child&~std::uintptr_t{4}))return false;
            }
            return true;
        };
        if(!source())return false;
        const auto expected_deck=deck,expected_array=children;const auto expected_count=count;
        NativePoseParentFrameBinding identity;identity.view=view;
        std::uintptr_t actual_view{},parameters{};
        const auto construction=[&] {
            return read(context+c::construction_owner,identity.owner) && pointer(identity.owner) &&
                read(context+c::construction_provider,identity.provider) && pointer(identity.provider) &&
                read(context+c::construction_definition,identity.definition) && pointer(identity.definition) &&
                read(context+c::construction_view,actual_view) && actual_view==view &&
                read(context+c::construction_parameters,parameters) && !parameters;
        };
        if(!construction())return false;
        const auto original_identity=identity;
        if(!current() || !source() || deck!=expected_deck || children!=expected_array || count!=expected_count ||
           !construction() || identity!=original_identity)return false;
        base_=base;guid_=guid;binding_=identity;expected_children_=count;
        asset_live_=true;
        if(!calls.construct_asset(asset_.data()) || !descriptor())return false;
        // Construct a retained reference only into this node's empty native
        // field. Its native non-deleting destructor balances that reference.
        if(!calls.retain_config(asset_.data(),config))return false;
        source_config_=config;
        if(!descriptor() || !current())return false;
        const bool made=calls.create(asset_.data(),context,controller_);
        if(!made || !current() || !construction() || identity!=original_identity ||
           !source() || deck!=expected_deck || children!=expected_array || count!=expected_count)return false;
        const auto first=snapshot(read),second=snapshot(read);
        if(!first || !second || *first!=*second || !current())return false;
        binding_=*first;ready_=true;return true;
    }
    template<class Reader,class Current>
    std::optional<NativePoseParentFrameBinding> binding(Reader&& read,Current&& current) const noexcept {
        if(!ready_ || !current())return std::nullopt;
        const auto first=snapshot(read),second=snapshot(read);
        return first && second && *first==binding_ && *second==binding_ && current()?first:std::nullopt;
    }
    template<class Reader,class Calls,class Current>
    std::optional<std::uintptr_t> compose(Reader&& read,Calls& calls,Current&& current,
            std::uintptr_t context,std::uintptr_t input,std::uint64_t serial) noexcept {
        namespace a=game::build::v20260929::pose_parent_frame;
        namespace c=game::build::v20260929::native_actor;
        using native_tag_binding_detail::pointer;
        if(!ready_ || !calls.bound(base_) || !serial || serial<=last_serial_ ||
           !pointer(context) || !pointer(input))return std::nullopt;
        const auto owned=binding(read,current);
        std::uintptr_t builder{},view{},empty{},cursor{};std::uint32_t header{};
        if(!owned || !read(context+c::evaluation_builder,builder) || !pointer(builder) ||
           !read(context+c::evaluation_view,view) || view!=binding_.view ||
           !read(base_+c::null_pose,empty) || input==empty || !read(input,header) ||
           !read(builder+a::scratch_cursor,cursor) || cursor)return std::nullopt;
        last_serial_=serial; // One attempt at this owning native boundary.
        std::uintptr_t output{},after{};
        const bool made=calls.convert(builder,input,binding_.configuration,output);
        if(!made || !pointer(output) || output==input || output==empty || !read(output,header) ||
           !read(context+c::evaluation_builder,after) || after!=builder ||
           !read(context+c::evaluation_view,after) || after!=view ||
           !read(builder+a::scratch_cursor,cursor) || cursor ||
           binding(read,current)!=owned) {
            ready_=false;return std::nullopt;
        }
        return output;
    }
    // The owning original submission must have returned before closing. Even
    // after owner cancellation, release this exact retained native ownership;
    // do not enter the replacement owner's graph or evaluate a restoration pose.
    template<class Reader,class Calls>
    bool close(Reader&& read,Calls& calls) noexcept {
        if(reusable())return true;
        if(!calls.bound(base_) || !descriptor())return false;
        ready_=false;
        if(controller_) {
            if(!controller_owned(read))return false;
            calls.release(controller_);controller_=0;
        }
        calls.destroy_asset(asset_.data());
        asset_live_=false;base_=source_config_=0;guid_={};binding_={};expected_children_=0;
        asset_={};last_serial_=0;return true;
    }

};
}
