#include "Extension/Skater/native_score_view.h"
#include <cstdlib>
#include <iostream>
namespace {
unsigned checks{};
void check(bool value,const char* why) {
    ++checks;if(!value){std::cerr<<why<<'\n';std::exit(1);}
}
}
int main() {
    using namespace dingosdk::tricks;
    NativeScoreSnapshot source;source.hud=0x12345678;source.scoring=0x23456789;source.manager=0x3456789a;
    source.current={100,1,2,0x456789ab,{0x456789ab},{0x456789ab}};
    source.previous_line={{418,2,3,0,{0x56789abc,0x6789abcd},{}}};
    NativeScoreViewReader reader;
    auto view=reader.observe(source,100);
    check(view && view->owner_epoch==1 && view->revision==1 && view->previous_line_revision==1,
        "first native snapshot is an observation baseline, not a fresh bank");
    check(view->current.points==100 && view->current.actions==1 && view->current.action_selected &&
        view->previous_line[0].points==418 && view->previous_line[0].actions==2,
        "view keeps native sequence values while excluding every native reference");
    source.current.points=120;
    auto cached=reader.observe(source,101);
    check(cached && cached->sampled_at==100 && cached->current.points==100,
        "repeated queries cannot reread native data or renew its original timestamp in one tick");
    reader.next_tick();view=reader.observe(source,117);
    check(view && view->revision==2 && view->previous_line_revision==1 && view->owner_epoch==1,
        "a current-sequence revision is distinct from a previous-line revision");
    reader.next_tick();view=reader.observe(source,134);
    check(view && view->revision==2 && view->previous_line_revision==1,
        "unchanged observations never create repeated completion events");
    source.previous_line[0].action_objects[0]=0x789abcde; // Same public totals, different native record.
    reader.next_tick();view=reader.observe(source,151);
    check(view && view->revision==3 && view->previous_line_revision==2,
        "private native record identity changes remain observable without publishing addresses");
    source.completed.push_back(source.current);source.current={};
    reader.next_tick();view=reader.observe(source,168);
    check(view && view->current_line.size()==1 && view->current_line[0].points==120 &&
        view->previous_line_revision==2,"completed current sequences are not mislabeled as a bank");
    reader.next_tick();reader.next_tick();view=reader.observe(source,202);
    check(view && view->owner_epoch==2 && view->revision==1 && view->previous_line_revision==1,
        "a missed observation tick starts a new provenance baseline");
    source.scoring+=1;reader.next_tick();view=reader.observe(source,219);
    check(view && view->owner_epoch==3 && view->revision==1,"a replacement native scoring owner cannot inherit history");
    reader.next_tick();check(!reader.observe(std::nullopt,236),"missing native data is unknown, never a zero-point award");
    check(reader.queried() && !reader.cached(),"missing result remains cached for the tick");
    reader.next_tick();view=reader.observe(source,253);
    check(view && view->owner_epoch==4,"native return after missing data establishes a new baseline");
    reader.next_tick();check(!reader.observe(source,252),"clock reversal refuses observation");
    for(unsigned fault=0;fault<5;++fault) {
        auto invalid=source;
        if(fault==0)invalid.manager=0;
        if(fault==1)invalid.completed.resize(65);
        if(fault==2)invalid.previous_line.resize(65);
        if(fault==3)invalid.previous_line[0].action_objects.resize(65,1);
        if(fault==4)invalid.previous_line[0].action_objects[0]=0;
        reader.next_tick();check(!reader.observe(invalid,300+fault),"invalid native schema bounds remain unavailable");
    }
    reader.next_tick();view=reader.observe(source,400);
    check(view && view->previous_line[0].points==418 && view->previous_line_revision==1,
        "recovered old bank data cannot masquerade as continuity after invalid observation");
    std::cout<<checks<<" native score projection checks passed\n";
}
