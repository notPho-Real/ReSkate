#include "Engine/Game/Input/press_claims.h"
#include "Engine/Game/Input/event_journal.h"
#include <cstdlib>
#include <iostream>
using namespace dingosdk::input;
namespace {
struct Event {ControlToken token{};std::uint64_t at{},sequence{};std::uint32_t owners{};};
enum class Owner {none,first,second,cancelled};
struct Press {Event press{},release{};std::uint64_t origin{};Owner owner{};std::uint64_t deadline{};bool released{};};
unsigned checks{};
void check(bool value,const char* why){++checks;if(!value){std::cerr<<why<<'\n';std::exit(1);}}
}
int main(){
    EventJournal<Event,4> journal;
    const ControlToken button{ControlSource::buttons,12,ControlEdge::press};
    PressClaims<Press,1> retained{std::array{button},Owner::none,Owner::cancelled};
    std::uint64_t origin=7;
    const auto consume=[&](std::span<const std::uint64_t> footprint){return journal.consume(footprint,8);};
    const auto observe=[&] {retained.observe(journal.events(),
        [&](const Event& event,Owner owner){return Press{event,{},origin,owner};},consume);};
    observe();
    check(!retained.get(0).press.sequence && !retained.claim(0,Owner::first,500,100,consume),"no physical press means no ownership");
    journal.record({button},100);observe();
    check(retained.get(0).origin==7 && retained.get(0).press.at==100,"press retains original metadata and time");
    check(!retained.claim(0,Owner::first,500,99,consume),"future physical input cannot be claimed");
    check(retained.claim(0,Owner::first,500,100,consume) && journal.events()[0].owners==8,"claim consumes the original event");
    origin=9;journal.record({{button.source,button.code,ControlEdge::release}},120);observe();
    check(retained.get(0).origin==7 && retained.get(0).released && retained.get(0).release.at==120 &&
        journal.events()[1].owners==8,"release inherits exclusive ownership without changing press origin");
    check(!retained.claim(0,Owner::second,600,130,consume),"another consumer cannot claim the same press");
    observe();check(journal.events().size()==2 && retained.get(0).deadline==500,"duplicate observation neither invents input nor renews a deadline");
    retained.reset();journal.reset();
    journal.record({button},200);journal.record({{button.source,button.code,ControlEdge::release}},220);observe();
    const std::array release{journal.events()[1].sequence};
    check(journal.consume(release,16),"another action can win before this pending claim");
    check(!retained.claim(0,Owner::first,500,230,consume) && journal.events()[0].owners==0,
        "conflicting release rejects the entire footprint without consuming its press");
    retained.reset();journal.reset();
    journal.record({button},250);observe();
    const auto down=retained.get(0).press.sequence;
    check(!retained.pass(0,down,Owner::first,Owner::second,700),"nobody can pass on a free press");
    check(retained.claim(0,Owner::first,500,250,consume) && !retained.pass(0,down+1,Owner::first,Owner::second,700) &&
        !retained.pass(0,down,Owner::second,Owner::first,700) && !retained.pass(0,down,Owner::first,Owner::none,700) &&
        retained.pass(0,down,Owner::first,Owner::second,700) && retained.get(0).owner==Owner::second &&
        retained.get(0).deadline==700,"its owner passes on a button that is still down");
    journal.record({{button.source,button.code,ControlEdge::release}},270);observe();
    check(!retained.pass(0,down,Owner::second,Owner::first,900),"not one that was let go");
    retained.reset();journal.reset();
    journal.record({button},300);
    const std::array press{journal.events()[0].sequence};check(journal.consume(press,16),"seed an already consumed press");
    observe();check(retained.get(0).owner==Owner::cancelled && !retained.claim(0,Owner::first,500,301,consume),
        "already consumed input cannot acquire a fresh owner from observation");
    retained.reset();journal.reset();
    journal.record({button},400);observe();
    for(unsigned i=0;i<5;++i)journal.record({{ControlSource::buttons,14,ControlEdge::press}},401+i);
    check(!retained.claim(0,Owner::first,900,410,consume),"overwritten physical evidence cannot be reconstructed from the retained copy");
    retained.reset();check(!retained.get(0).press.sequence && !retained.get(1).press.sequence,
        "owner reset and unknown channel expose no active press");
    journal.reset();journal.record({button},500);observe();
    journal.record({{button.source,button.code,ControlEdge::release}},510);observe();
    check(retained.claim(0,Owner::second,800,520,consume) && journal.events()[0].owners==8 &&
        journal.events()[1].owners==8,"a completed tap claims its original press and release atomically");
    std::cout<<checks<<" original press claim checks passed\n";
}
