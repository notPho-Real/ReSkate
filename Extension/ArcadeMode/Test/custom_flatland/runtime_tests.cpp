#include "pose_fixture.h"
#include "Extension/ArcadeMode/arcade_custom_flatland_runtime.h"
#include "Extension/ArcadeMode/arcade_input_session.h"
#include "Extension/ArcadeMode/arcade_native_wall_contact.h"
#include "Extension/Skater/skater_animation.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include "Extension/Skater/pose_seed_stamp.h"
using namespace dingosdk;
using namespace dingosdk::arcade_mode;
namespace {
unsigned checks{},preparations{};
bool material_capture{},material_capture_ready{true};
std::uintptr_t material_base{};
void check(bool ok,const char* why){++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
struct Player {
    std::uint64_t serial{},ticket{},now{},until{};
    unsigned starts{},cancels{},replacements{},seed_reads{},render_seed_reads{};
    bool render_seed_available{true};
    float seed_pitch{};
    double seed_age{.001};
    std::shared_ptr<const anim_studio::Clip> clip;
    float time{},display_radians{};
    bool renders{true},occupied{},seed_available{true},seed_wrong_owner{},reject_replace{};
    std::uintptr_t entity{2};
} player;
}
// Fake only native animation and contact-capture endpoints; execute the actual runtime
// mailbox, shared recognizer, custom episode and animation authoring code.
namespace dingosdk::arcade_mode::native_wall_contact {
bool start_materials(std::uintptr_t base) noexcept {material_base=base;return material_capture_ready;}
void enable_materials(bool enabled) noexcept {material_capture=enabled;}
}
namespace dingosdk::skater_animation {
void prepare_playback() noexcept {++preparations;}
bool can_play() noexcept {return !player.occupied && !player.ticket;}
bool owns_play(std::uint64_t id) noexcept {return id && id==player.ticket && player.now<player.until;}
bool controlled_play_current(std::uint64_t id) noexcept {return owns_play(id);}
std::optional<PlaybackFrame> playback_frame(std::uint64_t id) noexcept {
    if(!player.renders || !owns_play(id))return std::nullopt;
    return PlaybackFrame{id,1,player.clip,player.time,1,player.entity,0};
}
void cancel_play(std::uint64_t id){if(id && id==player.ticket){player.ticket=0;++player.cancels;}}
std::uint64_t try_play_controlled(Play play){
    if(!can_play() || !play.clip || play.clip->empty())return 0;
    player.clip=play.clip;
    ++player.starts;player.until=player.now+150;return player.ticket=++player.serial;
}
bool replace_owned(std::uint64_t id,std::shared_ptr<const Clip> clip,float seconds){
    if(!owns_play(id) || player.reject_replace || !clip || clip->empty() ||
        seconds<0 || seconds>clip->duration())return false;
    player.clip=std::move(clip);
    ++player.replacements;player.time=seconds;player.until=player.now+150;return true;
}
bool seek_owned(std::uint64_t id,float seconds){return seek_owned(id,seconds,0);}
bool seek_owned(std::uint64_t id,float seconds,float radians){
    if(!owns_play(id))return false;
    player.time=seconds;player.display_radians=radians;player.until=player.now+150;return true;
}
std::optional<NativePose> native_pose(){
    ++player.seed_reads;
    if(!player.seed_available)return {};
    NativePose p;p.base=1;p.entity=player.seed_wrong_owner?99:player.entity;
    p.joints=flatland_pose_fixture();
    p.joints[10].rotation=anim_studio::from_euler({player.seed_pitch,0,0});
    p.age=player.seed_age;p.sequence=player.now;return p;
}
std::optional<NativePose> native_render_pose(){
    ++player.render_seed_reads;
    if(!player.render_seed_available)return {};
    return native_pose();
}
}
namespace {
struct Rig {
    NativeInputState observer;
    NativeInputOwner owner{1,++player.entity,3,4,5};
    NativeInputFrame frame{};
    InputSession session;
    std::uint64_t now{player.now+1000};
    float dt{1.f/60},balance{};
    bool enabled{true},balanced{true},catalog_loaded{true},controls_owned{true};
    bool offboard{},releasing_manual{},grind_owned{};
    unsigned physical_left_trigger{},physical_right_trigger{};
    SkatePose manual_pose{SkatePose::manual};
    unsigned stance{};
    explicit Rig(float seed_pitch=0,bool reset_override=true,SkatePose pose=SkatePose::manual,unsigned native_stance=0)
        :manual_pose(pose),stance(native_stance){
        if(reset_override)custom_flatland_runtime::set_enabled(true);
        custom_flatland_runtime::cancel();player.occupied=false;player.seed_available=true;player.seed_wrong_owner=false;player.reject_replace=false;player.renders=true;
        player.seed_pitch=seed_pitch;player.seed_age=.001;
        next();tick();next();tick();
        check(binding().enabled,"a fresh matching native seed enables the flatland bridge");
        InputAdmission a=admission();session.poll(now,{},0,0,a);
        ManualInputDiagnostic d{};d.owns=d.safe=true;d.request=manual_pose==SkatePose::nose_manual?1:-1;d.request_at=now-100;d.recognized_at=d.request_at;d.recognition_id=7;
        session.resume_manual_episode(d,a.native_context);
    }
    CustomFlatlandContext context()const{return {frame,now,owner.entity,enabled,true,balanced,false,false,0,balance,manual_pose};}
    CustomFlatlandContext input_context(unsigned physical_buttons=0)const{
        const bool game_input=enabled,owns_controls=controls_owned;
        [[maybe_unused]] const bool authored=catalog_loaded;
        struct Grind {bool owned;bool active()const{return owned;}} grind_change{grind_owned};
        const auto& grind_frame=frame;
        const auto flatland_context=[&](std::uint64_t at,const NativeInputFrame& native,bool permitted){
            auto c=context();c.now=at;c.frame=native;c.enabled=c.enabled && permitted;return c;
        };
#include "runtime_admission.inc"
        return flatland;
    }
    CustomFlatlandBinding binding(){return custom_flatland_runtime::observe_input(input_context(),physical_left_trigger,physical_right_trigger);}
    InputAdmission admission(){
        auto binding=this->binding();InputAdmission a{};
        a.gameplay=enabled;a.authored=catalog_loaded;a.may_start=a.manual_safe=a.manual_balance_admitted=true;a.pose=manual_pose;a.tick=now;
        a.native_context=InputNativeContext::from_frame(frame);a.balance_generations=a.native_context.generations;
        a.balance_controls=InputBalanceControls::vertical();a.balance_controls.generations=a.balance_generations;
        a.custom_flatland=binding.enabled;a.custom_flatland_triggers=binding.owns_triggers;a.custom_flatland_branch=binding.branch;a.branch_ready=binding.ready;
        a.extensions={nullptr,[](void*,const InputRequest& r) noexcept {return custom_flatland_runtime::request(r);}};
        return a;
    }
    void next(unsigned ms=17){
        now+=ms;player.now=now;NativeRequestSample s{};s.valid=true;s.state=100;s.crouch_mode=1;s.words[1]=manual_pose==SkatePose::nose_manual?0x8000u:0x4000u;s.words[0]=stance;
        frame=observer.observe(now,owner,s,{true,-1},false,dt);
    }
    void tick(){custom_flatland_runtime::tick(context());}
    auto step(std::array<float,3> v={3,0,4}){return custom_flatland_runtime::consume(frame,now,v,balanced);}
    auto poll(std::uint16_t buttons){
        next();custom_flatland_runtime::observe(input_context(buttons));
        auto a=admission(); // For A use the cancelled binding, without starting another gesture.
        PhysicalInputSample physical{buttons};physical.lt=static_cast<std::uint8_t>(physical_left_trigger);physical.rt=static_cast<std::uint8_t>(physical_right_trigger);
        auto out=session.poll(now,physical,0,0,a);
        if(!out.manual.owns)custom_flatland_runtime::cancel();
        return out;
    }
    void enter(){
        check(poll(0x4000).manual.owns,"live adapter keeps first X inside Manual");
        poll(0);check(poll(0x8000).manual.owns,"live adapter accepts Y without releasing native pressure");
        check(binding().branch==2,"accepted gesture changes only the custom branch");
        check(!step().admitted,"queued animation cannot authorize drag");
        tick();check(player.ticket!=0,"client submits authored pose through owned player");
        poll(0);
    }
    void hold(unsigned count=24){
        for(unsigned i=0;i<count;++i){next();auto d=step();tick();check(d.admitted,"active native writer consumes custom drag");}
        check(binding().ready && std::abs(player.time-2.f)<=.301f,"entry settles into a visibly moving native-clock hold");
    }
};
void executed_scoring(){
    Rig r;r.enter();player.renders=false;r.hold();
    check(custom_flatland_runtime::take_executions().count==0,"unrendered owned animation cannot score");
    player.renders=true;r.next();r.step();r.tick();
    auto batch=custom_flatland_runtime::take_executions();
    check(batch.count==1 && batch.rows[0].performed && batch.rows[0].trick==ArcadeTrick::casper,
        "first rendered held pose emits one Casper occurrence");
    const auto entry=batch.rows[0].occurrence;
    r.step();
    check(custom_flatland_runtime::take_executions().count==0,"repeated physics step cannot earn hold points");
    r.next();r.step();r.tick();batch=custom_flatland_runtime::take_executions();
    check(batch.count==1 && !batch.rows[0].performed && batch.rows[0].occurrence==entry,
        "hold earns time on its existing identity");
    r.poll(0x4000);r.poll(0);r.poll(0x4000);r.tick();r.poll(0);
    unsigned completed=0;
    for(unsigned i=0;i<90;++i){
        r.next();r.step();r.tick();batch=custom_flatland_runtime::take_executions();
        for(unsigned j=0;j<batch.count;++j)if(batch.rows[j].trick==ArcadeTrick::casper_flip) {
            check(batch.rows[j].performed && batch.rows[j].occurrence!=entry,"flip owns a distinct completed occurrence");
            ++completed;
        }
    }
    check(completed==1,"completed rendered flip scores once and returns to Manual");
    check(player.clip && player.clip->weight(player.clip->duration())==0,
        "the completed flip includes its rendered fade to the native pose");
    Rig unseen;unseen.enter();unseen.hold();(void)custom_flatland_runtime::take_executions();
    unseen.poll(0x4000);unseen.poll(0);unseen.poll(0x4000);unseen.tick();unseen.poll(0);
    player.renders=false;
    for(unsigned i=0;i<90;++i){
        unseen.next();unseen.step();unseen.tick();
        check(custom_flatland_runtime::take_executions().count==0,
            "an elapsed but unrendered flip cannot score its endpoint");
    }
    check(custom_flatland_runtime::status().phase==CustomFlatland::Phase::manual,
        "missing renderer completion expires playback ownership");
    Rig cancelled;cancelled.enter();cancelled.hold();(void)custom_flatland_runtime::take_executions();
    cancelled.poll(0x4000);cancelled.poll(0);cancelled.poll(0x4000);cancelled.tick();
    cancelled.next();cancelled.step();custom_flatland_runtime::cancel();
    check(custom_flatland_runtime::take_executions().count==0,"cancelled flip cannot earn completion points");
}
void runtime_admission(){
    for(bool loaded:{false,true}){
        Rig r;r.catalog_loaded=loaded;r.enter();
        check(r.binding().branch==2,"catalog availability does not veto native Manual to Casper");
    }
    for(unsigned reason=0;reason<8;++reason){
        Rig r;
        if(reason==0)r.enabled=false;
        if(reason==1)r.controls_owned=false;
        if(reason==2)r.offboard=true;
        if(reason==3)r.releasing_manual=true;
        if(reason==4)r.grind_owned=true;
        if(reason==5)r.physical_left_trigger=31;
        if(reason==6)r.physical_right_trigger=31;
        const auto c=r.input_context(reason==7?0x10u:0u);
        if(reason==5 || reason==6)check(!r.binding().enabled,"preheld triggers cannot enable Casper entry");
        else check(!c.valid(),"actual outer gameplay/conflict gates still reject Casper");
    }
}
void held_rotation(){
    for(bool left:{false,true}){
        Rig r;r.enter();r.hold();
        const auto ticket=player.ticket;const auto start=player.display_radians;
        if(left)r.physical_left_trigger=255;else r.physical_right_trigger=255;
        for(unsigned i=0;i<8;++i){
            const auto out=r.poll(0);
            check(out.manual.owns && out.flatland_triggers_owned && !out.action.owned,
                "held Casper trigger keeps native Manual and owns no revert actor");
            r.step();r.tick();
        }
        check(player.ticket==ticket && (player.display_radians-start)*(left?1.f:-1.f)>.5f,
            "both held directions rotate the same owned clip");
        const auto once=player.display_radians;r.step();r.tick();
        check(player.display_radians==once,"duplicate physical step cannot rotate twice");
        r.physical_left_trigger=r.physical_right_trigger=255;
        r.poll(0);r.step();r.tick();
        check(player.display_radians==once,"opposing triggers stop display rotation");
        r.physical_left_trigger=r.physical_right_trigger=0;
        r.poll(0);r.step();r.tick();
        check(player.display_radians==once,"release stops further rotation without snapping the held pose");
        r.next(151);r.tick();r.step();
        check(!custom_flatland_runtime::status().animation_current,"stale gameplay lease withdraws display ownership");
    }
}

void held_rotation_exits(){
    for(float dt:{1.f/30,1.f/60})for(bool flip:{false,true})for(bool left:{false,true}){
        Rig r;r.dt=dt;r.enter();r.hold();
        if(left)r.physical_left_trigger=255;else r.physical_right_trigger=255;
        for(unsigned i=0;i<(dt>.02f?8u:16u);++i){r.poll(0);r.step();r.tick();}
        const auto turned=player.display_radians;
        r.poll(0x4000);r.step();r.tick();r.poll(0);r.step();r.tick();
        const auto out=r.poll(flip?0x4000:0x8000);
        check(out.manual.owns,"held rotation still permits a branch exit without losing native Manual");
        r.tick();
        check(r.binding().branch==(flip?42u:0u),"held trigger does not block flip or direct return");
        if(flip)check((player.display_radians-turned)*(left?1.f:-1.f)>=0,"flip preserves the display turn already reached");
        float previous_turn=std::abs(player.display_radians);
        bool returning=false;
        for(unsigned i=0;i<48;++i){
            const auto held=r.poll(!flip && i<4?0x8000u:0u);
            check(held.manual.owns,"holding the exit Y and rotation trigger cannot release the continuing Manual");
            check(held.flatland_triggers_owned && !held.action.owned,"the already-held rotation trigger stays consumed through exit");
            r.step();r.tick();
            if(player.ticket) {
                const float turn=std::abs(player.display_radians);
                check(turn<=previous_turn+.0001f,"exit returns display heading without restarting the held trigger");
                returning|=turn<previous_turn-.0001f;
                previous_turn=turn;
            }
        }
        check(returning && previous_turn<.02f,"display heading reaches native before the exit releases its pose");
        check(!player.ticket && r.binding().branch==0 && !r.binding().ready,
            "exit completes while the held trigger cannot reenter Casper");
        r.physical_left_trigger=r.physical_right_trigger=0;
        check(r.poll(0).manual.owns && !r.binding().owns_triggers && r.binding().ready,
            "physical trigger release restores ordinary Manual input");

    }
    Rig r;r.enter();r.hold();r.physical_right_trigger=255;r.poll(0);r.step();r.tick();
    const auto angle=player.display_radians;
    // Renew the animation and native observations, but never refresh physical input.
    for(unsigned i=0;i<10;++i){r.next();r.tick();}
    r.step();r.tick();
    check(player.display_radians==angle,"animation heartbeat cannot renew stale trigger input");
}
void exit_trigger_boundaries(){
    for(unsigned reason=0;reason<11;++reason){
        Rig r;r.enter();r.hold();r.physical_right_trigger=255;
        r.poll(0);r.step();r.tick();
        r.poll(0x4000);r.poll(0);r.poll(0x8000);r.tick();r.poll(0);r.tick();
        for(unsigned i=0;i<20;++i){r.poll(0);r.step();r.tick();}
        check(r.binding().owns_triggers && !r.binding().ready,
            "completed exit retains only the held trigger release obligation");
        if(reason==0)r.enabled=false;
        if(reason==1)r.balanced=false;
        if(reason==2)++r.owner.core;
        if(reason==3)r.next(151);else r.next();
        if(reason==4){player.occupied=true;r.tick();}
        if(reason==5){auto c=r.context();c.ollie=true;custom_flatland_runtime::observe(c);}
        if(reason==6)custom_flatland_runtime::cancel();
        if(reason==7)custom_flatland_runtime::set_enabled(false);
        if(reason==8)r.physical_left_trigger=255;
        if(reason==9)++r.owner.entity;
        if(reason==10)for(unsigned i=0;i<10;++i){r.next();r.tick();}
        if(reason==2 || reason==9)r.next();
        check(!r.binding().owns_triggers,"invalid or newly pressed input cannot inherit the exit trigger lease");
        r.enabled=r.balanced=true;player.occupied=false;custom_flatland_runtime::set_enabled(true);
        r.next();r.tick();r.next();r.tick();
        check(!r.binding().enabled,"recovery cannot turn a held trigger into new Casper admission");
    }
}
void balance_range(){
    Rig r;r.enter();r.hold();
    const auto ticket=player.ticket;
    for(float balance:{-1.f,-.5f,0.f,.5f,1.f}) {
        r.balance=balance;r.poll(0);r.step();r.tick();
        check(std::abs(player.time-(2+balance))<=.451f && player.time>=1 && player.time<=3 && player.ticket==ticket,
            "native balance remains the center of bounded presentation motion on the same ticket");
    }
    r.balance=std::numeric_limits<float>::quiet_NaN();r.poll(0);r.tick();
    check(!player.ticket,"invalid balance cannot leave an owned pose behind");
}
void moving_hold(){
    for(float dt:{1.f/30,1.f/60}) {
        Rig r;r.dt=dt;r.enter();r.hold();
        const auto ticket=player.ticket;
        const auto movement=[&](float balance) {
            r.balance=balance;float distance=0,low=3,high=1,previous=0;
            for(unsigned i=0;i<120;++i) {
                r.next();r.step();r.tick();
                const float at=player.time;
                check(at>=1 && at<=3 && player.ticket==ticket,"moving range retains bounded owned playback");
                check(r.balance==balance,"presentation never writes native balance");
                low=std::min(low,at);high=std::max(high,at);
                if(i)distance+=std::abs(at-previous);
                previous=at;
                check(!r.step().admitted,"duplicate native step cannot advance motion");
                r.tick();check(player.time==at,"client redraw does not advance hold motion");
            }
            check(high-low>.10f,"unchanged balance still has visible authored motion");
            return distance;
        };
        const float quiet=movement(0),top=movement(.88f),bottom=movement(-.88f);
        check(top>quiet*3 && bottom>quiet*3,"both balance limits produce quicker stronger corrections than center");
        r.enabled=false;r.next();r.tick();check(!player.ticket,"OFF cancels timed range motion with its owner");
    }
}
void material_capture_lifetime(){
    Rig r;
    check(material_capture && material_base==r.owner.base,"valid opted-in Manual starts its own board-material capture");
    custom_flatland_runtime::set_enabled(false);
    check(!material_capture,"OFF immediately withdraws material capture");
    r.tick();check(!material_capture,"client heartbeat cannot reenable an OFF material owner");
    custom_flatland_runtime::set_enabled(true);r.next();r.tick();
    check(material_capture,"reenabling a valid Manual renews material capture");
    r.enabled=false;r.next();r.tick();
    check(!material_capture,"gameplay loss withdraws material capture");
    r.enabled=true;material_capture_ready=false;r.next();r.tick();
    check(!material_capture,"failed native contracts cannot enable material capture");
    material_capture_ready=true;r.next();r.tick();
    check(material_capture,"valid native contracts permit later material capture");
    custom_flatland_runtime::cancel();
    check(!material_capture,"cancellation immediately withdraws material capture");
}
void slice(){
    Rig r;const auto starts=player.starts;r.enter();r.hold(1000);
    check(player.starts==starts+1,"holding beyond 15 seconds never restarts or duplicates animation");
    r.next();const auto first=r.step();const auto repeat=r.step();
    check(first.admitted && !repeat.admitted && repeat.x==0 && repeat.z==0,"one original step cannot apply drag twice");r.tick();
    const auto ticket=player.ticket;const auto replacements=player.replacements;const auto cancels=player.cancels;
    r.poll(0x4000);r.poll(0);check(r.poll(0x4000).manual.owns,"flip retains existing Manual actuator");
    check(!r.step().admitted,"pending replacement cannot authorize drag before client acceptance");
    r.tick();check(player.starts==starts+1 && player.ticket==ticket && player.replacements==replacements+1 &&
        player.cancels==cancels,"flip replaces the owned clip without reborrowing or restarting its blend");
    for(unsigned i=0;i<40;++i){r.next();r.step();r.tick();}
    check(!player.ticket && r.binding().branch==0 && r.poll(0).manual.owns,"flip blends to seed and returns to continuing Manual");
}
void replacement_loss(){
    for(bool stolen:{false,true}){
        Rig r;r.enter();r.hold();
        r.poll(0x4000);r.poll(0);r.poll(0x4000);
        const auto starts=player.starts;const auto replacements=player.replacements;
        const auto original=player.ticket;
        if(stolen){
            player.ticket=++player.serial;player.occupied=true;
            check(!r.binding().enabled,"lost player withdraws input readiness before the next client tick");
        }
        else player.reject_replace=true;
        r.tick();
        check(!r.step().admitted && r.binding().branch==0,"failed replacement withdraws the custom phase and drag");
        check(player.starts==starts && player.replacements==replacements,"failed replacement cannot fall back to borrowing a new player");
        if(stolen){check(player.ticket!=0 && player.ticket!=original,"replacement failure preserves the competing animation");player.ticket=0;player.occupied=false;}
        else check(!player.ticket,"rejected replacement retires only its own old clip");
    }
}
void cleanup(){
    for(unsigned reason=0;reason<8;++reason){
        Rig r;r.enter();r.hold();const auto ticket=player.ticket;
        if(reason==0)r.enabled=false;
        if(reason==1)r.balanced=false;
        if(reason==2)++r.owner.core;
        if(reason==3){r.next(151);}else r.next();
        if(reason==4){player.ticket=++player.serial;player.occupied=true;}
        if(reason==5){auto c=r.context();c.ollie=true;custom_flatland_runtime::observe(c);}
        if(reason==6)custom_flatland_runtime::cancel();
        if(reason==7)custom_flatland_runtime::set_enabled(false);
        custom_flatland_runtime::observe(r.context());
        const auto motion=r.step();check(!motion.admitted,"OFF/bail/owner/stale/player/Ollie/reset revoke friction immediately");
        r.tick();check(player.ticket!=ticket,"client cleans up the cancelled animation ticket");
        if(reason==4){check(player.ticket!=0,"cleanup preserves a newer unrelated animation");player.ticket=0;player.occupied=false;}
    }
}
void fresh_entry_seed(){
    Rig r(75);
    const auto reads=player.seed_reads;
    for(unsigned i=0;i<12;++i){r.next();r.tick();}
    check(player.seed_reads>=reads+12,"idle ready ticks keep native pose observation awake");
    player.seed_pitch=0;
    r.enter();
    const auto settled=anim_studio::Quat{0,0,0,1};
    check(player.clip && player.clip->frame(0)[10].rotation==settled,
        "entry uses the planted foot at submission instead of the earlier push seed");
    const auto entry=player.clip;const auto ticket=player.ticket;
    player.seed_pitch=75;r.next();r.step();r.tick();
    check(player.clip==entry && player.ticket==ticket,"an active entry cannot be reseeded mid-playback");
    r.hold();
    r.poll(0x4000);r.poll(0);r.poll(0x8000);r.tick();
    check(player.clip && player.clip!=entry && !player.clip->times.empty() &&
        player.clip->frame(player.clip->times.size()-1)[10].rotation==settled,
        "the direct exit recovers the same newly planted native pose");
}
void rejected_entry_seed(){
    for(unsigned reason=0;reason<5;++reason){
        Rig r;r.poll(0x4000);r.poll(0);r.poll(0x8000);
        const auto starts=player.starts;
        if(reason==0)player.seed_available=false;
        if(reason==1)player.seed_wrong_owner=true;
        if(reason==2)player.seed_age=.151;
        if(reason==3)player.seed_age=-.001;
        if(reason==4)player.seed_age=std::numeric_limits<double>::quiet_NaN();
        r.tick();
        check(player.starts==starts && !player.ticket && !r.step().admitted,
            "missing, mismatched or stale entry pose cannot acquire animation or drag");
        check(r.poll(0).manual.owns,"refused custom entry preserves ordinary native Manual");
    }
}
void both_native_manual_supports(){
    for(const auto pose:{SkatePose::manual,SkatePose::nose_manual})for(const auto stance:{0u,0x20u}) {
        Rig r(0,true,pose,stance);r.enter();r.hold();
        const auto ticket=player.ticket;
        check(ticket && r.context().valid() && r.frame.stance_and_push==stance,
            "both native support types and stances retain original owned playback");
        r.poll(0x4000);r.poll(0);r.poll(0x4000);r.tick();
        check(custom_flatland_runtime::status().phase==CustomFlatland::Phase::flip_exit,
            "either admitted Manual support can enter the existing Casper Flip");
        for(unsigned i=0;i<50;++i){r.next();r.step();r.tick();}
        check(!player.ticket && r.poll(0).manual.owns,
            "either support returns to its continuing native Manual without a new balance episode");
    }
    for(const auto pose:{SkatePose::manual,SkatePose::nose_manual})for(unsigned fault=0;fault<3;++fault) {
        Rig r(0,true,pose);r.enter();r.hold();
        if(fault==0)r.stance=0x20u;
        if(fault==1)r.stance=0x40u;
        if(fault==2)r.manual_pose=pose==SkatePose::manual?SkatePose::nose_manual:SkatePose::manual;
        r.next();check(!r.step().admitted,"changed stance, pushing or support cannot inherit active Casper motion");
        r.tick();check(!player.ticket,"changed stance or support releases the old animation before fresh seeding");
    }
}
void seed_and_pending(){
    Rig r;custom_flatland_runtime::cancel();r.owner.entity=++player.entity;player.seed_wrong_owner=true;
    r.next();r.tick();r.next();r.tick();check(!r.binding().enabled,"mismatched seed entity cannot enable gesture");
    player.seed_wrong_owner=false;r.next();r.tick();check(r.binding().enabled,"matching native seed enables recovered owner");
    r.poll(0x4000);r.poll(0);r.poll(0x8000);
    player.occupied=true;r.tick();check(!r.step().admitted,"another animation winning queued submission prevents drag");
    player.occupied=false;
}
}
void render_seed_identity(){
    using namespace skater_animation;
    const PoseSeedStamp owner{1,2,3,4,5};
    check(pose_seed_current(owner,owner,10,10.149),"fresh render seed identity");
    check(!pose_seed_current(owner,owner,10,10.15),"render seed expires at150ms");
    check(!pose_seed_current(owner,owner,10,9.99),"clock reversal rejects render seed");
    check(!pose_seed_current(owner,owner,10,std::numeric_limits<double>::quiet_NaN()),"invalid render seed clock");
    for(unsigned field=0;field<5;++field) {
        auto other=owner;
        if(field==0)++other.base;
        if(field==1)++other.entity;
        if(field==2)++other.component;
        if(field==3)++other.board_holder;
        if(field==4)++other.generation;
        check(!pose_seed_current(owner,other,10,10.01),"every ownership link rejects an old render seed");
    }
#if defined(DINGOSDK_DEV_TOOLS)
    custom_flatland_runtime::set_render_seed(false);
    const auto old_reads=player.render_seed_reads;
    {Rig r;r.enter();r.hold();check(player.render_seed_reads==old_reads,"disabled experiment keeps original seed path");}
    custom_flatland_runtime::set_render_seed(true);
    check(custom_flatland_runtime::status().render_seed,"render seed opt-in is reported");
    {Rig r;r.enter();r.hold();
     check(player.render_seed_reads>old_reads && player.ticket,"rendered seed uses existing owned player");
     custom_flatland_runtime::set_render_seed(false);
     check(!player.ticket && !custom_flatland_runtime::status().ready,"switching seed cancels owned playback and preparation");}
    {Rig r;custom_flatland_runtime::set_render_seed(true);player.render_seed_available=false;
     r.next();r.tick();r.next();r.tick();
     check(!custom_flatland_runtime::status().ready && !player.ticket,"missing rendered seed cannot acquire playback");}
    player.render_seed_available=true;custom_flatland_runtime::set_render_seed(false);
#endif
}
int main(){
    check(custom_flatland_runtime::status().enabled,"flatland defaults ON without a console command");
    custom_flatland_runtime::tick({});
    check(preparations==0 && player.starts==0 && !material_capture,"Arcade OFF leaves hooks, player and materials idle");
    CustomFlatlandContext gameplay;gameplay.enabled=true;
    custom_flatland_runtime::tick(gameplay);
    check(preparations==1 && player.starts==0,"Arcade gameplay prepares hooks before a Manual without acquiring a player");
    {
        Rig r(0,false);r.enter();r.hold();
        check(player.ticket && r.binding().branch==2,"fresh Arcade session enters Casper without an opt-in");
        r.enabled=false;r.next();r.tick();
        check(!player.ticket && !material_capture && !r.binding().enabled && !r.step().admitted,"Arcade OFF releases default-enabled flatland");
        r.enabled=true;r.next();r.tick();r.next();r.tick();
        check(r.binding().enabled,"Arcade ON restores flatland availability without a console command");
    }
    custom_flatland_runtime::set_enabled(false);
    const auto prepared=preparations;
    custom_flatland_runtime::tick(gameplay);
    check(preparations==prepared,"diagnostic OFF keeps flatland hooks idle");
    both_native_manual_supports();executed_scoring();fresh_entry_seed();rejected_entry_seed();balance_range();moving_hold();material_capture_lifetime();runtime_admission();held_rotation();held_rotation_exits();exit_trigger_boundaries();slice();replacement_loss();cleanup();seed_and_pending();render_seed_identity();std::cout<<checks<<" live adapter checks passed (simulated native endpoint)\n";}
