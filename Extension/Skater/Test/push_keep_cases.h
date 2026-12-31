#pragma once
// A held push stays down through everything that is not the end of it. Included
// by control_program_tests.cpp, whose fixture it uses.
//
// AC327 let go of X three times in two rides, for 24 to 28 ms, which is one
// script tick. Once a tick had read the skater while part of the live state was
// cleared; the push 167 ms later gave nothing. Twice the live push bit had gone
// out 4 to 6 ms before the physics step that reports it. The recorder saw the
// state come and go in parts: the words clear with the state still 100, or the
// state 0 with the words still there.
//
// Pad polls, script ticks and physics steps each run on a clock of their own.
namespace push_keep_cases {
namespace program=dingosdk::control_program;
namespace input=dingosdk::input;
using dingosdk::skater_control::Sample;
constexpr unsigned keep=400,step_ms=33,tick_ms=33,poll_ms=8;
constexpr std::uint64_t zero=1000;
enum class Script {before,now}; // How the plugin answered a reading it could not use, and how it does.
struct World {
    dingosdk::skater_control::State native;
    Sample live{true,100,1,{0,0xc000}};
    input::PadOutput pad{};
    Script script{};
    std::uint64_t at{zero};
    bool blocked{},silent{};
    void rider() {fixture::rider={1,2,3,4,5};}
    void publish(Sample v,std::int32_t flip=-1) {
        fixture::observed=native.observe(at,{1,2,3,4,5},v,{true,flip,6},false,step_ms/1000.f);
        if(fixture::listener)fixture::listener({fixture::rider,v,{},fixture::observed,at,step_ms/1000.f,false});
    }
    void see(Sample v) {fixture::diagnostic_active=true;fixture::diagnostic_sample=v;fixture::diagnostic_clock=at;}
    // `mid` is what the renewal reads after the script has read `v`.
    void tick(Sample v,Sample mid) {
        see(v);program::tick(at,true);
        if(silent)return;
        const auto r=program::press("push",12,0,false,at);
        see(mid);
        const auto hold=[&](bool on){(void)program::hold("push",program::Hold::push,on,at);};
        if(!r) {if(script==Script::before)hold(false);return;}
        const bool both=r->current.valid && r->capture.origin.valid;
        if(blocked)hold(false);
        else if(both)hold(r->capture.push_permitted && (r->capture.pad.left_y>=13000 || std::abs(int(r->capture.pad.left_x))>=13000));
        else if(script==Script::before && !(r->push_lease_owner && !r->capture.pad.buttons))hold(false);
    }
    bool poll(Sample v,const input::PadOutput* packet=nullptr) {
        see(v);program::observe(0,pad,at,true);
        auto out=packet?*packet:pad;program::mask(0,out);
        return (out.buttons&0x4000u)!=0;
    }
    void start(unsigned keeps) {
        program::cancel_all();fixture::reset_frame();rider();
        fixture::native_ready=fixture::gesture_permitted=fixture::catalog_ready=true;
        at=zero;publish(live);see(live);
        auto def=definition();def.control_order={12,13,14,15,16,17};def.capture_buttons=0xf000;def.capture_triggers=3;
        def.stick_push=true;def.push_keep_ms=keeps;
        const auto why=program::configure("push",def,at);
        if(!why.empty())std::cerr<<why<<'\n';
        check(why.empty(),"a kept push configures");
        pad={};poll(live);pad.left_y=32000;
        at+=2;poll(live);tick(live,live);
    }
    void end() {program::cancel_all();fixture::diagnostic_active=false;fixture::gesture_permitted=true;}
};
// Everything that hides or anticipates a phase without ending the push.
struct Trouble {
    unsigned torn{};      // Parts of the live state cleared: 1 state, 2 word 0, 4 wheels.
    unsigned early{};     // The live state is this many ms ahead of its physics step.
    unsigned read{};      // Where the torn state is read: 1 script, 2 renewal, 4 pad poll.
    unsigned when{};      // Which reading in the push it hits.
    bool jitter{},steer{},other_packet{};
    unsigned slow_tick{}; // One script tick comes this much later.
    unsigned hiccup{};    // One physics step comes this much later.
    unsigned recovers{70}; // The lifted wheel is back this long after the push.
    unsigned phase{};     // Offsets of the three clocks.
};
inline Sample tear(Sample v,unsigned parts) {
    if(parts&1)v.state=0;
    if(parts&2)v.words[0]=0;
    if(parts&4)v.words[1]=0;
    return v;
}
// Two pushes as recorded: the bit, a lifted wheel, the bit gone, the wheel back.
// By the published steps, 23 of 173 recorded pushes had the wheel up for more
// than 200 ms and none for more than 274. Steps make 240 ms look like up to 306.
inline Sample phase_at(std::uint64_t ms,unsigned recovers) {
    Sample v{true,100,1,{0,0xc000}};
    const auto t=ms%600;
    if(t>=100 && t<270)v.words[0]=0x40;
    if((ms/600)%2==0 && t>=133 && t<270+recovers)v.words[1]=0x8000; // The first push lifts a wheel, the next does not.
    return v;
}
// Gaps in X between its first and last delivery, in polls.
inline unsigned gaps(const Trouble& t,Script script,unsigned keeps) {
    World w;w.script=script;w.start(keeps);
    std::uint64_t poll=4+t.phase%8,tick=9+(t.phase*5)%33,step=(t.phase*7)%33+4;
    unsigned lost=0,reads=0,packets=0,steps=0;bool first=false;
    for(std::uint64_t ms=3;ms<1000;++ms) {
        w.at=zero+ms;
        if(ms==step) {
            w.publish(phase_at(ms,t.recovers));step+=step_ms+(++steps==7?t.hiccup:0);
        }
        // A phase shows in the live state before the step that reports it.
        auto live=phase_at(ms,t.recovers);
        const auto next=phase_at(step,t.recovers);
        const auto last=fixture::observed;
        live=step>ms && step-ms<=t.early?next:Sample{true,last.state,last.mode,{last.stance_and_push,last.contacts}};
        if(ms==tick) {
            const bool hit=++reads==t.when;
            w.tick(hit && (t.read&1)?tear(live,t.torn):live,hit && (t.read&2)?tear(live,t.torn):live);
            tick+=tick_ms+(reads==5?t.slow_tick:0);
        }
        if(ms==poll) {
            const bool hit=++packets==t.when*4+1;
            if(t.jitter)w.pad.left_y=static_cast<std::int16_t>(31000+(packets*137)%1700);
            if(t.steer)w.pad.left_x=static_cast<std::int16_t>(static_cast<int>((packets*911)%7000)-3500);
            auto packet=w.pad;
            if(t.other_packet && packets%5==0)packet.left_y=static_cast<std::int16_t>(packet.left_y-300);
            const bool out=w.poll(hit && (t.read&4)?tear(live,t.torn):live,&packet);
            if(out)first=true;
            else if(first)++lost;
            poll+=poll_ms;
        }
    }
    check(first,"the push was out");
    w.end();return lost;
}
inline std::vector<std::pair<const char*,Trouble>> troubles() {
    std::vector<std::pair<const char*,Trouble>> all;
    for(unsigned phase=0;phase<8;++phase) {
        all.push_back({"nothing at all",{.phase=phase}});
        for(unsigned torn=1;torn<8;++torn)for(unsigned read:{1u,2u,3u,4u,7u})for(unsigned when=3;when<24;when+=2)
            all.push_back({read==4?"a half cleared state at a pad poll":read==1?"a half cleared state at the script's read":
                "a half cleared state at the renewal",{.torn=torn,.read=read,.when=when,.phase=phase}});
        for(unsigned early=1;early<=30;early+=3)all.push_back({"a push that starts or ends before its step",{.early=early,.phase=phase}});
        for(unsigned recovers:{130u,190u,215u,240u})all.push_back({"a wheel that comes down late",{.early=5,.recovers=recovers,.phase=phase}});
        for(unsigned early:{0u,6u,14u,26u}) {
            all.push_back({"a stick that is not still",{.early=early,.jitter=true,.phase=phase}});
            all.push_back({"steering a little",{.early=early,.steer=true,.phase=phase}});
            all.push_back({"another packet than the one observed",{.early=early,.other_packet=true,.phase=phase}});
        }
        for(unsigned late:{40u,80u,120u,170u})all.push_back({"a slow script tick",{.early=5,.slow_tick=late,.phase=phase}});
        for(unsigned late:{20u,60u,90u})all.push_back({"a slow physics step",{.early=5,.hiccup=late,.phase=phase}});
    }
    return all;
}
inline void held() {
    std::map<std::string,std::array<unsigned,3>> table;
    for(const auto& [name,t]:troubles()) {
        auto& row=table[name];++row[0];
        row[1]+=gaps(t,Script::before,0)!=0;
        const auto now=gaps(t,Script::now,keep);row[2]+=now!=0;
    }
    for(const auto& [name,row]:table)
        std::cout<<"held push, "<<name<<": let go in "<<row[1]<<" of "<<row[0]<<" before, "<<row[2]<<" now\n";
    for(const auto& [name,row]:table)check(!row[2],"a held push stays down through what is not its end");
    // The plugin's half alone, on a DLL without the setting.
    for(const auto& [name,t]:troubles())if(t.read==1)check(!gaps(t,Script::now,0),"a script that does not let go needs no more for its own reading");
    // All of it at once, in any mixture.
    std::uint32_t seed=7;const auto roll=[&](unsigned n){seed=seed*1664525u+1013904223u;return (seed>>12)%n;};
    unsigned lost=0;
    for(unsigned run=0;run<4000;++run) {
        const Trouble t{roll(8),roll(31),roll(8),2+roll(22),roll(2)!=0,roll(2)!=0,roll(3)==0,roll(3)?0:roll(150),roll(3)?0:roll(60),roll(241),roll(64)};
        lost+=gaps(t,Script::now,keep)!=0;
    }
    if(lost)std::cerr<<"held push, mixtures: let go in "<<lost<<" of 4000\n";
    check(!lost,"nor in any mixture of them");
}
enum class End {stick,brake,button,trigger,right_stick,actor,script,silent,air,live_air,rail,live_rail,crouch,manual,live_manual,no_wheels,
    owner,other_rider,released,count};
inline void ended(unsigned keeps) {
    const char* names[]={"the stick let go","the stick pulled back","a button","a trigger","the right stick","a trick of ours","the script","a script gone quiet",
        "a jump","a jump not yet published","a rail","a rail not yet published","a crouch","a Manual","a Manual not yet published",
        "no wheels","a new owner","another rider","the program"};
    for(unsigned i=0;i<unsigned(End::count);++i)for(unsigned phase=0;phase<8;++phase)for(const bool torn:{false,true}) {
        if(torn && !keeps)continue;
        const auto end=static_cast<End>(i);
        World w;w.script=Script::now;w.start(keeps);
        const Sample rolling{true,100,1,{0,0xc000}};
        w.at+=2+phase;check(w.poll(rolling),"the push is out before it ends");
        if(torn) { // It is being kept, not renewed, when the end comes.
            w.at+=1;w.tick(tear(rolling,6),rolling);w.at+=7;check(w.poll(tear(rolling,3)),"kept over a half cleared state");
        }
        auto live=rolling;w.at+=3;
        const auto become=[&](unsigned state,unsigned mode,unsigned wheels,bool step){live={true,state,mode,{0,wheels}};if(step)w.publish(live);};
        switch(end) {
        case End::stick:w.pad.left_y=0;break;
        case End::brake:w.pad.left_y=-32000;w.pad.left_x=20000;break;
        case End::button:w.pad.buttons=0x1000;break;
        case End::trigger:w.pad.right_trigger=255;break;
        case End::right_stick:w.pad.right_y=20000;break;
        case End::actor:fixture::gesture_permitted=false;break;
        case End::script:w.blocked=true;w.tick(live,live);w.silent=true;break;
        case End::silent:w.silent=true;break;
        case End::air:become(201,2,0,true);break;
        case End::live_air:become(201,2,0,false);break;
        case End::rail:become(401,1,0,true);break;
        case End::live_rail:become(401,1,0,false);break;
        case End::crouch:become(100,2,0xc000,false);break;
        case End::manual:become(100,1,0x4000,true);break;
        case End::live_manual:become(100,1,0x4000,false);break;
        case End::no_wheels:become(100,1,0,true);break;
        case End::owner:fixture::rider.core=9;break;
        case End::other_rider:++fixture::observed.owner_generation;break;
        case End::released:program::release("push");break;
        default:break;
        }
        bool out=false;
        if(end==End::silent) {
            // The script's own lease, and then no longer than the plugin asked for.
            const auto from=w.at;std::uint64_t last=0;
            for(unsigned k=0;k<80;++k) {w.at+=8;if(k%4==0)w.publish(rolling);if(w.poll(live))last=w.at-from;}
            check(last>=80 && last<=100+keeps,"a script gone quiet loses the push in time");
        } else {
            w.at+=1;out=w.poll(live);
            if(out)std::cerr<<"held push: "<<names[i]<<" did not end it\n";
            check(!out,"what ends a push ends it at the next packet");
            // And nothing brings it back but a push of its own. A trick of ours only
            // interrupts: the script's lease, 100 ms at most, goes on after it.
            fixture::gesture_permitted=true;fixture::rider.core=3;
            if(end!=End::script && end!=End::released && end!=End::actor) {
                w.at+=8;const bool back=w.poll(live);
                if(back)std::cerr<<"held push: came back after "<<names[i]<<'\n';
                check(!back,"an ended push stays ended");
            }
        }
        w.end();
    }
    // Zero is the behaviour of a plugin that never asked.
    check(gaps({.torn=6,.read=1,.when=9},Script::before,0)!=0,"without the setting a half cleared state still lets go");
}
inline void run() {const auto rider=fixture::rider;held();ended(keep);ended(0);fixture::rider=rider;}
}
