#pragma once
// Built into control_program_tests: a new CMake target makes the Windows preflight recompile everything.
#include "Extension/Skater/transfer_guide.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
namespace transfer_guide_cases {
using namespace dingosdk;
namespace g=transfer_guide;
static int checks,failed;
static void check(bool ok,const char* what){++checks;if(!ok){++failed;std::printf("FAIL %s\n",what);}}
static landing_pitch::Face wall(float lip){
    landing_pitch::Face f;f.point={145.8f,lip-.10f,-102.28f};f.normal={0,0,-1};f.lip=true;f.gravity=9.81f;f.guide.on=true;
    return f;
}
struct Flight { float clearance{9},across{},angle{},drift{},rate{},height{},seconds{},side{},tail{9};bool ok{true}; };
// The board hangs one lever from the native target and follows each published
// reference, as in AC129. Corner is the receiving lip with its deck behind.
// A 3.15 m quarterpipe leaves the vertical plane as it falls. Wheels sit .09 off the deck.
// Recorded: .14 out met it .7 down and rode away; .20 out met it 1.3 down and fell.
// `leaned`: how far that wall already leans back at its lip.
static float leaned=0;
static float curve(float down){constexpr float r=3.15f;const float top=leaned*r,out=std::sqrt(r*r-top*top);down+=top;return down<r?out-std::sqrt(r*r-down*down):out;}
static Flight fly(landing_pitch::Face face,g::Vec p,g::Vec v,float angle,float stance,float lever,float bend=1,float dt=1.f/30,float reach=0,float floor=-.10f){
    const g::Vec n{0,0,-1};g::State s{};auto actual=g::pose(n,angle,stance);Flight r{};
    for(int i=0;i<200;++i){
        p[0]+=v[0]*dt;p[1]+=(v[1]-.5f*face.gravity*dt)*dt;p[2]+=v[2]*bend*dt;v[1]-=face.gravity*dt;
        g::Step out{};
        if(!g::advance(face,s,p,v,actual,dt,out)){r.ok=false;return r;}
        r.rate=std::max(r.rate,game::orientation_target::error(actual,out.reference)/dt);
        actual=out.reference;r.seconds+=dt;
        // AC194c: the legs straighten by up to .28 between 1.5 and .4 above the deck.
        const float legs=lever+reach*std::clamp((1.5f-(p[1]-face.point[1]-.10f))/1.1f,0.f,1.f);
        for(unsigned k=0;k<3;++k)actual[12+k]=out.target[k]-legs*actual[4+k];
        const float x=-(out.target[2]-face.point[2])-legs*std::sin(g::pitch(actual,n));
        const float y=out.target[1]-face.point[1]-.10f-legs*std::cos(g::pitch(actual,n));
        for(float a:{-.40f,-.22f,0.f,.22f,.40f}){
            const float bx=x+a*-actual[10],by=y+a*actual[9];
            if(by<.0f && bx>0)continue; // Beside the wall, measured at arrival.
            const float d=bx>0?std::hypot(bx,by):by;
            if(bx>-2.28f)r.clearance=std::min(r.clearance,d);
        }
        s={1,std::uint64_t(i+1),p,out.target,out.across,out.speed,out.lever,out.side,out.slide,out.reference,true};
        r.side=out.target[0]-face.point[0];
        // The raised tail must still be outside while it is above the lip.
        if(y-.40f<0 && y+.40f>0 && r.angle>1.4f)r.tail=std::min(r.tail,x);
        r.across=x;r.height=y;r.angle=g::pitch(actual,n);r.drift=out.speed;
        if(y<floor || (floor<-.10f && y<-.10f && x<.09f+curve(-y)))return r;
    }
    r.ok=false;return r;
}
// Where a path crosses the lip's height, in metres past the lip.
static float crossing(const landing_pitch::Face& face,const g::Vec& p,const g::Vec& v){
    const float drop=p[1]-face.point[1]-g::rim,h=landing_pitch::horizontal(face.normal);
    const float t=(v[1]+std::sqrt(v[1]*v[1]+2*9.8f*drop))/9.8f;
    return ((p[0]-face.point[0])*face.normal[0]+(p[2]-face.point[2])*face.normal[2]+landing_pitch::along(v,face.normal)*t)/h;
}
// Recorded starts of roof drops, all onto one lip (AC395 to AC423).
static void paths(){
    landing_pitch::Face face;
    face.point={-81.7335f,7.8248f,-2.2f};face.normal={.9891f,.1470f,0};face.lip=true;face.guide.on=true;
    struct Start {float x,y,out,rise,past;};
    for(const auto& s:{Start{-82.90f,37.34f,.60f,-.71f,.26f},Start{-83.08f,37.34f,.66f,-.38f,.27f},
            Start{-82.37f,37.34f,.60f,-.709f,.79f},Start{-82.39f,37.50f,.60f,-.38f,.84f},Start{-81.83f,37.50f,.60f,-.70f,1.31f}}) {
        const g::Vec p{s.x,s.y,-2.18f},v{s.out,s.rise,.2f};
        check(std::abs(crossing(face,p,v)-s.past)<.06f,"the recorded start crosses where it was worked out");
        face.guide.path=0;check(g::game_path(face,p,v)==v,"without the option the path stays as requested");
        face.guide.path=.27f;
        for(const float measured:{9.3f,9.81f,12.f,12.9f}) {
            face.gravity=measured;
            const auto path=g::game_path(face,p,v);
            check(std::abs(crossing(face,p,path)-std::min(.27f,crossing(face,p,v)))<.005f,"no start crosses further past the lip than asked");
            check(path[1]==v[1] && path[2]==v[2],"the height and the sideways travel stay");
        }
    }
    for(const float turned:{.4f,1.9f,-2.6f}) {
        const float h=.9891f;
        face.normal={h*std::sin(turned),.1470f,h*std::cos(turned)};
        const g::Vec out{std::sin(turned),0,std::cos(turned)};
        const g::Vec p{face.point[0]-4*out[0],20,face.point[2]-4*out[2]},v{6*out[0]+.5f*out[2],1,6*out[2]-.5f*out[0]};
        const auto path=g::game_path(face,p,v);
        check(std::abs(crossing(face,p,path)-.27f)<.005f,"any heading, and a fast start too");
        check(std::abs((path[0]*out[2]-path[2]*out[0])-.5f)<.001f,"the travel along the wall stays");
    }
    face.normal={.9891f,.1470f,0};
    // A low ramp met closer to its lip keeps its path.
    const g::Vec low{-82.7f,9.1f,-2.2f},slow{1.2f,-.7f,0};
    check(crossing(face,low,slow)<.2f && g::game_path(face,low,slow)==slow,"a path that crosses nearer stays as it was");
    // Already further out than asked: straight down, never back towards the launch.
    const g::Vec late{-81.3f,37,-2.2f},v{.6f,-.7f,0};
    const auto down=g::game_path(face,late,v);
    check(std::abs(down[0])<.0001f && down[1]==v[1] && down[2]==0,"a start past the crossing falls straight down");
    check(g::game_path(face,{-82,7.9f,0},v)==v && g::game_path(face,{NAN,30,0},v)==v,"below the lip or unreadable, nothing changes");
    face.guide.on=false;check(g::game_path(face,{-82.37f,37.34f,-2.2f},v)==v,"no guide, no change");
    face.guide={true,.7f,.3f,.12f,6.5f,.27f};check(face.guide.valid(),"the option is in range");
    for(const float bad:{-.1f,.05f,1.1f,NAN}){face.guide.path=bad;check(!face.guide.valid(),"and nothing outside it is");}
}
static void drops(){
    // Arcade drops: off a building onto a ramp down the street, both stances.
    for(float stance:{1.f,-1.f})for(float high:{5.f,10.f,20.f,30.f,45.f})for(float travel:{1.f,4.f,10.f,20.f})for(float late:{0.f,.5f})for(float dt:{1.f/30,1.f/60}){
        auto face=wall(3.15f);face.guide.gap=.30f;
        const float rise=2.2f-9.81f*late,start=high-(late>0?.12f:0.f);
        const float seconds=(rise+std::sqrt(rise*rise+2*9.81f*start))/9.81f;
        if((travel+.7f)/seconds>12)continue;
        const g::Vec wheel{145.8f,3.05f+start,face.point[2]+travel},moving{0,rise,-(travel+.7f)/seconds};
        auto known=face;known.owner.value=5;known.shape.world=1;known.shape.index=1;
        check(landing_pitch::approaching(known,wheel,moving,true)==(moving[2]<-.5f),"a huge drop may start");
        auto flown=fly(face,{wheel[0],wheel[1]+.7f,wheel[2]},moving,0,stance,.70f,1,dt,.2f,-2.5f);
        if(stance>0 && late==0 && dt>.02f)std::printf("huge drop %.0f down %.0f out: clear %.2f, across %.2f, contact %.2f below lip, angle %.1f, tail %.2f, t %.2f\n",
            high,travel,flown.clearance,flown.across,-flown.height,flown.angle*57.3f,flown.tail,flown.seconds);
        check(flown.ok && flown.clearance>.03f,"a huge drop clears the lip");
        check(std::abs(flown.angle-1.5359f)<.06f && flown.across<.75f,"a huge drop rides down the wall");
    }
    // The game's medium quarterpipe leans back .1305 at the lip. So do maps' own.
    for(const float lean:{.1305f,.19f,.25f,.34f,.42f})for(float stance:{1.f,-1.f})for(const float high:{.9f,1.6f,3.f,9.f}) {
        auto face=wall(2.25f);face.normal={0,lean,-std::sqrt(1-lean*lean)};face.guide.gap=.30f;
        const float travel=.8f+.25f*high,seconds=std::sqrt(2*high/9.81f)+.2f,end=std::acos(lean);
        leaned=lean;
        const auto a=fly(face,{145.8f,2.25f+high+.7f,-102.28f+travel},{0,1.5f,-(travel+.7f)/seconds},0,stance,.70f,1,1.f/30,.2f,-2.5f);
        leaned=0;
        check(a.ok && a.clearance>.03f,"a leaning wall is cleared at the lip");
        check(std::abs(a.angle-end)<.06f && a.across<1.1f,"a leaning wall is ridden at its own slope");
        if(stance>0)std::printf("lean %.2f high %.1f: clear %.2f across %.2f contact %.2f below, angle %.1f\n",lean,high,a.clearance,a.across,-a.height,a.angle*57.3f);
        auto known=face;known.owner.value=5;known.shape.world=1;known.shape.index=1;
        const g::Vec wheel{145.8f,3.45f,-101.28f},moving{0,1,-2};
        check(landing_pitch::approaching(known,wheel,moving,true),"a guided lip may lean");
        known.guide.on=false;check(!landing_pitch::approaching(known,wheel,moving,true),"an unguided one may not");
        known.guide.on=true;known.normal={0,.45f,-std::sqrt(1-.2025f)};
        check(!landing_pitch::approaching(known,wheel,moving,true),"a bank is no lip");
    }
    {
        g::Step last{};last.time=.05f;
        check(g::braced(last,false),"a straight board is covered just before it lands");
        check(!g::braced(last,true),"an unfinished flip is not");
        check(!g::braced(last,false,true),"a held grab is not");
        last.bad=true;check(!g::braced(last,false),"a crooked board is not");
        last.bad=false;last.verdict=-1;check(!g::braced(last,false),"a board judged crooked is not");
        last.verdict=0;last.time=.5f;check(!g::braced(last,false),"nor is the middle of a flight");
    }
    {
        // The wipeout's own step off is refused with it, on that landing only.
        g::LandingShield shield;
        check(!shield.refuses_dismount(0,true,true),"no landing, no refusal");
        check(!shield.refuses_dismount(5,false,true),"stepping off by choice stays");
        check(!shield.refuses_dismount(5,true,false) && !shield.refuses_dismount(5,false,true),"a wipeout alone arms nothing");
        check(shield.refuses_dismount(5,true,true) && shield.refuses_dismount(5,false,true),"both together are refused, and so is the step off left behind");
        check(!shield.refuses_dismount(6,false,true),"the next landing starts clean");
    }
    {
        // The planned touchdown leans to the ramp, whatever the height, the climb
        // and the step it is asked on. AC217 landed with the time .10 early to .15 late.
        auto face=landing_pitch::Face{{146.2f,3.15f,-100},{0,.035f,.99939f}};
        face.lip=true;face.gravity=9.81f;
        for(const float turned:{0.f,.7f,2.1f,-1.4f}) {
            face.normal={std::sin(turned)*.99939f,.035f,std::cos(turned)*.99939f};
            for(const float high:{.4f,1.f,2.f,4.f,8.f})for(const float climb:{-3.f,0.f,2.f,6.f}) {
                float h=high,v=climb,clock=.1f;g::Landing plan{};
                const float dt=1/30.f;bool sane=true;
                while(h>-g::touch) {
                    sane=sane && g::landing(face,h,v,clock,plan) && plan.duration>clock+.02f;
                    h+=v*dt-.5f*face.gravity*dt*dt;v-=face.gravity*dt;clock+=dt;
                }
                check(sane && std::abs(plan.duration-clock)<.07f,"the planned time ends with the flight");
                check(std::abs(landing_pitch::along(plan.normal,plan.normal)+plan.normal[1]*plan.normal[1]-1)<.001f &&
                    landing_pitch::along(plan.normal,face.normal)>.67f,"the planned ground leans out of the wall");
            }
        }
        g::Landing plan{};
        check(!g::landing(face,NAN,0,.1f,plan) && !g::landing(face,1,50,.1f,plan) && !g::landing(face,1,0,-1,plan) &&
            !g::landing(face,1,0,NAN,plan),"unreadable numbers plan nothing");
        face.normal={0,1,0};check(!g::landing(face,1,0,.1f,plan),"flat ground plans nothing");
    }
    check(g::retryable("deadline") && g::retryable("velocity_changed") && !g::retryable("ownership") &&
        !g::retryable("flight_changed") && !g::retryable("invalid_output") && !g::retryable("cancelled") && !g::retryable("none"),
        "only a refusal from before the write is tried again");
}
static int run(){
    paths();
    for(float stance:{1.f,-1.f})for(float bend:{.8f,1.f,1.2f})for(float lever:{.58f,.62f,.70f,.80f,.86f}){
        // AC129 rise: centre at -98.98, two metres over the lip.
        auto f=fly(wall(3.25f),{145.8f,5.02f,-98.95f},{0,4.2f,-4.2f},-1.57f,stance,lever,bend);
        std::printf("spine stance %.0f bend %.1f lever %.2f: clear %.2f across %.2f angle %.1f drift %.2f rate %.1f t %.2f\n",stance,bend,lever,f.clearance,f.across,f.angle*57.3,f.drift,f.rate,f.seconds);
        check(f.ok,"spine completes");check(f.clearance>.06f,"spine clears both lips");
        check(f.across>-.02f && f.across<.24f,"spine arrives against the wall");
        check(std::abs(f.angle-1.5359f)<.06f,"spine rides down");check(f.rate<=6.51f,"spine turn rate");
        check(std::abs(f.drift)<2.f,"spine arrives with little drift");
        // Level Ollie off a flat deck, wall one metre ahead.
        auto a=fly(wall(3.25f),{145.8f,4.35f,-101.2f},{0,2.2f,-3.0f},0,stance,lever,bend);
        std::printf("acid  stance %.0f bend %.1f lever %.2f: clear %.2f across %.2f angle %.1f drift %.2f rate %.1f t %.2f\n",stance,bend,lever,a.clearance,a.across,a.angle*57.3,a.drift,a.rate,a.seconds);
        check(a.ok,"acid completes");check(a.clearance>.04f,"acid clears the lip");
        check(a.across>-.02f && a.across<.24f,"acid arrives against the wall");
        check(std::abs(a.angle-1.5359f)<.06f,"acid rides down");
    }
    // AC210 Cavemans: RT at the lip or just past it, a metre up and falling.
    for(float stance:{1.f,-1.f})for(float past:{-.20f,0.f,.10f,.35f,.60f})for(float rise:{-1.25f,-.85f})for(float reach:{0.f,.28f}){
        auto face=wall(3.15f);face.guide.gap=.30f;
        const g::Vec wheel{145.8f,4.20f,face.point[2]-past},moving{0,rise,-.81f};
        check(landing_pitch::approaching([&]{auto f=face;f.owner.value=5;f.shape.world=1;f.shape.index=1;return f;}(),wheel,moving,true),"a late press may start");
        check(!landing_pitch::approaching([&]{auto f=face;f.owner.value=5;f.shape.world=1;f.shape.index=1;f.guide.on=false;return f;}(),wheel,moving,true) || past<-.15f,
            "a late press needs the guide");
        auto f=fly(face,{145.8f,4.96f,face.point[2]-past},moving,0,stance,.70f,1,1.f/30,reach,-2.5f);
        if(stance>0)std::printf("late press %.2f past, rise %.2f, reach %.2f: clear %.2f, contact %.2f below lip, angle %.1f, tail %.2f, t %.2f\n",
            past,rise,reach,f.clearance,-f.height,f.angle*57.3f,f.tail,f.seconds);
        check(f.ok,"a late press meets the wall");check(std::abs(f.angle-1.5359f)<.06f,"a late press rides down");
        check(f.tail>.05f,"a late press keeps the tail outside");
    }
    // Three Deck hops ended on the lip: a low rise, with the legs reaching down.
    for(float stance:{1.f,-1.f})for(float rise:{3.2f,3.6f,4.2f})for(float reach:{0.f,.15f,.28f}){
        auto face=wall(3.15f);face.guide.gap=.22f;
        auto f=fly(face,{145.8f,4.79f,-99.01f},{0,rise,-3.3f},-1.45f,stance,.64f,1,1.f/30,reach);
        std::printf("short stance %.0f rise %.1f reach %.2f: clear %.2f across %.2f angle %.1f drift %.2f t %.2f\n",stance,rise,reach,f.clearance,f.across,f.angle*57.3,f.drift,f.seconds);
        check(f.ok,"short hop completes");check(f.across>.07f && f.across<.34f,"short hop lands outside the lip"); // Already closing by up to .05 here.
        check(f.clearance>.06f,"short hop clears both lips");check(std::abs(f.angle-1.5359f)<.06f,"short hop rides down");
    }
    // Under the lip the board closes on the wall instead of falling beside it.
    for(float reach:{0.f,.15f,.28f})for(float rise:{2.4f,3.6f,5.2f}){
        auto face=wall(3.15f);face.guide.gap=.24f;
        auto f=fly(face,{145.8f,4.79f,-99.01f},{0,rise,-3.3f},-1.45f,1,.64f,1,1.f/30,reach,-2.5f);
        std::printf("press rise %.1f reach %.2f: contact %.2f below lip, tail %.2f\n",rise,reach,-f.height,f.tail);
        check(f.ok,"closes on the wall");check(f.height>-1.f,"meets the wall near the top");
        check(f.tail>.05f,"tail stays outside the lip");
    }
    // AC195 spine1: 1.0 to 1.6 m/s sideways took the rider past the ramp's end.
    for(float drift:{-1.6f,-1.f,0.f,1.f,1.6f}){
        auto face=wall(3.15f);face.guide.gap=.24f;
        auto f=fly(face,{145.62f,4.79f,-99.01f},{drift,4.2f,-3.3f},-1.45f,1,.70f);
        std::printf("sideways %.1f: ends %.2f from the verified point, clear %.2f\n",drift,f.side,f.clearance);
        check(f.ok && std::abs(f.side)<.20f,"returns to the verified wall");check(f.clearance>.06f,"sideways launch clears");
    }
    // A flip turns the board under the rider for fourteen steps. The rider still
    // crosses the lip and turns for the landing, as in a flight without one.
    // By the end of a ramp the verified point is up to 1.20 further in, and the
    // launch already heads there. The board needs .30 of wall to that side.
    for(float shift:{.40f,-.40f,.70f,-.70f,.90f,-.90f,1.20f,-1.20f})for(const float high:{.9f,1.6f,3.f,9.f})for(float dt:{1.f/30,1.f/60}) {
        auto face=wall(2.25f);face.guide.gap=.30f;face.owner.value=1;face.shape={1,1};
        const float seconds=std::sqrt(2*high/9.81f)+.2f,speed=1.5f/seconds,drift=std::min(.45f*speed,std::abs(shift)/seconds);
        const auto a=fly(face,{face.point[0]-shift,2.25f+high+.7f,-101.48f},{shift>0?drift:-drift,1.5f,-speed},0,1,.70f,1,dt,.2f,-2.5f);
        check(std::abs(shift)<landing_pitch::greatest_shift && landing_pitch::approaching(face,{face.point[0]-shift,2.25f+high+.7f,-101.48f},
            {shift>0?drift:-drift,1.5f,-speed},true),"the start further out is allowed");
        check(a.ok && a.clearance>.03f,"a landing further in clears the lip");
        check(std::abs(a.side)<.10f,"a landing further in reaches its wall");
        if(shift>0 && dt>.02f)std::printf("%.2f further in, high %.1f: ends %.2f away, clear %.2f\n",shift,high,a.side,a.clearance);
    }
    for(bool spine:{false,true})for(int start:{3,8,14})for(float side:{1.f,-1.f})for(float hand:{0.f,1.f}) {
        const auto valid=[](const landing_pitch::Matrix& m)noexcept{for(float v:m)if(!std::isfinite(v))return false;return true;};
        using namespace game::orientation_target;
        const g::Vec n{0,0,-1};auto face=wall(3.15f);face.guide.gap=.24f;
        float reach[2]{},end[2]{};
        for(int kind=0;kind<2;++kind) {
            const bool flips=kind==1;
            g::Vec p=spine?g::Vec{145.8f,5.02f,-98.95f}:g::Vec{145.8f,4.35f,-101.2f};
            g::Vec v=spine?g::Vec{0,4.2f,-4.2f}:g::Vec{0,3.0f,-3.0f};
            auto actual=g::pose(n,spine?-1.57f:0,1);
            g::State s{};g::Step out{};const float dt=1.f/30;float most=0;bool ok=true;landing_pitch::Matrix published{};
            for(int i=0;i<90;++i) {
                p[1]+=(v[1]-.5f*face.gravity*dt)*dt;p[2]+=v[2]*dt;v[1]-=face.gravity*dt;
                const bool playing=flips && i>=start && i<start+13;
                const float roll=playing?side*6.2831853f*float(i-start+1)/13:0;
                // The board's own place under the rider: a roll about its length.
                landing_pitch::Matrix root{};root[0]=root[5]=std::cos(roll);root[1]=std::sin(roll);root[4]=-root[1];root[10]=root[15]=1;
                const auto native=g::pose(n,.4f,1);
                auto under=(s.flip || (playing && s.owned))?s.reference:native;
                if(playing){s.reference=under;s.owned=true;}else if(s.flip)s.owned=false;
                if(!g::advance(face,s,p,v,playing?under:actual,dt,out,1,i<12?hand:0.f,playing)){ok=false;break;}
                landing_pitch::Matrix reference=out.reference,world=out.reference;
                const bool ended=s.flip && !playing;
                if(playing || ended) {
                    landing_pitch::Targets supplied{},moved{};landing_pitch::Publication pub{};
                    auto place=native;if(ended)place=g::pose(n,0,1);for(unsigned k=0;k<3;++k)place[12+k]=p[k];
                    std::copy(place.begin(),place.end(),supplied.begin());std::copy(place.begin(),place.end(),supplied.begin()+16);
                    for(unsigned a=0;a<3;++a){for(unsigned b=0;b<3;++b)supplied[32+4*a+b]=place[4*b+a];
                        for(unsigned b=0;b<3;++b)supplied[44+a]-=place[4*a+b]*place[12+b];}
                    supplied[47]=1;
                    if(ended) {
                        // The game's target is level again. Only our own last pose
                        // shows that the tilted board is where it should be.
                        const float left=1.09f-6.2831853f/13;
                        if(g::pitch(actual,n)>1.2f)check(!g::prepare(out,root,actual,supplied,1.1f,left,nullptr,valid,moved,pub),
                            "the level target refuses a tilted board");
                        ok=g::prepare(out,root,actual,supplied,1.1f,left,&published,valid,moved,pub);
                        check(ok,"the step after a flip publishes");if(!ok)break;
                    } else {
                    ok=g::prepare_flip(out,under,root,actual,supplied,1.07f,valid,moved,pub);
                    check(ok,"a flip step publishes");if(!ok)break;
                    }
                    check(moved[28]==out.target[0] && moved[29]==out.target[1] && moved[30]==out.target[2],"a flip keeps the guided path");
                    check(ended || error(pub.reference,compose_basis(root,out.reference))<.002f,"a flip plays on top of the guide");
                    reference=pub.reference;world=playing?pub.world:pub.reference;
                }
                most=std::max(most,error(actual,reference));
                actual=published=reference;
                // The next step reads the board where the flip put it.
                for(unsigned k=0;k<3;++k)actual[12+k]=out.target[k]-.7f*(playing?world:reference)[4+k];
                s={1,std::uint64_t(i+1),p,out.target,out.across,out.speed,out.lever,out.side,out.slide,world,!playing,
                    out.turn,out.spun,out.verdict,playing};
                if(out.time<=0){reach[kind]=out.across;end[kind]=out.angle;break;}
            }
            check(ok,"a flight with a flip completes");
            check(most<1.07f,"a flip stays inside the native limit");
            check(g::pitch(actual,n)>1.35f,"the board faces down the wall after a flip");
        }
        if(side>0 && !hand)std::printf("flip %s at %d: across %.2f and %.2f, pitch %.2f and %.2f\n",
            spine?"spine":"acid",start,reach[0],reach[1],end[0],end[1]);
        if(start<14)check(std::abs(reach[1]-reach[0])<.06f && std::abs(end[1]-end[0])<.06f,"a flip does not move the landing");
    }
    // The rider spins. Half turns ride away, a board across the ramp does not.
    for(float side:{1.f,-1.f})for(float stance:{1.f,-1.f})for(bool spine:{false,true})
    for(float held:{0.f,.06f,.19f,.39f,.59f,.79f,9.f})for(bool lost:{false,true}) {
        const g::Vec n{0,0,-1};auto face=wall(3.15f);face.guide.gap=.24f;
        g::Vec p=spine?g::Vec{145.8f,5.02f,-98.95f}:g::Vec{145.8f,4.35f,-101.2f};
        g::Vec v=spine?g::Vec{0,4.2f,-4.2f}:g::Vec{0,3.0f,-3.0f};
        auto actual=g::pose(n,spine?-1.57f:0,stance);
        g::State s{};g::Step out{};const float dt=1.f/30;float t=0,most=0,turned=0,before=stance>0?0:3.14159265f;bool ok=true;
        for(int i=0;i<90;++i) {
            p[1]+=(v[1]-.5f*face.gravity*dt)*dt;p[2]+=v[2]*dt;v[1]-=face.gravity*dt;
            if(lost && i==9)s.restart(1);
            if(!g::advance(face,s,p,v,actual,dt,out,1,t<held?side:0.f)){ok=false;break;}
            most=std::max(most,game::orientation_target::error(actual,out.reference));
            check(std::abs(g::pitch(out.reference,n)-out.angle)<.02f,"a spin leaves the pitch alone");
            actual=out.reference;t+=dt;
            for(unsigned k=0;k<3;++k)actual[12+k]=out.target[k]-.7f*actual[4+k];
            const float now=g::heading(actual,n,out.angle);
            turned+=std::remainder(now-before,6.2831853f);before=now;
            s={1,std::uint64_t(i+1),p,out.target,out.across,out.speed,out.lever,out.side,out.slide,out.reference,true,
                out.turn,out.spun,out.verdict};
            if(out.target[1]-face.point[1]-.10f-.7f*std::cos(out.angle)<-.55f)break;
        }
        const float off=std::abs(g::crooked(g::heading(actual,n,out.angle)));
        if(side>0 && stance>0 && !lost)std::printf("spin %s held %.2f: turned %.0f, off %.0f, bad=%d, most %.2f, t %.2f\n",
            spine?"spine":"acid",held,turned*57.3f,off*57.3f,out.bad,most,t);
        check(ok,"a spinning flight completes");check(most<.45f,"a spin stays inside the native limit");
        check(std::abs(out.angle-1.5359f)<.06f,"a spinning board still rides down");
        check(out.bad==(off>g::straight),"the verdict matches the board");
        check(out.bad || off<.1f,"a good landing is straightened before the wheels touch");
        if(held>.2f)check(turned*side>0,"left turns left");
        if(held==0)check(!out.bad && std::abs(turned)<.05f && !out.spun,"no spin, no change");
        if(held==.06f)check(!out.bad && std::abs(turned)<.1f,"a short tap is straightened");
        if(held==.19f)check(out.bad,"a quarter turn wipes out");
        if(held==.39f)check(!out.bad && std::abs(std::abs(turned)-3.14f)<.1f,"a half turn rides away backwards");
        if(held==.59f && !lost)check(out.bad,"three quarters wipes out");
        if(held==.79f && spine)check(!out.bad && std::abs(std::abs(turned)-6.28f)<.1f,"a full turn fits a spine");
    }
    // A spin still held near the wall finishes if the wheels leave it the time.
    for(float side:{1.f,-1.f})for(float stance:{1.f,-1.f})for(int hz:{30,60}) {
        int finished=0,fell=0,late=0;
        for(int begin=0;begin<24;++begin)for(bool release:{false,true}) {
            const g::Vec n{0,0,-1};auto face=wall(3.15f);face.guide.gap=.24f;
            g::Vec p{145.8f,5.02f,-98.95f},v{0,4.2f,-4.2f};
            auto actual=g::pose(n,-1.57f,stance);
            g::State s{};g::Step out{};const float dt=1.f/hz;float t=0,asked=0;bool ok=true,judged=false;
            for(int i=0;i<3*hz;++i) {
                p[1]+=(v[1]-.5f*face.gravity*dt)*dt;p[2]+=v[2]*dt;v[1]-=face.gravity*dt;
                const bool hold=t>=begin/60.f && !(release && judged);
                if(!g::advance(face,s,p,v,actual,dt,out,1,hold?side:0.f)){ok=false;break;}
                if(!judged && out.verdict){judged=true;asked=std::abs(g::crooked(out.heading-out.turn*dt));}
                actual=out.reference;t+=dt;
                for(unsigned k=0;k<3;++k)actual[12+k]=out.target[k]-.7f*actual[4+k];
                s={1,std::uint64_t(i+1),p,out.target,out.across,out.speed,out.lever,out.side,out.slide,out.reference,true,
                    out.turn,out.spun,out.verdict};
                if(out.target[1]-face.point[1]-.10f-.7f*std::cos(out.angle)<-.55f)break;
            }
            const float off=std::abs(g::crooked(g::heading(actual,n,out.angle)));
            check(ok && judged,"a held spin is judged");
            check(out.bad==(out.verdict<0),"the first judgement stands");
            check(out.bad || off<.1f,"a finished turn is straight when the wheels touch");
            check(!out.bad || asked>g::straight-.3f,"a nearly straight board is no fall");
            (out.bad?fell:finished)++;late+=!out.bad && asked>g::straight+.1f;
        }
        check(finished && fell && late,"late turns finish and crossed boards still fall");
        if(side>0 && stance>0)std::printf("held spin at %d Hz: %d finished, %d of them late, %d fell\n",hz,finished,late,fell);
    }
    // Refusals: off, bad options, a rolled board and a non-wall.
    g::Step out{};g::State s{};auto f=wall(3.25f);const auto up=g::pose({0,0,-1},0,1);
    f.guide.on=false;check(!g::advance(f,s,{145,5,-100},{0,3,-3},up,.033f,out),"off");
    f=wall(3.25f);f.guide.lever=9;check(!g::advance(f,s,{145,5,-100},{0,3,-3},up,.033f,out),"bounds");
    f=wall(3.25f);check(!g::advance(f,s,{145,5,-100},{0,3,-3},g::pose({0,0,-1},3.0f,1),.033f,out),"inverted");
    f=wall(3.25f);f.normal={0,.7f,-.714f};check(!g::advance(f,s,{145,5,-100},{0,3,-3},up,.033f,out),"bank");
    f=wall(3.25f);check(!g::advance(f,s,{NAN,5,-100},{0,3,-3},up,.033f,out),"nan");
    for(float spin:{NAN,1.5f})check(!g::advance(f,s,{145,5,-100},{0,3,-3},up,.033f,out,1,spin),"bad spin");
    // A launch yawed 25 degrees is brought square within the turn limit.
    {
        g::State held{};auto board=g::pose({std::sin(.44f),0,-std::cos(.44f)},-.2f,1);g::Vec p{145.8f,5.0f,-100.5f};
        for(int i=0;i<30;++i){
            p[1]+=.02f;g::Step o{};f=wall(3.25f);
            if(!g::advance(f,held,p,{0,.6f,-3},board,1.f/30,o)){check(false,"yawed step");break;}
            check(game::orientation_target::error(board,o.reference)<=6.51f/30,"yawed turn rate");
            board=o.reference;held={1,std::uint64_t(i+1),p,o.target,o.across,o.speed,o.lever,o.side,o.slide,o.reference,true};
        }
        check(std::abs(board[0])>.999f || std::abs(board[8])<.02f,"yaw removed");
    }
    // The native target set stays consistent when both position and pitch move.
    {
        const auto valid=[](const landing_pitch::Matrix& m)noexcept{for(float v:m)if(!std::isfinite(v))return false;return true;};
        for(float yaw:{0.f,.7f,2.4f}) {
            const auto root=g::pose({std::sin(yaw),0,-std::cos(yaw)},0,1);
            const auto actual=g::pose({0,0,-1},-1.2f,1);
            auto world=game::orientation_target::compose_basis(game::orientation_target::inverse_basis(root),actual);
            world[12]=145.8f;world[13]=5;world[14]=-100;world[15]=1;
            landing_pitch::Targets supplied{};
            for(unsigned k=0;k<16;++k)supplied[k]=supplied[16+k]=world[k];
            for(unsigned c=0;c<3;++c)for(unsigned a=0;a<3;++a) {
                supplied[32+c*4+a]=world[a*4+c];supplied[32+12+a]-=world[a*4+c]*world[12+c];
            }
            supplied[47]=1;
            g::Step step{};step.target={145.8f,5,-100.12f};step.reference=g::pose({0,0,-1},-1.0f,1);
            landing_pitch::Targets moved{};landing_pitch::Publication pub{};
            const bool ok=g::prepare(step,root,actual,supplied,1.1f,.74f,nullptr,valid,moved,pub);
            check(ok,"guided target publishes");
            if(!ok)continue;
            check(moved[28]==step.target[0] && moved[29]==step.target[1] && moved[30]==step.target[2],"guided target position");
            check(game::orientation_target::error(pub.reference,step.reference)<.002f,"guided target pitch");
            float inverse=0;
            for(unsigned a=0;a<3;++a){float v=moved[44+a];for(unsigned j=0;j<3;++j)v+=moved[16+a*4+j]*moved[28+j];inverse=std::max(inverse,std::abs(v));}
            check(inverse<.001f,"guided inverse");
            step.reference=g::pose({0,0,-1},.2f,1);
            check(!g::prepare(step,root,actual,supplied,1.1f,.74f,nullptr,valid,moved,pub) ||
                game::orientation_target::error(actual,pub.reference)<.74f,"guided target stays inside the budget");
        }
    }
    // AC197: five wipeouts straight down a wall. The rider's heading is level
    // at touchdown and copies the previous reference on each ground step.
    for(float side:{1.f,-1.f})for(bool held:{false,true}) {
        using namespace game::orientation_target;
        const landing_pitch::Vec wall{0,0,side};
        // Riding down the ramp in AC197, the native reference lay along the
        // surface. With the heading square to the wall it stayed upright.
        const auto riding=[&](const landing_pitch::Matrix& heading,float surface) {
            const float angle=std::atan2(-heading[9],heading[8]*wall[0]+heading[10]*wall[2]);
            return g::pose(wall,std::abs(angle-surface)<1.1f?surface:angle,1);
        };
        auto actual=g::pose(wall,1.53f,1),preceding=actual,heading=g::pose(wall,-.03f,1);
        unsigned targets=0;float worst=0;bool released=false;
        for(unsigned i=0;i<12;++i) {
            auto reference=riding(heading,1.53f-.12f*float(i));
            if(held && !released) {
                landing_pitch::Matrix target{};
                const auto decision=g::settle(actual,reference,preceding,1.1f,target);
                check(decision!=g::Settle::refused,"touchdown is not refused");
                if(decision==g::Settle::hold){reference=target;++targets;}else released=true;
            }
            heading=preceding=reference;
            actual=g::pose(wall,1.53f-.12f*float(i+1),1); // Down the wall and round the curve.
            worst=std::max(worst,error(actual,reference));
        }
        std::printf("touchdown %+.0f held=%d: worst error %.2f, %u held steps\n",side,held,worst,targets);
        if(held){check(worst<.45f,"held touchdown stays inside the native limit");
            check(released && targets && targets<=3,"heading follows and the hold ends");}
        else check(worst>1.1f,"without the hold the native limit is broken");
    }
    {
        landing_pitch::Matrix target{};const auto down=g::pose({0,0,1},1.5f,1),level=g::pose({0,0,1},0,1);
        auto broken=down;broken[4]=NAN;
        check(g::settle(level,level,level,1.1f,target)==g::Settle::native,"flat landing is left alone");
        check(g::settle(down,level,level,1.1f,target)==g::Settle::refused,"a lost reference is refused");
        check(g::settle(broken,level,down,1.1f,target)==g::Settle::refused,"an unreadable board is refused");
        check(g::settle(down,level,down,NAN,target)==g::Settle::refused,"an unreadable limit is refused");
    }
    {
        // AC198 acid2 and AC199 acid3: one held step lost to a busy lock.
        std::atomic_flag busy{};busy.test_and_set();
        const auto take=[&]{return !busy.test_and_set(std::memory_order_acquire);};
        const auto began=std::chrono::steady_clock::now();
        check(!g::take_turn(take),"a lock that stays busy is given up");
        check(std::chrono::steady_clock::now()-began>=g::longest_wait,"the wait is used before giving up");
        unsigned tries=0;
        check(g::take_turn([&]{return ++tries==3;}) && tries==3,"a lock freed during the wait is taken once");
        tries=0;
        check(g::take_turn([&]{if(++tries==50)busy.clear();return take();}) && busy.test_and_set(),"a released lock is owned afterwards");
    }
    {
        // Only the landing skater, only while its first ground steps last.
        g::LandingShield shield;
        check(!shield.covers(7,100),"no landing, no shield");
        shield.raise(0,3,100);check(!shield.covers(0,100),"no skater, no shield");
        shield.raise(7,3,1000);
        check(shield.covers(7,1000)==3 && !shield.covers(8,1000),"only the landing skater is shielded");
        check(shield.covers(7,1000+g::shield_gap_ms-1)==3 && !shield.covers(7,1000+g::shield_gap_ms),"it lapses after the last held step");
        std::uint64_t last=0;
        for(std::uint64_t now=1000;now<3000;now+=33){shield.raise(7,3,now);if(shield.covers(7,now))last=now;}
        check(last>=1000+g::longest_shield_ms-33 && last<1000+g::longest_shield_ms,"holding on cannot stretch one landing");
        shield.raise(7,4,3000);check(shield.covers(7,3000)==4,"the next landing starts its own time");
        shield.drop();check(!shield.covers(7,3000),"a lost landing drops its shield");
        shield.raise(7,4,3010);check(shield.covers(7,3010)==4,"a later step of it can raise it again");
    }
    {
        // A Revert's brushed arm or leg is no fall; anything more is.
        g::LandingShield shield;shield.raise(7,3,1000);
        check(shield.covers_limbs(7,1000)==3 && !shield.covers_limbs(8,1000),"only the landing skater's limbs");
        check(shield.covers_limbs(7,999+g::longest_limb_ms)==3 && !shield.covers_limbs(7,1000+g::longest_limb_ms),"limbs lapse too");
        for(std::uint64_t now=1033;now<1300;now+=33)shield.raise(7,3,now);
        check(!shield.covers_limbs(7,1000+g::longest_limb_ms),"holding on cannot stretch it");
        shield.drop();check(!shield.covers_limbs(7,1100),"a lost landing keeps nothing");
        std::array<std::uint8_t,35> causes{};causes[0]=1;
        std::array<float,8> hits{0,0,0,7.93f,0,8.24f,0,0}; // AC246 spinefull1.
        const auto brush=[&]{return g::limb_brush(causes,0,hits,2);};
        check(brush(),"a hand on a shin");
        for(std::size_t i=1;i<causes.size();++i){causes[i]=1;check(!brush(),"any other cause is a fall");causes[i]=0;}
        for(std::size_t i:{0u,1u}){hits[i]=.5f;check(!brush(),"pelvis, spine or head");hits[i]=0;}
        hits[4]=std::nanf("");check(!brush(),"an unreadable hit");hits[4]=0;
        causes[0]=0;check(!brush(),"no cause, nothing to forgive");causes[0]=1;
        hits={};check(!brush(),"a cause without a limb's hit is not ours");
    }
    drops();
    std::printf("%d checks, %d failed\n",checks,failed);return failed;
}
}
