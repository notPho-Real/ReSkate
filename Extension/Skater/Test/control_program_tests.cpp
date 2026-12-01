#include "Extension/Skater/control_program.h"
#include "Extension/Skater/control_observer.h"
#include "Extension/Skater/native_flip.h"
#include <cstdlib>
#include <iostream>
namespace fixture {
using namespace dingosdk;
NoBailSkater rider{1,2,3,4,5};
skater_control::Frame observed;
bool actor_permitted{},request_allowed=true,action_published=true,native_ready=true;
std::uint64_t session{},next_session{},next_ticket{};
unsigned requests{};
int selection{};
skater_control::ActionDelivery delivery;
void reset_frame(){
    action_published=true;
    observed={};observed.valid=observed.flip_known=observed.airborne=true;
    observed.owner={1,2,3,4,5};observed.owner_generation=observed.contact_generation=observed.action_generation=1;
    observed.physics_step=1;observed.sampled_at=100;observed.state=201;observed.mode=2;
    observed.flip_id=1;observed.airborne_episode=1;observed.mode_generation=1;observed.selection_object=6;
}
}
namespace dingosdk::control_observer {
skater_control::Sample sample(NoBailSkater& owner) noexcept {owner=fixture::rider;return {};}
skater_control::Frame binding_owner(std::uint64_t,const NoBailSkater&,skater_control::Sample) noexcept {
    return fixture::observed;
}
skater_control::Frame correlate(std::uint64_t,const NoBailSkater&,skater_control::Sample,skater_control::Correlation*) noexcept {
    return fixture::action_published?fixture::observed:skater_control::Frame{};
}
}
namespace dingosdk::skater_actions::flip {
std::uint64_t acquire_session() noexcept {if(fixture::session)return 0;return fixture::session=++fixture::next_session;}
void release_session(std::uint64_t token) noexcept {if(token && token==fixture::session){fixture::session=0;fixture::actor_permitted=false;}}
void tick(std::uint64_t token,bool permitted) noexcept {if(token && token==fixture::session)fixture::actor_permitted=permitted;}
bool available(std::uint64_t token) noexcept {return token && token==fixture::session && fixture::actor_permitted && fixture::native_ready;}
std::uint64_t arm(std::uint64_t token,const NoBailSkater&,bool) noexcept {
    if(!available(token))return 0;
    const auto ticket=++fixture::next_ticket;fixture::delivery.begin(ticket,100);return ticket;
}
bool request(const NoBailSkater&,std::uint64_t ticket,std::int32_t id) noexcept {
    if(!fixture::request_allowed)return false;
    ++fixture::requests;fixture::selection=id;
    return fixture::delivery.request(ticket,id,101);
}
void cancel(std::uint64_t ticket) noexcept {(void)fixture::delivery.cancel(ticket,102);}
skater_control::ActionDelivery::Snapshot delivery(const NoBailSkater&,std::uint64_t ticket) noexcept {return fixture::delivery.snapshot(ticket);}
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
int main(){
    using namespace dingosdk;
    namespace program=control_program;
    fixture::reset_frame();
    const input::PadOutput up{},down{0x4000};
    check(program::configure("test",definition(),100).empty(),"complete program acquires the existing actor and output owners");
    check(!input::pad_outputs().write("other",0,down,100).empty(),"ordinary replacement cannot compete with the program");
    program::observe(0,down,100,true);
    check(fixture::requests==0,"startup-held input is baseline only");
    auto masked=down;check(program::mask(0,masked) && !masked.buttons,"only the declared native button is masked");
    program::observe(0,up,101,true);program::observe(0,down,102,true);
    check(fixture::requests==1 && fixture::selection==2,"fresh original AIR X reaches the supported native Kickflip request");
    const auto state=program::status("test");
    check(state && state->requests==1 && state->last_input_at==102 && state->delivery.phase==skater_control::ActionDelivery::Phase::requested,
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
    check(program::configure("test",moved,104).empty() && program::status("test")->session==working->session,
        "valid controller move retains the existing exclusive native session");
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
    program::tick(552,true);
    check(program::status("test").has_value(),"transport survives a phase publication gap with authenticated owner");
    fixture::action_published=true;
    program::observe(0,down,553,true);
    check(fixture::requests==requested,"an uncorrelated physical edge cannot acquire authority from later publication");
    program::observe(0,up,554,true);program::observe(0,down,555,true);
    check(fixture::requests==requested+1,"a new authenticated edge remains usable after the publication gap");
    program::observe(0,up,554,true);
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
    for(unsigned index=0;index<102;++index)program::observe(0,index%2?up:lt,2610+index,true);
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
    std::cout<<checks<<" production control program checks passed\n";
}
