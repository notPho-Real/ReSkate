#pragma once
// AC358 pack9, second FS Finger Shove-It: grab taken 48 ms before X, one reading
// of 0 at 68 ms after it, 201 in the samples on both sides. The game starts such
// a flip about 100 ms after X, and only with the hand still on the board.
// Uses the including file's own check function.
namespace blank_read_cases {
namespace g=dingosdk::skater_actions::grabs;
struct Flight {
    g::Lease lease{};g::FingerflipInput finger{};g::BlankStateRead blank{};
    bool forgiving{true},lost{};unsigned hands{};std::uint64_t lost_at{};
    // One game step: the state as the game gives it, read the way the mod reads it.
    void step(std::uint64_t now,std::uint32_t state,bool held=true) {
        if(lost)return;
        const auto read=dingosdk::game::skater::read_current_physics_state(
            [&](std::uint32_t& out){out=state;return true;},[]{return true;});
        const bool air=read.known() && (read.state==200 || read.state==201);
        if(air)blank.read_again();
        const bool zero=read.rechecked && read.readable && read.owner_verified && !read.state;
        const bool current=air || (forgiving && blank.forgives(now,zero && lease.physical_hold(now)));
        lease.refresh(now,held,current);
        if(!lease.intent(now)) {lost=true;lost_at=now;hands=0;finger.cancel();return;}
        hands=finger.active()?finger.poll(now,now*60/1000,true,{true,false,true,true,0,2,false,false}).hands:
            lease.selected()->hands;
        if(!finger.active() && asked) {lost=true;lost_at=now;}
    }
    bool ask(std::uint64_t now) {
        static constexpr std::array<dingosdk::skater_actions::StickStep,5> shove{{{0,0,0},{2,0,-32767},{4,32767,0},{7,0,0},{9,0,0}}};
        const g::RetargetObservation held{true,true,true,false,true,2};
        asked=finger.start(*lease.selected(),true,held,3,shove,now,now*60/1000,false);
        if(asked) {lease.begin_transition();blank={};}
        return asked;
    }
    bool asked{};
};
inline Flight start(std::uint64_t at,bool forgiving=true) {
    Flight f;f.forgiving=forgiving;
    check(f.lease.request(g::find("basic_bs_grab"),at-100,true),"the held grab is asked for");
    f.step(at-66,201);f.step(at-33,201);f.step(at,201);
    check(f.ask(at),"X asks the held grab for a fingerflip");
    return f;
}
inline void recorded() {
    auto f=start(1000);
    f.step(1036,201);f.step(1068,0);
    check(!f.lost && f.hands,"one blank read in the air keeps the hand on for the fingerflip");
    for(std::uint64_t now=1101;now<1300;now+=33)f.step(now,201);
    check(!f.lost && f.hands && f.finger.active(),"the fingerflip is still asked for when the game would start it");
}
inline void every_step() {
    for(std::uint64_t at=33;at<400;at+=33) {
        auto f=start(1000);
        for(std::uint64_t t=33;t<430;t+=33)f.step(1000+t,t==at?0u:201u);
        check(!f.lost,"a blank read on any step keeps the fingerflip");
    }
}
// What must still end it: these are not one blank read.
inline void landed(std::uint32_t state) {
    auto f=start(1000);f.step(1033,201);f.step(1066,state);
    check(f.lost && f.lost_at==1066,"a landing, a fall or a rail ends it at once");
}
inline void landed_behind_a_blank(std::uint32_t state) {
    auto f=start(1000);f.step(1033,0);f.step(1066,state);
    check(f.lost && f.lost_at==1066,"a landing behind a blank read ends it one step later");
}
inline void stays_blank() {
    auto f=start(1000);f.step(1033,0);f.step(1066,0);f.step(1099,0);
    check(f.lost && f.lost_at==1099,"a state that stays blank ends it");
}
inline void second_blank() {
    auto f=start(1000);f.step(1033,0);f.step(1066,201);f.step(1099,0);
    check(f.lost,"only one blank is forgiven for each request");
}
inline void button_let_go() {
    auto f=start(1000);f.step(1033,201);f.step(1066,0,false);f.step(1099,201,false);
    check(f.lost,"letting go of B still ends it");
}
inline void run() {
    recorded();every_step();
    for(const std::uint32_t state:{100u,504u,103u,401u}) {landed(state);landed_behind_a_blank(state);}
    stays_blank();second_blank();button_let_go();
}
}
