#pragma once
// How long the game sees a crouch decides the Ollie. In 60 recorded jumps with A
// held about 0.2 s, five steps of it gave 3.12 m/s and a launch the game itself
// ends 0.27 s after the takeoff, six gave 3.34 m/s and one that stays open. A flip
// in the air needs about 0.65 s from the press. AC329 pack5 and AC331 pack8 asked
// for one with 0.59 s left and fell. AC331 pack21 asked 30 ms before its launch
// ended, which never answered. Included where the fixture is visible.
namespace weak_pop_cases {
using namespace dingosdk;
namespace cp=control_program;
constexpr unsigned period=33;
struct Trial {unsigned held,offset,press,flip;float drop{};};
struct Seen {bool jumped{},weak{},flipped{},fell{};unsigned delay{};};
// Heights of AC331 pack8's two jumps, by the time since the takeoff.
inline float height(bool weak,unsigned ms) {
    constexpr std::array<std::array<float,3>,12> points{{{0,0,0},{100,.03f,.03f},{150,.10f,.10f},{220,.30f,.37f},
        {280,.62f,.70f},{310,.68f,.80f},{340,.73f,.87f},{410,.80f,.94f},{470,.83f,.96f},{620,.66f,.83f},{780,.27f,.42f},{890,0,0}}};
    const auto side=weak?1u:2u;
    for(std::size_t i=1;i<points.size();++i)if(static_cast<float>(ms)<=points[i][0]) {
        const float share=(static_cast<float>(ms)-points[i-1][0])/(points[i][0]-points[i-1][0]);
        return points[i-1][side]+share*(points[i][side]-points[i-1][side]);
    }
    return 0;
}
class Game {
public:
    Game(const cp::Definition& d,const Trial& t):def{d},trial{t} {}
    Seen play();
private:
    void publish(unsigned step,bool initial);
    void flips(unsigned now);
    const cp::Definition& def;
    Trial trial;
    skater_control::State native;
    Seen seen;
    std::array<std::int16_t,3> late{};
    unsigned down{},left{},asked{},asked_step{},gesture{};
    bool up_over{};
    std::uint64_t press{};
};
inline void Game::publish(unsigned step,bool initial) {
    // The game reads a stick that is about half a step old.
    const auto stick=late.front();
    if(stick<0)++down;
    else {
        if(down && stick>0 && !seen.jumped) {
            seen.jumped=true;seen.weak=down<6;left=step+1;
            seen.delay=(step*period>trial.press+trial.held)?step*period-trial.press-trial.held:0;
        }
        down=0;
    }
    const unsigned since=seen.jumped && step>=left?(step-left)*period:0;
    const bool up=seen.jumped && step>=left,air=up && since>=130;
    const unsigned state=!up?100:since<100?103:since<130?200:201;
    // A longer way down than up: the ground under the board is lower.
    const unsigned land=890+static_cast<unsigned>(trial.drop*1000);
    const bool ended=seen.weak && since>=280;
    if(air && since>=land)up_over=true;
    skater_control::Sample v{true,up_over?100u:state,up_over?1u:up?air?2u:0u:1u};
    v.words[1]=air && !up_over?0u:0xc000u;v.words[3]=down?0x2000u:0u;
    const int id=up_over || !up?-1:ended?((since<280+period)?0:-1):((since<230)?1:-1);
    const float y=since<=890?height(seen.weak,since):-static_cast<float>(since-890)*.006f;
    const float before=since<period?0:since<=890?height(seen.weak,since-period):y+.2f;
    fixture::redirect_pose=true;fixture::redirect_up={0,1,0};
    fixture::redirect_position={0,up && !up_over?y:0,0};
    fixture::motion_velocity={0,up && !up_over?(y-before)*1000/period:0,5};
    fixture::actor_trick=air && !up_over?std::optional<int>(ended?std::max(id,0):1):std::nullopt;
    fixture::request_allowed=air && !up_over && !ended;
    const auto at=1000+period*step;
    fixture::observed=native.observe(at,{1,2,3,4,5},v,{true,id,6},false,static_cast<float>(period)/1000.f);
    if(!initial)fixture::listener({fixture::rider,v,{},fixture::observed,at,fixture::observed.physics_seconds,false});
    fixture::diagnostic_sample=v;
    // The launch takes a flip in a step, unless it has ended by then.
    if(asked_step && step==asked_step+1 && !ended && !up_over) {
        (void)fixture::delivery.intent(fixture::next_ticket,at);
        (void)fixture::delivery.commit(fixture::next_ticket,at);
        (void)fixture::delivery.initialize(fixture::next_ticket,at);
        seen.flipped=true;
    }
    if(gesture && !seen.fell && up_over && at<gesture+650)seen.fell=true;
}
inline void Game::flips(unsigned now) {
    if(fixture::requests!=asked) {asked=fixture::requests;asked_step=(now-1000)/period;}
    const auto status=cp::status("weak");
    if(status && status->gesture.native_id==2 && status->gesture.press_sequence!=press) {
        press=status->gesture.press_sequence;gesture=now;seen.flipped=true;
    }
}
inline Seen Game::play() {
    cp::cancel_all();fixture::reset_frame();fixture::delivery={};
    publish(0,true);
    check(cp::configure("weak",def,1000).empty(),"a jump with a flip configures");
    asked=fixture::requests;
    unsigned row=0;
    for(unsigned now=1001;now<=1000+period*60;++now) {
        if(now==1000+period*(row+1))publish(++row,false);
        if((now+trial.offset)%8)continue;
        input::PadOutput pad{};
        if(now>=1000+trial.press && now<1000+trial.press+trial.held)pad.buttons=0x1000;
        const unsigned off=1000+left*period+trial.flip;
        if(left && now>=off && now<off+80)pad.buttons=0x4000;
        fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
        cp::tick(now,true);
        cp::observe(0,pad,now,true);
        auto out=pad;cp::mask(0,out);late={late[1],late[2],out.right_y};
        flips(now);
    }
    fixture::diagnostic_active=false;
    return seen;
}
inline cp::Definition layout() {
    auto def=definition();
    def.control_order={12,14,17};def.capture_buttons=0x5000;def.capture_triggers=3;def.observe_motion=true;
    auto flip=def.rules[0];flip.pattern.window_ms=300;
    auto& jump=def.rules[0];jump.action=cp::Action::ollie;
    jump.pattern.required_tags=2;jump.pattern.steps[0].code=12;
    def.rules.push_back(flip);
    def.press_wait=cp::PressWaitPolicy{250,300,250,false,true,700};
    return def;
}
struct Count {unsigned runs{},lost{},weak{},plain{},fell{},slow{};};
inline Count count(const cp::Definition& def,unsigned held,unsigned flip,float drop=0) {
    Count n;
    for(const unsigned offset:{0u,3u,6u})for(unsigned press=period*2+1;press<period*3+1;press+=4) {
        const auto seen=Game{def,{held,offset,press,flip,drop}}.play();
        ++n.runs;n.lost+=!seen.jumped;n.weak+=seen.weak;n.plain+=!seen.flipped;n.fell+=seen.fell;
        n.slow=std::max(n.slow,seen.delay);
    }
    return n;
}
inline void run() {
    const auto catalog=fixture::catalog;const auto requests=fixture::requests;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,0,-32000},{18,0,32000},{21,0,0},{53,0,0}});
    fixture::catalog->prepared.emplace_back(std::uint8_t{2},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,-24000,-24000},{18,24000,24000},{21,0,0},{53,0,0}});
    fixture::rider={1,2,3,4,5};fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=fixture::motion_available=true;
    fixture::motion_missing=fixture::motion_state_mismatch=fixture::motion_owner_changed=false;
    const auto pose=fixture::redirect_position;const auto velocity=fixture::motion_velocity;
    auto def=layout();
    const auto show=[](const char* what,unsigned held,unsigned flip,const Count& n) {
        std::cerr<<what<<" held "<<held<<" flip at "<<flip<<": of "<<n.runs<<", "<<n.lost<<" lost, "<<n.weak<<" weak, "<<
            n.plain<<" plain, "<<n.fell<<" fell, waited "<<n.slow<<'\n';
    };
    for(const unsigned held:{60u,100u,150u,180u,200u,240u,350u})for(const unsigned flip:{180u,230u,260u,290u,330u}) {
        const auto n=count(def,held,flip);
        if(n.lost || n.fell || (held>=180 && (n.weak || n.plain)))show("weak pop",held,flip,n);
        check(!n.lost,"every press jumps");
        check(!n.fell,"a flip that cannot finish before the landing is left out");
        check(held<180 || !n.weak,"a crouch a step short of a full Ollie gets that step");
        check(held<180 || !n.plain,"and its launch takes the flip");
    }
    // Waiting for a direction costs no flip: where there is no time for it, X acts at once.
    for(const unsigned held:{60u,150u,200u,350u})for(unsigned flip=180;flip<=620;flip+=40) {
        def.press_wait->direction_ms=0;const auto at_once=count(def,held,flip);
        def.press_wait->direction_ms=80;const auto waits=count(def,held,flip);
        if(waits.plain>at_once.plain || waits.fell>at_once.fell) {show("at once",held,flip,at_once);show("waits",held,flip,waits);}
        check(waits.plain<=at_once.plain && waits.fell<=at_once.fell && !waits.lost,"waiting for a direction loses no flip");
    }
    def.press_wait->direction_ms=0;
    def.press_wait->launch_ms=0;
    check(count(def,180,180).weak>0,"without the longer launch the jump keeps its own timing");
    cp::cancel_all();fixture::catalog=catalog;fixture::actor_trick.reset();fixture::delivery={};fixture::request_allowed=true;
    fixture::requests=requests;fixture::selection=0;fixture::launch_until=0;fixture::diagnostic_active=false;
    fixture::redirect_pose=false;fixture::redirect_position=pose;fixture::motion_velocity=velocity;fixture::reset_frame();
}
}
