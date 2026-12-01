#include "Engine/Game/Input/sequence_program.h"
#include "Engine/Game/Input/event_journal.h"
#include <cstdlib>
#include <iostream>
using namespace dingosdk::input;
namespace {
struct Event {ControlToken token{};std::uint64_t at{},sequence{};std::uint32_t owners{},tags{};};
unsigned checks{};
void check(bool value,const char* why){++checks;if(!value){std::cerr<<why<<'\n';std::exit(1);}}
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
    std::cout<<checks<<" sequence program checks passed\n";
}
