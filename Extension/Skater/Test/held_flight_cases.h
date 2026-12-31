#pragma once
#include "Extension/Skater/held_flight.h"
// Times from AC326: the flight plan and the bail of two riders held above a post.
namespace held_flight_cases {
using namespace dingosdk;
// The game's side of it: when the plan has been over for `patience`, it bails.
struct Game {
    float elapsed{},duration{};
    float over{};
    bool bailed(float patience,float seconds) noexcept {
        elapsed+=seconds;
        over=elapsed>duration?over+seconds:0;
        return over>=patience;
    }
};
inline float bail_after(float plan,float patience,bool held,unsigned hz) {
    Game game{0,plan,0};
    const float seconds=1.f/static_cast<float>(hz);
    for(unsigned step=0;step<20*hz;++step) {
        float next{};
        // Caught .2 s after takeoff.
        if(held && game.elapsed>.2f && held_flight::keep_open(game.elapsed,game.duration,next))game.duration=next;
        if(game.bailed(patience,seconds))return game.elapsed;
    }
    return 0;
}
inline void plan() {
    for(const unsigned hz:{30u,60u,120u}) {
        const float first=bail_after(.92f,.47f,false,hz),second=bail_after(.94f,.50f,false,hz);
        check(std::abs(first-1.40f)<.08f && std::abs(second-1.44f)<.08f,"without the hold's plan the recorded bails come back");
        check(bail_after(.92f,.47f,true,hz)==0 && bail_after(.94f,.50f,true,hz)==0,"a held rider's flight never runs out");
    }
    float next=0;
    check(held_flight::keep_open(1.f,.92f,next) && std::abs(next-1.9f)<.001f,"a plan that ran out is opened again");
    check(held_flight::keep_open(.5f,.92f,next) && std::abs(next-1.4f)<.001f,"and one about to");
    next=7;
    check(!held_flight::keep_open(.1f,3.f,next) && next==7,"a longer plan is left alone");
    for(const float bad:{-1.f,1e9f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}) {
        check(!held_flight::keep_open(bad,1.f,next) && next==7,"an unknown clock is not written over");
        check(!held_flight::keep_open(1.f,bad,next) && next==7,"nor an unknown plan");
    }
}
inline void step_off() {
    held_flight::StepOff guard;
    check(!guard.refuses(5,1000),"nobody is held");
    guard.hold(5,1000);
    check(guard.refuses(5,1000) && guard.refuses(5,1199),"a held rider is not put on foot");
    check(!guard.refuses(5,1200),"it ends when the hold's steps stop");
    check(!guard.refuses(6,1100) && !guard.refuses(0,1100),"only that rider");
    guard.hold(0,1100);
    check(!guard.refuses(0,1100) && guard.refuses(5,1100),"no rider is no hold");
    guard.hold(6,1150);
    check(guard.refuses(6,1160) && !guard.refuses(5,1160),"a new rider takes it over");
}
// The game keeps the board on its flight path. It ran on below AC330's post while the
// rider was held there, and in the first step after the hold the board was 3 to 4 m away.
using Vec=std::array<float,3>;
struct Path {
    Vec from{},speed{};float age{};
    Vec at() const noexcept {
        return {from[0]+speed[0]*age,from[1]+speed[1]*age-4.905f*age*age,from[2]+speed[2]*age};
    }
};
inline float away(const Vec& a,const Vec& b) noexcept {
    return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
}
struct Let {float gap{};unsigned asked{};Path path;Vec rider{};};
// Takeoff, caught .25 s later, held, then flown off for `off` steps and let go.
// busy: the game answers a new path only every so many steps.
inline Let let_go(bool follow,float held,unsigned off,unsigned hz,unsigned busy=1) {
    const float dt=1.f/static_cast<float>(hz);
    Path path{{52.5f,-.1f,-16.2f},{0,3.2f,4.5f},.25f};
    Vec rider=path.at();
    held_flight::Follow guide;
    Let out;
    const auto steps=static_cast<unsigned>(held*static_cast<float>(hz));
    for(unsigned i=0;i<steps+off;++i) {
        Vec wanted{};
        if(i>=steps)wanted={-3.8f,4.2f-9.81f*dt*static_cast<float>(i-steps),2.f};
        path.age+=dt;
        const auto now=1000+static_cast<std::uint64_t>(1000.f*dt*static_cast<float>(i));
        if(follow && guide.due(5,rider,wanted,now) && i%busy==0) {
            path={rider,wanted,0};guide.took(5,rider,wanted,now);++out.asked;
        }
        for(std::size_t a=0;a<3;++a)rider[a]+=wanted[a]*dt;
    }
    path.age+=dt;
    out.gap=away(path.at(),rider);out.path=path;out.rider=rider;
    return out;
}
inline void follow() {
    for(const unsigned hz:{30u,60u}) {
        const unsigned three=hz/10;
        check(let_go(false,1.1f,1,hz).gap>3,"the recorded throw comes back when the path runs on");
        for(const float held:{.3f,1.1f,6.f}) {
            const auto off=let_go(true,held,three,hz);
            check(off.gap<.35f,"a rider who jumps off a hold is on the game's path");
            check(std::abs(off.path.speed[0]+3.8f)<.01f && off.path.speed[1]>3.5f,"and that path is the jump");
            check(let_go(true,held,three,hz,2).gap<.45f,"also when the game is slow to take it");
            check(let_go(true,held,0,hz).gap<.35f,"a hold that just ends drops from where it was");
        }
        check(let_go(true,6.f,three,hz).asked<60,"a still rider is not planned for on every step");
    }
    held_flight::Follow guide;
    const Vec here{1,2,3},still{};
    check(guide.due(5,here,still,1000),"a new hold asks at once");
    guide.took(5,here,still,1000);
    check(!guide.due(5,here,still,1033),"and not again while the path is here");
    check(guide.due(6,here,still,1033),"another rider has a path of their own");
    check(guide.due(5,here,still,1033+held_flight::StepOff::gap_ms+1000),"a later hold starts afresh");
    check(guide.due(5,here,still,900),"so does a clock that went back");
    check(!guide.due(0,here,still,1033),"no rider, no path");
    const float bad=std::numeric_limits<float>::quiet_NaN();
    check(!guide.due(5,{bad,2,3},still,1033) && !guide.due(5,here,{0,bad,0},1033),"nor from an unknown place");
}
// AC331: with the path planned again, three riders still dropped .60 to .75 m and went
// .3 m ahead in the first step after the hold. Recorded flights (AC327, AC326) show why:
// the game drives a point about .8 m over the board, a new path starts at that point, not
// at the board, and an older path fades into it over five steps. That point fell away
// from a held rider, a little with every path. The game's side of it:
struct Driven {
    static constexpr unsigned fade=5;
    static constexpr float over=.85f;
    Path path;
    Vec point{},speed{},offset{},board{};
    unsigned faded{fade};
    explicit Driven(const Path& start) noexcept:path(start),point(start.at()) {board={point[0],point[1]-over,point[2]};}
    Vec planned() const noexcept {
        auto p=path.at();
        const float part=static_cast<float>(fade-faded)/static_cast<float>(fade);
        for(std::size_t a=0;a<3;++a)p[a]+=offset[a]*part;
        return p;
    }
    void ask(const Vec& wanted) noexcept {
        const auto old=planned();
        path={point,wanted,0};faded=0;
        for(std::size_t a=0;a<3;++a)offset[a]=old[a]-point[a];
    }
    void drive(const Vec& to,float dt) noexcept {
        for(std::size_t a=0;a<3;++a)speed[a]=(to[a]-point[a])/dt;
        point=to;
    }
    void tick(float dt) noexcept {path.age+=dt;if(faded<fade)++faded;}
};
// The step that follows the hold: how far the board goes beyond the jump it was on.
inline Vec thrown(bool anchored,float held,unsigned off,unsigned hz) {
    const float dt=1.f/static_cast<float>(hz);
    Driven game{{{52.5f,.75f,-16.2f},{0,3.2f,4.5f},.25f}};
    game.point=game.path.at();
    held_flight::Follow guide;
    held_flight::Anchor anchor;
    Vec wanted{};
    const auto steps=static_cast<unsigned>(held*static_cast<float>(hz));
    for(unsigned i=0;i<=steps+off;++i) {
        const auto now=1000+static_cast<std::uint64_t>(1000.f*dt*static_cast<float>(i));
        // The game picks its point, then the hold writes the speed of every body.
        game.tick(dt);
        auto to=game.planned();
        Vec kept{};
        if(anchored && i && anchor.point(9,game.board,wanted,dt,now,kept))to=kept;
        game.drive(to,dt);
        wanted={};
        if(i>steps)wanted={-3.f,4.2f-9.81f*dt*static_cast<float>(i-steps-1),2.7f};
        if(anchored)anchor.hold(9,game.point,game.speed,game.board,dt,now);
        if(guide.due(5,game.board,wanted,now)) {game.ask(wanted);guide.took(5,game.board,wanted,now);}
        for(std::size_t a=0;a<3;++a)game.board[a]+=wanted[a]*dt;
    }
    game.tick(dt);
    const auto free=game.planned();
    return {free[0]-game.board[0]-wanted[0]*dt,free[1]-Driven::over-game.board[1]-wanted[1]*dt,free[2]-game.board[2]-wanted[2]*dt};
}
inline void anchored() {
    const auto recorded=thrown(false,1.1f,5,30);
    check(recorded[1]<-.4f && recorded[2]>.05f,"the recorded drop and the step ahead come back without the anchor");
    for(const unsigned hz:{30u,60u})for(const float held:{.3f,1.1f,1.5f,6.f})for(const unsigned off:{hz/10,hz/6,hz/4}) {
        const auto now=thrown(true,held,off,hz);
        check(std::hypot(now[0],now[1],now[2])<.25f,"a held rider jumps off from where they are");
    }
}
inline void anchor() {
    held_flight::Anchor a;
    const Vec board{1,2,3},still{};
    Vec out{7,7,7};
    check(!a.point(9,board,still,.03f,1000,out) && out[0]==7,"nobody is held");
    // Driven .1 m ahead in the step that the hold begins in.
    a.hold(9,{1.f,2.9f,3.1f},{0,1.5f,3.f},board,1.f/30,1000);
    check(a.point(9,board,still,1.f/30,1033,out) && away(out,{1.f,2.85f,3.f})<.001f,"the point stays over the board as it was");
    check(a.point(9,board,{3,0,0},1.f/30,1033,out) && std::abs(out[0]-1.1f)<.001f,"and goes where the rider is flown");
    a.hold(9,{40,40,40},still,board,1.f/30,1033);
    check(a.point(9,board,still,1.f/30,1066,out) && away(out,{1.f,2.85f,3.f})<.001f,"one hold keeps the place it began with");
    check(!a.point(8,board,still,1.f/30,1066,out),"only that rider");
    check(!a.point(9,board,still,1.f/30,1033+held_flight::StepOff::gap_ms,out),"it ends when the hold's steps stop");
    a.hold(9,{40,40,40},still,board,1.f/30,2000);
    check(!a.point(9,board,still,1.f/30,2010,out),"a point far from the board is not one to keep");
    const float bad=std::numeric_limits<float>::quiet_NaN();
    a.hold(9,{1,2.8f,3},still,board,1.f/30,3000);
    check(a.point(9,board,still,1.f/30,3010,out) && !a.point(9,{bad,2,3},still,1.f/30,3010,out) &&
        !a.point(9,board,{bad,0,0},1.f/30,3010,out),"an unknown board is not followed");
    a.end();
    check(!a.point(9,board,still,1.f/30,3011,out),"and it can be ended at once");
}
inline void run() {plan();step_off();follow();anchor();anchored();}
}
