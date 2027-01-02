#include "Extension/Plugins/plugin_camera_binding.h"
#include "Extension/Skater/control_program.h"
#include "Extension/Skater/landing_rollout.h"
#include "Extension/Skater/landing_redirect.h"
#include "Extension/Skater/landing_axle.h"
#include "Extension/Skater/landing_lane.h"
#include "Extension/Skater/control_observer.h"
#include "Extension/Skater/contact_motion_receipt.h"
#include "Extension/Skater/rail_entry.h"
#include "Extension/Skater/grind_target.h"
#include "Extension/Skater/rail_selection.h"
#include "Extension/Skater/native_flip.h"
#include "Extension/Skater/native_grab.h"
#include "Extension/Skater/native_held_flip.h"
#include "Extension/Skater/trick_gestures.h"
#include "Extension/Skater/skater_physics.h"
#include "Extension/Skater/native_contacts.h"
#include "transfer_guide_cases.h"
#include "landing_watch_cases.h"
#include "landing_hits_cases.h"
#include "later_log_cases.h"
#include "landing_brush_cases.h"
#include "fast_drop_cases.h"
#include "surface_ride_cases.h"
#include "Engine/Game/Settings/simulation_time.h"
#include "Engine/Game/Skater/grab_lease.h"
#include "Engine/Game/Skater/revert_input.h"
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include <array>
#include <set>
#include <type_traits>
#include <cstdlib>
#include <iostream>
#include <limits>
namespace dingosdk::grind_target {
static std::optional<Target> test_target;
std::optional<Target> read() { return test_target; }
}
namespace fixture {
std::function<void()> while_sampling; // Runs inside a live read of the game.
bool diagnostic_active{};
std::optional<dingosdk::skater_control::Frame> rt_publication;
dingosdk::skater_control::Sample diagnostic_sample{};
std::uint64_t diagnostic_clock{};
bool clock_missing{};
#if defined(DINGOSDK_DEV_TOOLS)
std::vector<std::string> shoulder_diagnostics;
#endif
using namespace dingosdk;
NoBailSkater rider{1,2,3,4,5};
skater_control::Frame observed;
bool actor_permitted{},request_allowed=true,action_published=true,native_ready=true;
const char* binding_refusal{};
std::uint64_t session{},next_session{},next_ticket{};
unsigned requests{},bail_calls{},bail_cancellations{};
NativeBailStatus bail_status{};
bool bail_permitted=true;
int selection{};bool armed_from_rail{};
std::optional<int> actor_trick;
unsigned launch_holds{};
std::uint64_t launch_until{};
float launch_slowest{};
unsigned actor_reads{},actor_fault{};
float body_angle{},board_angle{};
bool motion_available=true,motion_missing=false,motion_state_mismatch=false,motion_owner_changed=false;
unsigned motion_reads{},motion_state_override{};
bool publication_available{};
unsigned publication_reads{},publication_fault{};
std::uint64_t publication_at{};
skater_control::Sample publication_value{};
bool root_missing{},root_nonfinite{};
std::array<float,3> motion_position{11,22,33},motion_velocity{4,5,6};
bool redirect_pose{}; std::array<float,3> redirect_position{},redirect_up{};
std::optional<std::array<float,3>> rollout_forward;
control_observer::Listener listener{};
WalkCounts walk_counts{};
bool catalog_ready=true,gesture_permitted=true;
std::shared_ptr<skater_actions::NativeGestureCatalog> catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
void step(std::uint64_t now,unsigned rate=60,bool wipeout=false) {
    ++observed.physics_step;observed.sampled_at=now;observed.physics_seconds=1.0f/static_cast<float>(rate);
    listener({rider,{}, {},observed,now,observed.physics_seconds,wipeout});
}
skater_control::ActionDelivery delivery;
bool live_known{};
void reset_frame(){
    action_published=true;live_known=false;binding_refusal=nullptr;
    observed={};observed.valid=observed.flip_known=observed.airborne=true;
    observed.owner={1,2,3,4,5};observed.owner_generation=observed.contact_generation=observed.action_generation=1;
    observed.physics_step=1;observed.sampled_at=100;observed.state=201;observed.mode=2;
    observed.flip_id=1;observed.airborne_episode=1;observed.mode_generation=1;observed.selection_object=6;
}
}
namespace dingosdk {
bool no_bail_skater(NoBailSkater& owner) noexcept {owner=fixture::rider;return true;}
WalkCounts watched_walk_counts(const NoBailSkater& owner) noexcept {
    return owner==fixture::rider?fixture::walk_counts:WalkCounts{};
}
NativeBailStatus balance_bail_status() noexcept {return fixture::bail_status;}
void cancel_balance_bail() noexcept {++fixture::bail_cancellations;fixture::bail_status={};}
void cancel_balance_bail(std::uint64_t serial) noexcept {
    if(serial && fixture::bail_status.serial==serial)cancel_balance_bail();
}
std::uint64_t request_balance_bail(const NoBailSkater& owner) noexcept {
    ++fixture::bail_calls;
    if(!fixture::bail_permitted || owner!=fixture::rider)return 0;
    fixture::bail_status.serial=fixture::bail_calls;return fixture::bail_status.serial;
}
}
namespace dingosdk::skater_physics {
bool available() noexcept {return fixture::motion_available;}
Step read_step(const NoBailSkater&,float seconds,bool wipeout) noexcept {
    ++fixture::motion_reads;
    Step result;result.seconds=seconds;result.wipeout=wipeout;
    result.state=fixture::motion_state_override?fixture::motion_state_override:
        fixture::observed.state+(fixture::motion_state_mismatch?1:0);
    if(fixture::motion_owner_changed)fixture::rider=NoBailSkater{9,2,3,4,5};
    if(fixture::motion_missing)return result;
    Step::Pose board,body;
    board.transform[5]=1;
    for(std::size_t i=0;i<3;++i)board.transform[12+i]=fixture::motion_position[i];
    result.velocity=fixture::motion_velocity;
    board.transform[8]=std::sin(fixture::board_angle);board.transform[10]=std::cos(fixture::board_angle);
    body.transform[8]=std::sin(fixture::body_angle);body.transform[10]=std::cos(fixture::body_angle);
    if(fixture::redirect_pose)for(std::size_t k=0;k<3;++k)board.transform[4+k]=fixture::redirect_up[k];
    if(fixture::rollout_forward)for(std::size_t k=0;k<3;++k)board.transform[8+k]=(*fixture::rollout_forward)[k];
    result.board_reference=board;
    if(!fixture::root_missing) {
        auto root=board;root.transform[12]=fixture::root_nonfinite?std::numeric_limits<float>::quiet_NaN():44;
        root.transform[13]=55;root.transform[14]=66;
        if(fixture::redirect_pose)for(std::size_t k=0;k<3;++k)root.transform[12+k]=fixture::redirect_position[k];
        result.board_root=root;
    }
    result.poses[skater_body::index(skater_body::Bone::hips)]=body;return result;
}
}
namespace contact_fixture {
bool ready=true;
std::uint64_t next_token{};
unsigned reads{};
std::set<std::uint64_t> active;
dingosdk::skater_control::ContactSample value;
}
namespace dingosdk::native_contacts {
bool start(std::uintptr_t) noexcept {return contact_fixture::ready;}
std::uint64_t acquire(Listener) noexcept {
    if(!contact_fixture::ready)return 0;
    const auto token=++contact_fixture::next_token;contact_fixture::active.insert(token);return token;
}
void release(std::uint64_t token) noexcept {contact_fixture::active.erase(token);}
skater_control::ContactSample sample(std::uint64_t token,const NoBailSkater& owner,std::uint64_t) noexcept {
    ++contact_fixture::reads;
    return contact_fixture::active.contains(token) && owner==fixture::rider?
        contact_fixture::value:skater_control::ContactSample{};
}
}
namespace motion_receipt_fixture {
dingosdk::prepared_contact_motion::Receipt value;
dingosdk::control_program::Binding binding;
unsigned reads{};
}
namespace dingosdk::prepared_contact_motion {
Receipt receipt(const control_program::Binding& binding,std::uint64_t sequence) noexcept {
    ++motion_receipt_fixture::reads;
    return binding==motion_receipt_fixture::binding && sequence==motion_receipt_fixture::value.sequence?
        motion_receipt_fixture::value:Receipt{};
}
}
namespace dingosdk::tricks {
void prepare_trick_gestures() noexcept {}
std::shared_ptr<const skater_actions::NativeGestureCatalog> native_gesture_catalog() noexcept {
    return fixture::catalog_ready?fixture::catalog:nullptr;
}
}
namespace dingosdk::control_observer {
bool add_listener(Listener listener) noexcept {fixture::listener=listener;return true;}
skater_control::Sample sample(NoBailSkater& owner,const char** refusal) noexcept {
    if(fixture::while_sampling)fixture::while_sampling();
    if(refusal)*refusal=nullptr;owner=fixture::rider;return {};
}
Current current() noexcept {
    ++fixture::publication_reads;
    if(!fixture::publication_available)return {};
    Current result{fixture::rider,fixture::publication_value,fixture::publication_at};
    const auto fault=fixture::publication_fault;
    if(fault==6)--result.at;
    if(fault==7)result.at+=151;
    if(fixture::publication_reads==2) {
        if(fault==4)result.owner.entity+=1;
        if(fault==5)++result.value.state;
        if(fault==8)--result.at;
        if(fault==13)result.at+=151;
        if(fault==14)result.value.valid=false;
    }
    return result;
}
#if defined(DINGOSDK_DEV_TOOLS)
void report_shoulder_edge(std::string_view message) noexcept {fixture::shoulder_diagnostics.emplace_back(message);}
#endif
ControlFrames control_frames(std::uint64_t at,const NoBailSkater& owner,skater_control::Sample) noexcept {
    if(fixture::diagnostic_active) {
        skater_control::View view;view.publish(fixture::observed);
        const skater_control::Owner rider{owner.base,owner.entity,owner.core,owner.context,owner.rig};
        ControlFrames result;
        result.live=fixture::diagnostic_sample;result.checked_at=fixture::diagnostic_clock;
        result.binding=view.binding_owner_proof(result.checked_at,rider,result.live);
        result.action=view.correlate(at,rider,result.live,&result.correlation);
        if(fixture::rt_publication) {
            fixture::observed=*fixture::rt_publication;
            fixture::rt_publication.reset();
        }
        return result;
    }
    ControlFrames result{fixture::observed,fixture::action_published?fixture::observed:skater_control::Frame{},fixture::binding_refusal};
    if(fixture::live_known)result.live={true,fixture::observed.state};
    if(!fixture::clock_missing)result.checked_at=at;
    return result;
}
skater_control::Frame binding_owner(std::uint64_t,const NoBailSkater&,skater_control::Sample) noexcept {
    return fixture::observed;
}
skater_control::Frame correlate(std::uint64_t at,const NoBailSkater& owner,skater_control::Sample value,
        skater_control::Correlation* diagnostic) noexcept {
    if(diagnostic) {
        skater_control::View view;view.publish(fixture::observed);
        const auto result=view.correlate(at,{owner.base,owner.entity,owner.core,owner.context,owner.rig},value,diagnostic);
        if(fixture::publication_fault==12)++diagnostic->observed.physics_step;
        return result;
    }
    return fixture::action_published?fixture::observed:skater_control::Frame{};
}
}
namespace dingosdk::skater_actions::flip {
std::uint64_t acquire_session() noexcept {if(fixture::session)return 0;return fixture::session=++fixture::next_session;}
void release_session(std::uint64_t token) noexcept {if(token && token==fixture::session){fixture::session=0;fixture::actor_permitted=false;}}
void tick(std::uint64_t token,bool permitted) noexcept {if(token && token==fixture::session)fixture::actor_permitted=permitted;}
bool available(std::uint64_t token) noexcept {return token && token==fixture::session && fixture::actor_permitted && fixture::native_ready;}
bool permits_gesture(std::uint64_t token,const NoBailSkater&) noexcept {return available(token) && fixture::gesture_permitted;}
bool permits_air_steering(std::uint64_t token,const NoBailSkater&,std::uint64_t ticket,bool owned_grab) noexcept {
    const auto pending=fixture::delivery.snapshot(ticket);
    using Phase=skater_control::ActionDelivery::Phase;
    const bool owned_flip=ticket && pending.ticket==ticket &&
        (pending.phase==Phase::requested || pending.phase==Phase::intent || pending.phase==Phase::committed);
    return available(token) && (fixture::gesture_permitted || owned_flip || owned_grab);
}
std::optional<int> observed_trick(const NoBailSkater& owner) noexcept {
    ++fixture::actor_reads;
    if(owner!=fixture::rider)return {};
    if(fixture::actor_fault==1)++fixture::observed.physics_step;
    if(fixture::actor_fault==2)++fixture::observed.action_generation;
    if(fixture::actor_fault==3)fixture::observed.valid=false;
    if(fixture::actor_fault==4)++fixture::observed.owner_generation;
    if(fixture::actor_fault==5)fixture::action_published=false;
    if(fixture::actor_fault==6 && fixture::actor_reads>1)return 2;
    if(fixture::actor_fault==7 && fixture::actor_reads>1)++fixture::observed.action_generation;
    if(fixture::actor_fault==8 && fixture::actor_reads>1)fixture::gesture_permitted=false;
    return fixture::actor_trick;
}
std::uint64_t arm(std::uint64_t token,const NoBailSkater&,bool from_rail) noexcept {
    fixture::armed_from_rail=from_rail;
    if(!available(token))return 0;
    const auto ticket=++fixture::next_ticket;fixture::delivery.begin(ticket,100);return ticket;
}
bool launching(const NoBailSkater&) noexcept {return fixture::request_allowed;}
bool request(const NoBailSkater&,std::uint64_t ticket,std::int32_t id) noexcept {
    if(!fixture::request_allowed)return false;
    ++fixture::requests;fixture::selection=id;
    return fixture::delivery.request(ticket,id,101);
}
void retain_launch(std::uint64_t token,const NoBailSkater& owner,std::uint64_t until,float slowest) noexcept {
    if(available(token) && owner==fixture::rider) {++fixture::launch_holds;fixture::launch_until=until;fixture::launch_slowest=slowest;}
}
void release_launch(std::uint64_t token) noexcept {if(token && token==fixture::session)fixture::launch_until=0;}
void cancel(std::uint64_t ticket) noexcept {(void)fixture::delivery.cancel(ticket,102);}
skater_control::ActionDelivery::Snapshot delivery(const NoBailSkater&,std::uint64_t ticket) noexcept {return fixture::delivery.snapshot(ticket);}
}
namespace dingosdk::skater_actions::held_flips {
namespace {
std::uint64_t owned{},next{};
bool permitted{};
skater_control::HeldFlipObservation observed{};
}
std::uint64_t acquire_session() noexcept {if(owned)return 0;return owned=++next;}
void release_session(std::uint64_t token) noexcept {if(token && token==owned){owned=0;permitted=false;observed={};}}
void tick(std::uint64_t token,std::uintptr_t,bool value) noexcept {if(token && token==owned)permitted=value;}
skater_control::HeldFlipObservation observe(std::uint64_t token,const NoBailSkater&,std::uint64_t) noexcept {
    return token && token==owned && permitted?observed:skater_control::HeldFlipObservation{};
}
}
namespace dingosdk::skater_actions::grabs {
namespace {
std::uint64_t owned{},next{};
bool ready=true,permitted{},holding{},withdrawing{};
unsigned requests{},cancellations{},refreshes{};
const Profile* selected{};
Request last_request{};
Delivery evaluated{};
RefreshStep last_step{};
std::uint64_t entering_sequence{};
}
std::uint64_t acquire_session() noexcept {if(owned)return 0;return owned=++next;}
void release_session(std::uint64_t value) noexcept {
    if(value && value==owned){owned=0;permitted=holding=false;selected=nullptr;}
}
void tick(std::uint64_t value,bool allowed) noexcept {if(value && value==owned)permitted=allowed;}
bool available(std::uint64_t value) noexcept {return value && value==owned && permitted && ready;}
void cancel(std::uint64_t value) noexcept {
    if(value && value==owned){++cancellations;holding=false;selected=nullptr;}
}
void refresh(std::uint64_t value,const NoBailSkater&,std::uint64_t,bool held,bool allowed,const RefreshStep& step) noexcept {
    if(value && value==owned){++refreshes;last_step=step;holding=holding && held && allowed;}
}
bool request(std::uint64_t value,const NoBailSkater&,std::uint64_t,const Request& physical,const Profile* profile,bool held) noexcept {
    if(!available(value) || !profile)return false;
    ++requests;selected=profile;last_request=physical;holding=held;evaluated={};return true;
}
bool initializing(std::uint64_t value,std::uint64_t sequence) noexcept {
    return available(value) && entering_sequence && entering_sequence==sequence;
}
Delivery delivery(std::uint64_t value) noexcept {return available(value)?evaluated:Delivery{};}
bool blocks_flip(const NoBailSkater&) noexcept {return holding || withdrawing;}
bool continues(std::uint64_t value,const NoBailSkater& owner,std::uint64_t episode,Lineage lineage,Flight air) noexcept {
    return available(value) && holding && selected && owner==fixture::rider &&
        episode==last_request.air_episode.number && air==last_request.air_episode &&
        lineage==last_request.generations;
}
unsigned finger_requests{},finger_reads{};
int finger_flip{};
bool finger_waits{}; // Its first step was the stick at rest.
bool finger_ready=true,finger_caught=true,finger_starts=true,finger_started=false;
unsigned finger_length=12;
bool fingerflip_started() noexcept {return finger_started;}
// The game turns the board for some reads, then the hand has it again or not.
bool fingerflip(std::uint64_t value,const NoBailSkater&,std::uint64_t,std::uint8_t flip,
        std::span<const StickStep> steps,std::uint64_t,bool) noexcept {
    if(!available(value) || !holding || !selected || !finger_ready || steps.empty())return false;
    ++finger_requests;finger_flip=flip;finger_waits=!steps.front().x && !steps.front().y;finger_reads=finger_length;finger_started=false;return true;
}
Control controls(std::uint64_t value,const NoBailSkater&,std::uint64_t,std::uint64_t) noexcept {
    if(!available(value) || !holding || !selected)return {};
    auto result=selected->control();
    if(finger_reads) {
        result.transition=true;finger_started=finger_starts && finger_reads+4<=finger_length;
        if(!--finger_reads && !finger_caught)holding=false;
    }
    return result;
}
}
namespace {
unsigned checks{};
void check(bool value,const char* why){++checks;if(!value){std::cerr<<why<<'\n';std::exit(1);}}
dingosdk::control_program::Definition definition(){
    using namespace dingosdk;
    control_program::Definition result;
    result.controller=0;result.gates={13057,12800,12800,13057,31};
    result.control_order={14,16,17};result.direction_order={8,2,4,6,7,9,1,3};result.capture_buttons=0x4000;
    control_program::Rule rule;rule.action=control_program::Action::kickflip;
    rule.pattern.count=1;rule.pattern.window_ms=500;rule.pattern.required_tags=1;
    rule.pattern.steps[0]={input::ControlSource::buttons,14,input::ControlEdge::press};
    result.rules.push_back(rule);return result;
}
}
namespace {
unsigned air_writer_calls{},air_writer_fault{};
bool air_writer(const dingosdk::control_program::AirMotionExecution& execution,
        std::array<float,3>& applied) noexcept {
    ++air_writer_calls;
    if(execution.request.control==16 || execution.request.control==17)
        check(!execution.rail_trajectory,"native trigger retains physical body publication");
    check(execution.source.step==2 && execution.source.position==std::array{44.f,55.f,66.f},
        "native writer receives the retained original physical source");
    applied=execution.request.velocity;
    if(air_writer_fault==2)applied[0]=std::numeric_limits<float>::quiet_NaN();
    return air_writer_fault!=1;
}
void air_stick_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    const auto prepare=[] {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
        fixture::publication_available=false;
    };
    const auto config=[] {
        auto d=definition();d.capture_buttons|=0x1300;d.control_order={14,12,8,9,16,17};
        d.air_sticks={{8,-31783,0,12,250,120,0x30230},{9,31783,0,12,250,120,0x30130}};
        return d;
    };
    std::array<input::PadOutput,12> composed_tail{};
    for(unsigned hz:{30u,60u,120u})for(unsigned side:{8u,9u})for(bool nollie:{false,true})for(unsigned fault=0;fault<17;++fault) {
        const std::uint64_t base=1000,step=1000/hz,pop=base+3*step,edge_at=pop+1;
        const bool gap=fault!=15;const bool admitted=fault==0 || fault==14 || fault==15;
        const int native_id=nollie?16:1,setup_y=nollie?32767:-32767;
        prepare();const auto saved=fixture::catalog;
        fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
        fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{21,0,0},{56,0,0}});
        fixture::catalog->prepared.emplace_back(std::uint8_t{16},true,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,32767},{18,0,-32767},{21,0,0},{56,0,0}});
        auto d=config();d.rules[0].action=program::Action::select_held;
        d.rules[0].pattern.required_tags=2;d.rules[0].pattern.steps[0].code=12;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned mode,int flip,bool dispatch=true) {
            skater_control::Sample value{true,state,mode};value.words[1]=state==100?0xc000u:0u;
            fixture::observed=native.observe(at,{1,2,3,4,5},value,{true,flip,6},false,1.f/static_cast<float>(hz));
            fixture::diagnostic_sample=value;fixture::diagnostic_clock=at;
            if(dispatch && fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/static_cast<float>(hz),false});
        };
        publish(base,100,1,-1);check(program::configure("stick",d,base).empty(),"composed owned launch configures");
        fixture::diagnostic_active=true;input::PadOutput pad{};pad.left_x=1234;
        program::observe(0,pad,base,true);pad.buttons=0x1000;program::observe(0,pad,base+1,true);
        const auto queued=program::status("stick");
        check(queued && queued->gesture.phase==program::GestureDelivery::Phase::awaiting,"actual selected launch awaits Lua choice");
        if(fault!=2)check(program::decide("stick",{queued->gesture.press_sequence,0,queued->decision_dependency,0,nollie?program::Action::nollie:program::Action::ollie},base+2).empty(),"select own original pop");
        auto output=pad;program::mask(0,output);if(fault!=2)check(output.right_y==setup_y,"owned setup reaches RS");
        if(fault!=1)pad.buttons=0;
        program::observe(0,pad,base+3,true);
        publish(base+step,100,1,-1);program::observe(0,pad,base+step,true);output=pad;if(fault!=3)program::mask(0,output);
        publish(base+2*step,100,1,-1);program::observe(0,pad,base+2*step,true);output=pad;if(fault!=3)program::mask(0,output);
        if(fault!=1 && fault!=2 && fault!=3)check(output.right_y==-setup_y,"owned release reaches authored RS endpoint");
        publish(pop,200,gap?0:2,fault==4?2:native_id,admitted && fault!=14);
        if(fault==5)fixture::observed.selection_object=7;
        if(fault==6)++fixture::observed.selection_generation;
        if(fault==7)++fixture::observed.airborne_episode;
        if(fault==8)++fixture::observed.air_departure;
        if(fault==9)fixture::observed.rail_family=true;
        if(fault==10)fixture::observed.stance_and_push=0x20;
        if(fault==11)fixture::gesture_permitted=false;
        if(fault==16)++fixture::observed.owner_generation;
        const auto before=program::status("stick");if(fault!=1 && fault!=2)check(before->gesture.phase==program::GestureDelivery::Phase::releasing,"native AIR occurs while own released playback remains releasing");
        fixture::diagnostic_sample.crouch_mode=2;fixture::diagnostic_clock=edge_at;pad.buttons=static_cast<std::uint16_t>((1u<<side)|((fault==1 || fault==12)?0x1000:0));
        program::observe(0,pad,edge_at,true);output=pad;program::mask(0,output);
        // The original publication may reach this listener after the input edge.
        // Deliver it, rather than skipping a native mode-generation transition.
        if(fault==14)fixture::listener({fixture::rider,{},{},fixture::observed,pop,1.f/static_cast<float>(hz),false});
        fixture::gesture_permitted=true;
        if(fault==13) {program::tick(edge_at+1,false);}
        publish(base+4*step,200,2,native_id);program::observe(0,pad,base+4*step,true);output=pad;program::mask(0,output);
        check(output.left_x==(admitted?(side==8?-31783:31783):1234),
            "only owned released ground pop permits pending LS alongside unchanged RS playback");
        if(admitted) {
            check(program::status("stick")->gesture.phase==program::GestureDelivery::Phase::releasing &&
                program::status("stick")->requests==1,"shoulder never retires or submits its own released RS producer");
            const auto slot=(hz==30?0u:hz==60?4u:8u)+(side==8?0u:2u)+unsigned(nollie);
            if(fault==0)composed_tail[slot]=output;
            if(fault==15)check(output.right_x==composed_tail[slot].right_x && output.right_y==composed_tail[slot].right_y,
                "mode witness leaves the authored RS tail identical to strict correlated shoulder delivery");
        }
        fixture::diagnostic_active=false;program::release("stick");fixture::catalog=saved;
    }
    for(unsigned hz:{30u,60u,120u})for(unsigned side:{8u,9u}) {
        prepare();skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned phase,int flip=-1) {
            skater_control::Sample s{true,phase,0};
            s.words[1]=(phase==100 || phase==103)?0xc000u:0u;
            fixture::observed=native.observe(at,{1,2,3,4,5},s,{true,flip,6},false,1.f/static_cast<float>(hz));
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/static_cast<float>(hz),false});
        };
        publish(100,100);check(program::configure("stick",config(),100).empty(),"held stick program configures");
        input::PadOutput pad{};pad.left_x=1234;pad.left_y=-567;
        program::observe(0,pad,100,true);
        const auto deliver=[&](std::uint64_t at) {
            program::observe(0,pad,at,true);auto out=pad;
            check(program::mask(0,out),"one reserved native output stream");return out;
        };
        pad.buttons=static_cast<std::uint16_t>(0x1000u|(1u<<side));
        publish(110,103);auto out=deliver(110);
        check(out.left_x==1234 && out.left_y==-567,"ground preparation does not rotate or prematurely reserve steering");
        check(!(out.buttons&0x300u),"original shoulders never leak to native grab/catch");
        publish(230,103);out=deliver(230);
        check(out.left_x==1234,"original preparation delay has a strict boundary");
        publish(231,103);out=deliver(231);
        check(!out.left_x && !out.left_y,"ground preparation reserves neutral, never spin");
        const auto original=program::press("stick",side,0,false,231);
        check(original && original->sequence && !program::press("stick",side,original->sequence,true,231),
              "native held-stick action exclusively consumes its original press");
        pad.buttons=static_cast<std::uint16_t>(1u<<side);
        publish(240,201);out=deliver(240);
        const int target=side==8?-31783:31783;
        check(out.left_x==target && !out.left_y,"preheld preparation spins at the first proved AIR sample");
        pad.buttons|=0x4000;publish(241,201,1);deliver(241);
        const auto submitted=program::status("stick");
        check(submitted && submitted->requests==1,"rotation fixture submits its own native flip parent");
        pad.buttons=static_cast<std::uint16_t>(1u<<side);
        fixture::gesture_permitted=false;
        publish(242,201,1);out=deliver(242);
        check(out.left_x==target,"owned pending flip does not suppress native AIR steering");
        fixture::gesture_permitted=true;
        for(unsigned frame=1;frame<=hz*4;++frame) {
            const auto at=240+static_cast<std::uint64_t>(frame)*1000/hz;
            publish(at,201,2);out=deliver(at);
            check(out.left_x==target && !out.left_y,"native flip selection and long physical hold preserve native stick spin");
        }
        pad.buttons=0x300;publish(4250,201);out=deliver(4250);
        check(out.left_x==1234,"opposing physical shoulders cannot choose a spin direction");
        pad.buttons=static_cast<std::uint16_t>(1u<<side);
        publish(4260,201);out=deliver(4260);
        check(out.left_x==target,"releasing an opposing shoulder preserves the original held direction");
        publish(4300,100);out=deliver(4300);
        check(out.left_x==1234 && out.left_y==-567,"landing releases left-stick ownership to ground steering");
        publish(4350,201);out=deliver(4350);
        check(out.left_x==1234,"a held input cannot replay on the next flight");
        pad.buttons=0;publish(4360,201);deliver(4360);
        pad.buttons=static_cast<std::uint16_t>(1u<<side);publish(4370,201);out=deliver(4370);
        check(out.left_x==target,"a fresh AIR press needs no preparation delay");
        program::release("stick");out=pad;
        check(!program::mask(0,out) && out==pad,"OFF restores the complete stock packet");
        publish(4380,201);check(program::configure("stick",config(),4380).empty(),"fresh session after OFF");
        out=deliver(4380);
        check(out.left_x==1234,"activation baselines held controls without inventing a press");
    }

    for(unsigned hz:{30u,60u,120u})for(unsigned side:{8u,9u})for(unsigned fault=0;fault<25;++fault) {
        prepare();skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned mode) {
            skater_control::Sample value{true,200,mode};
            fixture::observed=native.observe(at,{1,2,3,4,5},value,{true,1,6},false,1.f/static_cast<float>(hz));
            fixture::diagnostic_sample=value;fixture::diagnostic_clock=at;
        };
        const bool recorded=fault==23 || fault==24;
        const std::uint64_t published=recorded?2878336338:9959,edge_at=recorded?2878336351:9960;
        publish(published,0);
        if(recorded) {
            // Recorded generations/times, with synthetic nonzero same-selection
            // object6 and actor permission: neither is exposed by the diagnostic.
            fixture::observed.physics_step=9959;fixture::observed.owner_generation=3;
            fixture::observed.contact_generation=13;fixture::observed.action_generation=10;
            fixture::observed.mode_generation=7;fixture::observed.selection_generation=3;
        }
        check(program::configure("stick",config(),published).empty(),"mode witness configures");
        fixture::diagnostic_active=true;input::PadOutput pad{};pad.left_x=1234;
        program::observe(0,pad,published,true);
        fixture::diagnostic_sample.crouch_mode=2;fixture::diagnostic_clock=edge_at;
        if(fault==1)fixture::diagnostic_sample.state=201;
        if(fault==2)fixture::diagnostic_sample.words[1]=0x4000;
        if(fault==3)fixture::diagnostic_sample.words[0]=0x20;
        if(fault==4) {fixture::observed.sampled_at=9961;fixture::diagnostic_clock=9961;}
        if(fault==5)fixture::observed.selection_object=0;
        if(fault==6)fixture::gesture_permitted=false;
        pad.buttons=static_cast<std::uint16_t>(1u<<side);
        if(fault==7)pad.buttons|=0x300;
        program::observe(0,pad,edge_at,true);auto out=pad;program::mask(0,out);
        check(out.left_x==1234,"mode witness never emits at uncorrelated original edge");
        const auto edge=program::press("stick",side,0,false,edge_at);
        check(edge && !edge->origin.valid,"generic original press remains invalid");
        if(!fault)check(!program::press("stick",side,edge->sequence,true,edge_at),"generic consumer cannot claim the retained invalid edge");
        fixture::gesture_permitted=true;pad.buttons=static_cast<std::uint16_t>(1u<<side);
        if(!fault || fault==20 || fault==12) {
            for(unsigned i=1;i<=3;++i) {
                fixture::diagnostic_clock=edge_at+i;program::tick(edge_at+i,true);
                program::observe(0,pad,edge_at+i,true);out=pad;program::mask(0,out);
                check(out.left_x==1234,"repeated pending observations never emit or renew the original deadline");
            }
        }
        if(fault==6)program::observe(0,pad,edge_at,true); // Same timestamp cannot retry a refused edge.
        if(fault==19) {pad.buttons=0x300;fixture::diagnostic_clock=9961;program::observe(0,pad,9961,true);pad.buttons=static_cast<std::uint16_t>(1u<<side);}
        if(fault==21) {fixture::observed.sampled_at=9962;fixture::diagnostic_clock=9962;program::tick(9961,true);}
        if(fault==22) {publish(9961,0);program::tick(9961,true);}
        if(fault==8) {fixture::gesture_permitted=false;out=pad;program::mask(0,out);fixture::gesture_permitted=true;}
        if(fault==9) {fixture::gesture_permitted=false;program::tick(9961,true);fixture::gesture_permitted=true;}
        if(fault==10) {fixture::diagnostic_sample.state=201;fixture::diagnostic_clock=9961;program::tick(9961,true);}
        if(fault==11) {pad.buttons=0;fixture::diagnostic_clock=9961;program::observe(0,pad,9961,true);}
        const std::uint64_t when=recorded?2878336362:9960+(fault==12?151:fault==20?150:1000/hz);
        if(fault==20 || fault==12)publish(10060,2); // Keep physical ownership fresh without confirming input.
        publish(when,2);
        if(recorded) {
            fixture::observed.physics_step=9960;fixture::observed.state=201;
            fixture::observed.owner_generation=3;fixture::observed.contact_generation=14;
            fixture::observed.action_generation=11;fixture::observed.mode_generation=8;
            fixture::observed.selection_generation=3;fixture::diagnostic_sample.state=201;
            if(fault==24)fixture::observed.flip_id=-1;
        }
        if(fault==13)++fixture::observed.selection_generation;
        if(fault==14)++fixture::observed.air_departure;
        if(fault==15)++fixture::observed.airborne_episode;
        if(fault==16)++fixture::observed.action_generation;
        if(fault==17) {fixture::gesture_permitted=false;fixture::listener({fixture::rider,{},{},fixture::observed,when,1.f/static_cast<float>(hz),false});fixture::gesture_permitted=true;}
        if(fault==18) {program::cancel_all();check(program::configure("stick",config(),when).empty(),"OFF reacquires independently");}
        program::observe(0,pad,when,true);out=pad;program::mask(0,out);
        const bool admitted=!fault || fault==20 || recorded;
        check(out.left_x==(admitted?(side==8?-31783:31783):1234),"only proven original mode edge confirms before its deadline");
        fixture::diagnostic_active=false;program::release("stick");
    }

    // The producer publishes before dispatching listeners. A physical press can
    // consume that immutable frame before either its first or repeated dispatch.
    for(unsigned hz:{30u,60u,120u})for(unsigned side:{8u,9u})for(unsigned fault=0;fault<13;++fault) {
        prepare();skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned mode) {
            skater_control::Sample value{true,state,mode};
            fixture::observed=native.observe(at,{1,2,3,4,5},value,{true,1,6},false,1.f/static_cast<float>(hz));
            fixture::diagnostic_sample=value;fixture::diagnostic_clock=at;
        };
        const auto dispatch=[&](const skater_control::Frame& value) {
            fixture::listener({fixture::rider,{},{},value,value.sampled_at,1.f/static_cast<float>(hz),false});
        };
        publish(9000,100,1);
        check(program::configure("stick",config(),9000).empty(),"delayed origin configures on prior publication");
        fixture::diagnostic_active=true;input::PadOutput pad{};pad.left_x=1234;
        program::observe(0,pad,9000,true);
        publish(9030,200,0);const auto origin=fixture::observed;
        if(fault==0 || fault==2 || fault==11)dispatch(origin);
        fixture::diagnostic_sample.crouch_mode=2;fixture::diagnostic_clock=9044;
        pad.buttons=static_cast<std::uint16_t>(1u<<side);
        program::observe(0,pad,9044,true);auto out=pad;program::mask(0,out);
        check(out.left_x==1234,"pending callback fixture never emits on invalid edge");
        auto callback=origin;
        if(fault==3)--callback.sampled_at; // An altered old frame is not the immutable proof.
        if(fault==4){++callback.physics_step;++callback.sampled_at;} // New mode0 publication.
        if(fault==5 || fault==11)fixture::gesture_permitted=false;
        if(fault==6){pad.buttons=0;fixture::diagnostic_clock=9045;program::observe(0,pad,9045,true);}
        if(fault==8)callback.sampled_at=9344; // Future different frame never inherits the exception.
        if(fault==9)++callback.owner_generation;
        if(fault==10)program::tick(9030,true); // Input/client clocks retain strict ordering.
        if(fault!=0)dispatch(callback);
        fixture::gesture_permitted=true;
        out=pad;program::mask(0,out);
        check(out.left_x==1234,"original callback cannot confirm pending output");
        const auto confirmation=fault==7?9195u:fault==12?9194u:9063u;
        if(fault==7 || fault==12) {
            // A late identical dispatch has no arrival clock. It cannot emit;
            // the next real input still expires against the original edge.
            publish(9130,201,2); // Keep State's independent producer lease alive.
            dispatch(origin);
        }
        publish(confirmation,201,2);
        program::observe(0,pad,confirmation,true);out=pad;program::mask(0,out);
        const bool admitted=fault<=2 || fault==12;
        check(out.left_x==(admitted?(side==8?-31783:31783):1234),
            "only exact delayed original callbacks preserve bounded shoulder confirmation");
        fixture::diagnostic_active=false;program::release("stick");
    }

#if defined(DINGOSDK_DEV_TOOLS)
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<6;++fault)for(unsigned side:{8u,9u}) {
        prepare();fixture::shoulder_diagnostics.clear();
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state) {
            skater_control::Sample value{true,state,2};
            fixture::observed=native.observe(at,{1,2,3,4,5},value,{true,1,6},false,1.f/static_cast<float>(hz));
            fixture::diagnostic_sample=value;fixture::diagnostic_clock=at;
        };
        publish(100,200);check(program::configure("stick",config(),100).empty(),"diagnostic fixture configures");
        fixture::diagnostic_active=true;
        input::PadOutput pad{};program::observe(0,pad,100,true);
        const auto edge=100+1000/hz;
        if(fault==2)publish(100,201);
        if(fault==4)publish(edge+1,200);
        fixture::diagnostic_clock=std::max<std::uint64_t>(edge,fixture::observed.sampled_at);
        if(fault==1 || fault==5)fixture::diagnostic_sample.state=201;
        if(fault==2)fixture::diagnostic_sample.state=200;
        if(fault==3)fixture::diagnostic_sample.state=0;
        if(fault==5){fixture::diagnostic_sample.crouch_mode=1;fixture::diagnostic_sample.words[1]=0x4000;fixture::diagnostic_sample.words[0]=0x40;}
        if(fault) {
            pad.buttons=0x4000;program::observe(0,pad,edge-2,true);
            pad.buttons=0;program::observe(0,pad,edge-1,true);
            check(fixture::shoulder_diagnostics.empty(),"nonshoulder press and release cannot consume shoulder diagnostic budget");
        }
        pad.buttons=1u<<side;program::observe(0,pad,edge,true);auto packet=pad;program::mask(0,packet);
        check(packet.left_x==(fault?0:(side==8?-31783:31783)),"diagnostics do not change original edge admission or output");
        check(fixture::shoulder_diagnostics.size()==unsigned(fault!=0),"only rejected configured shoulder edges log");
        if(fault) {
            const auto& line=fixture::shoulder_diagnostics.back();
            const auto expected=fault==4?8u:fault==5?480u:32u;
            check(line.find("mismatches="+std::to_string(expected)+" ")!=std::string::npos &&
                line.find("at="+std::to_string(edge)+" ")!=std::string::npos &&
                line.find("control="+std::to_string(side)+" ")!=std::string::npos && line.size()<1600 && line.back()=='.',
                "actual production formatter retains exact edge time and mismatch facts within one bounded line");
            // Future publication is now old enough to correlate; preserve another
            // rejected state comparison for the budget/repress portion only.
            if(fault==4)fixture::diagnostic_sample.state=201;
            for(unsigned i=1;i<=6;++i) {
                fixture::diagnostic_clock=edge+i*3;
                program::observe(0,pad,fixture::diagnostic_clock,true);
                check(fixture::shoulder_diagnostics.size()==std::min<unsigned>(i,4),"held repeated polls do not log");
                pad.buttons=0;program::observe(0,pad,fixture::diagnostic_clock,true);
                check(fixture::shoulder_diagnostics.size()==std::min<unsigned>(i,4),"release does not log");
                pad.buttons=1u<<side;++fixture::diagnostic_clock;program::observe(0,pad,fixture::diagnostic_clock,true);
            }
            check(fixture::shoulder_diagnostics.size()==4,"original shoulder diagnostic budget is four per activation");
            program::release("stick");fixture::diagnostic_active=false;
            check(program::configure("stick",config(),edge+30).empty(),"reacquisition resets diagnostic budget");
            fixture::diagnostic_active=true;fixture::diagnostic_clock=edge+30;
            pad.buttons=0;program::observe(0,pad,edge+30,true);
            pad.buttons=1u<<side;fixture::diagnostic_clock=edge+31;program::observe(0,pad,edge+31,true);
            check(fixture::shoulder_diagnostics.size()==5,"new activation can emit its first rejected edge");
        }
        fixture::diagnostic_active=false;
    }
#endif

#if defined(DINGOSDK_DEV_TOOLS)
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<13;++fault) {
        prepare();fixture::shoulder_diagnostics.clear();skater_control::State native;
        const auto saved_catalog=fixture::catalog;
        fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>(*saved_catalog);
        for(std::uint8_t id:{std::uint8_t{1},std::uint8_t{2}})
            fixture::catalog->prepared.emplace_back(id,false,skater_actions::NativeGestureContext::from_grind,
                std::vector<skater_actions::StickStep>{{0,0,-20000},{18,0,22000},{21,0,0},{56,0,0}});
        fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,-20000},{18,0,22000},{21,0,0},{56,0,0}});
        auto d=config();auto rail=d.rules.front();rail.action=program::Action::ollie;
        rail.pattern.required_tags=4;rail.pattern.steps[0].code=12;
        if(fault==3)rail.pattern.required_tags=2;
        if(fault==4)rail.action=program::Action::kickflip;
        if(fault==5)rail.pattern.steps[0].code=14;
        if(fault==6)rail.pattern.steps[0].edge=input::ControlEdge::release;
        if(fault!=2)d.rules.push_back(rail);
        skater_control::Sample value{true,(fault==7 || fault>=10)?100u:401u,0};
        fixture::observed=native.observe(1000,{1,2,3,4,5},value,{true,-1,6},false,1.f/static_cast<float>(hz));
        fixture::diagnostic_sample=value;fixture::diagnostic_clock=1000;
        const auto error=program::configure("stick",d,1000);
        if(fault==6) {
            check(!error.empty() && fixture::shoulder_diagnostics.empty(),"release-only rail launch remains invalid and cannot log");
            fixture::catalog=saved_catalog;continue;
        }
        check(error.empty(),"configured rail diagnostic fixture");
        fixture::diagnostic_active=true;input::PadOutput pad{};
        program::observe(0,pad,1000,true);
        if(fault!=1)fixture::diagnostic_sample.crouch_mode=2;
        if(fault==8 || fault==9)fixture::diagnostic_sample.state=402;
        if(fault==8)fixture::diagnostic_sample.crouch_mode=0;
        if(fault==10 || fault==11)fixture::diagnostic_sample.state=401;
        if(fault==11)fixture::diagnostic_sample.valid=false;
        if(fault==12)fixture::diagnostic_sample.state=399;
        const auto at=1000+1000/hz;fixture::diagnostic_clock=at;pad.buttons=0x1000;
        program::observe(0,pad,at,true);
        const bool logged=fault==0 || fault==8 || fault==9 || fault==10;
        check(fixture::shoulder_diagnostics.size()==unsigned(logged),"only configured rail pop with invalid action logs");
        if(logged) {
            const auto& line=fixture::shoulder_diagnostics.back();
            const auto mask=fault==0?64:fault==8?32:96;
            check(line.starts_with("ARCADE RAIL POP EDGE: control=12 ") &&
                line.find("mismatches="+std::to_string(mask)+" ")!=std::string::npos &&
                line.find(fault==10?"state=100 mode=0 ":"state=401 mode=0 ")!=std::string::npos &&
                line.find(fault==10?"rail=0 ":"rail=1 ")!=std::string::npos &&
                line.size()<1600 && line.back()=='.',"rail formatter retains actual same-lock mismatch operands");
            const auto original=program::press("stick",12,0,false,at);
            check(original && !original->origin.valid && program::status("stick")->requests==0,
                "rail diagnostic never qualifies or submits the invalid original edge");
            // Mix both configured families: the total budget remains four,
            // rather than four shoulder lines plus another four rail lines.
            for(unsigned i=1;i<=5;++i) {
                fixture::diagnostic_clock=at+i*3;program::observe(0,pad,at+i*3,true);
                check(fixture::shoulder_diagnostics.size()==std::min(i,4u),"held rail/shoulder packets cannot spend diagnostic budget");
                pad.buttons=0;program::observe(0,pad,at+i*3,true);
                check(fixture::shoulder_diagnostics.size()==std::min(i,4u),"rail/shoulder releases never log");
                pad.buttons=(i%2)?0x100:0x1000;fixture::diagnostic_clock=at+i*3+1;
                program::observe(0,pad,at+i*3+1,true);
            }
            check(fixture::shoulder_diagnostics.size()==4 &&
                fixture::shoulder_diagnostics[1].starts_with("ARCADE SHOULDER EDGE: control=8 ") &&
                fixture::shoulder_diagnostics[2].starts_with("ARCADE RAIL POP EDGE: control=12 "),
                "configured rail and shoulder edges share four unchanged-format diagnostic lines");
        }
        fixture::diagnostic_active=false;program::release("stick");fixture::catalog=saved_catalog;
    }
#endif

#if defined(DINGOSDK_DEV_TOOLS)
    prepare();fixture::shoulder_diagnostics.clear();
    auto unmapped=config();unmapped.air_sticks.clear();
    check(program::configure("stick",unmapped,100).empty(),"unmapped shoulder fixture configures");
    fixture::action_published=false;
    input::PadOutput unconfigured{};program::observe(0,unconfigured,100,true);
    unconfigured.buttons=256;program::observe(0,unconfigured,101,true);
    unconfigured.buttons=0;program::observe(0,unconfigured,102,true);
    unconfigured.buttons=512;program::observe(0,unconfigured,103,true);
    check(fixture::shoulder_diagnostics.empty(),"unconfigured LB and RB do not log");
    program::observe(0,unconfigured,104,false);
    check(fixture::shoulder_diagnostics.empty(),"lost input cannot invent an original diagnostic edge");
    fixture::action_published=true;
#endif
    // Original physics and live action publication do not arrive atomically.
    // Exercise the production recognizer/mask with both listener orderings;
    // only a previously admitted physical hold may survive the gap.
    for(unsigned hz:{30u,60u,120u})for(unsigned side:{8u,9u})
    for(bool prepared:{false,true})for(bool late_listener:{false,true})for(unsigned gaps:{1u,2u,3u}) {
        prepare();skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned phase,bool dispatch=true) {
            skater_control::Sample s{true,phase,0};s.words[1]=phase==100?0xc000u:0u;
            fixture::observed=native.observe(at,{1,2,3,4,5},s,{true,-1,6},false,1.f/static_cast<float>(hz));
            if(dispatch && fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/static_cast<float>(hz),false});
        };
        publish(100,prepared?100:201);
        check(program::configure("stick",config(),100).empty(),"publication-gap spin configures");
        input::PadOutput pad{};pad.left_x=321;pad.left_y=-123;
        program::observe(0,pad,100,true);
        pad.buttons=static_cast<std::uint16_t>((1u<<side)|(prepared?0x1000u:0u));
        publish(110,prepared?100:201);program::observe(0,pad,110,true);
        const auto original=program::press("stick",side,0,false,110);
        check(original && !program::press("stick",side,original->sequence,true,110),
            "spin owns one original shoulder before publication gap");
        std::uint64_t at=110;
        for(unsigned gap=0;gap<gaps;++gap) {
            at+=(1000u+hz-1)/hz;
            publish(at,prepared?100:201,!late_listener);
            fixture::action_published=false;program::observe(0,pad,at,true);
            auto out=pad;program::mask(0,out);
            check(out.left_x==pad.left_x && out.left_y==pad.left_y,
                "uncorrelated capture supplies no native spin or preparation output");
            check(!(out.buttons&(1u<<side)),"owned shoulder remains masked across publication gap");
            if(late_listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/static_cast<float>(hz),false});
            fixture::action_published=true;
        }
        at+=(1000u+hz-1)/hz;pad.buttons=static_cast<std::uint16_t>(1u<<side);
        publish(at,201,!late_listener);program::observe(0,pad,at,true);
        if(late_listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/static_cast<float>(hz),false});
        auto out=pad;program::mask(0,out);
        check(out.left_x==(side==8?-31783:31783) && !out.left_y,
            "same owned shoulder resumes spin when publication correlation returns");
        const auto after=program::press("stick",side,0,false,at);
        check(after && after->sequence==original->sequence && after->at==original->at &&
            !program::press("stick",side,after->sequence,true,at),
            "publication gap neither replays the edge nor renews its physical timestamp");
        program::release("stick");out=pad;
        check(!program::mask(0,out) && out==pad,"OFF restores stock input after recovered spin");
    }
    for(unsigned hz:{30u,60u,120u})for(unsigned side:{8u,9u})for(unsigned fault=0;fault<9;++fault) {
        prepare();skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned phase) {
            skater_control::Sample s{true,phase,0};s.words[1]=phase==100?0xc000u:0u;
            fixture::observed=native.observe(at,{1,2,3,4,5},s,{true,-1,6},false,1.f/static_cast<float>(hz));
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/static_cast<float>(hz),false});
        };
        publish(100,201);check(program::configure("stick",config(),100).empty(),"gap cancellation fixture configures");
        input::PadOutput pad{};pad.left_x=321;pad.left_y=-123;
        program::observe(0,pad,100,true);
        if(fault!=0)pad.buttons=static_cast<std::uint16_t>(1u<<side);
        publish(110,201);program::observe(0,pad,110,true);
        fixture::action_published=false;
        pad.buttons=static_cast<std::uint16_t>(1u<<side);
        if(fault==1) {pad.buttons=0;program::observe(0,pad,120,true);pad.buttons=static_cast<std::uint16_t>(1u<<side);}
        if(fault==2)publish(120,100);
        if(fault==3)++fixture::rider.entity;
        if(fault==7)publish(120,301);
        if(fault==8)program::release("stick");
        const auto gap_at=fault==6?262u:121u;
        program::observe(0,fault==5?std::optional<input::PadOutput>{}:pad,gap_at,fault!=4);
        auto out=pad;program::mask(0,out);
        check(out.left_x==321 && out.left_y==-123,"gap never supplies uncorrelated stick output");
        fixture::action_published=true;fixture::rider={1,2,3,4,5};
        publish(gap_at+1,201);program::observe(0,pad,gap_at+1,true);
        out=pad;program::mask(0,out);
        check(out.left_x==321 && out.left_y==-123,
            "new gap edge, release, landing, owner/focus/input loss, stale frame, rail or OFF cannot revive a held spin");
    }
    for(const char* profile:{"melon","nosegrab"}) {
        prepare();skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned phase) {
            skater_control::Sample s{true,phase,0};s.words[1]=phase==100?0xc000u:0u;
            fixture::observed=native.observe(at,{1,2,3,4,5},s,{true,-1,6},false,1.f/60);
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/60,false});
        };
        auto d=config();d.capture_buttons|=0x2000;d.capture_triggers=3;d.control_order.push_back(13);
        auto grab=d.rules[0];grab.action=program::Action::grab;grab.grab=profile;
        grab.pattern.steps[0].code=13;d.rules.push_back(grab);
        publish(100,100);check(program::configure("stick",d,100).empty(),"grab steering fixture configures");
        input::PadOutput pad{};pad.left_x=321;
        program::observe(0,pad,100,true);
        pad.buttons=0x2000;publish(110,201);program::observe(0,pad,110,true);
        check(skater_actions::grabs::holding,"native owned grab fixture is active");
        fixture::gesture_permitted=false;
        pad.buttons|=0x100;publish(120,201);program::observe(0,pad,120,true);
        auto out=pad;program::mask(0,out);
        const bool selector=std::string_view(profile)=="nosegrab";
        check(selector?(out.left_x==321 && out.right_y==-28000):(out.left_x==-31783 && out.left_y==0),
            "owned trigger-only grab permits spin while directional grab keeps its native selector");
    }
    for(unsigned conflict:{0x200u,0x20u}) {
        prepare();skater_control::State native;
        const auto publish=[&](std::uint64_t at) {
            skater_control::Sample s{true,201,0};
            fixture::observed=native.observe(at,{1,2,3,4,5},s,{true,-1,6},false,1.f/60);
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/60,false});
        };
        publish(100);check(program::configure("stick",config(),100).empty(),"conflict fixture configures");
        input::PadOutput pad{};pad.left_x=321;
        program::observe(0,pad,100,true);
        pad.buttons=static_cast<std::uint16_t>(0x100u|conflict);
        publish(110);program::observe(0,pad,110,true);
        pad.buttons=0x100;publish(120);program::observe(0,pad,120,true);
        auto out=pad;program::mask(0,out);
        check(out.left_x==321,"rejected original press cannot become a new command when a conflict clears");
        pad.buttons=0;publish(130);program::observe(0,pad,130,true);
        pad.buttons=0x100;publish(140);program::observe(0,pad,140,true);
        out=pad;program::mask(0,out);
        check(out.left_x==-31783,"a released and freshly pressed source qualifies after a conflict");
    }
    for(unsigned fault=0;fault<9;++fault) {
        prepare();auto d=config();
        if(fault==0)d.air_sticks.resize(9,d.air_sticks[0]);
        if(fault==1)d.air_sticks[0].control=3;
        if(fault==2)d.air_sticks[0].x=0;
        if(fault==3)d.air_sticks[0].preparation_ms=501;
        if(fault==4)d.air_sticks[0].prepare_control=8;
        if(fault==5)d.capture_buttons&=~0x100u;
        if(fault==6)d.air_sticks[1].control=8;
        if(fault==7)d.air_sticks[0].cancel_controls|=0x100u;
        if(fault==8)d.rules[0].pattern.steps[0].code=8;
        check(!program::configure("stick",d,100).empty(),"invalid or overlapping held-stick definition refuses");
    }
    for(unsigned fault=0;fault<6;++fault) {
        prepare();skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned phase) {
            skater_control::Sample s{true,phase,0};s.words[1]=phase==100?0xc000u:0u;
            fixture::observed=native.observe(at,{1,2,3,4,5},s,{true,-1,6},false,1.f/60);
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/60,false});
        };
        publish(100,100);check(program::configure("stick",config(),100).empty(),"cancellation fixture configures");
        input::PadOutput pad{};pad.left_x=321;
        program::observe(0,pad,100,true);
        pad.buttons=0x1100;publish(110,100);program::observe(0,pad,110,true);
        if(fault==0) {pad.buttons=0x100;publish(361,100);program::observe(0,pad,361,true);}
        if(fault==1) {fixture::action_published=false;program::observe(0,pad,120,true);fixture::action_published=true;}
        if(fault==2) {program::observe(0,pad,120,false);}
        if(fault==3) {program::observe(0,std::nullopt,120,true);}
        if(fault==4) {program::configure("stick",config(),120);program::observe(0,pad,120,true);}
        if(fault==5) {publish(120,301);program::observe(0,pad,120,true);}
        pad.buttons=0x100;publish(400,201);program::observe(0,pad,400,true);
        auto out=pad;program::mask(0,out);
        check(out.left_x==321,"expired preparation, publication/focus/input loss, replacement or invalid phase cannot replay a held source");
    }
    program::cancel_all();
}

dingosdk::control_program::PreparedMotionParameters prepared_parameters() {
        dingosdk::control_program::PreparedMotionParameters result;
        result.geometry.motion={{.6096f,.6096f,.1f},.20574f,.254f,.1f};
        result.geometry.anchor={.70104f,.70104f,.1f};result.geometry.minimum_clearance=.6096f;
        for(auto& ray:result.geometry.floor)ray={{0,.75f,0},{0,-5,0}};
        result.response={.34202015f,5.715f,5.08f,12.7f,.1f,.000254f,.00000254f};
        result.hold_ms=160;return result;
}
void rollout_evidence_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace rollout=program::landing_rollout;
    using Vec=std::array<float,3>;
    using History=std::vector<program::PhysicsStep>;
    const Vec downhill{0,.8f,-.6f};
    for(unsigned rate:{30u,60u,120u}) {
        const auto end=3+rate*4/5;
        History rows(end+1);
        for(std::size_t i=0;i<rows.size();++i) {
            auto& row=rows[i];auto& f=row.frame;auto& m=row.motion;
            f.owner={1,2,3,4,5};f.valid=true;f.owner_generation=3;f.physics_step=i+1;
            row.seconds=f.physics_seconds=1.f/static_cast<float>(rate);
            row.at=f.sampled_at=100+i*1000/rate;
            f.rail_family=i<2;f.airborne=i>=3 && i<end;f.airborne_episode=i>=3?1:0;
            f.air_departure=i==end?1:0;f.contacts=i==end?0xc000:0;
            f.state=i<2?401:i==2?701:i==end?100:201;f.mode=f.airborne?2:1;
            m.known=m.root_known=true;m.board_up={0,1,0};
            const float t=i<3?0.f:static_cast<float>(i-3)/static_cast<float>(rate);
            m.root_position={0,i==end?0.f:3.f+.17f*t-4.905f*t*t,-2*t};
            m.velocity=i<3?Vec{}:i==end?Vec{0,0,-3}:Vec{0,.17f-9.81f*t,-2};
        }
        auto& row=rows.back();auto& c=row.contacts;
        c.known=true;c.publication=7;c.sampled_at=row.at;c.state=c.state_after=100;
        c.seconds=row.seconds;c.count=1;
        auto& hit=c.contacts[0];hit.point=row.motion.root_position;hit.normal=downhill;hit.world_group=hit.shape_group=1;
        hit.categories_known=hit.static_body=hit.identity_valid=true;
        auto accepted=[&](const History& history){
            return rollout::plan(history,rows[3].frame,row.frame.physics_step,downhill,row.at);
        };
        const auto plan=accepted(rows);
        check(plan && std::abs(plan->target-.8f*std::sqrt(19.62f*3))<.001f,
            "confirmed low-speed coping launch can use a bounded fraction of actual drop");
        // AC92 bank3 and AC78 lip6: the release impulse arrived in
        // 404 / 402 before the first 200. Never use that impulse itself
        // to compute speed or extend the release through unowned frames.
        for(unsigned rail=400;rail<=405;++rail)for(int fault=0;fault<=14;++fault) {
            auto test=rows;
            test.insert(test.begin(),2,rows.front());test[4]=test[5];
            for(std::size_t i=0;i<test.size();++i) {
                auto& r=test[i];auto& f=r.frame;
                f.physics_step=i+1;f.sampled_at=r.at=100+1000*i/rate;
                if(i<4) {f.state=rail;f.rail_family=true;f.mode=i>=2?0:1;}
            }
            test.back().contacts.sampled_at=test.back().at;
            test[2].motion.velocity=rail==404?Vec{.10f,-.15f,1.06f}:Vec{0,1.11f,-.30f};
            test[2].frame.contacts=rail==404?0x4000:0;
            test[3].motion.velocity={.22f,4.68f,.24f};
            test[3].motion.root_position[1]+=.12f;
            test[4].frame.state=200;
            test[5].rail_flip=rail==402?11:2;
            test[5].motion.velocity={.04f,-2.44f,-.09f};
            switch(fault) {
            case 1:test[5].rail_flip=-1;break;
            case 2:test[0].motion.velocity[2]=.51f;break;
            case 3:test[1].motion.velocity[1]=.51f;break;
            case 4:test[2].motion.velocity[1]=-1;break;
            case 5:test[2].motion.velocity[0]=1.6f;break;
            case 6:test[3].motion.velocity[1]=8.1f;break;
            case 7:test[3].frame.owner.rig++;break;
            case 8:test[2].frame.state=405+(rail==405);break;
            case 9:test[3].frame.mode=1;break;
            case 10:test[1].frame.physics_step++;break;
            case 11:test[1].motion.root_position[0]+=1;break;
            case 12:test[0].motion.root_known=false;break;
            case 13:test[3].frame.contacts=0xc000;break;
            case 14:test[4].frame.state=201;break;
            }
            landing_pitch::Face face{{0,.54f,-1.45f},downhill,{1,2,3},{}};
            face.owner.value=7;
            check(rollout::stall_pitch(test,test[5].frame,face)==(fault==0),
                "early pitch requires a witnessed steady hold, ordered unload and initialized rail flip");
            const auto actual=rollout::plan(test,test[5].frame,test.back().frame.physics_step,downhill,test.back().at);
            check(bool(actual)==(fault==0) && (!actual || actual->target==plan->target),
                "only a supported release may recover speed, from the quiet height");
            if(!fault) {
                if(rail==404) {
                    // AC78 lip1 published two distinct rising samples after compression.
                    auto two=test;
                    two.insert(two.begin()+3,test[3]);
                    for(std::size_t i=3;i<two.size();++i) {
                        two[i].frame.physics_step=i+1;
                        two[i].frame.sampled_at=two[i].at=100+1000*i/rate;
                    }
                    two[3].motion.velocity={-.046f,3.44f,0};
                    check(rollout::stall_pitch(two,two[6].frame,face),"bounded two-step nose unload");
                    two[3].motion.velocity[1]=5;
                    check(!rollout::stall_pitch(two,two[6].frame,face),"a second impulse may not slow or reverse");
                }
                test[5].motion.velocity[0]=.46f;
                check(!rollout::stall_pitch(test,test[5].frame,face),"moving launch cannot request early pitch");
            }
        }
        for(unsigned fault=0;fault<18;++fault) {
            auto test=rows;
            switch(fault) {
            case 0: test[0].frame.rail_family=false;break;
            case 1: test[1].motion.root_position[1]=.2f;break;
            case 2: test[1].motion.velocity[2]=4;break;
            case 3: test[1].frame.state=406;break;
            case 4: test[2].frame.state=504;break;
            case 5: test[5].frame.owner.rig++;break;
            case 6: test[5].frame.airborne_episode++;break;
            case 7: test[5].frame.physics_step++;break;
            case 8: test[5].motion.known=false;break;
            case 9: test[5].motion.root_position[1]=12;break;
            case 10: test.back().contacts.contacts[0].normal={0,1,0};break;
            case 11: test.back().contacts.contacts[0].point[1]=3;break;
            case 12: test.back().contacts.contacts[0].bone=4;break;
            case 13: test.back().contacts.contacts[0].static_body=false;break;
            case 14: test.back().frame.contacts=0;break;
            case 15: test.back().contacts.state_after=300;break;
            case 16: test.back().motion.velocity={5,0,-1};break;
            case 17: test.back().motion.velocity={0,0,5};break;
            }
            check(!accepted(test),"invalid coping or descent witness cannot acquire a rollout");
        }
        program::AirMotionExecution execution{};
        execution.frame=row.frame;execution.rollout=*plan;
        execution.source={row.motion.root_position,row.motion.velocity,row.seconds,row.frame.physics_step};
        for(unsigned fault=0;fault<9;++fault) {
            auto trial=execution;std::array<Vec,32> bodies{};bodies[0]=execution.source.velocity;
            auto position=row.motion.root_position;
            switch(fault) {
            case 1: bodies[0][1]=2;break;
            case 2: bodies[0][2]=-4;break;
            case 3: bodies[1][0]=std::numeric_limits<float>::quiet_NaN();break;
            case 4: position[2]=1;break;
            case 5: trial.frame.airborne=true;break;
            case 6: trial.frame.contacts=0x8000;break;
            case 7: trial.frame.state=101;break;
            case 8: trial.frame.physics_step++;break;
            }
            check(rollout::stage(trial,position,bodies,2)==(fault==0),
                "rollout body staging yields to collisions, missing support and stale observations");
        }
    }
}
void include_grab(dingosdk::control_program::Definition& def) {
    def.capture_buttons=0x7000;def.control_order={13,14,16,17};
    auto& rule=def.rules[0];rule.action=dingosdk::control_program::Action::grab;
    rule.grab="melon";rule.cancel_controls=0x39030;rule.pattern.steps[0].code=13;
}
void evaluate_grab(std::uint64_t at) {
    namespace g=dingosdk::skater_actions::grabs;
    check(g::holding && g::selected,"the original B press dispatches the native grab");
    if(!g::selected)return; // check terminates the test on a failed selection
    const auto& req=g::last_request;
    g::evaluated={fixture::rider,req.generations,req.air_episode,req.input_sequence,at,g::selected->actor_index+1};
}
void grab_mode_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    namespace native=skater_actions::grabs;
    // AC162 scoreu320 / scoreu336. Input history preserves the two clock
    // relationships, not the live mismatch bits. Simulate those separately.
    for(unsigned hz:{30u,60u,120u})for(bool tied:{false,true})
    for(std::string_view fault:{"clean","direct","repeated","switch_stance","release","competing","trigger","other_direction","missing_poll",
             "landing","changed_stance","live_stance","other_air","stale_owner","substitution","bad_mode",
             "wrong_live","wheel","live_wheel","real_contact","missing_contact","reused_contact","wrong_state",
             "late","wrong_flip","busy","revoked","bad_generation","expired_rule","extra_step","no_takeoff",
             "input_conflict","unknown","actor_changed","missed_publication","old_selection","too_early","same_clock","past_clock","held_conflict","changed_grip","changed_hand","changed_trigger","missing_start","prior_mode","broken_history","delayed_poll","stale_transaction","non_air","prior_rail","wrong_start"}) {
        cp::cancel_all();fixture::reset_frame();fixture::rider={1,2,3,4,5};
        fixture::diagnostic_active=true;fixture::native_ready=fixture::gesture_permitted=native::ready=true;
        fixture::motion_available=fixture::publication_available=contact_fixture::ready=true;
        fixture::root_missing=fixture::root_nonfinite=fixture::motion_missing=fixture::motion_owner_changed=false;
        fixture::motion_state_mismatch=false;fixture::motion_state_override=fixture::publication_fault=0;
        fixture::motion_position={1,2,3};fixture::motion_velocity={1,4,1};
        skater_control::State observed;
        const auto dt=1.f/static_cast<float>(hz);
        const auto edge_at=1000u;
        const auto changed_at=tied?edge_at:edge_at+2;
        const auto first_at=edge_at-(hz==30?(tied?34u:38u):1000u/hz);
        const auto pre_at=first_at-(hz==30?(tied?34u:35u):1000u/hz);
        const auto next_at=edge_at+(hz==30?32u:1000u/hz);
        const auto publish=[&](unsigned at,unsigned state,unsigned mode,bool changed=false) {
            skater_control::Sample sample{true,state,mode};
            if(state==100)sample.words[1]=0x4000;
            if(fault=="switch_stance")sample.words[0]=0x20;
            if(changed && fault=="wheel")sample.words[1]=0x4000;
            if(changed && fault=="changed_stance")sample.words[0]=0x20;
            auto& f=fixture::observed;
            f=observed.observe(at,{1,2,3,4,5},sample,{true,changed && fault=="wrong_flip"?1:-1,6},false,dt);
            if(changed && fault=="wrong_start")++f.airborne_started_at;
            if(changed && fault=="non_air")f.airborne=false;
            if(changed && fault=="stale_owner")++f.owner_generation;
            if(changed && fault=="other_air")++f.airborne_episode;
            if(changed && fault=="old_selection")++f.selection_generation;
            if(changed && fault=="bad_generation")++f.contact_generation;
            if(changed && fault=="actor_changed")++f.action_generation;
            if(changed && fault=="substitution")++f.selection_object;
            fixture::diagnostic_clock=fixture::publication_at=at;
            fixture::diagnostic_sample=fixture::publication_value=sample;
            fixture::publication_available=!(changed && fault=="missed_publication");
            auto& contact=contact_fixture::value;contact={};
            contact.known=!(changed && fault=="missing_contact");
            contact.publication=f.physics_step-(changed && fault=="reused_contact"?1u:0u);
            contact.state=contact.state_after=state;contact.sampled_at=at;contact.seconds=dt;
            if(changed && fault=="stale_transaction")contact.sampled_at=first_at-1;
            if(at==pre_at && fault=="broken_history")contact.count=1;
            if(changed && fault=="real_contact")contact.count=1;
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},f,at,dt,false});
        };
        const auto takeoff=hz==30?edge_at-104u:pre_at-1000u/hz;
        const auto ground_at=takeoff-1000u/hz;
        publish(ground_at-5,100,1);
        auto def=definition();include_grab(def);
        def.capture_triggers=3;def.observe_motion=def.observe_contacts=true;
        def.rules.front().grab="basic_bs_grab";def.rules.front().direction=std::int16_t{0};
        def.rules.front().pattern.window_ms=fault=="expired_rule"?next_at-edge_at:300u;
        check(cp::configure("grab",def,ground_at-5).empty(),"mode import configures");
        input::PadOutput pad{};
        pad.left_y=pad.right_y=-1;
        cp::observe(0,pad,ground_at-5,true);
        if(fault!="missing_start")publish(ground_at,fault=="prior_rail"?403u:100u,1);
        publish(takeoff,fault=="direct"?201u:200u,fault=="prior_mode"?2u:1u);
        publish(pre_at,(fault=="direct" || fault=="repeated")?201u:200u,1);
        if(fault=="no_takeoff")publish(pre_at+1,504,1);
        publish(first_at,201,1);
        const auto before=native::requests;
        fixture::diagnostic_clock=edge_at;
        fixture::diagnostic_sample.crouch_mode=2;
        if(fault=="live_stance")fixture::diagnostic_sample.words[0]=0x20;
        if(fault=="live_wheel")fixture::diagnostic_sample.words[1]=0x4000;
        if(fault=="wrong_live")fixture::diagnostic_sample.state=200;
        if(fault=="unknown")fixture::diagnostic_sample.crouch_mode=0;
        if(fault=="busy")fixture::gesture_permitted=false;
        pad.buttons=fault=="input_conflict"?0xa000:0x2000;
        cp::observe(0,pad,edge_at,true);
        auto masked=pad;cp::mask(0,masked);
        const auto edge=cp::press("grab",13,0,false,edge_at);
        check(edge && edge->sequence && edge->at==edge_at && !edge->origin.valid &&
            native::requests==before && !masked.left_trigger && !masked.right_trigger,
            "mode gap grants no action on original press");
        if(!edge)return;
        if(fault=="too_early")cp::observe(0,pad,edge_at,true);
        fixture::gesture_permitted=fault!="revoked";
        publish(changed_at,fault=="landing"?100u:fault=="wrong_state"?200u:201u,fault=="bad_mode"?1u:2u,true);
        if(fault=="extra_step")publish(changed_at+1,201,2);
        if(fault=="release")pad.buttons=0;
        if(fault=="competing")pad.buttons|=0x8000;
        if(fault=="trigger")pad.right_trigger=255;
        if(fault=="other_direction")pad.left_y=31000;
        if(fault=="missing_poll")fixture::diagnostic_sample.crouch_mode=1;
        const auto when=fault=="late"?changed_at+151u:fault=="delayed_poll"?edge_at+100u:next_at;
        fixture::diagnostic_clock=fault=="past_clock"?edge_at+100u:when;
        if(fault=="changed_grip")pad.right_x=1100;
        if(fault=="changed_hand")pad.buttons=0x4000;
        if(fault=="changed_trigger")pad.left_trigger=10;
        if(fault=="held_conflict") {
            pad.buttons|=0x4000;
            cp::observe(0,pad,when-1,true);
            pad.buttons=0x2000;
        }
        cp::observe(0,pad,fault=="same_clock"?edge_at:when,true);
        masked=pad;cp::mask(0,masked);
        const bool allowed=fault=="clean" || fault=="direct" || fault=="repeated" || fault=="switch_stance";
        if((native::requests!=before)!=allowed)std::cerr<<"mode case "<<fault<<" hz="<<hz<<" tied="<<tied<<"\n";
        check(native::requests==before+unsigned(allowed),"only a confirmed mode-only original B can dispatch");
        if(allowed) {
            const auto& req=native::last_request;
            check(req.physical_pressed_at==edge_at && req.recognized_at==when && req.input_sequence==edge->sequence &&
                req.generations.contact==fixture::observed.contact_generation &&
                native::holding && (masked.left_trigger || masked.right_trigger),"original sequence and clock reach native hand");
            const auto latest=cp::press("grab",13,0,false,when);
            check(latest && !latest->origin.valid && latest->sequence==edge->sequence &&
                !cp::press("grab",13,edge->sequence,true,when),"mode witness never repairs a general-purpose claim");
        }
        fixture::gesture_permitted=true;
        fixture::diagnostic_clock=when+1;
        fixture::diagnostic_sample=fixture::publication_value;
        if(fault=="changed_hand")pad.buttons=0;
        if(pad.buttons)pad.buttons=0x2000;
        pad.left_y=0;pad.right_trigger=0;
        cp::observe(0,pad,when+1,true);
        check(native::requests==before+unsigned(allowed),"neither retries nor healed inputs grant a second chance");
        if(allowed) {
            const auto cursor=cp::steps("grab",std::nullopt,when+1);
            if(!cursor){check(false,"grab test reads history");return;}
            for(unsigned i=0;i<8;++i) {
                const auto at=when+(i+1)*1000u/hz;
                fixture::diagnostic_clock=at;
                cp::observe(0,pad,at,true);
                if(i==1)evaluate_grab(at);
                publish(at,201,2);
                check(native::requests==before+1,"held B across physical frames cannot dispatch twice");
            }
            const auto record=cp::steps("grab",cursor->cursor,fixture::diagnostic_clock);
            check(record && record->count==8 && !record->rows[0].air_grab_sequence &&
                record->rows[1].air_grab_sequence==edge->sequence,"only native evaluation publishes this exact B");
            const auto released=fixture::diagnostic_clock+1;
            fixture::diagnostic_clock=released;
            pad.buttons=0;cp::observe(0,pad,released,true);
            check(!native::holding,"release ends the native hold");
            ++fixture::diagnostic_clock;pad.buttons=0x2000;
            cp::observe(0,pad,released+1,true);
            check(native::requests==before+2 && native::last_request.input_sequence>edge->sequence,
                "a distinct second B still requests a new native grab");
        }
    }
    cp::cancel_all();fixture::diagnostic_active=fixture::publication_available=false;
    fixture::reset_frame();contact_fixture::value={};
}
void lip_wheel_cases() {
    using namespace dingosdk;
    namespace redirect=control_program::landing_redirect;
    using Vec=redirect::Vec;
    landing_pitch::Face face{{0,3.05f,0},{0,0,-1},{1,2,3},{},true};
    face.owner.value=8;
    const Vec pose{0,.035f,-std::sqrt(1-.035f*.035f)};
    std::array<surface_probe::Segment,3> tail{};
    for(unsigned i=0;i<3;++i) {
        const auto x=i==0?0.f:i==1?.30f:-.30f;
        tail[i]={{x,4.65f,-.12f},{x,3.17f,-.12f}};
    }
    check(redirect::corridor(face,tail),"horizontal static lip witness with terminal clearance");
    // AC229: every medium quarterpipe was refused, because its corridor was judged
    // before the request carried the guide. Build the request as the host does.
    for(const float leaned:{0.f,.1305f,.25f,.30f,.42f,.45f})for(const bool on:{false,true}) {
        auto wall=face;wall.normal={0,leaned,-std::sqrt(1-leaned*leaned)};
        control_program::AirMotionRequest made{};
        redirect::receive(made,wall,{on,.70f,.30f,.12f,6.5f},tail);
        check(made.face.lip && made.face.guide.on==on && made.face.normal==wall.normal &&
            made.redirect_clear==(leaned<(on?.43f:.12f)),"a guided request may take a leaning wall");
    }
    for(unsigned i=0;i<7;++i) {
        auto changed=face;auto rays=tail;
        switch(i) {
        case 0:changed.lip=false;break;
        case 1:changed.owner.value=0;break;
        case 2:changed.shape.world=0;break;
        case 3:changed.shape.index=UINT32_MAX;break;
        case 4:changed.normal[1]=-.011f;break;
        case 5:changed.normal={0,.12f,-std::sqrt(1-.12f*.12f)};break;
        case 6:rays[2].end[1]+=.20f;break;
        }
        check(!redirect::corridor(changed,rays),"an unverified wall or stale corridor cannot opt in");
    }
    for(float yaw:{0.f,.32f,1.57f,2.36f,3.14f,-1.57f})for(float incline:{-.009f,0.f,.049f,.119f})
    for(float above:{.301f,.55f,.90f,1.399f})for(float falling:{3.1f,6.f,9.f,11.9f}) {
        const float x=std::sin(yaw),z=-std::cos(yaw),h=std::sqrt(1-incline*incline);
        auto measured=face;measured.normal={x*h,incline,z*h};
        // Model a near-vertical board at the leading wheel, never a
        // retrieved gameplay receipt. Vary yaw, drop and late approach.
        const Vec up{-pose[2]*x,pose[1],-pose[2]*z};
        const float across=.041f+.0115f*above;
        const Vec p{x*across,3.05f+above,z*across},v{x*3.f-z*.08f,-falling,z*3.f+x*.08f};
        const auto delta=redirect::change(measured,p,v,up);
        check(delta && (*delta)[1]==0,"verified leading wheel can meet a high or low vertical drop");
        const Vec final{v[0]+(*delta)[0],v[1],v[2]+(*delta)[2]};
        const float target=x*final[0]+z*final[2];
        check(target<0 && target>=-.65f && std::abs(3.f-target)<=4.f &&
            std::abs(x*final[2]-z*final[0]-.08f)<1e-5f,
            "one bounded correction dissipates speed without lift or sideways change");
        const auto separation=[&](float remaining) {
            const float seconds=(std::sqrt(falling*falling+19.62f*(above-remaining))-falling)/9.81f;
            return h*(across+seconds*target)+incline*remaining;
        };
        check(separation(.10f)>.029f && std::abs(separation(0)-.029f)<1e-5f &&
            separation(-.09f)<.029f,"clear the upper edge and meet the face by the first wheel radius");
    }
    for(unsigned i=0;i<17;++i) {
        auto measured=face;
        Vec p{0,4.05f,-.06f},v{0,-6,-3},up=pose;
        switch(i) {
        case 0:p[2]=.08f;break; // Behind the lip.
        case 1:p[2]=0;break;
        case 2:p[2]=-.033f;break; // Already within the wheel guard.
        case 3:p[2]=-.18f;break;
        case 4:p[1]=3.34f;break;
        case 5:p[1]=4.46f;break;
        case 6:up={0,.5f,-std::sqrt(.75f)};break;
        case 7:v[2]=1;break;
        case 8:v[1]=1;break;
        case 9:v[1]=-2.99f;break;
        case 10:v[2]=-3.95f;break; // More than 4 m/s of change.
        case 11:v[0]=.55f;break;
        case 12:p[0]=.22f;v[0]=.38f;break;
        case 13:measured.lip=false;break;
        case 14:p[1]=3.36f;p[2]=-.12f;break; // Too late for a gentle return.
        case 15:p[1]=3.36f;up={0,.25f,-std::sqrt(.9375f)};break;
        case 16:measured.owner.value=0;break;
        }
        check(!redirect::change(measured,p,v,up),"no suction, stale owner, missed corridor or top strike");
    }
}
bool pitch_pair(std::uintptr_t rig,std::uintptr_t context,std::uint64_t now,
        dingosdk::control_program::PitchWriter writer,void* user) {
    namespace program=dingosdk::control_program;
    const auto prepare=[](const auto&,const auto&,void*)noexcept{return true;};
    return program::execute_landing_pitch(rig,context,now,program::PitchPass::prepare,prepare,nullptr) &&
        program::execute_landing_pitch(rig,context,now,program::PitchPass::drive,writer,user);
}
void landing_lane_cases() {
    namespace cp=dingosdk::control_program;
    namespace lane=cp::landing_lane;
    namespace rd=cp::landing_redirect;
    using Vec=rd::Vec;
    // Measured AC113 deck motion. Rotate this section to exercise every
    // horizontal quadrant and both directions of neutral drift.
    for(float yaw:{0.f,.63f,-.70f,1.57f,2.54f,3.14159f,-2.33f})
    for(float side:{1.f,-1.f})for(float hz:{30.f,60.f,120.f}) {
        const auto n=Vec{std::sin(yaw),0,-std::cos(yaw)};
        const auto vec=[&](float x,float y,float z){
            return Vec{n[0]*z-n[2]*x*side,y,n[2]*z+n[0]*x*side};
        };
        cp::AirMotionRequest r{};r.control=17;r.sequence=3;r.redirect_clear=true;
        r.face={{},vec(0,.02327659f,.999729f),{1,2,3},{},true};
        r.face.owner.value=77;r.velocity=vec(0,3.2f,3.395f);
        cp::AirMotionReceipt ticket{};
        ticket.sequence=r.sequence;ticket.at=100;
        ticket.state=cp::AirMotionReceipt::State::submitted;ticket.velocity=r.velocity;
        auto& f=ticket.frame;f.valid=f.airborne=f.flip_known=true;f.flip_id=-1;
        f.physics_step=4;f.owner={1,2,3,4,5};f.owner_generation=2;
        f.airborne_episode=3;f.air_departure=44;f.state=201;
        cp::PhysicsStep current{};current.frame=f;current.frame.physics_step=11;
        current.input.known=true;current.input.at=current.frame.sampled_at=current.at=222;
        current.seconds=1/hz;
        auto& m=current.motion;m.known=m.root_known=true;
        m.root_position=vec(-.057f,2.106f,-1.948f);
        m.board_position=vec(-.148f,1.925f,-2.086f);
        m.velocity=vec(-1.49f,-4.34f,3.57f);
        auto previous=current;previous.frame.physics_step--;
        previous.input.at=previous.at=previous.frame.sampled_at=222-unsigned(1000/hz);
        previous.motion.board_position=vec(-.148f+1.45f/hz,2.01f,-2.12f);
        previous.motion.velocity=vec(-1.15f,-1.77f,4.32f);
        const float correction=lane::trim(r,ticket,previous,current);
        check(std::abs(correction-side*.90f)<.0001f,"neutral, consecutive off-line drift");
        for(int fault=0;fault<23;++fault) {
            auto a=previous,b=current;auto command=r;auto launch=ticket;
            switch(fault){
            case 0:b.input.pad.left_x=8123;break;
            case 1:a.input.pad.right_x=8123;break;
            case 2:b.input.pad.buttons=1;break;
            case 3:b.input.known=false;break;
            case 4:a.input.at=0;break;
            case 5:a.motion.velocity=vec(1,0,3);break;
            case 6:a.motion.board_position=b.motion.board_position;break;
            case 7:b.frame.contacts=1;break;
            case 8:b.publication.support.count=1;break;
            case 9:b.air_grab=3;break;
            case 10:a.frame.airborne_episode++;break;
            case 11:b.frame.owner_generation++;break;
            case 12:b.frame.physics_step++;break;
            case 13:b.motion.root_position=vec(-.21f,2,-2);break;
            case 14:b.motion.root_position=vec(-.05f,1.3f,-2);break;
            case 15:command.face.stall=true;break;
            case 16:command.face.owner.value=0;break;
            case 17:command.redirect_clear=false;break;
            case 18:command.velocity=vec(.5f,3,3);break;
            case 19:launch.sequence++;break;
            case 20:b.frame.flip_id=1;break;
            case 21:a.contacts.count=1;break;
            case 22:b.motion.velocity[0]=NAN;break;
            }
            check(!lane::trim(command,launch,a,b),"no sideways correction without straight authorized drift");
        }
        for(int fault=0;fault<=12;++fault){
            cp::AirMotionExecution e{};e.request=r;e.frame=current.frame;e.redirect=true;
            e.source={m.root_position,m.velocity,1/hz,e.frame.physics_step};
            std::array<Vec,32> v{};v.fill(m.velocity);
            auto p=m.root_position;auto center=m.board_position;
            float amount=correction;
            switch(fault){
            case 1:e.frame.contacts=1;break;
            case 2:e.frame.rail_family=true;break;
            case 3:e.source.step--;break;
            case 4:v[0][0]+=.1f;break;
            case 5:p[2]+=.1f;break;
            case 6:v[2]=vec(0,-4,3);break;
            case 7:v[8]=vec(.1f,-4,3);break;
            case 8:v[31][1]=1001;break;
            case 9:amount=1.1f;break;
            case 10:amount=-correction;break;
            case 11:center=vec(.28f,2,-2);break;
            case 12:e.redirect_brake=true;break;
            }
            const auto original=v;
            const bool staged=lane::stage(e,p,center,v,v.size(),8,amount);
            check(staged==(fault==0),"live neutral drift revalidation");
            if(!staged){check(v==original,"lane refusal atomic");continue;}
            for(std::size_t i=0;i<v.size();++i){
                const auto delta=rd::subtract(v[i],original[i]);
                check(delta[1]==0 && std::abs(rd::along(delta,n))<.0001f &&
                    std::abs(rd::lateral(delta,n)-correction)<.0001f &&
                    std::abs(rd::lateral(v[i],n))<std::abs(rd::lateral(original[i],n)),
                    "lane trim cannot add lift or change cross-lip travel");
            }
        }
    }
}

void landing_continuation_cases() {
    using namespace dingosdk;
    namespace orient=game::orientation_target;
    using namespace landing_pitch;
    const auto valid=[](const Matrix& m){return orient::basis_valid(m);};
    const auto basis=[](float pitch) {
        const float c=std::cos(pitch),s=std::sin(pitch);
        return Matrix{-1,0,0,0,0,c,-s,0,0,-s,-c,0,0,0,0,1};
    };
    Face face{{146,3.05f,-102.28f},{0,.02327659f,-.999729f},{1,2,3},{},true};
    face.owner.value=7;
    // A wheel swung towards the rider while the skater travelled across
    // the wall. Both the horizontal and vertical directions are measured.
    const Vec wheel{146.07f,4.56f,-101.43f},velocity{-.1f,-3.3f,-.3f};
    const Vec hips{0,-4,-3},spin{7,0,0};
    check(!approaching(face,wheel,velocity,false) && swinging(face,wheel,velocity,hips,spin) &&
        !approaching(face,wheel,velocity,true),"swing is distinct from a new approach");
    check(!swinging(face,wheel,velocity,hips,{}) &&
        !swinging(face,wheel,velocity,{0,-4,3},spin) &&
        !swinging(face,wheel,velocity,{0,4,-3},spin) &&
        !swinging(face,wheel,{0,-4,.7f},hips,spin) &&
        !swinging(face,wheel,{.6f,-4,0},hips,spin) &&
        !swinging(face,{146.27f,4.05f,-102.35f},velocity,hips,spin) &&
        !swinging(face,{146,4.05f,-102.8f},velocity,hips,spin) &&
        !swinging(face,wheel,velocity,hips,{0,7,0}) &&
        !swinging(face,wheel,velocity,hips,{1,0,0}) &&
        !swinging(face,wheel,velocity,hips,{std::numeric_limits<float>::infinity(),0,0}),
        "a stationary, departing, unowned or implausible movement cannot explain the wheel");
    skater_control::Frame a{};
    a.valid=a.airborne=true;a.state=201;a.physics_step=89;a.sampled_at=1790;
    a.owner={1,2,3,4,5};a.owner_generation=13;a.airborne_episode=3;
    const auto actual=basis(.33f);
    PreviousDrive retained{a,12,face,actual};
    for(unsigned fault=0;fault<=14;++fault) {
        auto next=a;next.physics_step++;next.sampled_at+=33;
        auto observed=actual,measured=actual;
        auto destination=face;
        if(fault==1)++next.physics_step;
        if(fault==2)++next.owner_generation;
        if(fault==3)++next.airborne_episode;
        if(fault==4)++next.air_departure;
        if(fault==5)++next.owner.rig;
        if(fault==6)next.contacts=0x4000;
        if(fault==7)next.rail_family=true;
        if(fault==8)next.sampled_at+=150;
        if(fault==9)destination.shape.index++;
        if(fault==10)destination.owner.value++;
        if(fault==11)observed=basis(.329f);
        if(fault==12)measured=basis(.1f);
        if(fault==13)destination.point[0]+=.01f;
        check(retained.follows(next,fault==14?13:12,destination,observed,measured)==(fault==0),
            "the same input, native publication, step, rider, receiver and physical follow-through are required");
    }
    // Model the reluctant stock AIR target seen after several driven
    // steps. Its 52 degree rewind exceeds the residual angular budget.
    const auto world=basis(-.58f);
    const auto root=orient::compose_basis(basis(0),orient::inverse_basis(basis(0)));
    Targets supplied{},moved{};
    std::copy(root.begin(),root.end(),supplied.begin());
    std::copy(world.begin(),world.end(),supplied.begin()+16);
    const auto inverse=orient::inverse_basis(world);
    std::copy(inverse.begin(),inverse.end(),supplied.begin()+32);
    for(const float hz:{30.f,60.f,120.f}) {
        auto measured=actual;
        for(unsigned i=0;i<unsigned(hz*.25f);++i) {
            Publication receipt{};
            check(!prepare(face,wheel,hips,root,measured,supplied,1.f/hz,1.08f,.62f,valid,moved,receipt),
                "stale stock reference fails initial admission");
            check(prepare(face,wheel,hips,root,measured,supplied,1.f/hz,1.08f,.62f,valid,moved,receipt,&measured) &&
                orient::error(measured,receipt.reference)<=7.f/hz+.001f && receipt.reference[9]<=measured[9]+1e-5f,
                "verified prior drive keeps advancing within the physical budget");
            measured=receipt.reference;
        }
        check(measured[9]<-.998f,"drive continuity reaches the tangent through repeated stock preparation");
    }
    Publication receipt{};
    auto changed=basis(.1f);
    check(!prepare(face,wheel,hips,root,actual,supplied,1.f/30,1.08f,.62f,valid,moved,receipt,&changed),
        "a changed physical board cannot continue");
    supplied[32]+=.1f;
    check(!prepare(face,wheel,hips,root,actual,supplied,1.f/30,1.08f,.62f,valid,moved,receipt,&actual),
        "target coherence is mandatory on continuing drives");
}
void landing_drive_cases() {
    using namespace dingosdk;
    namespace orient=game::orientation_target;
    using namespace landing_pitch;
    const auto valid=[](const Matrix& m) {return orient::basis_valid(m);};
    const auto basis=[](float angle) {
        const float c=std::cos(angle),s=std::sin(angle);
        return Matrix{-1,0,0,7,0,c,s,8,0,s,-c,9,145,5,-102,1};
    };
    const auto root=orient::compose_basis(basis(.15f),orient::inverse_basis(basis(0)));
    auto actual=basis(1.49f);
    Face face{{145,3.1f,-102.3f},{0,0,-1},{1,2,3},{},true};
    face.owner.value=7;
    const Vec pos{145,4.7f,-101.9f},velocity{0,-4,-2};
    for(unsigned i=0;i<24;++i) {
        auto world=orient::compose_basis(orient::inverse_basis(root),actual);
        std::copy_n(actual.begin()+12,4,world.begin()+12);
        auto inverse=orient::inverse_basis(world);
        for(unsigned k=0;k<3;++k) {
            inverse[12+k]=0;
            for(unsigned j=0;j<3;++j)inverse[12+k]-=world[4*k+j]*world[12+j];
        }
        Targets supplied{},moved{};
        std::copy_n(actual.begin(),16,supplied.begin());
        std::copy_n(world.begin(),16,supplied.begin()+16);
        std::copy_n(inverse.begin(),16,supplied.begin()+32);
        Publication receipt{};
        check(prepare(face,pos,velocity,root,actual,supplied,1.f/30,1,.75f,valid,moved,receipt),
            "AIR201 prepares the bounded reference in the articulated frame");
        check(std::equal(supplied.begin(),supplied.begin()+16,moved.begin()) &&
            std::equal(world.begin()+12,world.end(),receipt.world.begin()+12) &&
            orient::error(actual,receipt.reference)<.75f,"leave local and root motion positions intact");
        auto expected=orient::compose_basis(root,receipt.world);
        for(unsigned k=0;k<3;++k) {
            expected[12+k]=receipt.world[12+k];
            for(unsigned j=0;j<3;++j)expected[12+k]+=root[12+j]*receipt.world[4*j+k];
        }
        auto prepared=actual;
        prepared[12]+=1.f;
        for(unsigned fault=0;fault<7;++fault) {
            auto observed=expected,published=expected,source=prepared;
            auto witness=receipt;
            if(fault==1)observed[12]+=.02f;
            if(fault==2)published[4]+=.1f;
            if(fault==3)source[12]+=.1f;
            if(fault==4)witness.world[5]+=.1f;
            if(fault==5)witness.reference[4]+=.1f;
            if(fault==6)observed[4]+=.1f;
            Matrix target{};
            check(board(witness,root,receipt.world,actual,prepared,observed,published,source,.75f,valid,target)==
                (fault==0),"board drive requires the exact matching reference, world and getter");
            if(!fault)check(orient::same_basis(target,expected) &&
                std::equal(prepared.begin()+12,prepared.end(),target.begin()+12),
                "drive routes the bounded board basis while retaining the native position");
        }
        auto bad=supplied;
        bad[32]+=.3f;
        check(!prepare(face,pos,velocity,root,actual,bad,1.f/30,1,.75f,valid,moved,receipt),
            "incoherent inverse never changes a target");
        actual=orient::rotation(orient::quaternion(expected));
        actual[12]=145;actual[13]=5;actual[14]=-102;
    }
    check(actual[9]<-.998f,"ideal physical following can approach vertical through the native target pair");
    // AIR201 carries its world target and inverse over to the following
    // preparation. Rebuilding that basis from the measured board on each
    // tick hides residual growth. Exercise the actual feedback loop here.
    for(float hz:{30.f,60.f,120.f})for(float sign:{1.f,-1.f})
        for(float seed:{0.f,2e-6f,4e-6f,1e-5f}) {
        auto measured=basis(1.48f);
        for(unsigned k:{0u,1u,2u,8u,9u,10u})measured[k]*=sign;
        auto carrier=orient::compose_basis(orient::inverse_basis(root),measured);
        for(unsigned k=0;k<3;++k)carrier[k]*=1.f+seed;
        std::copy_n(measured.begin()+12,4,carrier.begin()+12);
        auto inv=orient::inverse_basis(carrier);
        for(unsigned k=0;k<3;++k) {
            inv[12+k]=0;
            for(unsigned j=0;j<3;++j)inv[12+k]-=carrier[4*k+j]*carrier[12+j];
        }
        Targets live{};
        std::copy_n(measured.begin(),16,live.begin());
        std::copy_n(carrier.begin(),16,live.begin()+16);
        std::copy_n(inv.begin(),16,live.begin()+32);
        const Vec rising_pos{145.f,5.4f,-100.5f},rising_v{0.f,-1.f,-3.f};
        Matrix prior{};
        for(unsigned step=0;step<static_cast<unsigned>(hz);++step) {
            Targets changed{};
            Publication output{};
            check(prepare(face,rising_pos,rising_v,root,measured,live,1.f/hz,1.f,.74f,valid,
                changed,output,step?&prior:nullptr),"feedback never amplifies valid orientation roundoff");
            check(orient::basis_valid(output.world) && orient::basis_valid(output.reference) &&
                orient::error(measured,output.reference)<.74f &&
                std::equal(live.begin(),live.begin()+16,changed.begin()),
                "retained feedback observes the physical budget and leaves the local pose untouched");
            for(unsigned k:{3u,7u,11u,12u,13u,14u,15u})
                check(output.world[k]==carrier[k],"feedback preserves translation and opaque lanes");
            auto reference=orient::compose_basis(root,output.world);
            for(unsigned k=0;k<3;++k) {
                reference[12+k]=output.world[12+k];
                for(unsigned j=0;j<3;++j)reference[12+k]+=root[12+j]*output.world[4*j+k];
            }
            Matrix driven{};
            check(board(output,root,output.world,measured,measured,reference,reference,measured,
                .74f,valid,driven),"same-step drive consumes the exact published rotation");
            auto broken=live;
            broken[32]+=.2f;
            check(!prepare(face,rising_pos,rising_v,root,measured,broken,1.f/hz,1.f,.74f,valid,
                changed,output,step?&prior:nullptr),"canonicalization never repairs an invalid source inverse");
            prior=reference;
            measured=orient::rotation(orient::quaternion(driven));
            live=changed;
        }
        check(measured[9]*sign<-.998f,"feedback settles in either stance");
    }
    // Acquisition delayed four 30 Hz steps. A vertical-only horizon can
    // leave a fast board rotating when it passes the receiver. Drive an
    // actual world / inverse pair through the same two callbacks.
    for(float hz:{30.f,60.f,120.f})for(float speed:{2.84f,3.25f,3.80f})for(float sign:{1.f,-1.f}){
        const auto fixed_root=orient::rotation({0,0,0,1});
        auto measured=basis(1.58825f);
        for(unsigned k:{0u,1u,2u,8u,9u,10u})measured[k]*=sign;
        for(unsigned k=12;k<15;++k)measured[k]=0;
        auto inverse=orient::inverse_basis(measured);
        Targets live{};
        std::copy_n(measured.begin(),16,live.begin());
        std::copy_n(measured.begin(),16,live.begin()+16);
        std::copy_n(inverse.begin(),16,live.begin()+32);
        auto receiving=face;receiving.point={0,3.0484f,0};receiving.gravity=9.9258f;
        receiving.normal={0,.02327659f,-.999729f};
        Matrix prior{};
        bool started=false,settled=false;
        const float dt=1.f/hz;
        for(unsigned step=0;step<static_cast<unsigned>(hz);++step){
            const float t=dt*static_cast<float>(step);
            if(t<.13f)continue;
            if((t+dt)*speed>=2.414f || t+dt>.78f)break;
            const Vec point{0,5.11f+3.36f*t-.5f*receiving.gravity*t*t,2.38f-speed*t};
            const Vec moving{0,3.36f-receiving.gravity*t,-speed};
            Targets changed{};Publication output{};Matrix driven{};
            check(prepare(receiving,point,moving,fixed_root,measured,live,dt,1.09f,.74f,valid,
                changed,output,started?&prior:nullptr) &&
                board(output,fixed_root,output.world,measured,measured,output.reference,
                    output.reference,measured,.74f,valid,driven),
                "crossing retains the prepared and consumed reference in either stance");
            const float pitch=std::atan2(-driven[6],driven[5]);
            const float rate=(pitch-std::atan2(-measured[6],measured[5]))/dt;
            check(rate>-.001f && rate<7.001f,"the crossing horizon grants no faster pitch");
            settled=pitch>1.5158f && std::abs(rate)<.2f;
            prior=output.reference;live=changed;started=true;
            measured=orient::rotation(orient::quaternion(driven));
        }
        check(settled,"the front wheel reaches the lip with the deck already settled");
    }
    // Opaque fourth lanes are copied with the target but are never part of
    // its position or orientation. Preserve their exact payload on commit.
    for(unsigned fault=0;fault<3;++fault) {
        auto before=basis(.2f),after=basis(-.1f);
        before[3]=after[3]=std::numeric_limits<float>::quiet_NaN();
        before[7]=after[7]=0.f;
        auto live=before;
        unsigned stores{};
        if(fault==1)live[7]=-0.f;
        const auto result=landing_pitch::replace(before,after,
            [&](Matrix& value){value=live;return true;},
            [&](const Matrix& value){live=value;++stores;
                if(fault==2 && stores==1)live[7]=-0.f;
                return true;});
        check((fault==0 && result==Write::applied && stores==1) ||
            (fault==1 && result==Write::changed && !stores) ||
            (fault==2 && result==Write::restored && stores==2),
            "target comparison preserves opaque lanes and detects even a single changed sign bit");
    }
    for(unsigned fault=0;fault<4;++fault) {
        const auto before=basis(.2f),after=basis(-.1f);
        auto live=before;
        if(fault==1)live[1]+=.2f;
        unsigned stores{};
        const auto result=landing_pitch::replace(before,after,
            [&](Matrix& value){value=live;return true;},
            [&](const Matrix& value){live=value;++stores;
                if(fault==2 && stores==1)live[4]+=.1f;
                return fault!=3;});
        check((fault==0 && result==Write::applied && live==after && stores==1) ||
            (fault==1 && result==Write::changed && !stores) ||
            (fault==2 && result==Write::restored && stores==2 && live==before) ||
            (fault==3 && result==Write::restore_failed && stores==2),
            "each bounded target replacement compares, verifies and rolls back a partial copy");
    }
}
void drop_authority_cases(){
    using namespace dingosdk;
    namespace rd=control_program::landing_redirect;
    using Vec=rd::Vec;
    for(unsigned hz:{30,60,120})for(bool stall:{false,true})for(int fault=0;fault<=18;++fault){
        std::vector<control_program::PhysicsStep> rows(7);
        for(std::size_t i=0;i<rows.size();++i){
            auto& r=rows[i];auto& f=r.frame;auto& m=r.motion;
            f.valid=true;f.owner={1,2,3,4,5};f.owner_generation=1;f.physics_step=i+1;
            f.sampled_at=r.at=1000+i*1000/hz;
            r.seconds=f.physics_seconds=1.f/hz;
            f.airborne=i>=4;f.airborne_episode=i>=4?1:0;
            f.rail_family=i<4 && stall;
            f.state=i<4?(stall?404:100):i==4?200:201;f.mode=i>=4?2:0;
            f.flip_known=true;f.flip_id=-1;
            m.known=m.root_known=true;m.board_up={0,1,0};m.root_position={0,7.54f,.33f};
            if(stall && i==3)m.velocity={.1f,4.68f,.05f};
            if(stall && i>=5)r.rail_flip=2;
            if(!stall && i<4){
                f.contacts=0xc000;f.mode=1;
                auto& c=r.contacts;c.known=true;c.count=1;c.sampled_at=r.at;c.seconds=r.seconds;
                c.state=c.state_after=100;c.publication=i+1;
                auto& hit=c.contacts[0];hit.point=m.root_position;hit.normal={0,1,0};
                hit.identity_valid=hit.static_body=hit.categories_known=hit.owner_known=true;
                hit.world_group=hit.shape_group=1;hit.surface_revision=2;
            }
        }
        auto& source=rows[5];auto& current=rows[6];
        auto p=stall?Vec{0,8.39f,.33f}:Vec{0,8.95f,1.22f};
        auto applied=stall?Vec{0,1.8f,-.574f}:Vec{0,1.6f,-2.38f};
        source.motion.root_position=p;
        source.motion.velocity=stall?Vec{.04f,-2.44f,-.1f}:Vec{.04f,1.8f,-3.4f};
        control_program::AirMotionRequest request{};
        request.control=17;request.sequence=9;request.step=source.frame.physics_step;
        request.gravity=11.21f;request.redirect_clear=true;
        request.face={{0,7.40f,0},{0,0,-1},{1,2,3},{},true};request.face.owner.value=1;
        bool initialized=stall;
        switch(fault){
        case 1:initialized=!stall;break;
        case 2:request.face.lip=false;break;
        case 3:request.redirect_clear=false;break;
        case 4:request.control=16;break;
        case 5:request.step++;break;
        case 6:rows[3].frame.owner.rig++;break;
        case 7:rows[4].frame.physics_step++;break;
        case 8:source.contacts.known=true;source.contacts.count=1;break;
        case 9:current.frame.airborne_episode++;break;
        case 10:applied[2]*=-1;break;
        case 11:applied[1]=3.5f;break;
        case 12:p[0]+=.01f;break;
        case 13:request.face.owner.value=0;break;
        case 14:request.sequence=0;break;
        case 15:rows[2].contacts.contacts[0].static_body=false;rows[2].motion.velocity={3,0,0};break;
        case 16:rows[2].contacts.publication=4;rows[2].motion.velocity[1]=9;break;
        case 17:rows[2].contacts.contacts[0].surface_revision=3;rows[3].motion.velocity[1]=9;break;
        case 18:rows[3].contacts.contacts[0].normal={0,.3f,.954f};source.rail_flip=-1;break;
        }
        if(!stall && !fault){
            auto pop=rows;
            auto& lift=pop[3];auto& near=pop[2];
            for(auto k:{3,2,1}){
                auto& row=pop[k];row.frame.state=103;row.frame.flip_id=1;
                row.frame.selection_generation=7;row.frame.contacts=0x8000;
                row.contacts.state=row.contacts.state_after=103;
            }
            lift.contacts={};lift.motion.velocity[1]=4.29f;
            const auto valid=[&]{return rd::dropped(pop,current.frame,source.frame,request,p,applied,false)==rd::Drop::static_deck;};
            check(valid(),"one unloading 103 after two matching wheel publications");
            bool released=false;
            const auto pop_witness=[&]{
                return rd::dropped(pop,current.frame,source.frame,request,p,applied,false,&released);
            };
            check(pop_witness()==rd::Drop::static_deck && released,"two 103 contacts and one empty lift");
            // AC195: a late frame put 67 and 68 ms between the last wheel contact and the lift.
            for(const std::uint64_t gap:{68u,100u,101u}) {
                const auto kept=pop;
                const auto shift=gap-(pop[3].at-pop[2].at);
                for(unsigned k:{0u,1u,2u}){pop[k].at-=shift;pop[k].frame.sampled_at-=shift;pop[k].contacts.sampled_at-=shift;}
                check((pop_witness()==rd::Drop::static_deck && released)==(gap<=100),"late unloading frame");
                pop=kept;
            }
            // AC198 acid3: a cut-short Ollie at 0.2 m/s needs 1.01 m/s of rise and
            // 3.3 m/s of travel. Only a guided request may ask for that much.
            {
                auto& hop=pop[5].motion.velocity;const auto kept=hop;const auto asked=applied;
                hop={.04f,.2f,-2.4f};applied={0,1.0131f,-3.3009f};
                check(!valid(),"an unguided drop cannot gain energy");
                request.face.guide={true,.70f,.24f,.12f,6.5f};
                check(valid(),"a guided drop may restore a weak hop");
                applied[1]=3.05f;check(!valid(),"guided rise is capped against the hop");
                applied[1]=1;applied[2]=-12;check(valid(),"a guided drop may travel fast");applied[2]=-15.1f;check(!valid(),"guided travel is capped");
                applied={2,1,-3.3f};check(!valid(),"a guided drop still faces its lip");
                // AC227 acid2, both ways: 40, 35 and 25 degrees off the ramp's line.
                applied={0,1.0178f,-3.0357f};
                for(const float way:{1.f,-1.f}) {
                    for(const auto& slant:{std::array<float,3>{1.37f,1.02f,-1.63f},{1.36f,.9f,-1.9f},{1.14f,-.53f,-2.6f}}) {
                        hop={way*slant[0],slant[1],slant[2]};
                        check(valid(),"a guided drop may leave its deck at a slant");
                    }
                    hop={way*2.6f,1,-1.5f};check(!valid(),"a drop along the lip is not a drop onto it");
                }
                request.face.guide={};
                hop={1.37f,1.02f,-1.63f};check(!valid(),"an unguided drop still leaves straight");
                hop=kept;applied=asked;
            }
            // AC219: the ground left behind may be a roof well above the ramp.
            {
                const auto kept=pop;const auto face=request.face;
                for(const float roof:{.14f,1.1f,1.6f,2.5f,3.5f,4.3f}) {
                    request.face=face;request.face.point[1]=7.54f-roof;
                    check(valid()==(roof<1.2f),"an unguided drop stays near its deck");
                    request.face.guide={true,.70f,.30f,.12f,6.5f};
                    check(valid(),"a guided drop may leave a roof");
                }
                request.face=face;pop=kept;
            }
            pop[1].frame.selection_generation=6;
            check(pop_witness()==rd::Drop::static_deck && !released,"stale selector cannot grant release sweep");
            pop[1].frame.selection_generation=7;
            const auto original=lift.contacts;
            lift.contacts=near.contacts;lift.contacts.publication+=10;
            check(pop_witness()==rd::Drop::static_deck && !released,"wheel contact is not an unload");
            lift.contacts=original;
            near.frame.selection_generation=6;
            check(!valid(),"no bridging across changed Ollie selection");
            near.frame.selection_generation=7;
            lift.contacts.known=true;lift.contacts.count=1;
            check(!valid(),"an unqualified impact cannot count as unloaded");
            lift.contacts={};near.contacts={};
            check(!valid(),"a second gap cancels the flat takeoff");
        }
        const auto result=rd::dropped(rows,current.frame,source.frame,request,p,applied,initialized);
        check(result==(fault?rd::Drop::none:stall?rd::Drop::stationary:rd::Drop::static_deck),
            "drop needs its own current launch and release evidence");
    }
}
void landing_axle_cases() {
    // Reported 30 Hz wheel source, direct clearance in both directions.
    // Same-pose live rates are synthetic. The next observed pose was
    // displaced and its recorded velocity is a negative control.
    for(float sign:{1.f,-1.f})for(unsigned fault=0;fault<21;++fault) {
        namespace axle=dingosdk::control_program::landing_axle;
        dingosdk::control_program::AirMotionExecution e{};
        e.source={{0,4.2364f,-1.047f*sign},{.2884f,3.1956f,4.9633f*sign},1.f/30,7};
        e.frame.physics_step=7;e.released_ollie=true;
        auto& r=e.request;r.control=17;r.step=7;r.redirect_clear=true;r.gravity=9.81f;
        r.limits={0,.00001f,1.5f*r.gravity*e.source.seconds,.005f};r.velocity={0,1.5956f,2.79f*sign};
        r.face={{0,3.15f,0},{0,0,sign},{1,2,3},{},true};r.face.owner.value=7;
        auto pos=e.source.position;
        axle::Vec live{.1787f,2.8f,4.9667f*sign},out{};
        if(fault==1)e.released_ollie=false;
        if(fault==2)++e.frame.physics_step;
        if(fault==3)++r.step;
        if(fault==4)pos[1]+=.006f;
        if(fault==5)live[1]=1.5f;
        if(fault==6)live[2]+=sign;
        if(fault==7)r.velocity[1]+=.2f;
        if(fault==8)r.velocity[2]*=-1;
        if(fault==9)r.limits.elapsed=.02f;
        if(fault==10)r.limits.position=.05f;
        if(fault==11)r.limits.velocity+=.1f;
        if(fault==12)r.redirect_clear=false;
        if(fault==13)r.control=16;
        if(fault==14)r.face.lip=false;
        if(fault==15)live[1]=2.4393f; // Recorded successor, outside the release cap.
        if(fault==16)r.limits.velocity=1.5f; // Old planning reserve must not authorize drift.
        if(fault==17)r.gravity=13; // Outside the eligible loss window.
        if(fault==18){live=e.source.velocity;live[1]-=r.limits.velocity+.0001f;}
        if(fault==19){live=e.source.velocity;live[1]-=r.limits.velocity-.0001f;}
        if(fault==20)live=e.source.velocity;
        const bool ok=axle::direct_release(e,pos,live,out);
        check(ok==(!fault || fault==19 || fault==20),"immediate clearance requires the same pose, owner policy, step and speed envelope");
        if(ok)check(out==r.velocity && axle::covers(e,pos,out),"the writer preserves the checked derivative");
    }

    for(float hz:{30.f,40.f,60.f,120.f})for(int fault=0;fault<=7;++fault){
        namespace axle=dingosdk::control_program::landing_axle;
        dingosdk::control_program::AirMotionExecution e{};
        const float dt=1/hz;
        e.frame.physics_step=8;e.source.step=7;e.source.seconds=dt;e.released_ollie=true;
        e.source.velocity={.31f,3.19f,4.98f};
        auto& r=e.request;r.control=17;r.redirect_clear=true;r.gravity=9.81f;
        r.limits.velocity=1.5f*r.gravity*dt;r.limits.position=.05f;r.limits.elapsed=dt;
        r.face={{0,3.15f,0},{0,0,1},{1,2,3},{},true};r.face.owner.value=7;
        r.velocity={0,e.source.velocity[1]-r.limits.velocity,2.17f};
        axle::Vec live{.21f,3.19f-22.7f*dt,4.98f},out{};
        if(fault==1)e.released_ollie=false;
        if(fault==2)e.frame.physics_step++;
        if(fault==3)r.face.lip=false;
        if(fault==4)r.redirect_clear=false;
        if(fault==5)live[1]-=.5f;
        if(fault==6)live[0]=.8f;
        if(fault==7)r.limits.velocity+=.01f;
        const bool ok=axle::released(e,{0,4.30f,-.85f},live,out);
        check(ok==(!fault && hz<=40),"one-step release bound, unchanged at short intervals");
        if(ok)check(out[1]<=live[1] && out[1]==r.velocity[1]-r.gravity*dt,
            "no added lift or residual velocity drift");
    }
    for(float hz:{30.f,60.f,120.f})for(float sign:{-1.f,1.f}){
        namespace pitch=dingosdk::landing_pitch;
        namespace axle=dingosdk::control_program::landing_axle;
        dingosdk::control_program::AirMotionExecution request{};
        request.source.step=request.frame.physics_step=1;
        request.source.seconds=1/hz;
        request.source.velocity={.03f,2.4f,-1.53f*sign};
        auto& r=request.request;
        r.control=17;r.redirect_clear=true;r.gravity=10.86f;r.limits.velocity=.30f;
        r.face={{0,3.05f,0},{0,0,sign},{1,2,3},{},true};r.face.owner.value=7;
        const pitch::Vec pos{0,4.57f,-2.4f*sign},v{.03f,3.2f,3.55f*sign};
        const auto before=axle::early(request,pos,v);
        check(before[0]==v[0] && before[1]==v[1] && before[2]*sign<v[2]*sign &&
            std::abs(before[2]-v[2])<=.3f,"only same-step outbound excess is removed");
        request.frame.physics_step++;
        check(axle::early(request,pos,v)==v,"normal rebase retains the approved crossing");
        request.frame.physics_step--;r.face.lip=false;
        check(axle::early(request,pos,v)==v,"ordinary flight is unchanged");
        r.face.lip=true;request.source.velocity=v;
        check(axle::early(request,pos,v)==v,"never add energy to a slow approach");
    }
    namespace axle=dingosdk::control_program::landing_axle;
    using Vec=axle::Vec;
    for(int stance:{1,-1})for(float pitch:{79.f,88.f})for(int fault=0;fault<=10;++fault) {
        const float angle=pitch*.01745329252f;
        const auto s=std::sin(angle),c=std::cos(angle);
        const auto spin=pitch<88?2.5f:0.f;
        const auto delta=[&](int sign){return Vec{0,-s*.222f*sign-c*.058f,c*.222f*sign-s*.058f};};
        const auto r=delta(stance);
        axle::Sample x{{0,.96f-r[1],.07f-r[2]},{0,-stance*s,stance*c},{spin,0,0}};
        std::array<Vec,32> v{};
        v[8]={0,-5+spin*r[2],2.25f-spin*r[1]};
        for(unsigned i=0;i<4;++i) {
            const auto q=delta(i<2?stance:-stance);
            x.wheels[i]={(i%2)?.0875f:-.0875f,x.center[1]+q[1],x.center[2]+q[2]};
            v[i]={0,v[8][1]-spin*q[2],v[8][2]+spin*q[1]};
        }
        dingosdk::control_program::AirMotionExecution e{};
        e.request.control=17;e.request.redirect_clear=true;e.redirect=true;
        e.frame.valid=true;e.frame.airborne=true;e.frame.physics_step=1;e.frame.state=201;
        e.frame.flip_known=true;e.frame.flip_id=-1;
        e.request.face={{0,0,0},{0,0,1},{1,2,3},{},true};e.request.face.owner.value=1;
        e.request.gravity=e.request.face.gravity;
        e.source={x.wheels[0],v[0],1.f/30,1};
        if(fault==1)x.spin[0]=-2;
        if(fault==2)x.wheels[3]=x.wheels[2];
        if(fault==3)x.center[0]=std::numeric_limits<float>::quiet_NaN();
        if(fault==4)v[8][0]=1;
        if(fault==5)e.request.gravity=0;
        if(fault==6)e.request.face.owner.value=0;
        if(fault==7)e.redirect_spent=3;
        if(fault==8)v[3][2]+=1;
        if(fault==9)e.frame.contacts=1;
        if(fault==10)e.frame.rail_family=true;
        const auto saved=v;
        const bool accepted=axle::stage(e,x.wheels[0],{0,c,s},x,v,32,8);
        check(accepted==(!fault && (pitch==88 || stance>0)),"axle correction needs two intact trucks and time to turn");
        if(!accepted)check(v==saved,"a refused axle correction cannot mutate a staged body");
        else {
            const auto target=pitch<88?-2.8549f:stance==1?-2.4982f:-2.8479f;
            for(unsigned i=0;i<v.size();++i)check(std::abs(v[i][2]-saved[i][2]-target)<.001f &&
                v[i][0]==saved[i][0] && v[i][1]==saved[i][1],"the same bounded change reaches every body");
        }
    }
    dingosdk::control_program::AirMotionExecution e{};
    e.request.face={{0,3.05f,2.281f},{0,0,1},{1,2,3},{},true};e.request.face.owner.value=1;
    e.request.gravity=11.27f;e.request.velocity={0,3.2f,3.78f};e.source.position={0,4.57f,0};
    check(!axle::covers(e,e.source.position,{.54f,2.83f,3.78f}) &&
        axle::covers(e,e.source.position,{.29f,2.83f,3.78f}),"reject rebase leaving measured lanes before coping");
}
void lip_crossing_cases() {
    using namespace dingosdk;
    namespace redirect=control_program::landing_redirect;
    using Vec=redirect::Vec;
    landing_pitch::Face face{{0,0,0},{0,0,1},{1,2,3},{},true};
    face.owner.value=8;
    // At 30 Hz this short flight would otherwise pass the entire signed
    // return window in one step. Only positive motion is allowed on entry.
    const Vec up{0,.035f,std::sqrt(1-.035f*.035f)};
    for(float speed:{2.88f,3.32f,3.72f,3.93f})
    for(float fall:{4.f,6.5f,9.f,11.f})for(float height:{.85f,1.1f,1.39f})
    for(float rate:{30.f,60.f,120.f}) {
        const float dt=1/rate;
        unsigned natural{},corrected{};
        for(unsigned i=0;i<40;++i) {
            const float x=.034f-dt*speed*(i+.5f)/40;
            const Vec p{0,height,x},v{0,-fall,speed};
            const Vec raw{0,height-dt*(fall+4.905f*dt),x+speed*dt};
            const Vec down{0,-fall-9.81f*dt,speed};
            if(redirect::change(face,raw,down,up))++natural;
            const auto brake=redirect::brake(face,p,v,up,dt);
            if(!brake)continue;
            const float through=speed+(*brake)[2];
            const Vec next{0,raw[1],x+through*dt},moving{0,down[1],through};
            check(through>.75f && through<speed && next[1]>.34f && next[2]>=.034f &&
                (*brake)[0]==0 && (*brake)[1]==0 && landing_pitch::approaching(face,next,moving,false),
                "positive braking leaves a clear approach before and after the plane");
            const auto tuck=redirect::change(face,next,moving,up,speed-through+.002f);
            check(tuck && through+(*tuck)[2]<0 && (*brake)[2]+(*tuck)[2]>=-4,
                "both writes share the original 4 m/s turn budget");
            check(!redirect::change(face,next,moving,up,4-through),
                "unused speed cannot be borrowed twice");
            if(!redirect::change(face,raw,down,up))++corrected;
        }
        if(speed>3.7f && rate==30.f && height>1 && fall<9)
            check(natural+corrected>=30,"short launch remains eligible across sub-frame phases");
    }
    for(unsigned i=0;i<11;++i) {
        auto measured=face;Vec p{0,.91f,-.025f},v{0,-6,3.5f},board=up;
        switch(i) {
        case 0:p[2]=-.13f;break;
        case 1:p[1]=.53f;break;
        case 2:v[2]=-3;break;
        case 3:v[2]=4.1f;break;
        case 4:v[1]=-12;break;
        case 5:board={0,1,0};break;
        case 6:measured.owner.value=0;break;
        case 7:measured.lip=false;break;
        case 8:p[0]=.28f;break;
        case 9:p[2]=.061f;break;
        case 10:v[0]=.55f;break;
        }
        check(!redirect::brake(measured,p,v,board,1.f/30),"invalid contact path cannot brake");
    }
}
enum class LandingEdge { none,ground,after_redirect,before_redirect,late_policy,before_brake,
    unclaimed,expired,replaced,conflict,foreign_claim,lost_face,wrong_trigger,intervening };
void landing_redirect_cases(bool vertical,unsigned handoff=0,LandingEdge fresh=LandingEdge::none,bool nose=false) {
    using namespace dingosdk;
    namespace redirect=control_program::landing_redirect;
    namespace program=control_program;
    using Vec=redirect::Vec;
    using Face=landing_pitch::Face;
    Face face{{0,2.30f,-2.33f},{0,.20f,-std::sqrt(.96f)},{1,2,3},{}};face.owner.value=8;
    std::array<surface_probe::Segment,3> tail{};
    for(unsigned i=0;i<3;++i) {
        const auto x=i==0?0.f:i==1?.30f:-.30f;
        tail[i]={{x,3.9f,-2.45f},{x,2.42f,-2.45f}};
    }
    check(redirect::corridor(face,tail),"steep clearance tail: right is axis cross world up");
    for(unsigned i=0;i<3;++i) {
        auto wrong=tail;wrong[i].end[1]+=.25f;
        check(!redirect::corridor(face,wrong),"incomplete upper corridor does not qualify");
        wrong=tail;wrong[i].start[2]+=.06f;
        check(!redirect::corridor(face,wrong),"unrelated parabolic segment cannot opt in");
    }
    auto reversed=tail;std::swap(reversed[1],reversed[2]);
    check(!redirect::corridor(face,reversed),"reversed lane convention rejected");
    for(float yaw:{0.f,.4f,1.57f,2.36f,3.14f,-1.57f})for(float incline:{.1201f,.147f,.243f,.337f}) {
        auto ramp=face;
        const auto x=std::sin(yaw),z=-std::cos(yaw),h=std::sqrt(1-incline*incline);
        ramp.normal={x*h,incline,z*h};
        const Vec p{x*.06f,3.32f,-2.33f+z*.06f},v{x*3.12f,-6.f,z*3.12f};
        const auto delta=redirect::change(ramp,p,v,ramp.normal);
        check(delta && (*delta)[1]==0,"manual-independent measured wall dissipates only downhill speed");
        const float end=3.12f+(*delta)[0]*x+(*delta)[2]*z;
        check(end>.2f && end<3.12f && .06f+end*.90f/6.f<=.226f &&
            6*incline-h*end>=.19f,"bounded tangent retains incoming normal component");
    }
    const auto submit=+[](const program::AirMotionExecution& launch,Vec& result) noexcept {
        result=launch.request.velocity;return true;
    };
    static Vec staged{};
    const auto writer=+[](const program::AirMotionExecution& request,Vec& result) noexcept {
        ++air_writer_calls;
        std::array<Vec,32> bodies{};
        bodies[0]=request.source.velocity;bodies[1]={1,2,3};
        for(unsigned i=0;i<8;++i) {
            auto bad=request;auto position=bad.source.position;auto up=bad.request.face.normal;
            auto input=bodies;
            switch(i) {
            case 0:bad.frame.contacts=0x8000;break;
            case 1:bad.frame.airborne=false;break;
            case 2:bad.frame.rail_family=true;break;
            case 3:bad.source.step++;break;
            case 4:input[0][2]+=1;break;
            case 5:position[0]+=.4f;break;
            case 6:bad.request.redirect_clear=false;break;
            case 7:up={0,1,0};break;
            }
            check(!redirect::stage(bad,position,up,input,2),"redirect writer rechecks physical ownership");
        }
        check(redirect::stage(request,request.source.position,request.request.face.normal,bodies,2),
            "verified steep receiver stages a single trim");
        result=bodies[0];staged=result;
        check(result[0]==request.source.velocity[0] && result[1]==request.source.velocity[1] &&
            (request.redirect_brake?result[2]<-.75f:
             request.request.face.lip?(result[2]>0 && result[2]<=.65f):(result[2]<-.2f && result[2]>-1.3f)) &&
            bodies[1][0]==1 && bodies[1][1]==2 &&
            std::abs((bodies[1][2]-3)-(result[2]-request.source.velocity[2]))<.001f,
            "redirect preserves relative body motion, vertical and lateral speed");
        return air_writer_fault==0;
    };
    enum Fault {clean,refused,flat,wall,ordinary,rail,foreign,missing,other,same,backwards,
        not_pitched,uphill,wrong_lane,late,contact,turned,second,offboard,busy,expired,button,
        interrupted,steep_only,stale,grab,short_grab,unreleased,yaw_left,yaw_right,yaw_busy,yaw_other,yaw_tapped,yaw_cancel};
    if(vertical){face.normal={0,0,-1};face.lip=true;}
    for(auto fault:{clean,refused,flat,wall,ordinary,rail,foreign,missing,other,same,backwards,
            not_pitched,uphill,wrong_lane,late,contact,turned,second,offboard,busy,expired,button,
            interrupted,steep_only,stale,grab,short_grab,unreleased,yaw_left,yaw_right,yaw_busy,yaw_other,yaw_tapped,yaw_cancel}) {
        if(handoff && fault!=clean)continue;
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::motion_missing=fixture::publication_available=false;
        fixture::redirect_pose=true;fixture::redirect_up={0,1,0};
        air_writer_calls=0;air_writer_fault=fault==refused || handoff==11;
        auto& f=fixture::observed;
        f.state=100;f.mode=1;f.airborne=false;f.flip_id=-1;f.contacts=0xc000;f.airborne_episode=0;
        auto def=definition();def.capture_triggers=3;def.observe_contacts=def.observe_motion=true;
        const bool yaw=fault>=yaw_left;
        const bool with_grab=fault==grab || fault==short_grab || fault==unreleased || (yaw && fault!=yaw_right);
        if(with_grab)include_grab(def);
        if(fresh!=LandingEdge::none) {
            def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
            auto& rule=def.rules[0];
            rule.action=nose?program::Action::balance_front:program::Action::balance_rear;
            auto& pattern=rule.pattern;
            pattern.required_tags=2;pattern.count=2;pattern.opposed_axis=true;pattern.window_ms=450;pattern.inclusive_boundary=true;
            pattern.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
                input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
            if(nose)std::swap(pattern.steps[0],pattern.steps[1]);
            def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
            def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
        }
        check(program::configure("flight",def,100).empty(),"redirect program configures");
        input::PadOutput pad{};
        program::observe(0,pad,100,true);
        auto& c=contact_fixture::value;c={};
        for(unsigned i=0;i<2;++i) {
            c.known=true;c.publication=fault==same?1:i+1;c.state=c.state_after=100;
            c.seconds=1.f/30;c.count=1;c.sampled_at=110+i*33;
            auto& hit=c.contacts[0];
            hit.identity_valid=hit.categories_known=true;hit.static_body=fault!=foreign;
            hit.shape_group=hit.world_group=1;
            const float up=fault==ordinary?1.f:i==0 && fault!=steep_only?.4f:.14f;
            hit.normal={0,up,std::sqrt(1-up*up)*(fault==other?-1:1)};
            hit.point={0,2.f+.2f*i,0};fixture::redirect_position=hit.point;
            fixture::motion_velocity={0,6,-1};
            if(fault==rail)f.rail_family=true;
            fixture::step(c.sampled_at,30);
        }
        c={};f.rail_family=false;
        f.state=201;f.mode=2;f.contacts=0;f.airborne=true;f.airborne_episode=1;
        ++f.action_generation;++f.contact_generation;++f.mode_generation;
        fixture::redirect_position={0,4.65f,.11f};fixture::motion_velocity={0,2,1};
        fixture::step(176,30);
        pad.right_trigger=255;program::observe(0,pad,180,true);
        const auto edge=program::press("flight",17,0,false,180);
        check(edge && program::press("flight",17,edge->sequence,true,180)->claimed,"original redirect RT edge");
        const auto owner=*program::binding("flight",180);
        program::AirMotionRequest request{owner,17,edge->sequence,f.physics_step,216,{0,3,-3.3f},9.81f,
            {.05f,.00001f,.3f,.25f},0xf030};
        request.face=face;request.redirect_clear=fault!=missing;
        if(fault==yaw_cancel)request.cancel_controls|=0x100u;
        if(fault==flat)request.face.normal={0,1,0};
        if(fault==wall){request.face.normal={0,0,-1};request.face.lip=false;}
        check(program::queue_air_motion("flight",request,180).empty(),"normal velocity request unchanged");
        program::execute_air_motion(3,181,submit);
        pad.right_trigger=0;program::observe(0,pad,186,true);
        if(handoff>=12) {
            const auto saved=fixture::motion_position;
            const auto drive=[](const auto&,const auto&,void*)noexcept{return true;};
            const auto trim=+[](const program::AirMotionExecution& e,Vec& result) noexcept {
                ++air_writer_calls;
                check(e.redirect && !e.redirect_brake && std::abs(e.lane_delta-.9f)<.0001f,
                    "rising flight published a single neutral lane correction");
                result=e.source.velocity;result[0]+=e.lane_delta;
                return air_writer_fault==0;
            };
            air_writer_fault=handoff==15;
            for(unsigned i=0;i<3;++i){
                const auto now=209+33*i;
                fixture::redirect_position={-.005f-.04f*i,4.4f,-.30f-.1f*i};
                fixture::motion_position={-.09f-.04f*i,4.3f,-.25f-.1f*i};
                fixture::motion_velocity={-1.2f,-.25f,-3.2f};
                if(handoff==14 && i==1){
                    input::PadOutput turn{};turn.left_x=14500;
                    program::observe(0,turn,now-3,true);
                }
                program::observe(0,pad,now-1,true);
                fixture::step(now,30);
                if(handoff!=13)check(pitch_pair(5,4,now+1,drive,nullptr),"fresh native drive");
                program::execute_air_motion(3,now+2,trim);
                program::execute_air_motion(3,now+3,trim);
            }
            check(air_writer_calls==(handoff==12 || handoff==15?1u:0u),
                "trim cannot recur, retry a refused writer or override steering or pending pitch");
            fixture::motion_position=saved;fixture::redirect_pose=false;
            continue;
        }
        fixture::motion_velocity={0,1,-3.2f};fixture::step(209,30);
        if(fault==short_grab) {
            const auto drive=[](const auto&,const auto&,void*)noexcept{return true;};
            check(pitch_pair(5,4,210,drive,nullptr),"a verified drive precedes the quick grab");
            program::observe(0,input::PadOutput{0x2000},212,true);evaluate_grab(216);
            program::observe(0,pad,230,true);
            fixture::redirect_up=face.normal;
            fixture::redirect_position={0,3.3f,-2.39f};
            fixture::motion_velocity={0,-6,-3};
            fixture::step(242,30);
            program::execute_air_motion(3,243,writer);
            check(!air_writer_calls,"a quick B grab cannot borrow an earlier pitch for braking");
            check(pitch_pair(5,4,244,drive,nullptr),"a verified release accepts a new pitch");
            program::execute_air_motion(3,245,writer);
            check(air_writer_calls==1,"one brake after the matching post-grab drive");
            fixture::redirect_pose=false;
            continue;
        }
        if(with_grab) {
            program::observe(0,input::PadOutput{0x2000},212,true);evaluate_grab(216);
        }
        if(fault==interrupted)f.contacts=0x4000;
        fixture::step(242,30);f.contacts=0;
        if(yaw && fault!=yaw_tapped)pad.buttons=fault==yaw_right?0x0200:0x0100;
        if(fault!=unreleased)program::observe(0,pad,244,true);
        if(fault==contact)f.contacts=0x4000;
        if(fault==turned)++f.action_generation;
        if(fault==offboard)f.airborne=false;
        fixture::redirect_up=fault==not_pitched?Vec{0,1,0}:face.normal;
        fixture::redirect_position={fault==wrong_lane?.42f:0.f,fault==late?2.5f:3.3f,-2.39f};
        fixture::motion_velocity={0,fault==uphill?5.f:-6.f,fault==backwards?3.f:-3.f};
        if(handoff) {
            fixture::redirect_position={0,3.16f,-2.294f};
            fixture::motion_velocity={0,-6,-3.72f};
        }
        fixture::step(275,30);
        if(fault==busy)fixture::gesture_permitted=false;
        if(fault==button)program::observe(0,input::PadOutput{0x1000},276,true);
        if(fault==second)program::observe(0,input::PadOutput{0,0,255},276,true);
        const auto pitch=[](std::uint64_t at) {
            return pitch_pair(5,4,at,
                [](const auto&,const auto&,void*)noexcept{return true;},nullptr);
        };
        program::SupportTurnRequest next{};
        const auto reserve_landing=[&](unsigned at) {
            check(program::landing_pitch_armed(5),"the first RT still owns a live pitch before re-press");
            if(fresh==LandingEdge::intervening) {
                pad.right_trigger=255;program::observe(0,pad,at-2,true);
                pad.right_trigger=0;program::observe(0,pad,at-1,true);
            }
            const unsigned control=fresh==LandingEdge::wrong_trigger?16u:17u;
            if(control==17)pad.right_trigger=255;else pad.left_trigger=255;
            program::observe(0,pad,at,true);
            const auto original=program::press("flight",control,0,false,at);
            check(original && !original->claimed && original->sequence>edge->sequence,
                "landing requires one genuinely new trigger edge");
            next={control,original->sequence,at+(fresh==LandingEdge::expired?5u:430u),
                skater_control::RevertSide::frontside,true};
            if(fresh==LandingEdge::unclaimed || fresh==LandingEdge::late_policy)return;
            if(fresh==LandingEdge::foreign_claim) {
                check(program::press("flight",17,next.sequence,true,at)->claimed,"other policy takes RT");
                return;
            }
            check(program::support_turn("flight",next,at).empty(),"landing press can reserve during pitch");
            next.reserve=false;
            if(fresh==LandingEdge::replaced) {
                pad.right_trigger=0;program::observe(0,pad,at+1,true);
                pad.right_trigger=255;program::observe(0,pad,at+2,true);
            }
            if(fresh==LandingEdge::conflict){pad.buttons=0x1000;program::observe(0,pad,at+1,true);}
            if(fresh==LandingEdge::lost_face)fixture::redirect_up={0,1,0};
        };
        if(fresh==LandingEdge::before_brake)reserve_landing(276);
        const bool pitched=fault!=stale && pitch(277);
        if(handoff) {
            program::execute_air_motion(3,278,writer);
            program::execute_air_motion(3,279,writer);
            check(air_writer_calls==1 && staged[2]<-.75f,"positive brake attempted once on the original step");
            fixture::motion_velocity=staged;fixture::motion_velocity[1]-=9.81f/30;
            fixture::redirect_position[2]+=staged[2]/30;
            fixture::redirect_position[1]-=(6+4.905f/30)/30;
            if(handoff==2)fixture::redirect_position[0]+=.08f;
            if(handoff==3)fixture::motion_velocity[2]-=.6f;
            if(handoff==4)f.contacts=0x4000;
            if(handoff==5)++f.action_generation;
            if(handoff==6)fixture::redirect_up={0,1,0};
            if(handoff==7)fixture::step(290,30);
            if(handoff==8)program::observe(0,input::PadOutput{0x1000},304,true);
            if(handoff==9)fixture::redirect_position[2]=-2.30f;
            const bool refused_edge=fresh>=LandingEdge::unclaimed;
            if(refused_edge || fresh==LandingEdge::before_redirect || fresh==LandingEdge::late_policy)
                reserve_landing(300);
            fixture::step(308,30);
            program::execute_air_motion(3,309,writer);
            check(air_writer_calls==1,"post-brake pitch must be fresh");
            if(fresh==LandingEdge::late_policy) {
                check(!pitch(309),"an unclaimed replacement grants no pitch");
                check(program::support_turn("flight",next,309).empty(),"same-step claim still eligible");
                next.reserve=false;
            }
            if(handoff!=10)(void)pitch(310);
            program::execute_air_motion(3,311,writer);
            program::execute_air_motion(3,312,writer);
            check(air_writer_calls==(handoff==1 && !refused_edge?2u:1u),
                "only the exact same-flight landing reservation can preserve the measured redirect");
            if(fresh!=LandingEdge::none && !refused_edge) {
                if(fresh==LandingEdge::after_redirect)reserve_landing(320);
                f.state=100;f.mode=1;f.contacts=0xc000;f.airborne=false;
                ++f.air_departure;++f.action_generation;++f.mode_generation;++f.contact_generation;
                fixture::step(341,30);
                if(fresh==LandingEdge::ground)reserve_landing(342);
                check(!pitch(343) && !program::landing_pitch_armed(5),"previous AIR controller is retired");
                pad.left_y=nose?-20000:20000;program::observe(0,pad,352,true);
                fixture::step(374,30);
                pad.left_y=nose?20000:-20000;program::observe(0,pad,380,true);
                const auto match=program::status("flight");
                check(match && match->successor.parent==next.sequence && !match->balance.pending,
                    "one pair waits solely behind the fresh edge");
                check(program::support_turn("flight",next,389).empty(),"fresh edge starts supported Revert");
                const auto balance_sequence=match->successor.terminal;
                const auto applied=program::status("flight");
                check(applied && applied->balance.pending && applied->balance.recognized_at==380 &&
                    applied->balance.input_sequence==balance_sequence,"original gesture survives the Revert");
                pad.left_y=0;
                bool pressure=false;
                for(unsigned i=1;i<=30;++i){
                    const auto at=374+33*i;
                    if(i==1){f.state=101;++f.action_generation;}
                    if(i==16){f.state=100;f.contacts=nose?0x8000u:0x4000u;++f.action_generation;++f.contact_generation;}
                    fixture::step(at,30);
                    program::observe(0,pad,at,true);
                    check(program::hold("flight",program::Hold::balance,true,at,balance_sequence).empty(),
                        "hold uses one admitted direction pair");
                    auto packet=pad;program::mask(0,packet);
                    pressure|=packet.right_y==(nose?20000:-20000);
                }
                check(pressure && program::status("flight")->balance.supported,
                    "scripted return and one-truck support follow final controller pressure");
            }
            fixture::redirect_pose=false;
            continue;
        }
        if(yaw) {
            check(pitched==(fault!=yaw_cancel),"explicit request cancellation still overrides yaw");
            if(fault==yaw_tapped) {
                program::observe(0,input::PadOutput{0x0100},278,true);
                program::observe(0,input::PadOutput{},279,true);
            }
            if(fault==yaw_busy)fixture::gesture_permitted=false;
            if(fault==yaw_other)program::observe(0,input::PadOutput{0x1100},278,true);
            program::execute_air_motion(3,280,writer);
            check(!air_writer_calls,"held or transient yaw invalidates the previous pitch authorization");
            fixture::gesture_permitted=true;
            program::observe(0,input::PadOutput{},282,true);
            fixture::step(308,30);
            program::execute_air_motion(3,309,writer);
            check(!air_writer_calls,"neutral alone cannot reuse pitch from before yaw release");
            if(fault!=yaw_cancel && fault!=yaw_other)check(pitch(310),"pitch can refresh independently after yaw");
        }
        program::execute_air_motion(3,fault==expired?1700:yaw?311:278,writer);
        program::execute_air_motion(3,yaw?312:279,writer);
        const auto expected=fault==clean || fault==refused || fault==grab ||
            fault==yaw_left || fault==yaw_right || fault==yaw_tapped;
        if(air_writer_calls!=static_cast<unsigned>(expected))std::cerr<<"redirect case "<<fault<<" wrote "<<air_writer_calls<<"\n";
        check(air_writer_calls==static_cast<unsigned>(expected),"steep transfer only, no stale or repeated redirect");
        fixture::gesture_permitted=true;fixture::redirect_pose=false;
    }
    air_writer_fault=0;program::cancel_all();
}
void manual_approach_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace rollout=program::landing_rollout;
    using Vec=std::array<float,3>;
    const Vec normal{0,0,-1};
    for(unsigned hz:{30u,60u,120u})for(int direction:{-1,1}) {
        std::vector<program::PhysicsStep> rows(8);
        for(unsigned i=0;i<rows.size();++i) {
            auto& row=rows[i];auto& f=row.frame;auto& m=row.motion;
            f.owner={1,2,3,4,5};f.valid=true;f.owner_generation=3;f.physics_step=i+1;
            row.seconds=f.physics_seconds=1.f/static_cast<float>(hz);
            row.at=f.sampled_at=100+i*1000/hz;
            f.state=(i<2 || i>4)?100:201;f.mode=f.state==100?1:2;
            f.airborne=f.state==201;f.airborne_episode=i>=2?1:0;f.air_departure=i>4?1:0;
            f.contacts=f.airborne?0:0xc000;m.known=m.root_known=true;
            m.velocity={0,-4,-3};m.board_up={0,1,0};m.board_forward={0,-1,0};
            m.root_position={0,1,0};
            if(i<2) {
                f.contacts=direction<0?0x4000:0x8000;
                row.balance.direction=direction;row.balance.supported=true;row.balance.episode=7;
                row.balance.input_sequence=11;
                m.velocity={0,0,-8};m.board_forward=normal;
            } else if(i>4) {
                if(i==5) {m.board_up=normal;m.velocity={.12f,-6,.08f};}
                if(i==6) {m.board_up={0,.6f,-.8f};m.velocity={0,-4,-3};m.root_position[1]=.55f;}
                if(i==7) {m.velocity={0,0,-5};m.root_position[1]=0;}
                auto& c=row.contacts;c.known=true;c.publication=i;c.sampled_at=row.at;
                c.state=c.state_after=100;c.seconds=row.seconds;c.count=1;
                auto& hit=c.contacts[0];hit.point=m.root_position;hit.normal=m.board_up;
                hit.world_group=hit.shape_group=1;hit.surface_revision=44;
                hit.owner_known=hit.categories_known=hit.static_body=hit.identity_valid=true;
            }
        }
        for(unsigned fault=0;fault<12;++fault) {
            auto trial=rows;
            switch(fault) {
            case 1:trial[1].balance.episode++;break;
            case 2:trial[1].balance.input_sequence++;break;
            case 3:trial[1].balance.supported=false;break;
            case 4:trial[1].balance.direction=-direction;break;
            case 5:trial[1].balance.releasing=true;break;
            case 6:trial[5].motion.velocity[0]=.9f;break;
            case 7:trial[6].motion.velocity[2]=2;break;
            case 8:trial[1].frame.contacts=0xc000;break;
            case 9:trial[0].motion.velocity[2]=-9;break;
            case 10:trial[5].contacts.contacts[0].normal[1]=-.02f;break;
            case 11:trial[5].contacts.contacts[0].normal[1]=-.000002f;break;
            }
            const auto plan=rollout::plan(trial,trial[2].frame,trial[5].frame.physics_step,normal,trial.back().at);
            check(bool(plan)==(fault==0 || fault==11),"same-truck Manual speed evidence and low lateral wheel drift");
            if(plan)check(std::abs(plan->target-8.56f)<.001f,"use measured Manual speed within the same rollout cap");
        }
    }
}
void rollout_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace rollout=program::landing_rollout;
    using Vec=std::array<float,3>;
    using Result=program::AirMotionReceipt::State;
    check(rollout::down_face({.12f,-std::sqrt(.96f),-.16f},{.6f,0,-.8f}) &&
        !rollout::down_face({.16f,-std::sqrt(.96f),.12f},{.6f,0,-.8f}),
        "measure lateral board tilt relative to a diagonal lip");
    const Vec downhill{0,.8f,-.6f};
    const auto submit=+[](const program::AirMotionExecution& launch,Vec& result) noexcept {
        result=launch.request.velocity;return true;
    };
    const auto writer=+[](const program::AirMotionExecution& execution,Vec& result) noexcept {
        ++air_writer_calls;
        std::array<Vec,32> bodies{};
        bodies[0]=execution.source.velocity;bodies[1]={1,2,3};
        if(!rollout::stage(execution,execution.source.position,bodies,2))return false;
        result=bodies[0];
        check(result[0]==execution.source.velocity[0] && result[1]==execution.source.velocity[1] &&
            bodies[1][0]==1 && bodies[1][1]==2 && std::abs((bodies[1][2]-3)-(result[2]-execution.source.velocity[2]))<.001f,
            "rollout preserves vertical, lateral and relative body velocity");
        return air_writer_fault==0;
    };
    enum Fault {clean,missing_claim,foreign,binding,flight,contact,late,backwards,sideways,flat,
        wrong_slope,missing_slope,moving,changed,second,expired,refused,menu,neutral,follow,delayed,
        released,other,slower,stationary,excessive,interruption,other_flight,grabbed,
        vertical,lip_limit,lip_wrong,lip_missing,lip_inverted,lip_climb,lip_side,lip_revision,lip_moving,
        lip_repeat,lip_gap,lip_no_bend,lip_not_flat,lip_no_drop,lip_changed,lip_slow,
        lip_axis_pitch,lip_axis_lateral,lip_bad_axis};
    for(auto fault:{clean,missing_claim,foreign,binding,flight,contact,late,backwards,sideways,flat,
        wrong_slope,missing_slope,moving,changed,second,expired,refused,menu,neutral,follow,delayed,
        released,other,slower,stationary,excessive,interruption,other_flight,grabbed,
        vertical,lip_limit,lip_wrong,lip_missing,lip_inverted,lip_climb,lip_side,lip_revision,lip_moving,
        lip_repeat,lip_gap,lip_no_bend,lip_not_flat,lip_no_drop,lip_changed,lip_slow,
        lip_axis_pitch,lip_axis_lateral,lip_bad_axis}) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::motion_missing=fixture::publication_available=false;
        air_writer_calls=air_writer_fault=0;contact_fixture::value={};
        auto& f=fixture::observed;
        f.state=100;f.mode=1;f.airborne=false;f.flip_id=-1;f.contacts=0xc000;f.airborne_episode=0;
        auto def=definition();def.capture_triggers=3;def.observe_contacts=def.observe_motion=true;
        if(fault==grabbed)include_grab(def);
        check(program::configure("flight",def,100).empty(),"rollout program configures");
        input::PadOutput pad{};
        program::observe(0,pad,100,true);
        fixture::motion_velocity={0,0,fault==stationary?0.f:fault==excessive?-20.f:-9.34f};
        fixture::step(110,30);fixture::step(143,30);
        f.state=201;f.mode=2;f.contacts=0;f.airborne=true;f.airborne_episode=1;
        ++f.action_generation;++f.contact_generation;++f.mode_generation;
        fixture::motion_velocity={0,3,-3};fixture::step(176,30);
        pad.right_trigger=255;program::observe(0,pad,180,true);
        const auto edge=program::press("flight",17,0,false,180);
        check(edge && program::press("flight",17,edge->sequence,true,180)->claimed,"rollout original trigger");
        auto owner=*program::binding("flight",180);
        program::AirMotionRequest request{owner,17,edge->sequence,f.physics_step,216,{0,3,-3},9,
            {.05f,.00001f,.3f,.25f},0x2000};
        if(fault!=missing_claim) {
            check(program::queue_air_motion("flight",request,180).empty(),"rollout launch queues");
            program::execute_air_motion(3,181,submit);
            check(program::air_motion_receipt("flight")->state==Result::submitted,"rollout needs submitted flight");
        }
        pad.right_trigger=0;
        fixture::motion_velocity={0,-4,-3};
        if(fault==interruption){f.state=401;f.rail_family=true;}
        if(fault==grabbed) {
            program::observe(0,pad,182,true);
            program::observe(0,input::PadOutput{0x2000},184,true);
            evaluate_grab(208);
        }
        fixture::step(209,30);program::observe(0,pad,211,true);
        f.rail_family=false;
        if(fault==other_flight)++f.airborne_episode;
        f.state=201;fixture::step(242,30);
        f.state=100;f.mode=1;f.airborne=false;f.contacts=0xc000;
        ++f.action_generation;++f.contact_generation;++f.mode_generation;++f.air_departure;
        if(fault==flight)++f.air_departure;
        fixture::motion_velocity={.1f,-.8f,-5.6f};
        if(fault==backwards)fixture::motion_velocity[2]=5.6f;
        if(fault==sideways)fixture::motion_velocity[0]=9;
        auto& sample=contact_fixture::value;
        sample.known=fault!=missing_slope && fault!=delayed;sample.publication=7;
        sample.state=sample.state_after=100;sample.seconds=1.f/30;sample.count=1;sample.sampled_at=275;
        auto& hit=sample.contacts[0];
        hit.identity_valid=hit.categories_known=true;hit.static_body=fault!=moving;
        hit.shape_group=hit.world_group=1;hit.point={44,55,66};
        hit.normal=fault==flat?Vec{0,1,0}:fault==wrong_slope?Vec{0,.8f,.6f}:downhill;
        const bool steep=fault>=vertical;
        const Vec lip_normal=fault==lip_limit?Vec{0,.12f,-std::sqrt(1-.12f*.12f)}:Vec{0,0,-1};
        if(steep) {
            fixture::redirect_pose=true;fixture::redirect_position=hit.point;
            fixture::redirect_up=lip_normal;
            fixture::rollout_forward=Vec{0,lip_normal[2],-lip_normal[1]};
            if(fault==lip_limit)fixture::rollout_forward=Vec{0,-lip_normal[2],lip_normal[1]};
            if(fault==lip_slow)fixture::rollout_forward=Vec{-.089f,-std::sqrt(1-.089f*.089f),0};
            if(fault==lip_axis_pitch) {
                fixture::redirect_up={0,.28f,-.96f};
                fixture::rollout_forward=Vec{0,.96f,.28f};
            }
            if(fault==lip_axis_lateral)fixture::rollout_forward=Vec{.09f,-std::sqrt(1-.09f*.09f),0};
            if(fault==lip_bad_axis)fixture::rollout_forward=Vec{0,1.4f,0};
            fixture::motion_velocity={0,-5,0};
            hit.normal=lip_normal;hit.owner_known=true;hit.surface_revision=42;
            if(fault==lip_wrong)hit.normal=downhill;
            if(fault==lip_missing)hit.surface_revision=0;
            if(fault==lip_inverted)fixture::redirect_up={0,-.8f,-.6f};
            if(fault==lip_climb)fixture::motion_velocity[1]=5;
            if(fault==lip_side)fixture::motion_velocity[0]=2;
        }
        fixture::step(275,30);program::observe(0,pad,276,true);
        const auto landing=f.physics_step;
        if(fault==binding)++owner.session;
        const auto queued=program::queue_rollout(fault==foreign?"other":"flight",owner,edge->sequence,
            fault==contact?landing-1:landing,steep?lip_normal:downhill,fault==late?482:277);
        if(steep) {
            fixture::redirect_pose=false;
            fixture::rollout_forward.reset();
            const bool admitted=fault!=lip_wrong && fault!=lip_missing && fault!=lip_inverted && fault!=lip_climb &&
                fault!=lip_side && fault!=lip_axis_pitch && fault!=lip_axis_lateral && fault!=lip_bad_axis;
            check(queued.empty()==admitted,"only a matching current static lip catch can pend");
            if(!admitted)continue;
            program::execute_air_motion(3,279,writer);
            check(!air_writer_calls,"a vertical landing alone never applies velocity");
            fixture::redirect_pose=true;
            for(unsigned j=1;j<=12;++j) {
                const auto tick=275+33*j;
                const float y=static_cast<float>(j)/12;
                const float z=std::sqrt(1-y*y);
                const float speed=fault==lip_slow?2.1f:5.f;
                fixture::motion_velocity={0,-speed*z,-speed*y};
                fixture::redirect_up={0,y,-z};
                auto& p=fixture::redirect_position;
                if(fault!=lip_no_drop)p[1]+=fixture::motion_velocity[1]/30;
                p[2]+=fixture::motion_velocity[2]/30;
                hit.point=p;hit.normal=fixture::redirect_up;
                if(fault==lip_no_bend && j<12)hit.normal=lip_normal;
                if(fault==lip_not_flat && j==12)hit.normal=downhill;
                if(fault==lip_revision && j==4)++hit.surface_revision;
                hit.static_body=fault!=lip_moving || j!=4;
                if(fault==lip_changed && j==4)++f.airborne_episode;
                sample.known=fault!=lip_gap || j!=4;
                sample.sampled_at=tick;
                if(fault!=lip_repeat || j!=4)++sample.publication;
                fixture::step(tick,30);program::observe(0,pad,tick+1,true);
                program::execute_air_motion(3,tick+2,writer);
                if(j<12)check(!air_writer_calls,"no addition anywhere on the curve");
            }
            fixture::redirect_pose=false;
            const bool applied=fault==vertical || fault==lip_limit || fault==lip_slow;
            auto final_receipt=program::air_motion_receipt("flight");
            check(air_writer_calls==unsigned(applied) && final_receipt &&
                (final_receipt->state==Result::submitted)==applied,"require uninterrupted static wheel arc to flat");
            if(applied)check(std::abs(final_receipt->velocity[2]+(fault==lip_slow?3.99f:9.5f))<.01f,
                "vertical exit preserves the existing per-speed restoration cap");
            program::execute_air_motion(3,1200,writer);
            check(air_writer_calls==unsigned(applied),"no late or duplicate lip impulse");
            continue;
        }
        const bool accepted=fault!=foreign && fault!=missing_claim && fault!=binding &&
            fault!=flight && fault!=contact && fault!=late && fault!=backwards && fault!=sideways &&
            fault!=stationary && fault!=interruption && fault!=other_flight;
        check(queued.empty()==accepted,"rollout submission requires the exact flight and approach");
        if(!accepted)continue;
        check(!program::queue_rollout("flight",owner,edge->sequence,landing,downhill,278).empty(),
            "no second request on a pending landing");
        program::execute_air_motion(3,279,writer);
        check(!air_writer_calls,"no addition while descending");
        fixture::motion_velocity={.1f,.05f,fault==slower?-10.f:-5.6f};
        if(fault==changed)f.state=101;
        if(fault==second)f.contacts=0x4000;
        if(fault==other)++f.airborne_episode;
        if(fault==refused)air_writer_fault=1;
        if(fault==delayed)sample.known=true;
        sample.sampled_at=308;++sample.publication;
        fixture::step(308,30);program::observe(0,pad,309,true);
        if(fault==menu)program::tick(310,false);
        if(fault==neutral)program::observe(0,std::nullopt,310,true);
        if(fault==follow)program::execute_air_motion(99,310,writer);
        if(fault==released)program::cancel_air_motion("flight",310);
        program::execute_air_motion(3,fault==expired?510:311,writer);
        auto receipt=program::air_motion_receipt("flight");
        const bool success=fault==clean || fault==follow || fault==delayed || fault==excessive || fault==grabbed;
        check(bool(receipt && receipt->state==Result::submitted)==success,"single supported rollout only");
        if(success)check(std::abs(receipt->velocity[2]+(fault==excessive?10.6f:9.99f))<.01f,
            "restore measured approach plus a small capped pump");
        program::execute_air_motion(3,313,writer);
        check(air_writer_calls==unsigned(success || fault==refused),"one attempt even after writer refusal");
        check(!program::queue_rollout("flight",owner,edge->sequence,landing,downhill,314).empty(),
            "the same flight cannot buy another rollout");
    }
    program::cancel_all();contact_fixture::value={};air_writer_fault=0;
}
void upper_transition_pitch_cases() {
    using namespace dingosdk;
    using namespace game::orientation_target;
    // Upper transition (normal Y .147) and post-grab state derived
    // from captures. Ideal target following tests the request only.
    const auto face_at=[](float up) {
        landing_pitch::Face face{{0,2.303f,0},{0,up,-std::sqrt(1-up*up)},{1,2,3},{}};
        face.owner.value=7;
        return face;
    };
    const auto steep=face_at(.147f);
    for(const float hz:{30.f,60.f,120.f})for(const float sign:{1.f,-1.f}) {
        const auto basis=[&](float angle) {
            const float c=std::cos(angle),s=std::sin(angle);
            return Matrix{-sign,0,0,7,0,c,s,8,0,s*sign,-c*sign,9,13,14,15,1};
        };
        {
            auto drop=face_at(.78f);
            const auto flat=basis(0);
            const landing_pitch::Vec p{0,5.80f,1.45f},v{0,.73f,-2.32f};
            Matrix result{};
            check(!landing_pitch::propose(drop,p,v,flat,flat,1/hz,.75f,result),
                "ordinary flight still requires descent before pitching");
            drop.stall=true;
            check(landing_pitch::propose(drop,p,v,flat,flat,1/hz,.75f,result) &&
                result[6]<0 && result[10]*sign<0 && error(flat,result)<=2.5/hz+.00002,
                "post-flip drop tips downhill before recapture, both stances");
            check(!landing_pitch::propose(drop,p,{0,.73f,2.32f},flat,flat,1/hz,.75f,result) &&
                !landing_pitch::propose(drop,p,{0,2.1f,-2.32f},flat,flat,1/hz,.75f,result) &&
                !landing_pitch::propose(drop,{.3f,p[1],p[2]},v,flat,flat,1/hz,.75f,result),
                "no backwards, high, or sideways pull");
            drop.owner={};
            check(!landing_pitch::propose(drop,p,v,flat,flat,1/hz,.75f,result),
                "no pitch without the measured static receiver");
        }
        auto reference=basis(.72f);
        // A falling front wheel with .34 s until it reaches lip height.
        for(unsigned k=0;k<unsigned(hz/3);++k) {
            const float t=float(k)/hz;
            const landing_pitch::Vec p{.04f,4.51f-3.2f*t-2.4f*t*t,.72f-3*t},v{0,-3.2f-4.8f*t,-3};
            auto supplied=reference;
            supplied[12]=21;supplied[13]=22;supplied[14]=23;
            Matrix result{};
            check(landing_pitch::propose(steep,p,v,reference,supplied,1/hz,.75f,result) &&
                basis_valid(result) && error(reference,result)<=7.f/hz+.00002f &&
                result[9]*sign<=reference[9]*sign+.00001f && result[10]*sign<0,
                "steep pitch follows the face within angular and per-step limits");
            check(result[3]==7 && result[7]==8 && result[11]==9 &&
                result[12]==21 && result[13]==22 && result[14]==23 && result[15]==1,
                "steep pitch never replaces native translation or auxiliary lanes");
            reference=result;
        }
        check(reference[9]*sign<-.94f,"request exceeds 70 degrees down by lip height");
        const landing_pitch::Vec p{.04f,2.f,-.3f},v{0,-6.f,-.4f};
        Matrix result{};
        check(landing_pitch::propose(steep,p,v,reference,reference,1/hz,.75f,result) &&
            result[9]*sign<-.94f,"the trailing truck retains a close, steep tangent");
        check(!landing_pitch::propose(steep,p,{0,-6,.4f},reference,reference,1/hz,.75f,result) &&
            !landing_pitch::propose(steep,{.4f,2,-.3f},v,reference,reference,1/hz,.75f,result) &&
            !landing_pitch::propose(steep,{.04f,1.8f,-.3f},v,reference,reference,1/hz,.75f,result) &&
            !landing_pitch::propose(steep,p,v,reference,basis(0),1/hz,.75f,result),
            "no request for wrong direction, lateral drift, stale face or exceeded native budget");
        const Matrix sideways{0,0,1,0,0,1,0,0,-1,0,0,0,0,0,0,1};
        check(!landing_pitch::propose(steep,p,v,sideways,sideways,1/hz,.75f,result) &&
            landing_pitch::propose(steep,p,v,reference,reference,1/hz,.75f,result),
            "yaw can defer an eligible request without rotating a sideways board");
    }
    check(landing_pitch::approaching(face_at(.12f),{0,4,1},{0,2,-4},true) &&
        !landing_pitch::approaching(face_at(.119f),{0,4,1},{0,2,-4},true) &&
        !landing_pitch::approaching(face_at(.049f),{0,4,1},{0,2,-4},true),
        "admit a measured upper transition, never a nearly vertical wall");
}
void lip_sweep_cases() {
    using namespace dingosdk;
    using landing_pitch::Vec;
    using landing_pitch::PitchSweep;
    using game::orientation_target::Matrix;
    {
        // AC124 short, sequence 11. Step 4920 has two distinct velocity
        // reads on the same callback pair. Step 4921 is a third read.
        // The commanded basis was not logged, so test both its prospective
        // proposal and the next observed pose without conflating the two.
        constexpr float dt=1.f/30;
        landing_pitch::Face receiver{{146.2687f,3.0484f,-102.2836f},
            {0,.02327659f,-.999729f},{1,2,3},{},true};
        receiver.owner.value=3;
        receiver.gravity=10.6018f;
        const Vec start{146.37538f,4.6615396f,-99.98330f};
        const Vec prepared{-.04254597f,2.207723f,-3.0247521f};
        const Vec driven{-.66421515f,-2.1215918f,2.009125f};
        const Matrix measured{
            -.999945f,-.00268557f,-.01014397f,0,-.01013969f,-.00160343f,.99994737f,0,
            -.00270170f,.99999517f,.00157607f,0,0,0,0,1};
        const Vec nextPosition{146.35431f,4.5698676f,-99.965935f};
        const Vec nextVelocity{-.63205957f,-2.9111931f,.53988034f};
        const Matrix observed{
            -.99993789f,-.00053344f,-.01114067f,0,-.01097268f,.22614855f,.97403103f,0,
            .00199986f,.97409266f,-.22614044f,0,0,0,0,1};
        Matrix proposed{};
        check(landing_pitch::approaching(receiver,start,prepared,false) &&
            landing_pitch::propose(receiver,start,prepared,measured,measured,dt,1.0821081f,proposed),
            "4920 preparation has a viable rising approach");
        const PitchSweep sweep{start,prepared,measured,proposed};
        const Vec control{prepared[0],-1.f,-.1f};
        check(!landing_pitch::approaching(receiver,start,control,false) &&
            sweep.paired(receiver,start,control,measured,dt),
            "a bounded swing still qualifies from the same preparation");
        check(!landing_pitch::approaching(receiver,start,driven,false) &&
            !sweep.paired(receiver,start,driven,measured,dt) &&
            !landing_pitch::swinging(receiver,start,driven,prepared,{-7,0,0}),
            "4920 reversal exceeds both sweep and hip guards even with favorable carrier evidence");
        Vec untouched{1,2,3};
        check(!landing_pitch::approaching(receiver,nextPosition,nextVelocity,false) &&
            !sweep.next(receiver,nextPosition,nextVelocity,observed,dt,untouched) &&
            untouched==Vec{1,2,3},
            "4921 cannot recover a refused drive by substituting the next wheel sample");
        auto foreign=receiver;foreign.owner.value=0;
        check(!sweep.paired(foreign,start,control,measured,dt) &&
            !sweep.paired(receiver,nextPosition,control,measured,dt) &&
            !sweep.paired(receiver,start,control,observed,dt),
            "a matched velocity alone cannot authorize an unowned or stale sweep");
    }
    struct Entry {Vec p,v;float vertical,forward;};
    // Consecutive 833 wheel samples from two rising RT launches. The
    // following step's velocity also exercises a changed velocity at
    // fixed pose in the paired callback (not recorded in 833).
    const Entry first[]{
        {{145.5037f,5.5227f,-100.1605f},{-.5350f,1.6508f,-3.9386f},.0865f,.9960f},
        {{145.4859f,5.4644f,-100.3029f},{-.5353f,-1.8813f,-4.2635f},.2526f,.9673f},
        {{145.4647f,5.3396f,-100.4128f},{-.6358f,-3.9130f,-3.2494f},.4695f,.8826f},
        {{145.4424f,5.2188f,-100.4767f},{-.6686f,-3.7766f,-1.8480f},.6609f,.7501f},
        {{145.4198f,5.1152f,-100.4852f},{-.6792f,-3.2439f,-.1707f},.8165f,.5770f}};
    const Entry second[]{
        {{146.0998f,5.6535f,-100.1727f},{-.4260f,1.8441f,-3.6301f},.0826f,.9964f},
        {{146.0856f,5.6134f,-100.3037f},{-.4260f,-1.3273f,-3.9230f},.2369f,.9713f},
        {{146.0681f,5.4952f,-100.4058f},{-.5256f,-3.7165f,-3.0183f},.4551f,.8901f},
        {{146.0495f,5.3797f,-100.4615f},{-.5577f,-3.6183f,-1.6023f},.6486f,.7608f}};
    for(const float sign:{1.f,-1.f}) {
        const auto basis=[&](float angle){
            const float c=std::cos(angle),s=std::sin(angle);
            return Matrix{-sign,0,0,0,0,c,s,0,0,s*sign,-c*sign,0,0,0,0,1};
        };
        landing_pitch::Face lip{{145.4424f,3.0484f,-102.2812f},{0,.02327659f,-.999729f},{1,2,3},{},true};
        lip.owner.value=3;
        const auto replay=[&](const auto& record){
            constexpr float dt=1.f/30;
            Vec carrier=record[0].v;
            for(std::size_t i=1;i<std::size(record);++i){
                const auto& last=record[i-1];
                const auto& curr=record[i];
                const auto prior=basis(std::atan2(last.forward,last.vertical));
                const auto now=basis(std::atan2(curr.forward,curr.vertical));
                const PitchSweep step{last.p,carrier,prior,now};
                check(step.paired(lip,last.p,curr.v,prior,dt) &&
                      step.next(lip,curr.p,curr.v,now,dt,carrier),
                      "two phase sweep retains a physically measured pitch response");
                if(i+1==std::size(record)) {
                    Matrix result{};
                    check(!landing_pitch::approaching(lip,curr.p,curr.v,false) &&
                         landing_pitch::propose(lip,curr.p,carrier,now,now,dt,.7f,result),
                         "measured terminal wheel swing previously lost a preparation");
                }
                auto wrong=lip;wrong.owner.value=0;
                auto stationary=step;stationary.commanded=prior;
                auto drift=curr.p;drift[0]+=.06f;
                auto yaw=curr.v;yaw[0]=1.1f;
                auto reverse=curr.v;reverse[2]=4.f;
                Vec untouched{1,2,3};
                check(!step.paired(lip,curr.p,curr.v,prior,dt) &&
                      !step.paired(lip,last.p,curr.v,now,dt) &&
                      !step.next(lip,drift,curr.v,now,dt,untouched) &&
                      !step.next(lip,curr.p,yaw,now,dt,untouched) &&
                      !step.next(wrong,curr.p,curr.v,now,dt,untouched) &&
                      !step.paired(lip,last.p,reverse,prior,dt) &&
                      !stationary.paired(lip,last.p,curr.v,prior,dt) &&
                      !stationary.next(lip,curr.p,curr.v,now,dt,untouched) &&
                      untouched==Vec{1,2,3},"no stale, stationary, drifting or unobserved continuation");
            }
        };
        replay(first);
        lip.point[0]=146.04f;
        replay(second);
        // Flat pop toward a receiver facing the other direction. Rotate
        // through a nearly stationary leading wheel at three cadences.
        for(const float hz:{30.f,60.f,120.f}) {
            lip.point={0,3.15f,0};lip.normal={0,0,1};
            const float dt=1.f/hz;
            const Matrix before=basis(.3f),after=basis(.3f+5.f*dt);
            const Vec p{0,4.25f,-.8f},v{0,-2,2.7f},wheel{0,-3,-.15f};
            const Vec q{0,p[1]+wheel[1]*dt,p[2]+wheel[2]*dt};
            const PitchSweep motion{p,v,before,after};
            Vec observed{};
            Matrix target{};
            check(!landing_pitch::approaching(lip,q,wheel,false) &&
                motion.paired(lip,p,wheel,before,dt) && motion.next(lip,q,wheel,after,dt,observed) &&
                landing_pitch::propose(lip,q,observed,after,after,dt,.75f,target),
                "static-deck pitch sweep remains in the checked upper corridor");
            auto stall=lip;stall.stall=true;
            auto lower=lip;lower.lip=false;
            const PitchSweep fall{p,v,after,before};
            check(!motion.paired(stall,p,wheel,before,dt) && !motion.paired(lower,p,wheel,before,dt) &&
                !motion.paired(lip,p,wheel,before,.1f) && !motion.paired(lip,p,wheel,before,0) &&
                !motion.paired(lip,p,{0,-3,-1.6f},before,dt) && !fall.paired(lip,p,wheel,after,dt) &&
                !motion.next(lip,{0,3.2f,0},wheel,after,dt,observed),
                "pitch-only authority excludes stalls, ordinary faces, reversals and bad clocks");
        }
    }
}
void lip_pitch_cases() {
    using namespace dingosdk;
    using namespace game::orientation_target;
    const auto measured=[](float up) {
        landing_pitch::Face face{{0,3.1f,0},{0,up,-std::sqrt(1-up*up)},{1,2,3},{},true};
        face.owner.value=7;
        return face;
    };
    for(const float sign:{1.f,-1.f})for(const float hz:{30.f,60.f,120.f}) {
        const auto basis=[&](float angle) {
            const float c=std::cos(angle),s=std::sin(angle);
            return Matrix{-sign,0,0,7,0,c,s,8,0,s*sign,-c*sign,9,13,14,15,1};
        };
        // AC108 near-wall attitudes include both sides of vertical.
        for(float tilt:{88.25f,89.49f,90.72f,90.82f,92.29f}) {
            auto physical=basis(tilt*.01745329252f);
            const auto lip=measured(0);
            Matrix desired{};
            const landing_pitch::Vec p{0,4.8f,2.22f},v{0,1.6f,-3.6f};
            for(unsigned k=0;k<unsigned(hz*.6f);++k) {
                const float t=float(k)/hz;
                check(landing_pitch::propose(lip,{0,p[1]+1.6f*t-4.905f*t*t,p[2]-3.6f*t},
                    {0,1.6f-9.81f*t,-3.6f},physical,physical,1/hz,.65f,desired) &&
                    error(physical,desired)<=7.f/hz+.00002f && sign*desired[0]<-.999f &&
                    (physical[5]>.12f || physical[6]<0 || desired[5]>physical[5]),
                    "near-vertical launch unwinds up through level preserving stance");
                physical=desired;
            }
            check(sign*physical[9]<-.90f,"measured initial tilt can reach downhill attitude");
            check(!landing_pitch::propose(lip,p,v,basis(1.7f),basis(1.7f),1/hz,.65f,desired) &&
                  !landing_pitch::propose(lip,{0,3.7f,-.10f},{0,-4,-3.3f},basis(1.6f),basis(1.6f),1/hz,.65f,desired),
                "no late or inverted recovery");
        }
        // The crossing correction is gated by the real board angle at
        // height, before the wheels reach the wall. Model a solver that
        // consumes only a fraction of each request, including after a grab.
        for(const float speed:{3.1f,3.45f,3.78f}) {
            const auto lip=measured(0);
            auto actual=basis(1.32f);
            const float step=1/hz;
            const float rise=2.4f;
            float height=0;
            for(unsigned i=0;i<unsigned(hz);++i) {
                const float t=float(i)*step;
                height=2.07f+rise*t-4.905f*t*t;
                const landing_pitch::Vec p{.02f,3.1f+height,speed*(.78f-t)},v{0,rise-9.81f*t,-speed};
                if(height<1.15f)break;
                Matrix desired{},measured_step{};
                check(landing_pitch::propose(lip,p,v,actual,actual,step,.75f,desired) &&
                    interpolate(actual,desired,.70,measured_step),"partial response keeps a valid target");
                actual=measured_step;
            }
            check(height>.82f && actual[5]<.25f && actual[9]*sign<-.96f,
                "physical response reaches the braking angle before the wheel crosses");
        }
        for(float up:{-.009f,0.f,.049f,.119f}) {
            const auto lip=measured(up);
            check(landing_pitch::approaching(lip,{0,4.65f,2.3f},{0,2.4f,-3.2f},true),
                "an owned horizontal witness can arm on a rising transfer");
            auto physical=basis(.72f);
            Matrix result{};
            for(unsigned k=0;k<unsigned(hz*.70f);++k) {
                const float t=float(k)/hz;
                const landing_pitch::Vec p{.04f,4.65f+2.4f*t-4.905f*t*t,2.3f-3.2f*t},v{0,2.4f-9.81f*t,-3.2f};
                check(landing_pitch::propose(lip,p,v,physical,physical,1/hz,.75f,result) &&
                    basis_valid(result) && error(physical,result)<=7.f/hz+.00002f &&
                    result[9]*sign<=physical[9]*sign+.00001f && result[10]*sign<0 && result[5]>.03f,
                    "the early drive follows vertical coping without inverting");
                if(!k)check(result[9]*sign<physical[9]*sign-.001f,"start rotating before the apex");
                physical=result;
            }
            check(std::abs(physical[5]-std::max(.0348995f,up))<.002f &&
                (up>.05f || physical[9]*sign<-.9986f),"reach the verified tangent before lip height");
            for(float carriage:{-.64f,-.1f,0.f,.1f,.4f}) {
                const landing_pitch::Vec v{.10f,-5.f,-carriage};
                check(landing_pitch::propose(lip,{.02f,3.21f,-.06f},v,physical,physical,1/hz,.75f,result) &&
                    std::abs(result[5]-physical[5])<.002f && result[9]*sign<-.99f,
                    "hold the tangent through wheel arrival even after signed horizontal trim");
            }
            const landing_pitch::Vec p{.02f,3.45f,-.06f};
            check(!landing_pitch::propose(lip,p,{0,-5,.66f},physical,physical,1/hz,.75f,result) &&
                !landing_pitch::propose(lip,p,{.55f,-5,0},physical,physical,1/hz,.75f,result) &&
                !landing_pitch::propose(lip,{.24f,3.9f,-.06f},{.4f,-5,0},physical,physical,1/hz,.75f,result) &&
                !landing_pitch::propose(lip,{0,3.2f,.2f},{0,-5,0},physical,physical,1/hz,.75f,result) &&
                !landing_pitch::propose(lip,p,{0,2,.1f},physical,physical,1/hz,.75f,result) &&
                !landing_pitch::propose(lip,p,{0,-5,0},physical,basis(0),1/hz,.75f,result),
                "no steering on reverse flight, drift, a missed lane or unavailable spin budget");
        }
    }
    auto ordinary=measured(0);
    ordinary.lip=false;
    check(!landing_pitch::approaching(ordinary,{0,5,2},{0,2,-4},true) &&
        !landing_pitch::approaching(measured(-.011f),{0,5,2},{0,2,-4},true) &&
        !landing_pitch::approaching(measured(.12f),{0,5,2},{0,2,-4},true) &&
        !landing_pitch::approaching(measured(0),{0,3.2f,-.06f},{0,-5,0},true),
        "a bare wall, overhang or near-stationary launch is never a lip transfer");
}
void steep_landing_pitch_cases() {
    using namespace dingosdk;
    using game::orientation_target::Matrix;
    // Measured RT launch, early descent and down-ramp crossing, translated
    // to a local aim at zero. The surface is a separate fixture slope.
    landing_pitch::Face face{{},{0,.6f,-.8f},{1,2,3},{}};
    face.owner.value=7;
    const Matrix rising{-.992665f,-.120810f,.004589f,0,.008870f,-.034926f,.999351f,0,
        -.120571f,.992061f,.035741f,0,0,0,0,1};
    const Matrix descent{-.980771f,-.171633f,-.092895f,0,-.148107f,.344609f,.926989f,0,
        -.127089f,.922923f,-.363402f,0,0,0,0,1};
    const Matrix crossing{-.999202f,-.010596f,.038508f,0,-.012896f,.998117f,-.059972f,0,
        -.037800f,-.060421f,-.997457f,0,0,0,0,1};
    Matrix out{};
    check(landing_pitch::approaching(face,{-.04f,3.21f,3.03f},{0,2.72f,-4.06f},true),
        "the submitted drive can retain the face despite a near-vertical launch");
    check(!landing_pitch::propose(face,{-.04f,3.21f,3.03f},{0,2.72f,-4.06f},rising,rising,1.f/30,.75f,out),
        "rising board is untouched");
    check(landing_pitch::propose(face,{-.13f,3.70f,2.22f},{-.09f,-.62f,-4.96f},descent,descent,1.f/30,.75f,out) &&
        out[9]<descent[9] && out[10]<0,"early descent starts down toward the original face");
    check(landing_pitch::propose(face,{-.07f,1.91f,0},{-.03f,-6.07f,-3.25f},crossing,crossing,1.f/30,.75f,out) &&
        out[9]<crossing[9] && out[10]<0,"continued correction when reaching the target plane");
}
void final_air_grab_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace grab=skater_actions::grabs;
    // AC183 latert1. Relative to the second press, the last AIR row was
    // +338, B-up +356, confirmed END +372, first supported ground +375.
    // Evaluation time was not logged. Exercise the entire final interval.
    for(unsigned fault=0;fault<24;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::rider={1,2,3,4,5};
        auto& f=fixture::observed;
        f.flip_id=-1;
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=fixture::catalog_ready=true;
        fixture::motion_missing=fixture::publication_available=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        include_grab(def);def.rules[0].grab="basic_bs_grab";
        check(program::configure("flight",def,100).empty(),"landing receipt configures");
        const input::PadOutput held{0x2000},neutral{};
        program::observe(0,neutral,100,true);fixture::step(110,30);
        constexpr unsigned base=138;
        program::observe(0,held,base,true);
        const auto sequence=grab::last_request.input_sequence;
        for(unsigned dt:{8u,41u,72u,102u,134u,172u,202u,242u,269u,300u,338u}) {
            if(dt==41)++f.action_generation;
            if(dt==338 && fault==3)evaluate_grab(base+330);
            fixture::step(base+dt,30);
            program::observe(0,held,base+dt,true);
        }
        const auto cursor=program::steps("flight",std::nullopt,base+339);
        check(cursor.has_value(),"final air page available");
        if(fault!=3 && fault!=4)evaluate_grab(base+339);
        program::observe(0,neutral,base+356,true);
        auto& receipt=grab::evaluated;
        if(fault==1)receipt.evaluated_at=base+372;
        if(fault==2)receipt.evaluated_at=base+338;
        if(fault==5)++receipt.sequence;
        if(fault==6)receipt.owner={};
        if(fault==7)++receipt.air.number;
        if(fault==8)++receipt.lineage.action;
        if(fault==9)receipt.evaluated_at=base+376;
        if(fault==10)receipt.evaluated_at=base+337;
        f.state=fault==11?403u:100u;f.airborne=false;f.rail_family=fault==11;
        f.contacts=fault==12?0u:0x4000u;f.mode=1;
        ++f.action_generation;++f.contact_generation;++f.mode_generation;++f.air_departure;
        if(fault==13)++f.air_departure;
        if(fault==14)++f.physics_step;
        if(fault==15)++f.contact_generation;
        if(fault==16)f.stance_and_push^=0x20u;
        if(fault>=17) {
            // A poll may observe the published frame before the listener runs.
            ++f.physics_step;f.sampled_at=base+375;f.physics_seconds=1.0f/30;
            fixture::diagnostic_active=true;
            auto& live=fixture::diagnostic_sample;live={};
            live.valid=true;live.state=f.state;live.crouch_mode=f.mode;
            live.words[0]=f.stance_and_push;live.words[1]=f.contacts;
            input::PadOutput pad{};
            pad.left_y=pad.right_y=-1; // Raw neutral axis values at +376.
            if(fault==18)pad.right_trigger=255;
            if(fault==19)pad.left_x=80;
            const auto cancelled=grab::cancellations;
            fixture::diagnostic_clock=base+(fault==20?377:376);
            program::observe(0,pad,fixture::diagnostic_clock,true);
            fixture::diagnostic_active=false;
            check(grab::cancellations>cancelled,"poll retires the grab before listener dispatch");
            if(fault==21)receipt={};
            if(fault==22)++receipt.lineage.contact;
            if(fault==23)++f.selection_generation;
            fixture::listener({fixture::rider,{}, {},f,base+375,f.physics_seconds,false});
        } else fixture::step(base+375,30);
        fixture::step(base+403,30);
        const auto rec=program::steps("flight",cursor->cursor,base+404);
        check(rec && rec->count==2 && !rec->rows[0].air_grab && !rec->rows[1].landing_grab &&
            ((fault<3 || fault==17)?(rec->rows[0].landing_grab_sequence==sequence && rec->rows[0].landing_grab==1 &&
                      rec->rows[0].landing_grab_at==receipt.evaluated_at):!rec->rows[0].landing_grab_sequence),
            "only the adjacent unpublished native grab survives landing as a scoring receipt");
    }
    program::cancel_all();
}
void basic_grab_reentry_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace grab=skater_actions::grabs;
    // Real offsets in milliseconds from B1. The first native receipt may be
    // published after B-up, but must be established before the next B-down.
    struct Timing { unsigned up,link,down; };
    for(auto timing:{Timing{392,357,476},Timing{320,338,344},Timing{336,349,360}})
    for(int race=0;race<12;++race) {
        program::cancel_all();fixture::reset_frame();fixture::rider={1,2,3,4,5};
        auto& f=fixture::observed;
        f.flip_id=-1;
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=fixture::catalog_ready=true;
        fixture::motion_missing=fixture::publication_available=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        include_grab(def);def.rules[0].grab="basic_bs_grab";
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("flight",def,100).empty(),"repeat grab configures");
        const input::PadOutput held{0x2000};
        program::observe(0,input::PadOutput{},100,true);fixture::step(110);
        program::observe(0,held,120,true);
        const auto first=grab::last_request.input_sequence;
        const auto action=f.action_generation;
        ++f.action_generation;
        evaluate_grab(120+timing.link);
        if(race==1)grab::evaluated={};
        if(race==2)++grab::evaluated.sequence;
        if(race==3)grab::evaluated.owner={};
        if(race==4)++grab::evaluated.lineage.contact;
        if(race==5)++grab::evaluated.air.number;
        if(race==6)++grab::evaluated.profile;
        if(race==7)grab::evaluated.evaluated_at=121+timing.down;
        if(race==8)++grab::evaluated.lineage.action;
        for(unsigned dt=1;dt<timing.down;++dt) {
            if(dt%30==0 || dt==timing.link)fixture::step(120+dt);
            if(dt%20==0 || dt==timing.up)
                program::observe(0,dt<timing.up?held:input::PadOutput{},120+dt,true);
        }
        if(race==9)++f.action_generation;
        if(race==10)++f.mode_generation;
        if(race==11)++f.contact_generation;
        fixture::step(119+timing.down);
        program::observe(0,held,120+timing.down,true);
        const auto& req=grab::last_request;
        check(req.input_sequence>first,"repeat from a fresh physical B");
        if(race) {
            check(!req.released_sequence && !req.released_action,"no repeat proof on stale or unrelated evaluation");
            continue;
        }
        check(req.released_sequence==first && req.released_action==action,"repeat binds to exact released original B");
        const auto cancelled=grab::cancellations;
        ++f.action_generation;fixture::step(140+timing.down);
        check(grab::cancellations==cancelled,"exit action can change while the owner remains airborne");
        ++f.contact_generation;fixture::step(160+timing.down);
        check(grab::cancellations>cancelled,"contact change cancels repeat grab");
    }
    program::cancel_all();
}
// AC189e late1: a first press lost its grab to one zero state read, with 201
// on both neighboring steps. The native service may pause it for one step only
// if this program proves the same held B and adjacent physics publications.
void first_grab_step_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace grab=skater_actions::grabs;
    for(std::string_view fault:{"held","released","direction","trigger","extra","blank","skipped","action","contact","unread","state"}) {
        program::cancel_all();fixture::reset_frame();fixture::rider={1,2,3,4,5};fixture::live_known=true;
        auto& f=fixture::observed;f.flip_id=-1;f.airborne_started_known=true;f.airborne_started_at=90;
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=fixture::catalog_ready=true;
        fixture::motion_missing=fixture::publication_available=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        include_grab(def);def.rules[0].grab="basic_bs_grab";
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("flight",def,100).empty(),"first grab configures");
        input::PadOutput pad{0x2000};
        program::observe(0,input::PadOutput{},100,true);fixture::step(110);
        const auto requests=grab::requests;
        program::observe(0,pad,120,true);
        check(grab::requests==requests+1 && !grab::last_request.released_sequence,"an ordinary press is not a repeat");
        const auto sequence=grab::last_request.input_sequence;
        fixture::step(144);program::observe(0,pad,150,true);fixture::step(178);
        if(fault=="skipped")++f.physics_step;
        if(fault=="action")++f.action_generation;
        if(fault=="contact")++f.contact_generation;
        if(fault=="state")f.state=200;
        fixture::step(212);
        if(fault=="released")pad={};
        if(fault=="direction")pad.left_x=30000;
        if(fault=="trigger")pad.right_trigger=255;
        if(fault=="extra")pad.buttons|=0x0100;
        if(fault=="blank")fixture::action_published=false;
        if(fault=="unread")fixture::live_known=false;
        grab::last_step={};
        program::observe(0,pad,216,true);
        const auto step=grab::last_step;
        const bool adjacent=step.sequence==sequence && step.step==f.physics_step && step.previous+1==step.step;
        check(adjacent==(fault=="held"),"only a plainly held first B on adjacent air steps may pause and resume");
    }
    program::cancel_all();fixture::reset_frame();
}
void pending_basic_grab_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace grab=skater_actions::grabs;
    // AC164 scorev320: first loop initialized between B1 down and B2,
    // B1 up at +320 ms, B2 down at +348 ms. The capture lacked an
    // evaluation. Simulate both its arrival and absence.
    for(unsigned hz:{30u,60u,120u})for(std::string_view fault:{"published","between","late","boundary","last_fresh","expired",
        "absent","release","direction","start","back","trigger","contact","mode","action","air",
        "before","clock","owner","profile","lineage","stale","disappear","short","over","uncorrelated",
        "selection","flip_wait","substitute","old_contact","inclusive","exclusive"}) {
        program::cancel_all();fixture::reset_frame();fixture::rider={1,2,3,4,5};
        auto& f=fixture::observed;
        f.flip_id=-1;
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=fixture::catalog_ready=true;
        fixture::motion_missing=fixture::publication_available=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        include_grab(def);def.rules[0].grab="basic_bs_grab";def.rules[0].pattern.window_ms=fault=="short"?6u:300u;
        if(fault=="inclusive" || fault=="exclusive") {
            def.rules[0].pattern.window_ms=9;
            def.rules[0].pattern.inclusive_boundary=fault=="inclusive";
        }
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("flight",def,100).empty(),"pending native grab setup");
        const input::PadOutput held{0x2000};
        program::observe(0,input::PadOutput{},100,true);fixture::step(110,hz);
        const auto before=grab::requests;
        program::observe(0,held,120,true);
        const auto first=grab::last_request;
        check(first.input_sequence && grab::requests==before+1,"one first hand");
        ++f.action_generation;
        for(unsigned ms=124;ms<440;ms+=4) {
            if((ms-120)%32==0)fixture::step(ms,hz);
            program::observe(0,held,ms,true);
        }
        grab::entering_sequence=first.input_sequence;
        program::observe(0,input::PadOutput{},440,true);
        fixture::step(447,hz);
        if(fault=="between") {
            grab::entering_sequence=0;
            grab::evaluated={fixture::rider,first.generations,first.air_episode,first.input_sequence,463,1};
        }
        program::observe(0,held,468,true);
        check(grab::requests==before+1,"second press cannot preempt an initialized first loop");
        const auto press=program::press("flight",13,0,false,468);
        check(press && press->sequence==first.input_sequence+2 && !program::press("flight",13,press->sequence,true,468),
            "matched second press is consumed exactly once");
        auto gap=held;
        if(fault=="release")gap.buttons=0;
        if(fault=="direction")gap.left_x=31500;
        if(fault=="start")gap.buttons|=16;
        if(fault=="back")gap.buttons|=32;
        if(fault=="trigger")gap.left_trigger=255;
        if(fault=="disappear")grab::entering_sequence=0;
        if(fault=="uncorrelated")fixture::action_published=false;
        program::observe(0,gap,fault=="clock"?467:472,true);
        fixture::action_published=true;
        grab::entering_sequence=0;
        if(fault=="selection")++f.selection_generation;
        if(fault=="flip_wait")++f.flip_wait_generation;
        if(fault=="substitute")++f.selection_object;
        if(fault=="old_contact") {
            f.contacts=1;fixture::step(474,hz);
            f.contacts=0;
        }
        if(fault=="contact")++f.contact_generation;
        if(fault=="mode")++f.mode_generation;
        if(fault=="action")++f.action_generation;
        if(fault=="air")++f.airborne_episode;
        const auto at=fault=="over"?619u:fault=="boundary"?618u:fault=="late"?530u:
            fault=="last_fresh"?567u:fault=="expired"?568u:477u;
        const auto evaluated_at=fault=="between"?463u:at-2;
        if(fault!="absent")grab::evaluated={fixture::rider,first.generations,first.air_episode,first.input_sequence,evaluated_at,1};
        if(fault=="owner")grab::evaluated.owner={};
        if(fault=="profile")++grab::evaluated.profile;
        if(fault=="lineage")++grab::evaluated.lineage.action;
        if(fault=="before")grab::evaluated.evaluated_at=119;
        const auto cursor=program::steps("flight",std::nullopt,472);
        if(fault=="clock") {
            check(!cursor && grab::requests==before+1,"clock reversal retires the entire pending lease");
            continue;
        }
        check(bool(cursor),"pending first sample cursor");
        if(!cursor)return;
        fixture::step(at,hz);
        if(fault=="stale")--grab::evaluated.evaluated_at;
        program::observe(0,fault=="release"?gap:held,at,true);
        const bool accepted=fault=="published" || fault=="late" || fault=="between" || fault=="last_fresh" || fault=="inclusive";
        if(grab::requests!=before+1+unsigned(accepted))std::cerr<<fault<<' '<<hz<<'\n';
        check(grab::requests==before+1+unsigned(accepted),"deferred grab accepts only owned, timely, evaluated releases");
        if(accepted) {
            const auto request=grab::last_request;
            check(request.physical_pressed_at==468 && request.recognized_at==at && request.released_publication_at==at &&
                request.input_sequence==first.input_sequence+2 && request.released_sequence==first.input_sequence &&
                request.released_action==first.generations.action && request.published_prior_at==evaluated_at,
                "second request preserves original clock, claim and first publication");
            fixture::step(at+7,hz);
            evaluate_grab(at+9);
            fixture::step(at+15,hz);
            const auto record=program::steps("flight",cursor->cursor,at+16);
            check(record && record->count==3 && record->rows[0].air_grab_sequence==first.input_sequence &&
                 !record->rows[1].air_grab_sequence && record->rows[2].air_grab_sequence==request.input_sequence,
                 "two independent acknowledgements separated by a real evaluation gap");
        }
        program::observe(0,fault=="release"?gap:held,at+20,true);
        check(grab::requests==before+1+unsigned(accepted),"holding cannot reclaim a waiting physical press");
    }
    program::cancel_all();
}
void released_grab_turn_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace grab=skater_actions::grabs;
    for(unsigned trigger:{16u,17u})for(int race=0;race<7;++race){
        program::cancel_all();fixture::reset_frame();fixture::rider={1,2,3,4,5};
        auto& f=fixture::observed;
        f.flip_id=-1;
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=fixture::catalog_ready=true;
        fixture::motion_missing=fixture::publication_available=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        include_grab(def);
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("flight",def,100).empty(),"grab to revert configures");
        input::PadOutput pad{};
        program::observe(0,pad,100,true);fixture::step(110);
        program::observe(0,input::PadOutput{0x2000},120,true);
        evaluate_grab(130);
        if(race==1)grab::evaluated={};
        fixture::step(143);
        program::observe(0,pad,150,true);
        fixture::step(176);
        if(race==2)++f.airborne_episode;
        f.state=100;f.mode=1;f.contacts=0xc000;f.airborne=false;
        ++f.air_departure;++f.contact_generation;++f.mode_generation;++f.action_generation;
        fixture::step(209);
        grab::withdrawing=race!=3;fixture::gesture_permitted=false;
        if(trigger==16)pad.left_trigger=255;else pad.right_trigger=255;
        program::observe(0,pad,212,true);
        const auto edge=program::press("flight",trigger,0,false,212);
        check(edge && edge->sequence && !edge->claimed,"original fresh landing trigger");
        program::SupportTurnRequest req{trigger,edge->sequence,459,skater_control::RevertSide::frontside,true};
        if(race==4)req.reserve=false;
        if(race==5)++f.owner_generation;
        const auto refusal=program::support_turn("flight",req,213);
        check((race==0 || race==6)?refusal=="native grab settling":!refusal.empty() && refusal!="native grab settling",
            "only evaluated released same-flight grab returns transient refusal");
        grab::withdrawing=false;fixture::gesture_permitted=true;
        if(!race || race==6){
            const auto at=race?460u:275u;
            fixture::step(at);program::observe(0,pad,at,true);
            check(program::support_turn("flight",req,at).empty()==!race,"retry bounded by the same deadline");
            if(!race){
                req.reserve=false;
                check(program::support_turn("flight",req,at).empty(),"ready actor permits the reserved revert");
                check(!program::support_turn("flight",req,at).empty(),"one turn per press");
            }
        }
    }
    program::cancel_all();
}

void grabbed_landing_pitch_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    namespace grab=skater_actions::grabs;
    enum Fault {clean,unevaluated,foreign_owner,foreign_sequence,foreign_lineage,foreign_air,
        bad_profile,unloaded,expired,changed_mode,other_input,other_press,contact,
        during_release,unavailable,late_confirmed,not_selected,yaw_release,rt_held,rt_held_level,rt_new,rt_both,rt_other_flight,rt_pending,rt_changed_mode,alternate_grab};
    for(const auto fault:{clean,unevaluated,foreign_owner,foreign_sequence,foreign_lineage,foreign_air,
            bad_profile,unloaded,expired,changed_mode,other_input,other_press,contact,
            during_release,unavailable,late_confirmed,not_selected,yaw_release,rt_held,rt_held_level,rt_new,rt_both,rt_other_flight,rt_pending,rt_changed_mode,alternate_grab}) {
        program::cancel_all();fixture::reset_frame();
        fixture::rider={1,2,3,4,5};
        fixture::observed.flip_id=-1;
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=fixture::catalog_ready=true;
        fixture::motion_missing=fixture::publication_available=false;
        fixture::motion_velocity={4,5,6};air_writer_fault=0;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        if(fault!=not_selected)include_grab(def);
        if(fault==alternate_grab)def.rules[0].pattern.steps[0].code=14;
        check(program::configure("flight",def,100).empty(),"grab-to-pitch fixture configures");
        input::PadOutput neutral{},rt{},b{0x2000};rt.right_trigger=255;
        program::observe(0,neutral,100,true);fixture::step(110);
        program::observe(0,rt,120,true);
        const auto edge=program::press("flight",17,0,false,120);
        check(edge && program::press("flight",17,edge->sequence,true,120)->claimed,"pitch requires RT ownership");
        const auto owner=*program::binding("flight",120);
        program::AirMotionRequest request{owner,17,edge->sequence,2,160,{5,3,6},9,
            {.05f,.00001f,.3f,.25f},0xf030};
        request.face={{46,54,68.4f},{.48f,.6f,.64f},{1,2,3},{}};request.face.owner.value=8;
        if(fault==rt_held_level)request.face={};
        check(program::queue_air_motion("flight",request,120).empty(),"original RT queues before grab");
        if(fault!=rt_pending)program::execute_air_motion(3,125,air_writer);
        auto pitch=[](std::uint64_t now) {
            return pitch_pair(5,4,now,[](const auto&,const auto&,void*)noexcept{return true;},nullptr);
        };
        // Replay the ownership sequence separately from the measured
        // geometry above. A refused drive has consumed its preparation.
        // The subsequent B press must neither reuse it nor inherit a grant.
        bool attempted=false;
        check(!pitch_pair(5,4,125,[](const auto&,const auto&,void* state)noexcept {
            *static_cast<bool*>(state)=true;
            return false;
        },&attempted),"a rising drive target can defer its correction");
        const bool checkRelease=fault==clean || fault==foreign_owner ||
            fault==foreign_sequence || fault==foreign_air || fault==unevaluated;
        const auto noDrive=[&](std::uint64_t now) {
            bool entered=false;
            const bool accepted=program::execute_landing_pitch(5,4,now,program::PitchPass::drive,
                [](const auto&,const auto&,void* state)noexcept {
                    *static_cast<bool*>(state)=true;return true;
                },&entered);
            return !accepted && !entered;
        };
        if(checkRelease)check(attempted && noDrive(125),
            "a declined paired drive has no second attempt on the original step");
        // B can follow while only the original, submitted RT remains held.
        const bool keep=fault==rt_held || fault==rt_held_level || fault==rt_both || fault==rt_other_flight ||
            fault==rt_pending || fault==rt_changed_mode || fault==alternate_grab;
        program::observe(0,keep?rt:neutral,126,true);fixture::step(140);
        if(keep || fault==rt_new)b.right_trigger=255;
        if(fault==alternate_grab)b.buttons=0x4000;
        if(fault==rt_both)b.left_trigger=255;
        if(fault==rt_other_flight)++fixture::observed.airborne_episode;
        if(fault==rt_changed_mode)++fixture::observed.mode_generation;
        const auto before=grab::requests;
        program::observe(0,b,142,true);
        if(fault==rt_both || fault==rt_new || fault==rt_other_flight || fault==rt_pending || fault==rt_changed_mode || fault==alternate_grab) {
            check(before==grab::requests,"non-B mappings, new RT, LT overlap and foreign flights preserve the conflict");
            continue;
        }
        if(keep) {
            check(grab::requests==before+1,"B after a submitted flight can overlap that exact held RT");
            auto delivered=b;
            program::mask(0,delivered);
            check(delivered.left_trigger || delivered.right_trigger,"native grab controls reach the held RT flight");
            fixture::action_published=false;
            program::observe(0,b,144,true);delivered=b;program::mask(0,delivered);
            check(grab::holding && !delivered.left_trigger && !delivered.right_trigger,
                "uncorrelated publication pauses but never delivers the held RT grab");
            fixture::action_published=true;program::observe(0,b,145,true);delivered=b;program::mask(0,delivered);
            check(grab::requests==before+1 && (delivered.left_trigger || delivered.right_trigger),
                "held RT grab resumes once after a publication gap");
        }
        check(!pitch(146),"no pitch during grab");
        if(checkRelease)check(grab::requests==before+1 && noDrive(147),
            "owned B suspends pitch after the original pair was refused");
        if(fault!=not_selected)evaluate_grab(150);
        if(fault==unevaluated)grab::evaluated={};
        if(fault==foreign_owner)++grab::evaluated.owner.rig;
        if(fault==foreign_sequence)++grab::evaluated.sequence;
        if(fault==foreign_lineage)++grab::evaluated.lineage.action;
        if(fault==foreign_air)++grab::evaluated.air.departure;
        if(fault==bad_profile)grab::evaluated.profile=0;
        if(fault==late_confirmed)grab::evaluated.evaluated_at=181;
        fixture::step(155);
        if(fault==other_input)program::observe(0,input::PadOutput{0x3000},156,true);
        check(!pitch(157),"actor evaluation alone never authorizes another writer");
        auto released=keep?rt:neutral;
        if(fault==yaw_release)released.buttons=0x0100;
        program::observe(0,released,158,true);
        check(!pitch(159),"released button still requires a newer original physics sample");
        if(fault==other_press)program::observe(0,rt,160,true);
        if(fault==changed_mode)++fixture::observed.mode_generation;
        if(fault==contact)fixture::observed.contacts=0x4000;
        fixture::step(170);
        if(fault==unloaded)program::release("flight");
        if(fault==during_release)grab::withdrawing=true;
        if(fault==unavailable)fixture::gesture_permitted=false;
        if(fault==yaw_release) {
            check(!pitch_pair(5,4,171,[](const auto&,const auto&,void*)noexcept {
                return false;
            },nullptr),"a sideways board can defer pitch during grab release");
            program::observe(0,neutral,172,true);
            fixture::step(185);
            check(pitch(186) && !pitch(187),"yaw release keeps one eligible post-grab proposal");
            continue;
        }
        if(checkRelease)check(noDrive(170),
            "a released B still needs an independently prepared drive on the current step");
        const bool first=pitch(fault==expired?1626:171);
        check(first==(fault==clean || fault==rt_held),"only a confirmed owned release resumes pitch");
        grab::withdrawing=false;fixture::gesture_permitted=true;
        fixture::step(185);
        const bool ready=fault==clean || fault==rt_held || fault==during_release || fault==late_confirmed;
        check(pitch(186)==ready && !pitch(187),"recheck after native withdrawal, stale evidence stays retired");
    }
    program::cancel_all();
}
void air_motion_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    const input::PadOutput neutral{};
    // Exercise LT submission through Y admission and the trajectory writer.
    // The native writer is stubbed. Contact remains an engine decision.
    for(unsigned hz:{30u,60u,120u})for(unsigned code:{16u})
    for(const auto method:{program::Action::rail_align,program::Action::rail_nose,program::Action::rail_tail}) {
        for(unsigned invalid=0;invalid<10;++invalid) {
            program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
            fixture::observed.flip_id=-1;fixture::native_ready=true;fixture::gesture_permitted=true;
            fixture::catalog_ready=true;fixture::motion_available=true;fixture::motion_missing=false;
            fixture::motion_state_mismatch=false;fixture::motion_owner_changed=false;fixture::motion_state_override=0;
            fixture::root_missing=false;fixture::root_nonfinite=false;fixture::publication_available=false;
            fixture::motion_position={11,22,33};fixture::motion_velocity={4,5,6};
            auto def=definition();
            def.control_order={13,14,15,12,8,16,6,9,17,7};def.capture_buttons=0xf38f;
            def.capture_axes=12;
            auto& method_rule=def.rules.front();method_rule.action=method;
            method_rule.pattern.steps[0].code=15;method_rule.cancel_controls=0x37030;
            def.rail_entry=program::RailEntryPolicy{15,0x37030};def.capture_triggers=3;def.observe_motion=true;
            check(program::configure("flight",def,100).empty(),"coping timing fixture configures");
            program::observe(0,neutral,100,true);fixture::step(110,hz);
            auto down=neutral;down.left_y=-31500;
            if(code==17)down.right_trigger=255;else down.left_trigger=255;
            program::observe(0,down,111,true);
            const auto original=program::press("flight",code,0,false,111);
            check(original.has_value(),"original trigger edge available");
            const auto claimed=program::press("flight",code,original->sequence,true,111);
            const auto owner=program::binding("flight",111);
            check(claimed && claimed->claimed && owner,"exact trigger belongs to this flight");
            program::AirMotionRequest req{*owner,code,original->sequence,2,160,{5,3,6},9,
                {.05f,.00001f,.3f,.25f},0xf030};
            air_writer_fault=0;
            check(program::queue_air_motion("flight",req,111).empty(),"level out queues");
            program::execute_air_motion(3,114,air_writer);
            const auto at=110u+1000u/hz;
            fixture::motion_velocity={4,-3,-2};
            fixture::step(at,hz);
            auto button=down;button.buttons=0x8000;
            program::observe(0,button,at+1,true);
            auto result=button;program::mask(0,result);
            const auto edge=program::press("flight",15,0,false,at+1);
            check(edge && !edge->released && program::rail_entry(fixture::rider,at+1).decision==
                  program::RailEntryDecision::allow,"LT and later Y authorized before assist");
            grind_target::test_target=grind_target::Target{true,false,{}};
            program::AirMotionRequest lip_request{*owner,15,edge->sequence,3,at+50,{4,-3,-1},9.81f,
                {.05f,.00001f,.6f,.25f},0x37030};
            const auto refused=program::queue_air_motion("flight",lip_request,at+2);
            check(refused.empty(),"submitted LT plus Y must reach the lip writer");
            auto next=button;
            if(invalid==1 || invalid==2)next.left_trigger=0;
            if(invalid==3)next.right_trigger=255;
            if(invalid==4 || invalid==5)next.buttons=0;
            if(invalid==6)grind_target::test_target->targeting=true;
            if(invalid==7)grind_target::test_target.reset();
            if(invalid==8)++fixture::observed.airborne_episode;
            if(invalid==9)++fixture::observed.contact_generation;
            program::observe(0,next,at+3,true);
            if(invalid==2 || invalid==5)program::observe(0,button,at+4,true);
            const auto previous_count=air_writer_calls;
            const auto write_trajectory=[](const program::AirMotionExecution& item,std::array<float,3>& applied) noexcept {
                check(item.rail_trajectory && item.request.control==15 && item.source.step==3 &&
                      item.source.position==std::array{44.f,55.f,66.f},"LT preserves the Y sweep source");
                ++air_writer_calls;applied=item.request.velocity;return true;
            };
            program::execute_air_motion(3,at+5,write_trajectory);
            const auto written=program::air_motion_receipt("flight");
            check(written && (written->state==program::AirMotionReceipt::State::trajectory_submitted)==(!invalid)
                && air_writer_calls==previous_count+(!invalid?1u:0u),"LT trajectory writer rechecks both inputs and target");
            if(!invalid) {
                program::observe(0,button,at+6,true);
                check(program::rail_entry(fixture::rider,at+6).decision==program::RailEntryDecision::allow,
                    "same held LT does not invalidate Y after trajectory");
            }
            grind_target::test_target.reset();
            program::release("flight");
        }
    }
    // A later Y may share only the same already submitted trigger.
    // The native writer is stubbed. Contact remains an engine decision.
    for(unsigned hz:{30u,60u,120u})for(unsigned code:{16u,17u})
    for(const auto method:{program::Action::rail_align,program::Action::rail_nose,program::Action::rail_tail}) {
        enum class Order {neutral_poll,same_poll,held,early_y,release_y,no_y,repress,both,held_rearm,
                           new_flight,changed_mode,changed_contact,changed_action,failed_writer,pending,changed_stance};
        for(auto order:{Order::neutral_poll,Order::same_poll,Order::held,Order::early_y,
                       Order::release_y,Order::no_y,Order::repress,Order::both,Order::held_rearm,
                       Order::new_flight,Order::changed_mode,Order::changed_contact,Order::changed_action,
                       Order::failed_writer,Order::pending,Order::changed_stance}) {
            program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
            fixture::observed.flip_id=-1;fixture::native_ready=true;fixture::gesture_permitted=true;
            fixture::catalog_ready=true;fixture::motion_available=true;fixture::motion_missing=false;
            fixture::motion_state_mismatch=false;fixture::motion_owner_changed=false;fixture::motion_state_override=0;
            fixture::root_missing=false;fixture::root_nonfinite=false;fixture::publication_available=false;
            fixture::motion_position={11,22,33};fixture::motion_velocity={4,5,6};
            auto def=definition();
            def.control_order={13,14,15,12,8,16,6,9,17,7};def.capture_buttons=0xf38f;
            def.capture_axes=12;
            auto& method_rule=def.rules.front();method_rule.action=method;
            method_rule.pattern.steps[0].code=15;method_rule.cancel_controls=0x37030;
            def.rail_entry=program::RailEntryPolicy{15,0x37030};def.capture_triggers=3;def.observe_motion=true;
            check(program::configure("flight",def,100).empty(),"coping timing fixture configures");
            program::observe(0,neutral,100,true);fixture::step(110,hz);
            auto down=neutral;down.left_y=-31500;
            if(code==17)down.right_trigger=255;else down.left_trigger=255;
            program::observe(0,down,111,true);
            const auto original=program::press("flight",code,0,false,111);
            check(original.has_value(),"original trigger edge available");
            const auto claimed=program::press("flight",code,original->sequence,true,111);
            const auto owner=program::binding("flight",111);
            check(claimed && claimed->claimed && owner,"exact trigger belongs to this flight");
            program::AirMotionRequest req{*owner,code,original->sequence,2,160,{5,3,6},9,
                {.05f,.00001f,.3f,.25f},0xf030};
            air_writer_fault=order==Order::failed_writer?1u:0u;
            check(program::queue_air_motion("flight",req,111).empty(),"velocity request queued");
            if(order==Order::early_y) {
                auto too_early=down;too_early.buttons=0x8000;program::observe(0,too_early,112,true);
            }
            if(order!=Order::pending)program::execute_air_motion(3,114,air_writer);
            air_writer_fault=0;
            const auto submission=program::air_motion_receipt("flight");
            const bool submitted=submission && submission->state==program::AirMotionReceipt::State::submitted;
            const auto at=110u+1000u/hz;
            if(order==Order::new_flight)++fixture::observed.airborne_episode;
            if(order==Order::changed_mode)++fixture::observed.mode_generation;
            if(order==Order::changed_action)++fixture::observed.action_generation;
            if(order==Order::changed_contact)++fixture::observed.contact_generation;
            if(order==Order::changed_stance)fixture::observed.stance_and_push^=0x20u;
            fixture::step(at,hz);
            if(order==Order::neutral_poll || order==Order::repress || order==Order::release_y)
                program::observe(0,neutral,at,true);
            auto button=neutral;
            if(order==Order::held || order==Order::repress || order>=Order::held_rearm)button=down;
            if(order==Order::both)button.left_trigger=button.right_trigger=255;
            if(order!=Order::no_y)button.buttons=0x8000;
            const auto allowed=[&](input::PadOutput pad,unsigned when) {
                program::observe(0,pad,when,true);
                auto masked_pad=pad;program::mask(0,masked_pad);
                return program::rail_entry(fixture::rider,when).decision==program::RailEntryDecision::allow;
            };
            const auto before_press=program::status("flight")->requests;
            const auto first=allowed(button,at+1);
            if(order==Order::held || order==Order::held_rearm || order==Order::neutral_poll || order==Order::same_poll) {
                auto result=button;program::mask(0,result);
                const int expected=method==program::Action::rail_nose?20000:method==program::Action::rail_tail?-20000:0;
                check(program::status("flight")->requests==before_press+1 && result.right_y==expected &&
                    !(result.buttons&0x8000),"the later Y owns the actual native pressure method");
            }
            if(order==Order::held) {
                check(submitted && first,"a held trigger requires a completed write and later Y");
                for(unsigned frame_index=1;frame_index<=3;++frame_index) {
                    const auto tick=at+frame_index*1000u/hz;
                    fixture::step(tick,hz);
                    check(allowed(button,tick+1),"held trigger and Y stay authorized on later physics steps");
                }
                button.buttons=0;
                check(!allowed(button,at+3000u/hz+2),"Y up with trigger still held withdraws the catch");
                program::release("flight");
                continue;
            }
            button.left_trigger=button.right_trigger=0;button.left_y=0;
            if(order==Order::release_y)button.buttons=0;
            const auto second=allowed(button,at+2);
            if(order==Order::held_rearm) {
                allowed(neutral,at+3);
                button.buttons=0x8000;
            }
            const auto third=allowed(button,at+4);
            if(order==Order::held_rearm)
                check(submitted && first && second && third,"spent trigger may stay held on later Y");
            if(order==Order::early_y || order==Order::failed_writer || order==Order::pending)
                check(!submitted && !first && !second && !third,"no overlap permission before successful submission");
            if(order>=Order::new_flight)
                check(!first && !second && !third,"no trigger exemption across lost motion evidence");
            if(order==Order::neutral_poll || order==Order::same_poll)
                check(submitted && first && second && third,"released trigger permits a fresh Y after velocity");
            if(order==Order::release_y)
                check(submitted && first && !second && !third,"Y release withdraws permission");
            if(order==Order::no_y)
                check(submitted && !first && !second && !third,"motion alone never grants Y");
            if(order==Order::repress || order==Order::both)
                check(submitted && !first && !second && !third,"a competing trigger cannot revive a blocked Y");
            program::release("flight");
        }
    }
    auto trigger=neutral;trigger.right_trigger=255;
    const auto prepare=[&] {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::observed.flip_id=-1;fixture::native_ready=true;fixture::gesture_permitted=true;
        fixture::catalog_ready=true;fixture::motion_available=true;fixture::motion_missing=false;
        fixture::motion_state_mismatch=false;fixture::motion_owner_changed=false;fixture::motion_state_override=0;
        fixture::root_missing=false;fixture::root_nonfinite=false;fixture::publication_available=false;
        fixture::motion_position={11,22,33};fixture::motion_velocity={4,5,6};
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        check(program::configure("flight",def,100).empty(),"native motion program configures");
        program::observe(0,neutral,100,true);fixture::step(110);
        program::observe(0,trigger,120,true);
        const auto edge=program::press("flight",17,0,false,120);
        check(edge.has_value(),"native motion keeps original trigger edge");
        check(program::press("flight",17,edge->sequence,true,120)->claimed,"flight edge belongs to unified journal");
        const auto bound=program::binding("flight",120);
        check(bound.has_value(),"flight input owner is live");
        return program::AirMotionRequest{*bound,17,edge->sequence,2,160,{5,3,6},9,
            {.05f,.00001f,.3f,.25f},0x2000};
    };
    landing_pitch::Face face{{46,54,68.4f},{.48f,.6f,.64f},{1,2,3},{}};
    face.owner.value=8;
    for(unsigned fault=0;fault<7;++fault) {
        auto request=prepare();air_writer_fault=0;request.face=face;
        check(program::queue_air_motion("flight",request,120).empty(),"paired AIR201 flight queues");
        program::execute_air_motion(3,125,air_writer);
        using Pass=program::PitchPass;
        unsigned calls{};
        const auto stage=[&](Pass pass,std::uint64_t now,bool accepted=true) {
            program::PitchTrace trace{};
            bool allow=accepted;
            const auto count=program::execute_landing_pitch(5,4,now,pass,
                [](const auto&,const auto&,void* value)noexcept{return *static_cast<bool*>(value);},&allow,&trace);
            if(count)++calls;
            return count;
        };
        // A touchdown can be visible to the live contact read before the
        // next published frame. The rejected callback has no action step.
        if(fault==0) {
            fixture::diagnostic_active=true;
            fixture::diagnostic_clock=126;
            fixture::diagnostic_sample={true,fixture::observed.state,fixture::observed.mode};
            fixture::diagnostic_sample.words[1]=0x4000;
            program::PitchTrace gap{};
            bool wrote=false;
            const bool submitted=program::execute_landing_pitch(5,4,126,Pass::prepare,
                [](const auto&,const auto&,void* value)noexcept{*static_cast<bool*>(value)=true;return true;},&wrote,&gap);
            fixture::diagnostic_active=false;
            check(!submitted && !wrote && !gap.step && gap.observed_step==fixture::observed.physics_step &&
                (gap.mismatches&skater_control::Correlation::contacts_changed) &&
                std::string_view(gap.reason)=="no_current_frame",
                "pitch refusal labels the observed publication without granting drive authority");
        }
        check(program::landing_pitch_armed(5) && !program::landing_pitch_armed(4) &&
            !stage(Pass::drive,126) && stage(Pass::prepare,127) && !stage(Pass::prepare,128),
            "only the right rig can prepare one fresh reference before drive");
        if(fault==1)fixture::step(129);
        if(fault==2)fixture::gesture_permitted=false;
        if(fault==3)program::release("flight");
        if(fault==4)fixture::observed.contacts=0x4000;
        if(fault==5)program::observe(0,input::PadOutput{0x2000},129,true);
        check(stage(Pass::drive,130,fault!=6)==(fault==0) && !stage(Pass::drive,131) &&
            calls==(fault==0?2u:1u),"contact, input, actor, frame or failed publication cannot reuse a drive");
        fixture::gesture_permitted=true;
    }
    // The slowest start on the Deck was written 68 ms after it was asked for.
    for(const std::uint64_t late:{34u,68u,102u}) {
        auto request=prepare();air_writer_calls=0;air_writer_fault=0;
        request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
        request.face.owner.value=8;request.face.lip=true;request.face.guide.on=true;
        request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};request.valid_until=255;
        check(program::queue_air_motion("flight",request,120).empty(),"a start is asked for");
        for(auto at=128u;at<120+late;at+=8) {
            if(at%3==2)fixture::step(at);
            program::observe(0,trigger,at,true);
        }
        program::execute_air_motion(3,120+late,air_writer);
        const auto made=program::air_motion_receipt("flight");
        check(made && made->state==program::AirMotionReceipt::State::submitted && air_writer_calls==1,"a late start still flies");
    }
    // AC200: one slow frame or one odd step refused the only start of a drop.
    for(unsigned fault=0;fault<7;++fault) {
        auto request=prepare();air_writer_calls=0;air_writer_fault=0;
        request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
        request.face.owner.value=8;request.face.lip=true;request.face.guide.on=fault!=1;
        request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};
        const auto press=program::press("flight",17,request.sequence,false,120);
        check(press.has_value(),"retry fixture has its press");if(!press)continue;
        request.valid_until=130;
        static std::uint64_t flown{};flown=0;
        const auto late=[&](std::uint64_t now) {
            program::execute_air_motion(3,now,[](const program::AirMotionExecution& e,std::array<float,3>& applied)noexcept {
                ++air_writer_calls;flown=e.source.step;applied=e.request.velocity;return true;
            });
        };
        if(!program::queue_air_motion("flight",request,120).empty()){check(false,"first start queues");continue;}
        if(fault==2){late(125);} else late(131);
        const auto first=program::air_motion_receipt("flight");
        check(first && (fault==2?first->state==program::AirMotionReceipt::State::submitted:
            first->state==program::AirMotionReceipt::State::refused && std::string_view(first->reason)=="deadline"),"the first start is settled");
        fixture::step(160);
        auto next=request;next.step=fixture::observed.physics_step;next.valid_until=press->at+(fault==3?transfer_guide::blocked_press_ms+1:180);
        if(fault==4)--next.sequence;
        if(fault==5)++fixture::observed.airborne_episode;
        const auto why=program::queue_air_motion("flight",next,162);
        check(why.empty()==(fault==0 || fault==6),"only a guided start refused before its write is tried again");
        if(fault==0) {
            late(165);
            check(program::air_motion_receipt("flight")->state==program::AirMotionReceipt::State::submitted && air_writer_calls==1 && flown==next.step,
                "the later step flies the transfer");
        }
        if(fault==6) {
            late(600);
            check(program::queue_air_motion("flight",next,162).empty(),"a third start is allowed");late(600);
            check(!program::queue_air_motion("flight",next,162).empty(),"a fourth is not");
        }
    }
    // AC322: leaving a rail, the game's own jump stays selected in the air. Ollie (1)
    // clears 180 ms after the rail, the quick one (31) only after 440 to 770 ms.
    // RT in between must start the guide: five steps later the plugin gives up.
    std::string late_start;
    for(const int jump:{1,31}) {
        auto request=prepare();
        request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
        request.face.owner.value=8;request.face.lip=true;request.face.guide.on=true;
        request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};
        const auto press=program::press("flight",17,request.sequence,false,120);
        check(press.has_value(),"rail exit fixture has its press");if(!press)continue;
        std::string why="not asked";unsigned steps=0;
        for(std::uint64_t left=60;left<=230 && !why.empty();left+=34,++steps) {
            fixture::observed.flip_id=left<(jump==1?180u:440u)?jump:-1;
            fixture::step(120+left);program::observe(0,trigger,121+left,true);
            request.step=fixture::observed.physics_step;request.valid_until=120+left+100;
            why=program::queue_air_motion("flight",request,121+left);
        }
        std::cout<<"rail exit jump "<<jump<<": "<<(why.empty()?"started":why)<<" after "<<steps<<" steps\n";
        if(!why.empty())late_start=why;
        fixture::observed.flip_id=-1;
    }
    check(late_start.empty(),"RT after a rail starts the guide under the jump that left it");
    // RT on the way up the ramp, and RT under a flip that is already playing.
    // Cases 2, 14 and 15 press on foot, where every other control is kept from the board.
    for(unsigned fault=0;fault<16;++fault) {
        auto request=prepare();air_writer_calls=0;air_writer_fault=0;
        program::cancel_all();fixture::reset_frame();fixture::observed.flip_id=-1;fixture::delivery={};
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        const bool foot=fault==2 || fault>=14;def.walk_controls=foot;
        if(foot){def.capture_buttons|=0x9300;def.control_order={14,12,15,8,9,16,17};}
        check(program::configure("flight",def,100).empty(),"early press configures");
        const bool ground=fault<8 || foot;
        auto& f=fixture::observed;
        if(ground) {
            f.airborne=false;f.state=fault==1?103:foot?504:100;f.mode=1;f.contacts=foot?0:0xc000;--f.airborne_episode;
        }
        program::observe(0,neutral,100,true);fixture::step(110);
        if(!ground && fault!=12)f.flip_id=fault==9?1:fault==10?16:5;
        program::observe(0,trigger,120,true);
        const auto edge=program::press("flight",17,0,false,120);
        const auto held=edge?program::press("flight",17,edge->sequence,true,120):std::nullopt;
        check(held && held->claimed,"an early or trick press is claimed");if(!held)continue;
        std::uint64_t now=120;
        if(ground) {
            now=fault==3?120+transfer_guide::early_press_ms+60:fault==14?120+transfer_guide::foot_press_ms-20:
                fault==15?120+transfer_guide::foot_press_ms+20:200;
            ++f.airborne_episode;if(fault==4)++f.airborne_episode;if(fault==5)++f.air_departure;
            f.airborne=true;f.state=201;f.mode=2;f.contacts=0;f.airborne_started_known=fault!=6;
            f.airborne_started_at=now;
            fixture::step(now);program::observe(0,trigger,now,true);
        }
        request.binding=*program::binding("flight",now);request.sequence=edge->sequence;request.step=f.physics_step;
        request.valid_until=std::min((foot?now:edge->at)+transfer_guide::press_window_ms,now+100);
        request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
        request.face.owner.value=8;request.face.lip=true;request.face.guide.on=fault!=7 && fault!=11;
        request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};
        const auto why=program::queue_air_motion("flight",request,now);
        const bool good=fault<3 || fault==14 || fault==8 || fault==12 || fault==13;
        check(why.empty()==good,"a guided start takes a press from the ramp or under a flip");
        if(why.empty()!=good)std::cerr<<"fault "<<fault<<": "<<why<<"\n";
        if(!good || !why.empty())continue;
        if(fault==13)f.flip_id=-1; // It ends between the request and the write.
        program::execute_air_motion(3,now+5,[](const program::AirMotionExecution& e,std::array<float,3>& applied)noexcept {
            ++air_writer_calls;applied=e.request.velocity;return true;
        });
        check(program::air_motion_receipt("flight")->state==program::AirMotionReceipt::State::submitted && air_writer_calls==1 &&
            program::landing_pitch_armed(5),"and flies it");
    }
    // AC202 acidcombo1 and 2: X in a guided flight. The launch is over, so the
    // game's own airborne gesture plays the flip, and the guide keeps steering
    // until the game has selected it. Neither may wait on an actor request.
    {
        const auto saved=fixture::catalog;
        for(unsigned fault=0;fault<8;++fault) {
            auto request=prepare();air_writer_calls=0;air_writer_fault=0;
            fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
            fixture::catalog->prepared.emplace_back(std::uint8_t{2},false,skater_actions::NativeGestureContext::ground,
                std::vector<skater_actions::StickStep>{{0,-20000,-24000},{18,23000,24000},{21,0,0},{55,0,0}});
            fixture::catalog->prepared.back().held_air_steps={{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}};
            if(fault==1) {
                fixture::catalog->prepared.back().air_steps.clear();
                fixture::catalog->prepared.back().ready_air_steps.clear();
            }
            auto def=definition();def.capture_triggers=3;def.observe_motion=true;
            def.rules[0].repeat_limit=2;def.rules[0].repeat_ms=200;
            program::cancel_all();fixture::reset_frame();fixture::observed.flip_id=-1;fixture::delivery={};
            const auto refused=program::configure("flight",def,100);
            if(!refused.empty())std::cerr<<refused<<"\n";
            check(refused.empty(),"guided flip configures");
            // 6: a spine transfer has no jump. 7: nor has an ordinary flight, which stays without a flip.
            program::observe(0,neutral,100,true);fixture::step(110);fixture::actor_trick.reset();
            if(fault<6)fixture::actor_trick=1;
            program::observe(0,trigger,120,true);
            const auto edge=program::press("flight",17,0,false,120);
            check(edge && program::press("flight",17,edge->sequence,true,120)->claimed,"the transfer owns its press");
            request.binding=*program::binding("flight",120);request.sequence=edge->sequence;request.step=fixture::observed.physics_step;
            request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
            request.face.owner.value=8;request.face.lip=true;request.face.guide.on=fault!=2 && fault!=5 && fault!=7;
            request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};
            auto pad=trigger;pad.buttons=0x4000;
            if(fault==4 || fault==5) {
                // The flip came first and its double tap window is still open.
                const auto before=fixture::requests;
                program::observe(0,pad,121,true);
                check(fixture::requests==before+1,"a flip before the transfer uses the actor");
                check(program::queue_air_motion("flight",request,122).empty()==(fault==4),"its double tap window refuses only an unguided start");
                continue;
            }
            const auto why=program::queue_air_motion("flight",request,122);
            check(why.empty(),"transfer queues");if(!why.empty()){std::cerr<<why<<"\n";continue;}
            program::execute_air_motion(3,125,air_writer);
            const auto before=fixture::requests;
            fixture::step(160);
            if(fault==3)++fixture::observed.airborne_episode;
            program::observe(0,pad,161,true);
            const auto status=program::status("flight");
            const bool gesture=fault==0 || fault==6;
            check((status->gesture.phase==program::GestureDelivery::Phase::releasing && status->gesture.native_id==2)==gesture,
                "only a guided flight plays the airborne gesture");
            if(fault<2 || fault>=6)check(fixture::requests==before,"no actor request is left waiting");
            if(fault<2 || fault==6) {
                unsigned calls{};
                fixture::step(193);program::observe(0,pad,194,true);
                check(pitch_pair(5,4,195,[](const skater_control::Frame&,const landing_pitch::Face&,void* n)noexcept {
                    ++*static_cast<unsigned*>(n);return true;},&calls),"the guide steers on while the flip has not started");
            }
        }
        fixture::catalog=saved;fixture::actor_trick.reset();program::cancel_all();
    }
    // A grab during a guided flight. Its record lasts to the ground, held or
    // not, so waiting for it would leave the board unturned at the wall.
    {
        namespace grab=skater_actions::grabs;
        for(unsigned fault=0;fault<9;++fault) {
            auto request=prepare();air_writer_calls=0;air_writer_fault=0;
            auto def=definition();def.capture_buttons=0x7000;def.capture_triggers=3;def.observe_motion=true;
            def.control_order={13,14,16,17};
            auto& rule=def.rules[0];rule.action=program::Action::grab;rule.grab="melon";rule.cancel_controls=0x39030;
            rule.pattern.steps[0].code=13;
            program::cancel_all();fixture::reset_frame();fixture::observed.flip_id=-1;fixture::delivery={};
            fixture::gesture_permitted=true;
            check(program::configure("flight",def,100).empty(),"guided grab configures");
            program::observe(0,neutral,100,true);fixture::step(110);program::observe(0,trigger,120,true);
            const auto edge=program::press("flight",17,0,false,120);
            check(edge && program::press("flight",17,edge->sequence,true,120)->claimed,"the grabbed transfer owns its press");
            request.binding=*program::binding("flight",120);request.sequence=edge->sequence;request.step=fixture::observed.physics_step;
            request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
            request.face.owner.value=8;request.face.lip=true;request.face.guide.on=true;
            request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};
            check(program::queue_air_motion("flight",request,122).empty(),"grabbed transfer queues");
            program::execute_air_motion(3,125,air_writer);
            // 1: RT stays down, and the grab changes the native mode under it.
            const auto rt=fault==1?trigger:neutral;
            auto pad=rt;pad.buttons=0x2000;
            fixture::step(160);
            const auto before=grab::requests;
            program::observe(0,pad,161,true);
            check(grab::requests==before+1 && grab::holding,"B still grabs in a guided flight");
            fixture::gesture_permitted=false;
            if(fault==1){fixture::observed.mode=1;++fixture::observed.mode_generation;}
            if(fault==2)++fixture::observed.airborne_episode;
            if(fault==3)fixture::observed.contacts=0x4000;
            if(fault==4)fixture::actor_permitted=false;
            if(fault==5)fixture::observed.flip_id=1;
            if(fault==8)fixture::observed.flip_id=2;
            unsigned calls{};
            const auto step=[&](std::uint64_t now) {
                return pitch_pair(5,4,now,[](const skater_control::Frame&,const landing_pitch::Face&,void* n)noexcept {
                    ++*static_cast<unsigned*>(n);return true;},&calls);
            };
            fixture::step(193);
            if(fault!=4)program::observe(0,pad,194,true);
            const bool steers=fault<2 || fault>5;
            check(step(195)==steers,"the guide steers on through our own held grab only");
            if(!steers){fixture::actor_permitted=true;fixture::gesture_permitted=true;continue;}
            check(grab::holding,"the guide does not end the grab");
            if(fault==6)pad.buttons=0x3000; // A cancels the grab, never the crossing.
            else pad=rt;
            fixture::step(226);program::observe(0,pad,227,true);
            check(!grab::holding,"the grab lets go");
            if(fault==6)fixture::gesture_permitted=true;
            check(step(228),"the guide steers on after the grab");
            fixture::gesture_permitted=true;
            fixture::step(259);program::observe(0,rt,260,true);
            check(step(261) && calls==3,"the guide lasts to the ground");
        }
        fixture::gesture_permitted=true;program::cancel_all();
    }
    // AC259 spineearlycombo4: a Manual thrown while the board still flips in a
    // guided flight. It waits for the ground, and the guide turns the board on.
    for(unsigned test=0;test<5;++test) {
        auto request=prepare();air_writer_calls=0;air_writer_fault=0;
        auto def=definition();def.capture_buttons=0x7000;def.capture_triggers=3;def.observe_motion=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& rule=def.rules[0];rule.action=program::Action::balance_rear;
        auto& pair=rule.pattern;pair.count=2;pair.opposed_axis=true;pair.window_ms=450;
        pair.inclusive_boundary=true;pair.required_tags=1;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
            input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        def.balance=skater_control::BalancePolicy{1200,1500,500,0xf030,0x9030,3,0};
        program::cancel_all();fixture::reset_frame();fixture::observed.flip_id=-1;fixture::delivery={};
        fixture::gesture_permitted=true;
        const auto refused=program::configure("flight",def,100);
        if(!refused.empty())std::cerr<<refused<<"\n";
        check(refused.empty(),"guided Manual configures");
        program::observe(0,neutral,100,true);fixture::step(110);program::observe(0,trigger,120,true);
        const auto edge=program::press("flight",17,0,false,120);
        check(edge && program::press("flight",17,edge->sequence,true,120)->claimed,"the transfer owns its press before a Manual");
        request.binding=*program::binding("flight",120);request.sequence=edge->sequence;request.step=fixture::observed.physics_step;
        request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
        request.face.owner.value=8;request.face.lip=true;request.face.guide.on=test!=2;
        request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};
        check(program::queue_air_motion("flight",request,122).empty(),"transfer before a Manual queues");
        program::execute_air_motion(3,125,air_writer);
        unsigned calls{};
        const auto step=[&](std::uint64_t now) {
            return pitch_pair(5,4,now,[](const skater_control::Frame&,const landing_pitch::Face&,void* n)noexcept {
                ++*static_cast<unsigned*>(n);return true;},&calls);
        };
        // 0: under a flip. 1: with the board already caught. 2: an ordinary
        // flight. 3: on the ground. 4: another flight.
        auto pad=neutral;
        fixture::step(160);if(test!=1)fixture::observed.flip_id=2;
        pad.left_y=20000;program::observe(0,pad,161,true);
        fixture::step(193);
        pad.left_y=-20000;program::observe(0,pad,194,true);
        const bool waits=test!=1 && test!=2;
        const auto held=[&] {auto out=pad;program::mask(0,out);return out.right_y;};
        const auto first=program::status("flight");
        check(first && first->balance.pending==(!waits),"a Manual waits for the flip in a guided flight only");
        if(waits)check(!held(),"the flip keeps the stick to itself");
        if(test!=2)check(step(195),"the guide steers on through a waiting Manual");
        if(test==2){program::cancel_all();continue;}
        fixture::step(226);
        if(waits)fixture::observed.flip_id=-1;
        if(test==3){fixture::observed.state=100;fixture::observed.mode=1;fixture::observed.airborne=false;fixture::observed.contacts=0xc000;}
        if(test==4)++fixture::observed.airborne_episode;
        program::observe(0,pad,227,true);
        const auto next=program::status("flight");
        if(test==3 || test==4) {
            check(!step(228),"a Manual cannot carry the guide past its flight");
            if(test==4)check(next && !next->requests,"nor wait into another flight");
            program::cancel_all();continue;
        }
        check(next && next->requests,"the caught board takes the Manual");
        check(held()!=0,"and leans for the landing");
        check(step(228) && calls==2,"the guide lasts to the ground under a Manual");
        fixture::step(259);program::observe(0,pad,260,true);
        check(step(261) && calls==3,"and on every step after");
        program::cancel_all();
    }
    // The rider's own spin reaches the guide, under a flip as well.
    for(unsigned test=0;test<8;++test) {
        auto request=prepare();air_writer_calls=0;air_writer_fault=0;
        request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
        request.face.owner.value=8;request.face.lip=true;request.face.guide.on=true;
        request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};
        check(program::queue_air_motion("flight",request,120).empty(),"spun transfer queues");
        program::execute_air_motion(3,125,air_writer);
        auto pad=neutral;
        if(test==1 || test==6)pad.buttons=0x100;
        if(test==2)pad.buttons=0x200;
        if(test==3)pad.buttons=0x300;
        if(test==4)pad.left_x=-32767;
        if(test==5)pad.left_x=9000;
        if(test==7)pad.left_x=32767;
        program::PitchTrace trace{};
        const auto step=[&](std::uint64_t now) {
            fixture::step(now);program::observe(0,pad,now+1,true);trace={};
            (void)program::execute_landing_pitch(5,4,now+2,program::PitchPass::prepare,
                [](const skater_control::Frame&,const landing_pitch::Face&,void*)noexcept{return true;},nullptr,&trace);
        };
        if(test==6)fixture::observed.flip_id=2;
        step(150);
        const float first=trace.spin;
        check(first==(test==1 || test==6?1.f:test==2?-1.f:0.f),"a shoulder spins at once, a stick does not");
        check(trace.flip==(test==6),"the guide is told of a flip");
        check(trace.spun==(first!=0),"the turn is remembered");
        step(183);step(216);step(249);step(282);
        check(trace.spin==(test==4?1.f:test==7?-1.f:first),"a held stick spins like a shoulder");
        if(test==6)fixture::observed.flip_id=-1;
        pad=neutral;step(315);
        check(trace.spin==0 && trace.spun==(test!=0 && test!=3 && test!=5),"letting go stops the spin, not the memory of it");
        // Only a real grab that is still held is one at touchdown.
        namespace grab=skater_actions::grabs;
        pad.buttons=0x2000;step(348);
        check(!trace.grab,"a press that grabbed nothing is no grab");
        grab::withdrawing=true;step(381);
        check(trace.grab,"the guide is told of a held grab");
        pad=neutral;step(414);
        check(!trace.grab,"a grab let go in time is over, whatever the game's flag says");
        grab::withdrawing=false;program::cancel_all();
    }
    // A guided transfer owns every step of its flight. Later presses are
    // tricks or the landing Revert. Contact or another rider always ends it.
    // A flip turns the board on top; only the launch's own pop is waited for.
    for(const float leaned:{0.f,.1305f,.25f})for(unsigned fault=0;fault<19;++fault) {
        auto request=prepare();air_writer_calls=0;air_writer_fault=0;
        request.face={{45.8f,53,68.4f},{.6f,0,.8f},{1,2,3},{}};
        request.face.owner.value=8;request.face.lip=true;request.face.guide.on=true;
        request.redirect_clear=true;request.limits={.05f,.00001f,1.5f,.25f};
        if(fault==1)request.redirect_clear=false;
        if(fault==2)request.face.lip=false;
        request.face.normal={.6f*std::sqrt(1-leaned*leaned),leaned,.8f*std::sqrt(1-leaned*leaned)};
        if(fault==3)request.face.guide.lever=2;
        const auto refused=program::queue_air_motion("flight",request,120);
        if(fault>=1 && fault<=3) {
            check(!refused.empty(),"guided transfer needs a clear, verified lip and bounded tuning");
            continue;
        }
        check(refused.empty(),"guided transfer queues");
        program::execute_air_motion(3,125,air_writer);
        check(program::air_motion_receipt("flight")->state==program::AirMotionReceipt::State::submitted &&
            air_writer_calls==1 && program::landing_pitch_armed(5),"guided transfer needs no launch profile");
        unsigned calls{};
        const auto step=[&](std::uint64_t now) {
            return pitch_pair(5,4,now,[](const skater_control::Frame&,const landing_pitch::Face& f,void* n)noexcept {
                ++*static_cast<unsigned*>(n);return f.guide.on;
            },&calls);
        };
        check(step(127) && !step(128) && calls==1,"guided transfer drives once per physics step");
        std::uint64_t now=160;fixture::step(now);
        if(fault==4){auto pad=trigger;pad.buttons=0x4000;program::observe(0,pad,now,true);}
        if(fault==5){program::observe(0,neutral,now,true);program::observe(0,trigger,now+1,true);}
        if(fault==6)fixture::observed.flip_id=1;
        if(fault==14)fixture::observed.flip_id=2;
        if(fault==17)fixture::observed.flip_id=31;
        if(fault==18)fixture::observed.flip_id=16;
        if(fault==7){fixture::observed.contacts=0x4000;}
        if(fault==8)++fixture::observed.owner_generation;
        if(fault==9)++fixture::observed.airborne_episode;
        if(fault==10)fixture::observed.rail_family=true;
        if(fault==11)fixture::gesture_permitted=false;
        if(fault==12)program::release("flight");
        // A drop from a high roof can take several seconds.
        if(fault==13 || fault==15 || fault==16){
            now=fault==13?125+dingosdk::transfer_guide::longest_flight_ms:fault==15?2600:4000;fixture::step(now);program::observe(0,trigger,now,true);}
        const bool drove=step(now+2);
        const bool continues=fault==0 || fault==4 || fault==5 || fault==14 || fault==15 || fault==16 || fault==17;
        const bool suspended=fault==6 || fault==11 || fault==18;
        check(drove==continues,"only an uninterrupted flight keeps its guide");
        check(program::landing_pitch_armed(5)==(continues || suspended),"a trick suspends, a landing ends");
        fixture::gesture_permitted=true;
        if(suspended) {
            fixture::observed.flip_id=-1;fixture::step(now+34);program::observe(0,trigger,now+34,true);
            check(step(now+36),"guide resumes after the trick");
        }
    }
    for(unsigned fault=0;fault<13;++fault) {
        auto request=prepare();air_writer_fault=0;
        request.face=face;
        if(fault==1)request.face.owner={};
        if(fault==2)request.face.normal={0,1,0};
        if(fault==3)request.face.normal={-.48f,.6f,-.64f};
        if(fault==4)request.face.point[0]+=5;
        if(fault==5)air_writer_fault=1;
        check(program::queue_air_motion("flight",request,120).empty(),"pitch query queues original velocity");
        unsigned calls{};
        const auto pitch=[&](std::uint64_t now,std::uintptr_t rig=5) {
            return pitch_pair(rig,4,now,[](const skater_control::Frame&,
                    const landing_pitch::Face& measured,void* context) noexcept {
                ++*static_cast<unsigned*>(context);return measured.owner.value==8;
            },&calls);
        };
        check(!pitch(122),"query cannot orient before native flight submission");
        program::execute_air_motion(3,125,air_writer);
        check(!pitch(126,6),"a different skater cannot consume a landing");
        if(fault==6)program::release("flight");
        if(fault==7)fixture::observed.contacts=0xc000;
        if(fault==8)fixture::observed.flip_id=3;
        if(fault==9)++fixture::observed.airborne_episode;
        if(fault==10) {program::observe(0,neutral,126,true);program::observe(0,trigger,127,true);}
        if(fault==11)fixture::actor_permitted=false;
        const bool accepted=pitch(fault==12?1626:128);
        check(accepted==(fault==0) && calls==(fault==0?1u:0u) && !pitch(129),
            "pitch requires exact measured RT flight and survives at most once per physical step");
        fixture::actor_permitted=true;
    }
    for(float sign:{-1.f,1.f})for(float rate:{30.f,60.f,120.f}) {
        using namespace game::orientation_target;
        Matrix supplied{sign,0,0,7,0,1,0,8,0,0,sign,9,21,22,23,1};
        auto current=supplied;
        const landing_pitch::Vec pos{45,55,67},velocity{4,-6,5};
        for(unsigned i=0;i<unsigned(rate);++i) {
            Matrix out{};
            check(landing_pitch::propose(face,pos,velocity,current,supplied,1/rate,1.45f,out) &&
                basis_valid(out) && out[3]==7 && out[7]==8 && out[11]==9 &&
                out[12]==21 && out[13]==22 && out[14]==23 && out[15]==1,
                "pitch preserves all native translation and SIMD lanes");
            const auto q=quaternion(compose_basis(inverse_basis(current),out));
            check(2*std::acos(std::clamp(q[3],0.,1.))<=2.5/rate+.00001,"bounded per-step pitch");
            current=out;
        }
        check(std::abs(current[9]+.8f*sign)<.001f && std::abs(current[8]-.36f*sign)<.001f &&
            std::abs(current[10]-.48f*sign)<.001f && std::abs(current[5]-.6f)<.001f,
            "turns downhill on an oblique face while preserving regular and fakie travel");
        Matrix out{},leading{};
        check(interpolate(supplied,current,.35,leading) &&
            landing_pitch::propose(face,pos,velocity,supplied,leading,1/rate,1.45f,out) &&
            error(out,current)<error(leading,current) && error(out,leading)<=2.5f/rate+.0001f,
            "a faster native turn keeps its progress plus one bounded pitch correction");
        check(!landing_pitch::propose(face,pos,{4,1,5},current,supplied,1/rate,1.45f,out) &&
            !landing_pitch::propose(face,pos,{4,-1,-5},current,supplied,1/rate,1.45f,out) &&
            !landing_pitch::propose(face,pos,velocity,current,supplied,1/rate,.1f,out) &&
            !landing_pitch::propose(face,{42,58,72},velocity,current,supplied,1/rate,1.45f,out),
            "rising, cross-ramp, expired orientation budget and off-path samples stay native");
    }
    // A physical hold will reuse this controller authority across its own
    // independently validated contact return. Transport never invents an action.
    for(unsigned fault=0;fault<14;++fault) {
        auto request=prepare();auto expected=request.binding;
        const auto before_requests=fixture::requests;
        std::uint32_t conflicts{};
        auto now=125u;
        if(fault==1)++expected.session;
        if(fault==2)++expected.epoch;
        if(fault==3)++expected.owner_generation;
        if(fault==4)++expected.controller;
        if(fault==5)++expected.owner.core;
        if(fault==6)conflicts=1u<<17;
        if(fault==7)conflicts=0x40000u;
        if(fault==8)program::release("flight");
        if(fault==9)program::tick(121,false);
        if(fault==10)fixture::gesture_permitted=false;
        if(fault==11)fixture::action_published=false;
        if(fault==12)now=120+input::PadOutputs::lifetime_ms;
        if(fault==13) {
            fixture::observed.state=100;fixture::observed.airborne=false;
            fixture::observed.contacts=0xc000;fixture::observed.action_generation++;
        }
        const auto authority=program::motion_authority(expected,conflicts,now);
        check(authority.has_value()==(fault==0 || fault==11 || fault==13),
            "native motion controller authority cannot survive changed binding, conflicts or OFF");
        if(authority) {
            check(authority->binding==request.binding && authority->input.at==120 &&
                authority->input.pad.right_trigger==255 && authority->transport.owner==expected.owner,
                "motion authority copies original controller identity and timestamp without renewal");
            check(authority->action.valid==(fault!=11),
                "transport-only publication gap remains explicitly unavailable for native actions");
            if(fault==13)check(authority->action.state==100 && !authority->action.airborne,
                "original ground publication is returned unchanged for independent hold-continuity validation");
        }
        check(fixture::requests==before_requests,"authority observation cannot submit a native actor");
        fixture::gesture_permitted=true;fixture::action_published=true;
    }
    // The release corridor starts with one incoming step. Duplicate
    // callbacks on that step must not consume the only velocity attempt.
    for(unsigned fault=0;fault<6;++fault) {
        auto request=prepare();air_writer_calls=0;air_writer_fault=0;
        request.face=face;request.face.lip=true;request.redirect_clear=true;
        request.limits={.033334f,.00001f,.45f,.05f};
        check(program::queue_air_motion("flight",request,120).empty(),"release interval queues once");
        using State=program::AirMotionReceipt::State;
        for(auto at:{121u,122u}) {
            program::execute_air_motion(3,at,air_writer);
            const auto pending=program::air_motion_receipt("flight");
            check(pending && pending->sequence==request.sequence && pending->state==State::pending &&
                !air_writer_calls,"source-step callbacks preserve the original unwritten release");
        }
        if(fault==1)program::cancel_air_motion("flight",123,request.sequence);
        if(fault==2)fixture::gesture_permitted=false;
        if(fault==3)fixture::observed.contacts=0x4000;
        if(fault!=4)fixture::step(130);
        if(fault==5)fixture::step(146);
        program::execute_air_motion(3,fault==4?request.valid_until:147,air_writer);
        program::execute_air_motion(3,149,air_writer);
        const auto final=program::air_motion_receipt("flight");
        check(final && final->state==State::refused && !air_writer_calls,
            "no release without original wheel history, owner, expiry or continuity");
        if(fault==4)check(std::string_view(final->reason)=="deadline","duplicate callbacks never renew expiry");
        fixture::gesture_permitted=true;
    }
    for(unsigned fault=0;fault<19;++fault) {
        auto request=prepare();air_writer_calls=0;air_writer_fault=0;
        check(program::queue_air_motion("flight",request,120).empty(),"bounded original flight request queues");
        check(air_writer_calls==0 && program::air_motion_receipt("flight")->state==
            program::AirMotionReceipt::State::pending,"client queue never executes native motion");
        if(fault==1)program::release("flight");
        if(fault==2)program::tick(121,false);
        if(fault==3)fixture::actor_permitted=false;
        if(fault==4){fixture::observed.state=100;fixture::observed.airborne=false;fixture::observed.contacts=0xc000;}
        if(fault==5)fixture::observed.flip_id=2;
        if(fault==6)++fixture::observed.owner_generation;
        if(fault==7)--fixture::observed.physics_step;
        if(fault==8)air_writer_fault=1;
        if(fault==9)air_writer_fault=2;
        if(fault==10){auto conflict=trigger;conflict.buttons=0x2000;program::observe(0,conflict,121,true);}
        if(fault==11) {
            program::observe(0,neutral,121,true);program::observe(0,trigger,122,true);
        }
        if(fault==12) {
            auto def=definition();def.capture_triggers=3;def.observe_motion=true;
            check(program::configure("flight",def,121).empty(),"new epoch retires queued native motion");
        }
        if(fault==13) {
            program::execute_air_motion(99,121,air_writer);
            check(air_writer_calls==0 && program::air_motion_receipt("flight")->state==
                program::AirMotionReceipt::State::pending,"other native core cannot execute or spend the local motion");
        }
        if(fault==16)program::cancel_air_motion("flight",124);
        if(fault==17)program::cancel_air_motion("foreign",124);
        if(fault==18) {
            program::tick(160,true);
            check(program::air_motion_receipt("flight")->state==program::AirMotionReceipt::State::refused,
                "client maintenance reports expiry without a physics callback");
        }
        const auto at=fault==14?160u:fault==15?271u:125u;
        program::execute_air_motion(3,at,air_writer);
        const bool success=fault==0 || fault==13 || fault==17;
        const auto result=program::air_motion_receipt("flight");
        check(success?(result && result->state==program::AirMotionReceipt::State::submitted &&
            result->sequence==request.sequence && result->at==at && result->velocity==request.velocity):
            (!result || result->state!=program::AirMotionReceipt::State::submitted),
            "only uninterrupted owned flight produces a submission receipt");
        if(result && result->state==program::AirMotionReceipt::State::refused)
            check(result->reason && std::string_view(result->reason)!="none","flight refusal retains a cause");
        check(air_writer_calls==((success || fault==8 || fault==9)?1u:0u),
            "invalid ownership or deadline reached the native writer");
        program::execute_air_motion(3,at+1,air_writer);
        check(air_writer_calls==((success || fault==8 || fault==9)?1u:0u),"native request replayed after completion or refusal");
        check(!program::queue_air_motion("flight",request,126).empty(),"retired input cannot rearm the native transaction");
        fixture::actor_permitted=true;
    }
    // AC14: a controller edge follows its source step. A full edge lifetime
    // would extend the separate snapshot lifetime; cap both, never renew either.
    {
        auto motion=prepare();
        program::PreparedMotionRequest request{motion.binding,motion.control,motion.sequence,
            motion.step,571,motion.cancel_controls}; // step110, physical press120
        check(program::queue_prepared_motion("flight",request,prepared_parameters(),120)==
            "original motion input has invalid observation timing","a contact motion ends 450 ms after its press");
        auto velocity=motion;velocity.valid_until=270;
        check(program::queue_air_motion("flight",velocity,120)==
            "original motion observation is unavailable","edge deadline cannot extend original motion age");
        request.valid_until=570;
        check(program::queue_prepared_motion("flight",request,prepared_parameters(),120).empty(),
            "the same original input queues within both independent deadlines");
    }
    for(unsigned fault=0;fault<12;++fault) {
        (void)prepare();
        const char* expected{};
        if(fault==0){program::tick(121,false);expected="native gameplay input is no longer permitted";}
        if(fault==1){program::observe(0,std::nullopt,121,true);expected="original controller input became unavailable";}
        if(fault==2){program::observe(0,neutral,119,true);expected="original controller timestamp ordering changed";}
        if(fault==3){fixture::step(121,60,true);expected="native physics reported a wipeout";}
        if(fault==4){++fixture::observed.owner_generation;program::tick(121,true);expected="native owner episode changed";}
        if(fault==5){program::release("flight");expected="native input was released";}
        if(fault==6 || fault==7) {
            fixture::observed.valid=false;
            fixture::binding_refusal=expected="native physics owner publication expired";
            if(fault==6)program::tick(121,true);
            else program::observe(0,neutral,121,true);
        }
        if(fault>=8) {
            // A secondary poll can revoke the selected slot during an
            // overlay, before the client observes gameplay focus again.
            if(fault==11)input::pad_outputs().release("flight");
            else {
                (void)input::pad_outputs().read(1,121,false);
                (void)input::pad_outputs().read(1,122,false);
            }
            expected=fault==11?"native controller output reservation was lost":
                "original controller input is no longer permitted";
            if(fault==10) {
                std::string reason;
                check(!program::status("flight",&reason) && reason==expected,"status before client maintenance");
            }
            if(fault==9)program::observe(0,neutral,123,true);
            else program::tick(123,true);
        }
        std::string why;
        check(!program::status("flight",&why) && why==expected,"program retains its exact ownership-loss reason");
        check(!program::status("unrelated",&why) && why.empty(),"another plugin cannot observe ownership-loss details");
        program::release("flight");
        check(!program::status("flight",&why) && why==expected,"repeated cleanup preserves the first revocation");
    }
    // Preserve the first refusal through the plugin boundary. This distinguishes
    // stale evidence from a competing native action without relaxing admission.
    for(unsigned fault=0;fault<5;++fault) {
        auto motion=prepare();
        program::PreparedMotionRequest request{motion.binding,motion.control,motion.sequence,
            motion.step,motion.valid_until,motion.cancel_controls};
        const char* expected{};
        auto at=120u;
        if(fault==0){at=160;expected="original motion input expired";}
        if(fault==1){++request.binding.epoch;expected="motion program binding changed";}
        if(fault==2){fixture::gesture_permitted=false;expected="native action service refused motion";}
        if(fault==3){request.step=999;expected="original motion observation is unavailable";}
        if(fault==4){fixture::observed.contacts=0xc000;expected="native motion requires unselected flight";}
        check(program::queue_prepared_motion("flight",request,prepared_parameters(),at)==expected,
            "contact rejection identifies the first unchanged admission boundary");
        const auto receipt=program::air_motion_receipt("flight");
        check(!receipt || receipt->state!=program::AirMotionReceipt::State::pending,
            "reported rejection never queues physical work");
        fixture::gesture_permitted=true;
    }
    // Both native operations share one reservation, watermark and cancellation
    // path. A callback from the other physics boundary must leave it untouched.
    for(unsigned fault=0;fault<20;++fault) {
        auto motion=prepare();
        program::PreparedMotionRequest request{motion.binding,motion.control,motion.sequence,
            motion.step,motion.valid_until,motion.cancel_controls};
        struct Capture {
            unsigned calls{};bool accept{true};
            program::PreparedMotionExecution execution{};
            std::uintptr_t rig{},caller{};
        } capture;
        const auto writer=+[](const program::PreparedMotionExecution& execution,
                std::uintptr_t rig,std::uintptr_t caller,void* user) noexcept {
            auto& result=*static_cast<Capture*>(user);
            ++result.calls;result.execution=execution;result.rig=rig;result.caller=caller;
            check(execution.parameters.hold_ms==160 && execution.parameters.response.vertical_speed==12.7f &&
                execution.parameters.geometry.motion.patch.half_width==.6096f,
                "original preparation receives immutable parameters from the same owned queue");
            return result.accept?program::PreparedMotionResult::submitted:program::PreparedMotionResult::refused;
        };
        auto invalid=prepared_parameters();invalid.hold_ms=1001;
        check(!program::queue_prepared_motion("flight",request,invalid,120).empty(),
            "invalid contact parameters cannot spend original input");
        auto parameters=prepared_parameters();
        check(program::queue_prepared_motion("flight",request,parameters,120).empty(),
            "original input queues a preparation reservation without a native write");
        parameters.hold_ms=200;parameters.response.vertical_speed=9;
        check(!program::queue_prepared_motion("flight",request,parameters,120).empty(),
            "a duplicate request cannot replace pending response parameters");
        check(!program::queue_air_motion("flight",motion,120).empty(),
            "trajectory cannot compete with the same program preparation reservation");
        program::cancel_air_motion("flight",120,request.sequence+1);
        check(program::air_motion_receipt("flight")->state==program::AirMotionReceipt::State::pending,
            "cleanup for another original input cannot cancel the pending contact operation");
        air_writer_calls=0;
        program::execute_air_motion(3,121,air_writer);
        check(!air_writer_calls && program::air_motion_receipt("flight")->state==
            program::AirMotionReceipt::State::pending,
            "post-velocity callback neither executes nor spends original-preparation work");
        if(fault==1)program::release("flight");
        if(fault==2)program::tick(121,false);
        if(fault==3)fixture::actor_permitted=false;
        if(fault==4){fixture::observed.state=100;fixture::observed.airborne=false;fixture::observed.contacts=0xc000;}
        if(fault==5)fixture::observed.flip_id=2;
        if(fault==6)++fixture::observed.owner_generation;
        if(fault==7)--fixture::observed.physics_step;
        if(fault==8)capture.accept=false;
        if(fault==9){auto conflict=trigger;conflict.buttons=0x2000;program::observe(0,conflict,121,true);}
        if(fault==10){program::observe(0,neutral,121,true);program::observe(0,trigger,122,true);}
        if(fault==11){auto def=definition();def.capture_triggers=3;def.observe_motion=true;
            check(program::configure("flight",def,121).empty(),"reconfigure cancels preparation reservation");}
        if(fault==12)program::cancel_air_motion("flight",124);
        if(fault==13)program::cancel_air_motion("foreign",124);
        if(fault==14)program::tick(160,true);
        if(fault>=17) {
            program::execute_prepared_motion(fault==17?99:3,fault==18?99:5,fault==19?0:77,121,writer,&capture);
            check(!capture.calls && program::air_motion_receipt("flight")->state==
                program::AirMotionReceipt::State::pending,
                "foreign core/rig or missing callsite cannot spend the local preparation");
        }
        const auto at=fault==15?160u:fault==16?271u:125u;
        program::execute_prepared_motion(3,5,77,at,writer,&capture);
        const bool accepted=fault==0 || fault==13 || fault>=17;
        const auto receipt=program::air_motion_receipt("flight");
        check(capture.calls==((accepted || fault==8)?1u:0u),
            "preparation writer requires unchanged native phase, captured input and ownership");
        check(accepted?(receipt && receipt->state==program::AirMotionReceipt::State::submitted):
            (!receipt || receipt->state!=program::AirMotionReceipt::State::submitted),
            "preparation submission never substitutes for a refused writer");
        if(capture.calls) {
            const auto& seen=capture.execution;
            check(seen.request.sequence==request.sequence && seen.request.step==request.step &&
                seen.request.valid_until==160 && seen.request.binding==request.binding &&
                seen.request.cancel_controls==request.cancel_controls && seen.source.step==2 &&
                seen.source.position==std::array<float,3>{44,55,66} && seen.source.velocity==fixture::motion_velocity &&
                seen.pressed_at==120 && seen.press_frame.owner==request.binding.owner &&
                seen.press_frame.sampled_at==110 && seen.input.known && seen.input.at==120 &&
                capture.rig==5 && capture.caller==77,
                "fixed preparation consumer receives immutable original request, motion and callsite");
        }
        program::execute_prepared_motion(3,5,77,at+1,writer,&capture);
        check(capture.calls==((accepted || fault==8)?1u:0u),"preparation cannot replay after writer failure or success");
        check(!program::queue_prepared_motion("flight",request,prepared_parameters(),126).empty(),
            "spent input cannot rearm the preparation after native refusal");
        fixture::actor_permitted=true;
    }
    for(const unsigned hz:{30u,60u,120u}) {
        const auto motion=prepare();
        program::PreparedMotionRequest request{motion.binding,motion.control,motion.sequence,
            motion.step,motion.valid_until,motion.cancel_controls};
        struct Waiting {
            unsigned calls{};
            std::uint64_t until{},original_step{};
        } waiting{0,request.valid_until,request.step};
        const auto query=+[](const program::PreparedMotionExecution& execution,
                std::uintptr_t,std::uintptr_t,void* user) noexcept {
            auto& value=*static_cast<Waiting*>(user);++value.calls;
            check(execution.request.valid_until==value.until && execution.source.step==value.original_step,
                "geometry wait cannot renew the edge deadline or replace the original motion source");
            return program::PreparedMotionResult::waiting;
        };
        check(program::queue_prepared_motion("flight",request,prepared_parameters(),120).empty(),"prepared query waits for actual geometry");
        for(unsigned at=121;at<160;at+=1000/hz) {
            fixture::step(at);
            program::execute_prepared_motion(3,5,77,at,query,&waiting);
            check(program::air_motion_receipt("flight")->state==program::AirMotionReceipt::State::pending,
                "no-contact query preserves the original buffered request without executing");
        }
        const auto count=waiting.calls;
        program::execute_prepared_motion(3,5,77,160,query,&waiting);
        check(count>0 && waiting.calls==count &&
            program::air_motion_receipt("flight")->state==program::AirMotionReceipt::State::refused,
            "30/60/120 Hz geometry waits stop at the same original deadline");
        check(!program::queue_prepared_motion("flight",request,prepared_parameters(),161).empty(),
            "query exhaustion cannot replay its consumed original input");
    }
    {
        auto motion=prepare();air_writer_calls=0;air_writer_fault=0;
        check(program::queue_air_motion("flight",motion,120).empty(),"trajectory reservation remains available");
        program::execute_prepared_motion(3,5,77,121,nullptr,nullptr);
        check(program::air_motion_receipt("flight")->state==program::AirMotionReceipt::State::pending,
            "AIR preparation cannot consume an unrelated velocity transaction");
        program::execute_air_motion(3,125,air_writer);
        check(air_writer_calls==1,"existing native trajectory still executes at its original boundary");
    }
    for(unsigned fault=0;fault<14;++fault) {
        auto request=prepare();air_writer_calls=0;
        if(fault==0)++request.binding.epoch;
        if(fault==1)++request.binding.controller;
        if(fault==2)++request.sequence;
        if(fault==3)request.step=999;
        if(fault==4)request.control=18;
        if(fault==5)request.valid_until=120;
        if(fault==6)request.valid_until=271;
        if(fault==7)request.velocity[0]=std::numeric_limits<float>::quiet_NaN();
        if(fault==8)request.velocity[0]=1000;
        if(fault==9)request.gravity=-1;
        if(fault==10)request.gravity=61;
        if(fault==11)request.limits.elapsed=.151f;
        if(fault==12)request.limits.position=-1;
        if(fault==13)request.cancel_controls=0x40000;
        check(!program::queue_air_motion("flight",request,120).empty(),"malformed original motion request admitted");
        program::execute_air_motion(3,125,air_writer);
        check(air_writer_calls==0,"rejected client request created native work");
    }
    program::cancel_all();
}
}
namespace {
void rolling_ollie_drop_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    using Phase=program::GestureDelivery::Phase;
    const auto saved=fixture::catalog;
    enum Fault {on_selector,on_idle,flick_live,duplicate_support,dynamic_surface,no_pop,selected,
        no_corridor,no_lip,boost,other_press,expired,nollie,kickflip,new_press,conflict,left_trigger,release_step,release_late,release_skip,release_direct,stale_direct};
    // Guided: the launch's record and the end of its flick no longer matter.
    for(const bool steered:{false,true})for(unsigned hz:{30u,60u,120u})for(auto fault:{on_selector,on_idle,flick_live,duplicate_support,
        dynamic_surface,no_pop,selected,no_corridor,no_lip,boost,other_press,expired,nollie,kickflip,
        new_press,conflict,left_trigger,release_step,release_late,release_skip,release_direct,stale_direct}) {
        const bool direct=fault==release_direct || fault==stale_direct;
        const bool unloading=fault==release_step || fault==release_late || fault==release_skip || direct;
        if(unloading && hz!=30)continue;
        if(steered && (unloading || fault==new_press || fault==boost || fault==kickflip))continue;
        const bool launched=fault==on_selector || fault==on_idle || (unloading && !direct) || fault==release_direct;
        const bool loose=steered && (fault==flick_live || fault==duplicate_support || fault==dynamic_surface || fault==no_pop || fault==nollie);
        const bool allowed=launched || loose;
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
        fixture::motion_available=true;fixture::publication_available=false;
        fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
        // The authored flick ends long before its 32-tick neutral tail.
        for(const auto id:std::array<std::uint8_t,2>{1,16})fixture::catalog->prepared.emplace_back(id,id==16,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{fault==flick_live?52u:24u,0,0},{56,0,0}});
        auto d=definition();d.observe_motion=d.observe_contacts=true;d.capture_triggers=3;
        d.capture_buttons|=0x1000;d.control_order.push_back(12);
        d.rules[0].action=program::Action::select_held;d.rules[0].pattern.required_tags=2;
        d.rules[0].pattern.steps[0].code=12;d.rules[0].decision_controls=0x10000;
        fixture::redirect_pose=true;fixture::redirect_up={0,1,0};
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned mode,int flip) {
            const bool ground=state==100 || state==103;
            skater_control::Sample value{true,state,mode};value.words[1]=ground?0xc000u:0u;
            const float seconds=1.f/static_cast<float>(hz);
            auto& c=contact_fixture::value;c={};
            if(ground && !(unloading && state==103 && at>=1200)) {
                c.known=true;c.publication=fault==duplicate_support?1:at;c.state=c.state_after=state;
                c.seconds=seconds;c.count=1;c.sampled_at=at;
                auto& hit=c.contacts[0];hit.identity_valid=hit.categories_known=hit.owner_known=true;
                hit.static_body=fault!=dynamic_surface;hit.world_group=hit.shape_group=1;hit.surface_revision=3;
                hit.normal={0,1,0};hit.point={0,3.25f,-2.4f};
            }
            fixture::redirect_position=ground?std::array{0.f,3.3f,-2.4f}:std::array{0.f,4.06f,-1.08f};
            fixture::motion_velocity={0,3.53f,3.56f};
            fixture::observed=native.observe(at,{1,2,3,4,5},value,{true,flip,6},false,seconds);
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,seconds,false});
        };
        input::PadOutput pad{};
        const auto sample=[&](std::uint64_t at,unsigned buttons) {
            pad.buttons=static_cast<std::uint16_t>(buttons);
            program::observe(0,pad,at,true);auto output=pad;program::mask(0,output);
        };
        publish(1000,100,1,-1);
        check(program::configure("drop",d,1000).empty(),"rolling Ollie and RT configure together");
        sample(1000,0);sample(1001,0x1000);
        const auto setup=program::status("drop");
        check(setup && program::decide("drop",{setup->gesture.press_sequence,0,setup->decision_dependency,
            0,fault==nollie?program::Action::nollie:program::Action::ollie},1002).empty(),"original rolling Ollie");
        sample(1002,0x1000);sample(1003,0);
        const auto scale=hz/30;
        std::uint64_t sequence{},pressed{};
        for(unsigned i=1;i<=12*scale;++i) {
            const auto at=1000+1000*i/hz;
            const unsigned state=i<4*scale?100:i<7*scale?(fault==no_pop?100:103):i<8*scale?200:201;
            const int actor=i<2*scale || (i>=12*scale && fault!=selected && fault!=kickflip)?-1:
                fault==nollie?16:fault==kickflip && i==12*scale?2:1;
            publish(at,state,i<2*scale?1:state==201?2:0,actor);
            if(i==(fault==on_idle?12:10)*scale){pad.right_trigger=255;pressed=at;}
            sample(at,fault==new_press && i==11*scale?0x1000:fault==conflict && i==12*scale?0x2000:0);
            if(at==pressed) {
                const auto press=program::press("drop",17,0,false,at);
                check(press && program::press("drop",17,press->sequence,true,at)->claimed,"original RT claimed");
                sequence=press->sequence;
            }
        }
        const auto now=fixture::observed.sampled_at+1;
        const auto bound=*program::binding("drop",now);
        program::AirMotionRequest velocity{bound,17,sequence,fixture::observed.physics_step,
            pressed+150,{0,3.2f,2.22f},9.81f,{.05f,.00001f,.3f,.25f},0xf030};
        velocity.face={{0,3.15f,0},{0,0,1},{1,2,3},{},true};velocity.face.owner.value=8;
        velocity.redirect_clear=fault!=no_corridor;
        if(unloading) {
            velocity.limits={.033334f,.00001f,1.5f*velocity.gravity/30,.05f};
            if(direct) {
                velocity.limits.elapsed=0;velocity.limits.position=.005f;
                velocity.velocity[1]=3.53f-1.5f;
            } else velocity.velocity[1]=3.53f-velocity.limits.velocity;
        }
        if(steered)velocity.face.guide={true,.70f,.30f,.12f,6.5f};
        if(fault==no_lip)velocity.face.lip=false;
        if(fault==boost)velocity.velocity[1]=5;
        if(fault==other_press)++velocity.sequence;
        if(fault==expired)velocity.valid_until=now;
        if(fault==left_trigger)velocity.control=16;
        const auto released=[] {return program::status("drop")->gesture.phase==Phase::releasing;};
        const auto prior=program::status("drop")->gesture.phase;
        check(fault==kickflip || (released() && !program::motion_authority(bound,0,now)),"no claim-only handoff");
        if(fault==stale_direct){publish(now+32,201,2,-1);sample(now+32,0);}
        const auto error=program::queue_air_motion("drop",velocity,fault==stale_direct?now+33:now);
        if(fault==stale_direct) {
            const auto receipt=program::air_motion_receipt("drop");
            check(error=="same-step motion source expired","the stale direct source reaches its own guard");
            check(released() && receipt && !receipt->sequence && receipt->state==program::AirMotionReceipt::State::none,
                "a stale direct plan cannot retire the Ollie or queue a writer");
            continue;
        }
        // A flick that still plays goes on by itself under the guide.
        const bool plays=!allowed || fault==flick_live;
        if(error.empty()!=allowed)std::cerr<<"steered "<<steered<<" fault "<<fault<<": "<<error<<"\n";
        check(error.empty()==allowed && program::status("drop")->gesture.phase==(plays?prior:Phase::delivered),
            "only a completed checked Ollie drop may retire neutral");
        air_writer_calls=0;
        const auto write=+[](const program::AirMotionExecution& e,std::array<float,3>& out)noexcept{
            ++air_writer_calls;out=e.request.velocity;
            if(e.request.limits.elapsed==0) {
                const auto pos=e.source.position;
                const body_motion::Sample live{pos,{0,3.12f,3.56f},e.source.seconds,e.frame.physics_step};
                return body_motion::rebase(e.source,live,out,e.request.gravity,e.request.limits) &&
                    program::landing_axle::direct_release(e,pos,live.velocity,out) && out==e.request.velocity;
            }
            if(e.request.limits.velocity>.30f) {
                check(e.released_ollie && e.frame.physics_step==e.source.step+1,"only one incoming interval");
                const body_motion::Sample live{{0,4.14f,-.96f},{0,2.77f,3.56f},e.source.seconds,e.frame.physics_step};
                const auto rebased=body_motion::rebase(e.source,live,out,e.request.gravity,e.request.limits);
                return rebased && program::landing_axle::released(e,live.position,live.velocity,out) &&
                    program::landing_axle::covers(e,live.position,out);
            }
            return true;
        };
        if(fault!=release_late)program::execute_air_motion(3,now+1,write);
        if(fault==release_direct) {
            program::execute_air_motion(3,now+2,write);
            check(program::air_motion_receipt("drop")->state==program::AirMotionReceipt::State::submitted,
                "a direct swept release neither waits nor changes the derivative");
        } else if(unloading) {
            check(!air_writer_calls && program::air_motion_receipt("drop")->state==
                program::AirMotionReceipt::State::pending,"incoming chord remains unwritten");
            publish(now+32,201,2,-1);sample(now+32,0);
            if(fault==release_skip){publish(now+65,201,2,-1);sample(now+65,0);}
            program::execute_air_motion(3,now+66,write);
            program::execute_air_motion(3,now+67,write);
            const auto receipt=program::air_motion_receipt("drop");
            const auto expected=fault==release_skip?program::AirMotionReceipt::State::refused:
                program::AirMotionReceipt::State::submitted;
            check(receipt && receipt->sequence==sequence && receipt->state==expected,
                "one witnessed deck release executes at the chord endpoint only");
            if(fault==release_skip){check(!air_writer_calls,"two intervals cannot publish");continue;}
        }
        check(air_writer_calls==(allowed?1u:0u),"checked Ollie drop executes once");
    }
    program::cancel_all();fixture::catalog=saved;fixture::redirect_pose=false;contact_fixture::value={};
}

// The ground press, its release and the fresh contact press share a button.
// A cleared native jump can still have a delivered right-stick tail.
void prepared_pop_handoff_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    using Phase=program::GestureDelivery::Phase;
    const auto saved=fixture::catalog;
    for(unsigned hz:{30u,60u,120u})for(int id:{1,16})for(unsigned fault=0;fault<9;++fault) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
        fixture::motion_available=true;fixture::publication_available=false;
        fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
        for(int jump:{1,16}) {
            const unsigned end=fault==1?52:18;
            fixture::catalog->prepared.emplace_back(static_cast<std::uint8_t>(jump),jump==16,
                skater_actions::NativeGestureContext::ground,
                std::vector<skater_actions::StickStep>{{0,0,-32767},{end,0,32767},{56,0,0}});
        }
        auto d=definition();d.observe_motion=true;d.capture_buttons|=0x1000;d.control_order.push_back(12);
        d.rules[0].action=program::Action::select_held;d.rules[0].pattern.required_tags=2;
        d.rules[0].pattern.steps[0].code=12;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned mode,int flip) {
            skater_control::Sample value{true,state,mode};value.words[1]=state==100?0xc000u:0u;
            const float seconds=1.f/static_cast<float>(hz);
            fixture::observed=native.observe(at,{1,2,3,4,5},value,{true,flip,6},false,seconds);
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,seconds,false});
        };
        input::PadOutput pad{};
        const auto sample=[&](std::uint64_t at,unsigned buttons) {
            pad.buttons=static_cast<std::uint16_t>(buttons);
            program::observe(0,pad,at,true);auto output=pad;program::mask(0,output);
        };
        publish(1000,100,1,-1);
        check(program::configure("pop-contact",d,1000).empty(),"pop and motion share one program");
        sample(1000,0);sample(1001,0x1000);
        const auto setup=program::status("pop-contact");
        check(setup && program::decide("pop-contact",{setup->gesture.press_sequence,0,setup->decision_dependency,0,
            id==1?program::Action::ollie:program::Action::nollie},1002).empty(),"original launch selected");
        sample(1002,0x1000);sample(1003,0);
        const auto scale=hz/30;
        for(unsigned i=1;i<=14*scale;++i) {
            const auto at=1000+1000*i/hz;
            const unsigned state=i<4*scale?100:i<7*scale?103:i<8*scale?200:201;
            publish(at,state,i<2*scale?1:state==201?2:0,i<2*scale || i>=13*scale?-1:id);
            sample(at,i>=9*scale && i<12*scale?0x1000:0);
        }
        const auto now=fixture::observed.sampled_at+20;
        sample(now,fault==2?0x5000:0x1000);
        const auto press=program::press("pop-contact",12,0,false,now);
        check(press && program::press("pop-contact",12,press->sequence,true,now)->claimed,
            "fresh unselected airborne press is independently claimed");
        const auto binding=program::binding("pop-contact",now);
        check(binding.has_value(),"fresh contact keeps the program binding");
        const auto bound=*binding;
        const auto releasing=[&]{return program::status("pop-contact")->gesture.phase==Phase::releasing;};
        check(releasing() && !program::motion_authority(bound,0,now),"observation cannot retire a pop");
        program::PreparedMotionRequest request{bound,12,press->sequence,fixture::observed.physics_step,now+100,0x3e330};
        if(fault==3)--request.sequence;
        if(fault==4)++request.step;
        if(fault==5)request.valid_until=now;
        if(fault==6)fixture::gesture_permitted=false;
        if(fault==7)++fixture::observed.selection_object;
        if(fault==8)++fixture::observed.airborne_episode;
        const program::AirMotionRequest velocity{bound,12,press->sequence,fixture::observed.physics_step,
            now+100,{5,3,6},9,{.05f,.00001f,.3f,.25f},0x3e330};
        check(!program::queue_air_motion("pop-contact",velocity,now).empty() && releasing(),
            "a velocity request cannot retire a released pop");
        const auto error=program::queue_prepared_motion("pop-contact",request,prepared_parameters(),now);
        fixture::gesture_permitted=true;
        if(fault) {
            check(!error.empty() && releasing(),"incomplete pop or invalid request cannot change gesture ownership");
            continue;
        }
        if(!error.empty())std::cerr<<error<<'\n';
        check(error.empty() && program::status("pop-contact")->gesture.phase==Phase::delivered,
            "claimed contact can take over from its own completed jump");
        const auto writer=+[](const program::PreparedMotionExecution&,std::uintptr_t,std::uintptr_t,void*) noexcept {
            return program::PreparedMotionResult::submitted;
        };
        program::execute_prepared_motion(3,5,77,now+1,writer,nullptr);
        check(program::air_motion_receipt("pop-contact")->state==program::AirMotionReceipt::State::submitted &&
            !program::queue_prepared_motion("pop-contact",request,prepared_parameters(),now+2).empty(),
            "contact reaches the writer once without replaying the edge");
    }
    program::cancel_all();fixture::catalog=saved;
}
void prepared_followup_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    using Receipt=prepared_contact_motion::Receipt;
    const auto saved_catalog=fixture::catalog;
    for(const unsigned rate:{30u,60u,120u})for(const bool nollie:{false,true})
        for(const bool retired:{false,true})for(unsigned fault=0;fault<18;++fault) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
        fixture::motion_available=true;fixture::motion_missing=fixture::motion_state_mismatch=fixture::motion_owner_changed=false;
        fixture::motion_state_override=0;fixture::root_missing=fixture::root_nonfinite=fixture::publication_available=false;
        fixture::actor_fault=0;fixture::delivery={};fixture::actor_trick.reset();
        fixture::observed.flip_id=-1;
        const auto* identity=program::flip_identity(program::Action::kickflip);
        const auto id=nollie?identity->nollie:identity->ordinary;
        fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
        fixture::catalog->prepared.emplace_back(identity->ordinary,false,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,-20000,-24000},{18,23000,24000},{21,0,0},{55,0,0}});
        fixture::catalog->prepared.back().held_air_steps={{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}};
        if(nollie)fixture::catalog->prepared.emplace_back(id,true,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,-20000,-24000},{18,23000,24000},{21,0,0},{55,0,0}});
        if(fault==8) {
            fixture::catalog->prepared.back().air_steps.clear();
            fixture::catalog->prepared.back().ready_air_steps.clear();
        }
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        def.capture_buttons|=0x2000;def.control_order.push_back(13);
        def.rules[0].repeat_limit=2;def.rules[0].repeat_ms=200;def.rules[0].cancel_controls=0x2000;
        check(program::configure("contact-followup",def,100).empty(),"contact follow-up configures existing native catalog");
        input::PadOutput pad{};
        program::observe(0,pad,100,true);fixture::step(110,rate);
        pad.right_trigger=255;program::observe(0,pad,120,true);
        const auto press=program::press("contact-followup",17,0,false,120);
        check(press.has_value(),"contact uses an original captured trigger");
        check(program::press("contact-followup",17,press->sequence,true,120)->claimed,"contact owns its original edge");
        const auto binding=*program::binding("contact-followup",120);
        program::PreparedMotionRequest request{binding,17,press->sequence,fixture::observed.physics_step,160,0x2000};
        check(program::queue_prepared_motion("contact-followup",request,prepared_parameters(),120).empty(),
            "physical contact uses production preparation queue");
        const auto writer=+[](const program::PreparedMotionExecution&,std::uintptr_t,std::uintptr_t,void*) noexcept {
            return program::PreparedMotionResult::submitted;
        };
        program::execute_prepared_motion(3,5,77,125,writer,nullptr);
        check(program::air_motion_receipt("contact-followup")->state==program::AirMotionReceipt::State::submitted,
            "preparation submission is distinct from physical completion");
        motion_receipt_fixture::binding=binding;
        motion_receipt_fixture::value={Receipt::State::released,press->sequence,9,125,135,fixture::observed};
        auto& receipt=motion_receipt_fixture::value;
        if(fault==1)receipt.state=Receipt::State::holding;
        if(fault==2)receipt.state=Receipt::State::cancelled;
        if(fault==3)receipt.finished_at=141;
        if(fault==4)receipt.finished_at=124;
        if(fault==5)++receipt.sequence;
        if(fault==6)++receipt.frame.airborne_episode;
        if(fault==7)++motion_receipt_fixture::binding.session;
        if(fault==9)receipt.started_at=0;
        if(fault==10)receipt.contact=0;
        if(fault==11)++receipt.frame.owner_generation;
        if(fault==12)receipt.frame.stance_and_push^=0x20;
        fixture::observed.flip_id=retired?-1:nollie?16:1;
        if(retired)fixture::actor_trick=nollie?16:1;
        pad.right_trigger=0;program::observe(0,pad,136,true);fixture::step(139,rate);
        const auto native_requests=fixture::requests;
        pad.buttons=0x4000;program::observe(0,pad,140,true);
        const bool admitted=fault==0 || fault>=13;
        auto status=program::status("contact-followup");
        check(status && status->requests==(admitted?1u:0u) && fixture::requests==native_requests,
            "only completed same-owner contact admits authored AIR input, never the expired launch evaluator");
        if(admitted)check(status->gesture.native_id==id && status->gesture.pressed_at==140 &&
            status->gesture.press_sequence && !status->gesture.release_sequence,
            "air gesture preserves exact native identity and original press without inventing release");
        // Refused receipts cannot turn the same held X into a later request. Only a
        // press made while the wall still held the rider waits for the end of that hold.
        const bool held_press=fault==1;
        receipt.state=Receipt::State::released;receipt.finished_at=held_press?140:135;
        program::observe(0,pad,141,true);
        check(program::status("contact-followup")->requests==(admitted || held_press?1u:0u),"receipt recovery cannot replay a consumed press");
        if(fault==13)program::release("contact-followup");
        if(fault==14){fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.contacts=0xc000;}
        if(fault==15)++fixture::observed.airborne_episode;
        if(fault==16)pad.buttons|=0x2000;
        if(fault==17)fixture::gesture_permitted=false;
        bool saw_setup{},saw_endpoint{};
        for(unsigned index=0;index<40;++index) {
            const auto at=150u+index*1000u/rate;
            if(at>=220)pad.buttons=static_cast<std::uint16_t>(pad.buttons&~0x4000u);
            fixture::step(at,rate);program::observe(0,pad,at,true);
            auto output=pad;program::mask(0,output);
            saw_setup=saw_setup || output.right_y==-24000;
            saw_endpoint=saw_endpoint || output.right_y==24000;
            if((!admitted && !held_press) || fault>=13)check(!output.right_x && !output.right_y,
                "refused/cancelled AIR gestures do not emit deferred native stick input");
        }
        if(fault==0) {
            status=program::status("contact-followup");
            check(saw_setup && saw_endpoint && status &&
                status->gesture.phase==program::GestureDelivery::Phase::delivered,
                "same native authored setup/flick completes at 30/60/120 Hz");
            check(status->requests==1 && fixture::requests==native_requests,
                "completed AIR input is not another jump or claimed native actor acceptance");
            // A release during playback remains the physical release; output
            // scheduling never synthesizes it or restarts the authored flick.
            if(status->gesture.release_sequence)check(status->gesture.released_at>=220,
                "AIR gesture release provenance comes only from original physical input");
        }
    }
    program::cancel_all();fixture::catalog=saved_catalog;fixture::gesture_permitted=true;
    motion_receipt_fixture::value={};motion_receipt_fixture::binding={};
}
}
namespace {
void pending_shoulder_successor_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    for(unsigned hz:{30u,60u,120u})for(unsigned side:{8u,9u})for(unsigned fault=0;fault<30;++fault) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
        fixture::publication_available=false;fixture::diagnostic_active=false;
        const auto saved=fixture::catalog;
        fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
        fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{21,0,0},{56,0,0}});
        fixture::catalog->prepared.emplace_back(std::uint8_t{16},true,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,32767},{18,0,-32767},{21,0,0},{56,0,0}});
        auto d=definition();d.capture_buttons|=0x1300;d.control_order={14,12,8,9,16,17};
        d.air_sticks={{8,-31783,0,12,250,120,0x30230},{9,31783,0,12,250,120,0x30130}};
        d.rules[0].action=program::Action::select_held;d.rules[0].pattern.required_tags=2;
        d.rules[0].pattern.steps[0].code=12;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned mode,bool dispatch=true) {
            skater_control::Sample value{true,state,mode};value.words[1]=state==100?0xc000u:0u;
            fixture::observed=native.observe(at,{1,2,3,4,5},value,{true,state==100?-1:1,6},false,1.f/static_cast<float>(hz));
            fixture::diagnostic_sample=value;fixture::diagnostic_clock=at;
            if(dispatch && fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/static_cast<float>(hz),false});
        };
        const std::uint64_t step=1000/hz,pop=1000+3*step,edge_at=pop+1,confirmation=pop+step;
        publish(1000,100,1);const auto configured=program::configure("pending-successor",d,1000);
        if(!configured.empty())std::cerr<<configured<<char(10);
        check(configured.empty(),"pending successor configures");
        fixture::diagnostic_active=true;input::PadOutput pad{};pad.left_x=1234;
        program::observe(0,pad,1000,true);pad.buttons=0x1000;program::observe(0,pad,1001,true);
        const auto setup=program::status("pending-successor");
        check(program::decide("pending-successor",{setup->gesture.press_sequence,0,setup->decision_dependency,0,program::Action::ollie},1002).empty(),"own pop selected");
        auto output=pad;program::mask(0,output);pad.buttons=0;program::observe(0,pad,1003,true);
        for(unsigned i=1;i<=2;++i) {publish(1000+i*step,100,1);program::observe(0,pad,1000+i*step,true);output=pad;program::mask(0,output);}
        publish(pop,200,0,false);fixture::diagnostic_sample.crouch_mode=2;fixture::diagnostic_clock=edge_at;
        pad.buttons=static_cast<std::uint16_t>(1u<<side);program::observe(0,pad,edge_at,true);output=pad;program::mask(0,output);
        const auto original=program::press("pending-successor",side,0,false,edge_at);
        check(original && !original->origin.valid && output.left_x==1234,"mode-gap original stays uncorrelated without steering");
        fixture::listener({fixture::rider,{},{},fixture::observed,pop,1.f/static_cast<float>(hz),false});
        std::uint64_t gap_at=edge_at+1;
        if(fault==1 || fault==26) {
            publish(confirmation,201,2,false);gap_at=confirmation-1;
            if(fault==26)fixture::diagnostic_sample.state=200;
        } else {
            fixture::diagnostic_sample.state=201;fixture::diagnostic_clock=gap_at;
        }
        if(fault==2)fixture::diagnostic_sample.state=202;
        if(fault==3)fixture::diagnostic_sample.words[1]=0x4000;
        if(fault==4)fixture::diagnostic_sample.words[0]=0x20;
        if(fault==5)fixture::diagnostic_sample.valid=false;
        if(fault==6)++fixture::rider.entity;
        if(fault==7)++fixture::observed.owner_generation;
        if(fault==8)++fixture::observed.airborne_episode;
        if(fault==9)fixture::observed.stance_and_push=0x20;
        if(fault==10)fixture::observed.contacts=0x4000;
        if(fault==11)++fixture::observed.selection_generation;
        if(fault==12)++fixture::observed.selection_object;
        if(fault==13)++fixture::observed.action_generation;
        if(fault==14)++fixture::observed.mode_generation;
        if(fault==15)++fixture::observed.air_departure;
        if(fault==16)fixture::diagnostic_clock=fixture::observed.sampled_at-1;
        if(fault==17)fixture::diagnostic_clock=gap_at=edge_at+151;
        if(fault==18)pad.buttons=0;
        if(fault==19)pad.buttons=0x300;
        if(fault==20)program::tick(gap_at,false);
        if(fault==21)fixture::gesture_permitted=false;
        if(fault==22)fixture::listener({fixture::rider,{},{},fixture::observed,gap_at,1.f/static_cast<float>(hz),true});
        if(fault==23)fixture::observed.airborne_started_at++;
        if(fault==24)fixture::observed.flip_id=2;
        if(fault==25)fixture::observed.physics_step+=2;
        if(fault==27)fixture::diagnostic_sample.crouch_mode=0;
        if(fault==28)fixture::observed.flip_known=false;
        if(fault==29)fixture::observed.rail_family=true;
        if(fault==1 || fault==26)program::tick(gap_at,true);
        else program::observe(0,pad,gap_at,true);
        output=pad;program::mask(0,output);
        check(output.left_x==1234,"pending successor never emits from uncorrelated or future evidence");
        fixture::rider={1,2,3,4,5};fixture::gesture_permitted=true;
        pad.buttons=fault==18?0:fault==19?0x300:static_cast<std::uint16_t>(1u<<side);
        if(fault!=1 && fault!=26)publish(confirmation,201,2,false);
        else fixture::diagnostic_sample.state=201;
        fixture::diagnostic_clock=confirmation;
        fixture::listener({fixture::rider,{},{},fixture::observed,confirmation,1.f/static_cast<float>(hz),false});
        const auto resume_at=fault==17?gap_at+1:confirmation;
        fixture::diagnostic_clock=resume_at;program::observe(0,pad,resume_at,true);output=pad;program::mask(0,output);
        const bool admitted=fault==0 || fault==1;
        if(output.left_x!=(admitted?(side==8?-31783:31783):1234))std::cerr<<"pending successor rate="<<hz<<" side="<<side<<" fault="<<fault<<" output="<<output.left_x<<'\n';
        check(output.left_x==(admitted?(side==8?-31783:31783):1234),"only bounded same-jump successor preserves the original shoulder");
        if(admitted) {
            const auto unchanged=program::press("pending-successor",side,original->sequence,false,resume_at);
            check(unchanged && unchanged->at==edge_at && !unchanged->origin.valid,"successor does not repair or retime original history");
            check(program::status("pending-successor")->requests==1,"shoulder continuation creates no launch request");
        }
        program::cancel_all();fixture::diagnostic_active=false;fixture::catalog=saved;
    }
}
}
namespace {
void rail_mode_witness_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    const auto saved=fixture::catalog;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    for(std::uint8_t id:{std::uint8_t{1},std::uint8_t{16}}) {
        fixture::catalog->prepared.emplace_back(id,id==16,skater_actions::NativeGestureContext::from_grind,
            std::vector<skater_actions::StickStep>{{0,0,-20000},{18,0,22000},{21,0,0},{56,0,0}});
        fixture::catalog->prepared.emplace_back(id,id==16,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,-20000},{18,0,22000},{21,0,0},{56,0,0}});
    }
    const auto run=[&](unsigned hz,unsigned before_mode,unsigned live_mode,unsigned order,unsigned fault,bool nollie=false,unsigned confirmed_mode=3) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
        fixture::publication_available=false;fixture::diagnostic_active=false;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned mode) {
            skater_control::Sample value{true,401,mode};
            fixture::observed=native.observe(at,{1,2,3,4,5},value,{true,-1,6},false,1.f/static_cast<float>(hz));
            fixture::diagnostic_sample=value;fixture::diagnostic_clock=at;
        };
        const auto dispatch=[&](const skater_control::Frame& value) {
            fixture::listener({fixture::rider,{},{},value,value.sampled_at,1.f/static_cast<float>(hz),false});
        };
        auto config=definition();config.control_order={12,14};config.capture_buttons=0x5000;
        auto& rule=config.rules[0];rule.action=nollie?program::Action::nollie:program::Action::ollie;
        rule.pattern.required_tags=4;rule.pattern.steps[0].code=12;
        if(fault==1)rule.pattern.required_tags=2;
        if(fault==2)rule.action=program::Action::select_held;
        if(fault==27 || fault==28) {rule.pattern.window_ms=22;rule.pattern.inclusive_boundary=fault==28;}
        publish(1000,before_mode);
        const auto error=program::configure("rail-witness",config,1000);
        if(fault==2) {check(!error.empty(),"script-selected rail setup remains unsupported");return;}
        check(error.empty(),"private rail witness configures fixed native recipes");
        fixture::diagnostic_active=true;input::PadOutput pad{};
        program::observe(0,pad,1000,true);
        publish(1030,before_mode);
        const auto origin=fixture::observed;
        if(order==0)dispatch(origin);
        fixture::diagnostic_sample.crouch_mode=live_mode;fixture::diagnostic_clock=1041;
        if(fault==3)fixture::diagnostic_sample.state=403;
        if(fault==4)fixture::diagnostic_sample.words[1]=0x4000;
        if(fault==5)fixture::diagnostic_sample.words[0]=0x20;
        if(fault==6)fixture::diagnostic_sample.valid=false;
        if(fault==7)fixture::observed.selection_object=0;
        if(fault==8)fixture::observed.selection_generation=0;
        if(fault==9)fixture::gesture_permitted=false;
        if(fault==10)fixture::observed.sampled_at=1042;
        if(fault==29)fixture::diagnostic_sample.crouch_mode=3;
        pad.buttons=0x1000;program::observe(0,pad,1041,true);
        auto out=pad;program::mask(0,out);
        // Invalid or future samples revoke the binding. There is no status to dereference.
        const auto pending=program::status("rail-witness");
        check(!out.right_y && ((fault==6 || fault==10)?!pending:pending && pending->requests==0),
            "uncorrelated rail edge emits no setup");
        const auto edge=program::press("rail-witness",12,0,false,1041);
        check((!edge && (fault==6 || fault==10)) ||
            (edge && !edge->origin.valid && !program::press("rail-witness",12,edge->sequence,true,1041)),
            "private witness never repairs or grants a generic claim on the original edge");
        fixture::gesture_permitted=true;
        if(fault==9)program::observe(0,pad,1041,true); // Same timestamp may not retry a refused edge.
        if(order!=0) {
            auto callback=origin;
            if(fault==11)--callback.sampled_at;
            if(fault==12)++callback.owner_generation;
            dispatch(callback);
            if(order==2)dispatch(callback);
        }
        if(fault==13) {pad.buttons=0;fixture::diagnostic_clock=1042;program::observe(0,pad,1042,true);}
        if(fault==14) {program::cancel_all();check(program::configure("rail-witness",config,1042).empty(),"OFF/map replacement drops pending witness");}
        if(fault==15) {fixture::gesture_permitted=false;program::tick(1042,true);fixture::gesture_permitted=true;}
        if(fault==16) {fixture::diagnostic_sample.state=403;program::tick(1042,true);}
        if(fault==36) {fixture::gesture_permitted=false;out=pad;program::mask(0,out);fixture::gesture_permitted=true;}
        if(fault==30)program::tick(1030,true); // Only original callback dispatch has the clock exception.
        const auto confirmation=fault==17?1192u:fault==31?1191u:1063u;
        if(fault==17 || fault==31) {
            publish(1100,live_mode);dispatch(fixture::observed); // Continuous physics, without confirming input.
        }
        const auto published_mode=confirmed_mode==3?live_mode:confirmed_mode;
        publish(confirmation,published_mode);
        if(fault==37)++fixture::observed.owner.entity;
        if(fault==38) {fixture::observed.state=403;fixture::diagnostic_sample.state=403;++fixture::observed.action_generation;}
        if(fault==39) {fixture::observed.mode=3;fixture::diagnostic_sample.crouch_mode=3;}
        if(fault==40)fixture::observed.flip_known=false;
        if(fault==18)++fixture::observed.owner_generation;
        if(fault==19)++fixture::observed.action_generation;
        if(fault==20)fixture::observed.contact_generation+=2;
        if(fault==21)++fixture::observed.mode_generation;
        if(fault==22)++fixture::observed.selection_generation;
        if(fault==23)++fixture::observed.selection_object;
        if(fault==24)++fixture::observed.airborne_episode;
        if(fault==25)++fixture::observed.air_departure;
        if(fault==26)++fixture::observed.physics_step;
        if(fault==32) {fixture::observed.state=701;fixture::observed.rail_family=false;fixture::diagnostic_sample.state=701;}
        if(fault==33) {fixture::observed.flip_id=1;++fixture::observed.action_generation;}
        if(fault==34) {fixture::observed.contacts=0x4000;fixture::diagnostic_sample.words[1]=0x4000;}
        if(fault==35) {fixture::observed.stance_and_push=0x20;fixture::diagnostic_sample.words[0]=0x20;}
        if(order!=2)dispatch(fixture::observed);
        program::observe(0,pad,confirmation,true);out=pad;program::mask(0,out);
        const bool admitted=!fault || fault==28 || fault==31 || fault==34;
        if((out.right_y==-20000)!=admitted)std::cerr<<"rail witness rate="<<hz<<" order="<<order<<" fault="<<fault<<" output="<<out.right_y<<'\n';
        check((out.right_y==-20000)==admitted,"only continuous original configured rail proof admits the native setup");
        if(order==2)dispatch(fixture::observed);
        if(admitted) {
            const auto status=program::status("rail-witness");
            check(status && status->requests==1 && status->gesture.press_sequence==edge->sequence &&
                status->gesture.pressed_at==1041 && !status->decision_dependency,
                "fixed rail setup retains original physical identity/time without a Lua decision dependency");
            const auto unchanged=program::press("rail-witness",12,edge->sequence,false,confirmation);
            check(unchanged && !unchanged->origin.valid && unchanged->at==1041,
                "confirmed private setup leaves the original script receipt immutable");
            program::observe(0,pad,confirmation,true);
            check(program::status("rail-witness")->requests==1,"same held edge cannot restart native setup");
            const auto release_at=confirmation+2*1000/hz+1;
            for(unsigned step=1;step<=2;++step) {
                const auto at=confirmation+step*1000/hz;
                publish(at,published_mode);dispatch(fixture::observed);
                program::observe(0,pad,at,true);out=pad;program::mask(0,out);
            }
            pad.buttons=0;fixture::diagnostic_clock=release_at;program::observe(0,pad,release_at,true);
            out=pad;program::mask(0,out);
            const auto released=program::status("rail-witness");
            if(!released || !released->gesture.release_sequence || out.right_y!=22000)
                std::cerr<<"release rate="<<hz<<" modes="<<before_mode<<","<<live_mode<<" order="<<order<<" fault="<<fault
                    <<" nollie="<<nollie<<" out="<<out.right_y<<" release="<<(released?released->gesture.release_sequence:0)
                    <<" phase="<<(released?static_cast<int>(released->gesture.phase):-1)<<'\n';
            check(released && released->gesture.release_sequence && released->gesture.released_at==release_at &&
                released->gesture.press_sequence==edge->sequence && out.right_y==22000,
                "real physical release owns exactly one from-grind endpoint");
        } else {
            fixture::diagnostic_clock=confirmation+1;program::observe(0,pad,confirmation+1,true);out=pad;program::mask(0,out);
            check(!out.right_y,"removing a pending refusal never replays its held edge");
        }
        program::cancel_all();fixture::diagnostic_active=false;fixture::gesture_permitted=true;
    };
    for(unsigned hz:{30u,60u,120u})for(unsigned before:{0u,1u,2u})for(unsigned live:{0u,1u,2u})if(before!=live)
        for(unsigned order:{0u,1u,2u})for(bool nollie:{false,true})run(hz,before,live,order,0,nollie);
    // AC31: immutable401/mode2, live401/mode0 at original A+11ms,
    // then correlated401/mode1. Confirmation need not repeat the live mode.
    for(unsigned hz:{30u,60u,120u})for(unsigned order:{0u,1u,2u})run(hz,2,0,order,0,false,1);
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=1;fault<=40;++fault)run(hz,2,0,1,fault);
    fixture::catalog=saved;
}
}
namespace {
// The captures give endpoints only. Synthesize the intervening physical
// steps and vary each independent witness, keeping the other evidence fixed.
void truck_switch_cases() {
    using namespace dingosdk::skater_control;
    constexpr unsigned both=0xc000u;
    for(unsigned hz:{30u,60u,120u})for(int side:{-1,1}) {
        const unsigned old=side<0?0x4000u:0x8000u;
        const unsigned target=old^both;
        BalanceExecution active({1200,700,500});
        const Owner owner{1,2,3,4,5};
        State native;
        Sample sample{true,100,1};
        unsigned step=0;
        const auto next=[&](unsigned wheels,bool fakie=false) {
            sample.words[1]=wheels;
            return native.observe(1000+(step++)*1000/hz,owner,sample,{true,-1,6},false,1.f/hz,{true,fakie});
        };
        auto f=next(both);
        const auto tick=[&](float angle) {
            const std::array<float,3> axis{std::sin(angle),0,std::cos(angle)};
            active.observe(f,{true,owner,f.owner_generation,f.physics_step,f.sampled_at,axis,axis,{0,0,4}});
        };
        const auto send=[&]() {
            auto output=active.output(f,f.sampled_at,true,false,false);
            active.delivered(f,f.sampled_at,output,0,output.y);
        };
        tick(0);
        check(active.request(f,side,1000,63,1000),"first Manual request");send();
        f=next(old);tick(0);send();
        check(!active.switch_after_pivot(f,-side,999,1000,f.sampled_at),"a Manual alone is no Pivot");
        check(active.start_turn(f,RevertSide::backside,65,f.sampled_at,f.sampled_at),"supported Pivot starts");
        for(unsigned i=1;i<=hz/2+6;++i) {
            sample.state=i<=hz/2?101:100;
            f=next(old,sample.state==100);
            tick(3.14159265f*std::min(1.f,2.f*i/hz));send();
        }
        const auto before=active.receipt(f.sampled_at);
        check(before.supported && before.turn.status==BalanceEpisode::PivotStatus::observed,"actual Pivot required");
        const auto at=f.sampled_at;
        check(!active.switch_after_pivot(f,-side,before.turn.completed_at,at,at) &&
              !active.switch_after_pivot(f,side,at-1,at,at),"early or repeated throw cannot switch");
        check(active.switch_after_pivot(f,-side,at-1,at,at),"post-Pivot opposite pair");
        const auto neutral=active.output(f,at,true,false,false);
        check(neutral.owns_stick && !neutral.y && !active.supported(at),"switch suspends integration");
        // A step can be published between reading a packet and delivering it.
        // The packet is then one step behind, at any one step or at all of
        // them. The wheels still follow the stick, never the other way round.
        for(int late=-1;late<=9;++late)for(unsigned behind_by:{1u,2u}) {
            if(late<0 && behind_by==2)continue;
            auto run=active;auto wheel_state=native;auto wheel_sample=sample;auto wheel_step=step;
            auto packet=f,older=f;
            for(int i=0;i<8;++i) {
                wheel_sample.words[1]=i<2?old:i<5?both:target;
                const auto coming=wheel_state.observe(1000+(wheel_step++)*1000/hz,owner,wheel_sample,{true,-1,6},false,1.f/hz,{true,true});
                const bool behind=late==i || late==9;
                if(behind)run.observe(coming);
                const auto now=behind?coming.sampled_at:packet.sampled_at;
                const auto& carried=behind && behind_by==2?older:packet;
                const auto out=run.output(carried,now,true,false,false);
                run.delivered(carried,now,out,0,out.y);
                run.read_switch(packet,run.receipt(now));run.renew_switch();
                if(!behind)run.observe(coming);
                older=packet;packet=coming;
            }
            const auto done=run.receipt(packet.sampled_at);
            const bool swapped=done.supported && done.direction==-side;
            if(behind_by==1)check(swapped,"a packet one step behind does not end a change of trucks");
            else if(late>0 && late<5)check(!swapped,"a packet two steps behind still ends it");
        }
        const auto bridge=next(both,true);
        const auto front=next(target,true);
        for(unsigned fault=0;fault<=13;++fault) {
            auto run=active;
            run.delivered(f,at,neutral,0,fault==1?1:0);
            run.observe(bridge);
            const auto row=run.receipt(bridge.sampled_at);
            if(fault!=2)run.read_switch(bridge,row);
            if(fault!=3)run.renew_switch();
            const auto out=run.output(bridge,bridge.sampled_at,true,fault==4,false);
            const bool pressure=fault==0 || fault>4;
            check((out.owns_stick && out.y==-side*20000)==pressure,"neutral delivery, read and renewal gate pressure");
            run.delivered(bridge,bridge.sampled_at,out,fault==5?1:0,out.y);
            auto landing=front;
            if(fault==6)++landing.owner_generation;
            if(fault==7)++landing.action_generation;
            if(fault==8)++landing.physics_step;
            if(fault==9)landing.rail_family=true;
            if(fault==10)landing.airborne=true;
            if(fault==11)landing.sampled_at+=151;
            if(fault==12)landing.contacts=old;
            if(fault==13)landing.contact_generation=bridge.contact_generation;
            run.observe(landing);
            const auto result=run.receipt(landing.sampled_at);
            check(result.input_sequence==63 && result.episode==before.episode &&
                result.recognized_at==before.recognized_at && result.turn.completed_step==before.turn.completed_step,
                "changing trucks never restarts the lease or repeats a Pivot");
            check((result.supported && result.holding && result.direction==-side)==(fault==0),
                "opposite support needs independent delivery and later physical admission");
            if(!fault)check(!run.switch_after_pivot(landing,side,at,landing.sampled_at,landing.sampled_at),
                "one Pivot cannot authorize a second switch");
        }
    }
}
void returning_pivot_cases() {
    using namespace dingosdk::skater_control;
    using Status=BalanceEpisode::PivotStatus;
    constexpr float rad=3.14159265358979323846f/180;
    enum Case {finish87,left92,right92,hips149,hips151,forward,sideways,reverse,slow,vertical,missing,partial,
        counter,short_board,overshoot,retrace,changed,truck,stance,no_delivery,late};
    for(unsigned hz:{30u,60u,120u})for(bool nose:{true,false})for(float sign:{-1.f,1.f})
    for(auto test:{finish87,left92,right92,hips149,hips151,forward,sideways,reverse,slow,vertical,missing,partial,
        counter,short_board,overshoot,retrace,changed,truck,stance,no_delivery,late}) {
        BalanceEpisode episode(500);
        State native;
        Sample sample{true,100,1};sample.words[1]=nose?0x8000u:0x4000u;
        const Owner owner{1,2,3,4,5};
        const auto make=[&](unsigned at,bool fakie){
            return native.observe(at,owner,sample,{true,-1,6},false,1.f/hz,{true,fakie});
        };
        auto frame=make(1000,true);
        const auto axis=[](float a) {return std::array<float,3>{std::sin(a),0,std::cos(a)};};
        const auto pose=[&](float board,float hips,std::array<float,3> v) {
            return BalanceEpisode::PivotMotion{true,owner,frame.owner_generation,frame.physics_step,
                frame.sampled_at,axis(sign*board*rad),axis(sign*hips*rad),v};
        };
        const int direction=nose?1:-1;
        episode.delivery(frame,{true,true,direction,1000,{}},true);
        episode.admit(frame,{nose?BalanceAdmission::Support::front_truck:BalanceAdmission::Support::rear_truck,true,true});
        const auto start=pose(0,0,{0,0,test==forward?5.f:-5.f});
        check(episode.begin_pivot(1000,frame,start,1000),"admitted truck begins one pivot");
        const unsigned duration=test==late?hz*12/10:hz*4/5;
        const float board=test==hips149 || test==hips151?192.f:test==left92?182.3f:
            test==finish87?186.4f:test==short_board?160.f:test==overshoot?200.f:185.9f;
        const float body=test==hips149?149.f:test==hips151?151.f:test==left92?144.5f:
            test==finish87?99.6f:test==partial?89.f:test==counter?-95.f:95.6f;
        for(unsigned i=1;i<=duration+4;++i) {
            const unsigned at=1000+i*1000/hz;
            const bool back=i>duration;
            sample.state=back?100:101;
            frame=make(at,!back || test==stance);
            if(i==duration/2 && test==changed)++frame.owner_generation;
            if(i==duration/2 && test==truck)frame.contacts=0xc000;
            episode.observe(frame,1000);
            const float progress=std::min(1.f,static_cast<float>(i)/duration);
            std::array<float,3> velocity{0,0,-3.5f};
            if(test==sideways)velocity={3.5f,0,0};
            if(test==reverse)velocity={0,0,3.5f};
            if(test==missing)velocity={};
            if(test==slow)velocity={0,0,-.8f};
            if(test==vertical)velocity[1]=3;
            const auto physical=pose(board*progress,body*progress+(test==retrace && i==duration/2?25.f:0.f),velocity);
            if(i==duration+1 && test!=no_delivery)
                episode.delivery(frame,{true,true,direction,at,{frame.owner_generation,1,1,at}},true);
            episode.observe_pivot(frame,physical,1000);
            if(i<=duration+2)check(episode.pivot_evidence().status!=Status::observed,
                "first returning contact cannot certify a returning pivot");
            if(i==duration+4 && test==partial) {
                check(episode.pivot_evidence().status==Status::tracking,"partial early hips receive no score");
                check(episode.begin_pivot(at,frame,physical,at) && episode.pivot_evidence().transition==at &&
                    !episode.pivot_evidence().completed_step,"new supported RT starts its own evidence while previous hips lag");
            }
        }
        check((episode.pivot_evidence().status==Status::observed)==
            (test==finish87 || test==left92 || test==right92 || test==hips149 || test==hips151),
            "backward pivot requires the same truck, corroborated travel change, board and rider");
    }
}
void rail_selection_cases() {
    using namespace dingosdk;
    using Decision=control_program::RailEntryDecision;
    using grind_target::deny_new_air_proposal;
    // AC138 step 2321 approached without Y, 5021 with Y. Neither
    // decision is a request to alter the resulting 403 or its contacts.
    const grind_target::AirProposal ground{{1,2,3,4,5},{Decision::deny,0,8,9,0,100,2320,103},201,200,0,0,6};
    auto selected=ground;
    selected.selected=1;
    check(deny_new_air_proposal(ground,selected),"first air uses the same owned release from the preceding unload");
    for(const unsigned observed_state:{100u,101u,103u,200u,201u}) {
        for(const unsigned live_state:{100u,101u,103u,200u,201u,400u,401u,402u,403u,404u,405u,406u,504u,701u}) {
            auto initial=ground;
            initial.intent.state=observed_state;
            initial.state=live_state;
            initial.family=live_state/100*100;
            auto result=initial;
            result.selected=1;
            check(deny_new_air_proposal(initial,result)==(live_state<400 && !(observed_state>=200 && live_state<200)),
                "selection is limited to new live approaches including the first air after unload");
            result.intent.decision=Decision::allow;
            result.intent.sequence=77;
            check(!deny_new_air_proposal(initial,result),"fresh permission during selection keeps native candidate");
            result.intent.decision=Decision::stock;
            check(!deny_new_air_proposal(initial,result),"disabled between callbacks keeps original");
        }
    }
    auto allowed=selected;
    allowed.intent.decision=Decision::allow;
    allowed.intent.sequence=77;
    allowed.intent.step=5020;
    auto start=allowed;
    start.selected=0;
    check(!deny_new_air_proposal(start,allowed),"controller-owned press retains native choice");
    allowed.intent.decision=Decision::unknown;
    check(deny_new_air_proposal(start,allowed),"stale press cannot authorize an otherwise trusted live approach");
    auto preserved=[&](auto change){
        auto other=selected;
        change(other);
        check(!deny_new_air_proposal(ground,other),"unowned, existing, torn or unsupported selection is unchanged");
    };
    preserved([](auto& x){++x.actor;});
    preserved([](auto& x){++x.owner.context;});
    preserved([](auto& x){++x.intent.step;});
    preserved([](auto& x){++x.intent.owner_generation;});
    preserved([](auto& x){++x.intent.session;});
    preserved([](auto& x){++x.intent.controller;});
    preserved([](auto& x){x.intent={};});
    preserved([](auto& x){x.intent.state=403;});
    preserved([](auto& x){x.selected=0;});
    preserved([](auto& x){x.output=1;});
    preserved([](auto& x){x.family=400;});
    check(!deny_new_air_proposal(selected,selected),"a selection on entry is not ours");
}
// AC146 original publication and pad times. The live contact-only read
// is a hypothesis tested here, not a value logged by the earlier DLL.
void rail_button_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    fixture::rider={1,2,3,4,5};
    fixture::native_ready=fixture::gesture_permitted=true;
    auto def=definition();
    def.capture_buttons=0xf38f;def.capture_triggers=3;def.control_order={14,15,12,13,8,9,16,17};
    def.rail_entry=cp::RailEntryPolicy{15,0x37030};
    struct Trial {
        unsigned step,state,base,press,poll,published,next_poll,next_published,trucks;
    };
    const Trial trials[]{
        {59744,401,271035401,271035433,271035433,271035434,271035465,271035466,0x4000},
        {59750,403,271035601,271035617,271035633,271035633,271035665,271035666,0x8000},
        {68431,401,271325446,271325467,271325467,271325468,271325498,271325501,0x4000},
        {68437,401,271325635,271325650,271325666,271325669,0,0,0xc000}};
    const input::PadOutput neutral{},button{0x4000};
    const auto setup=[&](const Trial& t,unsigned hz,unsigned initial_contacts=0xc000u,unsigned initial_stance_bits=0) {
        cp::cancel_all();fixture::reset_frame();fixture::diagnostic_active=false;
        auto& f=fixture::observed;
        f.rail_family=true;f.airborne=false;f.state=t.state;f.mode=1;f.contacts=initial_contacts;f.stance_and_push=initial_stance_bits;
        f.flip_id=-1;f.selection_generation=1;f.physics_step=t.step-1;f.sampled_at=t.base-4;
        check(cp::configure("rail",def,t.base-4).empty(),"rail button policy configures");
        cp::observe(0,neutral,t.base-3,true);
        fixture::step(t.base,hz);
        const auto page=cp::steps("rail",{},t.base);
        check(page.has_value(),"rail input observer is live");
        return page->cursor;
    };
    const auto poll=[](unsigned when,unsigned trucks,input::PadOutput pad) {
        fixture::diagnostic_active=true;fixture::diagnostic_clock=when;
        fixture::diagnostic_sample={true,fixture::observed.state,1};
        fixture::diagnostic_sample.words[0]=fixture::observed.stance_and_push;
        fixture::diagnostic_sample.words[1]=trucks;
        cp::observe(0,pad,when,true);cp::mask(0,pad);
        fixture::diagnostic_active=false;
    };
    const auto publish=[](unsigned when,unsigned trucks,unsigned hz) {
        auto& f=fixture::observed;
        if(f.contacts!=trucks)++f.contact_generation;
        f.contacts=trucks;
        fixture::step(when,hz);
    };
    // AC148 switch1: the packaged rail X/B rules are present even when A was
    // never pressed. The after-release matcher retires that footprint.
    const auto base_rules=def;
    const auto previous_catalog=fixture::catalog;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    fixture::catalog->prepared.emplace_back(std::uint8_t{2},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}});
    fixture::catalog->prepared.back().held_air_steps={{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}};
    // AC172 x_sample_prior_1. A fresh X on the exact 403 unload poll
    // may carry one switch witness, never a claim or a second edge.
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<20;++fault) {
        def=base_rules;
        auto follow=definition().rules.front();
        follow.pattern.window_ms=300;follow.pattern.required_tags=4;
        follow.direction=std::int16_t{0};follow.after_release=true;
        follow.repeat_limit=3;follow.repeat_ms=300;follow.cancel_controls=0x3b030;
        def.rules.push_back(follow);
        const auto& t=trials[1];
        (void)setup(t,hz,0x4000);
        const unsigned tick=t.base+1000u/hz;
        auto initial=neutral;
        if(fault==14)initial.right_trigger=255;
        poll(tick-1,0x4000,initial);
        publish(tick,0x4000,hz);
        const auto anchor=cp::steps("rail",{},tick);
        check(anchor.has_value(),"neutral unload baseline is live");
        if(!anchor)continue;
        const auto cursor=anchor->cursor;
        const unsigned at=tick+1000u/hz;
        auto pad=button;
        if(fault==1)pad.left_trigger=255;
        if(fault==2)pad.left_x=30000;
        if(fault==3)pad.buttons=0x2000;
        const auto edge_at=fault==0?at:at-1;
        const auto prior_requests=fixture::requests;
        poll(edge_at,0,pad);
        if(fault==15)poll(at,0,pad);
        auto& f=fixture::observed;
        if(fault==4)++f.action_generation;
        if(fault==5)++f.mode_generation;
        if(fault==6)++f.selection_object;
        if(fault==7)++f.contact_generation;
        if(fault==8)++f.flip_wait_generation;
        if(fault==9)f.rail_family=false;
        if(fault==10)f.state=701;
        if(fault==11)fixture::gesture_permitted=false;
        if(fault==12)poll(at,0,neutral);
        if(fault==16)++f.air_departure;
        if(fault==17)++f.selection_generation;
        if(fault==18)++f.airborne_episode;
        if(fault==19)f.stance_and_push=0x20u;
        publish(at,fault==13?0x4000u:0u,hz);
        fixture::gesture_permitted=true;
        const auto page=cp::steps("rail",cursor,at);
        check(page && page->count==1 && page->rows[0].rail_input_context.valid==(fault==0) &&
              page->rows[0].rail_input_at==(fault==0?edge_at:0u),"only the original 403 unload poll can supply X");
        check(prior_requests==fixture::requests,"contact witness cannot dispatch a flip");
        if(!fault && page) {
            const auto press=cp::press("rail",14,0,false,at);
            check(press && !press->origin.valid && !cp::press("rail",14,press->sequence,true,at),
                  "an unload witness never grants an action");
            const auto next=at+1000u/hz;
            publish(next,0,hz);
            const auto again=cp::steps("rail",page->cursor,next);
            check(again && again->count==1 && !again->rows[0].rail_input_at,"unload witness cannot repeat");
        }
    }
    for(unsigned hz:{30u,60u,120u})for(bool grab_follow:{false,true})for(unsigned variant=0;variant<8;++variant) {
        def=base_rules;
        auto follow=definition().rules.front();
        follow.pattern.window_ms=300;follow.pattern.required_tags=4;
        follow.direction=std::int16_t{0};follow.after_release=true;
        const auto code=grab_follow?13u:14u;
        const input::PadOutput original_pad{static_cast<std::uint16_t>(1u<<code)};
        if(grab_follow) {
            follow.action=cp::Action::grab;follow.grab="basic_bs_grab";follow.pattern.priority=3;
            follow.pattern.steps[0].code=13;follow.cancel_controls=0x39030;
        } else {
            follow.repeat_limit=3;follow.repeat_ms=300;follow.cancel_controls=0x3b030;
        }
        def.rules.push_back(follow);
        const auto& t=trials[1];
        const auto cursor=setup(t,hz);
        auto& f=fixture::observed;
        const auto now=t.base+1000/hz;
        const auto edge_at=now-6;
        const auto prior_requests=fixture::requests;
        const auto prior_grabs=skater_actions::grabs::requests;
        poll(edge_at,variant==3?0x8000:0xc000,original_pad);
        if(variant==5)fixture::gesture_permitted=false;
        poll(now-2,(variant==1 || variant==3)?0x8000:0xc000,variant==4?neutral:original_pad);
        if(variant==2){f.state=100;f.rail_family=false;}
        if(variant==6)++f.selection_generation;
        if(variant==7)++f.action_generation;
        publish(now,(variant==1 || variant==3)?0x8000:0xc000,hz);
        fixture::gesture_permitted=true;
        const auto page=cp::steps("rail",cursor,now);
        check(page && page->count==1,"one original rail switch sample");
        const auto& row=page->rows[0];
        check(prior_requests==fixture::requests && prior_grabs==skater_actions::grabs::requests,
              "a switch input without a released pop cannot flip or grab");
        const bool accepted=variant==0 || variant==1 || variant==3;
        check(row.rail_input_at==(accepted?edge_at:0u) &&
              row.rail_input_context.valid==(variant==1 || variant==3),
              "only an unused rail follow keeps the read-only original switch timing");
        if(accepted) {
            const auto edge=cp::press("rail",code,0,false,now);
            check(edge && !cp::press("rail",code,edge->sequence,true,now),
                  "retired rail follow cannot be reclaimed as a playable action");
        }
#if defined(DINGOSDK_DEV_TOOLS)
        if(accepted)check(row.rail_input_probe.reason && std::string_view(row.rail_input_probe.reason)==
            (variant==0?"correlated":"contact_confirmed"),"unused rail follow reports the original observation");
#endif
    }
    // AC148 switch1: a valid X at 8497 was still held as the chooser
    // entered 701. Only the original rail edge may survive this boundary.
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<29;++fault) {
        def=base_rules;
        auto follow=definition().rules.front();
        follow.pattern.window_ms=300;follow.pattern.required_tags=4;
        follow.direction=std::int16_t{0};follow.after_release=true;
        follow.repeat_limit=3;follow.repeat_ms=300;follow.cancel_controls=0x3b030;
        def.rules.push_back(follow);
        const Trial trial{8497,403,277531790,0,0,0,0,0,0};
        auto cursor=setup(trial,hz,0x8000u);
        auto& f=fixture::observed;
        auto now=trial.base+(hz==30?32u:1000u/hz);
        const auto pressed_at=trial.base+(hz==30?11u:3u);
        const auto before=fixture::requests;
        if(fault!=2)poll(pressed_at-1,0x8000,neutral);
        poll(pressed_at,fault==3?0xc000:0x8000,button);
        if(fault==25) {
            publish(now,0x8000,hz);
            const auto prior=cp::steps("rail",cursor,now);
            check(prior && prior->count==1 && prior->rows[0].rail_input_at==pressed_at,
                  "ordinary switch evidence is consumed on its own publication");
            cursor=prior->cursor;
            now+=1000/hz;
        }
        if(fault==4)fixture::gesture_permitted=false;
        fixture::diagnostic_active=true;
        fixture::diagnostic_clock=now-1;
        fixture::diagnostic_sample={true,fault==1?403u:fault==5?100u:701u,fault==6?2u:1u};
        fixture::diagnostic_sample.words[0]=fault==7?0x20u:0u;
        fixture::diagnostic_sample.words[1]=fault==8?0xc000u:0x8000u;
        auto held=button;
        if(fault==9)held=neutral;
        if(fault==10)held.buttons|=0x1000;
        if(fault==11)held.left_trigger=255;
        cp::observe(0,held,now-1,true);cp::mask(0,held);
        fixture::diagnostic_active=false;
        fixture::gesture_permitted=true;
        if(fault==12)poll(now,0x8000,button);
        f.state=fault==13?100:701;f.rail_family=false;
        if(fault!=14)++f.action_generation;
        if(fault!=15)++f.contact_generation;
        if(fault!=16)++f.flip_wait_generation;
        if(fault==17)++f.selection_generation;
        if(fault==18)++f.airborne_episode;
        if(fault==19)f.flip_id=1;
        if(fault==20)++f.mode_generation;
        if(fault==21)f.contacts=0xc000;
        if(fault==22)f.stance_and_push=0x20;
        if(fault==23)++f.action_generation;
        if(fault==24)f.mode=2;
        if(fault==26)++f.air_departure;
        if(fault==27)++f.selection_object;
        if(fault==28)f.flip_known=false;
        fixture::step(now,hz);
        const auto page=cp::steps("rail",cursor,now);
        check(page && page->count==1,"one publication at rail departure");
        const auto& row=page->rows[0];
        const bool expected=fault<2;
        check(row.rail_input_at==(expected?pressed_at:0u) && row.rail_input_context.valid==expected,
              "only a proven rail press reaches the first adjacent 701 publication");
        if(!expected)continue;
        check(row.rail_input_context.state==403 && row.rail_input_context.physics_step+1==row.frame.physics_step &&
              !row.frame.rail_family && row.frame.state==701 && row.input.origin.valid==(fault==1) &&
              fixture::requests==before,"departure witness never turns 701 into rail or grants action authority");
#if defined(DINGOSDK_DEV_TOOLS)
        check(row.rail_input_probe.reason && std::string_view(row.rail_input_probe.reason)=="rail_departure" &&
              row.rail_input_probe.mismatches==(fault==1?0u:skater_control::Correlation::state_changed),
              "departure reports the live mismatch separately from the original press");
#endif
        const auto edge=cp::press("rail",14,0,false,now);
        check(edge && !cp::press("rail",14,edge->sequence,true,now),"departure witness cannot be consumed");
        poll(now+1,0x8000,button);fixture::step(now+1000/hz,hz);
        const auto again=cp::steps("rail",page->cursor,now+1000/hz);
        check(again && again->count==1 && !again->rows[0].rail_input_at && !again->rows[0].rail_input_context.valid,
              "retained edge cannot be emitted again in 701");
    }
    // X transitions hidden by a last-poll snapshot. Retain only one interval
    // of observed edges. Include both free X and a retired after-pop rule.
    for(unsigned hz:{30u,60u,120u})for(bool after_pop:{false,true})for(bool unloaded:{false,true}) {
        def=base_rules;
        if(after_pop) {
            auto follow=definition().rules.front();
            follow.pattern.window_ms=300;follow.pattern.required_tags=4;
            follow.direction=std::int16_t{0};follow.after_release=true;
            follow.repeat_limit=3;follow.repeat_ms=300;follow.cancel_controls=0x3b030;
            def.rules.push_back(follow);
        }
        const auto gap=1000u/hz;
        using Edges=std::array<std::uint64_t,4>;
        // Two X presses on an uninterrupted 403 can begin after both
        // trucks have unloaded. The first tap occurs between samples.
        if(hz==30 && unloaded) {
            auto sample=trials[1];
            sample.step=23977;sample.base=335144090;
            const auto baseline=setup(sample,hz,0x4000);
            poll(335144125,0x4000,input::PadOutput{0x8000});
            publish(335144126,0x4000,hz);
            const auto cursor=cp::steps("rail",baseline,335144126)->cursor;
            poll(335144149,0x4000,neutral);
            poll(335144153,0x4000,neutral);
            publish(335144156,0,hz);
            poll(335144165,0,button);
            poll(335144189,0,neutral);
            publish(335144189,0,hz);
            poll(335144205,0,button);
            poll(335144221,0,button);
            publish(335144223,0,hz);
            poll(335144249,0,neutral);
            poll(335144253,0,neutral);
            publish(335144256,0,hz);
            const auto page=cp::steps("rail",cursor,335144256);
            check(page && page->count==4 && page->rows[1].rail_x_edges==Edges{335144165,335144189} &&
                  !page->rows[1].input.pad.buttons && !page->rows[1].rail_input_at &&
                  page->rows[2].rail_input_at==335144205 && page->rows[2].input.pad.buttons==0x4000 &&
                  page->rows[2].rail_x_edges==Edges{} && page->rows[3].rail_x_edges==Edges{},
                  "unloaded 403 preserves only the original X tap and subsequent press clock");
        }
        const auto& t=trials[unloaded?1:0];
        const unsigned trucks=unloaded?0u:0xc000u;
        for(unsigned pattern:{0u,1u,2u,3u,4u,5u}) {
            auto cursor=setup(t,hz,trucks);
            auto at=t.base;
            if(pattern==2 || pattern==4) {
                poll(at+2,trucks,button);
                publish(at+gap,trucks,hz);
                at+=gap;
                cursor=cp::steps("rail",cursor,at)->cursor;
            } else poll(at+2,trucks,button);
            poll(at+4,trucks,neutral);
            if(pattern!=3)poll(at+6,trucks,button);
            const bool ends_up=pattern==1 || pattern==3 || pattern==4;
            if(pattern==1 || pattern==4)poll(at+7,trucks,neutral);
            if(pattern==5)poll(at+7,trucks,button);
            publish(at+gap,trucks,hz);
            const auto page=cp::steps("rail",cursor,at+gap);
            const auto& row=page->rows[0];
            const auto expected=pattern==1?Edges{at+2,at+4,at+6,at+7}:
                pattern==2?Edges{at+4,at+6}:pattern==3?Edges{at+2,at+4}:
                pattern==4?Edges{at+4,at+6,at+7}:Edges{at+2,at+4,at+6};
            check(page->count==1 && row.rail_x_edges==expected,"preserve original X edges in order");
            check(row.input.pad.buttons==(ends_up?0u:0x4000u) && row.rail_input_at==(ends_up?0u:at+6),
                  "switch history never changes the raw sample or the held press");
            publish(at+2*gap,trucks,hz);
            const auto next=cp::steps("rail",page->cursor,at+2*gap);
            check(next && next->count==1 && next->rows[0].rail_x_edges==Edges{},"never replay rail X");
        }
        // A neutral repeat cannot hide a revoked actor between two taps
        // or between the final release and the adjacent publication.
        for(bool between:{false,true}) {
            const auto cursor=setup(t,hz,trucks);
            const auto at=t.base;
            poll(at+1,trucks,button);poll(at+2,trucks,neutral);
            if(!between) {poll(at+3,trucks,button);poll(at+4,trucks,neutral);}
            fixture::gesture_permitted=false;
            poll(at+5,trucks,neutral);
            fixture::gesture_permitted=true;
            if(between)poll(at+6,trucks,button);
            publish(at+gap,trucks,hz);
            const auto page=cp::steps("rail",cursor,at+gap);
            check(page && page->count==1 && page->rows[0].rail_x_edges==Edges{},
                  "a neutral actor interruption poisons the compressed X interval");
        }
        if(unloaded) {
            for(unsigned held_flags:{0x20u,0x40u,0x60u}) {
                const auto cursor=setup(t,hz,trucks,held_flags);
                poll(t.base+1,trucks,button);
                poll(t.base+3,trucks,neutral);
                publish(t.base+gap,trucks,hz);
                const auto page=cp::steps("rail",cursor,t.base+gap);
                const bool only_stance=held_flags==0x20u;
                check(page && page->count==1 &&
                      page->rows[0].rail_x_edges==(only_stance?Edges{t.base+1,t.base+3}:Edges{}),
                      "unchanged switch stance permits X while native push never does");
            }
            for(unsigned mode:{0u,1u,2u,3u,4u,5u}) {
                const auto cursor=setup(t,hz,trucks);
                auto& f=fixture::observed;
                if(mode==0)f.state=401;
                if(mode==1)f.rail_family=false;
                if(mode==2)f.flip_id=1;
                if(mode==3)f.selection_object=0;
                if(mode==4)f.airborne=true;
                if(mode==5)f.flip_known=false;
                publish(t.base+gap,trucks,hz);
                poll(t.base+gap+1,trucks,button);
                poll(t.base+gap+3,trucks,neutral);
                poll(t.base+gap+5,trucks,button);
                publish(t.base+2*gap,trucks,hz);
                const auto page=cp::steps("rail",cursor,t.base+2*gap);
                check(page && page->count==2 && !page->rows[1].rail_input_at &&
                      page->rows[1].rail_x_edges==Edges{},"zero contacts alone never authorize X");
            }
        }
        enum class Loss { hold, chord, trigger, direction, owner, contact, selection, action, actor,
            depart, skip, stale, tied, overflow, claim, mode, stance, flip, revision, unknown, count };
        for(unsigned i=0;i<static_cast<unsigned>(Loss::count);++i) {
            const auto loss=static_cast<Loss>(i);
            if(loss==Loss::claim && after_pop)continue;
            const auto cursor=setup(t,hz,trucks);
            const auto at=t.base;
            auto& f=fixture::observed;
            poll(at+1,trucks,button);
            if(loss==Loss::claim) {
                const auto key=cp::press("rail",14,0,false,at+1);
                check(key && key->sequence && cp::press("rail",14,key->sequence,true,at+1).has_value(),
                    "claim original X before its release");
            }
            if(loss==Loss::hold)poll(at+3,trucks,button);
            else {
                auto pad=button;
                if(loss==Loss::chord)pad.buttons|=0x2000;
                if(loss==Loss::trigger)pad.left_trigger=255;
                if(loss==Loss::direction)pad.left_x=32000;
                if(loss==Loss::actor)fixture::gesture_permitted=false;
                poll(at+2,trucks,pad);
                fixture::gesture_permitted=true;
                poll(at+3,trucks,neutral);
                poll(at+(loss==Loss::tied?3:4),trucks,button);
                if(loss==Loss::overflow) {
                    poll(at+5,trucks,neutral);
                    poll(at+6,trucks,button);
                }
            }
            if(loss==Loss::owner)++f.owner_generation;
            if(loss==Loss::selection)++f.selection_generation;
            if(loss==Loss::action)++f.action_generation;
            if(loss==Loss::mode)++f.mode;
            if(loss==Loss::stance)f.stance_and_push=32;
            if(loss==Loss::flip)f.flip_id=1;
            if(loss==Loss::revision)++f.contact_generation;
            if(loss==Loss::unknown)f.flip_known=false;
            if(loss==Loss::depart){f.state=701;f.rail_family=false;}
            if(loss==Loss::skip)++f.physics_step;
            const auto when=at+(loss==Loss::stale?151:gap);
            publish(when,loss==Loss::contact?0x4000u:trucks,hz);
            const auto page=cp::steps("rail",cursor,when);
            check(!page || !page->count || page->rows[0].rail_x_edges==Edges{},
                  "ambiguous or unowned poll cannot authorize a compressed pair");
        }
    }
    def=base_rules;fixture::catalog=previous_catalog;
    for(const auto& t:trials) {
        const auto cursor=setup(t,30);
        if(t.press<t.poll)poll(t.press,0xc000,button);
        poll(t.poll,t.trucks,button);
        publish(t.published,t.trucks,30);
        if(t.next_poll) {
            poll(t.published+4,t.trucks,button);
            poll(t.next_poll,0xc000,button);
            publish(t.next_published,0xc000,30);
        }
        const auto when=t.next_poll?t.next_published:t.published;
        const auto page=cp::steps("rail",cursor,when);
        check(page && page->count==(t.next_poll?2u:1u),"adjacent rail publications are retained");
        for(std::size_t i=0;i<page->count;++i) {
            const auto& row=page->rows[i];
#if defined(DINGOSDK_DEV_TOOLS)
            const auto& evidence=row.rail_input_probe;
            check(evidence.reason && std::string_view(evidence.reason)==(t.next_poll?"contact_confirmed":"correlated") &&
                  evidence.at==row.input.at && evidence.step+1==row.frame.physics_step && evidence.press_at==t.press &&
                  evidence.sequence && evidence.buttons==0x4000 && !evidence.triggers &&
                  evidence.live_contacts==row.frame.contacts &&
                  evidence.mismatches==(t.next_poll?skater_control::Correlation::contacts_changed:0u),
                  "rail diagnostics copy the exact live comparison and original edge");
#endif
            check(row.rail_input_at==t.press && row.input.at==(i?t.next_poll:t.poll),
                  "earliest physical edge survives repeat polls with independent poll time");
            check(row.input.origin.valid==!t.next_poll && row.rail_input_context.valid==bool(t.next_poll),
                  "only a contact-only race gets separate read-only context");
            if(t.next_poll)check(row.rail_input_context.physics_step+1==row.frame.physics_step,
                  "the original publication remains the witness");
        }
        if(t.poll==t.press) {
            const auto original=cp::press("rail",14,0,false,when);
            check(original && !original->origin.valid && !cp::press("rail",14,original->sequence,true,when),
                  "a read-only rail context cannot claim a generic action");
        }
    }
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<27;++fault) {
        const auto& t=trials[0];
        const auto cursor=setup(t,hz);
        const auto time=t.base+1000/hz;
        auto& f=fixture::observed;
        if(fault==1)f.rail_family=false;
        if(fault==2)f.airborne=true;
        if(fault==3)f.selection_generation=0;
        auto pad=button;
        if(fault==4)pad.left_trigger=255;
        if(fault==5)pad.buttons|=0x2000;
        if(fault==18)pad.left_x=32767;
        if(fault==19) {
            poll(time-4,0xc000,button);
            const auto edge=cp::press("rail",14,0,false,time-4);
            check(edge && cp::press("rail",14,edge->sequence,true,time-4),"original correlated button was claimed");
        }
        if(fault==20) {
            fixture::diagnostic_active=true;fixture::diagnostic_clock=time-4;
            fixture::diagnostic_sample={true,f.state,1};
            fixture::diagnostic_sample.words[1]=t.trucks;
            fixture::diagnostic_sample.words[0]=0x20u;
            cp::observe(0,button,time-4,true);
            fixture::diagnostic_active=false;
        }
        poll(time-3,fault==6?0u:t.trucks,pad);
        if(fault==7)poll(time-2,0x8000,button);
        if(fault==8)poll(time-2,t.trucks,neutral);
        if(fault==9)poll(time-2,0xc000,button);
        if(fault!=8)poll(time-1,t.trucks,button);
        if(fault==10)++f.physics_step;
        if(fault==11)++f.selection_generation;
        if(fault==12)++f.action_generation;
        if(fault==13)++f.mode_generation;
        if(fault==14)f.stance_and_push=0x20u;
        if(fault==15)++f.contact_generation;
        if(fault==16)fixture::gesture_permitted=false;
        if(fault==21)++f.air_departure;
        if(fault==22)f.rail_family=false;
        if(fault==23)++f.selection_object;
        if(fault==24)f.state=403;
        if(fault==25)f.flip_id=0;
        const auto dispatch=fault==26?t.base+151:time;
        publish(dispatch,fault==17?0x8000u:t.trucks,hz);
        fixture::gesture_permitted=true;
        const auto page=cp::steps("rail",cursor,dispatch);
        check(page && page->count==1 && page->rows[0].rail_input_context.valid==(fault==0) &&
              bool(page->rows[0].rail_input_at)==(fault==0),"only uninterrupted owned contact publication can qualify");
#if defined(DINGOSDK_DEV_TOOLS)
        const auto& evidence=page->rows[0].rail_input_probe;
        if(fault==1)check(!evidence.reason,"nonrail input stays outside the rail diagnostic");
        else {
            check(evidence.reason && evidence.at<=time && evidence.step==t.step,"rail refusal retains its original poll");
            const std::string_view reason=evidence.reason?evidence.reason:"";
            if(fault==4)check(reason=="conflict" && evidence.triggers==1 && evidence.from_neutral,
                              "trigger refusal survives subsequent clean holds");
            if(fault==10)check(reason=="publication_step","skipped publication has a separate reason");
            if(fault==16)check(reason=="actor_interlock","actor permission is never inferred from a poll");
            if(fault==17)check(reason=="publication_contacts","rejected truck confirmation remains visible");
            if(fault==19)check(reason=="claimed_or_released","the consumed edge is distinct from an interlock");
            if(fault==20)check(reason=="correlation" && evidence.mismatches==384 && evidence.at==time-4,
                               "retain the first combined stance and contact failure across overwritten polls");
            if(fault==26)check(reason=="publication_clock","stale witness rejected at publication");
        }
#endif
    }
    const auto& trial=trials[0];
    for(unsigned boundary=0;boundary<3;++boundary) {
        const auto cursor=setup(trial,30);
        poll(trial.press,trial.trucks,button);
        if(boundary==0)++fixture::observed.owner_generation;
        if(boundary==1)cp::observe(0,button,trial.press,false);
        publish(trial.published,trial.trucks,30);
        if(boundary==2) {
            fixture::step(trial.published+33,30);
            const auto page=cp::steps("rail",cursor,trial.published+33);
            check(page && page->count==2 && page->rows[0].rail_input_context.valid &&
                  !page->rows[1].rail_input_context.valid && !page->rows[1].rail_input_at,
                  "second publication cannot replay the same poll");
        } else check(!cp::steps("rail",cursor,trial.published),"focus or owner loss cancels rail observation");
    }
    cp::cancel_all();fixture::reset_frame();
}
void prelaunch_rail_entry_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    using Decision=cp::RailEntryDecision;
    const auto read=[](std::uint64_t now){return cp::rail_entry(fixture::rider,now);};
    input::PadOutput up{},y{};y.buttons=0x8000;
    fixture::rider={1,2,3,4,5};fixture::diagnostic_active=false;
    fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    // AC172 left_ypre_1. Recorded publication order and relative polls.
    // The invalid original polls have no recorded live mismatch mask.
    // Model each independently as reading the next native sample early.
    const auto prior_catalog=fixture::catalog;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    for(const auto id:std::array<std::uint8_t,2>{1,16})
        fixture::catalog->prepared.emplace_back(id,id==16,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{24,0,0},{56,0,0}});
    auto proposed=definition();proposed.capture_buttons=0xf38f;proposed.capture_triggers=3;
    proposed.rail_entry=cp::RailEntryPolicy{15,0x37030,true};
    proposed.control_order={13,14,15,12,8,16,6,9,17,7};
    proposed.capture_axes=12;
    proposed.rules[0].action=cp::Action::select_held;proposed.rules[0].pattern.required_tags=2;
    proposed.rules[0].pattern.steps[0].code=12;proposed.rules[0].decision_controls=0x10000;
    auto rail_rule=definition().rules.front();rail_rule.action=cp::Action::rail_align;
    rail_rule.pattern.steps[0].code=15;rail_rule.cancel_controls=0x37030;
    proposed.rules.push_back(rail_rule);
    rail_rule.pattern.required_tags=2;rail_rule.after_release=true;rail_rule.pattern.forbidden_tags=8;
    proposed.rules.push_back(rail_rule);
    for(unsigned subset=0;subset<16;++subset)for(std::string_view fault:{"clean","release","A","trigger","direction",
            "other_selection","other_owner","wrong_flip","wrong_foot","wrong_mode","wrong_step","bad_live",
            "late","no_pop","expired","boundary","stale","other_episode","switch","repeat","repeat_expired","pending_up","unrelated_release",
            "cw+","cw-","mode+","mode-","contact+","contact-","action+","action-","air+","air-",
            "departure+","departure-","selection+","selection-","step+","step-"}) {
        if(!subset && fault!="clean")continue;
        const bool chain=(subset&8u)!=0;
        if(chain && (subset&6u)!=6u)continue;
        if(chain && (subset&1u) && (fault=="no_pop" || fault=="unrelated_release"))continue;
        cp::cancel_all();fixture::reset_frame();
        skater_control::State native;
        auto& frame=fixture::observed;
        const auto publish=[&](unsigned at,unsigned code,unsigned mode,unsigned trucks,int flip,bool initial=false) {
            skater_control::Sample sample{true,code,mode};sample.words[1]=trucks;
            frame=native.observe(at,{1,2,3,4,5},sample,{true,flip,6},false,1.f/30.f);
            if(!initial)fixture::listener({fixture::rider,{},{},frame,at,frame.physics_seconds,false});
        };
        publish(66,201,2,0,-1,true);
        publish(100,100,1,0xc000,-1,true);
        check(cp::configure("entry",proposed,100).empty(),"pre-launch Y configures");
        const auto poll=[&](unsigned tick,input::PadOutput packet) {
            cp::observe(0,packet,tick,true);cp::mask(0,packet);
        };
        poll(101,up);auto jump=up;jump.buttons=0x1000;
        if(fault!="no_pop") {
            poll(104,jump);
            const auto queued=cp::status("entry");
            check(queued && cp::decide("entry",{queued->gesture.press_sequence,0,queued->decision_dependency,0,
                  cp::Action::ollie},105).empty(),"native Ollie selected");
            poll(106,jump);
        }
        publish(107,100,1,0xc000,-1);
        if(fault=="unrelated_release")poll(115,up);
        poll(116,y);poll(136,y);
        const auto sequence=read(136).sequence;
        check(sequence && read(136).decision==Decision::allow,"pre-launch Y starts authorized");
        bool tested=false;
        const auto transition=[&](unsigned phase,unsigned tick,unsigned step_at,unsigned code,unsigned mode,
                unsigned truck,unsigned next) {
            const bool simulate=(subset&phase)!=0;
            const bool inject=simulate && !tested && (!chain || phase==4);
            if(simulate) {
                fixture::diagnostic_active=true;fixture::diagnostic_clock=tick;
                fixture::diagnostic_sample={true,code,mode};fixture::diagnostic_sample.words[1]=truck;
                if(inject && fault=="bad_live")fixture::diagnostic_sample.words[0]=0x20;
            }
            auto button=y;
            if(inject && fault=="release")button=up;
            if(inject && fault=="A")button.buttons|=0x1000;
            if(inject && fault=="trigger")button.left_trigger=255;
            if(inject && fault=="direction")button.left_y=-30000;
            poll(tick,button);
            if(inject && (fault=="repeat" || fault=="repeat_expired")) {
                poll(tick,button);poll(tick,button);
                check(read(tick).decision!=Decision::allow,"repeated ambiguity has no authority");
            }
            fixture::diagnostic_active=false;
            if(inject && fault=="pending_up") {
                poll(tick,up);publish(step_at,code,mode,truck,1);poll(next,up);
                check(read(next).decision==Decision::deny && !read(next).sequence,"release retires pending Y");
                return false;
            }
            if(simulate)check(read(tick).decision!=Decision::allow,"uncorrelated launch input never grants permission");
            if(inject && fault=="stale") {
                poll(tick,y);
                check(read(tick).decision!=Decision::allow,"same frame cannot confirm a launch");
            }
            publish(step_at,code,mode,truck,1);
            if(inject && (fault.ends_with("+") || fault.ends_with("-"))) {
                auto& counter=fault.starts_with("cw")?frame.flip_wait_generation:
                    fault.starts_with("mode")?frame.mode_generation:fault.starts_with("contact")?frame.contact_generation:
                    fault.starts_with("action")?frame.action_generation:fault.starts_with("air")?frame.airborne_episode:
                    fault.starts_with("departure")?frame.air_departure:fault.starts_with("selection")?frame.selection_generation:
                    frame.physics_step;
                if(fault.ends_with("+"))++counter;else --counter;
            }
            if(inject && fault=="other_selection")++frame.selection_generation;
            if(inject && fault=="other_owner")++frame.owner_generation;
            if(inject && fault=="wrong_flip")frame.flip_id=2;
            if(inject && fault=="wrong_foot")frame.stance_and_push=0x20;
            if(inject && fault=="wrong_mode")frame.mode=3;
            if(inject && fault=="wrong_step")++frame.physics_step;
            if(inject && fault=="other_episode")++frame.airborne_episode;
            if(inject && fault=="switch")frame.rail_family=true;
            if(inject && fault=="late")publish(next,code,mode,truck,1);
            const auto last_trusted=chain?324u:tick-4;
            if(inject && (fault=="expired" || fault=="repeat_expired"))next=last_trusted+100;
            if(inject && fault=="boundary")next=last_trusted+99;
            if(chain && phase==2) {
                for(const unsigned at:{332u,336u,340u,344u,348u}) {
                    fixture::diagnostic_active=true;fixture::diagnostic_clock=at;
                    fixture::diagnostic_sample={true,201,2};
                    poll(at,y);fixture::diagnostic_active=false;
                    check(read(at).decision!=Decision::allow,"pending native air import cannot authorize contact");
                }
                return true;
            }
            poll(next,y);
            const auto restored=read(next);
            if(inject && fault!="clean" && fault!="stale" && fault!="repeat") {
                if(fault=="release") {check(restored.sequence!=sequence,"repress is a different Y");return false;}
                // A plain hold survives steering, a pop without A and any
                // number of published takeoff steps before the next match.
                const bool same=fault=="boundary" || fault=="direction" || fault=="late" || fault=="no_pop" ||
                    fault=="unrelated_release" || fault=="wrong_step" || fault=="step+";
                check((restored.decision==Decision::allow)==same,("invalid approach cannot revive Y "+std::string(fault)).c_str());
                return false;
            }
            tested=tested || inject;
            check(restored.decision==Decision::allow && restored.sequence==sequence,
                  "adjacent matching launch preserves only held Y");
            return true;
        };
        if(!transition(1,140,141,100,0,0xc000,144))continue;
        poll(172,y);publish(173,100,0,0xc000,1);poll(205,y);
        publish(207,103,0,0xc000,1);poll(237,y);
        publish(240,103,0,0x4000,1);poll(292,y);
        publish(296,103,0,0x4000,1);poll(324,y);
        if(!transition(2,328,329,201,0,0,332))continue;
        if(!chain)poll(348,y);
        if(!transition(4,352,353,201,2,0,356))continue;
        poll(388,y);
        check(read(388).decision==Decision::allow && read(388).sequence==sequence,"Y survives launch through air");
        poll(389,up);check(read(389).decision==Decision::deny,"Y release retires the same press");
    }
    // AC188 left_ypre_1. Time origin at 291. The poll at 202 lies between native
    // selection at 201 and publication at 203. A state-only mismatch is
    // modeled here because the original poll did not retain the live word.
    for (std::string_view fault:{"correlated","no_y","released","wrong_state","lock99","lock_boundary","lock100","lock_before_packet",
            "missing_clock","advance","rollback","future","repeat","clock",
            "same_ms","extra","wrong_contact","trigger","movement","other_button","gap_release","check_select",
            "prior_axis","selection","mode","owner","step","foot","wrong_flip",
            "wrong_action","wrong_wait","other_episode","other_contact","expired","wrong_direction","late","no_jump","separate_y"}) {
        cp::cancel_all();fixture::reset_frame();
        skater_control::State native;
        auto& last=fixture::observed;
        const auto publish=[&](unsigned at,unsigned code,unsigned mode,unsigned trucks,int flip,bool initial=false) {
            skater_control::Sample sample{true,code,mode};sample.words[1]=trucks;
            last=native.observe(at,{1,2,3,4,5},sample,{true,flip,6},false,1.f/30.f);
            if(!initial)fixture::listener({fixture::rider,{},{},last,at,last.physics_seconds,false});
        };
        publish(66,201,2,0,-1,true);publish(100,100,1,0xc000,-1,true);
        check(cp::configure("entry",proposed,100).empty(),"direct import configures");
        const auto poll=[&](unsigned tick,input::PadOutput packet) {
            cp::observe(0,packet,tick,true);cp::mask(0,packet);
        };
        poll(101,up);auto jump=up;jump.buttons=0x1000;
        if(fault!="no_jump") {
            poll(104,jump);
            const auto queued=cp::status("entry");
            check(queued && cp::decide("entry",{queued->gesture.press_sequence,0,queued->decision_dependency,0,
                  cp::Action::ollie},105).empty(),"launch selects Ollie");
            poll(106,jump);
        }
        publish(108,100,1,0xc000,-1);
        if(fault=="separate_y")poll(121,up);
        const auto held=fault=="no_y"?up:y;
        poll(122,held);poll(136,held);
        publish(141,100,0,0xc000,1);poll(144,held);

        publish(173,100,0,0xc000,1);
        if(fault=="check_select")++last.selection_generation;
        for(unsigned at=174;at<=198;at+=4) {
            auto prior=held;
            if(fault=="prior_axis" && at==198)prior.left_x=30000;
            poll(at,prior);
        }
        const auto before=read(198);
        check((before.decision==Decision::allow)==(fault!="no_y"),"precondition");
        const auto packet=fault=="released"?up:held;
        if(fault!="correlated"){
            fixture::diagnostic_active=true;fixture::diagnostic_clock=202;
            fixture::diagnostic_sample={true,fault=="wrong_state"?504u:103u,0};
            fixture::diagnostic_sample.words[1]=0xc000;
        }
        if(fault=="same_ms") {
            fixture::diagnostic_clock=198;
            fixture::diagnostic_sample={true,100,0};fixture::diagnostic_sample.words[1]=0x4000;
            poll(198,held);
            fixture::diagnostic_clock=202;fixture::diagnostic_sample={true,103,0};fixture::diagnostic_sample.words[1]=0xc000;
        }
        if(fault=="wrong_contact")fixture::diagnostic_sample.words[1]=0x4000;
        if(fault=="wrong_direction")fixture::diagnostic_sample.words[0]=0x20;
        if(fault=="clock")++fixture::diagnostic_clock;
        auto raw=packet;
        if(fault=="movement")raw.left_x=30000;
        if(fault=="other_button")raw.buttons|=0x4000;
        if(fault=="trigger")raw.left_trigger=255;
        poll(202,raw);
        if(fault=="extra")poll(202,raw);
        fixture::diagnostic_active=false;
        const auto gap=read(202);
        if(fault!="correlated")check(gap.decision!=Decision::allow,"no permit during mismatch");
        if(fault=="repeat")poll(203,held);
        publish(203,103,0,0xc000,1);
        if(fault=="gap_release")poll(204,up);
        if(fault=="rollback")last.sampled_at=201;
        if(fault=="future")last.sampled_at=207;
        if(fault=="selection")++last.selection_generation;
        if(fault=="mode")++last.mode_generation;
        if(fault=="owner")++last.owner_generation;
        if(fault=="step")++last.physics_step;
        if(fault=="foot")last.stance_and_push^=0x20;
        if(fault=="wrong_flip")last.flip_id=16;
        if(fault=="wrong_action")++last.action_generation;
        if(fault=="wrong_wait")++last.flip_wait_generation;
        if(fault=="other_episode")++last.airborne_episode;
        if(fault=="other_contact")++last.contact_generation;
        if(fault=="late")publish(205,103,0,0xc000,1);
        // A physical packet can wait on the observer lock. Do not let
        // its timestamp renew authority after the previous lease expires.
        if(fault.starts_with("lock") || fault=="missing_clock") {
            const unsigned locked=fault=="lock99"?297u:fault=="lock_before_packet"?205u:298u;
            const unsigned physical=fault=="lock_boundary"?297u:206u;
            fixture::diagnostic_active=fault!="missing_clock";fixture::clock_missing=fault=="missing_clock";
            fixture::diagnostic_clock=locked;
            fixture::diagnostic_sample={true,103,0};fixture::diagnostic_sample.words[1]=0xc000;
            poll(physical,packet);
            fixture::diagnostic_active=false;
            const auto result=read(locked<physical?physical:locked);
            if(fault=="lock99") {
                check(result.decision==Decision::allow && result.sequence==before.sequence && result.at==206,
                      "99 ms preserves the same Y and uses the physical packet clock");
                check(read(306).decision!=Decision::allow,"lock time cannot extend a physical packet");
            } else {
                check(result.decision!=Decision::allow,"expired or misordered lock cannot restore ground Y");
                fixture::clock_missing=false;
                poll(299,packet);
                check(read(299).decision!=Decision::allow,"next correlated packet cannot recycle refused Y");
            }
            continue;
        }
        if(fault=="expired")poll(298,packet);
        else {
            fixture::diagnostic_active=true;
            fixture::diagnostic_clock=206;
            fixture::diagnostic_sample={true,103,0};fixture::diagnostic_sample.words[1]=0xc000;
            poll(206,packet);
            fixture::diagnostic_active=false;
            for(unsigned at=210;at<=230;at+=4)poll(at,packet);
        }
        const auto after=read(fault=="expired"?298:230);
        if(fault=="gap_release") {
            check(after.sequence!=before.sequence,"repress cannot reuse held Y");
            continue;
        }
        // The jump and the hold are separate inputs. Pressing Y after A came
        // up, steering, or an extra poll or step leaves the same held press.
        bool same=false;
        for(std::string_view plain:{"correlated","advance","repeat","clock","same_ms","extra","wrong_contact",
                "movement","prior_axis","late","step","no_jump","separate_y"})same=same || fault==plain;
        if(!same) {
            check(after.decision!=Decision::allow,("invalid ground import cannot restore Y "+std::string(fault)).c_str());
            continue;
        }
        const auto preserved=[&](unsigned at) {
            const auto intent=read(at);
            check(intent.decision==Decision::allow && intent.sequence==before.sequence,
                  "same held Y survives confirmed launch");
        };
        preserved(230);
        const auto early=[&](unsigned at,unsigned state,unsigned mode,unsigned trucks) {
            fixture::diagnostic_active=true;fixture::diagnostic_clock=at;
            fixture::diagnostic_sample={true,state,mode};fixture::diagnostic_sample.words[1]=trucks;
            poll(at,held);fixture::diagnostic_active=false;
        };
        early(234,103,0,0x4000);
        publish(235,103,0,0x4000,1);
        for(unsigned at=238;at<=290;at+=4)poll(at,held);
        publish(291,103,0,0x4000,1);
        for(unsigned at=294;at<=314;at+=4)poll(at,held);
        preserved(314);
        early(318,201,0,0);
        check(read(318).decision!=Decision::allow,"unconfirmed unload");
        publish(319,201,0,0,1);
        for(unsigned at=322;at<=338;at+=4)poll(at,held);
        preserved(338);
        early(342,201,2,0);
        check(read(342).decision!=Decision::allow,"unconfirmed air mode");
        publish(345,201,2,0,1);
        for(unsigned at=346;at<=386;at+=4)poll(at,held);
        preserved(386);
        poll(390,up);
        check(read(390).decision!=Decision::allow,"Y release cancels restored permission");
    }
    // AC186 right_ypre_1. Last correlated Y on 103 at +19, 201/mode 0
    // at +22, next publication 201/mode 2 at +63. Model a first live
    // mode read ahead of that publication. Its mismatch was not logged.
    for(std::string_view fault:{"clean","unload","ordinary","released","no_y","A","other","trigger",
            "direction","late","limit","expired","other_selection","owner","wrong_flip","stance",
            "wrong_step","mode","contact","action","wait","departure","episode","extra","bad_live",
            "bad_clock","second_selection","second_mode","other_foot","press_again","same_frame","contact_only","same_ms","no_jump","separate_y"}) {
        cp::cancel_all();fixture::reset_frame();
        skater_control::State native;
        auto& last=fixture::observed;
        const auto publish=[&](unsigned at,unsigned code,unsigned mode,unsigned trucks,int flip,bool initial=false) {
            skater_control::Sample sample{true,code,mode};sample.words[1]=trucks;
            last=native.observe(at,{1,2,3,4,5},sample,{true,flip,6},false,1.f/30.f);
            if(!initial)fixture::listener({fixture::rider,{},{},last,at,last.physics_seconds,false});
        };
        publish(66,201,2,0,-1,true);publish(100,100,1,0xc000,-1,true);
        check(cp::configure("entry",proposed,100).empty(),"direct import configures");
        const auto poll=[&](unsigned tick,input::PadOutput packet) {
            cp::observe(0,packet,tick,true);cp::mask(0,packet);
        };
        poll(101,up);auto jump=up;jump.buttons=0x1000;
        if(fault!="no_jump") {
            poll(104,jump);
            const auto queued=cp::status("entry");
            check(queued && cp::decide("entry",{queued->gesture.press_sequence,0,queued->decision_dependency,0,
                  cp::Action::ollie},105).empty(),"launch selects Ollie");
            poll(106,jump);
        }
        publish(107,100,1,0xc000,-1);
        if(fault=="separate_y")poll(115,up);
        const auto held=fault=="no_y"?up:y;
        poll(116,held);poll(136,held);
        publish(141,100,0,0xc000,1);poll(144,held);
        publish(173,100,0,0xc000,1);poll(205,held);
        publish(211,103,0,0xc000,1);poll(237,held);
        publish(245,103,0,0x4000,1);poll(292,held);
        publish(301,103,0,0x4000,1);
        for(unsigned at:{305u,308u,312u,316u,320u})poll(at,held);
        const auto original=read(320);
        check((original.decision==Decision::allow)==(fault!="no_y"),"only confirmed preheld Y begins launch");
        if(fault=="unload") {
            fixture::diagnostic_active=true;fixture::diagnostic_clock=321;
            fixture::diagnostic_sample={true,201,0};poll(321,y);
            fixture::diagnostic_active=false;
        }
        if(fault=="contact_only" || fault=="same_ms") {
            const unsigned extra=fault=="contact_only"?321u:320u;
            fixture::diagnostic_active=true;fixture::diagnostic_clock=extra;
            fixture::diagnostic_sample={true,103,0};
            poll(extra,y);fixture::diagnostic_active=false;
        }
        publish(323,201,0,0,1);
        if(fault=="other_selection")++last.selection_generation;
        if(fault=="owner")++last.owner_generation;
        if(fault=="wrong_flip")last.flip_id=16;
        if(fault=="stance")last.stance_and_push^=0x20;
        if(fault=="wrong_step")++last.physics_step;
        if(fault=="mode")++last.mode_generation;
        if(fault=="contact")++last.contact_generation;
        if(fault=="action")++last.action_generation;
        if(fault=="wait")++last.flip_wait_generation;
        if(fault=="departure")++last.air_departure;
        if(fault=="episode")++last.airborne_episode;
        if(fault=="ordinary")poll(323,held);
        if(fault=="extra")publish(324,201,0,0,1);
        for(unsigned at=324;at<=364;at+=4) {
            auto packet=held;
            if(at==324 && (fault=="released" || fault=="press_again"))packet=up;
            if(at==324 && fault=="A")packet.buttons|=0x1000;
            if(at==324 && fault=="other")packet.buttons|=0x4000;
            if(at==324 && fault=="trigger")packet.right_trigger=255;
            if(at==324 && fault=="direction")packet.left_x=30000;
            fixture::diagnostic_active=true;fixture::diagnostic_clock=at+(fault=="bad_clock" && at==324);
            fixture::diagnostic_sample={true,201,2};
            if(at==324 && fault=="bad_live")fixture::diagnostic_sample.words[0]=0x20;
            poll(at,packet);fixture::diagnostic_active=false;
            check(read(at).decision!=Decision::allow,"no rail authority during unresolved mode change");
        }
        if(fault=="same_frame") {
            poll(364,y);
            check(read(364).decision!=Decision::allow,"same 201 frame cannot restore a held launch");
        }
        publish(364,201,2,0,1);
        if(fault=="second_selection")++last.selection_generation;
        if(fault=="second_mode")++last.mode_generation;
        if(fault=="other_foot")last.stance_and_push^=0x20;
        if(fault=="late")publish(366,201,2,0,1);
        const auto at=fault=="limit"?419u:fault=="expired"?420u:368u;
        poll(at,fault=="released"?up:held);
        const auto got=read(at);
        const auto expected=fault=="clean" || fault=="unload" || fault=="ordinary" ||
            fault=="limit" || fault=="same_frame" || fault=="direction" || fault=="late" || fault=="extra" ||
            fault=="bad_clock" || fault=="contact_only" || fault=="same_ms" || fault=="no_jump" || fault=="separate_y" || fault=="press_again";
        check((got.decision==Decision::allow)==expected,("only an adjacent proved entry restores held Y "+std::string(fault)).c_str());
        if(expected)check((got.sequence==original.sequence)==(fault!="press_again"),"only a new press replaces the held Y");
        poll(at+1,up);check(read(at+1).decision!=Decision::allow,"release removes restored permission");
    }
    cp::cancel_all();fixture::catalog=prior_catalog;
}
// Sweep when Y goes down against the native takeoff, with polls every 4 ms
// and a live read that leads each published step. A held Y must be permitted
// once the board is in the air, whatever the gap after A or the steering.
void takeoff_hold_sweep_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    using Decision=cp::RailEntryDecision;
    input::PadOutput up{};
    fixture::rider={1,2,3,4,5};fixture::diagnostic_active=false;
    fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    auto def=definition();def.capture_buttons=0xf38f;def.capture_triggers=3;def.capture_axes=12;
    def.rail_entry=cp::RailEntryPolicy{15,0x37030,true};
    def.control_order={13,14,15,12,8,16,6,9,17,7};
    struct Phase {unsigned state,mode,trucks;int flip;};
    // Every takeoff recorded on the Deck. Most of them pass through 200.
    using Route=std::array<Phase,11>;
    constexpr Phase ride{100,1,0xc000,-1},crouch{100,0,0xc000,1},both{103,0,0xc000,1},one{103,0,0x4000,1},
        rise{200,0,0,1},lift{201,0,0,1},air{201,2,0,1};
    constexpr std::array routes{
        Route{ride,ride,crouch,crouch,both,one,lift,air,air,air,air},
        Route{ride,ride,crouch,crouch,both,one,rise,air,air,air,air},
        Route{ride,ride,ride,ride,both,one,rise,air,air,air,air},
        Route{ride,ride,ride,Phase{100,1,0x4000,-1},one,one,rise,air,air,air,air},
        Route{ride,ride,crouch,both,one,both,rise,air,air,air,air},
        Route{ride,ride,crouch,crouch,both,one,rise,rise,lift,air,air},
        // A pop from one rail toward the next. The new press starts in the air.
        Route{Phase{401,0,0,1},Phase{401,0,0,1},rise,Phase{200,2,0,1},Phase{200,2,0,1},air,air,air,air,air,air},
        Route{Phase{403,1,0,-1},Phase{701,1,0,-1},Phase{200,1,0,-1},Phase{201,1,0,-1},Phase{201,2,0,-1},Phase{201,2,0,-1},
            Phase{201,2,0,-1},Phase{201,2,0,-1},Phase{201,2,0,-1},Phase{201,2,0,-1},Phase{201,2,0,-1}},
        // A flip thrown with the jump, still turning as the board leaves.
        Route{ride,ride,crouch,Phase{100,0,0xc000,31},Phase{103,0,0xc000,31},Phase{103,0,0x4000,31},Phase{200,0,0,31},
            Phase{201,2,0,31},Phase{201,2,0,31},Phase{201,2,0,31},Phase{201,2,0,31}},
        Route{ride,ride,crouch,crouch,both,one,Phase{200,0,0,31},Phase{201,2,0,31},Phase{201,2,0,31},Phase{201,2,0,31},Phase{201,2,0,-1}}};
    unsigned total=0,missed=0;
    std::array<unsigned,routes.size()> lost{};
    for(const auto& phases:routes)
    for(const unsigned period:{17u,33u,50u})for(const unsigned lead:{0u,1u,4u,9u,15u})
    for(const unsigned offset:{0u,1u,2u,3u})for(const bool steer:{false,true})
    for(unsigned press=phases[0].state>=400?period*2:4;press<period*7;press+=3)for(const bool release:{false,true}) {
        cp::cancel_all();fixture::reset_frame();
        skater_control::State native;
        auto& frame=fixture::observed;
        const auto publish=[&](unsigned at,const Phase& v,bool initial=false) {
            skater_control::Sample sample{true,v.state,v.mode};sample.words[1]=v.trucks;
            frame=native.observe(at,{1,2,3,4,5},sample,{true,v.flip,6},false,static_cast<float>(period)/1000.f);
            if(!initial)fixture::listener({fixture::rider,{},{},frame,at,frame.physics_seconds,false});
        };
        publish(1000-period,{201,2,0,-1},true);publish(1000,phases[0],true);
        check(cp::configure("hold",def,1000).empty(),"takeoff hold configures");
        std::size_t row=0;bool denied=true;
        const unsigned end=1000+period*10+period/2;
        for(unsigned now=1001;now<=end;++now) {
            if(now==1000+period*(row+1))publish(now,phases[++row]);
            if((now+offset)%4)continue;
            auto pad=up;
            if(steer)pad.left_x=20000;
            if(now>=1004+press && (!release || now+8<end))pad.buttons=0x8000;
            const auto& live=phases[now+lead>=1000+period*(row+1) && row+1<phases.size()?row+1:row];
            fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
            fixture::diagnostic_sample={true,live.state,live.mode};
            fixture::diagnostic_sample.words[1]=live.trucks;
            cp::observe(0,pad,now,true);cp::mask(0,pad);
            const auto got=cp::rail_entry(fixture::rider,now);
            denied=got.decision!=Decision::allow;
            if(live.state!=frame.state || live.mode!=frame.mode)check(denied,"an early read never grants a rail");
        }
        fixture::diagnostic_active=false;
        if(release)check(denied,"a released Y never keeps a rail");
        else {++total;missed+=denied;if(denied)++lost[&phases-routes.data()];}
    }
    if(missed)std::cerr<<"held Y lost in "<<missed<<" of "<<total<<" takeoffs\n";
    if(missed)for(const auto n:lost)std::cerr<<n<<' ';
    check(!missed,"a held Y survives every takeoff timing");
    cp::cancel_all();
}
// The same sweep for a flip or grab pressed around takeoff. It must be asked
// for once, whichever takeoff step the press lands beside.
// Each sweep runs for a program that does not ask for waiting presses, which
// keeps the handling it always had, and for one that does. A program can also
// let only the other kind of press wait. That must not cost it this kind.
void takeoff_press_sweep_cases(bool waits,bool one_kind=false) {
    using namespace dingosdk;
    namespace cp=control_program;
    input::PadOutput up{};
    const auto prior_catalog=fixture::catalog;
    const auto prior_requests=fixture::requests;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    for(const std::uint8_t id:{std::uint8_t{1},std::uint8_t{2}}) {
        fixture::catalog->prepared.emplace_back(id,false,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,0},{2,-24000,-24000},{5,24000,24000},{18,0,0}});
        fixture::catalog->prepared.back().held_air_steps={{0,0,0},{2,-24000,-24000},{5,24000,24000},{18,0,0}};
    }
    fixture::rider={1,2,3,4,5};fixture::diagnostic_active=false;
    fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    struct Phase {unsigned state,mode,trucks;int flip;};
    using Route=std::array<Phase,15>;
    constexpr Phase ride{100,1,0xc000,-1},crouch{100,0,0xc000,1},both{103,0,0xc000,1},one{103,0,0x4000,1},
        rise{200,0,0,1},lift{201,0,0,1},air{201,2,0,1},spent{201,2,0,-1},other{201,2,0,0};
    constexpr std::array routes{
        Route{ride,ride,ride,ride,crouch,crouch,both,one,rise,air,air,spent,other,spent,spent},
        Route{ride,ride,ride,ride,crouch,crouch,both,one,rise,air,air,spent,spent,spent,spent},
        Route{ride,ride,ride,ride,crouch,crouch,both,one,rise,lift,air,air,air,air,air},
        Route{ride,ride,ride,ride,crouch,crouch,both,one,rise,air,air,air,air,air,air},
        Route{ride,ride,ride,ride,crouch,crouch,both,one,lift,air,air,air,air,air,air},
        Route{ride,ride,ride,ride,ride,ride,both,one,rise,air,air,air,air,air,air}};
    constexpr unsigned period=33;
    for(const bool grab_rule:{false,true})for(const bool tap:{false,true}) {
        const auto code=grab_rule?13u:14u;
        auto def=definition();def.capture_buttons=0xf38f;def.capture_triggers=3;def.capture_axes=12;
        if(waits)def.press_wait=cp::PressWaitPolicy{250,300,250};
        if(one_kind)def.press_wait=cp::PressWaitPolicy{250,0,0};
        def.control_order={13,14,15,12,8,16,6,9,17,7};
        auto& pop=def.rules.front();pop.action=cp::Action::ollie;pop.pattern.priority=1;
        pop.pattern.required_tags=2;pop.pattern.steps[0].code=12;
        auto follow=definition().rules.front();follow.direction=std::int16_t{0};follow.pattern.window_ms=300;
        if(grab_rule) {
            follow.action=cp::Action::grab;follow.grab="basic_bs_grab";follow.pattern.priority=3;
            follow.pattern.steps[0].code=13;follow.cancel_controls=0x39030;
        }
        def.rules.push_back(follow);
        follow.pattern.required_tags=2;follow.after_release=true;def.rules.push_back(follow);
        unsigned total=0,missed=0;std::string where;
        for(const auto& phases:routes)for(const unsigned let_go:{3u,5u})
        for(const unsigned lead:{0u,1u,4u,9u,15u})for(const unsigned offset:{0u,1u,2u,3u})
        for(unsigned press=period*std::max(4u,let_go);press<period*12-4;press+=3) {
            cp::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
            skater_control::State native;
            auto& frame=fixture::observed;
            const auto publish=[&](unsigned at,const Phase& v,bool initial=false) {
                skater_control::Sample sample{true,v.state,v.mode};sample.words[1]=v.trucks;
                frame=native.observe(at,{1,2,3,4,5},sample,{true,v.flip,6},false,static_cast<float>(period)/1000.f);
                if(!initial)fixture::listener({fixture::rider,{},{},frame,at,frame.physics_seconds,false});
            };
            publish(1000-period,{201,2,0,-1},true);publish(1000,phases[0],true);
            const auto error=cp::configure("sweep",def,1000);
            check(error.empty(),("takeoff press configures "+error).c_str());
            const auto flips=fixture::requests;const auto grabs=skater_actions::grabs::requests;
            std::size_t row=0;
            for(unsigned now=1001;now<=1000+period*14;++now) {
                if(now==1000+period*(row+1) && row+1<phases.size())publish(now,phases[++row]);
                if((now+offset)%4)continue;
                auto pad=up;
                if(now>=1010 && now<1000+period*let_go)pad.buttons|=0x1000;
                if(now>=1000+press && (!tap || now<1000+press+60))pad.buttons|=static_cast<std::uint16_t>(1u<<code);
                const auto& live=phases[now+lead>=1000+period*(row+1) && row+1<phases.size()?row+1:row];
                fixture::actor_trick=phases[row].flip==-1 && row>8?1:-1;
                fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
                fixture::diagnostic_sample={true,live.state,live.mode};
                fixture::diagnostic_sample.words[1]=live.trucks;
                cp::observe(0,pad,now,true);cp::mask(0,pad);
            }
            fixture::diagnostic_active=false;
            const auto sent=grab_rule?skater_actions::grabs::requests-grabs:fixture::requests-flips;
            ++total;
            if(sent!=1){++missed;if(where.size()<300 && lead==0 && offset==0)where+=" r"+std::to_string(&phases-&routes[0])+"/"+std::to_string(offset)+"/"+std::to_string(press)+"="+std::to_string(sent);}
        }
        if(missed)std::cerr<<(grab_rule?"grab":"flip")<<(tap?" tap":" hold")<<" lost in "<<missed<<" of "<<total<<where<<'\n';
        check(!missed,"a flip or grab survives every takeoff timing");
    }
    // A jump pressed as both trucks come down, on any read from the landing on.
    constexpr std::array landing{Phase{201,2,0,-1},Phase{201,2,0,-1},Phase{100,1,0xc000,-1},Phase{100,1,0xc000,-1},
        Phase{100,1,0xc000,-1},Phase{100,1,0xc000,-1},Phase{100,1,0xc000,-1},Phase{100,1,0xc000,-1}};
    auto jump=definition();jump.control_order={14,12};jump.capture_buttons=0x5000;if(waits)jump.press_wait=cp::PressWaitPolicy{250,300,250};
    if(one_kind)jump.press_wait=cp::PressWaitPolicy{0,300,250};
    auto& pop=jump.rules.front();pop.action=cp::Action::ollie;pop.pattern.required_tags=2;pop.pattern.steps[0].code=12;
    unsigned total=0,missed=0;
    for(const unsigned lead:{0u,1u,4u,9u,15u})for(const unsigned offset:{0u,1u,2u,3u})
    for(unsigned press=period*2-lead+4;press<period*5;++press) {
        cp::cancel_all();fixture::reset_frame();
        skater_control::State native;
        auto& frame=fixture::observed;
        const auto publish=[&](unsigned at,const Phase& v,bool initial=false) {
            skater_control::Sample sample{true,v.state,v.mode};sample.words[1]=v.trucks;
            frame=native.observe(at,{1,2,3,4,5},sample,{true,v.flip,6},false,static_cast<float>(period)/1000.f);
            if(!initial)fixture::listener({fixture::rider,{},{},frame,at,frame.physics_seconds,false});
        };
        publish(1000-period,{100,1,0xc000,-1},true);publish(1000,landing[0],true);
        check(cp::configure("sweep",jump,1000).empty(),"landing jump configures");
        std::size_t row=0;
        for(unsigned now=1001;now<=1000+period*6;++now) {
            if(now==1000+period*(row+1))publish(now,landing[++row]);
            if((now+offset)%4)continue;
            auto pad=up;
            if(now>=1000+press)pad.buttons=0x1000;
            const auto& live=landing[now+lead>=1000+period*(row+1)?row+1:row];
            fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
            fixture::diagnostic_sample={true,live.state,live.mode};
            fixture::diagnostic_sample.words[1]=live.trucks;
            cp::observe(0,pad,now,true);cp::mask(0,pad);
        }
        fixture::diagnostic_active=false;
        const auto got=cp::status("sweep");
        ++total;missed+=!got || !got->gesture.press_sequence;
    }
    if(missed)std::cerr<<"landing jump lost in "<<missed<<" of "<<total<<'\n';
    check(!missed,"a jump survives every landing timing");
    // A push the program already sent reaches the stance bit up to 100 ms later
    // and lasts five steps. A jump pressed on either side of that keeps its hold.
    // Five Deck jumps out of nine were lost or popped early here. A push that the
    // program never sent, or a second one, still ends the jump. From a standstill
    // the push starts 400 ms after the stick is let go and lasts nine steps.
    // AC279 lost both jumps pressed there. A tap waits for that push to end, and
    // the game always gets the setup for two steps of its own.
    for(const unsigned kind:{0u,1u,2u,3u,4u,5u}) {
        const bool tap=kind==1 || kind==5,foreign=kind==2,again=kind==3,first=kind>=4;
        const unsigned from=first?18u:5u,until=first?27u:10u;
        unsigned runs=0,lost=0;std::string where;
        for(const unsigned lead:{0u,1u,4u,9u,15u})for(const unsigned offset:{0u,1u,2u,3u})
        for(const bool lifts:{false,true})for(const unsigned gap:{8u,40u,90u})for(unsigned press=period*(first?8u:2u)+8;press<period*(again?4u:first?29u:9u);press+=first?3u:1u) {
            if(first && gap!=8u)break;
            // First read before the push. A press read during it waits for its end.
            if(foreign && press+(waits?3u:0u)>=period*5-lead)break;
            cp::cancel_all();fixture::reset_frame();
            skater_control::State native;
            auto& frame=fixture::observed;
            const auto pushing=[&](unsigned step){return (step>=from && step<until) || (again && step>=12 && step<15);};
            // The pushing foot can lift a truck for part of the push.
            const auto trucks=[&](unsigned step){return lifts && step>from && step+1<until?0x8000u:0xc000u;};
            const auto publish=[&](unsigned step,bool initial=false) {
                skater_control::Sample sample{true,100,1};sample.words[0]=pushing(step)?0x40u:0u;sample.words[1]=trucks(step);
                const auto at=1000+period*step;
                frame=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,static_cast<float>(period)/1000.f);
                if(!initial)fixture::listener({fixture::rider,{},{},frame,at,frame.physics_seconds,false});
            };
            publish(0,true);
            check(cp::configure("sweep",jump,1000).empty(),"push jump configures");
            unsigned row=0;
            const unsigned release=1000+press+(tap?30u:1000u);
            bool sent=false,ended=false;unsigned setup=0,flick=0,rest=0,second=0;
            for(unsigned now=1001;now<=1000+period*(first?36u:17u);++now) {
                if(now==1000+period*(row+1))publish(++row);
                if((now+offset)%4)continue;
                auto pad=up;
                const bool stick=now+gap<1000+press && now<1000+(first?200u:period*5);
                if(stick)pad.left_y=31998;
                if(now>=1000+press && now<release)pad.buttons=0x1000;
                fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
                fixture::diagnostic_sample={true,100,1};
                const auto live=now+lead>=1000+period*(row+1)?row+1:row;
                fixture::diagnostic_sample.words[0]=pushing(live)?0x40u:0u;
                fixture::diagnostic_sample.words[1]=trucks(live);
                cp::observe(0,pad,now,true);
                if(stick && !foreign)(void)cp::hold("sweep",cp::Hold::push,true,now);
                auto out=pad;cp::mask(0,out);sent=sent || (out.buttons&0x4000u);
                const auto got=cp::status("sweep");
                if(!setup && got && got->gesture.press_sequence)setup=row;
                if(!flick && out.right_x)flick=row;
                if(flick && !out.right_x)rest=row;
                if(!second && rest && out.right_x)second=row;
                ended=ended || (got && got->gesture.press_sequence && got->gesture.phase==cp::GestureDelivery::Phase::cancelled);
            }
            fixture::diagnostic_active=false;
            if(!foreign && !sent)continue;
            const auto got=cp::status("sweep");
            // Two steps of setup, none of them during the push, and no longer wait than that.
            const bool clear=flick<=from?flick<=setup+4:flick>=until+2 && flick<=std::max(setup,until)+4;
            const bool timely=!tap || (flick>=setup+2 && (first?clear:flick<=(waits?std::max(setup+9,until+3):setup+9)));
            // A push that starts with the release takes it. The same press then
            // asks once more after the push, and only then.
            const bool swallowed=waits && tap && !again && flick+3>=from && flick<=from;
            const bool kept=got && got->gesture.press_sequence && timely &&
                (!waits?!ended:swallowed?second>=until+2 && second<=until+5:!ended && !second);
            ++runs;
            if(kept==(foreign || again)){++lost;if(where.size()<300)where+=(lifts?" lift ":" ")+std::to_string(lead)+"/"+std::to_string(offset)+"/"+std::to_string(gap)+"/"+std::to_string(press);}
        }
        if(lost)std::cerr<<"push jump kind "<<kind<<" wrong in "<<lost<<" of "<<runs<<where<<'\n';
        check(runs>1000 && !lost,"a jump keeps its hold through the push sent before it, and through no other");
    }
    cp::cancel_all();fixture::catalog=prior_catalog;fixture::requests=prior_requests;
}
// The game can take the crouch several steps after the stick shows it, above
// all in the half second after a landing. AC286 lost six quick taps of fifteen
// that way: the flick came after one step of crouch. 495 of 495 recorded jumps
// from all wheels showed the crouch first, 9 to 260 ms after the press, and the
// shortest crouch that jumped lasted three steps.
void late_crouch_sweep_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    const auto prior_catalog=fixture::catalog;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{21,0,0},{53,0,0}});
    fixture::rider={1,2,3,4,5};fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    auto def=definition();def.control_order={14,12};def.capture_buttons=0x5000;def.press_wait=cp::PressWaitPolicy{250,300,250};
    auto& pop=def.rules.front();pop.action=cp::Action::ollie;pop.pattern.required_tags=2;pop.pattern.steps[0].code=12;
    constexpr unsigned period=33;
    // How the crouch shows: normally, never, or not readable at all.
    enum Sign {shown,never,unread};
    unsigned slowest=0,quickest=0;
    for(const Sign sign:{shown,never,unread})for(unsigned late=0;late<=9;++late) {
        if(sign!=shown && late)break;
        unsigned runs=0,lost=0,worst=0;std::string where;
        for(const unsigned held:{20u,60u,100u,140u,300u})for(const unsigned offset:{0u,2u,5u,7u})
        for(unsigned press=period*2+1;press<period*3+1;press+=2) {
            cp::cancel_all();fixture::reset_frame();
            skater_control::State native;
            unsigned down=0,crouch=0,popped=0;bool flicked=false;
            std::int16_t stick=0;
            const auto publish=[&](unsigned step,bool initial=false) {
                // The game reads the stick once a step and acts on it in the next.
                if(stick<0)++down;
                else {if(stick>0 && !popped) {flicked=true;if(crouch>=3)popped=step;}down=crouch=0;}
                const bool visible=down>late;
                if(visible)++crouch;
                skater_control::Sample v{true,popped?step-popped<2?103u:201u:100u,popped?step-popped<2?0u:2u:1u};
                v.words[1]=popped?0u:0xc000u;v.words[3]=visible && sign==shown?0x2000u:0u;
                const auto at=1000+period*step;
                fixture::observed=native.observe(at,{1,2,3,4,5},v,{true,popped?1:-1,6},false,static_cast<float>(period)/1000.f);
                if(sign==unread)v.valid=false;
                if(!initial)fixture::listener({fixture::rider,v,{},fixture::observed,at,fixture::observed.physics_seconds,false});
                fixture::diagnostic_sample=v;fixture::diagnostic_sample.valid=true;
            };
            publish(0,true);
            check(cp::configure("sweep",def,1000).empty(),"late crouch jump configures");
            unsigned row=0,flick=0;
            for(unsigned now=1001;now<=1000+period*30;++now) {
                if(now==1000+period*(row+1))publish(++row);
                if((now+offset)%8)continue;
                input::PadOutput pad{};
                if(now>=1000+press && now<1000+press+held)pad.buttons=0x1000;
                fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
                cp::observe(0,pad,now,true);
                auto out=pad;cp::mask(0,out);stick=out.right_y;
                if(!flick && stick>0)flick=now-1000-press-held;
            }
            fixture::diagnostic_active=false;
            ++runs;
            const bool good=sign==never?!flick:popped!=0;
            if(!good) {++lost;if(where.size()<200)where+=" "+std::to_string(held)+"/"+std::to_string(offset)+"/"+std::to_string(press)+(flicked?"f":"");}
            worst=std::max(worst,flick);
        }
        if(lost)std::cerr<<"late crouch sign "<<sign<<" late "<<late<<" lost "<<lost<<" of "<<runs<<where<<'\n';
        check(!lost,"a tap jumps however late the game takes the crouch, and not at all if it never does");
        if(sign==shown && !late)quickest=worst;
        if(sign==shown)slowest=worst;
        if(sign==unread)check(worst<=quickest,"an unreadable crouch keeps the counted time");
    }
    std::cout<<"late crouch: slowest flick after a release "<<quickest<<" ms on time, "<<slowest<<" ms at nine steps\n";
    cp::cancel_all();fixture::catalog=prior_catalog;
}
// What a pop that still waits for its crouch gives way to, and what waits for it.
void waiting_pop_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    const auto prior_catalog=fixture::catalog;const auto prior_requests=fixture::requests;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{21,0,0},{53,0,0}});
    fixture::rider={1,2,3,4,5};fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    auto def=definition();def.control_order={14,12};def.capture_buttons=0x5000;def.press_wait=cp::PressWaitPolicy{250,300,250};
    def.rules.push_back(def.rules.front());
    auto& pop=def.rules.front();pop.action=cp::Action::ollie;pop.pattern.required_tags=2;pop.pattern.steps[0].code=12;
    constexpr unsigned period=33,late=7;
    enum Event {bail,edge,rail,flip,again};
    for(const Event event:{bail,edge,rail,flip,again}) {
        unsigned runs=0,wrong=0;std::string where;
        for(const unsigned offset:{0u,3u,5u})for(unsigned after=70;after<=230;after+=7) {
            cp::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;fixture::delivery={};
            skater_control::State native;
            unsigned down=0,crouch=0,popped=0,pops=0,ended=0;std::int16_t stick=0;
            constexpr unsigned press=70;
            const auto asked=fixture::requests;
            const auto publish=[&](unsigned step,bool initial=false) {
                const auto at=1000+period*step;
                if(event<=rail && !ended && at>=1000+press+after)ended=step;
                if(stick<0)++down;
                else {if(stick>0 && crouch>=3 && !popped) {popped=step;++pops;}down=crouch=0;}
                if(down>late)++crouch;
                skater_control::Sample v{true,100,1};v.words[1]=0xc000u;v.words[3]=down>late?0x2000u:0u;
                const auto gone=popped?popped:ended;
                if(ended && event==bail){v.state=300;v.words[1]=0;}
                else if(ended && event==rail){v.state=401;v.words[1]=0;}
                else if(gone) {
                    v.state=popped && step-gone<2?103u:201u;v.crouch_mode=popped && step-gone<2?0u:2u;v.words[1]=0;v.words[3]=0;
                }
                fixture::observed=native.observe(at,{1,2,3,4,5},v,{true,popped?1:-1,6},ended && event==bail,static_cast<float>(period)/1000.f);
                if(!initial)fixture::listener({fixture::rider,v,{},fixture::observed,at,fixture::observed.physics_seconds,ended && event==bail});
                fixture::diagnostic_sample=v;
            };
            publish(0,true);
            check(cp::configure("sweep",def,1000).empty(),"waiting pop configures");
            unsigned row=0;bool stray=false;
            for(unsigned now=1001;now<=1000+period*28;++now) {
                if(now==1000+period*(row+1))publish(++row);
                if((now+offset)%8)continue;
                input::PadOutput pad{};
                const auto t=now-1000;
                if(t>=press && t<press+60)pad.buttons=0x1000;
                if(event==flip && t>=press+after && t<press+after+60)pad.buttons|=0x4000;
                if(event==again && t>=press+after && t<press+after+60)pad.buttons|=0x1000;
                fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
                cp::observe(0,pad,now,true);
                auto out=pad;cp::mask(0,out);stick=out.right_y;
                stray=stray || (ended && stick>0);
            }
            fixture::diagnostic_active=false;
            ++runs;
            const bool good=event<=rail?!stray && (!pops || popped<ended):
                pops==1 && fixture::requests==asked+(event==flip?1u:0u);
            if(!good){++wrong;if(where.size()<200)where+=" "+std::to_string(offset)+"/"+std::to_string(after)+"="+std::to_string(pops)+"/"+std::to_string(fixture::requests-asked);}
        }
        if(wrong)std::cerr<<"waiting pop event "<<event<<" wrong in "<<wrong<<" of "<<runs<<where<<'\n';
        check(!wrong,"a waiting pop ends with the ride it was for, and a flip waits for it");
    }
    cp::cancel_all();fixture::catalog=prior_catalog;fixture::requests=prior_requests;fixture::delivery={};
}
// The other inputs wait for the game's own answer already. These hold them to
// answers half as late again as the slowest of the Deck recordings: a flip 251 ms
// after the press in the air, a grab 418, a Manual 834, a Revert 372 after the landing.
void late_answer_cases() {
    using namespace dingosdk;
    using Input=skater_control::BalanceInput;
    for(const bool air:{false,true})for(const unsigned late:{33u,600u,834u,1250u}) {
        Input manual(1500,1500);
        check(manual.request(1000,-1,air,true,air,1000,1,false,air),"a Manual is asked for");
        unsigned now=1000;
        if(air)for(;now<2000;now+=33)check(manual.sample(now,Input::Support::air,false,false,false,false,false,true).owns_stick,"it waits in the air");
        const auto from=now;
        for(;now<from+late;now+=33)check(manual.sample(now,Input::Support::riding,false,false).owns_stick,"it holds the stick until the game answers");
        const auto taken=manual.sample(now,Input::Support::rear_truck,false,false,true);
        check(taken.owns_stick && taken.confirmed,"a late Manual still counts");
    }
    skater_control::RevertPlayback turn;
    check(turn.start(1000,skater_control::RevertSide::backside,{false,false,false,0,true},true),"a Revert starts");
    for(unsigned now=1000;now<1000+560;now+=8) {
        const auto out=turn.sample(now,true);
        check(out.owns_sticks && (now<1008 || out.left_x || out.left_y),"a Revert keeps turning the stick until the game answers");
    }
    namespace grab=skater_actions::grabs;
    for(const bool held:{false,true}) {
        grab::Lease lease;const auto* profile=grab::find("basic_bs_grab");
        check(lease.request(profile,1000,held),"a grab is asked for");
        for(unsigned now=1033;now<=1640;now+=33) {lease.refresh(now,held,true);check(lease.intent(now),"a grab waits for the game to answer");}
        check(lease.acknowledge(profile->detail,1,0,1,true,true,true),"a late grab still counts");
    }
    // A flip asks once, and one flip comes of it, whenever the game answers.
    namespace cp=control_program;
    const auto prior=fixture::catalog;const auto prior_requests=fixture::requests;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    fixture::rider={1,2,3,4,5};fixture::native_ready=fixture::catalog_ready=fixture::request_allowed=true;
    // In 87 Deck flips the actor followed the selection within 64 ms. One that
    // has not by half as late again belongs to a launch which has ended (AC325).
    for(unsigned late=8;late<=160;late+=8) {
        cp::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;fixture::delivery={};fixture::observed.flip_id=1;
        auto def=definition();def.press_wait=cp::PressWaitPolicy{250,300,250};
        check(cp::configure("late",def,100).empty(),"late flip configures");
        input::PadOutput pad{};cp::observe(0,pad,100,true);
        const auto asked=fixture::requests;
        const auto from=cp::steps("late",std::nullopt,100);
        bool published=false;std::uint64_t serial=0;auto cursor=from->cursor;
        for(unsigned now=104;now<=104+late+80;now+=4) {
            pad.buttons=now<184?0x4000:0;cp::observe(0,pad,now,true);
            if(!serial)serial=fixture::next_ticket;
            // The selection answers in one or two steps, the actor up to three later.
            if(now==104+std::min(late,64u))(void)fixture::delivery.intent(serial,now);
            if(now==104+late) {
                check(fixture::delivery.commit(serial,now) && fixture::delivery.initialize(serial,now),"nothing withdrew the flip while it waited");
            }
            if((now-104)%32==28)fixture::step(now);
            if(const auto rows=cp::steps("late",cursor,now)) {for(unsigned i=0;i<rows->count;++i)published=published || rows->rows[i].air_flip==2;cursor=rows->cursor;}
        }
        check(fixture::requests==asked+1 && published,"a late flip is asked once and published");
    }
    cp::cancel_all();fixture::catalog=prior;fixture::requests=prior_requests;fixture::delivery={};
}
// Up, Down for a Manual can come at any point of the flight after an Ollie,
// also while the program still plays that Ollie's own stick movement. AC279
// banked two grinds because the pair was thrown away there.
void pop_manual_sweep_cases(bool waits) {
    using namespace dingosdk;
    namespace cp=control_program;
    const auto prior_catalog=fixture::catalog;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    for(const auto context:{skater_actions::NativeGestureContext::ground,skater_actions::NativeGestureContext::from_grind})
        fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,context,
            std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{21,0,0},{53,0,0}});
    fixture::rider={1,2,3,4,5};fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    auto def=definition();def.control_order={14,12};def.capture_buttons=0x5000;
    def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
    def.balance=skater_control::BalancePolicy{1200,1500,500,0xf030,0x9030,3,0};
    if(waits)def.press_wait=cp::PressWaitPolicy{250,300,250};
    auto& pop=def.rules.front();pop.action=cp::Action::ollie;pop.pattern.required_tags=2;pop.pattern.steps[0].code=12;
    auto grind=pop,pair=pop;grind.pattern.required_tags=4;def.rules.push_back(grind);
    pair.action=cp::Action::balance_rear;pair.pattern.priority=5;
    pair.pattern.count=2;pair.pattern.opposed_axis=true;pair.pattern.window_ms=450;pair.pattern.inclusive_boundary=true;
    pair.pattern.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
        input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
    def.rules.push_back(pair);pair.pattern.required_tags=1;def.rules.push_back(pair);
    constexpr unsigned period=33,takeoff=9,landing=30;
    for(const bool rail:{false,true}) {
        unsigned runs=0,lost=0;std::string where;
        for(const unsigned retires:{2u,5u,9u,14u})for(const unsigned lead:{0u,4u,15u})for(const unsigned offset:{0u,1u,2u,3u})
        for(const unsigned apart:{40u,100u})for(unsigned press=period*takeoff+(rail?20u:20u);press+apart+40<period*landing;press+=5) {
            cp::cancel_all();fixture::reset_frame();
            skater_control::State native;
            const auto sample=[&](unsigned step) {
                skater_control::Sample v{true,rail?401u:100u,1};v.words[1]=rail?0u:0xc000u;
                if(step>=takeoff-2 && step<takeoff){v.state=rail?403:103;v.crouch_mode=0;}
                if(step>=takeoff){v.state=step==takeoff?200:201;v.crouch_mode=step==takeoff?0:2;v.words[1]=0;}
                if(step>=landing){v.state=100;v.crouch_mode=1;v.words[1]=0xc000u;}
                return v;
            };
            const auto flip=[&](unsigned step){return step>=takeoff-2 && step<takeoff+retires?1:-1;};
            const auto publish=[&](unsigned step,bool initial=false) {
                const auto at=1000+period*step;
                fixture::observed=native.observe(at,{1,2,3,4,5},sample(step),{true,flip(step),6},false,static_cast<float>(period)/1000.f);
                fixture::actor_trick=step>=takeoff-2 && step<landing?1:-1;
                if(!initial)fixture::listener({fixture::rider,{},{},fixture::observed,at,fixture::observed.physics_seconds,false});
            };
            publish(0,true);
            const auto why=cp::configure("sweep",def,1000);
            if(!why.empty())std::cerr<<why<<'\n';
            check(why.empty(),"manual after a pop configures");
            unsigned row=0;bool wanted=false;
            for(unsigned now=1001;now<=1000+period*(landing+2);++now) {
                if(now==1000+period*(row+1))publish(++row);
                if((now+offset)%4)continue;
                input::PadOutput pad{};
                if(now>=1020 && now<1000+period*4)pad.buttons=0x1000;
                if(now>=1000+press && now<1000+press+apart)pad.left_y=29200;
                if(now>=1000+press+apart && now<1000+press+apart+80)pad.left_y=-29200;
                const auto live=now+lead>=1000+period*(row+1)?row+1:row;
                fixture::diagnostic_active=true;fixture::diagnostic_clock=now;fixture::diagnostic_sample=sample(live);
                cp::observe(0,pad,now,true);cp::mask(0,pad);
                const auto got=cp::status("sweep");
                if(row==landing-1)wanted=got && got->requests==2;
            }
            fixture::diagnostic_active=false;
            ++runs;
            if(!wanted){++lost;if(where.size()<300)where+=" "+std::to_string(retires)+"/"+std::to_string(lead)+"/"+std::to_string(offset)+"/"+std::to_string(apart)+"/"+std::to_string(press);}
        }
        if(lost)std::cerr<<(rail?"rail":"flat")<<" pop lost the Manual in "<<lost<<" of "<<runs<<where<<'\n';
        check(!lost,"a Manual pressed at any time after a pop still waits for the landing");
    }
    fixture::actor_trick.reset();cp::cancel_all();fixture::catalog=prior_catalog;
}
void rail_entry_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    using Decision=cp::RailEntryDecision;
    fixture::rider={1,2,3,4,5};
    fixture::native_ready=fixture::gesture_permitted=true;
    fixture::diagnostic_active=false;
    auto d=definition();
    d.capture_buttons=0xf38f;d.capture_triggers=3;d.control_order={14,15,12,13,8,9,16,17};
    d.rail_entry=cp::RailEntryPolicy{15,0x37030};
    const auto state=[](unsigned code,unsigned contacts) {
        auto& f=fixture::observed;
        f.state=code;f.airborne=code==200 || code==201;f.rail_family=code>=400 && code<500;
        f.flip_id=-1;f.mode=f.airborne?2:1;f.contacts=contacts;
    };
    const auto begin=[&](unsigned code,unsigned contacts) {
        cp::cancel_all();fixture::reset_frame();state(code,contacts);
        const auto reason=cp::configure("entry",d,100);
        if(!reason.empty())std::cerr<<reason<<'\n';
        check(reason.empty(),"optional rail entry configured");
    };
    const auto read=[](std::uint64_t now){return cp::rail_entry(fixture::rider,now);};
    input::PadOutput up{},y{};y.buttons=0x8000;
    begin(100,0xc000);
    check(read(100).decision==Decision::unknown,"configuration is not physical input");
    cp::observe(0,y,101,true);
    check(read(101).decision==Decision::deny,"no held Y inherited on enable");
    cp::cancel_all();
    check(read(101).decision==Decision::stock,"disabled uses stock selection");
    for(const bool opt_in:{false,true})for(const auto hz:{30u,60u,120u}) {
        d.rail_entry->require_launch_input=opt_in;
        begin(103,0);
        cp::observe(0,up,101,true);
        check(!read(101).unassisted_launch,"a baseline is not an original launch poll");
        cp::observe(0,up,102,true);
        check(read(102).unassisted_launch==opt_in,"only a declared policy opts out of launch assist");
        const auto epoch=read(102).unassisted_epoch;
        cp::observe(0,up,103,true);
        check(read(103).unassisted_epoch==epoch && ((epoch!=0)==opt_in),"same-step up repeats share evidence");
        cp::observe(0,y,103,true);cp::observe(0,up,103,true);
        check(!opt_in || (read(103).unassisted_epoch && read(103).unassisted_epoch!=epoch),
              "even tied down and up changes epoch");
        check(!read(203).unassisted_launch,"old button-up is not evidence");
        fixture::step(103,hz);
        check(!read(103).unassisted_launch,"physics advance retires a previous up witness");
        cp::observe(0,up,104,true);
        check(read(104).unassisted_launch==opt_in,"fresh original up with the same controller");
        cp::observe(0,y,105,true);
        check(!read(105).unassisted_launch,"later physical press always wins");
        auto competing=up;
        competing.left_trigger=255;
        cp::observe(0,competing,106,true);
        check(!read(106).unassisted_launch,"held trigger retains its own flight policy");
        competing.left_trigger=0;competing.right_trigger=255;
        cp::observe(0,competing,107,true);
        check(!read(107).unassisted_launch,"competing trigger cannot be treated as neutral");
        begin(103,0);
        cp::observe(0,y,101,true);cp::observe(0,y,102,true);
        check(!read(102).unassisted_launch,"unclaimed held input is not up");
        cp::cancel_all();
    }
    // An uncorrelated packet at 98 ms cannot join an expired epoch to
    // a fresh correlated sample at 100 ms, even without a reader in between.
    for(const unsigned truck:{0x4000u,0x8000u})for(const unsigned age:{99u,100u,101u}) {
        d.rail_entry->require_launch_input=true;
        begin(103,truck);
        cp::observe(0,up,101,true);cp::observe(0,up,102,true);
        const auto before=read(102);
        check(before.unassisted_launch && before.unassisted_epoch,"trusted up before unload");
        fixture::diagnostic_active=true;
        fixture::diagnostic_clock=200;
        fixture::diagnostic_sample={true,103,1};
        cp::observe(0,up,200,true);
        fixture::diagnostic_active=false;
        const auto last=read(200);
        check(last.unassisted_launch && last.unassisted_epoch==before.unassisted_epoch,"same-step prior up survives unload");
        cp::observe(0,up,102+age,true);
        const auto next=read(102+age);
        check(next.decision==Decision::deny && next.unassisted_launch &&
              ((next.unassisted_epoch==before.unassisted_epoch)==(age<100)),
              "new valid up must not revive an expired launch epoch");
        cp::cancel_all();
    }
    // AC169 left_off_1. The original Y-up poll had no action frame during
    // takeoff. Model the contact-only case separately from other mismatches.
    for(const bool opted:{false,true}) for(const unsigned rail_rate:{30u,60u,120u})
    for(unsigned test_case=0;test_case<12;++test_case) {
        d.rail_entry->require_launch_input=opted;
        begin(103,0x4000);
        cp::observe(0,up,101,true);
        fixture::step(101+1000/rail_rate,rail_rate);
        const auto published=fixture::observed.sampled_at;
        if(test_case!=1)cp::observe(0,up,published+1,true);
        const auto prior_epoch=read(published+1).unassisted_epoch;
        if(test_case==2)cp::observe(0,y,published+2,true);
        if(test_case==3)fixture::step(published+2,rail_rate);
        const auto poll_time=published+4;
        fixture::diagnostic_active=true;
        fixture::diagnostic_clock=poll_time;
        fixture::diagnostic_sample={true,103,1};
        auto pad=up;
        if(test_case==4)fixture::diagnostic_sample.state=201;
        if(test_case==5)fixture::diagnostic_sample.crouch_mode=2;
        if(test_case==6)fixture::diagnostic_sample.words[0]=0x20;
        if(test_case==7)fixture::diagnostic_sample.words[1]=0x8000;
        if(test_case==8)pad.left_trigger=255;
        if(test_case==9)pad.right_trigger=255;
        if(test_case==10)pad=y;
        if(test_case==11)fixture::diagnostic_sample.valid=false;
        cp::observe(0,pad,poll_time,true);
        fixture::diagnostic_active=false;
        const auto decision=read(poll_time);
        if(!test_case && opted) {
            check(read(published+100).unassisted_launch,"correlated up still fresh at 99ms");
            check(!read(published+101).unassisted_launch,"wheel changes cannot extend up to 100ms");
        }
        const bool expected=opted && !test_case;
        check(decision.decision!=Decision::allow,"unloading alone cannot authorize entry");
        check(decision.unassisted_launch==expected && (!expected ||
            (prior_epoch && decision.unassisted_epoch==prior_epoch)),"only the same launch survives a one-truck unload");
        cp::cancel_all();
    }
    d.rail_entry->require_launch_input=false;
    auto bad=d;bad.rail_entry->cancel_controls|=0x8000;
    check(!cp::configure("entry",bad,102).empty(),"no self-cancelling policy");
    bad=d;bad.capture_buttons&=0x7fff;
    check(!cp::configure("entry",bad,102).empty(),"authorization requires masked control");
    bad=d;bad.rail_entry.reset();
    check(cp::configure("entry",bad,102).empty(),"older definitions still bind");
    cp::observe(0,up,103,true);cp::observe(0,y,104,true);
    check(read(104).decision==Decision::stock,"legacy program keeps stock selection");
    for(const unsigned code:{100u,101u,103u,200u,201u})for(const unsigned trucks:{0u,0x4000u,0x8000u,0xc000u}) {
        begin(code,trucks);
        cp::observe(0,up,101,true);
        check(read(101).decision==Decision::deny,"no magnetic catch without Y");
        auto directed=y;directed.left_x=-25000;directed.buttons|=1;
        cp::observe(0,directed,102,true);
        const auto edge=cp::press("entry",15,0,false,102);
        const auto selected=read(102);
        check(edge && selected.decision==Decision::allow && selected.sequence==edge->sequence &&
              selected.at==102 && selected.session && selected.owner_generation==1 &&
              !selected.controller && selected.step==1 && selected.state==code,
              "original directed entry is bound to this controller, request and physics step");
        check(cp::mask(0,directed) && !(directed.buttons&0x8000) && read(102).decision==Decision::allow,
              "masking cannot erase intent");
        auto other=fixture::rider;++other.context;
        check(!cp::rail_entry(other,102).session && !cp::rail_entry(other,102).step,
              "foreign skater has no authority");
        fixture::observed.contacts^=0x4000;++fixture::observed.contact_generation;fixture::step(110);
        cp::observe(0,y,111,true);
        check(read(111).decision==Decision::allow && read(111).sequence==selected.sequence && read(111).step==2,
              "truck change preserves the original held intent");
        cp::observe(0,up,112,true);
        check(read(112).decision==Decision::deny && !read(112).sequence,"release cancels admission");
    }
    // Original Y at 102. The observed contact may return before publication.
    // Test both the physics reader and the next held poll at exact expiry.
    for(unsigned contact:{0x4000u,0x8000u,0xc000u})for(bool deliver:{false,true})
    for(bool refresh:{false,true})for(bool repeat:{false,true}) {
        begin(100,0);cp::observe(0,up,101,true);cp::observe(0,y,102,true);
        const auto original=read(102);
        check(original.decision==Decision::allow && original.sequence,"trusted Y starts approach");
        for(unsigned tick:{133u,150u}) {
            if(tick==150 && !repeat)break;
            fixture::diagnostic_active=true;fixture::diagnostic_clock=tick;
            fixture::diagnostic_sample={true,100,1};fixture::diagnostic_sample.words[1]=contact;
            cp::observe(0,y,tick,true);
            if(deliver){auto packet=y;cp::mask(0,packet);}
            fixture::diagnostic_active=false;
            const auto early=read(tick);
            check(early.decision==Decision::allow && early.at==tick && early.sequence==original.sequence,
                  "contact-only packet preserves original intent and reports actual poll time");
        }
        state(100,contact);++fixture::observed.contact_generation;fixture::step(151);
        if(refresh)cp::observe(0,y,152,true);
        fixture::step(184);
        check(read(201).decision==Decision::allow,"existing intent still usable at 99 ms");
        check((read(202).decision==Decision::allow)==refresh,
              "contact-only Y cannot extend the physics reader deadline");
        cp::observe(0,y,202,true);
        check((read(202).decision==Decision::allow)==refresh,
              "late held poll cannot revive an expired approach");
        cp::observe(0,up,203,true);cp::observe(0,y,204,true);
        check(read(204).decision==Decision::allow && read(204).sequence!=original.sequence,
              "release and new correlated press can start another approach");
    }
    takeoff_hold_sweep_cases();
    late_crouch_sweep_cases();waiting_pop_cases();late_answer_cases();
    for(const bool waits:{false,true})pop_manual_sweep_cases(waits);for(const bool waits:{false,true})takeoff_press_sweep_cases(waits);
    takeoff_press_sweep_cases(false,true);
    prelaunch_rail_entry_cases();
    // AC140 stally5: Y is still physically down across AIR201 -> rolling 100.
    // Put a pad poll between live wheel import and the next published step.
    for(unsigned rate:{30u,60u,120u})for(unsigned variant=0;variant<15;++variant) {
        begin(201,0);
        cp::observe(0,up,101,true);
        if(variant!=1)cp::observe(0,y,102,true);
        const auto original=read(102);
        fixture::diagnostic_active=true;
        fixture::diagnostic_sample={true,variant==2?403u:variant==3?201u:100u,1};
        fixture::diagnostic_sample.words[1]=variant==4?0u:0xc000u;
        if(variant==5)fixture::diagnostic_sample.words[0]=0x20;
        for(unsigned tick=103;tick<=105;++tick) {
            fixture::diagnostic_clock=tick;
            auto pad=y;
            if(variant==6 && tick==104)pad.left_trigger=255;
            if(variant==7 && tick==104)pad=up;
            cp::observe(0,pad,tick,true);
            check(read(tick).decision!=Decision::allow,"mismatched air and ground cannot authorize");
        }
        fixture::diagnostic_active=false;
        if(variant==8){state(403,0);fixture::step(106,rate);}
        if(variant==9)++fixture::observed.physics_step;
        state(variant==10?201u:100u,variant==10?0u:0xc000u);
        ++fixture::observed.contact_generation;++fixture::observed.mode_generation;
        ++fixture::observed.action_generation;
        const unsigned next=variant==11?211u:variant>=13?180u:100u+1000u/rate;
        fixture::step(next,rate);
        // Last fully trusted Y was at 102. Polls at 103..105 cannot renew it.
        const unsigned resume=variant==13?202u:variant==14?201u:next+1;
        cp::observe(0,variant==12?up:y,resume,true);
        const auto settled=read(resume);
        const bool recovered=variant==0 || variant==3 || variant==14;
        if(variant==13)check(settled.decision!=Decision::allow,"untrusted landing renewed Y at its 100ms boundary");
        check((settled.decision==Decision::allow)==recovered &&
              (!recovered || (original.sequence && original.sequence==settled.sequence)),
              "only a corroborated same-owner contiguous landing retains held Y");
        cp::observe(0,up,resume+1,true);
        check(read(resume+1).decision==Decision::deny,"release after landing retires the authorization");
    }
    // AC145 held2. Relative times from 8548..8551. The actual transient
    // was not logged. Simulate incompatible live samples individually.
    for(std::string_view variant:{"clean","contact","zero","rolling","mode","mode_truck","rolling_truck",
            "same_frame","age99","age100","release","conflict","late_conflict","new","no_y","stance","attach",
            "episode","departure","generation","contact_change","action_change","mode_change","stance_change",
            "skipped","late","prior_gap","prior_change","repeated","owner","revoked","later_release","press_again"}) {
        begin(201,0);
        cp::observe(0,up,101,true);
        const bool withheld=variant=="new" || variant=="no_y";
        cp::observe(0,withheld?up:y,130,true);
        fixture::step(131,30);
        cp::observe(0,withheld?up:y,162,true);
        const auto initial_y=read(164);
        check((initial_y.decision==Decision::allow)==!withheld,"held2 starts with trusted Y only");
        if(variant=="prior_gap")++fixture::observed.physics_step;
        if(variant=="prior_change")++fixture::observed.airborne_episode;
        fixture::step(166,30);
        fixture::diagnostic_active=true;fixture::diagnostic_clock=198;
        auto& live_poll=fixture::diagnostic_sample;
        live_poll={true,0,2};
        if(variant=="clean" || variant=="contact" || variant=="stance" || variant=="mode" ||
           variant=="mode_truck")live_poll.state=201;
        if(variant=="contact" || variant=="mode_truck" || variant=="rolling_truck")live_poll.words[1]=0x4000;
        if(variant=="mode" || variant=="mode_truck")live_poll.crouch_mode=1;
        if(variant=="rolling" || variant=="rolling_truck")live_poll.state=100;
        if(variant=="stance")live_poll.words[0]=0x20;
        if(variant=="attach")live_poll.state=403;
        auto early_y=variant=="release" || variant=="no_y" || variant=="press_again"?up:y;
        if(variant=="conflict")early_y.left_trigger=255;
        if(variant=="revoked")fixture::native_ready=false;
        cp::observe(0,early_y,198,true);auto packet=early_y;cp::mask(0,packet);
        const bool direct=variant=="clean" || variant=="contact";
        check((read(199).decision==Decision::allow)==direct,"held2 ambiguous input cannot authorize a candidate");
        fixture::native_ready=true;
        fixture::diagnostic_active=false;
        if(variant=="same_frame"){
            cp::observe(0,y,199,true);
            check(read(199).decision!=Decision::allow,"same publication cannot confirm suspended Y");
        }
        if(variant=="skipped")++fixture::observed.physics_step;
        if(variant=="episode")++fixture::observed.airborne_episode;
        if(variant=="departure")++fixture::observed.air_departure;
        if(variant=="generation")++fixture::observed.selection_generation;
        if(variant=="action_change")++fixture::observed.action_generation;
        if(variant=="contact_change")++fixture::observed.contact_generation;
        if(variant=="mode_change")++fixture::observed.mode_generation;
        if(variant=="stance_change")fixture::observed.stance_and_push=0x20;
        if(variant=="owner")++fixture::observed.owner_generation;
        fixture::step(200,30);
        if(variant=="late")fixture::step(229,30);
        if(variant=="repeated"){
            fixture::diagnostic_active=true;fixture::diagnostic_clock=220;
            cp::observe(0,y,220,true);fixture::diagnostic_active=false;
            check(read(220).decision!=Decision::allow,"a second unmatched step still permits nothing");
        }
        const auto at=variant=="age100"?262u:variant=="age99"?261u:230u;
        auto next_y=variant=="release" || variant=="later_release" || variant=="no_y"?up:y;
        if(variant=="late_conflict")next_y.left_trigger=255;
        cp::observe(0,next_y,at,true);packet=next_y;cp::mask(0,packet);
        const auto recovered_y=read(at);
        const bool resume=direct || variant=="zero" || variant=="rolling" || variant=="mode" ||
            variant=="mode_truck" || variant=="rolling_truck" || variant=="same_frame" || variant=="age99" ||
            // AC279 spinelink3. Y stayed down in one flight, so none of these ends it.
            variant=="stance" || variant=="repeated" || variant=="late" || variant=="prior_gap";
        if((recovered_y.decision==Decision::allow)!=(resume || variant=="press_again"))std::cerr<<variant<<'\n';
        check((recovered_y.decision==Decision::allow)==(resume || variant=="press_again"),
              "held2 only corroborated Y resumes on the next uninterrupted AIR step");
        if(resume)check(initial_y.sequence && recovered_y.sequence==initial_y.sequence,
                        "held2 pressure recovery preserves physical press identity");
        if(variant=="press_again")check(recovered_y.sequence!=initial_y.sequence,"a fresh press uses its own sequence");
        if(variant=="zero")check(read(232).decision==Decision::allow,"held2 callback receives restored permission");
    }
    // Drive the real owner/action split. A live contact can differ from the
    // latest original step without conferring permission on a new press.
    for(unsigned fault=0;fault<6;++fault) {
        begin(100,0x4000);cp::observe(0,up,101,true);
        if(fault!=1 && fault!=4)cp::observe(0,y,102,true);
        fixture::diagnostic_active=true;fixture::diagnostic_clock=103;
        fixture::diagnostic_sample={true,100,1};fixture::diagnostic_sample.words[1]=0xc000;
        if(fault==3)fixture::diagnostic_sample.words[0]=0x20;
        auto held=fault==2 || fault==4?up:y;
        if(fault==5)held.left_trigger=255;
        cp::observe(0,held,103,true);
        const auto result=read(103);
        check(result.owner_generation && result.step && result.decision==
            (fault==0?Decision::allow:fault==1 || fault==3?Decision::unknown:Decision::deny),
            "contact-only race protects the owner and original edge, never a new or conflicting input");
        fixture::diagnostic_active=false;
        if(fault!=2 && fault!=4) {
            cp::observe(0,y,104,true);
            check(read(104).decision==(fault==0?Decision::allow:Decision::deny),"no revival from an invalid hold");
        }
    }
    begin(100,0x4000);cp::observe(0,up,101,true);cp::observe(0,y,102,true);
    ++fixture::observed.owner_generation;fixture::step(103);
    check(read(103).decision==Decision::stock,"a new rider generation cannot inherit a held press");
    d.walk_controls=true;
    begin(504,0);cp::observe(0,up,101,true);cp::observe(0,y,102,true);
    auto mount=y;
    check(cp::mask(0,mount) && mount.buttons==0x8000 && read(102).decision==Decision::deny,
          "on-foot Y still remounts and does not authorize a rail");
    begin(100,0xc000);cp::observe(0,up,101,true);auto shoulders=up;shoulders.buttons=0x300;
    cp::observe(0,shoulders,102,true);
    check(cp::mask(0,shoulders) && shoulders.buttons==0x8000 && read(102).decision==Decision::deny,
          "a projected dismount Y is not original intent");
    d.walk_controls=false;
    for(const unsigned code:{400u,401u,403u,404u,504u,701u}) {
        begin(201,0);cp::observe(0,up,101,true);cp::observe(0,y,102,true);
        check(read(102).decision==Decision::allow,"approach starts authorized");
        state(code,0);fixture::step(108);
        check(read(108).decision==Decision::deny && read(108).state==code,"attached or walking consumes held Y");
        state(201,0);fixture::step(122);cp::observe(0,y,124,true);
        check(read(124).decision==Decision::deny,"pop cannot recycle held Y");
        cp::observe(0,up,125,true);cp::observe(0,y,126,true);
        check(read(126).decision==Decision::allow,"fresh press after pop re-arms");
    }
    for(const unsigned conflict:{4u,5u,12u,13u,14u,16u,17u}) {
        begin(201,0);cp::observe(0,up,101,true);auto chord=y;
        if(conflict==16)chord.left_trigger=255;
        else if(conflict==17)chord.right_trigger=255;
        else chord.buttons|=static_cast<std::uint16_t>(1u<<conflict);
        cp::observe(0,chord,102,true);cp::observe(0,y,103,true);
        check(read(103).decision==Decision::deny,"conflicting edge cannot mature into a later Y");
    }
    begin(201,0);cp::observe(0,up,101,true);
    auto x=up;x.buttons=0x4000;cp::observe(0,x,102,true);cp::observe(0,up,103,true);
    for(unsigned at=120;at<280;at+=20){fixture::step(at);cp::observe(0,up,at,true);}
    cp::observe(0,y,280,true);
    check(read(280).decision==Decision::allow,"released air flip is not a Casper reservation");
    begin(201,0);cp::observe(0,up,101,true);cp::observe(0,y,102,true);fixture::step(120);
    check(!read(119).step && !read(271).step,"future or expired physical steps are unbound");
    check(read(202).decision==Decision::unknown && read(202).step==2,"pad timestamps are not renewed by physics");
    cp::observe(0,y,202,true);
    check(read(202).decision==Decision::deny,"a stale hold requires release");
    cp::observe(0,up,203,true);cp::observe(0,y,204,true);
    input::pad_outputs().read(0,205,false);
    check(!read(205).session,"focus loss revokes a published decision independently");
    d.controller=1;begin(100,0x4000);cp::observe(1,up,101,true);cp::observe(0,y,102,true);
    check(read(102).decision==Decision::deny,"wrong slot cannot donate Y");
    cp::observe(1,y,103,true);
    check(read(103).decision==Decision::allow && read(103).controller==1,"bound slot owns new Y");
    cp::observe(1,std::nullopt,104,true);
    check(read(104).decision==Decision::stock,"disconnect revokes authorization");
    cp::cancel_all();fixture::reset_frame();
}
void walk_counter_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    fixture::rider={1,2,3,4,5};
    fixture::native_ready=fixture::gesture_permitted=true;
    for(unsigned hz:{30u,60u,120u}) {
        for(const std::string_view fault:{"runout","wipeout","both","steady","unknown","missing","skipped",
            "late","reset","ride","disabled","tie","next","restart"}) {
            cp::cancel_all();
            fixture::reset_frame();
            auto& f=fixture::observed;
            f.state=504;f.airborne=false;f.flip_id=-1;
            auto def=definition();
            def.capture_buttons=0xf30f;def.control_order={14,15,12,8,9,16,17};
            def.walk_controls=fault!="disabled";
            check(cp::configure("walk",def,100).empty(),"walk observation configured");
            cp::observe(0,input::PadOutput{},101,true);
            const auto at=100u+1000u/hz;
            if(fault=="ride")f.state=100;
            fixture::walk_counts={9,4,fault!="unknown"};
            fixture::step(at,hz);
            f.state=504;
            if(fault=="restart") {
                cp::cancel_all();
                check(cp::configure("walk",def,at).empty(),"walk observation restarted");
            }
            const auto page=cp::steps("walk",{},at);
            check(page.has_value(),"walk baseline delivered");
            if(!page)continue;
            if(fault=="skipped")++f.physics_step;
            const auto expiry=at+(fault=="late"?151u:fault=="tie"?0u:1000u/hz);
            fixture::walk_counts={fault=="wipeout" || fault=="steady" || fault=="next"?9u:10u,
                fault=="reset"?3u:fault=="wipeout" || fault=="both"?5u:4u,fault!="missing"};
            fixture::step(expiry,hz);
            const auto subsequent=expiry+1000u/hz;
            if(fault=="next")++fixture::walk_counts.runouts;
            fixture::step(subsequent,hz);
            const auto rows=cp::steps("walk",page->cursor,subsequent);
            check(rows && rows->count==2,"expired and subsequent observations delivered together");
            if(!rows || rows->count!=2)continue;
            const auto& first=rows->rows[0];
            const auto& last=rows->rows[1];
            check(first.at==expiry && last.at==subsequent &&
                  first.walk_runout==(fault=="runout" || fault=="both" || fault=="tie") &&
                  first.walk_wipeout==(fault=="wipeout" || fault=="both"),
                  "only the original consecutive walking interval witnesses a counter increment");
            check(last.walk_runout==(fault=="next") && !last.walk_wipeout,
                  "the next step neither replays nor backdates failure evidence");
        }
    }
    cp::cancel_all();
    fixture::walk_counts={};
}
void walk_input_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    fixture::reset_frame();
    auto& frame=fixture::observed;
    frame.state=504;frame.airborne=false;frame.flip_id=-1;
    auto d=definition();
    d.capture_buttons=0xf30f;d.control_order={14,15,12,8,9,16,17};
    auto rail=d.rules.front();
    rail.action=program::Action::rail_align;rail.pattern.steps[0].code=15;
    rail.pattern.required_tags=2;rail.after_release=true;
    d.rules.push_back(rail);
    std::uint64_t now=100;
    const auto poll=[&](unsigned buttons) {
        input::PadOutput pad{};
        pad.buttons=static_cast<std::uint16_t>(buttons|0x10u);pad.left_x=9000;
        program::observe(0,pad,++now,true);
        check(program::mask(0,pad) && pad.left_x==9000 && (pad.buttons&0x10u),
            "walk preserves unrelated buttons and steering");
        return pad.buttons&~0x10u;
    };
    const auto configure=[&] {
        check(program::configure("walk",d,now).empty(),"walk layout acquired");
        const auto status=program::status("walk");
        check(status && status->walk_controls==d.walk_controls,"walk support reported accurately");
    };
    configure();
    check(!poll(0) && !poll(0x1000) && !poll(0x300),"walk projection is opt in");
    d.walk_controls=true;
    for(const unsigned control:{8u,9u,12u,14u,15u}) {
        auto missing=d;missing.capture_buttons&=~(1u<<control);
        check(!program::configure("walk",missing,now).empty(),"walk cannot use uncaptured buttons");
    }
    configure();
    // These two polls advance the observer independently, even for a held input.
    const auto held_polls=[&](unsigned buttons,unsigned expected) {
        const auto first_output=poll(buttons);
        const auto second_output=poll(buttons);
        return first_output==expected && second_output==expected;
    };
    check(held_polls(0x9000,0) && !poll(0),"startup holds are never walk edges");
    check(!poll(0x4000) && poll(0x5000)==0x1000 && !poll(0),"foot jump is native A even with X held");
    check(held_polls(0x1000,0x1000),"fresh foot A holds native jump");
    check(poll(0x9000)==0x8000 && !poll(0x1000),"mount supersedes jump without a second jump");
    const auto mount=program::press("walk",15,0,false,now);
    check(mount && mount->sequence && mount->released && mount->origin.state==504 &&
          !program::press("walk",15,mount->sequence,true,now),"walk Y remains readable but unavailable to grind claims");
    check(!poll(0x4000) && !poll(0x300) && !poll(0) && poll(0x8000)==0x8000,
          "only physical A and Y are mapped on foot");
    check(program::status("walk")->matches==0,"no grounded rail action for foot Y");
    frame.state=100;fixture::step(++now);
    input::PadOutput gap{};
    check(program::mask(0,gap) && gap.buttons==0 && !poll(0x8000),"physics remount revokes held Y before the next poll");
    check(!poll(0x100) && held_polls(0x300,0x8000),"two fresh shoulders dismount");
    frame.state=504;fixture::step(++now);
    check(!poll(0x300) && !poll(0) && poll(0x1000)==0x1000,"dismount does not auto mount");
    frame.state=100;fixture::step(++now);
    frame.state=504;fixture::step(++now);
    check(!poll(0x1000),"missed intermediate state still cancels foot jump");
    fixture::action_published=false;
    check(!poll(0x8000),"transport evidence alone cannot authorize a mount");
    fixture::action_published=true;
    check(!poll(0x8000) && !poll(0) && poll(0x8000)==0x8000,"late correlation needs a new physical edge");
    fixture::gesture_permitted=false;
    check(!poll(0x8000),"gesture guard cancels mount");
    fixture::gesture_permitted=true;
    check(!poll(0x8000),"mount cannot resurrect after gesture denial");
    frame.state=201;frame.airborne=true;
    check(!poll(0) && !poll(0x300),"airborne shoulders never dismount");
    frame.state=100;frame.airborne=false;
    check(!poll(0x300) && !poll(0x100) && !poll(0x300),"airborne shoulder cannot help a later dismount");
    for(const auto riding:{103u,401u}) {
        frame.state=riding;frame.rail_family=riding==401;
        check(!poll(0) && poll(0x300)==0x8000,"fresh chord dismounts from crouch or rail");
    }
    frame.rail_family=false;
    frame.state=100;frame.mode=1;
    for(const auto truck:{0x4000u,0x8000u}) {
        frame.contacts=truck;
        check(!poll(0) && !poll(0x300) && !poll(0),"short dismount waits through single-truck support");
        frame.contacts=0xc000;
        check(!poll(0),"first contact can still be part of the putdown");
        now+=67;fixture::step(now);
        check(held_polls(0,0x8000),"fresh mount edge after both trucks settle");
        frame.state=504;
        check(!poll(0),"buffered dismount never remounts");
        frame.state=100;frame.contacts=truck;
        check(!poll(0) && !poll(0x300),"one-truck chord is deferred");
        now+=500;frame.contacts=0xc000;
        check(!poll(0x300) && !poll(0),"stale held chord cannot dismount");
        frame.contacts=truck;
        check(!poll(0x300),"new chord while balancing");
        frame.airborne=true;
        check(!poll(0),"air cancels dismount");
        frame.airborne=false;frame.contacts=0xc000;
        check(!poll(0),"landing does not replay a dismount");
        frame.contacts=truck;
        check(!poll(0x300),"release the manual before a held dismount");
        frame.contacts=0xc000;
        check(!poll(0x300),"held chord waits through putdown");
        now+=67;fixture::step(now);
        check(poll(0x300)==0x8000,"held chord fires after putdown");
        now+=110;
        check(poll(0x300)==0x8000,"one continuous press through slow input delivery");
        now+=100;
        check(!poll(0x300) && !poll(0),"held chord can only fire once");
        frame.contacts=truck;
        check(!poll(0x300),"pending dismount before loss of permission");
        fixture::gesture_permitted=false;
        check(!poll(0),"no permission while settling");
        fixture::gesture_permitted=true;frame.contacts=0xc000;
        check(!poll(0),"permission restoration cannot replay dismount");
    }
    frame.state=300;
    check(!poll(0) && !poll(0x9300),"wipeout state has no projection");
    frame.state=504;
    for(unsigned fault=0;fault<5;++fault) {
        check(!poll(0) && poll(0x1000)==0x1000,"walking before authority loss");
        if(fault==0)program::tick(++now,false);
        if(fault==1)program::observe(0,input::PadOutput{},++now,false);
        if(fault==2)program::observe(0,std::nullopt,++now,true);
        if(fault==3){++frame.owner_generation;program::tick(++now,true);}
        if(fault==4)fixture::step(++now,60,true);
        input::PadOutput pad{};
        check(!program::mask(0,pad) && !pad.buttons,"menu, focus, device, owner or wipeout revokes walking");
        configure();
        check(held_polls(0x1000,0),"new owner cannot inherit held walking controls");
    }
    program::cancel_all();
    // Exercise real frame correlation, including a live mode mismatch and
    // a state change visible to the client before the physics callback.
    skater_control::State state;
    fixture::diagnostic_sample={true,504,0,{}};
    fixture::diagnostic_clock=now;fixture::diagnostic_active=true;
    frame=state.observe(now,{1,2,3,4,5},fixture::diagnostic_sample,{});
    configure();
    check(!poll(0) && poll(0x1000)==0x1000,"original 504 without a board selection admits a fresh jump");
    fixture::diagnostic_sample.crouch_mode=1;
    check(!poll(0x1000),"live mode mismatch interrupts jump");
    fixture::diagnostic_sample.crouch_mode=0;
    check(!poll(0x1000) && poll(0x8000)==0x8000,"foot input needs a new edge after mismatch");
    fixture::diagnostic_sample.state=100;
    check(!poll(0x8000),"client remount immediately ends projected Y");
    program::cancel_all();
    for(const auto truck:{0x4000u,0x8000u}) {
        for(unsigned fault=0;fault<4;++fault) {
            auto& live=fixture::diagnostic_sample;
            live={true,100,1,{}};live.words[1]=truck;
            const auto publish=[&] {
                fixture::diagnostic_clock=now;
                frame=state.observe(now,{1,2,3,4,5},live,{});
            };
            publish();configure();
            check(!poll(0) && !poll(0x300),"one-truck dismount has no Y yet");
            live.words[1]=0xc000;
            if(fault==1)live.state=201;
            if(fault==2)live.crouch_mode=2;
            check(!poll(fault==3?0x1000u:0u),"client leads physics without any action authority");
            live.state=100;live.crouch_mode=1;
            now+=32;publish();
            check(!poll(0),"new contact waits for a stable observation");
            now+=67;publish();
            check(poll(0)==(fault?0u:0x8000u),"only an uninterrupted contact handoff preserves dismount");
            program::cancel_all();
        }
    }
    fixture::diagnostic_active=false;fixture::diagnostic_sample={};fixture::diagnostic_clock=0;
    program::cancel_all();
}
// One gesture only. The input and client clocks need not coincide with
// physics publication. The truck contacts are scripted, never HIL evidence.
void single_successor_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    enum class Case { normal,release,tied,straddle,decline,missing,incomplete,
                      repress,expiry,bail,owner,unload,other,replace,stale,other_trigger,late,publication };
    const auto run=[](unsigned hz,unsigned poll,unsigned client,bool nose,unsigned route,Case kind) {
        cp::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        const bool air=route==1;
        auto def=definition();
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& rule=def.rules[0];rule.action=nose?cp::Action::balance_front:cp::Action::balance_rear;
        auto& pair=rule.pattern;
        pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;pair.required_tags=2;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
            input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        if(nose)std::swap(pair.steps[0],pair.steps[1]);
        auto airborne_rule=rule;airborne_rule.pattern.required_tags=1;def.rules.push_back(airborne_rule);
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
        def.capture_triggers=3;
        skater_control::State native;
        const float dt=1.f/static_cast<float>(hz);
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned contacts) {
            skater_control::Sample sample{true,state,state==201?2u:1u};sample.words[1]=contacts;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,dt);
            if(kind==Case::owner && at>=170)++fixture::observed.owner_generation;
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,dt,false});
        };
        publish(100,air?201u:100u,air?0u:0xc000u);
        check(cp::configure("test",def,100).empty(),"single successor program");
        input::PadOutput pad{};
        cp::observe(0,pad,100,true);
        const auto press=[&](bool down,std::uint64_t at) {
            pad.right_trigger=down?255:0;cp::observe(0,pad,at,true);
        };
        const auto stick=[&](int sign,std::uint64_t at) {
            pad.left_y=static_cast<std::int16_t>(sign*(nose?-20000:20000));
            cp::observe(0,pad,at,true);
        };
        if(kind==Case::straddle)stick(1,109);
        publish(110,air?201u:100u,air?0u:0xc000u);
        press(true,110);
        const auto edge=cp::press("test",17,0,false,110);
        check(edge && edge->sequence && !edge->claimed,"one fresh RT");
        const bool reserved=route!=2;
        cp::SupportTurnRequest turn{17,edge->sequence,kind==Case::expiry?171u:260u,skater_control::RevertSide::frontside};
        if(reserved) {
            auto reserve=turn;reserve.reserve=true;
            check(cp::support_turn("test",reserve,110).empty(),"reserve once");
        }
        const unsigned first=kind==Case::tied?110:110+1000/poll;
        const unsigned terminal=kind==Case::tied?110:110+3000/poll;
        const unsigned admit=terminal+1000/client;
        unsigned step=1;
        const auto advance=[&](unsigned at){
            while(110+step*1000/hz<=at) {
                publish(110+step*1000/hz,100,0xc000u);++step;
            }
        };
        if(kind!=Case::missing && kind!=Case::straddle){advance(first);stick(1,first);}
        if(kind==Case::release || kind==Case::decline || kind==Case::repress)press(false,first);
        advance(terminal);
        if(kind!=Case::missing && kind!=Case::incomplete)stick(-1,terminal);
        auto status=cp::status("test");
        check(status && !status->balance.pending && !status->balance.holding && !status->requests,
            "a waiting footprint cannot drive");
        const auto gesture=status->last_sequence;
        auto masked=pad;cp::mask(0,masked);
        check(!masked.right_y,"nothing delivered during reservation or policy wait");
        if(kind==Case::repress)press(true,terminal+1);
        if(kind==Case::other){pad.buttons=0x1000;cp::observe(0,pad,terminal+1,true);}
        if(kind==Case::unload) {
            (void)cp::drain_turn_journal();
            cp::release("test");
            const auto events=cp::drain_turn_journal();
            check(events.count==1 && events.rows[0].terminal==gesture &&
                std::string_view(events.rows[0].reason)=="released","release retains the terminal disposition");
        }
        if(kind==Case::other_trigger) {
            pad.left_trigger=255;cp::observe(0,pad,terminal+1,true);
            auto other=cp::press("test",16,0,false,terminal+1);
            check(other && other->sequence && !other->direct_candidate,"opposite trigger cannot become a direct parent");
            auto attempted=turn;attempted.control=16;attempted.sequence=other->sequence;
            check(!cp::support_turn("test",attempted,terminal+2).empty(),"opposite trigger cannot claim the waiting gesture");
        }
        if(kind==Case::late) {
            press(false,terminal+1);
            advance(260);stick(0,260);
            status=cp::status("test");
            check(status && status->balance.pending && status->requests==1 &&
                status->balance.input_sequence==gesture &&
                std::string_view(status->successor.reason)=="standalone","150 ms direct timeout retains standalone pair");
            turn.valid_until=540;
            check(!cp::support_turn("test",turn,260).empty(),"a larger native TTL cannot revive packaged RT");
            cp::release("test");return;
        }
        if(kind==Case::publication) {
            fixture::action_published=false;
            check(!cp::support_turn("test",turn,admit).empty() && !cp::status("test")->balance.pending,
                "missing action cannot admit the pair");
            fixture::action_published=true;
        }
        if(kind==Case::bail || kind==Case::owner) {
            publish(170,kind==Case::bail?300u:100u,0xc000u);
            cp::observe(0,pad,170,true);
        }
        if(kind==Case::replace) {
            stick(1,terminal+1);stick(-1,terminal+2);
            status=cp::status("test");
            check(status && status->last_sequence!=gesture,"fresh equal-priority pair supersedes once");
        }
        if(kind==Case::decline){
            auto decline=turn;decline.decline=true;
            check(cp::support_turn("test",decline,admit).empty(),"policy declines direct turn");
            check(!cp::support_turn("test",turn,admit).empty(),"declined edge cannot be reused");
            stick(0,admit);status=cp::status("test");
            check(status && status->balance.pending && status->requests==1 &&
                status->balance.input_sequence==gesture,"standalone balance retains the original pair");
            cp::release("test");return;
        }
        if(kind==Case::stale){
            cp::tick(1000,true);
            check(!cp::support_turn("test",turn,1000).empty(),"original expiry cannot move");
            cp::release("test");return;
        }
        advance(admit);
        const auto refusal=cp::support_turn("test",turn,admit);
        const bool expect=kind==Case::normal || kind==Case::release || kind==Case::tied || kind==Case::replace || kind==Case::publication;
        status=cp::status("test");
        if(!expect){
            check(!status || (!status->balance.pending && !status->balance.holding && status->requests<=1),
                "no successor across an incomplete throw, straddle, re-press, expiry, conflict or lost owner");
            cp::release("test");return;
        }
        check(refusal.empty() && status && status->balance.pending && status->requests==2 &&
            status->balance.input_sequence==(kind==Case::replace?status->last_sequence:gesture) &&
            status->balance.recognized_at==(kind==Case::replace?terminal+2:terminal) &&
            status->successor.parent==edge->sequence && status->successor.first>edge->sequence &&
            status->successor.terminal==status->balance.input_sequence,
            "one turn and one original pair in journal order");
        check(!cp::support_turn("test",turn,admit).empty(),"turn admission is single use");
        bool delivered=false;
        for(unsigned i=1;i<=hz;++i) {
            const auto at=admit+i*1000/hz;
            const bool turning=i<=hz/2;
            publish(at,turning?101u:100u,turning?0xc000u:(nose?0x8000u:0x4000u));
            stick(0,at);
            check(cp::hold("test",cp::Hold::balance,true,at,status->balance.input_sequence).empty(),
                "only the original pair can renew balance");
            masked=pad;cp::mask(0,masked);
            delivered|=masked.right_y==(nose?20000:-20000);
        }
        status=cp::status("test");
        check(delivered && status && status->balance.supported && status->requests==2,
            "native turn return and independent truck samples admit exactly one balance");
        cp::release("test");
    };
    for(unsigned hz:{30u,60u,120u})for(unsigned poll:{30u,60u,120u})for(unsigned client:{30u,60u,120u})
        for(unsigned route:{0u,1u,2u})for(bool nose:{false,true})
            for(auto action:{Case::normal,Case::release})run(hz,poll,client,nose,route,action);
    for(auto action:{Case::tied,Case::straddle,Case::decline,Case::missing,Case::incomplete,Case::repress,
                     Case::expiry,Case::bail,Case::owner,Case::unload,Case::other,Case::replace,Case::stale,Case::other_trigger,Case::late,Case::publication})
        run(60,60,60,false,2,action);
    for(unsigned i=0;i<6;++i)run(60,60,60,false,2,Case::replace);
    const auto journal=cp::drain_turn_journal();
    check(journal.count==journal.rows.size() && journal.lost>0 && !cp::drain_turn_journal().count,
        "bounded journal discloses overflow and never replays drained records");
    cp::cancel_all();fixture::reset_frame();
}
}
#if defined(DINGOSDK_DEV_TOOLS)
static void board_rate_cases() {
    namespace state=dingosdk::game::build::v20260929::skater_state;
    namespace body=dingosdk::game::build::v20260929::skater_body;
    namespace physical=dingosdk::skater_physics;
    const auto owner=fixture::rider;
    constexpr std::uintptr_t holder=0x10000,physics=0x20000,parts=0x30000;
    for(unsigned fault=0;fault<5;++fault) {
        unsigned checked{};
        const auto read=[&](std::uintptr_t at,auto& value) {
            using T=std::remove_reference_t<decltype(value)>;
            if constexpr(std::is_same_v<T,std::uintptr_t>) {
                if(at==owner.core+state::board_holder_offset)value=holder;
                else if(at==holder+state::board_physics_offset)value=physics;
                else if(at==physics)value=owner.base+state::board_physics_vtable;
                else if(at==physics+state::physics_bodies_offset)value=parts+(++checked==2 && fault==1?16:0);
                else if(at>=parts && (at-parts)%state::physics_body_size==state::body_owner_offset)
                    value=fault==2?0:physics;
                else return false;
            } else if constexpr(std::is_same_v<T,std::uint32_t>) {
                if(at==parts)value=state::board_body_count;
                else if(at>=parts && (at-parts)%state::physics_body_size==state::body_pending_flags_offset)
                    value=state::body_pending_spin;
                else return false;
            } else {
                const auto offset=(at-parts)%state::physics_body_size;
                const auto index=(at-parts)/state::physics_body_size;
                if(offset==body::body_transform_offset+12*sizeof(float))value={float(index),1,2};
                else if(offset==state::body_spin_offset) {
                    if(fault==3 && index==8)return false;
                    value={1,2,fault==4?std::numeric_limits<float>::infinity():3.f};
                } else if(offset==state::body_velocity_offset)value={0,3,4};
                else return false;
            }
            return true;
        };
        const auto rates=physical::detail::board_rates(read,owner);
        for(std::size_t i=0;i<rates.parts.size();++i) {
            const auto& sample=rates.parts[i];
            check(sample.known==(fault==0 || (fault==3 && i!=4)),"unknown rate is never a measured zero");
            if(sample.known)check(sample.position[0]==float(i==4?8:i) && sample.velocity[1]==3 &&
                sample.spin[2]==3 && sample.pending==state::body_pending_spin,"rates use the original board pool");
        }
    }
}
#endif
// AC126 rise and neutral bracket RT with 200/1 -> 201/1 -> 201/2.
// Simulate a publication completing between two synchronous locked reads.
// Neither a later physics timestamp nor a later poll may repair the edge. A
// press that beats its publication belongs to the flight step before it.
// RT at any moment of a takeoff keeps an origin a guided flight accepts.
static void rt_takeoff_sweep_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    struct Phase {unsigned state,mode,trucks;int flip;};
    using Route=std::array<Phase,10>;
    constexpr Phase ride{100,1,0xc000,-1},crouch{100,0,0xc000,1},both{103,0,0xc000,1},one{103,0,0x4000,1},
        rise{200,0,0,1},lift{201,0,0,1},air{201,2,0,1},glide{201,2,0,-1};
    constexpr std::array routes{
        Route{ride,crouch,crouch,both,one,rise,air,air,air,glide},
        Route{ride,crouch,crouch,both,one,lift,air,air,air,glide},
        Route{ride,ride,ride,both,one,rise,air,air,air,glide},
        Route{ride,crouch,crouch,both,one,rise,rise,lift,air,air},
        Route{ride,crouch,crouch,both,one,Phase{200,0,0,31},Phase{201,2,0,31},Phase{201,2,0,31},Phase{201,2,0,31},Phase{201,2,0,31}},
        // Off a ramp without a jump.
        Route{ride,ride,ride,Phase{103,1,0xc000,-1},Phase{200,1,0,-1},Phase{201,1,0,-1},Phase{201,2,0,-1},glide,glide,glide}};
    fixture::rider={1,2,3,4,5};fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
    unsigned total=0,missed=0,landings=0;
    std::array<unsigned,routes.size()> lost{};
    for(std::size_t route=0;route<routes.size();++route)
    for(const unsigned period:{17u,33u})for(const unsigned lead:{0u,1u,4u,9u,15u})for(const unsigned offset:{0u,1u,2u,3u})
    for(unsigned press=period*2+4;press<period*9;press+=3) {
        const auto& phases=routes[route];
        cp::cancel_all();fixture::reset_frame();fixture::diagnostic_active=false;
        skater_control::State native;
        auto& frame=fixture::observed;
        const auto publish=[&](unsigned at,const Phase& v) {
            skater_control::Sample sample{true,v.state,v.mode};sample.words[1]=v.trucks;
            frame=native.observe(at,{1,2,3,4,5},sample,{true,v.flip,6},false,static_cast<float>(period)/1000.f);
            if(fixture::listener)fixture::listener({fixture::rider,{},{},frame,at,frame.physics_seconds,false});
        };
        publish(1000-period,{201,2,0,-1});publish(1000,phases[0]);
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        check(cp::configure("rt",def,1000).empty(),"RT takeoff configures");
        std::size_t row=0;
        for(unsigned now=1001;now<=1000+press+4;++now) {
            if(now==1000+period*(row+1) && row+1<phases.size())publish(now,phases[++row]);
            if((now+offset)%4)continue;
            input::PadOutput pad{};if(now>=1000+press)pad.right_trigger=255;
            const auto& live=phases[now+lead>=1000+period*(row+1) && row+1<phases.size()?row+1:row];
            fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
            fixture::diagnostic_sample={true,live.state,live.mode};fixture::diagnostic_sample.words[1]=live.trucks;
            cp::observe(0,pad,now,true);
        }
        fixture::diagnostic_clock=1000+press+4;
        const auto edge=cp::press("rt",17,0,false,1000+press+4);
        ++total;
        const bool kept=edge && edge->sequence && edge->origin.valid && edge->origin.sampled_at<=edge->at;
        if(!kept){++missed;++lost[route];}
        // The same race while landing is not a takeoff.
        if(press<period*2+7) {
            skater_control::State down;
            cp::cancel_all();fixture::reset_frame();
            frame=down.observe(1000-period,{1,2,3,4,5},{true,201,2},{true,-1,6});
            frame=down.observe(1000,{1,2,3,4,5},{true,201,2},{true,-1,6});
            check(cp::configure("rt",def,1000).empty(),"RT landing configures");
            fixture::diagnostic_clock=1004;fixture::diagnostic_sample={true,100,1};fixture::diagnostic_sample.words[1]=0xc000;
            input::PadOutput pad{};cp::observe(0,pad,1004,true);pad.right_trigger=255;
            fixture::diagnostic_clock=1008;cp::observe(0,pad,1008,true);
            const auto touch=cp::press("rt",17,0,false,1008);
            landings+=touch && touch->origin.valid;
        }
    }
    fixture::diagnostic_active=false;fixture::diagnostic_sample={};fixture::diagnostic_clock=0;cp::cancel_all();
    if(missed){std::cerr<<"RT lost in "<<missed<<" of "<<total<<" takeoffs:";for(const auto n:lost)std::cerr<<' '<<n;std::cerr<<'\n';}
    check(!missed,"RT keeps its origin through every takeoff");
    check(!landings,"a landing never borrows a takeoff origin");
}
static void rt_publication_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    enum class Race {state_only,mode_only,both,late,missing,owner,flight,departure,step,selection,contact,
        other_trigger,wrong_slot,focus,disabled,simultaneous,stale,late_flight,landed,
        unset,unset_step,unset_stale,unset_flight,unset_contact};
    for(const auto fault:{Race::state_only,Race::mode_only,Race::both,Race::late,Race::missing,
            Race::owner,Race::flight,Race::departure,Race::step,Race::selection,Race::contact,
            Race::other_trigger,Race::wrong_slot,Race::focus,Race::disabled,Race::simultaneous,
            Race::stale,Race::late_flight,Race::landed,
            // AC259 spinefull2: the selector read zero as the mode changed.
            Race::unset,Race::unset_step,Race::unset_stale,Race::unset_flight,Race::unset_contact}) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=fault!=Race::disabled;
        check(program::configure("rt",def,100).empty(),"RT observation configured");
        input::PadOutput pad{};
        program::observe(0,pad,100,true);
        skater_control::State native;
        const skater_control::Owner owner_key{1,2,3,4,5};
        const bool unset=fault>=Race::unset;
        const skater_control::Sample before{true,fault==Race::mode_only || unset?201u:200u,1};
        const skater_control::Sample live{true,201,fault==Race::state_only?1u:2u};
        const auto prior_frame=native.observe(fault==Race::stale || fault==Race::unset_stale?89:120,owner_key,before,{true,-1,6});
        fixture::observed=prior_frame;
        const auto next_frame=native.observe(fault==Race::late || fault==Race::late_flight?151:150,owner_key,live,{true,-1,6});
        auto arriving=next_frame;
        if(fault==Race::owner)++arriving.owner_generation;
        if(fault==Race::flight || fault==Race::late_flight || fault==Race::unset_flight)++arriving.airborne_episode;
        if(fault==Race::departure)++arriving.air_departure;
        if(fault==Race::step)++arriving.physics_step;
        if(fault==Race::selection)++arriving.selection_generation;
        if(fault==Race::contact)arriving.contacts=0x4000;
        if(fault!=Race::missing && fault!=Race::stale && fault!=Race::landed &&
           (!unset || fault==Race::unset_step || fault==Race::unset_flight))fixture::rt_publication=arriving;
        fixture::diagnostic_sample=live;if(unset)fixture::diagnostic_sample.state=0;
        if(fault==Race::landed || fault==Race::unset_contact)fixture::diagnostic_sample.words[1]=0x4000;fixture::diagnostic_clock=151;fixture::diagnostic_active=true;
        if(fault==Race::other_trigger)pad.left_trigger=255;else pad.right_trigger=255;
        if(fault==Race::simultaneous)pad.buttons=0x4000;
        program::observe(fault==Race::wrong_slot?1u:0u,pad,150,fault!=Race::focus);
        fixture::rt_publication.reset();
        fixture::observed=next_frame;fixture::diagnostic_sample=live;fixture::diagnostic_clock=177;
        if(fault==Race::missing || fault==Race::unset)program::observe(0,pad,177,true);
        const auto control=fault==Race::other_trigger?16u:17u;
        const auto edge=program::press("rt",control,0,false,177);
        if(fault==Race::wrong_slot || fault==Race::focus) {
            check(!edge || !edge->sequence,"RT requires active slot and focus");
            continue;
        }
        check(edge && edge->sequence && edge->at==150,"retained single physical RT timestamp");
        const bool allowed=fault==Race::state_only || fault==Race::mode_only ||
            fault==Race::both || fault==Race::simultaneous;
        const bool preceding=fault==Race::late || fault==Race::missing ||
            fault==Race::unset || fault==Race::unset_step;
        const auto claim=program::press("rt",control,edge->sequence,true,177);
        if(allowed)check(edge->origin==next_frame && claim && claim->claimed,
            "RT admits only the exact authenticated on-time step");
        else if(preceding)check(edge->origin==prior_frame && edge->current==next_frame && claim && claim->claimed,
            "RT ahead of its publication keeps the flight step before it");
        else check(!edge->origin.valid && !claim,"RT cannot claim an invalid origin");
        if(fault==Race::simultaneous) {
            const auto button=program::press("rt",14,0,false,177);
            check(button && !button->sequence,"RT reread cannot requalify X");
            program::observe(0,pad,177,true);
            const auto later=program::press("rt",14,0,false,177);
            check(later && later->at==177 && later->origin==next_frame,"X waits for its own matched poll");
        }
    }
    program::cancel_all();fixture::diagnostic_active=false;fixture::diagnostic_sample={};fixture::diagnostic_clock=0;
}
// First full touchdown, contact-only RT race into a temporary one-truck
// interval, then first restored full support. Exercise both truck masks.
static void restored_landing_cases(){
    using namespace dingosdk;
    namespace program=control_program;
    for(unsigned hz:{30u,60u,120u})
    for(unsigned mask:{0x4000u,0x8000u})
    for(std::string_view fault:{"restored","no_air","wrong_truck","first_missing","foreign","jump",
         "no_hold","released","button","intervening","selection","stance","new_air","zero",
         "switch","rail","replaced","again","timed_out","late_reserve","moved","wrong_step","new_attempt",
         "flip","partial","broken_time","no_reserve","consume_twice","early","only_one","double_read","stale_poll","unproven_middle","last_change"}) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        const auto dt=1.f/static_cast<float>(hz);
        const unsigned gap=1000u/hz;
        auto def=definition();def.capture_triggers=3;def.observe_motion=fault!="disabled";
        def.observe_contacts=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& pair=def.rules[0].pattern;
        pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
            input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        def.rules[0].action=program::Action::balance_rear;
        pair.required_tags=2;
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,fault=="wrong_program"?16u:17u};
        if(fault=="nobalance")def.support_turn.reset();
        check(program::configure("rt",def,100).empty(),"landing config");
        input::PadOutput pad{};program::observe(0,pad,100,true);
        const std::uint64_t now=400;
        skater_control::State native;
        const skater_control::Owner who{1,2,3,4,5};
        const auto publish=[&](std::uint64_t at,skater_control::Sample sample){
            fixture::observed=native.observe(at,who,sample,{true,-1,6},false,dt);
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,dt,false});
        };

        skater_control::Sample air{true,201,2},full{true,100,1};
        full.words[1]=0xc000;
        auto partial=full;
        partial.words[1]=mask;
        publish(now-4*gap,air);
        publish(now-3*gap,air);
        publish(now-2*gap,fault=="no_air"?full:air);
        publish(now-gap,full);
        const auto first=fixture::observed;
        pad.right_trigger=255;
        fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
        fixture::diagnostic_sample=partial;
        program::observe(0,pad,now,true);
        if(fault=="double_read")program::observe(0,pad,now+1,true);
        const auto inspect=[&](std::uint64_t at){
            fixture::diagnostic_clock=at;
            return program::press("rt",17,0,false,at);
        };
        const auto raw=inspect(now);
        check(raw && !raw->origin.valid && !raw->landing_truck.valid && !raw->direct_candidate,
              "unloading never authenticates the generic RT");
        auto changed=partial;
        changed.words[1]=0xc000u^mask;
        const auto step=[&](std::uint64_t at,skater_control::Sample sample,bool middle){
            fixture::diagnostic_sample=sample;
            auto f=native.observe(at,who,sample,{true,-1,6},false,dt);
            if(middle){
                if(fault=="foreign")++f.owner_generation;
                if(fault=="selection")++f.selection_generation;
                if(fault=="jump")++f.physics_step;
                if(fault=="stance")f.stance_and_push|=0x20u;
                if(fault=="new_air")++f.airborne_episode;
                if(fault=="new_attempt")++f.airborne_started_at;
                if(fault=="flip")f.flip_id=1;
                if(fault=="broken_time")f.sampled_at=now-1;
            }
            fixture::observed=f;
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},f,f.sampled_at,dt,false});
        };
        if(fault!="first_missing")step(now+2,fault=="wrong_truck"?changed:partial,false);
        const auto single=inspect(now+2);
        check(single && !single->landing_truck.valid,"partial is never enough");
        if(fault=="early"){
            program::SupportTurnRequest req{17,raw->sequence,now+180,skater_control::RevertSide::frontside};
            req.reserve=true;req.landing_step=first.physics_step;
            check(!program::support_turn("rt",req,now+2).empty(),"no early reservation");
        }
        if(fault=="button" || fault=="intervening")pad.buttons=0x4000;
        if(fault=="released" || fault=="replaced")pad.right_trigger=0;
        if(fault!="no_hold"){
            if(fault=="unproven_middle")fixture::diagnostic_sample=full;
            fixture::diagnostic_clock=now+4;
            program::observe(0,pad,now+4,true);
        }
        if(fault=="intervening" || fault=="replaced"){
            pad.buttons=0;pad.right_trigger=255;
            fixture::diagnostic_clock=now+5;program::observe(0,pad,now+5,true);
        }
        auto middle=partial;
        if(fault=="zero")middle.words[1]=0;
        if(fault=="switch")middle=changed;
        if(fault=="rail")middle.state=401;
        if(fault=="again")middle=full;
        if(fault!="only_one") {
            step(now+gap,middle,true);
            if(fault!="no_hold" && fault!="stale_poll"){
                fixture::diagnostic_clock=now+gap+1;
                program::observe(0,pad,now+gap+1,true);
            }
            step(now+gap*2,partial,false);
            if(fault!="no_hold" && fault!="stale_poll"){
                if(fault=="last_change")fixture::diagnostic_sample=full;
                fixture::diagnostic_clock=now+gap*2+1;
                program::observe(0,pad,now+gap*2+1,true);
            }
        }
        const auto restore=now+gap*(fault=="only_one"?1u:3u);
        step(restore,fault=="partial"?partial:full,false);
        if(fault=="moved")step(restore+1,full,false);
        const auto at=fault=="timed_out"?now+150:restore+1;
        const auto edge=inspect(at);
        const bool proven=fault=="restored" || fault=="last_change" || fault=="early" || fault=="consume_twice" ||
            fault=="only_one" || fault=="wrong_step" || fault=="late_reserve" || fault=="no_reserve";
        const bool witnessed=edge && edge->sequence==raw->sequence && edge->landing_truck.valid;
        if(proven!=witnessed)std::cerr<<hz<<" mask "<<mask<<" "<<fault<<" witness="<<witnessed<<"\n";
        check(proven==witnessed,"only a continuous, independently confirmed recovery qualifies");
        if(witnessed)check(edge->landing_truck==first && !edge->origin.valid && !edge->direct_candidate,
            "touchdown clock and invalid generic origin retained");
        program::SupportTurnRequest req{17,raw->sequence,now+180,skater_control::RevertSide::frontside};
        req.landing_step=first.physics_step+unsigned(fault=="wrong_step");
        req.reserve=fault!="no_reserve";
        if(fault=="late_reserve")req.valid_until=first.sampled_at+251;
        const auto reason=program::support_turn("rt",req,at);
        const bool allow=fault=="restored" || fault=="last_change" || fault=="early" || fault=="consume_twice" || fault=="only_one";
        check(allow==reason.empty(),"no unsupported reservation or direct launch");
        if(allow){
            req.reserve=false;
            check(program::support_turn("rt",req,at).empty(),"confirmed restoration admits the turn");
            check(!program::support_turn("rt",req,at).empty(),"restoration cannot replay");
        }
    }
    program::cancel_all();fixture::diagnostic_active=false;fixture::gesture_permitted=true;
}
// AC202 acidlink1: the trucks keep changing contact for a few steps after
// touchdown. RT pressed between a change and its publication keeps the step
// published before it, only during that touchdown.
static void settling_edge_cases(){
    using namespace dingosdk;
    namespace program=control_program;
    for(unsigned hz:{30u,60u,120u})
    for(unsigned control:{16u,17u})
    for(unsigned mask:{0x4000u,0x8000u})
    for(std::string_view fault:{"settle","first_wheel","flicker","no_change","late","no_air","gap","rail","flip","stance",
            "state","stale","airborne_state","losing","other_rider","entering","entering_still","entering_grind"}) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        const bool entering=fault.substr(0,8)=="entering";
        const auto dt=1.f/static_cast<float>(hz);
        const unsigned gap=1000u/hz;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;def.observe_contacts=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,17u};
        check(program::configure("rt",def,100).empty(),"settling config");
        input::PadOutput pad{};program::observe(0,pad,100,true);
        std::uint64_t now=400;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,skater_control::Sample sample,int flip=-1){
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,flip,6},false,dt);
            if(fault=="gap" && sample.words[1])++fixture::observed.physics_step;
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,dt,false});
        };
        skater_control::Sample air{true,201,1},one{true,100,1},two{true,100,1};
        one.words[1]=mask;two.words[1]=0xc000u;
        if(fault=="rail")one.state=401;
        if(fault=="stance")one.words[0]=0x40u;
        if(entering){air.crouch_mode=2;one.crouch_mode=2;}
        publish(now,fault=="no_air"?two:air);now+=gap;
        publish(now,fault=="no_air"?two:air);now+=gap;
        if(fault!="first_wheel" && fault!="airborne_state") {
            publish(now,one,fault=="flip"?2:-1);now+=gap;
            if(fault=="flicker"){publish(now,two);now+=gap;publish(now,one);now+=gap;}
            if(fault=="losing"){publish(now,two);now+=gap;}
            if(fault=="late")for(const auto end=now+300;now<end;now+=gap)publish(now,one);
        }
        const auto before=fixture::observed;
        auto live=fault=="first_wheel" || fault=="airborne_state"?one:two;
        if(fault=="no_change" || fault=="losing")live=one;
        if(fault=="airborne_state")live.state=300;
        if(fault=="state")live.state=103;
        if(entering){live=one;live.crouch_mode=fault=="entering_still"?2:0;}
        if(fault=="entering_grind")live.state=401;
        const std::uint64_t at=before.sampled_at+(fault=="stale"?61:gap-2);
        (control==17?pad.right_trigger:pad.left_trigger)=255;
        fixture::diagnostic_active=true;fixture::diagnostic_clock=at;fixture::diagnostic_sample=live;
        if(fault=="other_rider")fixture::rider.entity=9;
        program::observe(0,pad,at,true);
        const auto edge=program::press("rt",control,0,false,at);
        const bool kept=edge && edge->origin.valid;
        // RT on the very first truck already has its own witness (restored_landing_cases).
        const bool expected=(fault=="settle" && control==16) || fault=="first_wheel" || fault=="flicker" || fault=="no_change" ||
            fault=="entering" || fault=="entering_still" ||
            // The next jump has begun. RT may belong to that one.
            (fault=="state" && control==17);
        if(kept!=expected)std::cerr<<hz<<" control "<<control<<" mask "<<mask<<" "<<fault<<" kept="<<kept<<"\n";
        check(kept==expected,"only a settling touchdown keeps the trigger's published step");
        if(kept && entering)check(edge->origin.airborne && edge->origin.physics_step+1==before.physics_step,
            "a landing step in the air's own mode gives the last step in the air");
        else if(kept)check(edge->origin==before,"the kept step is the one published before the press");
        fixture::rider={1,2,3,4,5};
    }
    program::cancel_all();fixture::diagnostic_active=false;fixture::gesture_permitted=true;
}
static void restoring_edge_cases(){
    using namespace dingosdk;
    namespace program=control_program;
    for(unsigned hz:{30u,60u,120u})
    for(unsigned mask:{0x4000u,0x8000u})
    for(std::string_view fault:{"restore","no_air","too_late","second_full","no_hold","unpressed","button","release",
        "new_press","start","recheck","no_neutral","old_neutral","swapped","selector","flip","phase","direction","lost","extra",
        "later","skip","wrong_step","no_reserve","released_after","invalid_hold","full","no_partial","no_press","owner"}) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        const auto dt=1.f/static_cast<float>(hz);
        const unsigned gap=1000u/hz;
        auto def=definition();def.capture_triggers=3;def.observe_motion=fault!="disabled";
        def.observe_contacts=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& pair=def.rules[0].pattern;
        pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
            input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        def.rules[0].action=program::Action::balance_rear;
        pair.required_tags=2;
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,fault=="wrong_program"?16u:17u};
        if(fault=="nobalance")def.support_turn.reset();
        check(program::configure("rt",def,100).empty(),"landing config");
        input::PadOutput pad{};program::observe(0,pad,100,true);
        const std::uint64_t now=400;
        skater_control::State native;
        const skater_control::Owner who{1,2,3,4,5};
        const auto publish=[&](std::uint64_t at,skater_control::Sample sample){
            fixture::observed=native.observe(at,who,sample,{true,-1,6},false,dt);
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,dt,false});
        };

        skater_control::Sample air{true,201,2},full{true,100,1};
        full.words[1]=0xc000;
        auto partial=full;
        partial.words[1]=mask;
        // AC138 short42m. At 30 Hz use -101, -66, -33, 0, +2 ms.
        const auto first_at=now-(fault=="too_late"?101u:2*gap);
        publish(first_at-gap-4,air);
        publish(first_at-gap-2,fault=="no_air"?full:air);
        publish(first_at,full);
        const auto first=fixture::observed;
        if(fault=="extra")publish(now-gap-3,full);
        if(fault=="direction")pad.left_y=29198;
        if(fault=="unpressed")pad.left_trigger=255;
        if(fault!="no_neutral")program::observe(0,pad,now-gap-3,true);
        pad={};
        if(fault=="old_neutral")publish(now-gap-2,partial);
        auto middle=partial;
        if(fault=="swapped")middle.words[0]=0x20;
        if(fault=="lost")middle.words[1]=0;
        if(fault=="phase")middle.crouch_mode=2;
        if(fault=="full")middle=full;
        if(fault!="no_partial")publish(now-gap,middle);
        if(fault=="owner")++fixture::observed.owner_generation;
        if(fault=="skip")++fixture::observed.physics_step;
        if(fault=="selector")++fixture::observed.selection_generation;
        if(fault=="flip")fixture::observed.flip_id=0;
        pad.right_trigger=fault=="no_press"?0:255;
        if(fault=="start")pad.buttons=0x10;
        fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
        fixture::diagnostic_sample=full;
        program::observe(0,pad,now,true);
        const auto raw=program::press("rt",17,0,false,now);
        check(!raw || !raw->landing_truck.valid,"no grant before first restoration");
        if(fault=="recheck")program::observe(0,pad,now+1,true);
        publish(now+2,full);
        fixture::diagnostic_clock=now+2;
        auto unconfirmed=program::press("rt",17,0,false,now+2);
        check(!unconfirmed || !unconfirmed->landing_truck.valid,"restoration still requires fresh held proof");
        if(fault=="release" || fault=="new_press")pad.right_trigger=0;
        if(fault=="button")pad.buttons=0x1000;
        if(fault=="invalid_hold")fixture::diagnostic_sample=partial;
        fixture::diagnostic_clock=now+4;
        if(fault!="no_hold")program::observe(0,pad,now+4,true);
        fixture::diagnostic_sample=full;
        if(fault=="new_press"){
            pad.right_trigger=255;
            fixture::diagnostic_clock=now+5;
            program::observe(0,pad,now+5,true);
        }
        if(fault=="second_full")publish(now+gap+2,full);
        const auto at=now+(fault=="later"?150u:fault=="second_full"?gap+3:6u);
        fixture::diagnostic_clock=at;
        const auto edge=program::press("rt",17,0,false,at);
        const bool witnessed=edge && edge->landing_truck.valid;
        const bool valid=fault=="restore" || fault=="no_reserve" || fault=="wrong_step" || fault=="released_after";
        if(valid!=witnessed)std::cerr<<hz<<" mask "<<mask<<" "<<fault<<" witness="<<witnessed<<"\n";
        check(valid==witnessed,"only verified first restoration can witness RT");
        if(witnessed) {
            check(raw && edge->sequence==raw->sequence && edge->landing_truck==first &&
                !edge->origin.valid && !edge->direct_candidate,"return original full without generic grant");
            program::SupportTurnRequest req{17,raw->sequence,now+180,skater_control::RevertSide::frontside};
            req.landing_step=first.physics_step+unsigned(fault=="wrong_step");
            req.reserve=fault!="no_reserve";
            const auto result=program::support_turn("rt",req,at);
            const bool allow=fault=="restore" || fault=="released_after";
            check(allow==result.empty(),"restoration needs original identity and reservation");
            if(allow) {
                if(fault=="released_after"){
                    pad.right_trigger=0;
                    fixture::diagnostic_clock=at+1;
                    program::observe(0,pad,at+1,true);
                }
                req.reserve=false;fixture::diagnostic_clock=at+2;
                check((fault=="restore")==program::support_turn("rt",req,at+2).empty(),"recheck at execution");
                check(!program::support_turn("rt",req,at+2).empty(),"no repeated turn");
            }
        }
    }
    program::cancel_all();fixture::diagnostic_active=false;fixture::gesture_permitted=true;
}
static void landing_rt_cases(){
    using namespace dingosdk;
    namespace program=control_program;

    for(unsigned hz:{30u,60u,120u})
    for(std::string fault:{"landing","left_truck","interleaved","old","wrong_step","no_step","no_reserve",
           "too_long","release","both","missing","later_poll","same_tick","no_history","lost_press",
           "moved","change_after","twice","wait_gen","no_air","skip_first","timed_out",
           "ordinary","changed_stance","push","grab_conflict","flip","flip_unknown","no_origin","owner","flight","departure",
           "action","selection","object","mode","contact","backwards","jumped","stale","clock","other_trigger","button",
           "changed_sample","wrong_slot","focus","disabled","wrong_program","new_attempt","wait","late_reserve","nobalance"}) {
        program::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        const auto dt=1.f/static_cast<float>(hz);
        const unsigned gap=1000u/hz;
        auto def=definition();def.capture_triggers=3;def.observe_motion=fault!="disabled";
        def.observe_contacts=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& pair=def.rules[0].pattern;
        pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
            input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        def.rules[0].action=program::Action::balance_rear;
        pair.required_tags=2;
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,fault=="wrong_program"?16u:17u};
        if(fault=="nobalance")def.support_turn.reset();
        check(program::configure("rt",def,100).empty(),"landing config");
        input::PadOutput pad{};program::observe(0,pad,100,true);
        const std::uint64_t now=400;
        skater_control::State native;
        const skater_control::Owner who{1,2,3,4,5};
        const auto publish=[&](std::uint64_t at,skater_control::Sample sample){
            fixture::observed=native.observe(at,who,sample,{true,-1,6},false,dt);
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,dt,false});
        };
        skater_control::Sample air{true,201,2};skater_control::Sample roll{true,100,1};
        roll.words[1]=fault=="left_truck"?0x4000:0x8000;
        if(fault=="push")roll.words[0]=0x40u;
        if(fault=="backwards")roll.words[1]=0xc000u;
        publish(now-4*gap-4,fault=="ordinary"?roll:air);
        if(fault!="ordinary")publish(now-3*gap-3,air);
        publish(now-2*gap,fault=="no_air" || fault=="ordinary"?roll:air);
        publish(now-gap+1,roll);
        const auto truck=fixture::observed;
        auto live=roll;
        live.words[1]=fault=="backwards"?0x8000:0xc000;
        if(fault=="changed_stance")live.words[0]|=0x20;
        auto next=native.observe(fault=="same_tick"?now:now+2,who,live,{true,-1,6},false,dt);

        if(fault=="clock")fixture::observed.sampled_at=now+1;
        if(fault=="stale")fixture::observed.sampled_at=now-151;
        if(fault=="no_origin")fixture::observed.flip_known=false;

        if(fault=="changed_sample")fixture::observed.contacts=0;
        fixture::diagnostic_sample=live;fixture::diagnostic_clock=now;fixture::diagnostic_active=true;
        auto arrived=next;
        if(fault=="old")arrived.sampled_at=now-gap-2;
        if(fault=="owner")++arrived.owner_generation;
        if(fault=="flight")++arrived.airborne_episode;
        if(fault=="departure")++arrived.air_departure;
        if(fault=="jumped")++arrived.physics_step;
        if(fault=="action")++arrived.action_generation;
        if(fault=="selection")++arrived.selection_generation;
        if(fault=="object")++arrived.selection_object;
        if(fault=="mode")++arrived.mode_generation;
        if(fault=="contact")++arrived.contact_generation;
        if(fault=="flip")arrived.flip_id=1;
        if(fault=="flip_unknown")arrived.flip_known=false;
        if(fault=="new_attempt")++arrived.airborne_started_at;
        if(fault=="wait_gen")++arrived.flip_wait_generation;
        if(fault=="both")pad.left_trigger=255;
        if(fault=="other_trigger")pad.left_trigger=255;else pad.right_trigger=255;
        if(fault=="button")pad.buttons=0x4000;
        program::observe(fault=="wrong_slot"?1:0,pad,now,fault!="focus");

        const auto observed=now+(fault=="timed_out"?150u:25u);
        if(fault=="lost_press")program::observe(0,pad,now+1,true);
        if(fault=="missing")arrived.sampled_at=now+26;
        fixture::observed=arrived;fixture::diagnostic_sample=live;fixture::diagnostic_clock=observed;
        if(fault!="no_history" && fixture::listener)
            fixture::listener({fixture::rider,live,{},arrived,arrived.sampled_at,dt,false});
        if(fault=="skip_first")publish(now+12,live);
        if(fault=="release")pad.right_trigger=0;
        if(fault=="later_poll" || fault=="release")program::observe(0,pad,observed,true);
        if(fault=="grab_conflict")fixture::gesture_permitted=false;
        const unsigned control=fault=="other_trigger"?16u:17u;
        const auto edge=program::press("rt",control,0,false,observed);
        const auto seq=edge?edge->sequence:0;
        const bool candidate=edge && edge->landing_truck.valid;
        const bool may=fault=="landing" || fault=="left_truck" || fault=="same_tick" ||
            fault=="later_poll" || fault=="interleaved" || fault=="wait";
        if(candidate) {
            check(edge->at==now && edge->landing_truck==truck && !edge->origin.valid &&
                !edge->direct_candidate,"landing proof preserves original clock and unclaimable origin");
            check(!program::press("rt",control,seq,true,observed),"no generic claim");
        }
        program::SupportTurnRequest req{control,seq,now+(fault=="late_reserve"?25u:180u),skater_control::RevertSide::frontside};
        if(fault=="too_long")req.valid_until=truck.sampled_at+251;
        req.reserve=fault!="no_reserve";
        req.landing_step=fault=="no_step"?0:truck.physics_step+unsigned(fault=="wrong_step");
        const auto reserved=program::support_turn("rt",req,observed);
        req.reserve=false;
        if(fault=="interleaved")program::observe(0,pad,observed,true);
        if(fault=="change_after")++fixture::observed.selection_generation;
        if(fault=="moved")publish(now+27,live);
        if(fault=="twice")req.landing_step=0;
        const auto dispatch=observed+(fault=="wait"?10u:3u);
        fixture::diagnostic_clock=dispatch;
        const auto accepted=reserved.empty()?program::support_turn("rt",req,dispatch):"no reservation";
        if(accepted.empty()!=may)std::cerr<<hz<<" "<<fault<<" "<<candidate<<" "<<reserved<<"/"<<accepted<<"\n";
        check(accepted.empty()==may,"only a witnessed landing can recover a contact race");
        if(may)check(candidate && !program::support_turn("rt",req,dispatch).empty(),"one turn per witnessed landing");
    }
    program::cancel_all();fixture::diagnostic_active=false;fixture::gesture_permitted=true;
}
void turn_throw_cases(){
    using namespace dingosdk;
    namespace cp=control_program;
    for(bool nose:{false,true})for(std::string_view scenario:{"turn_y","coherent","race","published","terminal","terminal_unread","one_poll",
                 "missing_first","missing_second","mode","stance","revoked","no_hold","held","swap","held_mode","brief_mode",
                 "duplicate","duplicate_loss","duplicate_twice","duplicate_only","duplicate_mode",
                 "interleave","interleave_tied","interleave_no_hold","interleave_actor","interleave_swap",
                 "interleave_batch_pre","interleave_batch_post","interleave_batch_three","interleave_batch_many",
                 "interleave_batch_revoke","interleave_batch_no_hold","interleave_batch_truck",
                 "duplicate_truck","duplicate_button","duplicate_100","duplicate_101","duplicate_terminal"}) {
        const bool interleave=scenario.starts_with("interleave");
        const bool batch=scenario.starts_with("interleave_batch");
        const bool duplicate=scenario.starts_with("duplicate");
        const bool losing=scenario=="duplicate_loss" || scenario=="duplicate_truck";
        cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;def.observe_contacts=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& pair=def.rules[0].pattern;
        pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;pair.required_tags=2;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
                    input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        if(nose)std::swap(pair.steps[0],pair.steps[1]);
        def.rules[0].action=nose?cp::Action::balance_front:cp::Action::balance_rear;
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
        if(scenario=="turn_y"){
            def.capture_buttons|=0x8000;def.control_order.push_back(15);
            def.rail_entry=cp::RailEntryPolicy{15,0x37030};
        }
        skater_control::State native;constexpr auto dt=1.f/30;
        input::PadOutput pad{};
        auto publish=[&](unsigned at,unsigned state=100,unsigned mask=0xc000){
            if(at==667 && scenario=="swap")mask=0x8000;
            skater_control::Sample sample{true,state,1};sample.words[1]=mask;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,dt);
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,dt,false});
        };
        auto observe=[&](unsigned at,unsigned contacts=0){
            fixture::diagnostic_active=(contacts!=0);
            fixture::diagnostic_sample={true,101,1};fixture::diagnostic_sample.words[1]=contacts;
            if((at==634 && scenario=="mode") || (at==666 && scenario=="held_mode") ||
               (at==640 && (scenario=="brief_mode" || scenario=="duplicate_mode")))fixture::diagnostic_sample.crouch_mode=2;
            if(at==634 && scenario=="stance")fixture::diagnostic_sample.words[0]=0x20;
            fixture::diagnostic_clock=at;
            cp::observe(0,pad,at,true);
            fixture::diagnostic_active=false;
            // A poll observes the new truck against the old publication.
            // The listener consumes that exact input before mask runs.
            const bool split=interleave && at==634;
            if(split) {
                publish(scenario=="interleave_tied"?634:635,101,scenario=="interleave_swap"?0x8000:0xc000);
                if(batch && scenario!="interleave_batch_post") {
                    if(scenario=="interleave_batch_many")for(unsigned t=639;t<667;t+=4)publish(t,101);
                    if(scenario=="interleave_batch_three")publish(650,101);
                    publish(667,101,scenario=="interleave_batch_truck"?0x8000:0xc000);
                }
                fixture::gesture_permitted=scenario!="interleave_actor" && scenario!="interleave_batch_revoke";
            }
            auto packet=pad;cp::mask(0,packet);
            if(split) {
                check(!packet.right_x && !packet.right_y && packet.left_y==pad.left_y &&
                    packet.left_x==pad.left_x,"overtaken poll cannot emit new stick authority");
                fixture::gesture_permitted=true;
            }
        };
        publish(100);check(cp::configure("test",def,100).empty(),"config");observe(100);
        for(unsigned at:{135,170,205,240,275,310,345}){publish(at);observe(at);}
        pad.right_trigger=255;observe(350);
        const auto edge=cp::press("test",17,0,false,350);
        check(bool(edge),"RT");
        check(cp::support_turn("test",{17,edge->sequence,490,skater_control::RevertSide::frontside},350).empty(),"support turn");
        for(unsigned at:{370,402,435,467,502,533,567,601}) {
            publish(at,at<567?100:101,at==601 && (interleave || (duplicate && !losing))?0x4000u:0xc000u);
            if(at>=402)pad.right_trigger=0;
            observe(at);
        }

        if(scenario=="turn_y"){
            pad.buttons=0x8000;observe(602);
            const auto active=cp::rail_entry(fixture::rider,602);
            check(active.decision==cp::RailEntryDecision::deny && active.state==101 && active.sequence,
                "a released trigger does not free Y during the active 101 turn");
            cp::release("test");continue;
        }
        pad.left_y=(scenario=="missing_first"?-1:nose?-29201:29198);
        if(interleave) {
            observe(634,0xc000);
            if(batch) {
                if(scenario=="interleave_batch_post")publish(667,101);
                if(scenario!="interleave_batch_no_hold")observe(669);
            } else {
                if(scenario!="interleave_no_hold")observe(663);
                publish(667,101);
            }
            publish(701,101);
            pad.left_y=-1;observe(722);publish(734,101);observe(741);
        } else if(duplicate) {
            // A single physical throw, with a second read before the new
            // truck bits publish. Neither invalid read is the held proof.
            const auto mask=losing?0x4000u:0xc000u;
            observe(634,mask);
            if(scenario=="duplicate_twice")observe(635,mask);
            if(scenario=="duplicate_truck")observe(636,0x8000);
            if(scenario=="duplicate_button")pad.buttons=0x8000;
            observe(640,mask);pad.buttons=0;
            publish(641,101,mask);
            const bool boundary=scenario=="duplicate_100" || scenario=="duplicate_101";
            if(!boundary && scenario!="duplicate_only")observe(666,mask);
            publish(667,101);publish(701,101);
            if(boundary)observe(scenario=="duplicate_100"?734:735);
            publish(737,101);pad.left_y=-1;observe(741);
        } else {
            // Swap order at identical ms with a c000 -> 4000 contact publication.
            if(scenario=="published")publish(634,101,0x4000);
            const bool coherent=scenario=="coherent" || scenario.starts_with("terminal") ||
                scenario=="missing_first" || scenario=="missing_second";
            observe(634,coherent?0xc000:0x4000);
            if(scenario!="published")publish(634,101,0x4000);
            if(scenario!="held" && scenario!="no_hold")observe(640,scenario=="brief_mode"?0x4000:0);
            observe(666,0xc000);publish(667,101);if(scenario!="no_hold")observe(698);
            publish(701,101);
            pad.left_y=-1;observe(722);publish(734,101);observe(741);
        }
        publish(767,101);observe(769);publish(801,101);observe(805);
        pad.left_y=scenario=="missing_second"?-1:nose?29198:-29201;
        fixture::gesture_permitted=scenario!="revoked";
        observe(822,(scenario.starts_with("terminal") || scenario=="duplicate_terminal")?0x4000:0xc000);
        if(scenario!="one_poll" && scenario!="terminal_unread")observe(826);
        publish(835,101);
        auto st=cp::status("test");
        check(bool(st),"status");

        // A throw the next matched poll still holds is recorded there.
        const bool match=scenario!="terminal_unread" && scenario!="missing_first" && scenario!="missing_second";
        const bool allowed=scenario=="interleave" || scenario=="interleave_tied" ||
            scenario=="interleave_batch_pre" || scenario=="interleave_batch_post" ||
            scenario=="interleave_batch_three" || scenario=="interleave_batch_many" ||
            // The truck lifts in the second step. The turn is still live, and
            // a later matched read proves the same throw.
            scenario=="interleave_batch_truck" ||
            // Not provable from that read, but the next one matches.
            scenario=="mode" || scenario=="stance" ||
            scenario=="terminal" || scenario=="duplicate_terminal" ||
            scenario=="coherent" || scenario=="race" || scenario=="published" ||
            scenario=="one_poll" || scenario=="held" || scenario=="duplicate" ||
            scenario=="duplicate_loss" || scenario=="duplicate_twice" || scenario=="duplicate_100";
        check(st->matches==static_cast<unsigned>(match),"terminal recognition mismatch");
        if(st->balance.pending!=allowed)std::cerr<<scenario<<" requests="<<st->requests<<" pending="<<st->balance.pending<<'\n';
        check(st->requests==(allowed?2:1) && st->balance.pending==allowed && (st->balance.input_sequence!=0)==allowed,
            "admission mismatch");
        cp::release("test");
    }
    fixture::gesture_permitted=true;
}
// The step that beats a packet to delivery must not take the turn and its
// waiting Manual with it (Deck AC231), at whichever step of the turn it falls.
static void overtaken_turn_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    for(unsigned hz:{30u,60u,120u})for(bool nose:{false,true})for(bool matched:{true,false})
    for(std::string_view fault:{"none","one","every","actor","conflict"}) {
        const unsigned gap=1000/hz,steps=hz*3/5;
        for(unsigned hit=hz/5;hit<steps;hit+=fault=="one"?1:steps) {
            cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
            fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
            fixture::diagnostic_active=false;
            auto def=definition();def.capture_triggers=3;def.observe_motion=true;
            def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
            auto& pair=def.rules[0].pattern;
            pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;pair.required_tags=2;
            pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
                        input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
            if(nose)std::swap(pair.steps[0],pair.steps[1]);
            def.rules[0].action=nose?cp::Action::balance_front:cp::Action::balance_rear;
            def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
            def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
            skater_control::State native;input::PadOutput pad{};
            unsigned state=100;
            auto publish=[&](unsigned at) {
                skater_control::Sample sample{true,state,1};sample.words[1]=0xc000;
                fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/hz);
                if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,1.f/hz,false});
            };
            auto poll=[&](unsigned at,bool split,unsigned step_at) {
                if(split && !matched) {
                    fixture::diagnostic_active=true;fixture::diagnostic_sample={true,state,1};
                    fixture::diagnostic_sample.words[1]=0x8000;
                }
                fixture::diagnostic_clock=at;
                cp::observe(0,pad,at,true);
                fixture::diagnostic_active=false;
                if(split)publish(step_at);
                if(split && fault=="actor")fixture::gesture_permitted=false;
                auto packet=pad;cp::mask(0,packet);
                fixture::gesture_permitted=true;
                return packet;
            };
            publish(100);check(cp::configure("test",def,100).empty(),"config");(void)poll(101,false,0);
            pad.right_trigger=255;(void)poll(103,false,0);
            const auto edge=cp::press("test",17,0,false,103);
            check(edge && cp::support_turn("test",{17,edge->sequence,240,skater_control::RevertSide::frontside},103).empty(),
                "turn starts");
            unsigned at=100;bool ended=false;
            for(unsigned i=1;i<=steps && !ended;++i) {
                const auto read=at+gap-3;at+=gap;
                if(i==2)pad.right_trigger=0;
                const int throw_y=nose?-29201:29198;
                pad.left_y=static_cast<std::int16_t>(at>150 && at<=200?throw_y:at>235 && at<=290?-throw_y:-1);
                const auto now_state=at<300?100u:101u;
                const bool split=fault!="none" && i>=hz/5 && (fault=="every" || i==hit);
                if(split && fault=="conflict")pad.right_trigger=255;
                if(split) {
                    state=now_state;(void)poll(read,true,at);
                    ended=fault=="actor" || fault=="conflict";
                } else {(void)poll(read,false,0);state=now_state;publish(at);}
                pad.right_trigger=i<2?255:0;
            }
            const auto st=cp::status("test");
            check(bool(st),"status");
            if(st->balance.pending==ended)std::cerr<<hz<<' '<<nose<<' '<<matched<<' '<<fault<<' '<<hit<<'\n';
            check(st->balance.pending!=ended,"only a real conflict ends the turn and its Manual");
            cp::release("test");
        }
    }
    fixture::gesture_permitted=true;
}
// AC237. A Revert's Manual was lost when either throw was first read while a
// truck changed ahead of its step: as the board landed, or during the turn.
static void unread_throw_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    for(unsigned hz:{30u,60u})for(bool nose:{false,true})for(unsigned press:{100u,40u})for(unsigned second:{0u,1u})
    for(std::string_view fault:{"none","one","two","landing","forever","button","actor","owner","let_go"}) {
        const unsigned gap=1000/hz;
        cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& pair=def.rules[0].pattern;
        pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;pair.required_tags=2;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
                    input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        if(nose)std::swap(pair.steps[0],pair.steps[1]);
        def.rules[0].action=nose?cp::Action::balance_front:cp::Action::balance_rear;
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
        skater_control::State native;input::PadOutput pad{};
        constexpr unsigned land=1000;
        const auto state=[&](unsigned at){return at<land?201u:at<land+230?100u:101u;};
        const auto publish=[&](unsigned at) {
            skater_control::Sample sample{true,state(at),at<land+(fault=="landing"?gap/2:0)?2u:1u};sample.words[1]=at<land?0:0xc000;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/hz);
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,1.f/hz,false});
        };
        publish(land-9*gap);publish(land-8*gap);
        check(cp::configure("test",def,land-8*gap).empty(),"config");
        // One throw as the board lands, before the turn starts. The other
        // during the native turn.
        const unsigned first=land+(fault=="landing"?2:16),last=second?land+260:land+140;
        const int up=nose?-29201:29198;
        std::uint64_t sequence{};bool turned=false;unsigned torn=0;
        for(unsigned step=land-7*gap;step<land+400;step+=gap) {
            publish(step);
            for(unsigned at=step+1;at<step+gap;at+=gap/2) {
                pad.right_trigger=at+press>=land && at<land+20?255:0;
                pad.left_y=static_cast<std::int16_t>(at>=first && at<first+60?up:at>=last && at<last+100?-up:-1);
                if(fault=="let_go" && torn && at>=(second?last:first))pad.left_y=-1;
                const bool hit=at>=(second?last:first) && at<land+400;
                const unsigned limit=fault=="none"?0:fault=="two"?2:fault=="forever"?99:1;
                const bool tear=hit && torn<limit;
                torn+=tear;
                // The Deck's own landing step still reads as air mode, and the
                // live mode is blank until the next one.
                if(fault=="landing" && step<=land && step+gap>land) {
                    fixture::diagnostic_active=true;fixture::diagnostic_sample={true,state(step),0};
                    fixture::diagnostic_sample.words[1]=state(step)==100?0xc000:0;
                }
                if(tear && fault!="landing") {
                    fixture::diagnostic_active=true;fixture::diagnostic_sample={true,state(step),1};
                    fixture::diagnostic_sample.words[1]=0x8000;
                    if(fault=="button")pad.buttons=0x1000;
                    if(fault=="actor")fixture::gesture_permitted=false;
                }
                fixture::diagnostic_clock=at;
                cp::observe(0,pad,at,true);
                fixture::diagnostic_active=false;fixture::gesture_permitted=true;pad.buttons=0;
                auto packet=pad;cp::mask(0,packet);
                fixture::diagnostic_clock=at;
                if(!sequence)if(const auto edge=cp::press("test",17,0,false,at)) {
                    cp::SupportTurnRequest turn{17,edge->sequence,edge->at+400,skater_control::RevertSide::frontside,true};
                    if(cp::support_turn("test",turn,at).empty())sequence=edge->sequence;
                }
                if(sequence && !turned && at>=land+30)
                    turned=cp::support_turn("test",{17,sequence,at+100,skater_control::RevertSide::frontside},at).empty();
            }
        }
        const auto st=cp::status("test");
        check(bool(st),"status");
        const bool linked=fault=="none" || fault=="one" || fault=="two" || fault=="landing";
        if(!turned || st->balance.input_sequence==0?linked:!linked)
            std::cerr<<hz<<' '<<nose<<' '<<press<<' '<<second<<' '<<fault<<" turned="<<turned<<" matches="<<st->matches<<'\n';
        if(linked)check(turned && st->balance.input_sequence!=0,"a torn read cannot lose the Revert's Manual");
        if(fault=="forever" || fault=="let_go")check(st->balance.input_sequence==0,"a throw needs a matched read of the same stick");
        cp::release("test");
    }
    fixture::gesture_permitted=true;
}
// AC239 acidcombo1. One truck landed first, so the Revert turned late and ended
// 738 ms after the Manual's throw. The plugin's limit decides if it still holds.
static void slow_revert_manual_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    for(unsigned hz:{30u,60u})for(bool nose:{false,true})for(unsigned limit:{700u,1000u}) {
        const unsigned gap=1000/hz;
        cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& pair=def.rules[0].pattern;
        pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;pair.required_tags=2;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
                    input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        if(nose)std::swap(pair.steps[0],pair.steps[1]);
        def.rules[0].action=nose?cp::Action::balance_front:cp::Action::balance_rear;
        def.balance=skater_control::BalancePolicy{1200,limit,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
        skater_control::State native;input::PadOutput pad{};
        constexpr unsigned land=1000;
        const auto state=[&](unsigned at){return at<land?201u:at<land+330?100u:at<land+920?101u:100u;};
        const unsigned truck=nose?0x8000:0x4000;
        const auto publish=[&](unsigned at) {
            skater_control::Sample sample{true,state(at),at<land?2u:1u};
            sample.words[1]=at<land?0:at<land+128?0x8000:at<land+990?0xc000:truck;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/hz);
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,1.f/hz,false});
        };
        publish(land-9*gap);publish(land-8*gap);
        check(cp::configure("test",def,land-8*gap).empty(),"config");
        const int up=nose?-29201:29198;
        std::uint64_t sequence{};bool turned=false;
        for(unsigned step=land-7*gap;step<land+1200;step+=gap) {
            publish(step);
            for(unsigned at=step+1;at<step+gap;at+=gap/2) {
                pad.right_trigger=at+72>=land && at<land+8?255:0;
                pad.left_y=static_cast<std::int16_t>(at>=land+60 && at<land+120?up:at>=land+182 && at<land+282?-up:-1);
                fixture::diagnostic_clock=at;
                cp::observe(0,pad,at,true);
                auto packet=pad;cp::mask(0,packet);
                if(!sequence)if(const auto edge=cp::press("test",17,0,false,at)) {
                    cp::SupportTurnRequest turn{17,edge->sequence,edge->at+400,skater_control::RevertSide::frontside,true};
                    if(cp::support_turn("test",turn,at).empty())sequence=edge->sequence;
                }
                if(sequence && !turned && at>=land+128)
                    turned=cp::support_turn("test",{17,sequence,at+100,skater_control::RevertSide::frontside},at).empty();
                const auto st=cp::status("test");
                if(st && (st->balance.pending || st->balance.holding))
                    (void)cp::hold("test",cp::Hold::balance,true,at,st->balance.input_sequence);
            }
        }
        const auto st=cp::status("test");
        check(bool(st),"status");
        const bool held=st->balance.holding && st->balance.supported;
        if(!turned || held!=(limit==1000))std::cerr<<hz<<' '<<nose<<' '<<limit<<" turned="<<turned<<" pending="<<st->balance.pending
            <<" holding="<<st->balance.holding<<" supported="<<st->balance.supported<<'\n';
        check(turned && held==(limit==1000),"the plugin's limit decides if a slow Revert keeps its Manual");
        cp::release("test");
    }
}
// AC241 acidgrab1. The Manual's throw came early and was still held as the board
// landed. Its pull reached the native game, which began its own turn one step
// after touchdown, before the waiting Revert could start.
static void early_throw_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    for(unsigned hz:{30u,60u})for(bool nose:{false,true})for(int rt:{280,170,60,-40})for(bool fast:{false,true})
    for(bool one_truck:{false,true})for(std::string_view input:{"throw","no reserve","side"}) {
        const unsigned gap=1000/hz;
        cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        def.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        auto& pair=def.rules[0].pattern;
        pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;pair.required_tags=2;
        pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
                    input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
        if(nose)std::swap(pair.steps[0],pair.steps[1]);
        def.rules[0].action=nose?cp::Action::balance_front:cp::Action::balance_rear;
        def.rules.push_back(def.rules[0]);def.rules[1].pattern.required_tags=1;
        def.balance=skater_control::BalancePolicy{1200,1000,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
        skater_control::State native;input::PadOutput pad{};
        constexpr unsigned land=1000;
        const unsigned both=one_truck?land+100:land;
        unsigned began=0,pulled=0;bool turned=false;
        std::uint64_t sequence{},until{};
        const auto state=[&](unsigned at){
            return at<land?201u:began && at>=began && at<began+590?101u:100u;
        };
        const unsigned truck=nose?0x8000:0x4000;
        const auto publish=[&](unsigned at) {
            skater_control::Sample sample{true,state(at),at<land+gap/2?2u:1u};
            sample.words[1]=at<land?0:at<both?0x8000:began && at>=began+660?truck:0xc000;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/hz);
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,1.f/hz,false});
        };
        publish(land-450-2*gap);publish(land-450-gap);
        check(cp::configure("test",def,land-450-gap).empty(),"config");
        const int up=nose?-29201:29198;
        const unsigned press=land-rt,one=press+(fast?40:120),two=press+(fast?100:240);
        bool leaked=false,kept=false;
        for(unsigned step=land-450+((land-(land-450))%gap);step<land+1000;step+=gap) {
            // Two steps of a full pull on both trucks start a native turn.
            if(!began && pulled>1)began=step;
            publish(step);
            bool pull=false;
            for(unsigned at=step+1;at<step+gap;at+=gap/2) {
                pad.right_trigger=at>=press && at<press+80?255:0;
                pad.left_y=static_cast<std::int16_t>(at>=one && at<one+(fast?50:60)?up:at>=two && at<two+100?-up:-1);
                pad.left_x=input=="side" && at>=land-100 && at<land?-32000:0;
                if(input=="side")pad.left_y=0;
                if(step<=land && step+gap>land) {
                    fixture::diagnostic_active=true;fixture::diagnostic_sample={true,state(step),0};
                    fixture::diagnostic_sample.words[1]=state(step)==100?(one_truck?0x8000:0xc000):0;
                }
                fixture::diagnostic_clock=at;
                cp::observe(0,pad,at,true);
                fixture::diagnostic_active=false;
                auto packet=pad;cp::mask(0,packet);
                const bool vertical=std::abs(packet.left_y)>20000;
                pull=pull || (at>=both && !turned && vertical);
                if(sequence && !turned && at>press+gap && at<until && vertical)leaked=true;
                if(input=="no reserve" && at>=two && at<two+100 && vertical)kept=true;
                if(input=="side" && at>=land-100 && at<land && packet.left_x==-32000)kept=true;
                if(!sequence && input!="no reserve")if(const auto edge=cp::press("test",17,0,false,at)) {
                    cp::SupportTurnRequest turn{17,edge->sequence,edge->at+430,skater_control::RevertSide::frontside,true};
                    if(cp::support_turn("test",turn,at).empty()) {sequence=edge->sequence;until=edge->at+430;}
                }
                if(sequence && !turned && step>land && step>=both) {
                    turned=cp::support_turn("test",{17,sequence,until,skater_control::RevertSide::frontside},at).empty();
                    if(turned && !began)began=step+3*gap;
                }
                const auto st=cp::status("test");
                if(st && (st->balance.pending || st->balance.holding))
                    (void)cp::hold("test",cp::Hold::balance,true,at,st->balance.input_sequence);
            }
            pulled=pull?pulled+1:0;
        }
        const auto st=cp::status("test");
        check(bool(st),"status");
        const bool held=st->balance.holding && st->balance.supported;
        if(input=="throw") {
            if(!turned || !held || leaked)std::cerr<<hz<<' '<<nose<<' '<<rt<<' '<<fast<<' '<<one_truck<<" turned="<<turned
                <<" held="<<held<<" leaked="<<leaked<<" successor="<<(st->successor.reason?st->successor.reason:"-")<<'\n';
            check(turned && held && !leaked,"a throw held through touchdown keeps the waiting Revert and its Manual");
        }
        if(input=="side")check(kept,"a waiting Revert leaves sideways steering alone");
        cp::release("test");
    }
}
#include "late_grab_revert_cases.h"
// Start and Back are deliberately outside the capture mask. A physically
// conflicting poll can cancel a reserved RT without leaving a usable edge.
static void interrupted_landing_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    for(bool link:{false,true})
    for(std::string_view fault:{"clean","start","back","lt_race","actor","revoked","selector",
                               "mode","chord","side","expiry","sequence"}) {
        cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        def.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
        skater_control::State native;
        const auto publish=[&](unsigned at,unsigned state,unsigned contacts,unsigned selector=6u) {
            const bool changed_mode=fault=="mode" && (at==1351u || at==1352u);
            skater_control::Sample sample{true,state,(state==201 || changed_mode)?2u:1u};
            sample.words[1]=contacts;
            constexpr float dt=1.f/30;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,selector},false,dt);
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,dt,false});
        };
        // AC135 pressure1 and link1, with touchdown shifted to 1250 ms.
        const unsigned trigger=link?1287u:1308u, reserve=link?1319u:1315u;
        const unsigned release=link?1351u:1349u, restored=link?1383u:1381u;
        publish(1215,201,0);
        check(cp::configure("test",def,1215).empty(),"interrupted landing config");
        input::PadOutput pad{};
        cp::observe(0,pad,1215,true);
        publish(1250,100,0xc000);publish(link?1284u:1282u,100,0x4000);
        pad.right_trigger=255;cp::observe(0,pad,trigger,true);
        publish(reserve,100,0x4000);
        const auto edge=cp::press("test",17,0,false,reserve);
        check(edge && edge->origin.valid && !edge->claimed,"valid original partial-support RT");
        cp::SupportTurnRequest turn{17,edge->sequence,1500,skater_control::RevertSide::frontside,true};
        check(cp::support_turn("test",turn,reserve).empty(),"RT reserves before a brief conflict");
        turn.reserve=false;
        if(fault=="lt_race") {
            pad.left_trigger=255;
            fixture::diagnostic_active=true;fixture::diagnostic_clock=release-5;
            fixture::diagnostic_sample={true,100,1};fixture::diagnostic_sample.words[1]=0xc000;
        } else if(fault=="start")pad.buttons=0x10;
        else if(fault=="chord")pad.buttons=0x30;
        else if(fault!="clean")pad.buttons=0x20;
        fixture::gesture_permitted=fault!="actor";
        cp::observe(0,pad,release-5,true);
        if(fault=="lt_race") {
            const auto lt=cp::press("test",16,0,false,release-5);
            check(lt && lt->sequence>edge->sequence && !lt->origin.valid,"LT crosses an unpublished truck change");
        }
        fixture::diagnostic_active=false;
        fixture::gesture_permitted=fault!="revoked";
        pad.left_trigger=0;pad.buttons=0;cp::observe(0,pad,release,true);
        fixture::gesture_permitted=true;
        publish(link?1352u:1351u,100,0x4000,fault=="selector"?7u:6u);
        cp::observe(0,pad,restored-1,true);
        publish(restored,100,0xc000);
        if(fault=="side")turn.side=skater_control::RevertSide::backside;
        if(fault=="sequence")++turn.sequence;
        const auto at=fault=="expiry"?1500u:restored;
        const auto reason=cp::support_turn("test",turn,at);
        const bool conflict=fault=="start" || fault=="back" || fault=="lt_race";
        check(reason.empty()==(fault=="clean"),"only uninterrupted RT executes");
        check((reason=="another original control conflicts with the turn")==conflict,
              "only a verified transient input conflict retires the matching reserved RT");
        const auto again=cp::support_turn("test",turn,at);
        check(!again.empty() && again!="another original control conflicts with the turn",
              "a consumed RT cannot replay a turn or cancellation");
        const auto status=cp::status("test");
        check(status && status->requests==(fault=="clean"?1u:0u),"cancellation never starts native motion");
        cp::release("test");
    }
}
// AC177. A genuine AIR X arrived 288/292 ms after the rail pop release,
// 35/39 ms after selection retired. The separate actor was not recorded.
// Model both possibilities, including loss between the two actor reads.
void retired_rail_exit_cases() {
    using namespace dingosdk;
    namespace program=control_program;
    enum class Fault { clean, no_init, absent, wrong, swapped, changed, late_change, stale, departure, stance, owner, contact, competing, denied, refused };
    const input::PadOutput up{},x{0x4000},a{0x1000};
    for(auto rate:{30u,60u,120u})for(auto rail:{400u,404u})
    for(auto fault:{Fault::clean,Fault::no_init,Fault::absent,Fault::wrong,Fault::swapped,Fault::changed,
                    Fault::late_change,Fault::stale,
                    Fault::departure,Fault::stance,Fault::owner,Fault::contact,Fault::competing,Fault::denied,Fault::refused}) {
        program::cancel_all();fixture::reset_frame();
        fixture::gesture_permitted=fixture::actor_permitted=fixture::action_published=true;
        fixture::publication_available=false;
        fixture::actor_fault=0;fixture::actor_trick.reset();
        fixture::armed_from_rail=false;
        const bool accepted=fault==Fault::clean || fault==Fault::no_init;
        const auto x_at=181u+(fault==Fault::stale?312u:rail==400?292u:288u);
        skater_control::State native;
        const auto publish=[&](unsigned tick) {
            const bool off=tick>=278,air=tick>=320,retired=tick>=430;
            skater_control::Sample sample;sample.valid=true;
            sample.state=air?201u:off?200u:rail;sample.crouch_mode=air?2u:tick>=272?0u:1u;
            sample.words[1]=!off && rail==404 && tick<260?0x34040u:0x40u;
            fixture::observed=native.observe(tick+100,{1,2,3,4,5},sample,
                {true,tick>=272 && !retired?1:-1,6},false,1.0f/static_cast<float>(rate));
            auto& frame=fixture::observed;
            if(retired) {
                if(fault==Fault::departure)++frame.air_departure;
                if(fault==Fault::stance)frame.stance_and_push^=0x20u;
                if(fault==Fault::owner)++frame.owner_generation;
                if(fault==Fault::contact)frame.contacts=0x4000u;
            }
            if(fixture::listener)fixture::listener({fixture::rider,{},{},frame,tick+100,1.0f/static_cast<float>(rate),false});
        };
        publish(0);
        auto value=definition();value.control_order={13,14,15,12,8,16,6,9,17,7};value.capture_buttons=0xf38f;
        value.capture_axes=12;value.capture_triggers=3;value.observe_motion=true;
        auto& pop=value.rules.front();pop.action=program::Action::ollie;pop.pattern.priority=1;pop.pattern.required_tags=4;pop.pattern.steps[0].code=12;
        auto flip=definition().rules.front();flip.direction=std::int16_t{0};flip.pattern.window_ms=300;flip.cancel_controls=0x3b030;
        flip.repeat_limit=3;flip.repeat_ms=300;value.rules.push_back(flip);
        flip.pattern.required_tags=4;flip.after_release=true;value.rules.push_back(flip);
        check(program::configure("retired-rail",value,100).empty(),"retired rail fixture configures");
        program::observe(0,up,100,true);
        const auto before=fixture::requests;
        unsigned step=1;
        for(unsigned tick=1;tick<=600;++tick) {
            if(tick>=step*1000/rate){publish(tick);++step;}
            if(tick%4!=1)continue;
            auto pad=tick<181?a:tick>=x_at && tick<x_at+84?x:up;
            if(tick==x_at) {
                fixture::actor_reads=0;
                if(fault!=Fault::absent)fixture::actor_trick=fault==Fault::wrong?16:1;
                if(fault==Fault::swapped)fixture::actor_fault=6;
                if(fault==Fault::changed)fixture::actor_fault=2;
                if(fault==Fault::late_change)fixture::actor_fault=7;
                if(fault==Fault::denied)fixture::actor_fault=8;
                if(fault==Fault::refused)fixture::request_allowed=false;
                if(fault==Fault::competing)pad.right_trigger=255;
                if(accepted) {
                    const auto prior=program::status("retired-rail");
                    check(prior && prior->gesture.phase==program::GestureDelivery::Phase::releasing &&
                        fixture::observed.state==201 && fixture::observed.flip_id==-1,
                        "airborne retired selector with the original rail release still playing");
                }
            }
            program::observe(0,pad,tick+100,true);
            if(tick==x_at && (fault==Fault::denied || fault==Fault::refused)) {
                const auto attempt=program::status("retired-rail");
                check(fixture::actor_reads==2 && attempt && fixture::requests==before &&
                    attempt->gesture.phase==program::GestureDelivery::Phase::releasing,
                    fault==Fault::denied?"late permission loss must not consume pop":"failed request must not consume pop");
                check(fixture::armed_from_rail==(fault==Fault::refused),
                    "a denied gesture cannot arm the rail actor");
                fixture::gesture_permitted=fixture::request_allowed=true;
            }
            program::mask(0,pad);
            if(tick==x_at) {
                const auto after=program::status("retired-rail");
                if(fault==Fault::swapped || fault==Fault::late_change)
                    check(fixture::actor_reads==2 && after && after->gesture.phase==program::GestureDelivery::Phase::releasing,
                        "loss at delivery cannot end the existing gesture");
                if(accepted)check(after && after->gesture.phase==program::GestureDelivery::Phase::delivered &&
                    fixture::requests==before+1 && fixture::selection==2 && fixture::armed_from_rail &&
                    fixture::actor_reads==2,"only a twice-confirmed original rail actor may hand off a retired selector");
                fixture::actor_fault=0;fixture::actor_trick=1;
            }
        }
        if(fault==Fault::departure) {
            // A different flight with an independently verified native actor
            // can still take its ordinary AIR rule. It never owns this rail.
            check(!fixture::armed_from_rail && fixture::requests==before+1,
                "unrelated verified AIR action cannot borrow the previous rail");
        } else check(fixture::requests==before+(accepted?1u:0u),
            "held X cannot repeat or revive a rejected retired rail pop");
        if(accepted) {
            const auto serial=fixture::next_ticket;
            check(fixture::delivery.intent(serial,701) && fixture::delivery.commit(serial,702),
                  "retired rail exit still requires a real actor transition");
            if(fault==Fault::clean)check(fixture::delivery.initialize(serial,703),"native actor advances");
            const auto base=program::steps("retired-rail",std::nullopt,703);
            if(!base){check(false,"subscribe to retired-selector rail exit");return;}
            publish(600+1000u/rate);
            const auto page=program::steps("retired-rail",base->cursor,700+1000u/rate);
            check(page && page->count==1 && page->rows[0].frame.flip_id==-1 && page->rows[0].air_flip==-1 &&
                page->rows[0].rail_flip==(fault==Fault::clean?2:-1),
                "only initialized rail actor gets credit and the retired selection stays retired");
        }
        fixture::actor_trick.reset();program::release("retired-rail");
    }
}
// Included here, since it stands in for the game through this file's fixture.
#include "lost_press_cases.h"
#include "push_grace_cases.h"
#include "second_press_cases.h"
#include "late_direction_cases.h"
#include "revert_hop_cases.h"
#include "curb_manual_cases.h"
#include "knocked_revert_cases.h"
#include "surface_ride_program_cases.h"
#include "contact_press_cases.h"
#include "wall_hold_press_cases.h"
#include "ground_motion_cases.h"
#include "wall_brace_cases.h"
#include "step_up_cases.h"
#include "held_trigger_cases.h"
#include "air_turn_cases.h"
#include "stance_turn_cases.h"
#include "weak_pop_cases.h"
#include "move_request_cases.h"
#include "launch_hold_cases.h"
#include "missed_step_cases.h"
#include "push_keep_cases.h"
#include "steer_hold_cases.h"
#include "pull_hold_cases.h"
#include "lip_hold_cases.h"
#include "held_flight_cases.h"
#include "rail_bump_cases.h"
#include "rail_reach_cases.h"
#include "bounced_landing_cases.h"
#include "manual_exit_cases.h"
#include "game_freeze_cases.h"
#include "launch_ways_cases.h"
int main(){
    surface_ride_program_cases::run();
    contact_press_cases::run();
    wall_hold_press_cases::run();
    ground_motion_cases::run();
    steer_hold_cases::run();
    pull_hold_cases::run();
    lip_hold_cases::run();
    held_flight_cases::run();
    rail_bump_cases::run();
    rail_reach_cases::run();
    wall_brace_cases::run();
    step_up_cases::run();step_up_crouch_cases::run();
    held_trigger_cases::run();
    air_turn_cases::run();
    stance_turn_cases::run();
    weak_pop_cases::run();
    check(surface_ride_cases::run()==0,"a ride keeps every wheel off its wall and stands up before the ground");
    push_grace_cases::run([](bool ok,const char* what){check(ok,what);});
    overtaken_turn_cases();
    interrupted_landing_cases();
    turn_throw_cases();
    unread_throw_cases();
    slow_revert_manual_cases();
    early_throw_cases();
    late_grab_revert_cases();
    landing_rt_cases();
    restored_landing_cases();
    settling_edge_cases();
    restoring_edge_cases();
    rt_publication_cases();
    rt_takeoff_sweep_cases();
#if defined(DINGOSDK_DEV_TOOLS)
    board_rate_cases();
#endif
    single_successor_cases();
    returning_pivot_cases();
    truck_switch_cases();
    rail_button_cases();
    rail_entry_cases();
    rail_selection_cases();
    walk_counter_cases();
    walk_input_cases();
    pending_shoulder_successor_cases();
    rail_mode_witness_cases();
    using namespace dingosdk;
    namespace program=control_program;
    // AC16: original balance directions also reached stock session-marker
    // controls. A layout must capture its directions without losing the raw
    // history or suppressing unrelated controls after release/owner loss.
    for(unsigned bits:{1u,2u,4u,8u,5u,6u,9u,10u}) {
        for(unsigned endpoint=0;endpoint<3;++endpoint) {
            fixture::reset_frame();
            auto layout=definition();layout.capture_buttons=0xf30f;
            check(program::configure("directions",layout,100).empty(),"direction layout acquires normal input ownership");
            program::observe(0,input::PadOutput{},100,true);
            input::PadOutput raw{};raw.buttons=static_cast<std::uint16_t>(bits|0x10u);
            program::observe(0,raw,101,true);
            const auto original=program::press("directions",17,0,false,101);
            check(original && original->capture.at==101 && original->capture.known &&
                original->capture.pad==raw && (original->capture.controls.buttons&bits)==bits,
                "captured D-pad remains original timestamped directional input");
            auto returned=raw;
            check(program::mask(0,returned) && returned.buttons==0x10u,
                "owned directions cannot also activate stock marker controls; Start survives");
            returned=raw;
            check(!program::mask(1,returned) && returned==raw,"another controller remains untouched");
            if(endpoint==0)program::release("directions");
            else if(endpoint==1)program::tick(102,false);
            else {fixture::session=false;program::tick(102,true);}
            returned=raw;
            check(!program::mask(0,returned) && returned==raw,
                "OFF, focus loss and native ownership loss restore exact stock D-pad output");
            program::cancel_all();
        }
    }
    fixture::reset_frame();
    const input::PadOutput up{},down{0x4000};
    check(program::configure("test",definition(),100).empty(),"complete program acquires the existing actor and output owners");
    check(!input::pad_outputs().write("other",0,down,100).empty(),"ordinary replacement cannot compete with the program");
    check(!program::binding("test",100),"camera binding waits for original controller capture");
    program::observe(0,down,100,true);
    const auto camera_binding=program::binding("test",100);
    check(camera_binding && camera_binding->session==program::status("test")->session &&
        camera_binding->epoch==program::status("test")->physics_cursor.epoch &&
        camera_binding->controller==0 && camera_binding->owner==fixture::observed.owner,
        "camera lifetime names the same native owner, input session and original controller");
    check(!program::binding("foreign",100) && !program::binding("test",99) &&
        !program::binding("test",251),"foreign, future and expired input cannot own a camera");
    plugins::CameraInputLease camera_lease{*camera_binding,std::nullopt};
    check(camera_lease.current(camera_binding,100,false) && !camera_lease.current(camera_binding,100),
        "input binding alone never publishes a camera");
    camera_lease.published=100;
    check(camera_lease.current(camera_binding,100) && camera_lease.current(camera_binding,250) &&
        !camera_lease.current(camera_binding,251) && !camera_lease.current(camera_binding,99),
        "camera output is bounded, inclusive at 150 ms and refuses a backward clock");
    check(!camera_lease.current(std::nullopt,100) && !camera_lease.current(std::nullopt,100,false),
        "missing native input owner cannot retain or renew the camera");
    auto foreign_camera=*camera_binding;
    ++foreign_camera.epoch;
    check(!camera_lease.current(foreign_camera,100,false),"a different program epoch cannot renew the old camera");
    foreign_camera=*camera_binding;++foreign_camera.controller;
    check(!camera_lease.current(foreign_camera,100),"a different controller cannot inherit the camera");
    foreign_camera=*camera_binding;++foreign_camera.owner_generation;
    check(!camera_lease.current(foreign_camera,100),"native owner replacement cannot inherit the camera");
    check(fixture::requests==0,"startup-held input is baseline only");
    auto masked=down;check(program::mask(0,masked) && !masked.buttons,"only the declared native button is masked");
    program::observe(0,up,101,true);program::observe(0,down,102,true);
    check(fixture::requests==1 && fixture::selection==2,"fresh original AIR X reaches the supported native Kickflip request");
    const auto initial_status=program::status("test");
    check(initial_status && initial_status->requests==1 && initial_status->last_input_at==102 && initial_status->delivery.phase==skater_control::ActionDelivery::Phase::requested,
        "receipt preserves physical time and reports request rather than native completion");
    program::observe(0,down,103,true);
    check(fixture::requests==1,"duplicate poll cannot repeat the physical request");
    program::release("other");check(program::status("test").has_value() && !program::status("other"),"foreign cleanup and reads cannot borrow the session");
    auto invalid=definition();invalid.rules[0].pattern.count=7;
    check(!program::configure("test",invalid,104).empty() && program::status("test"),"invalid replacement leaves the working program intact");

    check(input::pad_outputs().write("other",1,down,104).empty(),"a second controller has an independent existing writer");
    auto moved=definition();moved.controller=1;
    const auto working=program::status("test");
    check(!program::configure("test",moved,104).empty() &&
        program::status("test")->session==working->session &&
        program::status("test")->last_sequence==working->last_sequence &&
        fixture::delivery.snapshot(working->delivery.ticket).phase==skater_control::ActionDelivery::Phase::requested,
        "destination conflict preserves the working program, original journal and native request");
    masked=down;
    check(program::mask(0,masked) && !masked.buttons && input::pad_outputs().read(1,104,true)==down,
        "failed update changes neither controller's output owner");
    input::pad_outputs().release("other");
    const auto old_camera_binding=program::binding("test",104);
    check(program::configure("test",moved,104).empty() && program::status("test")->session==working->session,
        "valid controller move retains the existing exclusive native session");
    check(!program::binding("test",104),"reconfiguration withdraws old camera until a new physical sample");
    program::observe(1,down,104,true);
    const auto new_camera_binding=program::binding("test",104);
    check(old_camera_binding && new_camera_binding && *old_camera_binding!=*new_camera_binding,
        "reused native actor session cannot preserve camera authority across controller replacement");

    masked=down;
    check(!program::mask(0,masked) && masked.buttons==down.buttons && program::mask(1,masked) && !masked.buttons,
        "successful move releases the old output and owns only its reserved destination");
    program::observe(1,down,104,true);
    check(fixture::requests==1,"successful reconfiguration baselines a held button without replay");
    program::tick(105,false);
    masked=down;check(!program::mask(0,masked) && masked.buttons==down.buttons && !fixture::session,
        "focus loss restores stock output and releases native ownership");
    fixture::reset_frame();fixture::observed.flip_id=16;
    check(program::configure("test",definition(),200).empty(),"new session may use a native Nollie");
    program::observe(0,up,200,true);program::observe(0,down,201,true);
    check(fixture::selection==17,"Nollie selection uses the proper supported native identity");
    program::cancel_all();
    fixture::reset_frame();fixture::observed.airborne=false;fixture::observed.state=100;
    check(program::configure("test",definition(),300).empty(),"program can baseline ordinary riding");
    const auto requested=fixture::requests;
    program::observe(0,up,300,true);program::observe(0,down,301,true);
    fixture::reset_frame();program::observe(0,down,302,true);
    check(fixture::requests==requested,"ground input cannot acquire AIR authority after takeoff while held");
    fixture::observed.owner_generation=2;program::observe(0,down,303,true);
    check(!program::status("test") && !fixture::session,"native owner generation change cancels the input program");
    fixture::reset_frame();check(program::configure("test",definition(),400).empty(),"owner may explicitly start a fresh program");
    program::observe(0,up,400,true);
    fixture::request_allowed=false;program::observe(0,down,401,true);
    fixture::request_allowed=true;program::observe(0,down,402,true);
    check(fixture::requests==requested && program::status("test")->matches==1,"native refusal consumes the physical command without delayed replay");
    program::observe(0,std::nullopt,403,true);
    check(!program::status("test") && !fixture::session,"disconnect restores both input and actor ownership");
    check(program::configure("test",definition(),500).empty(),"reconnected owner can start cleanly");
    program::observe(0,up,500,true);
    input::pad_outputs().read(0,501,false);
    masked=down;check(!program::mask(0,masked),"menu capture revokes output authority immediately");
    program::tick(502,true);check(!program::status("test") && !fixture::session,"client maintenance retires the revoked native session");
    fixture::reset_frame();
    check(program::configure("test",definition(),550).empty(),"publication gap test owns a fresh session");
    program::observe(0,up,550,true);
    fixture::action_published=false;
    program::observe(0,down,551,true);
    check(program::binding("test",551).has_value(),
        "camera transport survives a contact-publication gap without granting action admission");
    program::tick(552,true);
    check(program::status("test").has_value(),"transport survives a phase publication gap with authenticated owner");
    fixture::action_published=true;
    program::observe(0,down,553,true);
    check(fixture::requests==requested,"an uncorrelated physical edge cannot acquire authority from later publication");
    program::observe(0,up,554,true);program::observe(0,down,555,true);
    check(fixture::requests==requested+1,"a new authenticated edge remains usable after the publication gap");
    program::observe(0,up,554,true);
    check(!program::binding("test",554),"clock reversal also withdraws camera binding");
    check(!program::status("test") && !fixture::session,"clock reversal cancels ownership rather than replaying old input");
    fixture::reset_frame();
    check(program::configure("test",definition(),570).empty(),"press-claim owner starts cleanly");
    const auto baseline=program::press("test",16,0,false,570);
    check(baseline && !baseline->sequence && !baseline->claimed && baseline->current.valid &&
        baseline->observed_at==570,"subscription baselines current context without manufacturing a held edge");
    program::observe(0,up,570,true);
    input::PadOutput lt{};lt.left_trigger=31;
    program::observe(0,lt,571,true);
    const auto original=program::press("test",16,0,false,572);
    check(original && original->at==571 && !original->claimed && !original->released &&
        original->origin.owner_generation==1,"press observation retains original native provenance");
    check(!program::press("other",16,0,false,572) &&
        !program::press("test",16,original->sequence+1,true,572),"foreign or replaced sequence cannot claim the input");
    const auto owned=program::press("test",16,original->sequence,true,572);
    check(owned && owned->claimed && owned->at==571,"claim consumes the original physical press without retiming");
    check(program::press("test",16,original->sequence,true,573)->claimed,"same-owner claim is idempotent");
    program::observe(0,up,574,true);
    const auto released=program::press("test",16,original->sequence,false,575);
    check(released && released->released && released->release_at==574 && released->claimed &&
        released->release_sequence>released->sequence,"release of an owned press is retained and consumed once");
    program::observe(0,lt,576,true);
    const auto prior=program::press("test",16,original->sequence,true,577);
    check(prior && prior->at==571 && prior->sequence!=program::press("test",16,0,false,577)->sequence,
        "a historical claim keeps its original receipt and cannot claim the fresh press");
    const auto fresh=program::press("test",16,0,false,577);
    check(fresh && !fresh->claimed && !program::press("test",16,fresh->sequence,true,2577),
        "unclaimed inputs expire without invalidating original observation");
    program::observe(0,down,2578,true);
    const auto flip_press=program::press("test",14,0,false,2579);
    check(flip_press && !program::press("test",14,flip_press->sequence,true,2579),
        "script claims cannot steal a compiled native rule's consumed edge");
    program::cancel_all();

    fixture::reset_frame();
    check(program::configure("test",definition(),2600).empty(),"ordered reads acquire the same native owner");
    program::observe(0,up,2600,true);
    const auto begin=program::press("test",16,0,false,2600)->cursor;
    program::observe(0,lt,2601,true);program::observe(0,up,2602,true);
    program::observe(0,lt,2603,true);program::observe(0,up,2604,true);
    const auto first_tap=program::press("test",16,begin,false,2605,true);
    check(first_tap && first_tap->at==2601 && first_tap->release_at==2602 && !first_tap->lost,
        "two taps before a script callback retain the first original press and release");
    const auto old_claim=program::press("test",16,first_tap->sequence,true,2605);
    check(old_claim && old_claim->claimed && old_claim->at==2601,
        "a completed older press can be claimed without creating another held owner");
    check(program::press("test",16,first_tap->sequence,true,2605)->claimed,
        "historical same-owner claims remain idempotent");
    const auto second_tap=program::press("test",16,first_tap->cursor,false,2605,true);
    check(second_tap && second_tap->at==2603 && second_tap->release_at==2604,
        "ordered reads do not merge quick trigger taps");
    check(!program::press("test",16,second_tap->cursor,false,2605,true),
        "caught-up cursor never repeats the latest physical press");
    for(unsigned index=0;index<102;++index)program::observe(0,(index%2)?up:lt,2610+index,true);
    const auto lost=program::press("test",16,begin,false,2720,true);
    check(lost && lost->lost && !lost->sequence && !lost->claimed && lost->cursor>second_tap->cursor,
        "journal overflow is explicit and supplies a fresh baseline without fabricated input");
    check(!program::press("test",16,first_tap->sequence,true,2720),
        "an evicted original press cannot be reconstructed for a claim");
    program::cancel_all();

    fixture::reset_frame();
    check(program::configure("test",definition(),2800).empty(),"publication-gap history starts with its own program");
    program::observe(0,up,2800,true);
    const auto gap_cursor=program::press("test",16,0,false,2800)->cursor;
    fixture::action_published=false;
    program::observe(0,lt,2801,true);program::observe(0,up,2802,true);
    fixture::action_published=true;
    program::observe(0,lt,2803,true);program::observe(0,up,2804,true);
    const auto uncorrelated=program::press("test",16,gap_cursor,false,2805,true);
    check(uncorrelated && !uncorrelated->origin.valid && uncorrelated->current.valid &&
        !program::press("test",16,uncorrelated->sequence,true,2805),
        "uncorrelated original input is readable for cursor progress but never claimable");
    const auto after_gap=program::press("test",16,uncorrelated->cursor,false,2805,true);
    check(after_gap && after_gap->at==2803 && after_gap->origin.valid,
        "a missing original publication cannot hide a subsequent authenticated press");
    program::cancel_all();

    fixture::reset_frame();
    check(program::configure("test",definition(),2900).empty(),"availability loss starts from a valid owned program");
    program::observe(0,up,2900,true);
    fixture::native_ready=false;
    program::tick(2901,true);
    masked=down;
    check(!program::status("test") && !fixture::session && !program::mask(0,masked) && masked==down,
        "loss of the native action service restores original input instead of keeping dead controls captured");
    fixture::native_ready=true;
    fixture::session=++fixture::next_session;
    check(!program::configure("test",definition(),3000).empty(),"existing native action owner refuses program admission");
    fixture::session=0;
    check(input::pad_outputs().write("other",0,down,3000).empty(),"failed admission leaves ordinary output available");
    input::pad_outputs().release("other");
    // Exercise the real adapter, not a parallel launch simulator. These paths
    // are synthetic gesture fixtures and do not assert native trick execution.
    fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,-32767},{18,0,32767},{21,0,0},{56,0,0}});
    fixture::catalog->prepared.emplace_back(std::uint8_t{16},true,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,32767},{18,0,-32767},{21,0,0},{56,0,0}});
    auto launch=definition();
    launch.control_order={12,14,16,17};launch.capture_buttons=0x5000;
    launch.rules[0].pattern.required_tags=2;
    launch.rules[0].pattern.steps[0].code=12;
    const input::PadOutput a_down{0x1000};
    for(const unsigned rate:{30u,60u,120u})for(const auto action:{program::Action::ollie,program::Action::nollie}) {
        fixture::reset_frame();fixture::observed.airborne=false;fixture::observed.state=100;
        fixture::observed.mode=1;fixture::observed.contacts=0xc000;
        launch.rules[0].action=action;
        check(program::configure("test",launch,4000).empty(),"held native action configures with the installed catalog");
        fixture::listener({fixture::rider,{}, {},fixture::observed,4000,1.0f/static_cast<float>(rate),false});
        check(program::status("test").has_value(),
            "late dispatch of the frame used to configure cannot revoke the new owner");
        program::observe(0,up,4000,true);program::observe(0,a_down,4001,true);
        const auto started=program::status("test")->gesture;
        const auto id=action==program::Action::nollie?16:1;
        check(started.native_id==id && started.pressed_at==4001 &&
            started.phase==program::GestureDelivery::Phase::holding,"original press selects the exact held native gesture");
        // Complete the physical tap before any final replacement is delivered.
        program::observe(0,up,4002,true);
        auto output=up;program::mask(0,output);
        const auto setup_y=action==program::Action::nollie?32767:-32767;
        check(output.right_y==setup_y && !output.buttons &&
            program::status("test")->gesture.released_at==4002,"a quick tap retains physical release and delivers setup first");
        for(unsigned poll=0;poll<8;++poll) {output=up;program::mask(0,output);}
        check(output.right_y==setup_y,"extra native input reads cannot advance the gesture's physics clock");
        // The game needs the setup for two of its steps (AC279 lost 3 of 13 quick taps with one).
        const unsigned steps=2;
        for(unsigned i=1;i<=steps;++i) {
            const auto now=4002+1000*i/rate;
            fixture::step(now,rate);program::observe(0,up,now,true);
            output=up;program::mask(0,output);
            if(i<steps)check(output.right_y==setup_y,"subtick native observations cannot skip the delivered setup");
        }
        check(output.right_y==-setup_y,"native clock releases the exact authored flick after two setup steps");
        for(unsigned i=steps+1;i<rate;++i) {
            const auto now=4002+1000*i/rate;
            fixture::step(now,rate);program::observe(0,up,now,true);
            output=up;program::mask(0,output);
        }
        check(program::status("test")->gesture.phase==program::GestureDelivery::Phase::delivered,
            "gesture completion reports delivered input without claiming a native trick");
        program::cancel_all();
    }
    fixture::reset_frame();fixture::observed.airborne=false;fixture::observed.state=100;
    fixture::observed.mode=1;fixture::observed.contacts=0xc000;
    fixture::catalog_ready=false;
    check(!program::configure("test",launch,6000).empty() && !fixture::session,
        "missing installed gestures refuse before acquiring native or controller ownership");
    fixture::catalog_ready=true;
    auto unsafe=launch;unsafe.capture_buttons=0;
    check(!program::configure("test",unsafe,6000).empty(),"a held gesture cannot borrow an uncaptured release");
    check(program::configure("test",launch,6000).empty(),"held setup cancellation configures");
    program::observe(0,up,6000,true);program::observe(0,a_down,6001,true);
    masked=a_down;program::mask(0,masked);
    check(!program::press("test",12,program::status("test")->gesture.press_sequence,true,6001),
        "a script cannot steal the compiled gesture's initiating press");
    fixture::step(6017,60,true);
    masked=a_down;
    check(!program::status("test") && !program::mask(0,masked) && masked==a_down && !fixture::session,
        "original native bail cancels held output and restores controller ownership immediately");
    fixture::reset_frame();fixture::observed.airborne=false;fixture::observed.state=100;
    fixture::observed.mode=1;fixture::observed.contacts=0x4000;
    check(program::configure("test",launch,7000).empty(),"single-contact negative control configures");
    program::observe(0,up,7000,true);program::observe(0,a_down,7001,true);
    check(program::status("test")->gesture.phase==program::GestureDelivery::Phase::unavailable,
        "ordinary launch never borrows an unverified one-truck balance or grind owner");
    program::cancel_all();
    fixture::observed.contacts=0xc000;fixture::gesture_permitted=false;
    check(program::configure("test",launch,8000).empty(),"native interlock negative control configures");
    program::observe(0,up,8000,true);program::observe(0,a_down,8001,true);
    check(program::status("test")->gesture.phase==program::GestureDelivery::Phase::unavailable,
        "a native grab or pending actor cannot be overridden by held gesture delivery");
    fixture::gesture_permitted=true;
    program::observe(0,up,8002,true);program::observe(0,a_down,8003,true);
    check(program::status("test")->gesture.phase==program::GestureDelivery::Phase::holding,
        "a fresh physical press can begin once native ownership is available");
    fixture::gesture_permitted=false;fixture::step(8017);
    masked=up;program::mask(0,masked);
    check(masked.right_y==0 && program::status("test")->gesture.phase==program::GestureDelivery::Phase::cancelled,
        "native ownership acquisition also cancels an already held gesture");
    fixture::gesture_permitted=true;program::cancel_all();
    fixture::reset_frame();fixture::observed.airborne=false;fixture::observed.state=100;
    fixture::observed.mode=1;fixture::observed.contacts=0xc000;
    launch.rules[0].action=program::Action::ollie;
    launch.rules.push_back(definition().rules[0]);
    check(program::configure("test",launch,9000).empty(),"launch and airborne follow-up share one journal and owner");
    program::observe(0,up,9000,true);program::observe(0,a_down,9001,true);
    masked=a_down;program::mask(0,masked);
    program::observe(0,up,9002,true);fixture::step(9017);program::observe(0,up,9017,true);
    masked=up;program::mask(0,masked);fixture::step(9034);program::observe(0,up,9034,true);
    masked=up;program::mask(0,masked);
    fixture::observed.airborne=true;fixture::observed.state=200;fixture::observed.mode=1;
    ++fixture::observed.airborne_episode;fixture::observed.contacts=0;
    const auto requests_before=fixture::requests;
    program::observe(0,down,9035,true);
    check(fixture::requests==requests_before,"AIR input does not truncate a pop endpoint on its delivery tick");
    fixture::step(9051);program::observe(0,down,9051,true);
    check(fixture::requests==requests_before+1 && fixture::selection==2 &&
        program::status("test")->last_input_at==9035,
        "original ascending flip waits only for its own delivered pop and keeps its physical timestamp");
    program::observe(0,down,9052,true);
    check(fixture::requests==requests_before+1,"held follow-up cannot replay the claimed physical command");
    program::cancel_all();
    const auto setup_ground=[] {
        fixture::reset_frame();fixture::observed.airborne=false;fixture::observed.state=100;
        fixture::observed.mode=1;fixture::observed.contacts=0xc000;
    };
    setup_ground();
    auto selected=definition();selected.capture_buttons=0x5000;selected.capture_triggers=1;
    selected.control_order={16,12,14,17};
    selected.rules[0].action=program::Action::select_held;
    selected.rules[0].decision_controls=1u<<16;
    selected.rules[0].pattern.required_tags=2;selected.rules[0].pattern.steps[0].code=12;
    check(program::configure("test",selected,10000).empty(),"script-selected native holds configure in the original program");
    const auto activation=program::status("test")->activation_cursor;
    program::observe(0,up,10000,true);program::observe(0,a_down,10001,true);
    auto held=program::status("test")->gesture;
    check(held.phase==program::GestureDelivery::Phase::awaiting && held.press_sequence>activation && !held.native_id,
        "a recognized deferred command does not guess an action before Lua selects");
    masked=a_down;program::mask(0,masked);
    check(!masked.buttons && !masked.right_y,"awaiting selection masks the command without initiating a jump");
    program::Decision choice{held.press_sequence,0,held.press_sequence,0,program::Action::nollie};
    check(!program::decide("other",choice,10002).empty(),"another plugin cannot select this native command");
    check(program::decide("test",choice,10002).empty(),"Lua can select the exact owned Nollie identity");
    masked=a_down;program::mask(0,masked);check(masked.right_y==32767,"selected Nollie delivers its actual native setup recipe");
    // No new setup dependency: native release needs no later Lua callback.
    program::observe(0,up,10003,true);fixture::step(10017);program::observe(0,up,10017,true);
    masked=up;program::mask(0,masked);fixture::step(10034);program::observe(0,up,10034,true);
    masked=up;program::mask(0,masked);
    check(masked.right_y==-32767 && program::status("test")->gesture.released_at==10003,
        "unchanged selection releases at native cadence with the original physical timestamp");
    choice.release=program::status("test")->gesture.release_sequence;
    choice.through=choice.release;choice.action=program::Action::ollie;
    check(!program::decide("test",choice,10035).empty() && program::status("test")->gesture.native_id==16,
        "a late Lua response cannot change an already delivered launch release");
    program::cancel_all();setup_ground();
    check(program::configure("test",selected,11000).empty(),"dependent selection configures");
    program::observe(0,up,11000,true);program::observe(0,a_down,11001,true);
    held=program::status("test")->gesture;
    choice={held.press_sequence,0,held.press_sequence,0,program::Action::ollie};
    check(program::decide("test",choice,11002).empty(),"ordinary setup begins from the original command");
    masked=a_down;program::mask(0,masked);
    input::PadOutput a_lt=a_down;a_lt.left_trigger=255;
    program::observe(0,a_lt,11003,true);
    lt={};lt.left_trigger=255;
    program::observe(0,lt,11004,true);fixture::step(11017);program::observe(0,lt,11017,true);
    masked=lt;program::mask(0,masked);
    check(masked.right_y==-32767,"an unprocessed setup dependency cannot release the old ordinary action");
    check(!program::decide("test",choice,11018).empty(),"a stale held receipt cannot borrow a later trigger or A release");
    auto current=program::status("test");held=current->gesture;
    choice={held.press_sequence,held.release_sequence,current->decision_dependency,11203,program::Action::nollie};
    check(program::decide("test",choice,11018).empty(),"current dependency receipt can retarget the still-owned setup before release");
    masked=lt;program::mask(0,masked);check(masked.right_y==32767,"retargeting preserves genuine Nollie identity");
    fixture::step(11034);program::observe(0,lt,11034,true);masked=lt;program::mask(0,masked);
    fixture::step(11051);program::observe(0,lt,11051,true);masked=lt;program::mask(0,masked);
    check(masked.right_y==-32767,"retargeted setup delivers before its original pending release");
    program::cancel_all();setup_ground();
    check(program::configure("test",selected,12000).empty(),"unsupported held selection configures");
    program::observe(0,up,12000,true);program::observe(0,a_lt,12001,true);
    current=program::status("test");held=current->gesture;
    choice={held.press_sequence,0,current->decision_dependency,12201,program::Action::nollie};
    check(program::decide("test",choice,12002).empty(),"a short held-trigger decision has an explicit physical deadline");
    masked=a_lt;program::mask(0,masked);
    fixture::step(12201);program::observe(0,lt,12201,true);masked=lt;program::mask(0,masked);
    check(masked.right_y==32767,"releasing at the hold deadline cannot silently execute the earlier short-press setup");
    current=program::status("test");held=current->gesture;
    choice={held.press_sequence,held.release_sequence,current->decision_dependency,0,std::nullopt};
    check(program::decide("test",choice,12202).empty() &&
        program::status("test")->gesture.phase==program::GestureDelivery::Phase::unsupported,
        "unsupported Pressure classification acknowledges the command without a substitute actor");
    masked=lt;program::mask(0,masked);
    check(!masked.right_y && !program::status("test")->gesture.native_id,
        "unsupported selection withdraws setup without delivering a flick");
    program::cancel_all();setup_ground();
    check(program::configure("test",selected,12500).empty(),"held unsupported decision configures");
    program::observe(0,up,12500,true);program::observe(0,a_down,12501,true);
    current=program::status("test");held=current->gesture;
    choice={held.press_sequence,0,current->decision_dependency,0,std::nullopt};
    check(program::decide("test",choice,12502).empty(),"unsupported hold is explicit");
    program::observe(0,up,12503,true);program::observe(0,a_down,12504,true);
    check(program::status("test")->gesture.phase==program::GestureDelivery::Phase::awaiting &&
        program::status("test")->gesture.press_sequence!=held.press_sequence,
        "unsupported release retires its pending owner without another script callback");
    program::cancel_all();setup_ground();
    check(program::configure("test",selected,13000).empty(),"expired decision negative control configures");
    program::observe(0,up,13000,true);program::observe(0,a_down,13001,true);
    held=program::status("test")->gesture;
    choice={held.press_sequence,0,held.press_sequence,0,program::Action::ollie};
    check(!program::decide("test",choice,13152).empty() &&
        program::status("test")->gesture.phase==program::GestureDelivery::Phase::cancelled,
        "a stalled script cannot initiate a stale native launch");
    program::cancel_all();
    auto invalid_follow=selected;invalid_follow.rules[0].after_release=true;
    check(!program::configure("test",invalid_follow,14000).empty(),"held commands cannot request their own follow-up admission");
    invalid_follow=definition();invalid_follow.rules[0].after_release=true;
    check(!program::configure("test",invalid_follow,14000).empty(),"released-pop admission cannot replace original AIR provenance");
    // Use the actual native publication producer: hand-edited endpoint
    // generations cannot establish continuity across missed intermediate states.
    for(const auto flip:{program::Action::kickflip,program::Action::heelflip,
            program::Action::impossible,program::Action::pop_shove_it,program::Action::hardflip,
            program::Action::inward_heelflip,program::Action::varial_kickflip,program::Action::varial_heelflip})
    for(const int pop_id:{1,16})for(unsigned scenario=0;scenario<8;++scenario) {
        program::cancel_all();fixture::gesture_permitted=true;fixture::action_published=true;
        skater_control::State native;
        const auto base=14000u+scenario*1000u+static_cast<unsigned>(pop_id)*10000u;
        const auto publish=[&](std::uint64_t at,unsigned state,int id,std::uintptr_t object=6) {
            skater_control::Sample sample{true,state,state>=200?2u:1u};
            sample.words[1]=state>=200?0u:0xc000u;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,id,object},false,1.0f/60.0f);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.0f/60.0f,false});
        };
        publish(base,100,-1);
        auto combined=launch;combined.rules.resize(1);
        combined.rules[0].action=scenario==7?program::Action::select_held:pop_id==16?program::Action::nollie:program::Action::ollie;
        auto follow=definition().rules[0];follow.pattern.required_tags=2;follow.after_release=true;follow.action=flip;
        follow.pattern.window_ms=300;combined.rules.push_back(follow);
        check(program::configure("test",combined,base).empty(),"owned ground-to-AIR follow-up configures");
        program::observe(0,up,base,true);program::observe(0,a_down,base+1,true);
        masked=a_down;program::mask(0,masked);
        publish(base+17,scenario==7?100u:103u,scenario==7?-1:pop_id);
        program::observe(0,a_down,base+17,true);
        input::PadOutput a_x=a_down;a_x.buttons|=0x4000;
        const auto before=fixture::requests;
        if(scenario==5)program::observe(0,a_x,base+18,true);
        program::observe(0,(scenario==5 || scenario==6)?down:up,base+19,true);
        masked=up;program::mask(0,masked);
        if(scenario!=5 && scenario!=6)program::observe(0,down,base+20,true);
        check(fixture::requests==before,"ground follow-up cannot execute before authentic native AIR");
        if(scenario==7) {
            const auto pending=program::status("test");
            check(program::decide("test",{pending->gesture.press_sequence,pending->gesture.release_sequence,
                pending->gesture.release_sequence,0,pop_id==16?program::Action::nollie:program::Action::ollie},base+21).empty(),
                "a quick released A/X retains intent while its exact Lua decision arrives");
            masked=down;program::mask(0,masked);
            publish(base+28,103,pop_id);
            program::observe(0,down,base+28,true);masked=down;program::mask(0,masked);
            publish(base+34,103,pop_id);
            program::observe(0,down,base+34,true);masked=down;program::mask(0,masked);
        } else if(scenario<2 || scenario>=5) {
            // The setup lasts two steps before its release is delivered.
            publish(base+34,103,pop_id);
            program::observe(0,down,base+34,true);masked=down;program::mask(0,masked);
        }
        if(scenario==2)publish(base+34,100,pop_id); // Backward native phase, then matching AIR endpoint.
        else if(scenario==3)publish(base+34,103,15); // Unrelated native trick cannot lend its flight.
        else if(scenario==4)publish(base+34,103,pop_id,7); // A different selector is a different transaction.
        publish(base+51,200,pop_id);
        if(scenario==1)publish(base+68,201,-1); // Native jump selection retires before the body animation.
        const auto at=base+(scenario==1?68u:51u);
        program::observe(0,down,at,true);
        if(scenario<2 || scenario>=6) {
            check(fixture::requests==before+1 && fixture::selection==(pop_id==16?program::flip_identity(flip)->nollie:program::flip_identity(flip)->ordinary) &&
                program::status("test")->last_input_at==base+(scenario==6?19u:20u),
                "the original ground X follows only its released native pop through ascent and selection retirement");
            program::observe(0,down,at+1,true);
            check(fixture::requests==before+1,"held follow-up cannot replay after native admission");
        } else {
            check(fixture::requests==before,
                "phase reversal, unrelated selection or a pre-release X cannot borrow a later AIR endpoint");
        }
    }
    program::cancel_all();
    setup_ground();launch.rules.resize(1);launch.rules[0].action=program::Action::nollie;
    check(program::configure("test",launch,210000).empty(),"held publication-gap fixture configures");
    program::observe(0,up,210000,true);program::observe(0,a_down,210001,true);
    masked=a_down;program::mask(0,masked);
    fixture::step(210009);fixture::step(210017);fixture::action_published=false;
    program::observe(0,a_down,210018,true);masked=a_down;program::mask(0,masked);
    check(masked.right_y==32767 && program::status("test")->gesture.phase==program::GestureDelivery::Phase::holding,
        "a publication gap retains an already admitted hold under the authenticated transport owner");
    program::observe(0,up,210019,true);masked=up;program::mask(0,masked);
    check(masked.right_y==32767,"missing current action authority cannot release the held native recipe");
    const auto gap_release=program::press("test",12,0,false,210019);
    check(gap_release && gap_release->released && !gap_release->release_origin.valid,
        "a missing release publication stays missing in the original receipt");
    fixture::action_published=true;program::observe(0,up,210020,true);masked=up;program::mask(0,masked);
    check(masked.right_y==-32767 && program::status("test")->gesture.released_at==210019,
        "restored current authority releases only the original owned hold without rewriting its physical timestamp");
    program::cancel_all();setup_ground();
    check(program::configure("test",selected,211000).empty(),"pending decision publication gap configures");
    program::observe(0,up,211000,true);program::observe(0,a_down,211001,true);
    held=program::status("test")->gesture;
    choice={held.press_sequence,0,held.press_sequence,0,program::Action::nollie};
    fixture::action_published=false;
    check(program::decide("test",choice,211002)=="native action publication pending" &&
        program::status("test")->gesture.phase==program::GestureDelivery::Phase::awaiting,
        "missing publication defers a valid pending choice without granting new action authority");
    fixture::action_published=true;
    check(program::decide("test",choice,211003).empty(),"the same exact pending choice can use restored current authority");
    fixture::action_published=false;fixture::gesture_permitted=false;
    program::observe(0,a_down,211004,true);
    check(program::status("test")->gesture.phase==program::GestureDelivery::Phase::cancelled,
        "a publication gap cannot conceal an independent native action interlock");
    fixture::gesture_permitted=true;program::cancel_all();
    // Same owner and forward hold on both sides of a native push publication.
    // An early physical poll must not produce a tap or grant action authority.
    for(unsigned push_case=0;push_case<29;++push_case) {
        setup_ground();
        const std::uint64_t push_base=213000+push_case*250;
        auto& published=fixture::observed;
        published.sampled_at=push_base;
        if(push_case==2)published.stance_and_push=0x20;
        if(push_case==18)published.stance_and_push=0x40;
        fixture::diagnostic_active=true;
        auto& live_push=fixture::diagnostic_sample;
        live_push={true,100,1,{published.stance_and_push,0xc000}};
        fixture::diagnostic_clock=push_base;
        auto forward_pad=up;
        forward_pad.left_y=31998;
        check(program::configure("test",launch,push_base).empty(),"continuous push configures");
        program::observe(0,up,push_base,true);
        const auto forward_poll=[&](std::uint64_t offset,bool deny_mask=false) {
            fixture::diagnostic_clock=push_base+offset;
            program::observe(0,forward_pad,push_base+offset,true);
            auto forwarded=forward_pad;
            if(deny_mask)fixture::gesture_permitted=false;
            program::mask(0,forwarded);
            if(deny_mask)fixture::gesture_permitted=true;
            return (forwarded.buttons&0x4000u)!=0;
        };
        fixture::diagnostic_clock=push_base+1;
        program::observe(0,forward_pad,push_base+1,true);
        if(push_case!=3)
            check(program::hold("test",program::Hold::push,true,push_base+1).empty(),"fresh push hold");
        if(push_case!=4)check(forward_poll(2)==(push_case!=3),"only an owned hold delivers X");
        live_push.words[0]|=0x40;
        if(push_case==5)live_push.words[0]|=0x20;
        if(push_case==6)live_push.crouch_mode=2;
        if(push_case==7)++published.owner_generation;
        if(push_case==8)live_push.words[1]=0x4000;
        if(push_case==9)live_push.state=103;
        if(push_case==10)forward_pad.left_y=-1;
        if(push_case==11)forward_pad.buttons=0x1000;
        if(push_case==12)forward_pad.right_y=-12000;
        if(push_case==13)fixture::gesture_permitted=false;
        if(push_case==14)check(program::hold("test",program::Hold::push,false,push_base+20).empty(),"release before rise");
        if(push_case==18)live_push.words[0]=0;
        if(push_case==19)forward_pad.right_trigger=240;
        if(push_case==20)live_push.valid=false;
        if(push_case!=0) {
            const bool rise=push_case==1 || push_case==2 || push_case==16 || push_case>=21;
            check(forward_poll(push_case==15?101:27,push_case==17)==rise,
                "only a previously emitted forward push spans a pure native onset");
            if(rise) {
                const auto original_x=program::press("test",14,0,false,push_base+27);
                check(original_x && !original_x->sequence && !original_x->current.valid &&
                    !original_x->capture.origin.valid && !original_x->capture.push_permitted,
                    "continuing X never creates an original press, script permission or correlated action");
                check(forward_poll(29),"repeated polls span the same transition");
                if(push_case==24)forward_pad.left_y=0;
                if(push_case==25)fixture::gesture_permitted=false;
                if(push_case==26) {
                    fixture::diagnostic_clock=push_base+29;
                    program::observe(0,forward_pad,push_base+29,true);
                }
                if(push_case==27) {
                    live_push.words[0]=0;
                    check(!forward_poll(29),"an unconfirmed pulse cannot latch a hold");
                }
                if(push_case==28) {
                    live_push.words[1]=0x4000;
                    check(!forward_poll(29),"contact loss during a transition revokes the output");
                    live_push.words[1]=0xc000;
                }
                if(push_case==16)check(program::hold("test",program::Hold::push,false,push_base+29).empty(),"release during rise");
            }
        }
        if(push_case!=25)fixture::gesture_permitted=true;
        if(push_case<=2 || push_case==16 || push_case==17 || push_case>=21) {
            if(push_case!=21)published.stance_and_push|=0x40u;
            ++published.action_generation;
            ++published.flip_wait_generation;
            if(push_case==22)++published.physics_step;
            if(push_case==23)published.stance_and_push^=0x20u;
            live_push.words[0]=published.stance_and_push;
            fixture::step(push_base+30,30);
            fixture::gesture_permitted=true;
            check(forward_poll(31)==(push_case<=2),"only adjacent matching confirmation preserves a held push");
            check(forward_poll(51)==(push_case<=2),"delivery survives until next Lua poll without a fresh press");
            check(!forward_poll(101),"a bridged push cannot extend its original lease");
        }
        program::cancel_all();fixture::diagnostic_active=false;
    }
#if defined(DINGOSDK_DEV_TOOLS)
    // Identical empty input contexts can hide several different live
    // mismatches. Inspect the first poll even if a later one is current.
    for(unsigned gap_case=0;gap_case<9;++gap_case) {
        setup_ground();
        constexpr std::uint64_t probe_at=220000;
        auto& binding=fixture::observed;
        binding.sampled_at=probe_at;binding.flip_id=-1;
        fixture::diagnostic_active=true;
        auto& live=fixture::diagnostic_sample;
        live={true,100,1,{0,0xc000}};
        fixture::diagnostic_clock=probe_at;
        auto pad=up;pad.left_y=31998;
        check(program::configure("test",launch,probe_at).empty(),"push probe setup");
        const auto probe_cursor=program::status("test")->physics_cursor;
        program::observe(0,up,probe_at,true);
        const auto poll_push=[&](unsigned elapsed) {
            fixture::diagnostic_clock=probe_at+elapsed;
            program::observe(0,pad,fixture::diagnostic_clock,true);
            auto delivered=pad;
            program::mask(0,delivered);
            return (delivered.buttons&0x4000u)!=0;
        };
        check(!poll_push(1) && program::hold("test",program::Hold::push,true,probe_at+1).empty() &&
            poll_push(2),"probe observes actual delivery");
        const auto step_id=binding.physics_step;
        using Corr=skater_control::Correlation;
        unsigned expected=Corr::state_changed;
        if(gap_case==1){live.crouch_mode=0;expected=Corr::mode_changed;}
        else if(gap_case==2){live.words[1]=0;expected=Corr::contacts_changed;}
        else if(gap_case==3){live.words[0]=0x20;expected=Corr::stance_changed;}
        else if(gap_case==4){live.words[0]=0x40;expected=0;}
        else if(gap_case==5){live.state=103;live.crouch_mode=2;expected|=Corr::mode_changed;}
        else live.state=0;
        if(gap_case==6)check(program::hold("test",program::Hold::push,false,probe_at+3).empty(),"release before probe");
        if(gap_case==7)pad.right_y=-16000;
        const auto missed=live;
        check(poll_push(27)==(gap_case==4),"probe leaves output decisions unchanged");
        if(gap_case<=3 || gap_case==5) {
            live={true,100,1,{0,0xc000}};
            check(!poll_push(29),"probe cannot renew or synthesize X");
        }
        if(gap_case==8)++binding.physics_step;
        fixture::diagnostic_clock=probe_at+32;
        fixture::step(probe_at+32,30);
        const auto sampled=program::steps("test",probe_cursor,probe_at+32);
        check(sampled && sampled->count==1,"push probe paired to original publication");
        const auto& witness=sampled->rows[0].rail_input_probe;
        if(gap_case==4 || gap_case>=6)check(!witness.reason,"no loss report for continuation, release, conflict or missed step");
        else check(witness.reason && std::string_view(witness.reason)=="push_uncorrelated" &&
            witness.push_gap && witness.at==probe_at+27 && witness.step==step_id && !witness.press_at &&
            !witness.sequence && !witness.buttons && !witness.triggers && !witness.from_neutral &&
            witness.mismatches==expected && witness.live_state==missed.state &&
            witness.live_mode==missed.crouch_mode && witness.live_contacts==missed.words[1] &&
            witness.live_stance_and_push==missed.words[0],"push probe keeps the first actual predicate failure");
        fixture::diagnostic_clock=probe_at+65;
        fixture::step(probe_at+65,30);
        const auto after_probe=program::steps("test",sampled->cursor,probe_at+65);
        check(after_probe && after_probe->count==1 && !after_probe->rows[0].rail_input_probe.reason,
            "push probe is bounded to a single interval");
        program::cancel_all();fixture::diagnostic_active=false;
    }
#endif
    // FrameReader sees a support change just before the original physics step
    // publishes it. The live read cannot grant a push or extend its deadline.
    enum class PushGap { lift,finish,returning };
    enum class PushFault { none, limit, no_native, release, expired, button, vertical, neutral, actor,
        stance, mode, state, zero, mixed, unavailable, other_wheel, expired_recovery, missing_step, generation,
        selection, changed_owner, changed_mode, changed_support, missed_mask, late_recovery,
        pulse, withdrawn, contact_generation, count };
    for(const unsigned slip:{0u,10u})
    for(const auto phase:{PushGap::lift,PushGap::finish,PushGap::returning})
    for(const unsigned wheel:{0x4000u,0x8000u})
    for(unsigned fc=0;fc<static_cast<unsigned>(PushFault::count);++fc) {
        const auto fault=static_cast<PushFault>(fc);
        if(slip && fault!=PushFault::none && fault!=PushFault::release && fault!=PushFault::neutral)continue;
        const bool positive=fault==PushFault::none || fault==PushFault::limit;
        if((fault==PushFault::limit || fault==PushFault::late_recovery || fault==PushFault::expired_recovery) &&
           phase!=PushGap::returning)continue;
        setup_ground();
        constexpr std::uint64_t start=217000;
        auto& f=fixture::observed;
        f.flip_id=-1;f.sampled_at=start;
        const unsigned stance=wheel==0x4000u?0x20u:0u;
        f.stance_and_push=stance;
        fixture::diagnostic_active=true;
        auto& sample=fixture::diagnostic_sample;
        sample={true,100,1,{stance,0xc000}};
        auto pad=up;
        pad.left_y=31998;
        const auto clock_at=[&](unsigned ms){
            fixture::diagnostic_clock=start+ms;
            return fixture::diagnostic_clock;
        };
        const auto observe_pad=[&](unsigned ms){program::observe(0,pad,clock_at(ms),true);};
        const auto emit=[&]() {
            auto out=pad;
            program::mask(0,out);
            return (out.buttons&0x4000u)!=0;
        };
        const auto publish_push=[&](unsigned ms,unsigned flags,unsigned support) {
            if(f.stance_and_push!=flags)++f.action_generation;
            if(f.contacts!=support)++f.contact_generation;
            sample.words[0]=f.stance_and_push=flags;
            sample.words[1]=f.contacts=support;
            fixture::step(clock_at(ms),30);
        };
        check(program::configure("test",launch,clock_at(0)).empty(),"push support fixture configures");
        program::observe(0,up,start,true);
        if(fault!=PushFault::no_native) {
            observe_pad(1);
            check(program::hold("test",program::Hold::push,true,start+1).empty() && emit(),"original delivered push");
        }
        publish_push(32,stance|0x40u,phase==PushGap::lift?0xc000u:wheel);
        if(phase==PushGap::returning) {
            publish_push(65,stance,wheel);
            publish_push(98,stance,wheel);
            publish_push(132,stance,wheel);
        }
        const unsigned phase_at=fault==PushFault::limit?199:fault==PushFault::expired_recovery?206:
            fault==PushFault::late_recovery?200:phase==PushGap::returning?132:32;
        if(phase_at>132)publish_push(phase_at,stance,wheel);
        observe_pad(phase_at+1);
        check(program::hold("test",program::Hold::push,true,start+phase_at+1).empty() && emit(),"valid push before transition");
        // Sample 26 or 36 ms after delivery. The lease still expires at the original deadline.
        const auto anchor=phase_at+slip;
        sample.words[0]=phase==PushGap::lift?stance|0x40u:stance;
        sample.words[1]=phase==PushGap::returning?0xc000u:wheel;
        switch(fault) {
        case PushFault::release:program::hold("test",program::Hold::push,false,clock_at(anchor+2));break;
        case PushFault::button:pad.buttons=0x2000;break;
        case PushFault::vertical:pad.left_y=26000;break;
        case PushFault::neutral:pad.left_y=0;break;
        case PushFault::actor:fixture::gesture_permitted=false;break;
        case PushFault::stance:sample.words[0]^=0x20u;break;
        case PushFault::mode:sample.crouch_mode=2;break;
        case PushFault::state:sample.state=103;break;
        case PushFault::zero:sample.words[1]=0;break;
        case PushFault::mixed:
            if(phase==PushGap::finish)sample.words[1]=0xc000u;
            else sample.words[0]^=0x40u;
            break;
        case PushFault::unavailable:sample.valid=false;break;
        case PushFault::other_wheel:
            if(phase==PushGap::lift)sample.words[0]^=0x20u;
            else sample.words[1]=wheel^0xc000u;
            break;
        default:break;
        }
        const bool bridge=positive || fault>=PushFault::missing_step;
        if(bridge) {
            const auto early=program::press("test",12,0,false,clock_at(anchor+25));
            check(early && !early->current.valid && early->push_lease_owner==f.owner_generation,
                "a bounded native wheel transition retains only the original push lease");
        }
        observe_pad(anchor+(fault==PushFault::expired?101:27));
        const auto gap_x=program::press("test",14,0,false,fixture::diagnostic_clock);
        check(!gap_x || (!gap_x->sequence && !gap_x->push_lease_owner),"no synthetic X press or unrelated witness");
        if(fault!=PushFault::missed_mask)check(emit()==bridge,"only verified support transitions retain X");
        if(bridge) {
            const auto pending=program::press("test",12,0,false,clock_at(anchor+28));
            check(pending && !pending->capture.origin.valid && !pending->capture.push_permitted &&
                !pending->current.valid && pending->push_lease_owner==f.owner_generation,"no new action from early live support");
            check(!program::hold("test",program::Hold::push,true,clock_at(anchor+29)).empty(),"no renewal while uncorrelated");
            if(fault==PushFault::pulse) {
                // A second early poll contradicts the pending wheel, then
                // restores it before the next publication. Retire it once.
                const auto previous_wheel=sample.words[1];
                sample.words[1]=wheel^0xc000u;
                observe_pad(anchor+30);
                check(!emit(),"a different live wheel ends the bridge");
                sample.words[1]=previous_wheel;
            }
            if(fault==PushFault::withdrawn)program::hold("test",program::Hold::push,false,clock_at(anchor+30));
            if(fault==PushFault::contact_generation)++f.contact_generation;
            if(fault==PushFault::missing_step)++f.physics_step;
            if(fault==PushFault::generation)++f.action_generation;
            if(fault==PushFault::selection)++f.selection_generation;
            if(fault==PushFault::changed_owner)++f.owner_generation;
            if(fault==PushFault::changed_mode)++f.mode_generation;
            if(fault==PushFault::changed_support)sample.words[1]=wheel^0xc000u;
            publish_push(anchor+33,sample.words[0],sample.words[1]);
            const auto updated=program::press("test",12,0,false,clock_at(anchor+34));
            if(positive)
                check(updated && updated->current.valid && updated->push_lease_owner==f.owner_generation,
                    "only the adjacent publication confirms the pending transition");
            observe_pad(anchor+35);
            check(emit()==positive,"reject reordered, different, or undelivered support");
            observe_pad(phase_at+101);
            check(!emit(),"support never extends the original push deadline");
        }
        fixture::gesture_permitted=true;fixture::diagnostic_active=false;program::cancel_all();
    }
    // Script sampled forward, then a newer original poll overtook hold().
    // Match both inclusive movement thresholds and the strict braking bound.
    for(unsigned move_case=0;move_case<9;++move_case) {
        setup_ground();
        auto guarded=launch;guarded.stick_push=true;
        check(program::configure("test",guarded,219000).empty(),"stick push opt-in");
        program::observe(0,up,219000,true);
        auto pad=up;pad.left_y=31998;
        program::observe(0,pad,219001,true);
        const auto start_hold=[&](unsigned at){return program::hold("test",program::Hold::push,true,at).empty();};
        const auto emit=[&](){auto packet=pad;program::mask(0,packet);return (packet.buttons&0x4000u)!=0;};
        check(start_hold(219001) && emit(),"initial forward push");
        const auto readback=program::press("test",12,0,false,219002);
        check(readback && readback->capture.push_permitted,"fresh pre-release receipt");
        pad.left_y=0;
        switch(move_case) {
        case 1:pad.left_y=-31998;break;
        case 2:pad.left_y=12999;break;
        case 3:pad.left_x=12999;break;
        case 4:pad.left_x=13000;pad.left_y=-9000;break;
        case 5:pad.left_y=13000;break;
        case 6:pad.left_x=-13000;pad.left_y=-8999;break;
        case 7:pad.left_x=13000;break;
        default:break;
        }
        if(move_case==8) {
            check(!emit(),"release at delivery with no newer observe cancels push");
            pad.left_y=31998;check(!emit(),"a stale duplicate cannot resume a cancelled push");
        } else {
            program::observe(0,pad,219003,true);
            const bool moving=move_case>=5;
            check(emit()==moving,"observe cancels a released stick immediately");
            check(start_hold(219004)==moving && emit()==moving,"late script request cannot undo a stick release");
        }
        program::cancel_all();
    }
    enum class MaskFault { clean, expires, after_tick, neutral, button, trigger, steering, loss,
        support, state, revoked, cancelled, elapsed, retired, repeated, reverse, superseded, count };
    for(unsigned phase=0;phase<3;++phase)for(unsigned i=0;i<static_cast<unsigned>(MaskFault::count);++i) {
        const bool after_step=phase!=0;
        const auto error=static_cast<MaskFault>(i);
        // AC159 run2 8138–8140. Physical stamps are measured. All choices
        // of live state except the 808 gap, script renewals and unobserved
        // interleavings are scenario controls.
        setup_ground();
        auto& f=fixture::observed;
        f.sampled_at=317566708;f.flip_id=-1;f.flip_wait_generation=33;
        f.mode_generation=17;f.selection_generation=4;f.physics_step=8137;
        f.owner_generation=4;f.contact_generation=43;f.action_generation=29;
        auto& live=fixture::diagnostic_sample;
        live={true,100,1,{0,0xc000}};
        fixture::diagnostic_active=true;
        auto pad=up;pad.left_y=31998;pad.right_y=-1;
        const auto tick=[&](std::uint64_t at) {fixture::diagnostic_clock=at;return at;};
        const auto poll=[&](std::uint64_t at){program::observe(0,pad,tick(at),true);};
        const auto mask_x=[&]() {
            auto out=pad;program::mask(0,out);return (out.buttons&0x4000u)!=0;
        };
        const auto renew=[&](std::uint64_t at) {
            return program::hold("test",program::Hold::push,true,tick(at)).empty();
        };
        const auto observe_mask=[&](std::uint64_t at){poll(at);return mask_x();};
        check(program::configure("test",launch,tick(317566708)).empty(),"run2 setup");
        program::observe(0,up,317566708,true);
        poll(317566712);check(renew(317566712),"initial synthetic hold");
        for(auto at:{317566728u,317566732u,317566736u})check(observe_mask(at),"8137 pre-onset");
        live.words[0]=0x40;
        check(observe_mask(317566740),"8138 onset");
        ++f.action_generation;++f.flip_wait_generation;f.stance_and_push=0x40;
        fixture::step(tick(317566740),30);
        for(auto at:{317566744u,317566748u,317566752u,317566756u,317566760u,
                     317566764u,317566768u,317566772u})check(observe_mask(at),"8138 correlated push");
        fixture::step(tick(317566775),30);
        for(auto at:{317566776u,317566780u,317566784u,317566788u,317566792u,317566796u,
                     317566800u,317566804u})check(observe_mask(at),"8139 correlated push");
        const bool immediate_expiry=error==MaskFault::expires || error==MaskFault::after_tick;
        if(after_step || !immediate_expiry)check(renew(317566805),"live script lease before gap");
        live.words[0]=0;
        poll(317566808);
        if(after_step) {
            check(mask_x(),"supported one-poll gap");
            live.words[0]=0x40;
            fixture::step(tick(317566811),30);
            poll(317566812);
        }
        if(phase==2)check(renew(317566813),"a renewal does not release delivery checks");
        const auto deadline=phase==2?317566913u:after_step?317566905u:317566812u;
        const auto now=after_step?317566813u:317566809u;
        switch(error) {
        case MaskFault::expires:tick(deadline);break;
        case MaskFault::after_tick:program::tick(tick(deadline+1),true);break;
        case MaskFault::neutral:pad.left_y=0;break;
        case MaskFault::button:pad.buttons=0x8000;break;
        case MaskFault::trigger:pad.left_trigger=1;break;
        case MaskFault::steering:pad.left_x=1;break;
        case MaskFault::loss:live.words[1]=0;break;
        case MaskFault::support:live.words[1]=0x8000;break;
        case MaskFault::state:live.state=101;break;
        case MaskFault::revoked:fixture::gesture_permitted=false;break;
        case MaskFault::cancelled:program::hold("test",program::Hold::push,false,tick(now));break;
        case MaskFault::elapsed:tick(after_step?317566817u:317566813u);break;
        case MaskFault::retired:program::observe(0,std::nullopt,tick(now),true);break;
        case MaskFault::repeated:check(mask_x(),"first mask must deliver");break;
        case MaskFault::reverse:tick(now-2);break;
        case MaskFault::superseded:
            ++f.selection_generation;f.flip_id=1;
            fixture::step(tick(317566816),120);poll(317566816);break;
        default:break;
        }
        check(mask_x()==(error==MaskFault::clean),"delivery checks exact raw pad, owner, clock and support");
        fixture::gesture_permitted=true;
        if(phase==2 && error==MaskFault::clean)
            check(renew(317566814),"second renewal after delivery");
        tick(317566915);
        check(!mask_x(),"a delayed second mask cannot resurrect push");
        fixture::diagnostic_active=false;
        program::cancel_all();
    }
    // AC157 run5 and pop1. A read was valid but observed state=0 and
    // no wheels for one poll. The next adjacent publication was pushing.
    enum class PauseFault { none, release_after, renewal_after, no_delivery, no_mask, no_step, extra_step,
        pulse, no_forward, gap_button, gap_trigger, gap_right, gap_actor, gap_mode, gap_state, gap_support, gap_stance,
        gap_cancel, gap_renew, gap_delay, post_cancel, post_renew, owner, mode, action, selection, contact, wait,
        flip, native_off, no_wheels, unconfirmed, delay, expired, neutral, actor, button, trigger, right, steering, duplicate_blank, mask_actor,
        publication_actor, resumed_actor, early_publication, repeated_publication, missing_selection, count };
    // Also cover AC159 run2. On poll 317566808 only the native push
    // bit unexpectedly vanished. Next physics step still reported 0x40.
    for(unsigned interruption=0;interruption<4;++interruption)
    for(unsigned fidx=0;fidx<static_cast<unsigned>(PauseFault::count);++fidx) {
        const auto fault=static_cast<PauseFault>(fidx);
        const bool started=interruption!=1;
        const bool lost_push=interruption>=2;
        const bool accepted=interruption==2;
        if(interruption==3 && fault!=PauseFault::none)continue;
        const bool positive=fault<=PauseFault::renewal_after && interruption!=3;
        setup_ground();
        const std::uint64_t gap_at=lost_push?317566808:started?310615088:310667929;
        const auto anchor=gap_at-(lost_push?33u:started?32u:30u);
        const auto stamp=gap_at+(lost_push?3u:started?2u:3u);
        const auto next=gap_at+(fault==PauseFault::delay?9u:started?4u:5u);
        const auto pause_begin=gap_at-(fault==PauseFault::expired?97u:60u);
        auto& f=fixture::observed;
        f.sampled_at=pause_begin;f.flip_id=-1;f.flip_wait_generation=started?73u:90u;
        f.mode_generation=started?35u:42u;f.selection_generation=started?11u:12u;
        f.physics_step=lost_push?8138u:started?10393u:11970u;
        f.owner_generation=started?11u:12u;
        f.contact_generation=started?98u:131u;
        f.action_generation=started?65u:80u;
        if(fault==PauseFault::missing_selection)f.selection_generation=0;
        auto& live=fixture::diagnostic_sample;
        live={true,100,1,{0,0xc000}};
        fixture::diagnostic_active=true;
        auto pad=up;pad.left_y=31998;pad.right_y=-1;
        const auto forward=pad;
        const auto tick=[&](std::uint64_t at) {fixture::diagnostic_clock=at;return at;};
        const auto poll=[&](std::uint64_t at){program::observe(0,pad,tick(at),true);};
        const auto mask_x=[&]() {
            auto out=pad;program::mask(0,out);return (out.buttons&0x4000u)!=0;
        };
        const auto push=[&](bool active,std::uint64_t at) {
            return program::hold("test",program::Hold::push,active,tick(at)).empty();
        };
        check(program::configure("test",launch,tick(pause_begin)).empty(),"interruption setup");
        program::observe(0,up,pause_begin,true);
        poll(pause_begin+1);
        check(push(true,pause_begin+1),"interruption original hold");
        if(accepted)check(mask_x(),"the original push was delivered before native acceptance");
        if(started) {
            live.words[0]=f.stance_and_push=0x40u;
            ++f.action_generation;++f.flip_wait_generation;
        }
        fixture::step(tick(anchor),30);
        poll(gap_at-(fault==PauseFault::gap_delay?9u:4u));
        if(fault!=PauseFault::no_delivery)check(mask_x(),"interruption follows delivered X");
        live={true,0,1,{0,0}};
        if(lost_push)live={true,100,1,{0,0xc000}};
        switch(fault) {
        case PauseFault::no_forward:pad.left_y=0;break;
        case PauseFault::gap_button:pad.buttons=0x8000;break;
        case PauseFault::gap_trigger:pad.left_trigger=1;break;
        case PauseFault::gap_right:pad.right_x=9000;break;
        case PauseFault::gap_actor:fixture::gesture_permitted=false;break;
        case PauseFault::gap_mode:live.crouch_mode=2;break;
        case PauseFault::gap_state:live.state=101;break;
        case PauseFault::gap_support:live.words[1]=0x4000;break;
        case PauseFault::gap_stance:live.words[0]=0x20;break;
        default:break;
        }
        poll(gap_at);
        if(fault==PauseFault::mask_actor)fixture::gesture_permitted=false;
        if(fault!=PauseFault::no_mask && fault!=PauseFault::early_publication)
            check(mask_x()==(accepted && (fault<=PauseFault::renewal_after || fault==PauseFault::extra_step ||
                fault==PauseFault::pulse || fault==PauseFault::no_step || fault==PauseFault::gap_cancel ||
                fault==PauseFault::gap_renew || (fault>=PauseFault::post_cancel && fault<=PauseFault::duplicate_blank) ||
                fault==PauseFault::publication_actor || fault==PauseFault::resumed_actor ||
                fault==PauseFault::repeated_publication)),
                "only an already accepted full-support push may deliver X during one lost bit");
        if(fault==PauseFault::duplicate_blank)check(!mask_x(),"duplicate blank cannot resume");
        if(positive) {
            const auto receipt=program::press("test",12,0,false,gap_at);
            check(receipt && !receipt->push_lease_owner && !receipt->current.valid &&
                !receipt->capture.origin.valid && !receipt->capture.push_permitted,"blank poll grants no authority");
        }
        fixture::gesture_permitted=true;pad=forward;
        if(fault==PauseFault::gap_cancel)check(push(false,gap_at),"gap release");
        if(fault==PauseFault::gap_renew)check(!push(true,gap_at),"gap renewal is refused");
        if(fault==PauseFault::pulse) {poll(gap_at+1);check(!mask_x(),"second blank retires suspension");}
        live={true,100,1,{0x40u,0xc000}};
        if(!started) {++f.action_generation;++f.flip_wait_generation;}
        f.stance_and_push=0x40u;
        switch(fault) {
        case PauseFault::owner:++f.owner_generation;break;
        case PauseFault::mode:++f.mode_generation;break;
        case PauseFault::action:++f.action_generation;break;
        case PauseFault::selection:++f.selection_generation;break;
        case PauseFault::contact:++f.contact_generation;break;
        case PauseFault::wait:++f.flip_wait_generation;break;
        case PauseFault::flip:f.flip_id=1;break;
        case PauseFault::native_off:live.words[0]=f.stance_and_push=0;break;
        case PauseFault::no_wheels:live.words[1]=f.contacts=0;break;
        case PauseFault::extra_step:++f.physics_step;break;
        default:break;
        }
        if(fault==PauseFault::publication_actor)fixture::gesture_permitted=false;
        if(fault==PauseFault::no_step) {++f.physics_step;f.sampled_at=stamp;}
        else fixture::step(tick(stamp),30);
        fixture::gesture_permitted=true;
        // Luau polls control 12 between the valid publication and the
        // next physical sample. A missing witness cancels the old push.
        const auto witness=[&](std::uint64_t when) {
            const auto receipt=program::press("test",12,0,false,tick(when));
            return receipt && receipt->current.valid && !receipt->capture.origin.valid &&
                !receipt->capture.push_permitted && receipt->push_lease_owner==f.owner_generation;
        };
        if(positive) {
            check(witness(stamp),"read between publication and pad preserves only the existing push");
            check(witness(stamp+1),"a second read must not consume the proof");
            const auto wrong=program::press("test",13,0,false,stamp+1);
            const auto ordered=program::press("test",12,0,false,stamp+1,true);
            check(wrong && !wrong->push_lease_owner && ordered && !ordered->push_lease_owner,
                  "only ordinary control 12 reads may see the lease owner");
        }
        if(fault==PauseFault::no_step || fault==PauseFault::no_mask ||
           fault==PauseFault::publication_actor || fault==PauseFault::early_publication ||
           fault==PauseFault::gap_cancel || fault==PauseFault::gap_renew ||
           fault==PauseFault::owner || fault==PauseFault::selection || fault==PauseFault::contact)
            check(!witness(stamp),"no witness without the exact correlated publication");
        if(fault==PauseFault::early_publication)check(!mask_x(),"mask cannot complete after publication");
        if(fault==PauseFault::repeated_publication)fixture::step(tick(stamp+1),30);
        if(fault==PauseFault::post_cancel)check(push(false,stamp),"post-publication release");
        if(fault==PauseFault::post_renew)check(!push(true,stamp) && !push(true,stamp+1),"no renewal before clean poll");
        if(fault==PauseFault::unconfirmed)live.state=0;
        if(fault==PauseFault::actor)fixture::gesture_permitted=false;
        if(fault==PauseFault::neutral)pad.left_y=0;
        if(fault==PauseFault::button)pad.buttons=0x8000;
        if(fault==PauseFault::trigger)pad.left_trigger=1;
        if(fault==PauseFault::right)pad.right_y=9000;
        if(fault==PauseFault::steering)pad.left_x=1;
        if(fault==PauseFault::post_cancel || fault==PauseFault::post_renew ||
           fault==PauseFault::repeated_publication || fault==PauseFault::unconfirmed ||
           fault==PauseFault::delay || fault==PauseFault::actor || fault==PauseFault::expired)
            check(!witness(next),"revoked, changed or expired pause is not readable");
        poll(next);
        if(fault==PauseFault::resumed_actor)fixture::gesture_permitted=false;
        check(mask_x()==positive,"first fully supported poll resumes the interrupted push only on complete proof");
        fixture::gesture_permitted=true;pad=forward;
        if(fault==PauseFault::release_after)pad.left_y=0;
        if(fault==PauseFault::renewal_after)check(push(true,next+1),"clean script renewal");
        if(fault==PauseFault::unconfirmed)live.state=100;
        poll(gap_at+8);
        check(mask_x()==(positive && fault!=PauseFault::release_after),"lost evidence or released stick cannot revive X");
        if(fault==PauseFault::none && positive) {
            for(const unsigned offset:{12u,started?16u:18u,20u,24u,28u,32u}) {
                if(started && !lost_push && offset==28u)pad.left_y=-1;
                poll(gap_at+offset);
                check(mask_x()==(!started || lost_push || offset<28u),"match recorded stick intent through the next tick");
            }
            pad=forward;
            poll(gap_at+36);
            check(mask_x()==(!started || lost_push),"forward after neutral cannot resurrect the earlier hold");
        }
        poll(gap_at+41);
        check(mask_x()==(fault==PauseFault::renewal_after),"only a fresh valid renewal extends the original lease");
        fixture::diagnostic_active=false;program::cancel_all();
    }
    // A script read, native publication and pad mask can race in either order.
    // Only a live previously delivered lease gets a read-only owner token.
    for(const auto hz:{30u,60u,120u})for(unsigned stage_index=0;stage_index<9;++stage_index) {
        setup_ground();
        const std::uint64_t start_push=219000;
        auto& track=fixture::observed;
        track.sampled_at=start_push;track.flip_id=-1;
        fixture::diagnostic_active=true;
        auto& pad_sample=fixture::diagnostic_sample;
        pad_sample={true,100,1,{0,0xc000}};
        fixture::diagnostic_clock=start_push;
        auto rolling_pad=up;
        rolling_pad.left_y=31998;
        check(program::configure("test",launch,start_push).empty(),"script push configures");
        program::observe(0,up,start_push,true);
        const auto observe_push=[&](std::uint64_t at) {
            fixture::diagnostic_clock=start_push+at;
            program::observe(0,rolling_pad,start_push+at,true);
        };
        const auto emit_push=[&]() {
            auto outgoing=rolling_pad;
            program::mask(0,outgoing);
            return (outgoing.buttons&0x4000u)!=0;
        };
        const auto read_push=[&]() {
            return program::press("test",12,0,false,fixture::diagnostic_clock);
        };
        observe_push(1);
        check(program::hold("test",program::Hold::push,true,start_push+1).empty() && emit_push(),"existing push emitted");
        auto observation=read_push();
        check(observation && !observation->push_lease_owner,"ordinary read has no pending lease");
        const auto dt=1000u/hz;
        fixture::diagnostic_clock=start_push+dt-2;
        pad_sample.words[0]=0x40;
        observation=read_push();
        check(observation && !observation->current.valid && observation->capture.origin.valid &&
            observation->push_lease_owner==track.owner_generation,"early live rise cannot erase a held push");
        if(stage_index==1) {
            check(!program::hold("test",program::Hold::push,true,fixture::diagnostic_clock).empty(),
                "read before rising bit cannot renew it");
        }
        observe_push(dt-1);
        observation=read_push();
        check(observation && !observation->capture.origin.valid && !observation->capture.push_permitted &&
            observation->push_lease_owner==track.owner_generation,"script read between observe and mask");
        check(emit_push(),"pending mask reaches pad");
        if(stage_index==2)program::hold("test",program::Hold::push,false,fixture::diagnostic_clock);
        if(stage_index==3)fixture::gesture_permitted=false;
        if(stage_index==4)pad_sample.words[1]=0x4000;
        if(stage_index==5)pad_sample.words[0]=0;
        if(stage_index==6)++track.owner_generation;
        if(stage_index==7)fixture::diagnostic_clock=start_push+101;
        if(stage_index==8)pad_sample.state=401;
        observation=read_push();
        if(stage_index>=2) {
            check(!observation || !observation->push_lease_owner,"no lease witness after invalidation");
            program::hold("test",program::Hold::push,false,fixture::diagnostic_clock);
        } else {
            check(observation && observation->push_lease_owner==track.owner_generation,"durable witness");
            const auto unrelated=program::press("test",14,0,false,fixture::diagnostic_clock);
            check(unrelated && !unrelated->push_lease_owner,"no witness on unrelated query");
            track.stance_and_push|=0x40;
            ++track.action_generation;
            fixture::step(start_push+dt,hz);
            fixture::diagnostic_clock=start_push+dt;
            observation=read_push();
            check(observation && observation->current.valid && !observation->capture.origin.valid &&
                observation->push_lease_owner==track.owner_generation,"publication before next capture keeps the witness");
            check(!program::hold("test",program::Hold::push,true,start_push+dt).empty(),
                "no renewal on invalid capture after publication");
            observe_push(dt+1);
            observation=read_push();
            check(observation && !observation->push_lease_owner && emit_push(),"adjacent capture normalizes immediately");
            observe_push(101);
        }
        check(!emit_push(),"neither refusal nor hold witness extends the old deadline");
        fixture::gesture_permitted=true;program::cancel_all();fixture::diagnostic_active=false;
    }
    // AC321 to AC324. The live state reads as blank for under a millisecond
    // several times a second. A script tick that landed on one let go of X until
    // the next tick, 28 ms later, and the push that followed came out weak.
    for(const unsigned pushing:{0u,0x40u})for(unsigned tick=0;tick<3;++tick)for(unsigned fault=0;fault<9;++fault) {
        setup_ground();
        auto& track=fixture::observed;
        track.stance_and_push=pushing;fixture::step(219900);
        fixture::diagnostic_active=true;
        const auto rolling=decltype(fixture::diagnostic_sample){true,100,1,{pushing,0xc000}};
        fixture::diagnostic_sample=rolling;fixture::diagnostic_clock=219900;
        auto guarded=launch;guarded.stick_push=true;
        check(program::configure("test",guarded,219900).empty(),"held push configures");
        program::observe(0,up,219900,true);
        auto pad=up;pad.left_y=31998;
        const auto poll=[&](std::uint64_t at){fixture::diagnostic_clock=at;program::observe(0,pad,at,true);};
        const auto emit=[&](){auto packet=pad;program::mask(0,packet);return (packet.buttons&0x4000u)!=0;};
        const auto renew=[&](std::uint64_t at){fixture::diagnostic_clock=at;return program::hold("test",program::Hold::push,true,at).empty();};
        poll(219901);
        check(renew(219901) && emit(),"the held push is out");
        poll(219905);check(emit(),"and still out a poll later");
        // The blank: at the script's read, at its renewal, or at both.
        fixture::diagnostic_clock=219906;
        auto& live=fixture::diagnostic_sample;
        live.state=0;live.words={0,0};
        if(fault==1)live.words[1]=0x4000;              // one truck really is up
        if(fault==2)live.state=201;                    // a real jump
        if(fault==3)live.crouch_mode=2;                // a real crouch
        if(fault==4)++track.owner_generation;          // another skater
        if(fault==5)fixture::gesture_permitted=false;
        bool kept=true;
        if(tick!=1) {
            const auto read=program::press("test",12,0,false,219906);
            kept=read && read->push_lease_owner==track.owner_generation;
            check(!read || (!read->current.valid),"a blank is never an action");
            if(!kept)program::hold("test",program::Hold::push,false,219906); // What the script does then.
        }
        if(tick!=0)check(!renew(219906),"a blank renews nothing");
        if(fault==6)program::hold("test",program::Hold::push,false,219906);
        fixture::diagnostic_sample=rolling;fixture::gesture_permitted=true;
        if(fault==7)pad.left_y=0;
        if(fault==4) {program::cancel_all();fixture::diagnostic_active=false;continue;}
        poll(219909);
        const bool out=emit();
        const bool holds=fault==0 || fault==8;
        if(tick!=1 && fault<6)check(kept==holds,"only a blank keeps the read's lease");
        check(out==holds,holds?"X stays down across a blank script tick":"anything real still lets go of X");
        if(fault==8) {
            // The lease was not made longer: the renewal at 219901 still ends it.
            fixture::step(219999);poll(219999);emit();
            fixture::step(220002);poll(220002);
            check(!emit(),"a blank never extends the push");
        }
        program::cancel_all();fixture::diagnostic_active=false;
    }
    setup_ground();
    check(program::configure("test",launch,220000).empty(),"native push uses the same existing output reservation");
    program::observe(0,up,220000,true);
    check(program::hold("test",program::Hold::push,true,220001).empty(),"supported ground admits a bounded native push");
    masked=up;program::mask(0,masked);
    check(masked.buttons==0x4000 && !masked.right_y,"native push supplies stock X without changing sticks or velocity");
    check(!program::hold("other",program::Hold::push,true,220001).empty(),"foreign plugin cannot renew the push");
    check(program::hold("other",program::Hold::push,false,220001).empty(),"foreign release remains harmless");
    masked=up;program::mask(0,masked);check(masked.buttons==0x4000,"foreign release cannot cancel the owner");
    fixture::observed.stance_and_push=0x40;fixture::observed.contacts=0x4000;fixture::step(220017);
    program::observe(0,up,220017,true);masked=up;program::mask(0,masked);
    check(masked.buttons==0x4000,"native pushing retains its measured one-truck recovery");
    program::observe(0,a_down,220018,true);masked=a_down;program::mask(0,masked);
    check(!masked.buttons && masked.right_y==32767,"original A interrupts this owned native push into a real Nollie setup");
    fixture::observed.stance_and_push=0;fixture::step(220034);
    program::observe(0,a_down,220034,true);masked=a_down;program::mask(0,masked);
    check(masked.right_y==32767,"ending the owned native push does not cancel its crouch");
    fixture::observed.contacts=0xc000;fixture::step(220051);
    program::observe(0,up,220052,true);masked=up;program::mask(0,masked);
    check(masked.right_y==32767,"the setup keeps two steps of its own after the push");
    fixture::step(220068);program::observe(0,up,220068,true);masked=up;program::mask(0,masked);
    check(masked.right_y==-32767,"normal two-truck recovery releases the original owned Nollie");
    // AC10 delivered A 192 ms after the last owned X packet while the native
    // push was still active. The output lease is not the native action lifetime.
    for(const unsigned rate:{30u,60u,120u})for(const auto pop:{program::Action::ollie,program::Action::nollie})
    for(unsigned scenario=0;scenario<7;++scenario) {
        program::cancel_all();setup_ground();
        const std::uint64_t base=224000;
        auto deferred=launch;deferred.rules[0].action=program::Action::select_held;
        check(program::configure("test",deferred,base).empty(),"delayed native push handoff configures");
        program::observe(0,up,base,true);
        if(scenario!=1) {
            check(program::hold("test",program::Hold::push,true,base+1).empty(),"the original push has output authority");
            masked=up;program::mask(0,masked);
            check(masked.buttons==0x4000,"the original push reached the native packet");
            check(program::hold("test",program::Hold::push,false,base+2).empty(),"release output without inventing native completion");
        }
        // AC279: from a standstill the game starts the push up to 550 ms after X.
        const unsigned end=scenario==3?600u:scenario==2?760u:scenario==6?580u:192u;
        const unsigned native_push_begin=scenario==2?710u:scenario==6?540u:120u;
        for(unsigned offset=1000/rate;offset<end;offset+=1000/rate) {
            fixture::observed.stance_and_push=offset>=native_push_begin?0x40u:0u;
            fixture::observed.contacts=offset>=native_push_begin?0x4000u:0xc000u;
            fixture::step(base+offset,rate);
            program::observe(0,up,base+offset,true);masked=up;program::mask(0,masked);
            check(!masked.buttons,"native ownership evidence never renews an expired push output");
        }
        if(scenario==4) {
            auto conflicting=up;conflicting.right_y=10000;
            program::observe(0,conflicting,base+end-1,true);
        }
        if(scenario==5) {
            fixture::observed.state=103;fixture::step(base+end-1,rate);
            fixture::observed.state=100;
        }
        fixture::observed.stance_and_push=0x40;fixture::observed.contacts=0x4000;
        fixture::step(base+end,rate);program::observe(0,a_down,base+end,true);
        const auto pending=program::status("test");
        if(scenario==0 || scenario==3 || scenario==6) {
            check(pending->gesture.phase==program::GestureDelivery::Phase::awaiting,
                "a continuous owned native push admits original A after the output lease ends");
            check(program::decide("test",{pending->gesture.press_sequence,0,pending->decision_dependency,0,pop},
                base+end+1).empty(),"Lua selects the exact original normal or Nollie command");
            masked=a_down;program::mask(0,masked);
            check(masked.right_y==(pop==program::Action::nollie?32767:-32767),
                "the selected launch produces native crouch output");
        } else {
            check(pending->gesture.phase==program::GestureDelivery::Phase::unavailable,
                "an unowned or expired native push cannot inherit launch admission");
        }
    }
    program::cancel_all();setup_ground();
    check(program::configure("test",launch,221000).empty(),"expiry fixture configures");
    program::observe(0,up,221000,true);
    check(program::hold("test",program::Hold::push,true,221001).empty(),"expiry fixture renews");
    program::observe(0,up,221101,true);masked=up;program::mask(0,masked);
    check(!masked.buttons,"stalled Lua cannot hold native push beyond its 100ms output lease");
    check(!program::hold("test",program::Hold::push,true,221201).empty(),"stale physical capture cannot renew a native hold");
    for(unsigned conflict=0;conflict<5;++conflict) {
        program::cancel_all();setup_ground();
        check(program::configure("test",launch,222000).empty(),"conflict fixture configures");
        program::observe(0,up,222000,true);program::hold("test",program::Hold::push,true,222001);
        masked=up;program::mask(0,masked);
        auto other=up;
        if(conflict==0)other.right_y=10000;
        if(conflict==1)other.left_trigger=1;
        if(conflict==2)other.buttons=0x2000;
        if(conflict==3)fixture::action_published=false;
        if(conflict==4)fixture::gesture_permitted=false;
        program::observe(0,other,222002,true);masked=other;program::mask(0,masked);
        check(!(masked.buttons&0x4000),"balance preparation, physical conflicts, missing observation or native interlock revoke push");
        check(!program::hold("test",program::Hold::push,true,222003).empty(),"conflicting capture cannot renew native push");
        fixture::gesture_permitted=true;
    }
    program::cancel_all();setup_ground();fixture::observed.contacts=0x4000;
    check(program::configure("test",launch,223000).empty(),"unrelated one-truck fixture configures");
    program::observe(0,up,223000,true);program::observe(0,a_down,223001,true);
    check(program::status("test")->gesture.phase==program::GestureDelivery::Phase::unavailable,
        "an unrelated one-truck state cannot inherit push-to-launch permission");
    program::release("test");masked=a_down;
    check(!program::mask(0,masked) && masked==a_down,"program release restores the original physical packet");
    for(const int pop_id:{1,16})for(unsigned scenario=0;scenario<5;++scenario) {
        program::cancel_all();fixture::action_published=fixture::gesture_permitted=true;
        skater_control::State native;
        const auto base=230000u+scenario*1000u+static_cast<unsigned>(pop_id)*10000u;
        const auto publish=[&](std::uint64_t at,unsigned state,int id,unsigned stance,unsigned contacts) {
            skater_control::Sample sample{true,state,state>=200?2u:1u};
            sample.words[0]=stance;sample.words[1]=contacts;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,id,6},false,1.0f/60.0f);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.0f/60.0f,false});
        };
        publish(base,100,-1,0,0xc000);
        auto combined=launch;combined.rules[0].action=pop_id==16?program::Action::nollie:program::Action::ollie;
        auto follow=definition().rules[0];follow.pattern.required_tags=2;follow.after_release=true;
        follow.pattern.window_ms=300;combined.rules.push_back(follow);
        check(program::configure("test",combined,base).empty(),"native push-to-pop producer fixture configures");
        program::observe(0,up,base,true);
        check(program::hold("test",program::Hold::push,true,base+1).empty(),"same owner renews its stock push");
        masked=up;program::mask(0,masked);
        publish(base+17,100,-1,0x40,0x4000);
        program::observe(0,up,base+17,true);masked=up;program::mask(0,masked);
        program::observe(0,a_down,base+18,true);masked=a_down;program::mask(0,masked);
        check(masked.right_y==(pop_id==16?32767:-32767),"an owned native kick admits the requested physical crouch");
        const unsigned stance=scenario==0?0x40u:scenario==2?0x20u:0u;
        publish(base+34,103,pop_id,stance,scenario==4?0x4000u:0xc000u);
        program::observe(0,a_down,base+34,true);
        if(scenario==3)publish(base+35,103,pop_id,0x40,0xc000); // Another push cannot borrow the hold.
        if(scenario==4)publish(base+235,103,pop_id,0,0x4000); // Recovery is not indefinite balance support.
        const auto at=base+(scenario==4?236u:36u);
        const auto before=fixture::requests;
        program::observe(0,up,at,true);masked=up;program::mask(0,masked);
        program::observe(0,down,at+1,true);
        // The crouch keeps two steps of its own before the flick.
        for(const unsigned step:{5u,9u,13u}) {
            publish(at+step,103,pop_id,scenario==2?0x20u:0u,scenario==4?0x4000u:0xc000u);
            program::observe(0,down,at+step,true);masked=down;program::mask(0,masked);
        }
        publish(at+17,200,pop_id,scenario==2?0x20u:0u,0);
        program::observe(0,down,at+17,true);
        check(fixture::requests==before+(scenario<2?1u:0u),
            "only the same push ending once can hand its pop and original X to the native airborne flip");
        if(scenario<2)check(fixture::selection==(pop_id==16?17:2),
            "owned push recovery preserves the real normal or Nollie flip identity");
    }
    program::cancel_all();
    setup_ground();
    // AC11: the native pop selection precedes crouch departure by several
    // original 30 Hz publications. Replay that lifecycle, not immediate AIR.
    for(const int pop_id:{1,16})for(unsigned publication_gap=0;publication_gap<4;++publication_gap) {
        program::cancel_all();fixture::action_published=fixture::gesture_permitted=true;
        skater_control::State native;
        const std::uint64_t base=290000;
        const auto publish=[&](unsigned offset,unsigned replay_state,unsigned mode,int id,unsigned stance,unsigned contacts) {
            skater_control::Sample sample{true,replay_state,mode};
            sample.words[0]=stance;sample.words[1]=contacts;
            fixture::observed=native.observe(base+offset,{1,2,3,4,5},sample,{true,id,6},false,1.0f/30.0f);
            if(publication_gap==3 && replay_state==200)++fixture::observed.owner_generation;
            if(fixture::listener && !(publication_gap>=2 && replay_state==200))
                fixture::listener({fixture::rider,{}, {},fixture::observed,base+offset,1.0f/30.0f,false});
        };
        publish(0,100,1,-1,0,0xc000);
        auto combined=launch;combined.rules[0].action=program::Action::select_held;
        auto follow=definition().rules[0];follow.pattern.required_tags=2;follow.after_release=true;
        follow.pattern.window_ms=300;combined.rules.push_back(follow);
        check(program::configure("test",combined,base).empty(),"retained native departure replay configures");
        program::observe(0,up,base,true);
        check(program::hold("test",program::Hold::push,true,base+1).empty(),"replay delivers its own push");
        masked=up;program::mask(0,masked);
        publish(33,100,1,-1,0x40,0xc000);program::observe(0,a_down,base+34,true);
        const auto replay_gesture=program::status("test")->gesture;
        const program::Decision decision{replay_gesture.press_sequence,0,replay_gesture.press_sequence,0,
            pop_id==16?program::Action::nollie:program::Action::ollie};
        check(program::decide("test",decision,base+35).empty(),"replay selects the original launch");
        masked=a_down;program::mask(0,masked);
        const auto before=fixture::requests;
        for(unsigned frame=2;frame<=18;++frame) {
            const unsigned at=frame*33;
            const unsigned replay_state=at<396?100u:at<495?103u:at<528?200u:201u;
            const unsigned mode=at<330?1u:at<528?0u:2u;
            const int id=at<330?-1:pop_id;
            const unsigned contacts=at<66?0x8000u:at<429?0xc000u:at<495?0x4000u:0u;
            publish(at,replay_state,mode,id,0,contacts);
            const auto pad=at<297?a_down:at<330?up:at<429?down:up;
            if(publication_gap==1 && replay_state==200)fixture::action_published=false;
            program::observe(0,pad,base+at,true);masked=pad;program::mask(0,masked);
            if(replay_state==200 && publication_gap) {
                fixture::action_published=true;
                if(publication_gap>=2)
                    fixture::listener({fixture::rider,{}, {},fixture::observed,base+at,1.0f/30.0f,false});
                program::observe(0,pad,base+at+1,true);masked=pad;program::mask(0,masked);
            }
        }
        check(fixture::requests==before+(publication_gap==3?0u:1u),
            "only the original owner's native departure may retain its ascending follow-up");
        if(publication_gap!=3)check(fixture::selection==(pop_id==16?17:2),
            "replayed follow-up preserves native launch identity");
    }
    program::cancel_all();setup_ground();
    check(program::configure("test",launch,300000).empty(),"physics interval fixture configures");
    const auto initial_cursor=program::status("test")->physics_cursor;
    auto page=program::steps("test",std::nullopt,300000);
    check(page && page->state==program::StepPage::State::baseline && page->cursor==initial_cursor && !page->count,
        "new physics readers subscribe without implicit history replay");
    check(!program::steps("other",initial_cursor,300000),"foreign plugins cannot read the owned interval stream");
    input::PadOutput interval_pad=up;interval_pad.left_y=-23456;interval_pad.right_trigger=17;
    program::observe(0,interval_pad,300001,true);
    fixture::step(300017,60);
    page=program::steps("test",initial_cursor,300018);
    check(page && page->state==program::StepPage::State::ready && page->count==1 && !page->lost &&
        page->rows[0].frame.physics_step==fixture::observed.physics_step && page->rows[0].seconds==1.0f/60 &&
        page->rows[0].input.known && page->rows[0].input.at==300001 && page->rows[0].input.pad==interval_pad &&
        page->rows[0].input.controls.available && page->rows[0].input.controls.buttons==2 &&
        page->rows[0].input.controls.direction==2,
        "original physics dt and earlier physical input travel together without synthetic replacements");
    const auto first_cursor=page->cursor;
    fixture::listener({fixture::rider,{}, {},fixture::observed,300017,1.0f/60,false});
    check(program::steps("test",first_cursor,300018)->count==0,"duplicate publication never creates another dynamics interval");
    interval_pad.left_y=12345;program::observe(0,interval_pad,300050,true);
    fixture::step(300034,60);
    page=program::steps("test",first_cursor,300051);
    check(page && page->count==1 && !page->rows[0].input.known,
        "a controller capture newer than a delayed physics dispatch cannot be attributed to that interval");
    auto foreign=initial_cursor;foreign.session++;
    check(program::steps("test",foreign,300051)->state==program::StepPage::State::reset,
        "a cursor cannot borrow a different native action session");
    auto ahead=first_cursor;ahead.after+=10000;
    check(program::steps("test",ahead,300051)->state==program::StepPage::State::ahead,
        "future physics cursors are explicit rather than silently baselined");
    for(unsigned i=0;i<300;++i)fixture::step(300060+i*17,60);
    page=program::steps("test",initial_cursor,305143);
    check(page && page->state==program::StepPage::State::ready && page->count==32 && page->lost==46,
        "bounded physics history reports exact overflow instead of inventing missing balance time");
    auto cursor=page->cursor;
    std::uint64_t last=page->rows[page->count-1].sequence;unsigned retained=32;
    while((page=program::steps("test",cursor,305143)) && page->count) {
        check(page->lost==0 && page->rows[0].sequence==last+1,"paged physics reads preserve original order and identity");
        retained+=static_cast<unsigned>(page->count);last=page->rows[page->count-1].sequence;cursor=page->cursor;
    }
    check(retained==256,"all and only retained physics intervals can be drained");
    check(program::configure("test",launch,305144).empty(),"same plugin can deliberately replace its program");
    check(program::steps("test",cursor,305144)->state==program::StepPage::State::reset,
        "same-owner replacement invalidates old physics history even when the actor session is retained");
    program::cancel_all();
    check(!program::steps("test",cursor,305145),"unload exposes no stale balance intervals");
    // Motion belongs to original physics publication, never a later client poll.
    for(unsigned rate:{30u,60u,120u}) {
        program::cancel_all();setup_ground();
        auto motion_definition=launch;
        const auto base=310000u+rate*100u;
        check(program::configure("test",motion_definition,base).empty(),"default motion fixture configures");
        auto motion_cursor=program::status("test")->physics_cursor;
        const auto reads_before=fixture::motion_reads;
        fixture::step(base+1,rate);
        auto motion_page=program::steps("test",motion_cursor,base+2);
        check(fixture::motion_reads==reads_before && !motion_page->rows[0].motion.known,
            "programs without motion opt-in do not add native geometry reads");
        motion_definition.observe_motion=true;
        check(program::configure("test",motion_definition,base+3).empty(),"original motion observation opts in");
        motion_cursor=program::status("test")->physics_cursor;
        fixture::step(base+4,rate);
        motion_page=program::steps("test",motion_cursor,base+5);
        check(motion_page && motion_page->count==1 && motion_page->rows[0].motion.known &&
            motion_page->rows[0].motion.board_position==fixture::motion_position &&
            motion_page->rows[0].motion.root_known &&
            motion_page->rows[0].motion.root_position==std::array<float,3>{44,55,66} &&
            motion_page->rows[0].motion.velocity==fixture::motion_velocity &&
            motion_page->rows[0].motion.board_up==std::array<float,3>{0,1,0} &&
            motion_page->rows[0].seconds==1.0f/static_cast<float>(rate) &&
            fixture::motion_reads==reads_before+1,
            "motion and exact dt come from the same original physics callback");
        fixture::motion_position[0]=99;
        program::observe(0,up,base+6,true);
        fixture::listener({fixture::rider,{}, {},fixture::observed,base+4,1.0f/static_cast<float>(rate),false});
        motion_page=program::steps("test",motion_cursor,base+7);
        check(motion_page->rows[0].motion.board_position[0]==11 && fixture::motion_reads==reads_before+1,
            "client input, repeated reads and duplicate dispatch cannot replace recorded geometry");
        fixture::motion_position[0]=11;
        for(unsigned root_case=0;root_case<2;++root_case) {
            motion_cursor=motion_page->cursor;
            fixture::root_missing=root_case==0;fixture::root_nonfinite=root_case==1;
            fixture::step(base+8+root_case,rate);
            motion_page=program::steps("test",motion_cursor,base+10+root_case);
            check(motion_page && motion_page->count==1 && motion_page->rows[0].motion.known &&
                !motion_page->rows[0].motion.root_known &&
                motion_page->rows[0].motion.board_position==fixture::motion_position,
                "missing root stays unknown without substituting the board reference");
        }
        fixture::root_missing=fixture::root_nonfinite=false;
        for(unsigned motion_case=0;motion_case<5;++motion_case) {
            motion_cursor=motion_page->cursor;
            fixture::motion_missing=motion_case==0;
            fixture::motion_available=motion_case!=1;
            fixture::motion_state_mismatch=motion_case==2;
            if(motion_case==3)fixture::motion_velocity[0]=std::numeric_limits<float>::quiet_NaN();
            fixture::motion_owner_changed=motion_case==4;
            fixture::step(base+12+motion_case,rate);
            motion_page=program::steps("test",motion_cursor,base+17+motion_case);
            check(motion_case==4 ? !motion_page :
                (motion_page && motion_page->count==1 && !motion_page->rows[0].motion.known),
                "unavailable motion is unknown and a replaced native owner cannot read the stream");
            fixture::motion_missing=false;fixture::motion_available=true;fixture::motion_state_mismatch=false;
            fixture::motion_velocity[0]=4;fixture::motion_owner_changed=false;fixture::rider={1,2,3,4,5};
        }
        program::cancel_all();
        const auto stopped_reads=fixture::motion_reads;
        fixture::step(base+30,rate,true);
        check(fixture::motion_reads==stopped_reads && !program::steps("test",motion_cursor,base+31),
            "OFF revokes motion observation and retained access");
    }
    // Retain live publication as separate evidence, never as a new input frame.
    for(unsigned rate:{30u,60u,120u})for(unsigned fault=0;fault<20;++fault) {
        program::cancel_all();setup_ground();
        if(fault==19) {
            fixture::observed.state=201;fixture::observed.mode=2;fixture::observed.contacts=0;
            fixture::observed.airborne=true;fixture::observed.airborne_episode=1;
        }
        auto definition=launch;definition.observe_motion=definition.observe_contacts=true;
        const auto at=320000u+rate*20u+fault*200u;
        check(program::configure("test",definition,at-1).empty(),"publication fixture configures owned observations");
        const auto publication_cursor=program::status("test")->physics_cursor;
        fixture::publication_available=fault!=3;fixture::publication_reads=0;fixture::publication_fault=fault;
        fixture::publication_at=at+(fault>=15?1:0);
        const auto& original_frame=fixture::observed;
        fixture::publication_value={true,original_frame.state,original_frame.mode,{}};
        fixture::publication_value.words[0]=original_frame.stance_and_push;
        fixture::publication_value.words[1]=original_frame.contacts;
        if(fault==1 || fault==11)fixture::publication_value.state=103;
        if(fault==2)fixture::publication_value.words[1]=0x8000;
        fixture::motion_state_override=fault==1?103u:fault==19?100u:0u;
        if(fault==19) {
            fixture::publication_value.state=100;fixture::publication_value.crouch_mode=1;
            fixture::publication_value.words[1]=0xc000;
        }
        fixture::root_missing=fault==9;
        if(fault==10)fixture::motion_velocity[0]=std::numeric_limits<float>::quiet_NaN();
        auto& contact=contact_fixture::value;contact={};contact.known=true;contact.publication=77;
        contact.sampled_at=at+(fault>=15?1:0);contact.seconds=1.f/static_cast<float>(rate);
        contact.state=contact.state_after=fixture::publication_value.state;
        if(fault==16)++contact.state;
        if(fault==17)contact.seconds*=2;
        if(fault==18)++contact.sampled_at;
        fixture::step(at,rate);
        auto publication_page=program::steps("test",publication_cursor,at+1);
        check(publication_page && publication_page->count==1,"publication records exactly one original interval");
        const auto& row=publication_page->rows[0];const auto& publication=row.publication;
        check(publication.known==(fault<3 || fault>=15),"unknown, expired, changing or unrelated publication is refused");
        check(row.frame==fixture::observed && row.frame.sampled_at==at,
            "live publication never replaces original physics/input context");
        if(fault<3) {
            const auto mismatch=fault==1?32u:fault==2?128u:0u;
            check(publication.at==at && publication.mismatches==mismatch &&
                publication.state==fixture::publication_value.state && publication.motion.root_known &&
                publication.support.known && publication.support.publication==77,
                "live state, exact mismatch and completed support are retained separately");
            check(row.motion.known==(fault!=1) && row.contacts.known==(fault!=1),
                "body-state mismatch never enters canonical motion or contact admission");
        }
        if(fault>=15) {
            check(publication.at==at+1 && publication.support.known==(fault==15 || fault==19) &&
                !row.contacts.known && row.frame.sampled_at==at,
                "later completed support retains its own time and never becomes original-step contact");
        }
        if(fault==19)
            check(publication.state==100 && publication.mismatches==224 && row.frame.airborne &&
                row.frame.state==201 && !row.motion.known,
                "original AIR and live supported ground remain distinct through landing publication");
        const auto reads=fixture::publication_reads;
        (void)program::steps("test",publication_cursor,at+2);
        check(fixture::publication_reads==reads,"client replay performs no new native publication read");
        fixture::publication_available=false;fixture::publication_fault=0;
        fixture::motion_state_mismatch=fixture::root_missing=false;fixture::motion_state_override=0;fixture::motion_velocity[0]=4;
        contact_fixture::value={};
        program::cancel_all();
    }
    for(float delta:{0.f,8*std::numeric_limits<float>::epsilon(),9*std::numeric_limits<float>::epsilon()})
        check(simulation_time::same_step(.03125f,.03125f+delta)==
            (delta<=8*std::numeric_limits<float>::epsilon()),
            "native timestep comparison retains the accepted float tolerance boundary");
    for(float invalid_step:{0.f,-.01f,1.01f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()})
        check(!simulation_time::same_step(.03125f,invalid_step),"invalid timesteps cannot corroborate native contacts");
    // The shared producer is tested separately with actual native reads.
    // Here verify program ownership and original interval retention.
    for(unsigned rate:{30u,60u,120u}) {
        program::cancel_all();setup_ground();
        auto contact_definition=launch;
        const auto base=330000u+rate*100u;
        check(program::configure("test",contact_definition,base).empty(),"contact opt-out configures");
        auto contact_cursor=program::status("test")->physics_cursor;
        const auto reads=contact_fixture::reads;
        fixture::step(base+1,rate);
        auto contacts_page=program::steps("test",contact_cursor,base+2);
        check(contact_fixture::active.empty() && contact_fixture::reads==reads &&
            !contacts_page->rows[0].contacts.known,"opt-out performs no contact subscription or read");
        contact_definition.observe_contacts=true;
        contact_fixture::ready=false;
        check(!program::configure("test",contact_definition,base+3).empty() && program::status("test") &&
            contact_fixture::active.empty(),"unavailable contacts preserve working prior program");
        contact_fixture::ready=true;
        check(program::configure("test",contact_definition,base+4).empty() &&
            contact_fixture::active.size()==1,"opt-in owns one independent contact subscription");
        contact_cursor=program::status("test")->physics_cursor;
        auto& data=contact_fixture::value;data={};data.known=true;data.publication=17;
        data.sampled_at=base+4;data.seconds=simulation_time::step_seconds(rate);
        data.state=data.state_after=100;data.count=1;data.contacts[0].point={1,2,3};
        fixture::step(base+5,rate);
        contacts_page=program::steps("test",contact_cursor,base+6);
        check(contacts_page->count==1 && contacts_page->rows[0].contacts.known &&
            contacts_page->rows[0].contacts.publication==17 && contacts_page->rows[0].contacts.sampled_at==base+4 &&
            contacts_page->rows[0].contacts.contacts[0].point==std::array<float,3>{1,2,3},
            "history retains original publication and native quantized timestep without retagging");
        data.contacts[0].point={9,9,9};
        check(program::steps("test",contact_cursor,base+7)->rows[0].contacts.contacts[0].point[0]==1 &&
            contact_fixture::reads==reads+1,"client reads neither resample nor replace retained contacts");
        for(unsigned fault=0;fault<5;++fault) {
            contact_cursor=contacts_page->cursor;
            data.known=fault!=0;data.state=fault==1?103:100;data.state_after=fault==2?103:100;
            data.seconds=fault==3?.5f:1.f/static_cast<float>(rate);
            data.sampled_at=fault==4?base+100:base+4;
            fixture::step(base+8+fault,rate);
            contacts_page=program::steps("test",contact_cursor,base+13+fault);
            check(!contacts_page->rows[0].contacts.known,"unknown, changed state, cadence or future contacts remain unknown");
        }
        const auto old_token=*contact_fixture::active.begin();
        contact_fixture::ready=false;
        check(!program::configure("test",contact_definition,base+19).empty() &&
            contact_fixture::active.contains(old_token) && program::status("test")->enabled,
            "failed replacement does not revoke the existing contact subscription");
        contact_fixture::ready=true;
        check(program::configure("test",contact_definition,base+20).empty() &&
            contact_fixture::active.size()==1 && !contact_fixture::active.contains(old_token),
            "reconfigure retires previous contact subscription without inheriting publication");
        if(rate==30)program::cancel_all();
        else if(rate==60)fixture::step(base+21,rate,true);
        else {
            fixture::rider={9,2,3,4,5};fixture::step(base+21,rate);fixture::rider={1,2,3,4,5};
        }
        check(contact_fixture::active.empty() && !program::steps("test",contact_cursor,base+22),
            "OFF, bail and owner replacement release contact subscription and retained access");
    }
    auto projected=definition();
    projected.axis_projection=input::AxisProjection{12800,13057,3,2,false};
    auto& pair=projected.rules[0].pattern;
    pair.count=2;pair.opposed_axis=true;pair.window_ms=450;pair.inclusive_boundary=true;
    pair.steps={input::ControlToken{input::ControlSource::direction,8,input::ControlEdge::press},
        input::ControlToken{input::ControlSource::direction,2,input::ControlEdge::press}};
    for(unsigned scenario=0;scenario<5;++scenario) {
        program::cancel_all();fixture::reset_frame();
        const auto base=400000u+scenario*1000u;
        check(program::configure("test",projected,base).empty(),"projected physical rule configures");
        program::observe(0,up,base,true);
        auto positive=up;positive.left_x=18000;positive.left_y=18000;
        auto negative=up;negative.left_x=30000;negative.left_y=-14000;
        const auto before=fixture::requests;
        program::observe(0,positive,base+10,true);
        positive.left_x=0;program::observe(0,positive,base+20,true);
        const auto terminal=base+(scenario==1?470u:30u);
        if(scenario==4)program::observe(0,up,terminal-1,true);
        program::observe(0,negative,terminal,true);
        check(fixture::requests==before,"shallow diagonal records a direction without a projected action");
        if(scenario==2)program::observe(0,up,terminal+1,true);
        if(scenario==3) {fixture::observed.valid=false;fixture::action_published=false;}
        negative.left_x=18000;
        program::observe(0,negative,terminal+2,true);
        check(fixture::requests==before+((scenario==0 || scenario==2 || scenario==4)?1u:0u),
            "original cone qualification preserves expiry, neutral re-entry and unknown native refusal");
        if(scenario==0) {
            check(program::status("test")->last_input_at==terminal,
                "native delivery retains the original direction timestamp, not later cone qualification time");
            program::observe(0,negative,terminal+3,true);
            check(fixture::requests==before+1,"held projected input cannot repeat the consumed native request");
        }
    }
    program::cancel_all();fixture::reset_frame();
    auto wrong_axis=projected;wrong_axis.axis_projection->horizontal=true;
    check(!program::configure("test",wrong_axis,500000).empty(),"a rule cannot reinterpret an unrelated projection axis");
    for(bool leading:{false,true})for(bool nose:{false,true})for(unsigned rate:{30u,60u,120u}) {
        program::cancel_all();fixture::action_published=fixture::gesture_permitted=true;
        skater_control::State native;
        const auto base=600000u+rate*1000u+(nose?200000u:0u);
        bool fakie{};fixture::body_angle=fixture::board_angle=0;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned contacts,int id=-1) {
            skater_control::Sample sample{true,state,state>=200?2u:1u};sample.words[1]=contacts;sample.words[0]=leading?0x20:0;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,id,6},false,1.f/static_cast<float>(rate),{true,fakie});
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.f/static_cast<float>(rate),false});
        };
        publish(base,100,0xc000);
        auto controlled=launch;controlled.rules.resize(1);controlled.rules[0].action=program::Action::ollie;
        controlled.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        auto balance_rule=projected.rules[0];balance_rule.action=nose?program::Action::balance_front:program::Action::balance_rear;
        balance_rule.pattern.required_tags=2;balance_rule.pattern.priority=5;
        if(nose)std::swap(balance_rule.pattern.steps[0],balance_rule.pattern.steps[1]);
        controlled.rules.push_back(balance_rule);
        auto follow=definition().rules[0];follow.pattern.required_tags=2;follow.after_release=true;
        follow.pattern.window_ms=300;controlled.rules.push_back(follow);
        controlled.capture_triggers=3;
        for(const auto code:std::array<std::int16_t,9>{0,1,2,3,4,6,7,8,9}) {
            program::Rule turn;
            turn.action=(code==1 || code==4 || code==7)?program::Action::balance_turn_backside:
                program::Action::balance_turn_frontside;
            turn.direction=code;turn.pattern.required_tags=8;turn.pattern.priority=2;turn.pattern.window_ms=150;
            turn.pattern.count=1;turn.pattern.steps[0]={input::ControlSource::triggers,1,input::ControlEdge::press};
            controlled.rules.push_back(turn);
        }
        const bool script_turn=rate==60;
        if(script_turn)controlled.support_turn=skater_control::SupportTurnPolicy{1500,150};
        if(script_turn)std::erase_if(controlled.rules,[](const auto& rule) {
            return rule.action==program::Action::balance_turn_backside ||
                rule.action==program::Action::balance_turn_frontside;
        });
        check(program::configure("test",controlled,base).empty(),"Lua-declared balance and launch share one native input owner");
        program::observe(0,up,base,true);
        auto rt=up;rt.right_trigger=255;
        const auto ground_requests=program::status("test")->requests;
        program::observe(0,rt,base,true);masked=rt;program::mask(0,masked);
        check(program::status("test")->requests==ground_requests && !masked.left_x && !masked.left_y &&
            !masked.right_x && !masked.right_y && !masked.right_trigger,
            "ordinary ground trigger cannot borrow a later balance or execute a ground Revert");
        const auto ground_trigger=program::press("test",17,0,false,base);
        check(ground_trigger && !ground_trigger->claimed,
            "ordinary or landing RT remains available to its contextual Lua owner");
        program::observe(0,up,base,true);
        auto first=up;first.left_y=nose?-20000:20000;
        auto terminal_pad=up;terminal_pad.left_x=15000;terminal_pad.left_y=nose?20000:-20000;
        program::observe(0,first,base+1,true);program::observe(0,terminal_pad,base+2,true);
        check(program::status("test")->balance.pending && !program::status("test")->balance.supported,
            "recognition alone cannot report physical balance");
        masked=terminal_pad;program::mask(0,masked);
        check(masked.right_y==(nose?20000:-20000) && !masked.left_y && !masked.left_x,
            "owned entry pressure reserves the original entry diagonal without steering it");
        check(!program::status("test")->balance.supported,"delivered native pressure is not physical support");
        std::uint64_t at=base+2;
        for(unsigned i=1;i<=rate*6;++i) {
            at=base+2+static_cast<std::uint64_t>(i)*1000/rate;
            publish(at,100,nose?0x8000:0x4000);
            auto physical_balance=up;
            if(i==rate*2) {physical_balance.right_x=16000;physical_balance.right_y=-22000;}
            program::observe(0,physical_balance,at,true);
            if(i==rate*2) {
                const auto original_input=program::press("test",12,0,false,at);
                check(original_input && original_input->capture.pad.right_x==16000 &&
                    original_input->capture.pad.right_y==-22000,
                    "camera consumers retain original RS while balance owns native RS delivery");
            }
            check(program::hold("test",program::Hold::balance,true,at,program::status("test")->balance.input_sequence).empty(),"same owner renews its existing balance input");
            masked=up;program::mask(0,masked);
            const auto receipt=program::status("test")->balance;
            if(i==1) {
                const auto retained_trigger=program::press("test",17,ground_trigger->sequence,false,at);
                check(retained_trigger && !retained_trigger->claimed && retained_trigger->released,
                    "entering physical balance cannot retag or consume a prior ground RT");
                const auto claim=program::press("test",17,ground_trigger->sequence,true,at);
                check(claim && claim->claimed,
                    "the original contextual owner can still consume its complete trigger footprint");
            }
            check(receipt.supported && receipt.holding && receipt.episode && masked.right_y==(nose?20000:-20000),
                "original attributed truck contact sustains input beyond the three-second minimum");
        }
        const auto balance_identity=program::status("test")->balance;
        const auto saved_velocity=fixture::motion_velocity;
        for(bool open_hips:{false,true})for(bool backside:{false,true}) {
            const auto started=at+1;
            if(open_hips)fixture::motion_velocity={0,0,4};
            auto turn_pad=rt;turn_pad.left_x=backside?-20000:0;
            const auto requests=program::status("test")->requests;
            program::observe(0,turn_pad,started,true);
            if(script_turn) {
                const auto edge=program::press("test",17,0,false,started);
                check(edge && edge->balance_episode==balance_identity.episode,
                    "script receives the original physical balance episode");
                program::SupportTurnRequest request{17,edge->sequence,started+150,
                    backside?skater_control::RevertSide::backside:skater_control::RevertSide::frontside,
                    false,balance_identity.episode};
                auto wrong=request;wrong.balance_episode+=1;
                check(!program::support_turn("test",wrong,started).empty(),
                    "script cannot replace the original balance episode");
                wrong=request;wrong.reserve=true;
                check(!program::support_turn("test",wrong,started).empty(),
                    "balance input cannot reserve the landing actuator");
                check(!program::support_turn("other",request,started).empty(),
                    "foreign plugin cannot turn another balance owner");
                // Same physical support may advance before the client callback.
                publish(started+1,100,nose?0x8000:0x4000);
                const auto refusal=program::support_turn("test",request,started+1);
                if(!refusal.empty())std::cerr<<"script turn: "<<refusal<<" episode="<<balance_identity.episode
                    <<" current="<<program::status("test")->balance.episode<<" supported="
                    <<program::status("test")->balance.supported<<"\n";
                check(refusal.empty(),"original balanced input admits the existing actuator after an ordinary step");
                check(!program::support_turn("test",request,started+1).empty(),
                    "one script-owned trigger cannot start two turns");
                program::observe(0,turn_pad,started+1,true);
            }
            masked=turn_pad;program::mask(0,masked);
            check(program::status("test")->requests==requests+1 && masked.left_x==((backside!=leading)?32767:-32767) &&
                !masked.left_y && masked.right_y==(nose?20000:-20000) && !masked.right_trigger,
                "original trigger direction chooses the mirrored native turn while retaining supported RS");
            for(unsigned i=1;i<=rate;++i) {
                at=started+static_cast<std::uint64_t>(i)*1000/rate;
                if(i==rate/2)fakie=!fakie;
                constexpr float pi=3.14159265358979323846f;
                const float initial=backside?pi:0;
                fixture::board_angle=initial+pi*std::min(1.f,static_cast<float>(i)*2/static_cast<float>(rate));
                // Hips converge later than the independently observed board;
                // do not reject or claim completion at the first wheel return.
                const float hips=open_hips && backside?95.6f/180:1.f;
                fixture::body_angle=initial+pi*hips*std::min(1.f,static_cast<float>(i)*1.5f/static_cast<float>(rate));
                publish(at,i<rate/2?101:100,nose?0x8000:0x4000);
                // A native turn can change before its action publication
                // catches up. The authenticated transport owner and original
                // physics remain intact; AC24 motivates this regression.
                fixture::action_published=i!=std::max(1u,rate/8);
                // Held RT and changed LS cannot create another command or
                // change the direction already chosen by its original edge.
                program::observe(0,rt,at,true);
                check(program::hold("test",program::Hold::balance,true,at,balance_identity.input_sequence).empty(),
                    "same original balance renewal continues through native turn ownership");
                masked=rt;program::mask(0,masked);
                fixture::action_published=true;
                if(i==std::max(1u,rate/8))
                    check(masked.left_x || masked.left_y,
                        "an already owned turn survives a bounded action-publication gap");
                const auto turn_balance=program::status("test")->balance;
                check(turn_balance.holding && turn_balance.episode==balance_identity.episode &&
                    turn_balance.input_sequence==balance_identity.input_sequence && masked.right_y==(nose?20000:-20000),
                    "native 101 and successor keep one balance episode and same physical pressure");
                if(i<rate/2+2)check(!turn_balance.supported,
                    "turn receipt or first returning contact cannot certify supported successor balance");
            }
            check(program::status("test")->balance.supported && program::status("test")->requests==requests+1,
                "two original successor contacts restore support without replaying held RT");
            const auto evidence=program::status("test")->balance.turn;
            check(evidence.status==skater_control::BalanceEpisode::PivotStatus::observed &&
                evidence.completed_step && std::abs(evidence.board_radians)>2.6f &&
                std::abs(evidence.body_radians)>(open_hips && backside?1.57f:2.6f),
                "only independent board and hips motion plus successor support complete turn observation");
            program::observe(0,up,at,true);masked=up;program::mask(0,masked);
        }
        fixture::motion_velocity=saved_velocity;
        if(!leading && !nose && rate==60) {
            const auto started=at+1;
            program::observe(0,rt,started,true);
            const auto edge=program::press("test",17,0,false,started);
            check(program::support_turn("test",{17,edge->sequence,started+150,
                skater_control::RevertSide::frontside,false,balance_identity.episode},started).empty(),
                "script turn retains the missing-observation negative control");
            masked=rt;program::mask(0,masked);
            for(unsigned i=1;i<=60;++i) {
                at=started+static_cast<std::uint64_t>(i)*1000/60;
                fixture::motion_missing=i==5;
                if(i==30)fakie=!fakie;
                publish(at,i<30?101:100,0x4000);
                program::observe(0,rt,at,true);
                check(program::hold("test",program::Hold::balance,true,at,balance_identity.input_sequence).empty(),
                    "missing motion evidence does not revoke independently supported balance input");
                masked=rt;program::mask(0,masked);
            }
            const auto native_balance=program::status("test")->balance;
            check(native_balance.supported && native_balance.holding &&
                native_balance.turn.status==skater_control::BalanceEpisode::PivotStatus::rejected &&
                native_balance.turn.rejection==skater_control::BalanceEpisode::PivotRejection::motion,
                "missing native body observation rejects only the evidence, never fabricates rotation or an actuator defect");
            fixture::motion_missing=false;
            program::observe(0,up,at,true);masked=up;program::mask(0,masked);
        }
        check(!program::hold("other",program::Hold::balance,true,at).empty(),"foreign plugin cannot renew balance");
        program::hold("other",program::Hold::balance,false,at);
        check(program::status("test")->balance.holding,"foreign cancellation cannot terminate balance");
        program::observe(0,a_down,at+1,true);masked=a_down;program::mask(0,masked);
        check(program::status("test")->gesture.native_id==1 && masked.right_y==-32767 &&
            !program::status("test")->balance.holding,"supported balance hands the same native stick to the owned Ollie");
        // Publish every original physics interval at the declared cadence.
        // A 120Hz fixture cannot advance a 60Hz recipe with one fake 17ms row.
        for(unsigned step=1;step<=2;++step) {
            const auto next=at+static_cast<std::uint64_t>(step)*1000/rate;
            publish(next,103,0xc000,1);program::observe(0,a_down,next,true);masked=a_down;program::mask(0,masked);
        }
        const auto released_at=at+2000/rate+1;
        program::observe(0,up,released_at,true);masked=up;program::mask(0,masked);
        const auto before=fixture::requests;
        program::observe(0,down,released_at+1,true);
        for(unsigned step=3;step<=6 && fixture::requests==before;++step) {
            const auto next=at+static_cast<std::uint64_t>(step)*1000/rate;
            publish(next,200,0,1);program::observe(0,down,next,true);masked=down;program::mask(0,masked);
        }
        check(fixture::requests==before+1 && fixture::selection==2,
            "Manual-to-Ollie preserves the original immediate flip through native takeoff");
        program::release("test");masked=terminal_pad;
        check(!program::mask(0,masked) && masked==terminal_pad,"OFF restores the exact original axes after balance");
    }
    for(unsigned scenario=0;scenario<8;++scenario) {
        program::cancel_all();fixture::action_published=fixture::gesture_permitted=true;
        fixture::bail_permitted=true;
        skater_control::State native;
        const auto base=1000000u+scenario*10000u;
        const auto publish=[&](std::uint64_t at,unsigned contacts) {
            skater_control::Sample sample{true,100,1};sample.words[1]=contacts;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/60);
            fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.f/60,false});
        };
        publish(base,0xc000);
        auto controlled=projected;controlled.rules[0].action=program::Action::balance_rear;
        controlled.rules[0].pattern.required_tags=2;
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        check(program::configure("test",controlled,base).empty(),"endpoint fixture configures");
        program::observe(0,up,base,true);
        auto first=up,terminal_pad=up;first.left_y=20000;terminal_pad.left_y=-20000;
        program::observe(0,first,base+1,true);program::observe(0,terminal_pad,base+2,true);
        const auto sequence=program::status("test")->balance.input_sequence;
        check(!program::end_balance("test",sequence,true,base+2).empty(),
            "requested pressure alone cannot invoke a native balance endpoint");
        masked=terminal_pad;program::mask(0,masked);
        publish(base+18,0x4000);program::observe(0,up,base+18,true);masked=up;program::mask(0,masked);
        check(program::status("test")->balance.supported,"endpoint requires independent original physical support");
        const auto before=fixture::bail_calls,cancelled=fixture::bail_cancellations;
        check(!program::end_balance("other",sequence,true,base+18).empty() &&
            !program::end_balance("test",sequence+1,true,base+18).empty() &&
            !program::hold("test",program::Hold::balance,false,base+18,sequence+1).empty(),
            "foreign or superseded balance identities cannot cancel or bail the active episode");
        check(fixture::bail_calls==before && program::status("test")->balance.holding,
            "rejected endpoints leave current support pressure alone");
        if(scenario==0 || scenario==1 || scenario==2 || scenario==7) {
            fixture::bail_permitted=scenario!=2;
            const bool bail=scenario!=0;
            const auto why=program::end_balance("test",sequence,bail,base+18);
            check(why.empty()==(scenario!=2),"No Bail/native refusal is preserved");
            check(program::status("test")->balance.holding==(scenario==2),
                "only accepted native endpoints retire their own delivered hold");
            if(scenario!=2) {
                masked=up;program::mask(0,masked);
                check(masked.right_y==0,"accepted endpoints deliver neutral exactly through the owned stream");
                if(scenario==0) {
                    for(unsigned tick=1;tick<=4;++tick) {
                        publish(base+18+tick*17,0x4000);
                        auto orbit=up;orbit.right_x=20000;orbit.right_y=-17000;
                        program::observe(0,orbit,base+18+tick*17,true);masked=orbit;program::mask(0,masked);
                        check(program::status("test")->balance.releasing && !masked.right_x && !masked.right_y,
                            "putdown keeps neutral ownership through continuing original one-truck contact");
                    }
                    publish(base+103,0xc000);program::observe(0,up,base+103,true);masked=up;program::mask(0,masked);
                    check(!program::status("test")->balance.releasing,
                        "only subsequent original supported riding contact completes putdown");
                }
                check(!program::end_balance("test",sequence,bail,base+18).empty(),
                    "a completed endpoint cannot enqueue a second native impact");
            }
            if(scenario==7)++fixture::bail_status.serial; // Another native owner replaced the request.
            const auto newest=fixture::bail_status.serial;
            program::release("test");
            if(scenario==7)check(fixture::bail_status.serial==newest,"stale cleanup preserves a replacement native impact");
            check(fixture::bail_cancellations==cancelled+(scenario==1?1u:0u),
                "unload cancels only its own queued native impact");
        } else {
            if(scenario==3)fixture::gesture_permitted=false;
            if(scenario==4)publish(base+35,0xc000);
            if(scenario==5)fixture::observed.owner_generation+=1;
            if(scenario==6)program::observe(0,up,base+103,true);
            check(!program::end_balance("test",sequence,true,base+(scenario==4?35u:scenario==6?200u:18u)).empty(),
                "interlock, unsupported contact, owner replacement and stale support refuse endpoints");
            program::observe(0,up,base+200,true);masked=up;program::mask(0,masked);
            const auto stopped=program::status("test");
            check(!stopped || !stopped->balance.holding,
                "expired renewal or native interlock releases balance without renewing recognition");
        }
    }


    // AC17 original ordering: balance RS is delivered before a queued push
    // publishes its opposite truck. Exercise the real native proof wiring.
    for(unsigned hz:{30u,60u,120u}) for(bool correlation_gap:{false,true}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        const auto base=1150000u+hz*100u;
        fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::observed.sampled_at=base;
        auto controlled=projected;controlled.rules[0].action=program::Action::balance_rear;
        controlled.rules[0].pattern.required_tags=2;
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        check(program::configure("test",controlled,base).empty(),"push handoff uses one native input program");
        program::observe(0,up,base,true);
        auto first=up;first.left_y=20000;auto opposite=up;opposite.left_y=-20000;
        program::observe(0,first,base+1,true);program::observe(0,opposite,base+2,true);
        masked=opposite;program::mask(0,masked);
        const auto identity=program::status("test")->balance.input_sequence;
        check(masked.right_y==-20000 && identity,"initial pressure precedes the native push publication");
        for(unsigned i=1;i<=hz*4;++i) {
            const auto elapsed=static_cast<std::uint64_t>(i)*1000/hz;
            const auto at=base+2+elapsed;
            // Live phase changes can precede original physics publication.
            // An unavailable action read cannot erase native push recovery.
            if(correlation_gap && elapsed>=167 && elapsed<267) {
                fixture::action_published=false;
                program::observe(0,up,at-1,true);
                fixture::action_published=true;
            }
            fixture::observed.stance_and_push=elapsed<167?0x40u:0;
            const auto contact=elapsed<267?0x8000u:elapsed<367?0xc000u:0x4000u;
            if(contact!=fixture::observed.contacts)++fixture::observed.contact_generation;
            fixture::observed.contacts=contact;fixture::step(at,hz);
            program::observe(0,up,at,true);
            check(program::hold("test",program::Hold::balance,true,at,identity).empty(),
                "same recognized request renews only its controller lease");
            // Native publication can advance between original capture and
            // final output. The latter must not rewind the push observer.
            if(elapsed>=167 && elapsed<267)fixture::step(at+1,hz);
            masked=up;program::mask(0,masked);
            check(masked.right_y==-20000 && !(masked.buttons&0x4000),
                "native push recovery retains balance pressure without sending another push");
            const auto receipt=program::status("test")->balance;
            check(receipt.input_sequence==identity,"push recovery never replaces original input identity");
            if(elapsed<367)check(!receipt.supported,"push/recovery contact never counts as balance");
            if(elapsed>=500)check(receipt.supported,"subsequent physical support remains active beyond three seconds");
        }
        program::release("test");masked=up;program::mask(0,masked);
        check(masked==up,"release restores exact stock packet after native push handoff");
    }

    // Losing a live correlation must not extend recovery or survive a real
    // original-physics, owner, wipeout or lifecycle boundary.
    for(unsigned hz:{30u,60u,120u}) for(unsigned boundary=0;boundary<5;++boundary) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        const auto base=1170000u+hz*100u+boundary*1000u;
        fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::observed.sampled_at=base;
        auto controlled=projected;controlled.rules[0].action=program::Action::balance_rear;
        controlled.rules[0].pattern.required_tags=2;
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        check(program::configure("test",controlled,base).empty(),"push recovery boundary fixture configures");
        program::observe(0,up,base,true);
        auto first=up;first.left_y=20000;auto opposite=up;opposite.left_y=-20000;
        program::observe(0,first,base+1,true);program::observe(0,opposite,base+2,true);
        masked=opposite;program::mask(0,masked);
        const auto identity=program::status("test")->balance.input_sequence;
        fixture::observed.stance_and_push=0x40;fixture::step(base+33,hz);
        program::observe(0,up,base+33,true);
        check(program::hold("test",program::Hold::balance,true,base+33,identity).empty(),
            "existing original balance input retains its lease");
        fixture::action_published=false;program::observe(0,up,base+34,true);
        fixture::action_published=true;
        fixture::observed.stance_and_push=0;
        fixture::observed.contacts=0x8000;++fixture::observed.contact_generation;
        if(boundary==0) {
            fixture::step(base+233,hz);program::observe(0,up,base+233,true);
            check(program::hold("test",program::Hold::balance,true,base+233,identity).empty(),
                "renew output lease independently of native recovery age");
            masked=up;program::mask(0,masked);
            check(masked.right_y==-20000 && !program::status("test")->balance.supported,
                "exact200ms push recovery keeps pressure without admitting opposite support");
            fixture::step(base+234,hz);program::observe(0,up,base+234,true);
            masked=up;program::mask(0,masked);
            check(masked.right_y==0 && !program::status("test")->balance.holding,
                "201ms opposite contact cancels despite fresh lease and prior correlation gap");
        } else {
            if(boundary==1)fixture::observed.valid=false;
            if(boundary==2)++fixture::observed.owner.rig;
            if(boundary==4)program::cancel_all();
            else fixture::step(base+66,hz,boundary==3);
            program::observe(0,up,base+67,true);masked=up;program::mask(0,masked);
            check(!program::status("test") && masked==up,
                "original invalidity, replacement, wipeout and lifecycle reset restore stock input");
        }
        program::release("test");
    }

    for(unsigned scenario=0;scenario<10;++scenario) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        const auto base=1200000u+scenario*10000u;
        fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::observed.sampled_at=base;
        fixture::observed.orientation={true,false};
        auto controlled=projected;controlled.rules[0].action=program::Action::balance_rear;
        controlled.rules[0].pattern.required_tags=2;
        controlled.capture_triggers=3;
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        program::Rule turn;turn.action=program::Action::balance_turn_frontside;
        turn.pattern.required_tags=8;turn.pattern.priority=2;turn.pattern.window_ms=150;
        turn.pattern.count=1;turn.pattern.steps[0]={input::ControlSource::triggers,1,input::ControlEdge::press};
        controlled.rules.push_back(turn);
        check(program::configure("test",controlled,base).empty(),"negative turn fixture acquires one input owner");
        program::observe(0,up,base,true);
        auto first=up;first.left_y=20000;auto opposite=up;opposite.left_y=-20000;
        program::observe(0,first,base+1,true);program::observe(0,opposite,base+2,true);
        masked=opposite;program::mask(0,masked);
        fixture::observed.contacts=0x4000;++fixture::observed.contact_generation;
        fixture::step(base+18);program::observe(0,up,base+18,true);masked=up;program::mask(0,masked);
        check(program::status("test")->balance.supported,"negative fixture first establishes real observed support");
        const auto before=program::status("test")->requests;
        auto rt=up;rt.right_trigger=255;
        auto at=base+19;
        if(scenario==0)fixture::observed.orientation={};
        if(scenario==1) {fixture::observed.contacts=0xc000;fixture::step(base+19);}
        if(scenario==2)++fixture::observed.owner_generation;
        if(scenario==3)fixture::gesture_permitted=false;
        if(scenario==4) {fixture::observed.airborne=true;fixture::observed.state=201;fixture::step(base+19);}
        if(scenario==5) { // An unchanged held trigger is not another original edge.
            program::observe(0,rt,base+18,true);masked=rt;program::mask(0,masked);
            check(program::status("test")->requests==before+1,"first valid press is admitted once");
        }
        if(scenario==6)at=base+200;
        if(scenario==7)at=base+103; // Original frame still fresh but Lua hold lease expired.
        if(scenario==8)fixture::action_published=false;
        if(scenario==9) {
            program::hold("test",program::Hold::balance,false,base+18,program::status("test")->balance.input_sequence);
        }
        program::observe(0,rt,at,true);masked=rt;program::mask(0,masked);
        const auto rejected=program::status("test");
        check((scenario==2 && !rejected) || (rejected && rejected->requests==before+(scenario==5?1u:0u)),
            "unsupported, interrupted, stale, foreign or held trigger cannot admit a new turn");
        if(scenario!=5)check(!masked.left_x && !masked.left_y,
            "a refused turn never emits the native trajectory");
        fixture::gesture_permitted=fixture::action_published=true;
        fixture::observed.orientation={true,false};fixture::observed.airborne=false;
        fixture::observed.state=100;fixture::observed.contacts=0x4000;
        fixture::step(at+17);program::observe(0,rt,at+17,true);masked=rt;program::mask(0,masked);
        const auto returned=program::status("test");
        check((scenario==2 && !returned) || (returned && returned->requests==before+(scenario==5?1u:0u)),
            "returning support or observation cannot replay the held rejected trigger");
        program::release("test");masked=rt;
        check(!program::mask(0,masked) && masked==rt,"unload during a turn restores original controls exactly");
    }
    // AC140 groundcapyflat1 (848) 32155..32162 lost a live held-Y
    // Manual on the first 0-contact sample and never resumed on support.
    // Opposite pressure and the exit states still end the original hold.
    for(unsigned hz:{30u,60u,120u})for(unsigned scenario=0;scenario<19;++scenario)for(bool nose:{false,true}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        // 10 original truck, 11 both, 12 opposite, 13 stance, 14 mode,
        // 15 competing input, 16 early release, 17 revoked hold, 18 fresh Y.
        const bool no_entry=scenario==1 || scenario==18;
        const auto base=1350000u+hz*10000u+scenario*1000u;
        fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::observed.sampled_at=base;
        fixture::observed.orientation={true,false};
        auto controlled=projected;controlled.rules[0].action=program::Action::balance_rear;
        if(nose) {
            controlled.rules[0].action=program::Action::balance_front;
            std::swap(controlled.rules[0].pattern.steps[0],controlled.rules[0].pattern.steps[1]);
        }
        controlled.rules[0].pattern.required_tags=2;controlled.capture_buttons|=0xc000;
        controlled.control_order={14,15,16,17};controlled.capture_triggers=3;
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        controlled.balance_input=program::BalanceInputPolicy{14,15,300,0x1330};
        controlled.rail_entry=program::RailEntryPolicy{15,0x37030};
        auto broad=definition().rules[0];broad.action=program::Action::kickflip;
        broad.pattern.required_tags=2;broad.pattern.forbidden_tags=8;broad.pattern.count=1;broad.pattern.window_ms=300;
        broad.pattern.steps[0]={input::ControlSource::buttons,14,input::ControlEdge::press};
        broad.after_release=true;controlled.rules.push_back(broad);
        check(program::configure("test",controlled,base).empty(),"supported reservation configures without gameplay identity");
        program::observe(0,up,base,true);
        auto first=up;first.left_y=20000;auto opposite=up;opposite.left_y=-20000;
        if(nose)std::swap(first,opposite);
        program::observe(0,first,base+1,true);program::observe(0,opposite,base+2,true);
        masked=opposite;program::mask(0,masked);
        fixture::observed.contacts=nose?0x8000u:0x4000u;++fixture::observed.contact_generation;
        fixture::step(base+18,hz);program::observe(0,up,base+18,true);masked=up;program::mask(0,masked);
        const auto initial=program::status("test")->balance;
        check(initial.supported,"reservation starts from independent physical balance");
        check(!program::hold("foreign",program::Hold::balance_input,true,base+18,initial.input_sequence).empty() &&
            !program::hold("test",program::Hold::balance_input,true,base+18,initial.input_sequence+1).empty(),
            "foreign and wrong support input cannot enable a reservation");
        check(program::hold("test",program::Hold::balance_input,true,base+18,initial.input_sequence).empty(),
            "script readiness leases an existing supported input");

        auto entry_pad=up;entry_pad.buttons=0x8000;
        const int pressure=nose?20000:-20000;
        const unsigned truck=nose?0x8000u:0x4000u;
        program::observe(0,no_entry?up:entry_pad,base+23,true);
        masked=no_entry?up:entry_pad;program::mask(0,masked);
        check(masked.right_y==pressure,"owned pressure before rail contact");
        for(unsigned j=0;j<8;++j) {
            const auto at=base+25+(j+1)*1000/hz;
            auto& current_frame=fixture::observed;
            unsigned contact_bits=j<4 || j==7?truck:0u;
            const bool boundary=j==4;
            if(boundary) {
                if(scenario==3)contact_bits=truck^0xc000u;
                if(scenario==4) {current_frame.state=403;current_frame.rail_family=true;}
                if(scenario==5) {current_frame.state=404;current_frame.rail_family=true;}
                if(scenario==6)current_frame.state=504;
                if(scenario==7)current_frame.state=300;
            }
            // The game consumes a controller packet while physics still
            // reports zero trucks. A read alone misses this cancellation.
            if(j==7 && scenario>=10) {
                fixture::diagnostic_active=true;fixture::diagnostic_clock=at-1;
                fixture::diagnostic_sample={true,100,1};
                fixture::diagnostic_sample.words[1]=scenario==11?0xc000u:scenario==12?(truck^0xc000u):truck;
                if(scenario==13)fixture::diagnostic_sample.words[0]=0x20u;
                if(scenario==14)fixture::diagnostic_sample.crouch_mode=2;
                auto poll=entry_pad;
                if(scenario==15)poll.buttons|=0x1000;
                if(scenario==16)poll=up;
                if(scenario==17)program::hold("test",program::Hold::balance,false,at-1,initial.input_sequence);
                program::observe(0,poll,at-1,true);
                masked=poll;program::mask(0,masked);fixture::diagnostic_active=false;
                const auto interim=program::status("test");
                if(scenario==10 || scenario==11 || scenario==16) {
                    check(masked.right_y==pressure && !(masked.buttons&0x8000) && interim &&
                        interim->balance.holding && !interim->balance.supported &&
                        interim->balance.episode==initial.episode && interim->balance.input_sequence==initial.input_sequence,
                        "early truck publication preserves only owned pressure");
                    check((program::rail_entry(fixture::rider,at-1).decision==program::RailEntryDecision::allow)==
                        (scenario!=16),"early release still revokes entry before physics");
                } else {
                    check(masked.right_y==0,"incompatible live poll cannot preserve pressure");
                    if(scenario==18)check(program::rail_entry(fixture::rider,at-1).decision!=program::RailEntryDecision::allow,
                        "a fresh Y cannot use a live truck change to authorize entry");
                    break;
                }
            }
            if(current_frame.contacts!=contact_bits)++current_frame.contact_generation;
            current_frame.contacts=contact_bits;
            fixture::step(at,hz,scenario==7 && boundary);
            auto physical=no_entry || (scenario==2 && j>=4) || (scenario==16 && j==7)?up:entry_pad;
            if(boundary && scenario==8)physical.buttons|=0x1000;
            if(boundary && scenario==9) {
                program::hold("test",program::Hold::balance,false,at,initial.input_sequence);
            }
            program::observe(0,physical,at,true);
            if(scenario<=2 || scenario>=10)check(program::hold("test",program::Hold::balance,true,at,initial.input_sequence).empty(),
                "same Manual lease survives wheel unloading");
            masked=physical;program::mask(0,masked);
            const auto status_now=program::status("test");
            const auto live_policy=program::rail_entry(fixture::rider,at);
            if(boundary && scenario>=3 && scenario<10) {
                check(masked.right_y==0,"incompatible pose, attachment, walk, fall, conflict or revoked lease cancels pressure");
                break;
            }
            if(scenario<=2 || scenario>=10) {
                check(status_now && status_now->balance.holding && status_now->balance.episode==initial.episode &&
                    status_now->balance.input_sequence==initial.input_sequence && masked.right_y==pressure &&
                    !(masked.buttons&0x8000),"rebound retains only the original masked Manual pressure");
                check(status_now->balance.supported==(contact_bits==truck),"unloaded wheels confer no support");
                check((live_policy.decision==program::RailEntryDecision::allow)==(physical.buttons==0x8000),
                    "releasing Y withdraws entry independently of pressure");
            }
        }
        program::release("test");
    }
    // A caller-declared supported branch reserves only its original terminal
    // while Luau claims the pair. A separate rail intent may keep an existing support live.
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<57;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        // 15 nose, 16 legacy, 17 A conflict, 18 RT conflict, 19 directed, 20 attachment.
        // 21 rebound, 22 held contact race, 23 fresh race, 24 stance race, 25 unsupported origin.
        const bool lone=fault==2 || fault>=15;
        const bool nose=fault==15;
        const auto base=1350000u+hz*10000u+fault*1000u;
        fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::observed.sampled_at=base;
        fixture::observed.orientation={true,false};
        if(fault>=32) {
            fixture::observed.flip_id=-1;
            fixture::observed.selection_generation=9;
        }
        auto controlled=projected;controlled.rules[0].action=program::Action::balance_rear;
        if(nose) {
            controlled.rules[0].action=program::Action::balance_front;
            std::swap(controlled.rules[0].pattern.steps[0],controlled.rules[0].pattern.steps[1]);
        }
        controlled.rules[0].pattern.required_tags=2;controlled.capture_buttons|=0xc000;
        controlled.control_order={14,15,16,17};controlled.capture_triggers=3;
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        controlled.balance_input=program::BalanceInputPolicy{14,15,300,0x31330};
        if(fault!=16)controlled.rail_entry=program::RailEntryPolicy{15,0x37030};
        if(fault>=26) {
            controlled.observe_contacts=controlled.observe_motion=true;
            contact_fixture::value={};
        }
        auto broad=definition().rules[0];broad.action=program::Action::kickflip;
        broad.pattern.required_tags=2;broad.pattern.forbidden_tags=8;broad.pattern.count=1;broad.pattern.window_ms=300;
        broad.pattern.steps[0]={input::ControlSource::buttons,14,input::ControlEdge::press};
        broad.after_release=true;controlled.rules.push_back(broad);
        check(program::configure("test",controlled,base).empty(),"supported reservation configures without gameplay identity");
        program::observe(0,up,base,true);
        auto first=up;first.left_y=20000;auto opposite=up;opposite.left_y=-20000;
        if(nose)std::swap(first,opposite);
        program::observe(0,first,base+1,true);program::observe(0,opposite,base+2,true);
        masked=opposite;program::mask(0,masked);
        fixture::observed.contacts=nose?0x8000u:0x4000u;++fixture::observed.contact_generation;
        fixture::step(base+18,hz);program::observe(0,up,base+18,true);masked=up;program::mask(0,masked);
        const auto initial=program::status("test")->balance;
        check(initial.supported,"reservation starts from independent physical balance");
        check(!program::hold("foreign",program::Hold::balance_input,true,base+18,initial.input_sequence).empty() &&
            !program::hold("test",program::Hold::balance_input,true,base+18,initial.input_sequence+1).empty(),
            "foreign and wrong support input cannot enable a reservation");
        if(fault!=1)check(program::hold("test",program::Hold::balance_input,true,base+18,initial.input_sequence).empty(),
            "script readiness leases an existing supported input");
        auto x=up;x.buttons=0x4000;auto y=up;y.buttons=0x8000;
        if(!lone) {
            program::observe(0,x,base+20,true);masked=x;program::mask(0,masked);
            program::observe(0,up,base+21,true);
        }
        const auto prefix=program::press("test",14,0,false,base+21);
        if(!lone)check(prefix && !prefix->claimed,
            "the real broad ground flip rule cannot consume an originally balanced prefix");
        if(fault==3)++fixture::observed.contact_generation;
        if(fault==23) {
            fixture::diagnostic_active=true;fixture::diagnostic_clock=base+23;
            fixture::diagnostic_sample={true,100,1};fixture::diagnostic_sample.words[1]=0xc000;
        }
        if(fault==25) {
            fixture::observed.contacts=0xc000;++fixture::observed.contact_generation;
            fixture::step(base+22,hz);
        }
        if(fault==19)y.left_x=-22000;
        if(fault==4 || fault==18)y.right_trigger=255;
        if(fault==5 || fault==17)y.buttons|=0x1000;
        if(fault==6)program::hold("test",program::Hold::balance_input,false,base+22,initial.input_sequence);
        program::observe(0,y,base+23,true);masked=y;program::mask(0,masked);
        fixture::diagnostic_active=false;
        const bool initially_held=fault==0 || (fault>=7 && fault<15);
        if(fault==24) {
            fixture::diagnostic_active=true;fixture::diagnostic_clock=base+24;
            fixture::diagnostic_sample={true,100,1};fixture::diagnostic_sample.words[1]=0xc000;
            fixture::diagnostic_sample.words[0]=0x20;
            program::observe(0,y,base+24,true);masked=y;program::mask(0,masked);
            fixture::diagnostic_active=false;
        }
        if(fault==0 || fault==2)check(program::rail_entry(fixture::rider,base+23).decision==
            (fault==0?program::RailEntryDecision::deny:program::RailEntryDecision::allow),
            "Casper reservation wins while standalone Manual Y can authorize an entry");
        if(fault>=32) {
            // AC150 seven5: a lost action poll on sustained Manual Y between
            // unchanged publications. Model the live zero selector variant.
            using Decision=program::RailEntryDecision;
            const auto previous_y=program::rail_entry(fixture::rider,base+23);
            check(previous_y.decision==Decision::allow && previous_y.sequence && masked.right_y==-20000,
                "confirmed rear Manual Y starts a real approach");
#if defined(DINGOSDK_DEV_TOOLS)
            const auto before_gap=program::steps("test",std::nullopt,base+24);
            check(before_gap.has_value(),"subscribe to the original Manual publication");
#endif
            const auto at=base+26;
            fixture::diagnostic_active=true;fixture::diagnostic_clock=at;
            fixture::diagnostic_sample={true,0,1};
            if(fault==33)fixture::diagnostic_sample={true,100,0};
            fixture::diagnostic_sample.words[1]=fault==36?0xc000:0x4000;
            if(fault==34)fixture::diagnostic_sample.words[0]=0x20;
            if(fault==35)fixture::diagnostic_sample.state=403;
            if(fault==37)y.left_trigger=255;
            if(fault==38)y.buttons=0;
            if(fault==46)fixture::gesture_permitted=false;
            if(fault==47)fixture::actor_permitted=false;
            if(fault==48)fixture::diagnostic_sample.state=101;
            if(fault==49)y.buttons|=0x4000;
            program::observe(0,y,at,true);masked=y;program::mask(0,masked);
            check(program::rail_entry(fixture::rider,at).decision!=Decision::allow,
                "uncorrelated original cannot admit rail");
            if(fault==32 || fault==33)
                check(masked.right_y==-20000 && program::status("test")->balance.holding,
                    "a zero selector must not cancel established Manual Y pressure");
            fixture::diagnostic_active=false;
            fixture::actor_permitted=fixture::gesture_permitted=true;
            if(fault==32 || fault==33 || fault==50) {
                if(fault==50)y.buttons=0;
                program::observe(0,y,at+1,true);masked=y;program::mask(0,masked);
                check(program::rail_entry(fixture::rider,at+1).decision!=Decision::allow,
                    "same-step poll cannot resume an uncertain Manual approach");
            }
            if(fault==51)fixture::gesture_permitted=false;
            if(fault==52)++fixture::observed.selection_object;
            if(fault==53)++fixture::observed.mode_generation;
            if(fault==54)fixture::observed.stance_and_push=0x20;
            if(fault==55)fixture::observed.contacts=0xc000;
            if(fault==56)fixture::observed.flip_id=2;
            if(fault==39)++fixture::observed.contact_generation;
            if(fault==40)++fixture::observed.action_generation;
            if(fault==41)++fixture::observed.selection_generation;
            if(fault==42)++fixture::observed.physics_step;
            if(fault==43)fixture::observed.contacts=0;
            const auto next=fault==44?base+123:at+1000/hz;
            fixture::step(next,hz);
#if defined(DINGOSDK_DEV_TOOLS)
            if(fault==32 || fault==33 || fault==35 || fault==50) {
                const auto gap_page=program::steps("test",before_gap->cursor,next);
                check(gap_page && gap_page->count==1,"retain the original Manual step");
                const auto& first_gap=gap_page->rows[0].rail_input_probe;
                const char* expected_gap=fault==33?"manual_y_pending_mode":
                    fault==35?"manual_y_uncorrelated":"manual_y_pending_state";
                check(first_gap.reason && std::string_view(first_gap.reason)==expected_gap &&
                    first_gap.at==at && first_gap.sequence==previous_y.sequence &&
                    first_gap.step==previous_y.step && first_gap.live_contacts==0x4000u &&
                    first_gap.mismatches==(fault==33?skater_control::Correlation::mode_changed:
                        skater_control::Correlation::state_changed),
                    "preserve original held Y mismatch before same-step replacement");
            }
#endif
            if(fault==45) {
                fixture::diagnostic_active=true;
                fixture::diagnostic_clock=next;
            }
            program::observe(0,y,next,true);masked=y;program::mask(0,masked);
            fixture::diagnostic_active=false;
            if(fault==45)program::observe(0,y,next+1,true);
            fixture::gesture_permitted=true;
            const auto after=program::rail_entry(fixture::rider,next+1);
            check((after.decision==Decision::allow)==(fault==32 || fault==33),
                "only one unchanged adjacent supported frame restores Manual Y");
            if(fault==32 || fault==33)
                check(after.sequence==previous_y.sequence && masked.right_y==-20000 &&
                    program::status("test")->balance.episode==initial.episode,
                    "recovery neither synthesizes Y nor restarts balance");
            program::release("test");
            continue;
        }
        if(fault>=26) {
            // A real program, real consumed packet and modeled single rail edge.
            // 26 top, 27 end, 28 early release, 29 stale contact, 30 foreign owner, 31 contact before offer.
            const auto saved_motion=fixture::motion_velocity;
            fixture::motion_velocity={0,0,6};
            auto client=fixture::rider;
            if(fault==30)++client.core;
            const auto offer=program::rail_entry(fixture::rider,base+23);
            check(offer.decision==program::RailEntryDecision::allow && masked.right_y==-20000,
                "a candidate alone must preserve Manual pressure");
            program::note_ground_edge(client,offer,base+24,{11,22,31},{11,22,35});
            auto& hit=contact_fixture::value;
            hit.known=true;hit.publication=123;hit.state=hit.state_after=100;
            hit.seconds=1.f/static_cast<float>(hz);
            hit.sampled_at=base+(fault==29?17:fault==31?23:25);hit.count=1;
            hit.contacts[0].point={11,22,33};hit.contacts[0].normal={0,1,0};
            hit.contacts[0].identity_valid=hit.contacts[0].static_body=true;hit.contacts[0].bone=8;
            if(fault==27)hit.contacts[0].normal={0,0,-1};
            const auto packet=fault==28?up:y;
            fixture::step(base+26,hz);program::observe(0,packet,base+27,true);
            masked=packet;program::mask(0,masked);
            check(masked.right_y==(fault==26?0:-20000) && program::status("test")->balance.holding,
                "only current top contact under live Y may yield the rear stick");
            if(fault==26) {
                program::observe(0,packet,base+28,true);masked=packet;program::mask(0,masked);
                check(!masked.right_y,"same step before a later offer stays neutral");
            }
            ++hit.publication;hit.sampled_at=base+30;
            program::note_ground_edge(client,program::rail_entry(fixture::rider,base+28),base+28,
                {11,22,31},{11,22,35});
            if(fault==26) {
                program::observe(0,packet,base+29,true);masked=packet;program::mask(0,masked);
                check(!masked.right_y,"same step after a later offer stays neutral");
            }
            fixture::step(base+32,hz);program::observe(0,packet,base+33,true);
            masked=packet;program::mask(0,masked);
            check(masked.right_y==((fault==29 || fault==31)?0:-20000),"only a first fresh contact can yield during a held approach");
            contact_fixture::value={};fixture::motion_velocity=saved_motion;
            program::release("test");
            continue;
        }
        if(fault==2 || nose || (fault>=19 && fault<=22)) {
            const int expected=nose?20000:-20000;
            check(program::status("test")->balance.holding && masked.right_y==expected && !(masked.buttons&0x8000u),
                "authorized Y retains the supported Manual pressure without a new action");
            for(unsigned i=1;i<=hz/2;++i) {
                const auto at=base+25+i*1000/hz;
                if(fault==21 && (i==3 || i==4)) {
                    fixture::observed.contacts=i==3?0xc000u:0x4000u;++fixture::observed.contact_generation;
                }
                fixture::step(at,hz);
                if(fault==22 && i==3) {
                    fixture::diagnostic_active=true;fixture::diagnostic_clock=at;
                    fixture::diagnostic_sample={true,100,1};fixture::diagnostic_sample.words[1]=0xc000;
                }
                program::observe(0,y,at,true);fixture::diagnostic_active=false;
                check(program::hold("test",program::Hold::balance,true,at,initial.input_sequence).empty(),
                    "original supported input identity is retained");
                masked=y;program::mask(0,masked);
                const auto pressure=program::status("test")->balance;
                check(pressure.supported==(fault!=21 || i!=3) && pressure.episode==initial.episode,
                    "a two-truck rebound carries no support and cannot restart the episode");
                check(masked.right_y==expected && !(masked.buttons&0x8000u) && program::status("test")->balance.holding &&
                    program::rail_entry(fixture::rider,at).decision==program::RailEntryDecision::allow,
                    "authorized approach follows ordinary held pressure");
            }
            if(fault==20) {
                fixture::observed.state=403;fixture::observed.rail_family=true;
                fixture::observed.contacts=0;++fixture::observed.contact_generation;
                fixture::step(base+550,hz);program::observe(0,y,base+550,true);masked=y;program::mask(0,masked);
                check(!program::status("test")->balance.holding && masked.right_y==0 &&
                    program::rail_entry(fixture::rider,base+550).decision==program::RailEntryDecision::deny,
                    "actual attachment terminates Manual and spends the approach");
            } else {
                fixture::step(base+550,hz);program::observe(0,up,base+550,true);masked=up;program::mask(0,masked);
                check(program::status("test")->balance.holding && masked.right_y==expected && !(masked.buttons&0x8000u) &&
                    program::rail_entry(fixture::rider,base+550).decision==program::RailEntryDecision::deny,
                    "releasing Y revokes attachment without killing the Manual");
            }
        } else check(program::status("test")->balance.holding==initially_held,
            "only a fresh same-support prefix with a live lease protects the conflicting terminal");
        if(initially_held) {
            const auto terminal=program::press("test",15,0,false,base+24);
            check(terminal && !terminal->claimed && terminal->balance_episode==initial.episode,
                "provisional reservation neither claims input nor fabricates support");
            if(fault!=7)check(program::press("test",14,prefix->sequence,true,base+24).has_value(),"claim exact original prefix");
            if(fault!=7 && fault!=8)check(program::press("test",15,terminal->sequence,true,base+24).has_value(),"claim exact original terminal");
            bool remained=true;
            for(unsigned i=1;i<=hz/2;++i) {
                const auto at=base+25+i*1000/hz;
                fixture::action_published=!(fault>=13 && i>=3 && i<3+fault-12);
                fixture::step(at,hz);program::observe(0,y,at,true);
                auto receipt=program::status("test");
                if(!receipt || !receipt->balance.holding){remained=false;break;}
                if(fault==9 && i==1)program::hold("test",program::Hold::balance_input,false,at,initial.input_sequence);
                else if(fault!=9 && fault!=10 && fixture::action_published)
                    (void)program::hold("test",program::Hold::balance_input,true,at,initial.input_sequence);
                (void)program::hold("test",program::Hold::balance,true,at,initial.input_sequence);
                if(fault==11 && i==1)fixture::observed.stance_and_push^=0x20;
                if(fault==12 && i==1)++fixture::observed.owner_generation;
                masked=y;program::mask(0,masked);
                receipt=program::status("test");
                if(!receipt || !receipt->balance.holding){remained=false;break;}
            }
            fixture::action_published=true;
            // Two missing30Hz polls plus the returning poll consume the
            // original100ms lease. A publication gap must not extend it.
            const bool survives=fault==0 || fault==13 || (fault==14 && hz!=30);
            check(remained==survives,
                "accepted pair survives bounded live gaps; partial claims, lease loss, cancellation, stance and owner changes retire it");
            if(fault==0) {
                fixture::step(base+550,hz);program::observe(0,up,base+550,true);
                (void)program::hold("test",program::Hold::balance,true,base+550,initial.input_sequence);
                (void)program::hold("test",program::Hold::balance_input,true,base+550,initial.input_sequence);
                masked=up;program::mask(0,masked);
                check(program::status("test")->balance.holding,"terminal release preserves the supported successor");
                program::observe(0,y,base+551,true);masked=y;program::mask(0,masked);
                check(!program::status("test")->balance.holding,"a second terminal cannot reuse a consumed or expired prefix");
            }
        }
        program::release("test");masked=y;
        check(!program::mask(0,masked) && masked==y,"reservation unload restores the original packet");
    }
    // A supported scalar lease executes once per original physics interval;
    // input delivery, a script tick, or a stale pose never supplies that clock.
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<12;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        const auto base=3500000u+hz*10000u+fault*1000u;
        fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::observed.sampled_at=base;
        auto controlled=projected;controlled.rules[0].action=program::Action::balance_rear;
        controlled.rules[0].pattern.required_tags=2;
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        check(program::configure("test",controlled,base).empty(),"supported resistance configures on existing balance");
        program::observe(0,up,base,true);
        auto first=up;first.left_y=20000;auto opposite=up;opposite.left_y=-20000;
        program::observe(0,first,base+1,true);program::observe(0,opposite,base+2,true);
        masked=opposite;program::mask(0,masked);
        fixture::observed.contacts=0x4000;++fixture::observed.contact_generation;
        fixture::step(base+18,hz);program::observe(0,up,base+18,true);masked=up;program::mask(0,masked);
        const auto initial=program::status("test")->balance;
        check(initial.supported,"resistance requires actual single-truck balance");
        check(program::hold("test",program::Hold::balance,true,base+18,initial.input_sequence).empty(),
            "independent physical balance renews before resistance");
        program::ResistanceRequest request{initial.input_sequence,initial.episode,{22.86f,27.94f,6,0,0}};
        check(!program::resistance("foreign",request,base+18).empty(),"foreign plugin cannot lease resistance");
        auto wrong=request;++wrong.balance_episode;
        check(!program::resistance("test",wrong,base+18).empty(),"resistance cannot relabel a physical episode");
        wrong=request;wrong.curve.linear=-1;
        check(!program::resistance("test",wrong,base+18).empty(),"negative resistance never becomes propulsion");
        auto mapped=request;mapped.material_count=1;
        std::copy_n("Metal",6,mapped.materials[0].material.begin());mapped.materials[0].linear=.75f;
        check(!program::resistance("test",mapped,base+18).empty(),
            "material-specific resistance requires the existing explicit contact subscription");
        check(program::resistance("test",request,base+18).empty(),"supported resistance leases coefficients");
        static unsigned writes{};
        static float current_speed{},last_change{};
        static bool refuse{};
        writes=0;current_speed=10;last_change=1;refuse=false;
        const auto writer=+[](const program::ResistanceExecution& execution,skater_control::ResistanceBudget& budget,std::uint64_t&) noexcept {
            ++writes;
            last_change=budget.step(execution.frame.physics_seconds,current_speed,
                execution.request.curve.soft_limit,execution.request.curve.hard_limit,false,
                [&](float speed,bool known){return execution.request.curve.select(speed,execution.frame.physics_seconds,known);});
            return !refuse;
        };
        program::execute_resistance(fixture::rider.core+1,base+18,writer);
        check(!writes,"another native core never consumes the lease");
        program::execute_resistance(fixture::rider.core,base+18,writer);
        check(writes==1 && last_change==0,"first original step establishes actual speed without stale drag");
        program::execute_resistance(fixture::rider.core,base+18,writer);
        check(writes==1,"duplicate callback cannot spend resistance twice");
        const auto next=base+18+1000/hz;
        fixture::step(next,hz);program::observe(0,up,next,true);masked=up;program::mask(0,masked);
        (void)program::hold("test",program::Hold::balance,true,next,initial.input_sequence);
        if(fault==1)program::resistance("test",std::nullopt,next);
        if(fault==2)program::release("test");
        if(fault==3)++fixture::observed.owner_generation;
        if(fault==4)++fixture::observed.action_generation;
        if(fault==5)fixture::observed.contacts=0xc000;
        if(fault==6)fixture::gesture_permitted=false;
        if(fault==7)program::hold("test",program::Hold::balance,false,next,initial.input_sequence);
        if(fault==8)current_speed=8; // Collision already removed more than the selected budget.
        if(fault==9)refuse=true;
        if(fault==10)--fixture::observed.physics_step; // Same ID with changed publication.
        program::execute_resistance(fixture::rider.core,fault==11?base+118:next,writer);
        const bool attempted=fault==0 || fault==8 || fault==9;
        check(writes==(attempted?2u:1u),"only continuing, unexpired original support reaches the native writer");
        if(fault==0)check(std::abs(last_change+6.f/static_cast<float>(hz))<.00001f,
            "resistance uses original physics seconds rather than client cadence");
        if(fault==8)check(last_change==0,"native collision loss is never added back");
        if(fault==9) {
            program::execute_resistance(fixture::rider.core,next,writer);
            check(writes==2,"a failed native writer retires its budget and lease");
        }
        program::release("test");fixture::gesture_permitted=true;
    }
    // Every existing directional mapping keeps its exact native ordinary and
    // Nollie identity. Both analog and D-pad input use the same journal.
    struct FlipCase {std::int16_t direction;program::Action action;int ordinary,nollie;};
    const std::array flip_cases{
        FlipCase{0,program::Action::kickflip,2,17},
        FlipCase{1,program::Action::flip_360,11,29},
        FlipCase{1,program::Action::varial_kickflip,5,23},
        FlipCase{2,program::Action::pop_shove_it,4,19},
        FlipCase{3,program::Action::varial_heelflip,8,21},
        FlipCase{4,program::Action::kickflip,2,17},
        FlipCase{6,program::Action::heelflip,3,18},
        FlipCase{7,program::Action::hardflip,9,20},
        FlipCase{8,program::Action::impossible,36,38},
        FlipCase{9,program::Action::inward_heelflip,6,24}};
    for(const auto& target:flip_cases)for(bool nollie:{false,true})for(bool dpad:{false,true}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        fixture::observed.flip_id=nollie?16:1;
        auto mapped=definition();mapped.rules.clear();mapped.capture_buttons|=0x80;
        for(const auto& item:flip_cases) {
            auto rule=definition().rules[0];rule.action=item.action;rule.direction=item.direction;
            if(item.action==program::Action::flip_360)rule.modifier=7;
            mapped.rules.push_back(rule);
        }
        check(program::configure("test",mapped,100).empty(),"existing directional catalog compiles without raw actor IDs");
        program::observe(0,up,100,true);
        auto pressed=down;
        if(target.action==program::Action::flip_360)pressed.buttons|=0x80;
        const auto code=target.direction;
        const bool left=code==1 || code==4 || code==7,right=code==3 || code==6 || code==9;
        const bool above=code>=7,below=code>=1 && code<=3;
        if(dpad)pressed.buttons|=static_cast<std::uint16_t>((above?1:0)|(below?2:0)|(left?4:0)|(right?8:0));
        else {
            pressed.left_x=static_cast<std::int16_t>(left?-20000:right?20000:0);
            pressed.left_y=static_cast<std::int16_t>(below?-20000:above?20000:0);
        }
        const auto before=fixture::requests;
        program::observe(0,pressed,101,true);
        check(fixture::requests==before+1 && fixture::selection==(nollie?target.nollie:target.ordinary),
            "original directional edge selects exact supported native identity");
        auto changed=pressed;changed.left_x=changed.left_y=0;changed.buttons=0x4000;
        program::observe(0,changed,102,true);
        check(fixture::requests==before+1,"a held X or later direction cannot replay or substitute another native flip");
        const auto subscribe=program::steps("test",std::nullopt,102);
        check(subscribe.has_value(),"subscribe before ordinary actor evaluation");
        const auto serial=fixture::next_ticket;
        check(fixture::delivery.intent(serial,103) && fixture::delivery.commit(serial,104),"commit ordinary actor");
        fixture::step(105);
        check(fixture::delivery.initialize(serial,107),"evaluate ordinary actor");
        fixture::step(106); // Same callback race as live physics publishing a just-older step.
        fixture::step(108);
        fixture::observed.airborne=false;fixture::observed.rail_family=true;fixture::observed.state=401;
        fixture::step(109);
        const auto rows=program::steps("test",subscribe->cursor,109);
        check(rows && rows->count==4 && rows->rows[0].air_flip<0 && rows->rows[1].air_flip<0 &&
            rows->rows[2].air_flip==(nollie?target.nollie:target.ordinary) &&
            rows->rows[2].frame.flip_id==(nollie?16:1) && rows->rows[2].rail_flip<0 &&
            rows->rows[3].air_flip<0 && rows->rows[3].rail_flip<0,
            "ordinary confirmation excludes committed, future and landed rows and never grants rail relief");
        program::release("test");masked=pressed;
        check(!program::mask(0,masked) && masked==pressed,"directional mappings restore original stock input on unload");
    }
    namespace grab=skater_actions::grabs;
    const auto grab_definition=[](std::string name) {
        auto value=definition();value.capture_buttons=0x7000;value.capture_triggers=3;
        value.control_order={13,14,16,17};
        auto& rule=value.rules[0];rule.action=program::Action::grab;rule.grab=std::move(name);
        rule.cancel_controls=0x39030;
        rule.pattern.steps[0].code=13;
        return value;
    };
    // AC286: the game had taken a flip and a grab came before its next step.
    // The step then said nothing of the flip and four of six were not scored.
    for(const bool taken:{true,false}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;fixture::delivery={};
        fixture::observed.flip_id=1;
        auto both=grab_definition("basic_bs_grab");both.press_wait=program::PressWaitPolicy{250,300,250};
        auto flip=definition().rules[0];flip.action=program::Action::kickflip;both.rules.push_back(flip);both.capture_buttons|=0x4000;
        check(program::configure("test",both,100).empty(),"flip then grab configures");
        program::observe(0,up,100,true);
        auto pad=up;pad.buttons=0x4000;program::observe(0,pad,101,true);
        const auto serial=fixture::next_ticket;const auto grabs_before=grab::requests;
        const auto from=program::steps("test",std::nullopt,102);
        check(from && fixture::delivery.intent(serial,103) && fixture::delivery.commit(serial,104),"the flip is on its way");
        fixture::step(105);
        if(taken)check(fixture::delivery.initialize(serial,107),"the game takes the flip");
        else check(fixture::delivery.cancel(serial,107),"the game drops the flip");
        program::observe(0,up,108,true);
        pad.buttons=0x2000;program::observe(0,pad,109,true);
        check(grab::requests==grabs_before+1,"the grab is accepted before the next step");
        fixture::step(112);fixture::step(113);
        const auto rows=program::steps("test",from->cursor,113);
        check(rows && rows->count==3 && rows->rows[1].air_flip==(taken?2:-1),
            taken?"a flip the game took is still published after a grab follows it":"a flip the game dropped is never published");
        program::release("test");
    }
    for(const auto name:{"basic_bs_grab","melon","nosegrab","indy","tailgrab","japan","benihana","airwalk"})
    for(bool mirror:{false,true})for(unsigned rate:{30u,60u,120u}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        fixture::observed.stance_and_push=mirror?0u:0x20u;
        const auto before=grab::requests;
        check(program::configure("test",grab_definition(name),100).empty(),"declared grab acquires native service and output");
        program::observe(0,up,100,true);
        const input::PadOutput grab_button{0x2000};
        program::observe(0,grab_button,101,true);
        check(grab::requests==before+1 && grab::selected==grab::find(name),"original grab edge selects exact closed profile");
        check(grab::last_request.physical_pressed_at==101 && grab::last_request.input_sequence &&
            grab::last_request.air_episode.number==fixture::observed.airborne_episode,
            "native request retains physical timestamp, sequence and flight");
        auto delivered=grab_button;check(program::mask(0,delivered),"grab uses existing reserved output");
        const auto expected=grab::physical_control(grab::find(name)->control(),mirror);
        check(delivered.left_trigger==((expected.hands&1u)?255:0) &&
            delivered.right_trigger==((expected.hands&2u)?255:0) && !(delivered.buttons&0x2000),
            "native hand producer uses qualified leading-foot convention without passing original B");
        check(delivered.right_x==expected.x && delivered.right_y==expected.y,
            "native selector preserves vertical sign and horizontal stance interpretation");
        const auto subscribe=program::steps("test",std::nullopt,101);
        check(subscribe.has_value(),"subscribe before grab evaluation");
        fixture::step(102,rate);
        const auto& req=grab::last_request;
        const auto id=grab::selected->actor_index+1;
        const grab::Delivery receipt{fixture::rider,req.generations,req.air_episode,req.input_sequence,110,id};
        for(unsigned fault=0;fault<8;++fault) {
            grab::evaluated=receipt;
            if(fault==0)++grab::evaluated.owner.entity;
            if(fault==1)++grab::evaluated.sequence;
            if(fault==2)++grab::evaluated.air.number;
            if(fault==3)++grab::evaluated.air.departure;
            if(fault==4)++grab::evaluated.lineage.action;
            if(fault==5)grab::evaluated.evaluated_at=100;
            if(fault==6)grab::evaluated.profile=999;
            if(fault==7)grab::evaluated.evaluated_at=118;
            fixture::step(110+fault,rate);
        }
        grab::evaluated=receipt;fixture::step(119,rate);
        const auto rows=program::steps("test",subscribe->cursor,119);
        check(rows && rows->count==10 && rows->rows[9].air_grab==id && req.input_sequence &&
              rows->rows[9].air_grab_sequence==req.input_sequence,"confirmed actor publishes the matching physical press");
        for(unsigned i=0;i<9;++i)check(!rows->rows[i].air_grab && !rows->rows[i].air_grab_sequence,
            "missing, foreign or stale grab publishes neither profile nor press");
        std::uint64_t now=119;
        for(unsigned frame=0;frame<rate;++frame) {
            now+=(1000u+rate-1)/rate;fixture::step(now,rate);
            program::observe(0,grab_button,now,true);delivered=grab_button;program::mask(0,delivered);
        }
        check(grab::requests==before+1 && grab::holding,"held original input renews the same request instead of replaying it");
        fixture::action_published=false;program::observe(0,grab_button,now+1,true);
        delivered=grab_button;program::mask(0,delivered);
        check(grab::holding && !delivered.left_trigger && !delivered.right_trigger,
            "publication gap retains bounded lease but supplies no uncorrelated native hand output");
        fixture::action_published=true;program::observe(0,grab_button,now+2,true);
        delivered=grab_button;program::mask(0,delivered);
        check(grab::requests==before+1 && (delivered.left_trigger || delivered.right_trigger),
            "correlation recovery never recreates the physical press");
        program::observe(0,up,now+3,true);delivered=up;program::mask(0,delivered);
        check(!grab::holding && !delivered.left_trigger && !delivered.right_trigger,
            "physical release is forwarded to the existing native catch lease");
        program::observe(0,grab_button,now+4,true);
        check(grab::requests==before+2,"a second genuine press can request again");
        fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::step(now+5,rate);
        check(!grab::holding && !grab::selected,"original landing withdraws grab ownership");
        program::observe(0,grab_button,now+5,true);
        fixture::observed.airborne=true;fixture::observed.state=201;fixture::observed.contacts=0;
        ++fixture::observed.airborne_episode;fixture::step(now+6,rate);
        program::observe(0,grab_button,now+6,true);
        check(grab::requests==before+2,"held B never replays in a later flight");
        program::release("test");delivered=grab_button;
        check(!grab::owned && !program::mask(0,delivered) && delivered==grab_button,"unload releases service and original controller output");
    }
    for(const int pop_id:{1,16})for(bool tap_released:{false,true}) {
        program::cancel_all();fixture::gesture_permitted=true;fixture::action_published=true;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,int id) {
            skater_control::Sample sample{true,state,state>=200?2u:1u};
            sample.words[1]=state>=200?0u:0xc000u;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,id,6},false,1.0f/60.0f);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.0f/60.0f,false});
        };
        publish(10000,100,-1);
        auto combined=launch;combined.rules.resize(1);combined.capture_buttons|=0x2000;
        combined.capture_triggers=3;combined.control_order={12,13,14,16,17};
        combined.rules[0].action=pop_id==16?program::Action::nollie:program::Action::ollie;
        auto follow=grab_definition("nosegrab").rules[0];
        follow.pattern.required_tags=2;follow.after_release=true;follow.pattern.window_ms=300;
        combined.rules.push_back(follow);
        check(program::configure("test",combined,10000).empty(),"original pop plus immediate grab configures");
        program::observe(0,up,10000,true);program::observe(0,a_down,10001,true);
        masked=a_down;program::mask(0,masked);
        publish(10017,103,pop_id);program::observe(0,a_down,10017,true);
        program::observe(0,up,10019,true);masked=up;program::mask(0,masked);
        const auto before=grab::requests;
        program::observe(0,input::PadOutput{0x2000},10020,true);
        if(tap_released)program::observe(0,up,10021,true);
        check(grab::requests==before,"ground-origin B cannot manufacture AIR admission");
        // The crouch keeps two steps of its own before the flick.
        for(const auto at:{10034u,10043u}) {
            const input::PadOutput rest=tap_released?up:input::PadOutput{0x2000};
            publish(at,103,pop_id);program::observe(0,rest,at,true);masked=rest;program::mask(0,masked);
        }
        publish(10051,200,pop_id);publish(10068,201,-1);
        program::observe(0,tap_released?up:input::PadOutput{0x2000},10068,true);
        check(grab::requests==before+1 && grab::last_request.physical_pressed_at==10020 &&
            grab::last_request.physical_released_at==(tap_released?10021u:0u) && grab::holding==!tap_released,
            "quick original B follows only its own delivered pop, preserving pre-admission release");
        program::observe(0,tap_released?up:input::PadOutput{0x2000},10069,true);
        check(grab::requests==before+1,"completed quick tap cannot replay on the next AIR sample");
    }
    program::cancel_all();fixture::reset_frame();
    fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.contacts=0xc000;
    check(program::configure("test",grab_definition("melon"),100).empty(),"claimed ground-trigger fixture configures");
    program::observe(0,up,100,true);
    input::PadOutput setup{};setup.left_trigger=255;program::observe(0,setup,101,true);
    const auto press=program::press("test",16,0,false,101);
    const auto claimed=press?program::press("test",16,press->sequence,true,101):std::nullopt;
    check(claimed && claimed->claimed,"Lua claims original ground setup trigger");
    fixture::observed.airborne=true;fixture::observed.state=201;fixture::observed.contacts=0;
    ++fixture::observed.airborne_episode;fixture::step(102);
    setup.buttons=0x2000;const auto before_claimed=grab::requests;
    program::observe(0,setup,102,true);
    check(grab::requests==before_claimed+1,"held claimed setup trigger is not a new competing flight command");
    program::cancel_all();
    for(unsigned fault=0;fault<7;++fault) {
        program::cancel_all();fixture::reset_frame();auto value=grab_definition("melon");
        if(fault==0)value.rules[0].grab="madonna";
        if(fault==1)value.capture_triggers=1;
        if(fault==2)value.capture_buttons=0x4000;
        if(fault==3)value.rules[0].cancel_controls|=0x2000;
        if(fault==4)value.rules[0].pattern.steps[0].edge=input::ControlEdge::release;
        if(fault==5)value.rules[0].cancel_controls=0x40000;
        if(fault==6)value.rules[0].action=program::Action::kickflip;
        check(!program::configure("test",value,100).empty(),"unsupported identity or unsafe held channel declaration is refused");
        check(!grab::owned,"invalid declaration never acquires native grab ownership");
    }
    for(unsigned fault=0;fault<5;++fault) {
        program::cancel_all();fixture::reset_frame();const auto before=grab::requests;
        check(program::configure("test",grab_definition("nosegrab"),100).empty(),"cancellation fixture owns native grab service");
        program::observe(0,up,100,true);program::observe(0,input::PadOutput{0x2000},101,true);
        if(fault==0)program::observe(0,input::PadOutput{0x3000},102,true);
        if(fault==1) {auto pad=input::PadOutput{0x2000};pad.right_trigger=255;program::observe(0,pad,102,true);}
        if(fault==2)program::observe(0,std::nullopt,102,true);
        if(fault==3)program::observe(0,input::PadOutput{0x2000},102,false);
        if(fault==4) {++fixture::observed.owner_generation;program::observe(0,input::PadOutput{0x2000},102,true);}
        check(!grab::holding && grab::requests==before+1,"conflicting input, missing controller, focus loss or owner replacement cancels without replay");
        program::cancel_all();
    }
    program::cancel_all();fixture::reset_frame();
    const auto foreign_grab=grab::acquire_session();grab::tick(foreign_grab,true);
    check(!program::configure("test",grab_definition("melon"),100).empty() && grab::available(foreign_grab),
        "program cannot override an unrelated native grab owner");
    check(!fixture::session,"failed combined acquisition releases its new flip session");
    grab::release_session(foreign_grab);
    for(unsigned scenario=0;scenario<5;++scenario) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        auto combo_definition=definition();
        combo_definition.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        combo_definition.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        program::Rule balance_rule;balance_rule.action=program::Action::balance_rear;
        balance_rule.pattern=pair;balance_rule.pattern.required_tags=1;balance_rule.pattern.priority=5;
        combo_definition.rules.push_back(balance_rule);
        check(program::configure("test",combo_definition,100).empty(),"owned flip-to-balance handoff setup");
        program::observe(0,up,100,true);program::observe(0,down,101,true);
        program::observe(0,up,102,true);fixture::gesture_permitted=false;
        auto manual_positive=up;manual_positive.left_y=20000;
        auto manual_negative=up;manual_negative.left_y=-20000;
        program::observe(0,manual_positive,110,true);program::observe(0,manual_negative,120,true);
        check(program::status("test")->requests==1 && !program::status("test")->balance.pending,
            "Manual footprint waits behind its own first flip without claiming support");
        if(scenario==1) {
            for(std::uint64_t now=130;now<900;now+=10) {
                fixture::step(now);program::observe(0,manual_negative,now,true);
            }
        }
        if(scenario==2){fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.contacts=0xc000;}
        if(scenario==3)++fixture::observed.airborne_episode;
        if(scenario==4)manual_negative.buttons=0x1000;
        const auto admitted_at=scenario==1?900u:130u;
        fixture::gesture_permitted=true;fixture::step(admitted_at);
        program::observe(0,manual_negative,admitted_at,true);
        const auto result=program::status("test");
        check(result && result->requests==(scenario==0?2u:1u),
            "only timely same-flight ownership handoff admits the original Manual");
        if(scenario==0) {
            check(result->balance.pending && result->balance.recognized_at==120,
                "balance keeps its original physical recognition time across actor handoff");
            program::observe(0,manual_negative,131,true);
            check(program::status("test")->requests==2,"successful balance handoff consumes the footprint once");
        }
    }
    for(bool grab_released:{false,true}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        auto combo_definition=grab_definition("melon");
        combo_definition.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        combo_definition.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        program::Rule balance_rule;balance_rule.action=program::Action::balance_rear;
        balance_rule.pattern=pair;balance_rule.pattern.required_tags=1;balance_rule.pattern.priority=5;
        combo_definition.rules.push_back(balance_rule);
        check(program::configure("test",combo_definition,100).empty(),"owned grab-to-balance handoff setup");
        program::observe(0,up,100,true);program::observe(0,input::PadOutput{0x2000},101,true);
        fixture::gesture_permitted=false;
        auto manual_positive=up;manual_positive.left_y=20000;
        auto manual_negative=up;manual_negative.left_y=-20000;
        if(!grab_released)manual_positive.buttons=manual_negative.buttons=0x2000;
        program::observe(0,manual_positive,110,true);program::observe(0,manual_negative,120,true);
        check(program::status("test")->requests==1,"native catch gets no competing Manual output");
        fixture::gesture_permitted=true;fixture::step(130);
        manual_negative.buttons=0;program::observe(0,manual_negative,130,true);
        const auto result=program::status("test");
        check(result && result->requests==(grab_released?2u:1u),
            "only an originally released grab can hand its pending Manual through the native catch");
    }
    // Native rail selector owns launch identity, including early Nollie/Quick
    // Ollie departure. Exercise the production program against real state history.
    fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::from_grind,
        std::vector<skater_actions::StickStep>{{0,0,-20000},{18,0,22000},{21,0,0},{56,0,0}});
    fixture::catalog->prepared.emplace_back(std::uint8_t{2},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}});
    fixture::catalog->prepared.back().held_air_steps={{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}};
    // AC149 run2. Native 403 selected Ollie, rose through 200 into 201,
    // then retired its flip selector while the authored RS tail was live.
    enum class Tail { clean, late, trigger, button, actor, gap, expired, landing, flight, selection, owner, held, repeat, prefix, prefix_trigger, between,
                      start, back, preheld, corrupt, start_wait, back_wait, prior };
    for(bool nose:{false,true})for(auto fault:{Tail::clean,Tail::late,Tail::trigger,Tail::button,Tail::actor,Tail::gap,
       Tail::expired,Tail::landing,Tail::flight,Tail::selection,Tail::owner,Tail::held,Tail::repeat,Tail::prefix,Tail::prefix_trigger,Tail::between,
       Tail::start,Tail::back,Tail::preheld,Tail::corrupt,Tail::start_wait,Tail::back_wait,Tail::prior}) {
        const bool admit=fault==Tail::clean || fault==Tail::late || fault==Tail::prior;
        const unsigned terminal_at=fault==Tail::late?756u:740u;
        fixture::action_published=true;
        program::cancel_all();fixture::gesture_permitted=true;
        fixture::motion_available=true;fixture::motion_missing=false;fixture::motion_state_mismatch=false;
        fixture::root_missing=false;fixture::root_nonfinite=false;fixture::motion_owner_changed=false;
        fixture::motion_state_override=0;fixture::publication_available=false;fixture::actor_permitted=true;
        skater_control::State native;
        auto publish=[&](unsigned at) {
            const auto time=at-100;
            skater_control::Sample sample;sample.valid=true;
            sample.state=time>=350?201u:time>=248?200u:403u;
            sample.crouch_mode=time>=281?2u:time>=182?0u:1u;
            sample.words[1]=0x40u;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,time>=182 && time<401?1:-1,6},false,1.f/30);
            if(time>=762) {
                if(fault==Tail::landing) {
                    fixture::observed.state=101;fixture::observed.airborne=false;
                    fixture::observed.contacts=0xc000;++fixture::observed.air_departure;
                }
                if(fault==Tail::flight)++fixture::observed.airborne_episode;
                if(fault==Tail::selection)++fixture::observed.selection_generation;
                if(fault==Tail::owner)++fixture::observed.owner_generation;
            }
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/30,false});
        };
        publish(100);
        // Shipped order. Start and Back are cancel bits but emit no tokens.
        auto value=definition();value.control_order={13,14,15,12,8,16,6,9,17,7};
        value.capture_buttons=0xf38f;value.capture_triggers=3;
        auto& pop=value.rules[0];pop.action=program::Action::ollie;pop.pattern.required_tags=4;pop.pattern.steps[0].code=12;
        value.axis_projection=input::AxisProjection{12800,13057,3,2,false};
        value.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        program::Rule balance_rule;balance_rule.action=program::Action::balance_rear;
        balance_rule.pattern=pair;balance_rule.pattern.required_tags=1;balance_rule.pattern.priority=5;
        if(fault==Tail::expired)value.balance->air_request_ms=10;
        if(nose) {
            balance_rule.action=program::Action::balance_front;
            std::swap(balance_rule.pattern.steps[0],balance_rule.pattern.steps[1]);
        }
        value.rules.push_back(balance_rule);
        check(program::configure("test",value,100).empty(),"released rail Manual setup");
        program::observe(0,up,100,true);
        constexpr unsigned publications[]={16,49,83,115,148,182,216,248,281,350,374,401,432,458,
            495,528,563,592,628,660,696,730,762,791,821,864,893};
        std::uint64_t terminal_sequence{};
        bool pressure=false;
        for(unsigned t=0;t<=920;++t) {
            for(unsigned publication:publications)if(t==publication)publish(100+t);
            if(t%4!=0)continue;
            auto pad=t<140 || fault==Tail::held?a_down:up;
            if(t>=528 && t<616)pad.left_y=nose?-29201:29198;
            if(t>=terminal_at && t<880)pad.left_y=nose?29198:-29201;
            fixture::action_published=!(fault==Tail::gap && t==748) && !(fault==Tail::corrupt && t==648);
            fixture::gesture_permitted=!(fault==Tail::actor && t==748);
            if(t==748 && fault==Tail::trigger)pad.right_trigger=255;
            if(t==748 && fault==Tail::button)pad.buttons=0x2000;
            if(t==748 && fault==Tail::repeat)pad.buttons=0x1000;
            if(t==528 && fault==Tail::prefix)pad.buttons=0x2000;
            if(t==528 && fault==Tail::prefix_trigger)pad.right_trigger=255;
            if(t==632 && fault==Tail::between)pad.buttons=0x2000;
            if((t==632 && fault==Tail::start) || (t==748 && fault==Tail::start_wait))pad.buttons=0x10;
            if((t==632 && fault==Tail::back) || (t==748 && fault==Tail::back_wait))pad.buttons=0x20;
            if(t==508 && fault==Tail::prior)pad.buttons=0x10;
            if(t>=480 && t<552 && fault==Tail::preheld)pad.left_trigger=255;
            const auto at=101+t;
            program::observe(0,pad,at,true);program::mask(0,pad);
            const auto report=program::status("test");
            if(!report) {
                check(fault==Tail::owner,"only a changed owner can terminate this program");
                break;
            }
            if(t==terminal_at && fault!=Tail::held) {
                terminal_sequence=report->last_sequence;
                // A button pressed after the first throw has already parted the pair.
                const bool parted=fault==Tail::between || fault==Tail::prefix;
                check(report->matches==(parted?1u:2u) && report->requests==1 && !report->balance.holding &&
                      report->gesture.phase==program::GestureDelivery::Phase::releasing,
                      "the authored rail tail retains stick ownership");
            }
            if(t==760 && fault!=Tail::held)
                check(!report->balance.pending && !report->balance.holding && report->requests==1,
                      "no pressure or request while the original pop is still playing");
            if(report->balance.holding) {
                check(admit && report->gesture.phase==program::GestureDelivery::Phase::delivered &&
                      report->balance.input_sequence==terminal_sequence && report->balance.recognized_at==101+terminal_at &&
                      !report->balance.supported,"only the original held airborne pair can prepare a landing");
                check(program::hold("test",program::Hold::balance,true,at,terminal_sequence).empty(),
                      "renew only the same Manual");
                if(pad.right_y==(nose?20000:-20000))pressure=true;
            }
        }
        const auto result=program::status("test");
        check(admit?(result && result->requests==2 && pressure):(!result || !result->balance.recognized_at),
              "one airborne Manual only after a completed owned rail pop");
    }
    retired_rail_exit_cases();
    // AC66: X may be released before the first airborne sample. State 701
    // was absent on both takes. The selected jump and mode did not change
    // together. Use the real controller matcher for both original contexts.
    for(bool tre:{false,true}) for(int fault:{0,1,2,3,4}) for (auto rail:{400u,404u}) for (auto delay:{65u,157u,215u}) for (auto rate:{30u,60u,120u}) {
        program::cancel_all();fixture::gesture_permitted=true;
        fixture::motion_available=true;fixture::motion_missing=false;fixture::motion_state_mismatch=false;
        fixture::root_missing=false;fixture::root_nonfinite=false;fixture::motion_owner_changed=false;
        fixture::motion_state_override=0;fixture::publication_available=false;fixture::actor_permitted=true;
        skater_control::State native;
        auto publish=[&](unsigned at) {
            const auto time=at-100;
            const bool off=time>=345, air=time>=(rail==400?411u:378u);
            skater_control::Sample sample;sample.valid=true;
            sample.state=air?201u:off?200u:rail;
            sample.crouch_mode=air || time>=378?2u:time>=279?0u:1u;
            sample.words[1]=!off && rail==404 && time<312?0x34040u:0x40u;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,time>=279?1:-1,6},false,1.0f/static_cast<float>(rate));
            if(fixture::listener)fixture::listener({fixture::rider,{},{},fixture::observed,at,1.0f/static_cast<float>(rate),false});
        };
        publish(100);
        auto value=definition();value.control_order={12,14,16,17};value.capture_buttons=0xf30f;value.capture_triggers=3;value.observe_motion=true;
        auto& pop=value.rules[0];pop.action=program::Action::ollie;pop.pattern.required_tags=4;pop.pattern.steps[0].code=12;
        auto flip=definition().rules[0];flip.pattern.window_ms=300;
        if(tre) {
            value.capture_buttons|=0x80;
            flip.action=program::Action::flip_360;flip.direction=std::int16_t{1};flip.modifier=7;
        } else {flip.repeat_limit=3;flip.repeat_ms=300;flip.cancel_controls=0x3b030;}
        value.rules.push_back(flip);flip.pattern.required_tags=4;flip.after_release=true;value.rules.push_back(flip);
        auto err=program::configure("test",value,100);if(!err.empty())std::cerr<<err<<"\n";check(err.empty(),"stall setup");
        program::observe(0,up,100,true);
        auto before=fixture::requests;
        unsigned step=1;
        for(unsigned tick=1;tick<=540;++tick) {
            if (tick>=step*1000/rate){publish(tick+100);++step;}
            if(tick%8!=1)continue;
            auto pad=tick<181?a_down:tick>=181+delay && tick<264+delay?down:up;
            if(tre && pad.buttons==down.buttons)pad.buttons|=0x86;
            program::observe(0,pad,tick+100,true);program::mask(0,pad);
        }
        check(fixture::requests==before+1 && fixture::selection==(tre?11:2) && fixture::armed_from_rail,
            "one rail flip after released X on coping or in flight");
        const auto serial=fixture::next_ticket;
        check(fixture::delivery.intent(serial,641) && fixture::delivery.commit(serial,642),"rail authoring commit");
        if(fault!=1)check(fixture::delivery.initialize(serial,643),"advancing rail evaluation");
        const auto subscribe=program::steps("test",std::nullopt,643);
        check(subscribe.has_value(),"subscribe before the confirmed exit");
        for(unsigned tick=541;tick<=800;tick++) {
            if(tick>=step*1000/rate){publish(tick+100);++step;}
            if(tick%8==1){auto pad=up;program::observe(0,pad,tick+100,true);program::mask(0,pad);}
        }
        const auto steps=program::steps("test",subscribe->cursor,900);
        check(steps && steps->count>=2 && steps->rows[steps->count-1].frame.flip_id==1 &&
              steps->rows[steps->count-1].air_flip<0 && steps->rows[steps->count-1].rail_flip==(fault==1?-1:tre?11:2),"keep the original selector and publish only real initialization");
        auto trigger=up;
        const auto control=fault==2?16u:17u;
        if(control==16)trigger.left_trigger=255;else trigger.right_trigger=255;
        program::observe(0,trigger,901,true);
        const auto edge=program::press("test",control,0,false,901);
        check(edge && program::press("test",control,edge->sequence,true,901)->claimed,"own a fresh trigger");
        const auto bound=program::binding("test",901);
        check(bound.has_value(),"valid binding during exit");
        program::AirMotionRequest request{*bound,control,edge->sequence,fixture::observed.physics_step,940,{1,0,2},9,
            {.05f,.00001f,.3f,.25f},0x2000};
        const auto why=program::queue_air_motion("test",request,901);
        if(!why.empty() && fault==0)std::cerr<<why<<"\n";
        check(why.empty()==(fault!=1 && fault!=2),"RT requires an initialized rail actor on a retained launch");
        if(fault==3)fixture::observed.flip_id=2;
        if(fault==4)++fixture::observed.airborne_episode;
        air_writer_calls=0;
        auto writer=[](const program::AirMotionExecution& e,std::array<float,3>& applied) noexcept {
            ++air_writer_calls;applied=e.request.velocity;return true;
        };
        program::execute_air_motion(3,902,writer);
        program::execute_air_motion(3,903,writer);
        check(air_writer_calls==(fault==0?1u:0u),"single exit writer with unchanged native ownership");
    }
    fixture::catalog->prepared.pop_back();
    for(unsigned rate:{30u,60u,120u})for(int departure:{1,16,31})for(bool early:{false,true}) {
        if(early && departure==1)continue;
        program::cancel_all();fixture::gesture_permitted=true;
        skater_control::State rail_native;
        const auto rail_publish=[&](std::uint64_t at,unsigned state,int id,std::uintptr_t selector=6) {
            skater_control::Sample sample;sample.valid=true;sample.state=state;
            sample.crouch_mode=state>=400?1u:2u;sample.words[1]=state>=400?0x4000:0;
            fixture::observed=rail_native.observe(at,{1,2,3,4,5},sample,{true,id,selector},false,1.0f/static_cast<float>(rate));
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.0f/static_cast<float>(rate),false});
        };
        rail_publish(100,401,2);
        auto rail_pop_definition=definition();rail_pop_definition.control_order={12,14};rail_pop_definition.capture_buttons=0x5000;
        auto& pop=rail_pop_definition.rules[0];pop.action=program::Action::ollie;pop.pattern.required_tags=4;pop.pattern.steps[0].code=12;
        auto rail_flip=definition().rules[0];rail_pop_definition.rules.push_back(rail_flip);
        check(program::configure("test",rail_pop_definition,100).empty(),"rail launch requires installed from-grind recipe");
        program::observe(0,up,100,true);program::observe(0,a_down,101,true);
        auto rail_output=a_down;program::mask(0,rail_output);
        check(rail_output.right_y==-20000,"rail A uses its own native recipe rather than a ground Ollie");
        rail_publish(117,401,2);
        program::observe(0,a_down,117,true);rail_output=a_down;program::mask(0,rail_output);
        rail_publish(134,401,departure);
        program::observe(0,a_down,134,true);rail_output=a_down;program::mask(0,rail_output);
        if(!early) {
            program::observe(0,up,135,true);rail_output=up;program::mask(0,rail_output);
            check(rail_output.right_y==22000,"released rail A delivers the retained from-grind endpoint");
        }
        rail_publish(151,701,departure);
        rail_publish(168,200,departure);
        if(early) {
            program::observe(0,a_down,168,true);rail_output=a_down;program::mask(0,rail_output);
            check(!rail_output.right_y,"early native departure retires the held stick before physical release");
            program::observe(0,up,169,true);
        } else program::observe(0,up,168,true);
        const auto rail_requests=fixture::requests;
        program::observe(0,down,170,true);
        check(fixture::requests==rail_requests+1 && fixture::armed_from_rail &&
            fixture::selection==(departure==16?17:2),"actual rail departure identity selects one exact native follow-up actor");
        program::observe(0,down,171,true);
        check(fixture::requests==rail_requests+1,"held rail follow-up cannot replay");
    }
    // A late flip needs the native launch to outlast its early exit. Hold it
    // only for a released rail pop with a declared flip, and only until the
    // flip window closes. Holding never requests, arms or blocks anything.
    for(int which=0;which<6;++which) {
        program::cancel_all();fixture::gesture_permitted=true;
        const bool rail=which!=1,flips=which!=2;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,int id) {
            skater_control::Sample sample;sample.valid=true;sample.state=state;
            sample.crouch_mode=state>=400?1u:state==100?0u:2u;
            sample.words[1]=state>=400?0x4000:state==100?0xc000:0;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,id,6},false,1.0f/60.0f);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.0f/60.0f,false});
        };
        const auto poll=[&](const input::PadOutput& pad,std::uint64_t at) {
            program::observe(0,pad,at,true);auto output=pad;program::mask(0,output);
        };
        const unsigned support=rail?401u:100u;
        publish(100,support,rail?2:-1);
        auto value=definition();value.control_order={12,14};value.capture_buttons=0x5000;
        value.rules[0].action=program::Action::ollie;value.rules[0].pattern.required_tags=4;value.rules[0].pattern.steps[0].code=12;
        auto flip=definition().rules[0];flip.pattern.window_ms=300;
        if(flips)value.rules.push_back(flip);
        check(program::configure("test",value,100).empty(),"launch hold fixture");
        poll(up,100);poll(a_down,101);
        publish(117,support,rail?2:-1);poll(a_down,117);
        publish(134,support,1);poll(a_down,134);
        fixture::launch_holds=0;fixture::launch_until=0;
        const auto ticket=fixture::next_ticket;
        poll(up,135);
        publish(151,rail?701u:103u,1);poll(up,151);
        check(!fixture::launch_holds,"a launch still on its support is not held");
        publish(168,200,1);poll(up,168);
        publish(185,201,1);poll(up,185);
        const bool expected=rail && flips;
        check((fixture::launch_holds>0)==expected && fixture::launch_until==(expected?485u:0u),
            "hold only a released rail pop with a flip rule, until its window closes");
        check(fixture::next_ticket==ticket,"holding a launch arms no actor");
        if(!expected)continue;
        if(which==3) {
            publish(202,100,1);poll(up,202);
            check(!fixture::launch_until,"landing releases the launch");
        } else if(which==4) {
            fixture::gesture_permitted=false;publish(202,201,1);poll(up,202);
            check(!fixture::launch_until,"another actor owner releases the launch");
            fixture::gesture_permitted=true;
        } else if(which==5) {
            std::uint64_t at=202;
            for(;at<520;at+=17){publish(at,201,1);poll(up,at);if(at<485)check(fixture::launch_until==485,"polling never extends the hold");}
            const auto holds=fixture::launch_holds;
            publish(at,201,1);poll(up,at);
            check(fixture::launch_holds==holds,"an expired window is not renewed");
        } else {
            publish(202,201,1);const auto requests=fixture::requests;poll(down,210);
            check(fixture::requests==requests+1 && fixture::armed_from_rail,"a held launch still admits its flip");
        }
        program::cancel_all();
    }
    for(unsigned fault=0;fault<7;++fault) {
        program::cancel_all();fixture::gesture_permitted=true;
        skater_control::State rail_native;
        const auto rail_publish=[&](std::uint64_t at,unsigned state,int id,std::uintptr_t selector=6) {
            skater_control::Sample sample;sample.valid=true;sample.state=state;
            sample.crouch_mode=state>=400?1u:2u;sample.words[1]=state>=400?0x4000:0;
            fixture::observed=rail_native.observe(at,{1,2,3,4,5},sample,{true,id,selector},false,1.0f/60.0f);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.0f/60.0f,false});
        };
        rail_publish(100,401,2);
        auto value=definition();value.control_order={12,14};value.capture_buttons=0x5000;
        value.rules[0].action=program::Action::ollie;value.rules[0].pattern.required_tags=4;value.rules[0].pattern.steps[0].code=12;
        value.rules.push_back(definition().rules[0]);
        check(program::configure("test",value,100).empty(),"rail proof negative fixture");
        program::observe(0,up,100,true);program::observe(0,a_down,101,true);
        auto output=a_down;program::mask(0,output);
        rail_publish(117,401,16);program::observe(0,a_down,117,true);
        if(fault==1)rail_publish(134,701,31); // Jump identity cannot change after departure.
        if(fault==2)rail_publish(134,100,16); // An unrelated ground endpoint cannot bridge the proof.
        rail_publish(151,200,16,fault==3?7:6);
        if(fault==4) {fixture::gesture_permitted=false;fixture::step(152);}
        if(fault==5) {
            for(std::uint64_t at=251;at<=751;at+=100)rail_publish(at,200,16);
        }
        if(fault==6) {++fixture::observed.owner_generation;fixture::step(152);}
        const auto now=fault==5?752u:153u;
        if(fault!=0)program::observe(0,up,now,true);
        auto flip_pad=down;if(fault==0)flip_pad.buttons|=0x1000;
        const auto count_before=fixture::requests;
        program::observe(0,flip_pad,now+1,true);
        check(fixture::requests==count_before,
            "missing release, changed jump/selector, ground interruption, actor loss, expiry and owner replacement refuse rail followup");
        fixture::gesture_permitted=true;
    }
    for(bool repress:{false,true})for(bool queued:{false,true}) {
        program::cancel_all();fixture::gesture_permitted=true;
        skater_control::State rail_native;
        const auto rail_publish=[&](std::uint64_t at,unsigned state,int id) {
            skater_control::Sample sample;sample.valid=true;sample.state=state;
            sample.crouch_mode=state>=400?1u:2u;sample.words[1]=state>=400?0x4000:0;
            fixture::observed=rail_native.observe(at,{1,2,3,4,5},sample,{true,id,6},false,1.0f/60.0f);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.0f/60.0f,false});
        };
        rail_publish(100,401,2);
        auto value=definition();value.control_order={13,15,12};value.capture_buttons=0xb000;value.capture_triggers=3;
        auto& pop=value.rules[0];pop.action=program::Action::ollie;pop.pattern.required_tags=4;pop.pattern.steps[0].code=12;
        program::Rule align;align.action=program::Action::rail_tail;align.pattern=pop.pattern;align.pattern.steps[0].code=15;
        align.pattern.priority=4;align.cancel_controls=0x37030;value.rules.push_back(align);
        program::Rule grab;grab.action=program::Action::grab;grab.grab="melon";grab.cancel_controls=0x39030;
        grab.pattern=value.rules[0].pattern;grab.pattern.steps[0].code=13;grab.pattern.required_tags=queued?4:1;
        grab.after_release=queued;value.rules.push_back(grab);
        const auto rail_config_error=program::configure("test",value,100);
        if(!rail_config_error.empty())std::cerr<<rail_config_error<<'\n';
        check(rail_config_error.empty(),"held rail-pressure handoff fixture");
        const input::PadOutput y_pad{0x8000},ay_pad{0x9000},by_pad{0xa000};
        program::observe(0,up,100,true);program::observe(0,y_pad,101,true);
        auto output=y_pad;program::mask(0,output);check(output.right_y==-20000,"original Y owns pressure");
        program::observe(0,ay_pad,102,true);output=ay_pad;program::mask(0,output);
        rail_publish(117,401,1);program::observe(0,ay_pad,117,true);
        program::observe(0,y_pad,118,true);output=y_pad;program::mask(0,output);
        const auto grab_count=skater_actions::grabs::requests;
        if(queued)program::observe(0,by_pad,119,true);
        if(repress) {
            const input::PadOutput only_b{0x2000};
            program::observe(0,queued?only_b:up,120,true);
            program::observe(0,queued?by_pad:y_pad,121,true);
        }
        rail_publish(134,701,1);rail_publish(151,200,1);
        program::observe(0,by_pad,154,true);
        if(skater_actions::grabs::requests!=grab_count+(repress?0u:1u))
            std::cerr<<"rail grab repress="<<repress<<" queued="<<queued<<" requests="<<skater_actions::grabs::requests-grab_count
                <<" phase="<<static_cast<unsigned>(program::status("test")->gesture.phase)
                <<" delivered="<<program::status("test")->requests<<'\n';
        check(skater_actions::grabs::requests==grab_count+(repress?0u:1u),
            "only the consumed held rail command retires for the exact pop-to-grab; fresh Y still conflicts");
        if(!repress) {
            fixture::gesture_permitted=false;fixture::step(168);program::observe(0,by_pad,168,true);
            output=by_pad;program::mask(0,output);
            check(output.left_trigger || output.right_trigger,"native grab retains its own hands after pop-selector ownership ends");
            program::observe(0,y_pad,169,true);output=y_pad;program::mask(0,output);
            check(!output.left_trigger && !output.right_trigger,"original B release ends grab even while retired grind Y remains held");
        }
    }
    const auto rail_definition=[](program::Action action) {
        auto value=definition();value.capture_buttons=0x8000;value.capture_axes=12;
        value.control_order={15};
        auto& rail_rule=value.rules[0];rail_rule.action=action;rail_rule.pattern.steps[0].code=15;
        rail_rule.cancel_controls=0x37030;
        auto on_rail=rail_rule;on_rail.pattern.required_tags=4;value.rules.push_back(on_rail);
        return value;
    };
    // Same rule that holds the native stick. The journal grants no second claim.
    for(unsigned hz:{30u,60u,120u})for(unsigned fault=0;fault<26;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::rider={1,2,3,4,5};
        fixture::observed.flip_id=-1;
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=fixture::catalog_ready=true;
        fixture::motion_missing=fixture::publication_available=false;
        fixture::motion_velocity={.1f,fault==13?3.f:-3.f,-2.f};air_writer_fault=0;
        auto def=rail_definition(program::Action::rail_align);
        def.capture_triggers=3;def.observe_motion=true;def.control_order={15,16,17};
        def.rail_entry=program::RailEntryPolicy{15,0x37030};
        check(program::configure("approach",def,100).empty(),"rail approach configures");
        input::PadOutput neutral{},button{0x8000};
        program::observe(0,neutral,100,true);fixture::step(110,hz);
        program::observe(0,button,111,true);
        const auto edge=program::press("approach",15,0,false,111);
        const auto owner=program::binding("approach",111);
        check(edge && !edge->claimed && owner && program::status("approach")->requests==1,"original rail method owns Y");
        grind_target::test_target=grind_target::Target{true,false,{}};
        program::AirMotionRequest request{*owner,15,edge->sequence,2,165,{.1f,-3.f,-1.f},9.81f,
            {.05f,.00001f,.6f,.25f},0x37030};
        if(!fault) {
            auto overspeed=request;
            overspeed.velocity[2]=-.29f;
            check(!program::queue_air_motion("approach",overspeed,112).empty(),"reject a 1.71 m/s approach");
        }
        if(fault==10)request.velocity[1]+=.1f;
        if(fault==11)request.velocity[2]=2.f;
        if(fault==12)++request.sequence;
        if(fault==13)request.velocity[1]=3.f;
        if(fault==14)grind_target::test_target->targeting=true;
        if(fault==15)grind_target::test_target.reset();
        if(fault==16)request.limits.velocity=1.f;
        if(fault==17)program::observe(0,neutral,112,true);
        if(fault==18)request.gravity=0;
        const auto refusal=program::queue_air_motion("approach",request,113);
        check(refusal.empty()==(fault<10 || fault>=19),"check exact rail hold, descent, existing target and correction bounds");
        if(fault==1)program::observe(0,neutral,114,true);
        if(fault==2)grind_target::test_target->targeting=true;
        if(fault==3)grind_target::test_target.reset();
        if(fault==4) {program::observe(0,neutral,114,true);program::observe(0,button,115,true);}
        if(fault==5)++fixture::observed.airborne_episode;
        if(fault==6)++fixture::observed.contact_generation;
        if(fault==7) {button.left_trigger=255;program::observe(0,button,114,true);}
        if(fault==8)fixture::observed.rail_family=true;
        if(fault==9)grind_target::test_target->available=false;
        auto when=116u;
        if(fault>=19) {
            when=110u+1000u/hz;
            fixture::step(when,hz);
            if(fault!=20)program::observe(0,button,when,true);
            // A published step can precede the next poll. The same live input
            // survives that step until the original deadline or a release.
            if(fault==21)grind_target::test_target->targeting=true;
            if(fault==22)when=165;
            if(fault==23)program::observe(0,neutral,when,true);
        }
        const auto prior_writes=air_writer_calls;
        const auto approach_writer=[](const program::AirMotionExecution& candidate,std::array<float,3>& applied) noexcept {
            check(candidate.rail_trajectory && candidate.request.control==15 && !candidate.redirect &&
                !candidate.request.face.lip,"only the owned rail press submits a trajectory without body writes");
            return air_writer(candidate,applied);
        };
        air_writer_fault=fault==24?1u:fault==25?2u:0u;
        program::execute_air_motion(3,when,approach_writer);program::execute_air_motion(3,when+1,approach_writer);
        air_writer_fault=0;
        const bool sent=fault==0 || fault==19 || fault==20;
        check(air_writer_calls==prior_writes+((sent || fault>=24)?1u:0u),"one write only while the same Y still owns the approach");
        if(refusal.empty()) {
            const auto result=program::air_motion_receipt("approach");
            const auto expected=sent?program::AirMotionReceipt::State::trajectory_submitted:
                program::AirMotionReceipt::State::refused;
            check(result && result->state==expected && result->sequence==edge->sequence &&
                (!sent || result->velocity==request.velocity),"trajectory receipt never implies physical publication");
        }
        if(!fault) {
            check(program::rail_entry(fixture::rider,117).decision==program::RailEntryDecision::allow &&
                !program::queue_air_motion("approach",request,117).empty(),"correction spends no second press and leaves selection native");
            program::observe(0,neutral,118,true);
            check(program::rail_entry(fixture::rider,118).decision!=program::RailEntryDecision::allow,
                "release after correction still cancels the catch");
            program::observe(0,button,119,true);
            const auto renewed=program::press("approach",15,0,false,119);
            check(renewed && renewed->sequence>edge->sequence &&
                program::rail_entry(fixture::rider,119).decision==program::RailEntryDecision::allow,
                "fresh Y may still acquire a rail");
            request.sequence=renewed->sequence;
            check(program::queue_air_motion("approach",request,120)=="rail approach already used for this flight",
                "a fresh Y cannot redirect the same launch twice");
        }
        program::release("approach");grind_target::test_target.reset();
    }
    // Orthogonal controls to the existing B-after-RT tests. Use the real mask and observer.
    for(const auto action:{program::Action::rail_align,program::Action::rail_nose,program::Action::rail_tail})
    for(const auto fault:{"released","held","pending","different","both","foreign","stale","released_y","failed","level"}) {
        const std::string_view which{fault};
        program::cancel_all();fixture::reset_frame();fixture::rider={1,2,3,4,5};
        fixture::observed.flip_id=-1;
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=fixture::catalog_ready=true;
        fixture::motion_missing=fixture::publication_available=false;
        fixture::motion_velocity={4,5,6};air_writer_fault=0;
        auto rail_flight=rail_definition(action);rail_flight.capture_triggers=3;rail_flight.observe_motion=true;rail_flight.control_order={15,16,17};
        check(program::configure("flight",rail_flight,100).empty(),"Y-after-RT configures");
        input::PadOutput neutral{},rt{},y{0x8000};rt.right_trigger=255;
        program::observe(0,neutral,100,true);fixture::step(110);
        program::observe(0,rt,120,true);
        const auto edge=program::press("flight",17,0,false,120);
        check(edge && program::press("flight",17,edge->sequence,true,120)->claimed,"Y-after-RT claimed");
        const auto owner=*program::binding("flight",120);
        program::AirMotionRequest request{owner,17,edge->sequence,2,160,{5,3,6},9,
            {.05f,.00001f,.3f,.25f},0xf030};
        request.face={{46,54,68.4f},{.48f,.6f,.64f},{1,2,3},{}};request.face.owner.value=8;
        if(which=="level")request.face={};
        check(program::queue_air_motion("flight",request,120).empty(),"Y-after-RT queued");
        if(which!="pending")program::execute_air_motion(3,which=="failed"?161:125,air_writer);
        const auto receipt=program::air_motion_receipt("flight");
        using State=program::AirMotionReceipt::State;
        check(receipt && receipt->state==(which=="pending"?State::pending:which=="failed"?State::refused:State::submitted),"Y fixture expected receipt");
        const auto offset=which=="failed"?40u:0u;
        program::observe(0,(which=="released" || which=="different")?neutral:rt,126+offset,true);
        fixture::step(140+offset);
        if(which!="released")y.right_trigger=255;
        if(which=="both")y.left_trigger=255;
        if(which=="foreign")++fixture::observed.airborne_episode;
        if(which=="stale")++fixture::observed.mode_generation;
        const auto before=program::status("flight")->requests;
        program::observe(0,y,142+offset,true);
        auto out=y;program::mask(0,out);
        const auto count=program::status("flight")->requests-before;
        const auto desired=action==program::Action::rail_nose?20000:action==program::Action::rail_tail?-20000:0;
        const bool accepted=which=="released" || which=="held" || which=="level" || which=="released_y";
        check(count==(accepted?1u:0u),"only a spent original RT yields to the new Y press");
        check(out.right_y==(accepted?desired:0),"the new Y press owns its rail pressure");
        program::observe(0,which=="released_y"?rt:y,145+offset,true);
        out={};program::mask(0,out);
        check(out.right_y==(accepted && which!="released_y"?desired:0),"pressure follows the original Y hold");
        program::observe(0,which=="released_y"?neutral:input::PadOutput{0x8000},148+offset,true);
        out={};program::mask(0,out);
        check(program::status("flight")->requests-before==count,"old Y is not replayed after RT release");
    }
    for(const auto action:{program::Action::rail_align,program::Action::rail_nose,program::Action::rail_tail})
    for(unsigned rate:{30u,60u,120u}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        check(program::configure("test",rail_definition(action),100).empty(),"native rail input methods configure");
        const input::PadOutput grind_button{0x8000};
        program::observe(0,up,100,true);program::observe(0,grind_button,101,true);
        const int expected=action==program::Action::rail_nose?20000:action==program::Action::rail_tail?-20000:0;
        auto output=grind_button;program::mask(0,output);
        check(program::status("test")->requests==1 && !output.buttons && !output.right_x && output.right_y==expected,
            "original AIR Y selects only the declared native rail pressure method");
        fixture::observed.airborne=false;fixture::observed.rail_family=true;fixture::observed.state=401;
        ++fixture::observed.action_generation;++fixture::observed.contact_generation;fixture::step(110,rate);
        program::observe(0,grind_button,110,true);output=grind_button;program::mask(0,output);
        check(output.right_y==expected && program::status("test")->requests==1,
            "continuous original AIR-to-rail physics retains the held method without inventing another request");
        fixture::observed.state=403;++fixture::observed.action_generation;fixture::step(120,rate);
        program::observe(0,grind_button,120,true);output=grind_button;program::mask(0,output);
        check(output.right_y==expected,"native rail class changes preserve original pressure ownership");
        program::observe(0,up,121,true);output=up;program::mask(0,output);
        check(!output.right_x && !output.right_y,"original Y release withdraws rail pressure");
        program::observe(0,grind_button,122,true);
        check(program::status("test")->requests==2,"new physical Y can select pressure on an established rail");
        fixture::observed.rail_family=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::step(130,rate);
        program::observe(0,grind_button,130,true);output=grind_button;program::mask(0,output);
        check(!output.right_y && program::status("test")->requests==2,"physical ground contact retires pressure and never replays held Y");
        program::release("test");output=grind_button;
        check(!program::mask(0,output) && output==grind_button,"rail OFF restores original stock controller");
    }
    for(unsigned rate:{30u,60u,120u})for(bool late_listener:{false,true})for(bool same_ms:{false,true})
    for(const auto action:{program::Action::rail_align,program::Action::rail_nose,program::Action::rail_tail}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        check(program::configure("test",rail_definition(action),100).empty(),"rail live-gap fixture configures");
        const input::PadOutput grind_button{0x8000};
        program::observe(0,up,100,true);program::observe(0,grind_button,101,true);
        const int expected=action==program::Action::rail_nose?20000:action==program::Action::rail_tail?-20000:0;
        std::uint64_t at=101;
        for(unsigned index=0;index<5;++index) {
            if(!same_ms || !(index%2))at+=(1000u+rate-1)/rate;
            ++fixture::observed.physics_step;fixture::observed.sampled_at=at;
            fixture::observed.physics_seconds=1.f/static_cast<float>(rate);
            if(index==1) {
                fixture::observed.airborne=false;fixture::observed.rail_family=true;fixture::observed.state=401;
                ++fixture::observed.contact_generation;++fixture::observed.action_generation;
            }
            const auto dispatch=[&] {fixture::listener({fixture::rider,{},{},fixture::observed,at,1.f/static_cast<float>(rate),false});};
            if(!late_listener)dispatch();
            fixture::action_published=index==0 || index==4;
            program::observe(0,grind_button,at,true);auto output=up;program::mask(0,output);
            check(output.right_y==(fixture::action_published?expected:0) && !output.right_x,
                "owned rail method resumes after live gaps and emits nothing while uncorrelated");
            if(late_listener)dispatch();
            check(program::status("test")->requests==1,"rail gap and duplicate timestamp never repeat the input request");
        }
        fixture::action_published=false;
        program::observe(0,up,at+1,true);auto output=up;program::mask(0,output);
        check(!output.right_y,"original release still cancels recovered rail pressure");
        program::observe(0,grind_button,at+2,true);
        fixture::action_published=true;program::observe(0,grind_button,at+3,true);
        output=up;program::mask(0,output);
        check(!output.right_y && program::status("test")->requests==1,
            "a fresh press during an uncorrelated gap cannot inherit the retired rail owner");
    }
    program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
    fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;fixture::observed.contacts=0xc000;
    check(program::configure("test",rail_definition(program::Action::rail_tail),100).empty(),"rail publication-order setup");
    program::observe(0,up,100,true);
    // The shared producer has published AIR but the control listener has not run.
    fixture::observed.airborne=true;fixture::observed.state=200;fixture::observed.mode=2;
    fixture::observed.contacts=0;++fixture::observed.physics_step;fixture::observed.sampled_at=110;
    ++fixture::observed.airborne_episode;++fixture::observed.action_generation;++fixture::observed.contact_generation;
    program::observe(0,input::PadOutput{0x8000},110,true);
    auto published_rail=up;program::mask(0,published_rail);
    check(program::status("test")->requests==1 && published_rail.right_y==-20000,
        "published original AIR admits rail input without requiring a second physical edge");
    fixture::listener({fixture::rider,{}, {},fixture::observed,110,1.f/60.f,false});
    published_rail=up;program::mask(0,published_rail);
    check(published_rail.right_y==-20000,"identical later physics listener cannot cancel the admitted rail owner");
    for(bool live_gap:{false,true})for(unsigned fault=0;fault<7;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        check(program::configure("test",rail_definition(program::Action::rail_tail),100).empty(),"rail cancellation setup");
        const input::PadOutput grind_button{0x8000};
        program::observe(0,up,100,true);program::observe(0,grind_button,101,true);
        if(fault==0)++fixture::observed.owner_generation;
        if(fault==1)++fixture::observed.physics_step; // Observer must reject a missing intermediate physical callback.
        if(fault==2)fixture::observed.valid=false;
        if(fault==3)fixture::gesture_permitted=false;
        if(fault==4)fixture::observed.sampled_at=1;
        if(fault!=4)fixture::step(110);
        auto conflict=grind_button;if(fault==5)conflict.buttons|=0x4000;
        fixture::action_published=!live_gap;
        program::observe(0,conflict,fault==4?251:110,fault!=6);
        auto output=up;program::mask(0,output);
        check(!output.right_x && !output.right_y,"owner loss, skipped physics, missing/stale proof, competing actor/input and OFF retire rail pressure");
        fixture::action_published=true;
    }
    program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
    for(unsigned axes=0;axes<16;++axes) {
        program::cancel_all();fixture::reset_frame();
        auto axes_definition=definition();axes_definition.capture_axes=static_cast<std::uint8_t>(axes);
        check(program::configure("test",axes_definition,100).empty(),"generic physical axis capture accepted");
        const input::PadOutput raw_axes{0,0,0,12000,-13000,14000,-15000};
        program::observe(0,raw_axes,100,true);auto output=raw_axes;
        check(program::mask(0,output),"owned axis replacement");
        check(output.left_x==((axes&1u)?0:raw_axes.left_x) && output.left_y==((axes&2u)?0:raw_axes.left_y) &&
              output.right_x==((axes&4u)?0:raw_axes.right_x) && output.right_y==((axes&8u)?0:raw_axes.right_y),
              "only declared axes are masked; steering stays original");
        const auto axes_original=program::press("test",0,0,false,100);
        check(axes_original && axes_original->capture.pad==raw_axes,"camera and recognition retain original pre-mask axes");
        program::release("test");output=raw_axes;
        check(!program::mask(0,output) && output==raw_axes,"OFF restores every original axis");
    }
    // Real program extra-edge FIFO, native counter withdrawal and cancellation.
    namespace repeat_service=skater_actions::held_flips;
    const auto repeats=[&](int id=2) {
        auto value=definition();value.rules[0].action=id==2?program::Action::kickflip:program::Action::heelflip;
        value.rules[0].repeat_limit=3;value.rules[0].repeat_ms=300;value.rules[0].cancel_controls=0x3b030;
        fixture::catalog->prepared.clear();
        fixture::catalog->prepared.emplace_back(static_cast<std::uint8_t>(id),false,skater_actions::NativeGestureContext::ground,
            std::vector<skater_actions::StickStep>{{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}});
        fixture::catalog->prepared.back().held_air_steps={{0,0,0},{2,-24000,-24000},{5,24000,24000},{8,0,0}};
        return value;
    };
    for(const int id:{2,3})for(const unsigned rate:{30u,60u,120u}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        check(program::configure("test",repeats(id),100).empty(),"repeat catalog and original caller policy accepted");
        const auto native_before=fixture::requests;
        program::observe(0,up,100,true);program::observe(0,down,101,true);
        fixture::gesture_permitted=false; // Exact own request still awaiting native initialization.
        program::observe(0,up,110,true);program::observe(0,down,111,true);
        program::observe(0,up,120,true);program::observe(0,down,121,true);
        check(fixture::requests==native_before+1 && program::status("test")->requests==1,
            "rapid double/triple retains exactly one base native actor while it is pending");
        fixture::gesture_permitted=true;
        repeat_service::observed={true,true,false,false,false,id,0,122};
        fixture::step(122,rate);program::observe(0,down,122,true);
        check(fixture::requests==native_before+1 && program::status("test")->requests==3,
            "both queued physical extra edges prepare and extend one native held gesture");
        auto output=up;program::mask(0,output);
        bool delivered{};
        for(std::uint64_t now=130;now<=230;now+=10) {
            repeat_service::observed={true,true,false,true,true,id,0,now};
            fixture::step(now,rate);program::observe(0,down,now,true);
            output=up;program::mask(0,output);delivered=delivered || output.right_x || output.right_y;
        }
        check(delivered,"extra-edge input delivers the existing native right-stick gesture");
        repeat_service::observed={true,true,false,true,true,id,1,240};
        fixture::step(240,rate);program::observe(0,up,240,true);output=up;program::mask(0,output);
        check(output.right_x || output.right_y,"triple owns the native hold after one extra rotation");
        repeat_service::observed={true,true,false,true,true,id,2,250};
        fixture::step(250,rate);program::observe(0,up,250,true);output=up;program::mask(0,output);
        check(!output.right_x && !output.right_y,"native second extra rotation withdraws input for the native catch");
        check(fixture::requests==native_before+1,"count observations never manufacture another native actor");
    }
    for(unsigned fault=0;fault<8;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        check(program::configure("test",repeats(),100).empty(),"repeat cancellation setup");
        program::observe(0,up,100,true);program::observe(0,down,101,true);
        repeat_service::observed={true,true,false,false,false,2,0,110};
        program::observe(0,up,110,true);program::observe(0,down,111,true);
        check(program::status("test")->requests==2,"second physical press starts original held input");
        if(fault==0)++fixture::observed.owner_generation;
        if(fault==1)++fixture::observed.airborne_episode;
        if(fault==2)++fixture::observed.action_generation;
        if(fault==3)fixture::observed.stance_and_push^=0x20u;
        if(fault==4){fixture::observed.airborne=false;fixture::observed.state=100;}
        if(fault==5)repeat_service::observed.valid=false;
        auto interrupted=up;if(fault==6)interrupted.buttons=0x1000;
        fixture::step(120);
        program::observe(0,interrupted,120,fault!=7);
        auto output=up;program::mask(0,output);
        check(!output.right_x && !output.right_y,"native ownership/contact/stance loss, missing evidence, input conflict and OFF withdraw held output");
    }
    for(unsigned fault=0;fault<6;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        check(program::configure("test",repeats(),100).empty(),"late/preparation rejection setup");
        const auto before=fixture::requests;
        program::observe(0,up,100,true);program::observe(0,down,101,true);
        repeat_service::observed={true,true,false,false,false,2,0,110};
        if(fault==0)repeat_service::observed.prepare=true;
        if(fault==1)repeat_service::observed.extra_rotations=1;
        if(fault==2)repeat_service::observed.holding=true;
        if(fault==3)repeat_service::observed.id=3;
        if(fault==4)repeat_service::observed.valid=false;
        if(fault==5)repeat_service::observed.sampled_at=1000;
        program::observe(0,up,110,true);program::observe(0,down,111,true);
        check(program::status("test")->requests==1 && fixture::requests==before+1,
            "prepare window, caught/held native action, wrong identity, missing and future observations never admit a second gesture");
        for(std::uint64_t now=120;now<450;now+=10) {
            fixture::step(now);program::observe(0,up,now,true);
        }
        repeat_service::observed={true,true,false,false,false,2,0,450};
        fixture::step(450);program::observe(0,up,450,true);
        auto output=up;program::mask(0,output);
        check(program::status("test")->requests==1 && !output.right_x && !output.right_y,
            "expired or refused extra input cannot execute after native evidence arrives");
    }
    program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
    check(program::configure("test",repeats(),100).empty(),"pending actor preparation history setup");
    program::observe(0,up,100,true);program::observe(0,down,101,true);
    fixture::gesture_permitted=false;
    repeat_service::observed={true,true,true,false,false,2,0,110};
    program::observe(0,up,110,true);program::observe(0,down,111,true);
    repeat_service::observed={true,true,false,false,false,2,0,120};
    fixture::gesture_permitted=true;fixture::step(120);program::observe(0,up,120,true);
    check(program::status("test")->requests==1,
        "own pending actor cannot hide an already passed native preparation window");
    program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
    check(program::configure("test",repeats(),100).empty(),"double counter setup");
    program::observe(0,up,100,true);program::observe(0,down,101,true);
    repeat_service::observed={true,true,false,false,false,2,0,110};
    program::observe(0,up,110,true);program::observe(0,down,111,true);
    repeat_service::observed={true,true,false,true,true,2,1,120};
    fixture::step(120);program::observe(0,up,120,true);
    auto caught=up;program::mask(0,caught);
    check(!caught.right_x && !caught.right_y && program::status("test")->requests==2,
        "double withdraws at exactly one native extra rotation");
    program::observe(0,down,121,true);
    check(program::status("test")->requests==2,"third edge cannot restart a caught double");
    program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
    auto invalid_repeat=repeats();invalid_repeat.rules[0].action=program::Action::hardflip;
    check(!program::configure("test",invalid_repeat,100).empty(),"unsupported repeat never substitutes an unrelated native actor");
    invalid_repeat=repeats();invalid_repeat.rules[0].repeat_ms=0;
    check(!program::configure("test",invalid_repeat,100).empty(),"repeat needs an explicit physical input interval");
    invalid_repeat=repeats();invalid_repeat.capture_buttons=0;
    check(!program::configure("test",invalid_repeat,100).empty(),"repeat cannot duplicate a control still delivered to stock gameplay");
    const auto foreign_held=repeat_service::acquire_session();repeat_service::tick(foreign_held,1,true);
    check(!program::configure("test",repeats(),100).empty() && !fixture::session,
        "held observer conflict refuses configuration and releases new base actor session");
    repeat_service::release_session(foreign_held);
    program::cancel_all();
    // An already owned supported turn follows original physics when a live
    // action read is temporarily uncorrelated at native phase/contact changes.
    for(unsigned hz:{30u,60u,120u})for(unsigned trigger:{16u,17u})for(unsigned gap=0;gap<4;++gap) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned contacts) {
            skater_control::Sample sample{true,state,1};sample.words[1]=contacts;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/static_cast<float>(hz));
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.f/static_cast<float>(hz),false});
        };
        publish(100,100,0xc000);auto configured=definition();configured.capture_triggers=3;
        configured.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        configured.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("test",configured,100).empty(),"supported-turn publication fixture configures");
        program::observe(0,up,100,true);auto pressed=up;
        if(trigger==16)pressed.left_trigger=255;else pressed.right_trigger=255;
        publish(110,100,0xc000);program::observe(0,pressed,110,true);
        const auto edge=program::press("test",trigger,0,false,110);
        check(edge && program::support_turn("test",{trigger,edge->sequence,540,
            skater_control::RevertSide::frontside},110).empty(),"original trigger owns supported turn before any gap");
        skater_control::RevertPlayback expected;
        check(expected.start(110,skater_control::RevertSide::frontside,{false,true,false,0,true},true),
            "compare the existing continuous native landing trajectory");
        bool gap_seen=false,nonzero_seen=false;
        for(unsigned i=1;i<=hz*3/4;++i) {
            const auto elapsed=static_cast<std::uint64_t>(i)*1000/hz;
            const auto at=110+elapsed;
            const auto phase=elapsed<130?100u:elapsed<600?101u:100u;
            const auto contacts=elapsed>=180 && elapsed<600?0x4000u:0xc000u;
            publish(at,phase,contacts);
            const auto gap_at=gap==1?100u:gap==2?150u:200u;
            const bool unavailable=gap && !gap_seen && elapsed>=gap_at;
            fixture::action_published=!unavailable;
            program::observe(0,pressed,at,true);
            auto packet=pressed;program::mask(0,packet);
            const auto wanted=expected.sample(at,true);
            const bool exact=packet.left_x==wanted.left_x && packet.left_y==wanted.left_y &&
                packet.right_x==wanted.right_x && packet.right_y==wanted.right_y;
            if(!exact)std::cerr<<"supported turn rate="<<hz<<" trigger="<<trigger
                <<" gap="<<gap<<" elapsed="<<elapsed<<"\n";
            check(exact,"owned supported turn retains its exact trajectory through unavailable live action");
            check(!packet.left_trigger && !packet.right_trigger,
                "owned trigger is not replayed into stock gameplay during a publication gap");
            const auto status=program::status("test");
            check(status && status->requests==1 && !status->balance.supported && !status->balance.holding,
                "retained turn observation creates no new admission or supported Manual");
            if(unavailable) {check(nonzero_seen,"gap follows actual nonzero native turn delivery");gap_seen=true;}
            nonzero_seen=nonzero_seen || packet.left_x || packet.left_y;
            fixture::action_published=true;
        }
        check(nonzero_seen && (!gap || gap_seen),"bounded trajectory and requested gap were exercised");
        program::release("test");auto restored=pressed;program::mask(0,restored);
        check(restored==pressed,"OFF restores stock packet after supported-turn gap");
    }
    for(unsigned trigger:{16u,17u})for(unsigned fault=0;fault<13;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned phase,unsigned contacts) {
            skater_control::Sample sample{true,phase,1};sample.words[1]=contacts;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/60);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.f/60,false});
        };
        publish(100,100,0xc000);auto configured=definition();configured.capture_triggers=3;
        configured.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        configured.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("test",configured,100).empty(),"supported-turn gap refusal fixture configures");
        program::observe(0,up,100,true);auto pressed=up;
        if(trigger==16)pressed.left_trigger=255;else pressed.right_trigger=255;
        publish(110,100,0xc000);program::observe(0,pressed,110,true);
        const auto edge=program::press("test",trigger,0,false,110);
        const program::SupportTurnRequest request{trigger,edge->sequence,540,skater_control::RevertSide::frontside};
        if(fault==12) {
            fixture::action_published=false;
            check(!program::support_turn("test",request,110).empty(),
                "transport-only original frame cannot admit a new supported turn");
            program::observe(0,pressed,110,true);auto packet=pressed;program::mask(0,packet);
            check(!packet.left_x && !packet.left_y && !packet.right_x && !packet.right_y &&
                program::status("test")->requests==0,"missing action admission creates no output or request");
            fixture::action_published=true;program::release("test");continue;
        }
        check(program::support_turn("test",request,110).empty(),"refusal begins with an owned supported turn");
        publish(130,101,0xc000);program::observe(0,pressed,130,true);
        auto first=pressed;program::mask(0,first);
        check(first.left_x!=0,"refusal follows actual nonzero turn delivery");
        fixture::action_published=false;
        std::uint64_t at=140;
        if(fault==0)fixture::observed.valid=false;
        if(fault==1)++fixture::observed.owner.rig;
        if(fault==2)++fixture::observed.owner_generation;
        if(fault==3)at=281; //151ms old original frame and publication interval.
        if(fault==4)fixture::observed.sampled_at=at+1;
        if(fault==5)pressed.buttons=0x1000;
        if(fault==6)program::release("test");
        if(fault==7)fixture::gesture_permitted=false;
        if(fault==8)publish(at,201,0);
        if(fault==9)fixture::step(at,60,true);
        if(fault==10)program::cancel_all();
        if(fault==11) {
            fixture::observed.valid=false;
            fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.f/60,false});
        }
        program::observe(0,pressed,at,true);auto packet=pressed;program::mask(0,packet);
        check(!packet.left_x && !packet.left_y && !packet.right_x && !packet.right_y,
            "invalid, changed, stale, future, conflicting or retired turn never uses fallback authority");
        fixture::action_published=true;fixture::gesture_permitted=true;program::release("test");
    }
    for(unsigned hz:{30u,60u,120u})for(unsigned trigger:{16u,17u})for(bool nose:{false,true})for(bool air_edge:{false,true})for(bool staged:{false,true}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned contacts) {
            skater_control::Sample sample{true,state,state==201?2u:1u};sample.words[1]=contacts;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/static_cast<float>(hz));
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.f/static_cast<float>(hz),false});
        };
        publish(100,air_edge?201u:100u,air_edge?0u:0xc000u);
        auto controlled=projected;controlled.rules[0].action=nose?program::Action::balance_front:program::Action::balance_rear;
        controlled.rules[0].pattern.required_tags=2;
        if(nose)std::swap(controlled.rules[0].pattern.steps[0],controlled.rules[0].pattern.steps[1]);
        controlled.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        controlled.support_turn=skater_control::SupportTurnPolicy{1500,150};
        controlled.capture_triggers=3;
        check(program::configure("test",controlled,100).empty(),"supported turn program configures");
        program::observe(0,up,100,true);
        auto physical=up;
        if(trigger==16)physical.left_trigger=255;else physical.right_trigger=255;
        publish(110,air_edge?201u:100u,air_edge?0u:0xc000u);program::observe(0,physical,110,true);
        const auto edge=program::press("test",trigger,0,false,110);
        check(edge && edge->sequence && !edge->claimed,"original support trigger remains unclaimed");
        const program::SupportTurnRequest request{trigger,edge->sequence,540,skater_control::RevertSide::frontside};
        const std::uint64_t started=staged?150:air_edge?120:110;
        if(staged) {
            auto reserve=request;reserve.reserve=true;
            const auto before=program::status("test")->requests;
            check(program::support_turn("test",reserve,110).empty(),"reservation claims input before native turn support");
            check(program::support_turn("test",reserve,110).empty(),"same reservation is idempotent");
            auto renewed=reserve;renewed.valid_until++;
            check(!program::support_turn("test",renewed,110).empty(),"reservation cannot renew its original deadline");
            auto redirected=reserve;redirected.side=skater_control::RevertSide::backside;
            check(!program::support_turn("test",redirected,110).empty(),"reserved input cannot change turn side");
            check(!program::press("test",trigger,edge->sequence,true,110),"reserved edge is unavailable to setup and other policies");
            auto packet=physical;program::mask(0,packet);
            check(!packet.left_x && !packet.left_y && !packet.right_x && !packet.right_y &&
                program::status("test")->requests==before,"reservation alone cannot actuate a native turn");
            check(!program::hold("test",program::Hold::push,true,110).empty(),"automatic pushing cannot interrupt reserved input");
        }
        if(air_edge)
            check(!program::support_turn("test",request,110).empty(),"AIR edge cannot start a supported turn before contact");
        if(staged) {
            for(unsigned i=0;i<2;++i) {
                const std::uint64_t at=120+10*i;
                publish(at,air_edge?201u:100u,air_edge?0u:0xc000u);
                physical.left_y=static_cast<std::int16_t>((i==0)==nose?-20000:20000);
                program::observe(0,physical,at,true);
                const auto waiting=program::status("test")->balance;
                check(!waiting.pending && !waiting.holding,"a Manual gesture cannot steal support before the reserved turn starts");
            }
            physical.left_y=0;
        }
        if(air_edge || staged) {
            publish(started,100,0xc000);program::observe(0,physical,started,true);
        }
        check(program::support_turn("test",request,started).empty(),"owned original trigger starts bounded support turn");
        check(!program::support_turn("test",request,started).empty() &&
            !program::press("test",trigger,edge->sequence,true,started),"one original trigger cannot execute two actions");
        std::uint64_t admitted{};
        for(unsigned i=1;i<=hz*4;++i) {
            const auto at=started+static_cast<std::uint64_t>(i)*1000/hz;
            const bool turning=i<hz/2;
            publish(at,turning?101u:100u,turning?0xc000u:(nose?0x8000u:0x4000u));
            physical.left_y=static_cast<std::int16_t>(i==1?(nose?-20000:20000):i==2?(nose?20000:-20000):0);
            program::observe(0,physical,at,true);
            const auto status=program::status("test");
            check(status.has_value(),"native supported-turn owner persists");
            if(status->balance.pending || status->balance.holding)
                check(program::hold("test",program::Hold::balance,true,at,status->balance.input_sequence).empty(),
                    "same successor input renews bounded native balance");
            auto packet=physical;program::mask(0,packet);
            if(i>=2)check(packet.right_y==(nose?20000:-20000),"held original turn trigger cannot cancel partial successor");
            if(!turning) {
                check(!packet.left_x && !packet.left_y,"native return owns lateral steering release");
                if(status->balance.supported && !admitted)admitted=at;
            }
        }
        check(admitted && fixture::observed.sampled_at-admitted>=3000 &&
            program::status("test")->balance.supported,"same native support continues beyond three seconds");
        program::release("test");auto restored=physical;
        check(!program::mask(0,restored) && restored==physical,"unload restores original controller after compound turn");
    }
    for(unsigned trigger:{16u,17u})for(unsigned fault=0;fault<10;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned state,unsigned contacts) {
            skater_control::Sample sample{true,state,state==201?2u:1u};sample.words[1]=contacts;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/60);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.f/60,false});
        };
        publish(100,201,0);
        auto configured=definition();configured.capture_triggers=3;
        configured.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        configured.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("test",configured,100).empty(),"reservation cancellation fixture configures");
        program::observe(0,up,100,true);auto physical=up;
        if(trigger==16)physical.left_trigger=255;else physical.right_trigger=255;
        publish(110,201,0);program::observe(0,physical,110,true);
        const auto edge=program::press("test",trigger,0,false,110);
        program::SupportTurnRequest request{trigger,edge->sequence,540,skater_control::RevertSide::frontside,true};
        check(program::support_turn("test",request,110).empty(),"original AIR edge reserves without executing");
        if(fault==0) { // A quick tap's later release stays owned through landing.
            publish(120,201,0);program::observe(0,up,120,true);
            const auto reserved_release=program::press("test",trigger,0,false,120);
            check(reserved_release && reserved_release->released && !reserved_release->claimed &&
                !program::press("test",trigger,edge->sequence,true,120),"reservation consumes its later physical release");
        }
        if(fault==1) {publish(540,201,0);program::observe(0,physical,540,true);}
        if(fault==2) {fixture::gesture_permitted=false;program::tick(120,true);fixture::gesture_permitted=true;}
        if(fault==3) {
            auto conflict=physical;conflict.buttons=0x1000;
            publish(120,201,0);program::observe(0,conflict,120,true);
        }
        if(fault==4) {
            publish(120,201,0);program::observe(0,up,120,true);
            publish(130,201,0);program::observe(0,physical,130,true);
        }
        if(fault==5)program::release("test");
        if(fault==6)program::observe(0,physical,120,false);
        if(fault==7) {++fixture::observed.owner_generation;program::tick(120,true);}
        if(fault==8) {
            publish(120,100,0xc000);program::observe(0,physical,120,true);
            publish(130,201,0);program::observe(0,physical,130,true);
        }
        if(fault==9) {
            ++fixture::observed.airborne_episode;
            program::observe(0,physical,120,true);
        }
        const std::uint64_t landed=fault==1?550:140;
        publish(landed,100,0xc000);program::observe(0,fault==0?up:physical,landed,true);
        request.reserve=false;
        const auto result=program::support_turn("test",request,landed);
        check(fault==0?result.empty():!result.empty(),"only uninterrupted reserved provenance can execute after landing");
        if(fault!=0) {
            auto packet=physical;program::mask(0,packet);
            check(!packet.left_x && !packet.left_y && !packet.right_x && !packet.right_y,
                "cancelled reservation cannot later produce a trajectory");
            if(fault!=4)check(!program::press("test",trigger,edge->sequence,true,landed),
                "retired reserved edge cannot replay as a setup command");
        }
    }
    for(unsigned fault=0;fault<9;++fault) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        fixture::observed.airborne=false;fixture::observed.state=100;fixture::observed.mode=1;
        fixture::observed.contacts=0xc000;fixture::observed.flip_id=-1;
        auto configured=definition();configured.capture_triggers=3;
        configured.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        configured.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("test",configured,100).empty(),"refusal setup configures");
        program::observe(0,up,100,true);auto pressed=up;pressed.right_trigger=255;
        program::observe(0,pressed,110,true);
        const auto edge=program::press("test",17,0,false,110);
        program::SupportTurnRequest request{17,edge->sequence,540,skater_control::RevertSide::frontside};
        if(fault==0)request.sequence++;
        if(fault==1)request.valid_until=110;
        if(fault==2)request.valid_until=811;
        if(fault==3)(void)program::press("test",17,edge->sequence,true,110);
        if(fault==4)fixture::observed.contacts=0x4000;
        if(fault==5)fixture::observed.airborne_episode++;
        if(fault==6)fixture::gesture_permitted=false;
        if(fault==7)request.control=16;
        if(fault==8)request.side=static_cast<skater_control::RevertSide>(2);
        check(!program::support_turn("test",request,110).empty(),"invalid provenance, support or native ownership refuses turn");
        auto packet=pressed;program::mask(0,packet);
        check(!packet.left_x && !packet.left_y && !packet.right_x && !packet.right_y,
            "refused action produces no trajectory");
    }
    for(bool repress:{false,true}) {
        program::cancel_all();fixture::reset_frame();fixture::gesture_permitted=true;
        skater_control::State native;
        const auto publish=[&](std::uint64_t at,unsigned phase) {
            skater_control::Sample sample{true,phase,1};sample.words[1]=0xc000;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{true,-1,6},false,1.f/60);
            if(fixture::listener)fixture::listener({fixture::rider,{}, {},fixture::observed,at,1.f/60,false});
        };
        publish(100,100);auto configured=definition();configured.capture_triggers=3;
        configured.balance=skater_control::BalancePolicy{1200,700,500,0xf030,0x9030,3,0};
        configured.support_turn=skater_control::SupportTurnPolicy{1500,150};
        check(program::configure("test",configured,100).empty(),"interrupted turn setup configures");
        program::observe(0,up,100,true);auto pressed=up;pressed.right_trigger=255;
        program::observe(0,pressed,110,true);
        const auto edge=program::press("test",17,0,false,110);
        check(program::support_turn("test",{17,edge->sequence,540,skater_control::RevertSide::frontside},110).empty(),
            "interrupted original turn starts");
        if(repress) {
            publish(120,101);program::observe(0,up,120,true);
            publish(130,101);program::observe(0,pressed,130,true);
            auto output=pressed;program::mask(0,output);
            check(!output.left_x && !output.left_y,"a fresh same-channel press cannot inherit the consumed-trigger exception");
        } else {
            for(std::uint64_t at=120;at<=1620;at+=20) {
                publish(at,101);program::observe(0,pressed,at,true);
                auto output=pressed;program::mask(0,output);
                if(at>=1610)check(!output.left_x && !output.left_y && !output.right_y,
                    "native preparation remains bounded without a successor or Lua renewal");
            }
        }
    }
    program::cancel_all();
    rollout_evidence_cases();
    manual_approach_cases();
    rollout_cases();
    upper_transition_pitch_cases();
    landing_drive_cases();
    landing_lane_cases();
    landing_continuation_cases();
    lip_pitch_cases();
    lip_sweep_cases();
    steep_landing_pitch_cases();
    final_air_grab_cases();
    basic_grab_reentry_cases();
    first_grab_step_cases();
    pending_basic_grab_cases();
    released_grab_turn_cases();
    grabbed_landing_pitch_cases();
    air_motion_cases();
    prepared_pop_handoff_cases();
    rolling_ollie_drop_cases();
    prepared_followup_cases();
    lip_wheel_cases();
    landing_redirect_cases(false);
    landing_redirect_cases(true);
    drop_authority_cases();
    landing_axle_cases();
    lip_crossing_cases();
    for(unsigned i=1;i<=15;++i)landing_redirect_cases(true,i);
    for(auto edge:{LandingEdge::ground,LandingEdge::after_redirect,LandingEdge::before_redirect,
            LandingEdge::late_policy,LandingEdge::before_brake,LandingEdge::unclaimed,LandingEdge::expired,
            LandingEdge::replaced,LandingEdge::conflict,LandingEdge::foreign_claim,LandingEdge::lost_face,
            LandingEdge::wrong_trigger,LandingEdge::intervening})
        for(bool nose:{false,true})landing_redirect_cases(true,1,edge,nose);
    air_stick_cases();
    grab_mode_cases();
    // AC18: a rebound can retain the authenticated native jump actor after
    // the separate selection object retires to -1. Neither -1 nor a displayed
    // trick is permission to guess the pop identity.
    for(const unsigned rate:{30u,60u,120u}) {
        for(const int pop:{1,16})for(unsigned fault=0;fault<10;++fault) {
            program::cancel_all();fixture::reset_frame();
            fixture::observed.flip_id=-1;
            fixture::actor_trick=pop;fixture::actor_reads=0;
            fixture::actor_fault=fault<=6?fault:0;
            if(fault==7)fixture::actor_trick.reset();
            if(fault==8)fixture::actor_trick=2;
            if(fault==9)fixture::observed.flip_known=false;
            const auto before=fixture::requests;
            check(program::configure("retired-pop",definition(),100).empty(),"retired native selection configures");
            program::observe(0,up,100,true);
            fixture::step(100+1000/rate,rate);
            program::observe(0,down,101+1000/rate,true);
            const auto receipt=program::status("retired-pop");
            check(fixture::requests==before+(fault==0?1u:0u),
                "retired selection requires matching original and current authenticated native jump actors");
            if(fault==0)check(fixture::selection==(pop==16?17:2) && receipt &&
                receipt->last_input_at==101+1000/rate,
                "native Ollie and Nollie actor identities retain their exact ascending flip and input time");
            fixture::actor_fault=0;fixture::actor_trick=pop;fixture::action_published=true;
            fixture::observed.valid=true;fixture::observed.flip_known=true;
            fixture::step(102+1000/rate,rate);
            program::observe(0,down,103+1000/rate,true);
            check(fixture::requests==before+(fault==0?1u:0u),
                "held or refused original input never replays when native actor observation returns");
            program::release("retired-pop");auto restored=down;
            check(!program::mask(0,restored) && restored==down,"retired actor observation cannot retain OFF output");
        }
    }
    program::cancel_all();fixture::actor_trick.reset();fixture::actor_fault=0;
    check(transfer_guide_cases::run()==0,"guided transfer paths clear both lips and refuse unsafe input");
    landing_watch_cases([](bool ok,const char* what){check(ok,what);});
    landing_hits_cases([](bool ok,const char* what){check(ok,what);});
    air_fall_cases([](bool ok,const char* what){check(ok,what);});
    later_log_cases([](bool ok,const char* what){check(ok,what);});
    landing_brush_cases([](bool ok,const char* what){check(ok,what);});
    check(fast_drop_cases::run()==0,"a fast drop touches the ramp near its lip, whatever step it ends on");
    survey::cases();
    survey::bounced_landing_cases();
    second_press_cases::run([](bool ok,const char* what){check(ok,what);});
    revert_hop_cases::run();
    curb_manual_cases::run();
    knocked_revert_cases::run();
    late_direction_cases::run([](bool ok,const char* what){check(ok,what);});
    survey::move_cases();
    survey::manual_exit_cases();
    survey::game_freeze_cases();
    survey::launch_ways_cases();
    launch_hold_cases::run();
    missed_step_cases::run();
    push_keep_cases::run();
    rail_reach_cases::jumps();
    std::cout<<checks<<" production control program checks passed\n";
}
