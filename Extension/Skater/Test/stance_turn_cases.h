#pragma once
// The game can turn the stance bit round as it takes the crouch of a held jump.
// AC326 did it twice in 51 jumps, both after a landing out of a turn: the bit
// came 28 to 61 ms after the press, the stick was let go in the crouch, and the
// game played its small hop (31), .25 m high, with the button still down.
// Included where the fixture and definition() are visible.
namespace stance_turn_cases {
using namespace dingosdk;
namespace cp=control_program;
constexpr unsigned period=33;
constexpr std::int16_t aside=6000;
// `turn` is the step of the crouch that the game answers with the other stance.
// `late` is instead the steps after the flick, which is then lost as in the four
// older recordings: the crouch ends and the board rolls on.
// `settle` is how many steps of crouch the game wants after the turn. AC495, off a
// ramp at 9.7 m/s and riding fakie: the turn came 152 and 165 ms after the press and
// the flick two steps later, and both jumps were lost. Five steps later it jumped.
struct Trial {unsigned held,offset,press,turn;std::uint32_t before,after;unsigned late{},settle{};};
struct Seen {bool hop{},pop{},wrong_side{};};
inline Seen play(const cp::Definition& def,const Trial& t) {
    cp::cancel_all();fixture::reset_frame();
    skater_control::State native;Seen seen;
    unsigned down=0,popped=0,fresh=0;std::int16_t stick=0,side=0;bool turned=false,flicked=false;unsigned since=0;
    const auto publish=[&](unsigned step,bool initial=false) {
        if(stick<0) {++down;if(turned)++fresh;}
        else {
            // Up out of the crouch is the Ollie. Only let go of, it is the hop.
            const bool lost=(t.late && !turned && stick>0) || (turned && !t.late && down && fresh<t.settle);
            if(lost)flicked=t.late!=0;
            else if(down && !popped) {popped=step;seen.pop=stick>0;seen.hop=!seen.pop;}
            down=0;
        }
        if(flicked)++since;
        if(t.late?since>=t.late:down>=t.turn)turned=true;
        const bool rises=popped!=0;
        skater_control::Sample v{true,rises?step-popped<2?103u:201u:100u,rises?step-popped<2?0u:2u:1u};
        v.words[0]=turned?t.after:t.before;v.words[1]=rises?0u:0xc000u;v.words[3]=down>1?0x2000u:0u;
        const auto at=1000+period*step;
        fixture::observed=native.observe(at,{1,2,3,4,5},v,{true,rises?(seen.pop?1:31):-1,6},false,static_cast<float>(period)/1000.f);
        if(!initial)fixture::listener({fixture::rider,v,{},fixture::observed,at,fixture::observed.physics_seconds,false});
        fixture::diagnostic_sample=v;
    };
    publish(0,true);
    check(cp::configure("turn",def,1000).empty(),"a jump configures");
    unsigned row=0;
    for(unsigned now=1001;now<=1000+period*30 && !popped;++now) {
        if(now==1000+period*(row+1))publish(++row);
        if((now+t.offset)%8)continue;
        input::PadOutput pad{};
        if(now>=1000+t.press && now<1000+t.press+t.held)pad.buttons=0x1000;
        fixture::diagnostic_active=true;fixture::diagnostic_clock=now;
        cp::observe(0,pad,now,true);
        auto out=pad;cp::mask(0,out);stick=out.right_y;side=out.right_x;
        // The gesture is made for one stance and mirrored for the other.
        const auto bits=turned?t.after:t.before;
        if(stick && side!=((bits&0x20u)?aside:-aside))seen.wrong_side=true;
    }
    fixture::diagnostic_active=false;
    return seen;
}
inline void run() {
    const auto catalog=fixture::catalog;
    fixture::catalog=std::make_shared<skater_actions::NativeGestureCatalog>();
    fixture::catalog->prepared.emplace_back(std::uint8_t{1},false,skater_actions::NativeGestureContext::ground,
        std::vector<skater_actions::StickStep>{{0,aside,-32000},{18,aside,32000},{21,0,0},{53,0,0}});
    fixture::rider={1,2,3,4,5};fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
    auto def=definition();def.control_order={14,12};def.capture_buttons=0x5000;def.press_wait=cp::PressWaitPolicy{250,300,250};
    auto& pop=def.rules.front();pop.action=cp::Action::ollie;pop.pattern.required_tags=2;pop.pattern.steps[0].code=12;
    for(const std::uint32_t before:{0u,0x20u})for(const unsigned held:{40u,120u,352u}) {
        unsigned runs=0,hops=0,none=0,wrong=0;
        for(const unsigned offset:{0u,2u,5u,7u})for(unsigned press=period*2+1;press<period*3+1;press+=3)for(unsigned turn=1;turn<=9;++turn) {
            const auto seen=play(def,{held,offset,press,turn,before,before^0x20u});
            ++runs;hops+=seen.hop;none+=!seen.hop && !seen.pop;wrong+=seen.wrong_side;
        }
        if(hops || none || wrong)std::cerr<<"stance turn from "<<before<<" held "<<held<<": "<<hops<<" hops, "<<none<<" lost, "<<wrong<<" mirrored wrongly of "<<runs<<'\n';
        check(!hops && !none,"a jump keeps its crouch while the game turns the stance round");
        check(!wrong,"and its stick follows the stance");
    }
    for(const std::uint32_t before:{0u,0x20u})for(const unsigned held:{40u,188u,352u})for(const unsigned late:{1u,2u,3u,4u}) {
        unsigned runs=0,lost=0;
        for(const unsigned offset:{0u,2u,5u,7u})for(unsigned press=period*2+1;press<period*3+1;press+=3) {
            const auto seen=play(def,{held,offset,press,99,before,before^0x20u,late});
            ++runs;lost+=!seen.pop;
        }
        if(lost)std::cerr<<"stance turn "<<late<<" steps after a flick held "<<held<<": "<<lost<<" lost of "<<runs<<'\n';
        check(!lost,"a flick lost to a stance turn is given once more");
    }
    for(const std::uint32_t before:{0u,0x20u})for(const unsigned held:{40u,120u,200u,352u}) {
        unsigned runs=0,lost=0,wrong=0;
        for(const unsigned offset:{0u,2u,5u,7u})for(unsigned press=period*2+1;press<period*3+1;press+=3)for(unsigned turn=1;turn<=9;++turn) {
            const auto seen=play(def,{held,offset,press,turn,before,before^0x20u,0,3});
            ++runs;lost+=!seen.pop;wrong+=seen.wrong_side;
        }
        if(lost || wrong)std::cerr<<"stance turn from "<<before<<" before a flick held "<<held<<": "<<lost<<" lost, "<<wrong<<" mirrored wrongly of "<<runs<<'\n';
        check(!lost && !wrong,"a flick waits for the crouch the game takes after a stance turn");
    }
    // A push that the program never sent still ends it.
    check(!play(def,{352,0,70,3,0,0x40}).pop && !play(def,{352,0,70,3,0,0x60}).pop,"a foreign push still ends the jump");
    cp::cancel_all();fixture::catalog=catalog;
}
}
