#include "Extension/ArcadeMode/arcade_fingerflip.h"
#include "Extension/ArcadeMode/arcade_finger_setting_scope.h"
#include "Engine/Game/Input/gameplay_options.h"
#include "Engine/Game/Settings/native_boolean_read.h"
#include "Extension/ArcadeMode/arcade_input_session.h"
#include "Extension/ArcadeMode/arcade_native_input_state.h"
#include "Engine/Game/Build/20260929/arcade_fingerflip.h"
#include "Engine/Game/Build/20260929/arcade_grab_transition.h"
#include <limits>
#include <cstdlib>
#include <iostream>
#include <set>
#include <map>
#include <cstring>
using namespace dingosdk::arcade_mode;
namespace {
void check(bool value,const char* why){if(!value){std::cerr<<why<<'\n';std::exit(1);}}
struct SettingMemory {
    std::map<std::uintptr_t,std::uint8_t> bytes;
    template<class T> void put(std::uintptr_t at,const T& value) {
        const auto* data=reinterpret_cast<const std::uint8_t*>(&value);
        for(std::size_t i=0;i<sizeof(T);++i)bytes[at+i]=data[i];
    }
    template<class T> bool read(std::uintptr_t at,T& value) const {
        auto* data=reinterpret_cast<std::uint8_t*>(&value);
        for(std::size_t i=0;i<sizeof(T);++i) {
            const auto found=bytes.find(at+i);if(found==bytes.end())return false;
            data[i]=found->second;
        }
        return true;
    }
};
void setting_scope() {
    namespace c=dingosdk::game::build::v20260929::arcade_fingerflip;
    constexpr std::uintptr_t image=0x10000000,vm=0x2000,instance=0x3000,resource=0x4000,
        arguments=0x5000,reference=0x6000,key=0x12340001,registry=0x7000,entries=0x8000,entity=0x9000;
    for(const auto& expected:c::setting_expressions)for(unsigned failure=0;failure<9;++failure) {
        SettingMemory memory;
        memory.put(vm+c::vm_instance,instance);memory.put(vm+c::vm_resource,resource);
        memory.put(instance,resource);memory.put(resource+c::resource_key,expected.key);
        memory.put(resource+c::resource_layout,expected.layout);
        const auto pages=instance+((expected.layout[0]+15u)&~std::uintptr_t{15});
        memory.put(pages+c::argument_page,arguments);memory.put(arguments+c::context_argument,reference);
        memory.put(reference,key);memory.put(image+c::context_registry,registry);
        memory.put(registry+c::registry_entries,entries);memory.put(registry+c::registry_mask,std::uint32_t{15});
        const auto entry=entries+(key&15)*c::registry_entry_size;
        memory.put(entry,key);memory.put(entry+c::registry_entity,entity);
        if(failure==1)memory.put(resource+c::resource_key,expected.key+1);
        if(failure==2){auto layout=expected.layout;++layout[1];memory.put(resource+c::resource_layout,layout);}
        if(failure==3)memory.put(instance,resource+8);
        if(failure==4)memory.put(entry+c::registry_entity,entity+8);
        if(failure==5)memory.put(entry,key+16);
        if(failure==6)memory.put(registry+c::registry_mask,std::uint32_t{0xffffffff});
        if(failure==7)memory.bytes.erase(reference);
        if(failure==8)memory.put(arguments+c::context_argument,std::uintptr_t{});
        const auto accepted=native_grab::finger_setting_scope([&](auto at,auto& value){return memory.read(at,value);},image,vm,entity);
        check(accepted==(failure==0),"boxed preference needs exact EAT expression, argument, registry generation and local entity");
    }
}
dingosdk::input::GameplayOptions setting_options;
std::uint64_t setting_time{};
bool setting_context{};
std::optional<bool> scoped_setting_read(unsigned location,std::string_view key,bool original) noexcept {
    if(!setting_context || location!=2 || key!="egf_enablefingerflips")return {};
    return setting_options.observe(key,original,setting_time,false);
}
std::optional<bool> other_setting_read(unsigned,std::string_view,bool) noexcept {return true;}
void boxed_setting_handoff() {
    dingosdk::settings::NativeBooleanRead bridge;
    constexpr auto key="egf_enablefingerflips";
    check(!bridge.apply(2,key,false),"unregistered native reads stay original");
    check(bridge.attach(scoped_setting_read) && bridge.attach(scoped_setting_read) &&
        !bridge.attach(other_setting_read),"another consumer cannot replace the scoped reader");
    setting_time=1000;setting_context=true;
    check(!setting_options.hold("finger",key,true,setting_time).empty(),"unobserved modern option reproduces the missing lease");
    check(bridge.apply(2,key,false)==false,"original boxed read seeds the existing option owner");
    check(setting_options.hold("finger",key,true,setting_time).empty(),"observed boxed option accepts the same temporary lease");
    ++setting_time;
    check(bridge.apply(2,key,false)==true && setting_options.sampled(key,1001,1001)==true,
        "actual scoped native read supplies fresh effective evidence before gesture playback");
    setting_context=false;
    check(!bridge.apply(2,key,false) && setting_options.get(key)==false,"UI and unrelated contexts retain the saved original");
    setting_context=true;
    check(!bridge.apply(1,key,false) && !bridge.apply(2,"entitlement",false),"unrelated namespaces and keys are never exposed");
    setting_time=1301;
    check(bridge.apply(2,key,false)==false,"missing heartbeat restores original through native getter");
    bridge.detach(other_setting_read);
    check(bridge.apply(2,key,false)==false,"another consumer cannot detach the registered reader");
    bridge.detach(scoped_setting_read);
    check(!bridge.apply(2,key,false),"detached reader has no effect");
}
const std::array<AuthoredStickStep,5> steps{{{0,0,0},{2,0,-28000},{4,28000,28000},{7,0,0},{9,0,0}}};
native_grab::RetargetObservation parent(const native_grab::Pilot& p) {
    return {true,true,true,(p.hands&1u)!=0,(p.hands&2u)!=0,p.family};
}
void family_entry() {
    namespace contract=dingosdk::game::build::v20260929::arcade_grab_transition;
    std::set<int> families;
    for(const auto& actor:contract::family_entry_actors) {
        const auto* p=native_grab::pilot(native_grab::grab_family_trick(actor.family));
        check(p!=nullptr,"every original family entry has a transition source");
        families.insert(actor.family);
        const native_grab::GrabFamilyEntryObservation good{actor.family,true,true,1,0,1,1000};
        native_grab::Lease pose;
        check(pose.request(p->trick,1000,true) && !pose.acknowledged(),"Into must not claim a detailed pose loop");
        for(unsigned failure=0;failure<12;++failure) {
            auto entry=good;auto observed=parent(*p);std::uint64_t now=1010;
            if(failure==1)entry.family=actor.family%9+1;
            if(failure==2)entry.initialized=false;
            if(failure==3)entry.exact=false;
            if(failure==4)entry.delta=0;
            if(failure==5)entry.after=entry.before;
            if(failure==6)entry.before=std::numeric_limits<float>::quiet_NaN();
            if(failure==7)now=1000+native_grab::Lease::heartbeat_ms+1;
            if(failure==8)now=999;
            if(failure==9)observed.grabbing=false;
            if(failure==10)observed.can_grab=false;
            if(failure==11)observed.left=observed.right=false;
            native_grab::FingerflipInput input;
            check(input.start(*p,entry.eligible(*p,observed,now),observed,2,steps,now,60,false)==(failure==0),
                  "only a fresh exact advancing family actor admits transition before the pose loop");
            check(!pose.acknowledged(),"family transition admission never upgrades detailed-pose acceptance");
        }
    }
    check(families.size()==9,"all nine native fingerflip source families have Into evidence");
    const auto* footer=native_grab::pilot(ArcadeTrick::airwalk);
    check(!native_grab::GrabFamilyEntryObservation{footer->family,true,true,1,0,1,1000}.eligible(*footer,parent(*footer),1010),
          "a family Into actor does not make a one-footer eligible for fingerflips");
    native_grab::Lease hold;
    check(hold.request(ArcadeTrick::basic_bs_grab,1000,true) && hold.physical_hold(1000),"physical B holds the transition source");
    hold.begin_transition();
    for(std::uint64_t now=1050;now<=2800;now+=50) {
        hold.refresh(now,true,true);
        check(hold.intent(now) && !hold.acknowledged(),"accepted fingerflip owns its lifetime without old-pose timeout or false acknowledgment");
    }
    hold.refresh(2810,false,true);
    check(!hold.intent(2810) && !hold.physical_hold(2810),"B release withdraws a transition even before old-pose acknowledgment");
    check(hold.request(ArcadeTrick::basic_bs_grab,3000,false) && !hold.physical_hold(3000),"a pending B tap cannot start a held-grab fingerflip");
    check(hold.request(ArcadeTrick::basic_bs_grab,4000,true),"destination starts a fresh ordinary grab occurrence");
    for(std::uint64_t now=4050;now<=5600;now+=50)hold.refresh(now,true,true);
    check(!hold.intent(5600),"a new ordinary request restores its native initialization deadline");
}
void transitions() {
    std::set<int> covered;
    for(unsigned hz:{30u,60u,120u})for(const auto& row:native_grab::fingerflips) {
        const auto* p=native_grab::pilot(native_grab::grab_family_trick(row.family));
        for(int gesture:{2,3,4,7}) {
            if(!(row.gestures&native_grab::finger_gesture(gesture)))continue;
            native_grab::FingerflipInput input;
            check(input.start(*p,true,parent(*p),gesture,steps,1000,60,false),"each source-qualified row has a gesture entry");
            check(input.row()==&row,"gesture maps to the source CDB row without confusing namespaces");
            native_grab::FingerflipObservation observed{true,false,true,true,0,row.family,true,true};
            auto control=input.poll(1000,60,false,observed);
            check(control.hands==p->hands && control.transition && !control.feet && !control.x && !control.y,"unobserved setting cannot emit a gesture or foot/jump input");
            bool delivered=false;
            for(unsigned n=1;n<8;++n) {
                const auto now=1000+n*1000/hz;
                control=input.poll(now,now*60/1000,true,observed);
                delivered=delivered || control.x || control.y;
                check(control.hands==p->hands && !control.feet,"source hand stays held throughout original gesture delivery");
            }
            check(delivered,"original authored gesture advances at every tested sampling cadence");
            check(!input.acknowledged(),"a gesture sent is not yet a flip");
            observed.in_fingerflip=true;observed.identity=row.identity;
            check(!input.acknowledge(observed,true,true,0,0,1),"zero delta is not native animation acceptance");
            check(!input.acknowledge(observed,false,true,1,0,1),"uninitialized actor is not native acceptance");
            check(!input.acknowledge(observed,true,false,1,0,1),"a different original actor cannot acknowledge this row");
            ++observed.identity;
            check(!input.acknowledge(observed,true,true,1,0,1),"a stale or different identity cannot acknowledge this row");
            --observed.identity;
            check(input.acknowledge(observed,true,true,1,0,1),"matching initialized advancing actor acknowledges the input");
            observed.in_fingerflip=true;observed.identity=row.identity;observed.family=row.destination;
            auto now=1000+8*1000/hz;
            control=input.poll(now,now*60/1000,true,observed);
            check(input.acknowledged() && !input.completed(),"the started flip is told before the hand has the board again");
            check(control.hands==native_grab::pilot(native_grab::grab_family_trick(row.destination))->hands &&
                control.transition && !control.x && !control.y && !input.completed(),"native destination changes the hand without replaying a gesture");
            observed.in_fingerflip=false;observed.grabbing=false;now+=1000/hz;
            input.poll(now,now*60/1000,true,observed);
            check(!input.completed(),"leaving FingerFlip alone cannot prove the destination grab");
            observed.grabbing=true;now+=1000/hz;input.poll(now,now*60/1000,true,observed);
            check(input.completed(),"matching native destination and grab admission complete the handoff");
            covered.insert(row.identity);
        }
    }
    check(covered.size()==26 && !covered.contains(15) && !covered.contains(18),"all non-Coffin identities are reachable; Coffin variants require their distinct context");
    const auto* p=native_grab::pilot(ArcadeTrick::basic_bs_grab);
    for(unsigned failure=0;failure<7;++failure) {
        native_grab::FingerflipInput input;auto observed=parent(*p);
        if(failure==0)observed.grabbing=false;
        if(failure==1)observed.family=1;
        if(failure==2)observed.right=false;
        const bool started=input.start(*p,failure!=3,observed,failure==4?36:2,steps,1000,60,false);
        if(failure<5){check(!started,"unqualified parent or unsupported gesture cannot enter");continue;}
        native_grab::FingerflipObservation state{true,false,true,true,0,2,true,true};
        input.poll(1000,60,true,state);
        if(failure==5)state.valid=false;
        input.poll(failure==6?1200:1017,61,true,state);
        check(!input.active(),"stale polls or missing native owner withdraw all transition output");
    }
}
// Deck, AC325: a flat Ollie with B 0.1 s and X 0.3 s after takeoff. The game wants
// 0.25 s of air when the flick arrives, and 13 to 60 ms went on asking for an option
// that was already on, then two ticks on a neutral stick that was already neutral.
void deck_late_fingerflip() {
    check(native_grab::finger_setting_ready(true,{}) && native_grab::finger_setting_ready(false,true) &&
        native_grab::finger_setting_ready({},true) && !native_grab::finger_setting_ready({},{}) &&
        !native_grab::finger_setting_ready(false,{}) && !native_grab::finger_setting_ready(false,false),
        "a player's own option that is on needs no wait, and one that is off waits for the game to read the hold");
    const auto* p=native_grab::pilot(ArcadeTrick::basic_bs_grab);
    const std::array<AuthoredStickStep,4> ready{{{0,0,-28000},{2,28000,28000},{5,0,0},{7,0,0}}};
    native_grab::FingerflipInput input;
    check(input.start(*p,true,parent(*p),2,ready,1000,60,false),"a flick without its neutral lead starts a fingerflip");
    const native_grab::FingerflipObservation observed{true,false,true,true,0,2,true,true};
    const auto first=input.poll(1008,60,native_grab::finger_setting_ready(true,{}),observed);
    check(first.y!=0 && first.hands==p->hands,"the flick is on the first controller read after X");
}
// The grab was in the hand and scored nothing, because the refused fingerflip had taken its place.
void refused_fingerflip_keeps_the_grab() {
    const auto* p=native_grab::pilot(ArcadeTrick::basic_bs_grab);
    for(const bool taken:{false,true}) {
        native_grab::Lease pose;native_grab::FingerflipInput input;
        check(pose.request(p->trick,1000,true) && input.start(*p,true,parent(*p),2,steps,1100,60,false),"X under a grab still coming in");
        pose.begin_transition();
        check(input.keeps_parent(),"until the game starts the fingerflip the grab is still the trick");
        native_grab::FingerflipObservation observed{true,taken,true,true,taken?11:0,2,true,true};
        input.poll(1117,61,true,observed);
        check(input.keeps_parent()==!taken,"a started fingerflip takes the grab's place, and a refused one does not");
        if(taken)continue;
        pose.refresh(1150,true,true);
        check(pose.acknowledge(p->detail,2,0,2,true,true,true) && pose.acknowledged() && pose.physical_hold(1150),
            "the grab's own pose still counts while the fingerflip waits");
        pose.refresh(1200,false,true);
        check(!pose.intent(1200),"letting go still ends both");
    }
}
struct Route {
    InputSession session;NativeInputState producer;InputAdmission env{};bool active{},accept{true};
    unsigned requests{},ordinary{};std::uint8_t selected{};
    std::vector<PreparedGesture> gestures;
    Route() {
        for(const auto id:std::array<std::uint8_t,4>{2,3,4,7})gestures.emplace_back(id,false,GestureContext::ground,
            std::vector<AuthoredStickStep>{{0,0,-28000},{18,28000,28000},{21,0,0},{24,0,0}});
        env.gameplay=env.authored=env.action_fresh=env.inspected_stance=true;env.action_mode=ActionExperiment::classic;
        env.catalog=gestures;
        env.normal_flip={this,[](void* p,std::int32_t)noexcept{++static_cast<Route*>(p)->ordinary;return true;}};
        env.normal_grab.context=this;
        env.normal_grab.submit=[](void*,const InputRequest&,ArcadeTrick,bool)noexcept{return true;};
        env.normal_grab.fingerflip=[](void* p,std::uint8_t id,std::span<const AuthoredStickStep> path,std::uint64_t,bool)noexcept{
            auto& r=*static_cast<Route*>(p);++r.requests;r.selected=id;r.active=r.accept && !path.empty();return r.active;
        };
        env.normal_grab.controls=[](void* p)noexcept{
            const auto& r=*static_cast<Route*>(p);return native_grab::Control{2,0,0,0,r.active};
        };
    }
    NativeGesture::Output poll(std::uint64_t now,std::uint16_t buttons,std::uint32_t state=201,PhysicalInputSample modifiers={}) {
        NativeRequestSample sample{};sample.valid=true;sample.state=state;sample.crouch_mode=state==100?1:2;
        sample.words[1]=state==100?0xc000u:0;
        env.native_context=InputNativeContext::from_frame(producer.observe(now,{1,2,3,4,5},sample,{true,-1,16}));
        env.pose=state==100?SkatePose::riding:SkatePose::air;env.tick=now*60/1000;
        if(env.surface.can_transfer) {
            env.surface.fresh=true;env.surface.generation=1;env.surface.generations=env.native_context.generations;
        }
        modifiers.buttons=buttons;return session.poll(now,modifiers,0,0,env);
    }
};
void first_use() {
    const auto* p=native_grab::pilot(ArcadeTrick::basic_bs_grab);
    for(unsigned hz:{30u,60u,120u}) {
        bool state_exists=false,identity_exists=false,base_exists=true;
        bool native_active=false;int identity=0;
        auto sample=[&] {
            return native_grab::sample_fingerflip_state([&](unsigned index,auto& value) {
                if(index==9) {value=static_cast<decltype(value+0)>(native_active);return state_exists;}
                if(index==10) {value=static_cast<decltype(value+0)>(identity);return identity_exists;}
                value=static_cast<decltype(value+0)>(index==6?2:1);return base_exists;
            });
        };
        auto observed=sample();
        check(observed.valid && !observed.state_known && !observed.identity_known,
            "unallocated entry outputs do not invalidate an observed source grab");
        native_grab::FingerflipInput input;
        check(input.start(*p,true,parent(*p),2,steps,1000,60,false),"first use retains verified parent admission");
        bool delivered=false;std::uint64_t now=1000;
        for(unsigned n=0;n<8;++n) {
            now=1000+n*1000/hz;
            const auto control=input.poll(now,now*60/1000,true,observed);
            delivered=delivered || control.x || control.y;
            check(!input.acknowledge(observed,true,true,1,0,1),"unallocated native outputs never acknowledge an actor");
        }
        check(delivered && input.active() && !input.completed(),"cold gesture reaches native input without invented entry or catch");
        state_exists=true;native_active=true;observed=sample();
        now+=1000/hz;const auto control=input.poll(now,now*60/1000,true,observed);
        check(!control.x && !control.y,"observed native entry stops gesture replay before identity allocation");
        check(!input.acknowledge(observed,true,true,1,0,1),"state alone is insufficient for acceptance");
        identity_exists=true;identity=11;observed=sample();
        check(input.acknowledge(observed,true,true,1,0,1),"known identity and exact advancing actor acknowledge first use");
        state_exists=false;observed=sample();now+=1000/hz;
        input.poll(now,now*60/1000,true,observed);
        check(!input.active() && !input.completed(),"lost state after entry is not a successful catch");
        base_exists=false;
        check(!sample().valid,"missing native parent remains invalid even before first use");
    }
    native_grab::FingerflipInput input;
    check(input.start(*p,true,parent(*p),2,steps,1000,60,false),"timeout case starts from a qualified grab");
    const native_grab::FingerflipObservation unknown{true,false,true,true,0,2,false,false};
    for(std::uint64_t now=1000;now<=1900;now+=100)input.poll(now,now*60/1000,true,unknown);
    check(!input.active() && !input.completed(),"unallocated outputs cannot extend the native entry deadline");
}
void vert_trigger_fingerflip() {
    for(unsigned channel:{0u,1u})for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<3;++fault) {
        Route r;const unsigned dt=(1000u+hz-1)/hz;
        r.poll(1000,0,100);r.poll(1000+dt,0x2000);r.poll(1000+2*dt,0x2000);
        r.env.triggers={&channel,[](void* state,const TriggerPress& press,const InputNativeContext&,std::uint64_t) noexcept {
            return press.channel()==*static_cast<unsigned*>(state)?
                TriggerDecision{TriggerOwner::transfer,press.press.at+150,true}:TriggerDecision{};
        }};
        r.env.surface.can_transfer=true;
        r.env.extensions={nullptr,[](void*,const InputRequest& request) noexcept {
            return request.action==InputAction::transfer_command?InputDisposition::started:InputDisposition::unsupported;
        }};
        PhysicalInputSample pad;if(channel)pad.rt=255;else pad.lt=255;
        r.poll(1000+3*dt,0x2000,201,pad);
        if(fault==1)pad.lt=pad.rt=255;
        if(fault==2)r.env.external_owner=true;
        const auto output=r.poll(1000+4*dt,0x6000,201,pad);
        check(r.requests==(fault?0u:1u) && !r.ordinary,
            "held-grab X ignores only claimed vert triggers while retaining foreign-owner and unrelated-trigger rejection");
        if(!fault)check(output.action.native_grab_triggers && output.action.pad.owns_right_stick && !output.authored_playback,
            "fingerflip keeps its existing producer instead of starting an ordinary flip after transfer");
    }
}
void routing() {
    for(unsigned direction:{0u,4u,8u,2u,1u}) {
        Route r;r.poll(1000,0,100);r.poll(1017,0x2000);r.poll(1034,0x2000);
        const auto out=r.poll(1051,static_cast<std::uint16_t>(0x6000u|direction));
        const auto expected=direction==8?3u:direction==2?4u:direction==1?7u:2u;
        check(r.requests==1 && r.selected==expected && !r.ordinary,"B plus physical X routes one native grab transition with the held direction");
        check(!out.jump.setup_started && !out.native_flip_request && !out.authored_playback &&
            out.action.pad.owns_triggers && out.action.pad.owns_right_stick,"grab transition keeps native hands and neutral RS without ordinary flip/Ollie playback");
        r.poll(1068,0x6000);r.poll(1085,0x2000);
        check(r.requests==1 && !r.ordinary,"held X and its release do not duplicate the physical request");
    }
    {Route r;r.accept=false;r.poll(1000,0,100);r.poll(1017,0x2000);r.poll(1034,0x6000);r.poll(1051,0);
        check(r.requests==1 && !r.ordinary,"rejected native entry never falls back to an ordinary flip");}
    {Route r;r.poll(1000,0x6000);r.poll(1017,0x6000);check(!r.requests,"startup-held buttons are not a fresh contextual request");}
    {Route r;r.poll(1000,0,100);r.poll(1017,0x6000,100);check(!r.requests,"ground B plus X cannot borrow airborne admission");}
}
}
int main(){deck_late_fingerflip();refused_fingerflip_keeps_the_grab();vert_trigger_fingerflip();setting_scope();boxed_setting_handoff();family_entry();transitions();first_use();routing();std::cout<<"Native fingerflip routing and lifecycle tests passed\n";}
