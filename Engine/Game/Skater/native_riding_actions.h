#pragma once
#include "Engine/Game/Build/20260929/riding_actions.h"
#include "native_resident_bool.h"

namespace dingosdk {
// Inputs actually consumed by the native riding-direction producer. A held
// classification is not proof that the current pose still faces travel.
struct NativeRidingActionValue {
    bool value{},defaulted{};
    std::uintptr_t source_view{};
    bool operator==(const NativeRidingActionValue&) const=default;
};
struct NativeRidingActions {
    std::uintptr_t provider{},model{},config{},view{};
    NativeRidingActionValue generally_pushing{},doing_trick{};
    bool classification_held() const noexcept {return generally_pushing.value || doing_trick.value;}
    bool operator==(const NativeRidingActions&) const=default;
};
// The caller supplies the authenticated local owner. Read its physics provider,
// not a matching foreign graph or a name-selected asset. This never invokes a
// getter, allocates a page, changes input or grants action completion.
template<class Reader,class Current>
std::optional<NativeRidingActions> read_native_riding_actions(Reader&& read,Current&& current,
        std::uintptr_t base,std::uintptr_t core) noexcept {
    namespace a=game::build::v20260929::animation_values;
    namespace r=game::build::v20260929::riding_actions;
    const auto pointer=native_tag_binding_detail::pointer;
    if(!pointer(base) || !pointer(core) || !current())return std::nullopt;
    for(const auto& pin:r::contracts) {
        auto bytes=pin.bytes;
        if(!read(base+pin.rva,bytes) || bytes!=pin.bytes)return std::nullopt;
    }
    struct Identity {
        std::uintptr_t provider{},model{},tagged_config{};
        NativePropertyGuid guid{};
        std::array<std::uintptr_t,2> tagged_assets{};
        bool operator==(const Identity&) const=default;
    };
    const auto identity=[&](Identity& out) {
        if(!read(core+a::provider,out.provider) || !pointer(out.provider) ||
           !read(core+a::model,out.model) || !pointer(out.model) ||
           !read(out.provider+a::input,out.tagged_config))return false;
        const auto config=out.tagged_config&~std::uintptr_t{4};
        return pointer(config) && read(config-r::guid_prefix,out.guid) && out.guid==r::config_guid &&
            read(config+r::generally_pushing,out.tagged_assets[0]) &&
            read(config+r::doing_trick,out.tagged_assets[1]);
    };
    Identity before,after;
    if(!identity(before))return std::nullopt;
    NativeRidingActions result{before.provider,before.model,before.tagged_config&~std::uintptr_t{4},
        before.model+a::model_state};
    const auto sample=[&](NativeRidingActions& out) {
        std::array<NativeRidingActionValue,2> values;
        for(std::size_t i=0;i<values.size();++i) {
            const auto descriptor=before.tagged_assets[i]&~std::uintptr_t{4};
            const auto& guid=r::action_guids[i];
            std::uint32_t key{},after_key{};
            if(!native_resident_bool_identity(read,base,descriptor,guid) ||
               !read(descriptor+a::key,key))return false;
            if(!(key>>24)) {
                const auto value=read_native_bool_default(read,base,descriptor);
                if(!value)return false;
                values[i]={*value,true,0};
            } else {
                const auto value=read_native_resident_occupied_bool(read,current,[&]{return descriptor;},
                    base,result.view,guid);
                if(!value)return false;
                values[i]={value->value,false,value->view};
            }
            if(!read(descriptor+a::key,after_key) || after_key!=key ||
               !native_resident_bool_identity(read,base,descriptor,guid))return false;
        }
        out.generally_pushing=values[0];out.doing_trick=values[1];return true;
    };
    if(!sample(result) || !current() || !identity(after) || after!=before)return std::nullopt;
    auto repeated=result;
    if(!sample(repeated) || repeated!=result || !identity(after) || after!=before || !current())return std::nullopt;
    return result;
}
}
