#include "Engine/Game/Input/sequence_program.h"
#include "Engine/Game/Input/event_journal.h"
#include <cstdlib>
#include <iostream>
using namespace dingosdk::input;
namespace {
struct Event {ControlToken token{};std::uint64_t at{},sequence{};std::uint32_t owners{},tags{};DirectionQualification projection{};};
unsigned checks{};
void check(bool value,const char* why){++checks;if(!value){std::cerr<<why<<'\n';std::exit(1);}}
// AC352 on a Steam Deck: Down, Right, X on the D-pad and then Up, Down on the
// stick. The first Down belongs to the X, and made a Nose Manual of the Up.
void parted_throw_cases() {
    SequenceProgram::Rule rule;rule.command=1;rule.window_ms=450;rule.count=2;
    rule.steps[0]={ControlSource::direction,8,ControlEdge::press};rule.steps[1]={ControlSource::direction,2,ControlEdge::press};
    rule.opposed_axis=rule.inclusive_boundary=true;
    auto other=rule;other.command=2;std::swap(other.steps[0],other.steps[1]);
    const std::array rules{rule,other};
    // Static keeps this function under the stack limit of static analysis.
    static const auto program=SequenceProgram::make(rules);check(program.has_value(),"both ways round are bounded policies");
    static EventJournal<Event,32> journal;
    const auto any=[](std::uint64_t)->std::optional<std::uint32_t>{return 0u;};
    const auto qualified=[](const Event& event){return event.projection;};
    const auto button=[&](int code,std::uint64_t at,ControlEdge edge=ControlEdge::press) {
        journal.record({{ControlSource::buttons,static_cast<std::int16_t>(code),edge},at},at);
    };
    const auto flick=[&](int code,std::uint64_t at) {
        const auto sign=static_cast<std::int16_t>(code==8?1:-1);
        journal.record({{ControlSource::direction,static_cast<std::int16_t>(code),ControlEdge::press},at,0,0,0,{sign,at}},at);
        journal.record({{ControlSource::direction,static_cast<std::int16_t>(code),ControlEdge::release},at+15},at+15);
    };
    const auto seen=[&](std::uint64_t now){return program->recognize<32>(journal.events(),now,any,qualified);};
    for(const int first:{2,8})for(const int code:{8,12,13,14,15}) {
        const int second=10-first;
        journal.reset();flick(first,100);button(code,140);button(code,200,ControlEdge::release);flick(second,220);
        check(!seen(220),"a button between two throws parts them");
        flick(first,260);
        auto match=seen(260);
        check(match && match.command==(second==8?1u:2u) && match.footprint.first_at==220,"the throws after that button are a pair of their own");
        flick(second,300);flick(first,340);match=seen(340);
        check(match && match.command==(second==8?1u:2u),"throws slammed after it keep their own order");
    }
    // The D-pad's own buttons are the throws themselves, and letting a button go is no new press.
    journal.reset();button(14,90);button(0,100);flick(8,100);button(14,120,ControlEdge::release);button(1,200);flick(2,200);
    check(bool(seen(200)),"a pair on the D-pad stays a pair");
}
}
int main(){
    using Program=SequenceProgram;
    const ControlToken rt{ControlSource::triggers,1,ControlEdge::press};
    Program::Rule low;low.command=1;low.priority=20;low.steps[0]=rt;low.count=1;low.window_ms=500;low.required_tags=1;
    auto high=low;high.command=2;high.priority=1;high.required_tags=2;
    auto fallback=low;fallback.command=3;fallback.priority=30;fallback.required_tags=0;fallback.forbidden_tags=2;
    const std::array definitions{low,high,fallback};
    const auto program=Program::make(definitions);check(program && program->size()==3,"bounded policy compiles");
    EventJournal<Event,8> journal;
    const auto origin=[&](std::uint64_t sequence)->std::optional<std::uint32_t>{
        for(const auto& event:journal.events())if(event.sequence==sequence)return event.tags;
        return std::nullopt;
    };
    journal.record({rt,0,0,0,3},100);
    auto match=program->recognize<8>(journal.events(),110,origin);
    check(match && match.command==2 && match.footprint.first_at==100,"original context chooses declared priority without retiming input");
    check(journal.events()[0].owners==0,"recognition alone grants no exclusive or native authority");
    check(journal.consume(std::span(match.footprint.events).first(match.footprint.count),32),"caller claims complete original footprint");
    check(!program->recognize<8>(journal.events(),110,origin),"another rule cannot reuse an already claimed trigger");
    journal.reset();journal.record({rt,0,0,0,2},200);
    const auto missing=[](std::uint64_t)->std::optional<std::uint32_t>{return std::nullopt;};
    check(!program->recognize<8>(journal.events(),210,missing),"missing origin evidence never defaults to ground");
    match=program->recognize<8>(journal.events(),210,origin);
    check(match.command==2,"retained airborne origin survives an unrelated current-context change");
    check(!program->recognize<8>(journal.events(),199,origin) && !program->recognize<8>(journal.events(),700,origin),
        "future input and exclusive expiry remain refused");
    auto inclusive=high;inclusive.inclusive_boundary=true;
    const auto boundary=Program::make(std::span(&inclusive,1));
    check(boundary->recognize<8>(journal.events(),700,origin) && !boundary->recognize<8>(journal.events(),701,origin),
        "caller explicitly selects the original inclusive boundary");
    journal.reset();
    const ControlToken a{ControlSource::buttons,12,ControlEdge::release};
    const ControlToken x{ControlSource::buttons,14,ControlEdge::press};
    auto sequence=low;sequence.command=4;sequence.steps={a,x};sequence.count=2;sequence.required_tags=2;
    const auto ordered=Program::make(std::span(&sequence,1));
    journal.record({a,0,0,0,1},300);journal.record({x,0,0,0,2},320);
    match=ordered->recognize<8>(journal.events(),330,origin);
    check(match && match.footprint.count==2 && match.footprint.first_at==300 && match.footprint.last_at==320,
        "sequence uses the existing matcher across original contexts");
    const std::array last{match.footprint.events[1]};check(journal.consume(last,16),"seed a concurrent terminal claim");
    check(!journal.consume(std::span(match.footprint.events).first(2),32) && journal.events()[0].owners==0,
        "a delayed claim fails atomically when another consumer wins");
    for(unsigned fault=0;fault<9;++fault){
        auto bad=low;
        switch(fault){case 0:bad.command=0;break;case 1:bad.count=0;break;case 2:bad.count=7;break;
        case 3:bad.window_ms=0;break;case 4:bad.window_ms=2001;break;case 5:bad.forbidden_tags=bad.required_tags;break;
        case 6:bad.steps[0].source=ControlSource::vertical_stick;break;case 7:bad.steps[0].code=-1;break;
        default:bad.steps[0].edge=static_cast<ControlEdge>(2);break;}
        check(!Program::make(std::span(&bad,1)),"invalid rule policy is refused before installation");
    }
    check(!Program::make({}),"empty rules cannot create a partly initialized program");
    std::array<Program::Rule,129> excess{};excess.fill(low);
    check(!Program::make(excess),"program capacity is bounded");
    const AxisProjection vertical{12800,13057,3,2,false};
    check(vertical.valid() && vertical.sample({0,20000,18000})==1 &&
        vertical.sample({0,20000,-18000})==-1 && !vertical.sample({0,30000,12800}),
        "caller cone accepts deliberate diagonals but rejects shallow steering");
    check(vertical.sample({1,0,-32768})==1 && vertical.sample({2,0,32767})==-1 &&
        !vertical.sample({9,0,32767}),"exact D-pad direction overrides analog without projected diagonal presses");
    for(int axis_x=-32768;axis_x<=32767;axis_x+=257)for(int axis_y=-32768;axis_y<=32767;axis_y+=257) {
        const int abs_x=axis_x<0?-axis_x:axis_x,abs_y=axis_y<0?-axis_y:axis_y;
        const int reference=abs_y*3>=abs_x*2 && (axis_y>=12800 || axis_y<=-13057)?(axis_y>0?1:-1):0;
        const PhysicalControls physical{0,static_cast<std::int16_t>(axis_x),static_cast<std::int16_t>(axis_y)};
        check(vertical.sample(physical)==reference,"extracted cone retains the existing signed-magnitude contract");
        const AxisProjection horizontal{12800,13057,3,2,true};
        check(horizontal.sample({0,physical.y,physical.x})==reference,"equivalent horizontal projection has the same admission");
    }
    auto projected=low;projected.required_tags=0;projected.window_ms=450;
    projected.steps={ControlToken{ControlSource::direction,8,ControlEdge::press},
        ControlToken{ControlSource::direction,2,ControlEdge::press}};
    projected.count=2;projected.opposed_axis=true;projected.inclusive_boundary=true;
    const auto opposed=Program::make(std::span(&projected,1));
    check(opposed.has_value(),"opposed throws are a bounded sequence policy");
    const auto qualified=[](const Event& event){return event.projection;};
    const auto direction_event=[](int code,std::uint64_t at,int value,ControlEdge edge=ControlEdge::press) {
        return Event{{ControlSource::direction,static_cast<std::int16_t>(code),edge},at,0,0,0,
            {static_cast<std::int16_t>(value),value?at:0}};
    };
    journal.reset();
    journal.record(direction_event(8,100,1),100);
    journal.record(direction_event(8,120,1,ControlEdge::release),120);
    journal.record(direction_event(9,120,1),120);
    journal.record(direction_event(9,140,-1,ControlEdge::release),140);
    journal.record(direction_event(3,140,-1),140);
    match=opposed->recognize<8>(journal.events(),140,origin,qualified);
    check(match && match.footprint.events[0]==journal.events()[0].sequence &&
        match.footprint.events[1]==journal.events()[4].sequence && match.footprint.first_at==100,
        "diagonal jitter preserves the first physical throw rather than renewing its clock");
    check(!opposed->recognize<8>(journal.events(),141,origin,qualified),
        "held directions do not replay a previously qualified reversal");
    check(journal.consume(std::span(match.footprint.events).first(2),32) &&
        !opposed->recognize<8>(journal.events(),140,origin,qualified),
        "the exact original pair has exclusive consumption");
    for(unsigned delay:{449u,450u,451u}) {
        journal.reset();journal.record(direction_event(9,100,1),100);
        journal.record(direction_event(8,100+delay-1,1),100+delay-1);
        journal.record(direction_event(3,100+delay,-1),100+delay);
        check(bool(opposed->recognize<8>(journal.events(),100+delay,origin,qualified))==(delay<=450),
            "same-sign jitter cannot extend the caller's original pair window");
    }
    // A single eight-way throw can enter the cone later; qualification must
    // preserve its original timestamp and cannot revive a released/owned edge.
    Event late=direction_event(3,200,0);late.sequence=90;
    check(qualify_direction(late,late.projection,-1,210) && late.at==200 &&
        late.sequence==90 && late.projection.at==210,"same-edge cone qualification retains original physical provenance");
    check(!qualify_direction(late,late.projection,-1,220),"cone jitter cannot refresh existing qualification");
    late.projection={};late.owners=1;
    check(!qualify_direction(late,late.projection,-1,210),"claimed directions cannot be revived");
    late.owners=0;late.token.edge=ControlEdge::release;
    check(!qualify_direction(late,late.projection,-1,210),"release cannot mint another throw");
    late.token.edge=ControlEdge::press;
    check(!qualify_direction(late,late.projection,-1,199),"qualification cannot precede its original edge");
    late.projection={-1,210};
    journal.reset();journal.record(direction_event(9,100,1),100);journal.record(late,200);
    match=opposed->recognize<8>(journal.events(),210,origin,qualified);
    check(match && match.footprint.last_at==200 && !opposed->recognize<8>(journal.events(),209,origin,qualified),
        "late cone entry recognizes at observation time without rewriting original command time");
    for(unsigned fault=0;fault<5;++fault) {
        auto bad=projected;
        switch(fault){case 0:bad.count=1;break;case 1:bad.steps[1].code=8;break;
        case 2:bad.steps[1].edge=ControlEdge::release;break;case 3:bad.simultaneous=true;break;
        default:bad.allow_intervening=false;break;}
        check(!Program::make(std::span(&bad,1)),"invalid opposed-axis policies cannot enter execution");
    }
    parted_throw_cases();
    std::cout<<checks<<" sequence program checks passed\n";
}
