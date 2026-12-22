#include "Extension/ArcadeMode/arcade_trickpedia.h"
#include "Extension/ArcadeMode/arcade_registry_validation.h"
#include "Extension/ArcadeMode/arcade_native_mapping.h"
#include "Extension/ArcadeMode/arcade_native_grab_lease.h"
#include <cstdlib>
#include <iostream>
using namespace dingosdk::arcade_mode;
namespace {
void require(bool good,const char* message){if(!good){std::cerr<<message<<'\n';std::exit(1);}}
const TrickDefinition& required_trick(ArcadeTrick id) {
    if(const auto* definition=trick_definition(id))return *definition;
    std::cerr<<"missing required trick definition "<<static_cast<unsigned>(id)<<'\n';
    std::exit(1);
}
std::string label(std::uint32_t button){return button==0x1000?"A":button==0x4000?"X":button==0x2000?"B":button==0x8000?"Y":"other";}
}
#include "arcade_evidence_tests.inl"
int main() {
    struct DirectFlip {ArcadeTrick trick;TrickDirection direction;const char* name;unsigned ordinary,nollie;};
    for(const auto choice:{DirectFlip{ArcadeTrick::hardflip_360,TrickDirection::up_left,"360 Hardflip",15,26},
                           DirectFlip{ArcadeTrick::inward_heelflip_360,TrickDirection::up_right,"360 Inward Heelflip",12,30},
                           DirectFlip{ArcadeTrick::flip_360,TrickDirection::down_left,"360 Flip",11,29},
                           DirectFlip{ArcadeTrick::heelflip_360,TrickDirection::down_right,"Laserflip",14,27}}) {
        const auto* trick=trick_definition(choice.trick);
        const auto* repeated=binding_for(choice.trick,BindingPattern::named);
        const auto* direct=binding_for(choice.trick,BindingPattern::extended_flip);
        require(trick && trick->name==choice.name && trick->native_flip==choice.ordinary && trick->nollie_flip==choice.nollie &&
            repeated && repeated->direction==choice.direction && repeated->presses==2 &&
            direct && direct->direction==choice.direction && direct->presses==1,
            "direct 360 flip keeps exact native identities, name and existing repeated binding");
        const auto guide=trickpedia::native_card_guidance(*trick,
            [](std::uint32_t button){return button==0x80?std::string("R3"):label(button);});
        require(guide.inputs.size()==2 && guide.inputs[1].find(trickpedia::direction_name(choice.direction))!=std::string::npos &&
            guide.inputs[1].find("R3")!=std::string::npos &&
            guide.inputs[1].find("when pressing X; single flip only")!=std::string::npos,
            "native 360 flip guidance derives the direct modifier-at-press alternative from the registry");
    }
    const auto shifty=trickpedia::native_card_guidance(*trick_definition(ArcadeTrick::tail_bs_shifty),label);
    require(shifty.inputs.front().find("Choose Tail BS Shifty")!=std::string::npos &&
        shifty.inputs.front().find("currently Double Grab")!=std::string::npos &&
        shifty.inputs.front().find("Center the left stick")!=std::string::npos,
        "selected-grab card must explain the required pose instead of advertising another selected grab");
    const auto finger=trickpedia::native_card_guidance(*trick_definition(ArcadeTrick::finger_1),label);
    require(finger.inputs.front().find("holding Nosegrab with both feet on the board")!=std::string::npos &&
        finger.inputs.front().find("Keep B held through the catch")!=std::string::npos,
        "fingerflip card must retain its actual source grab and catch hold prerequisite");
    const auto double_grab=trickpedia::native_card_guidance(*trick_definition(ArcadeTrick::double_grab),label);
    require(double_grab.inputs.size()==2 && double_grab.inputs[0].starts_with("In the air:") &&
        double_grab.inputs[1].starts_with("On the ground:") &&
        double_grab.inputs[1].find("Choose ")==std::string::npos,
        "ground and selected airborne grab alternatives must remain distinct");
    for(const auto title:{"ID_SKATEPEDIA_FS_POPSHUVIT_UNDERFLIP","ID_SKATEPEDIA_NOLLIE_BS_POPSHUVIT",
                          "ID_SKATEPEDIA_HOSPITALFLIP","ID_SKATEPEDIA_NOLLIE_FRONTFOOTIMPOSSIBLE",
                          "ID_SKATEPEDIA_BACKFOOTIMPOSSIBLE"}) {
        const auto binding=dingosdk::arcade_mode::trickpedia::native_card_binding(title);
        if(binding.trick || !binding.planned)return 1;
    }

    const auto errors=validate_registry(trick_registry);for(const auto& e:errors)std::cerr<<e<<'\n';
    require(errors.empty(),"registry invalid");
    for(bool nollie:{false,true}) {
        const auto binding=trickpedia::native_card_binding(nollie?
            "ID_SKATEPEDIA_NOLLIE_BACKFOOTIMPOSSIBLE":"ID_SKATEPEDIA_FRONTFOOTIMPOSSIBLE");
        require(binding.trick && binding.trick->id==ArcadeTrick::frontfoot_impossible && binding.nollie==nollie &&
            native_flip_id(binding.trick->id,nollie)==(nollie?39:37),"alternate Impossible card preserves exact foot and stance identity");
        const auto diagram=trickpedia::diagram(*binding.trick,binding.trick->bindings[0]);
        require(!diagram.proposed && diagram.steps.front().buttons==0x80 &&
            diagram.steps[2].direction==TrickDirection::left && diagram.steps.back().buttons==0x4000 &&
            diagram.condition.find("nollie context selects Back Foot Impossible")!=std::string::npos,
            "alternate Impossible diagram shows exact extended chord and asymmetric nollie name");
        const auto guidance=trickpedia::native_card_guidance(*binding.trick,label,ArcadeTrick::double_grab,nollie);
        require(guidance.inputs.back().find("Nollie Back Foot Impossible")!=std::string::npos &&
            trick_status(*binding.trick)==TrickStatus::experimental && binding.trick->evidence.trials.empty(),
            "alternate Impossible guidance retains naming distinction without invented native acceptance");
    }
    for(const auto title:{"ID_SKATEPEDIA_FRONTFOOTIMPOSSIBLE_UNDERFLIP","ID_SKATEPEDIA_NOLLIE_BACKFOOTIMPOSSIBLE_UNDERFLIP"})
        require(!trickpedia::native_card_binding(title).trick,"underflip cannot borrow ordinary Impossible inputs");
    const auto& triple=required_trick(ArcadeTrick::triple_kickflip);
    require(triple.binding_count==2 && triple.bindings[1].pattern==BindingPattern::held_repeat &&
        triple.bindings[1].direction==TrickDirection::none && triple.bindings[1].presses==3,
        "Triple Kickflip exposes the neutral third-X binding");
    const auto neutral_triple=trickpedia::diagram(triple,triple.bindings[1]);
    unsigned presses{},releases{},directions{};
    for(const auto& step:neutral_triple.steps) {
        if(step.kind==StepKind::press && step.buttons==0x4000)++presses;
        if(step.kind==StepKind::release && step.buttons==0x4000)++releases;
        if(step.kind==StepKind::direction)++directions;
    }
    require(!neutral_triple.proposed && presses==3 && releases==2 && !directions &&
        neutral_triple.window_ms==InputTiming::extra_press_ms &&
        neutral_triple.condition.find("third X before the double catches")!=std::string::npos &&
        trick_status(triple)==TrickStatus::experimental,
        "neutral triple guide shows three physical presses and the owned-double condition without native acceptance");
    for(const auto id:{ArcadeTrick::triple_kickflip,ArcadeTrick::triple_heelflip}) {
        const auto* definition=trick_definition(id);
        require(definition->evidence.remaining.find("binding implemented")!=std::string_view::npos &&
            definition->evidence.remaining.find("acceptance remain unverified")!=std::string_view::npos &&
            definition->evidence.trials.empty(),
            "implemented triples explain the native acceptance gap without inventing native trials");
    }
    const auto& laser=required_trick(ArcadeTrick::heelflip_360);
    require(laser.name=="Laserflip" && trick_name(laser.id)=="Laserflip" &&
        laser.key=="heelflip_360" && native_flip_id(laser.id,false)==14 && native_flip_id(laser.id,true)==27,
        "native Laserflip identity names HUD and guide without changing serialized semantic or native routing");
    require(select_named_trick(TrickFamily::flip,TrickDirection::down_right,2)==laser.id,
        "Laserflip retains the existing repeated directional binding");
    for(bool full_turn:{false,true})for(bool nollie:{false,true}) {
        const auto binding=trickpedia::native_card_binding(full_turn?
            (nollie?"ID_SKATEPEDIA_NOLLIE_FS_360_POPSHUVIT":"ID_SKATEPEDIA_FS_360_POPSHUVIT"):
            (nollie?"ID_SKATEPEDIA_NOLLIE_FS_POPSHUVIT":"ID_SKATEPEDIA_FS_POPSHUVIT"));
        require(binding.trick && binding.trick->id==(full_turn?ArcadeTrick::fs_shove_it_360:ArcadeTrick::fs_pop_shove_it) && binding.nollie==nollie,
            "frontside native card selects only its exact registry identity");
        require(native_flip_id(binding.trick->id,nollie)==(full_turn?(nollie?25:13):(nollie?22:7)) &&
            trick_status(*binding.trick)==TrickStatus::experimental,"source mapping is executable but not native verified");
        require(binding.trick->evidence.remaining.find("binding implemented")!=std::string_view::npos &&
            binding.trick->evidence.trials.empty(),"implemented binding has source evidence without fabricated native receipts");
        const auto diagram=trickpedia::diagram(*binding.trick,binding.trick->bindings[0]);
        require(!diagram.proposed && diagram.steps.front().buttons==0x80 &&
            diagram.steps[2].direction==(full_turn?TrickDirection::up:TrickDirection::down) && diagram.steps.back().buttons==0x4000,
            "frontside guide uses the exact R3 plus direction plus X registry binding");
    }
    for(const auto& t:trick_registry) {
        require(trick_definition(t.id)==&t,"identity lookup");
        require(trick_status(t)!=TrickStatus::verified,"candidate has no full gameplay receipt");
        require(native_flip_id(t.id,false)==t.native_flip,"production native mapping");
        for(unsigned i=0;i<t.binding_count;++i) {
            const auto& b=t.bindings[i];
            require(!trickpedia::diagram(t,b).steps.empty(),"missing input diagram");
            if(b.pattern==BindingPattern::named) {
                const auto family=t.category==TrickCategory::flips?TrickFamily::flip:t.category==TrickCategory::grabs?TrickFamily::grab:TrickFamily::grind;
                require(select_named_trick(family,b.direction,b.presses)==b.variant,"production binding differs");
            }
        }
        for(unsigned i=0;i<t.grab_variant_count;++i) {
            const auto& p=t.grab_variants[i];
            require(native_grab::pilot(p.trick)==&native_grab::pilots[p.actor_index],"native animation slot changed");
        }
    }
    auto changed=trick_registry;
    changed[0].bindings[0].direction=TrickDirection::none;
    require(select_registry_trick(changed,TrickFamily::flip,TrickDirection::left,1)==ArcadeTrick::none,"old gameplay binding survived edit");
    require(trickpedia::diagram_text(trickpedia::diagram(changed[0],changed[0].bindings[0]),label)=="X","guide did not follow edited binding");
    changed=trick_registry;
    for(auto& t:changed)if(t.id==ArcadeTrick::crossbone)for(unsigned i=0;i<t.binding_count;++i)
        if(t.bindings[i].pattern==BindingPattern::extended_grab) {
            t.bindings[i].direction=TrickDirection::none;
            require(extended_grab_binding(changed,0,ArcadeTrick::double_grab)==t.id,"extended gameplay binding did not follow direction edit");
            const auto d=trickpedia::diagram(t,t.bindings[i]);
            require(trickpedia::diagram_text(d,label).find("Up-left")==std::string::npos,"extended guide retained old direction");
        }
    changed=trick_registry;changed[1].id=changed[0].id;
    require(!validate_registry(changed).empty(),"duplicate identity/status accepted");
    changed=trick_registry;changed[1].bindings[0]=changed[0].bindings[0];
    require(!validate_registry(changed).empty(),"conflict accepted");
    changed=trick_registry;changed[0].native_flip=0;
    require(!validate_registry(changed).empty(),"missing native handler accepted");
    changed=trick_registry;changed[0].name={};
    require(!validate_registry(changed).empty(),"missing name accepted");
    changed=trick_registry;changed[0].executor=TrickExecutor::none;
    require(!validate_registry(changed).empty(),"Planned entry retained executable mapping");
    evidence_tests();
    for(bool enabled:{false,true,false,true,false})require(trickpedia::show_arcade(enabled,true)==enabled,"same-session OFF restoration policy");
    require(!trickpedia::show_arcade(true,false) && !trickpedia::show_arcade(true,true,true),"focus/load leak");
    const auto all=trickpedia::browse({});
    require(all.size()==trick_registry.size(),"grouping lost a registry entry");
    std::array<bool,trickpedia::category_names.size()> groups{};
    for(std::size_t i=0;i<all.size();++i) {
        groups[static_cast<unsigned>(all[i]->category)]=true;
        if(i)require(all[i-1]->category<all[i]->category ||
            (all[i-1]->category==all[i]->category && all[i-1]->name<all[i]->name),
            "browse must group by type and alphabetize within each type");
    }
    for(bool group:groups)require(group,"a trick type disappeared");
    const auto flatland=trickpedia::browse({"",static_cast<int>(TrickCategory::flatground),-1});
    for(const auto* entry:flatland)require(entry->category==TrickCategory::flatground,"type filter leaked another group");
    const auto caspers=trickpedia::browse({"CASPER",-1,-1});
    require(caspers.size()==2 && caspers[0]->id==ArcadeTrick::casper && caspers[1]->id==ArcadeTrick::casper_flip,
        "Casper and its flip must be searchable");
    for(const auto* entry:caspers) {
        require(entry->category==TrickCategory::flatground && entry->executor==TrickExecutor::custom_flatland,
            "Casper must be executable flatland");
        require(trick_status(*entry)==TrickStatus::experimental && !entry->native_flip && !entry->nollie_flip,
            "custom animation must not claim native trick acceptance");
        auto broken=*entry;++broken.bindings[0].parameter;
        require(!registry_handler_present(broken),"guide timing drift accepted");
        broken=*entry;broken.bindings[0].second_button=TrickControls::grab;
        require(!registry_handler_present(broken),"guide button drift accepted");
    }
    const auto entry_diagram=trickpedia::diagram(*caspers[0],caspers[0]->bindings[0]);
    const auto flip_diagram=trickpedia::diagram(*caspers[1],caspers[1]->bindings[0]);
    require(trickpedia::diagram_text(entry_diagram,label)=="X -> release X -> Y" &&
        entry_diagram.window_ms==300 && entry_diagram.condition.find("Established Manual")!=std::string::npos,
        "Casper entry guide differs from established Manual input");
    require(trickpedia::diagram_text(flip_diagram,label)=="X -> release X -> X" &&
        flip_diagram.window_ms==200 && flip_diagram.condition.find("Held Casper")!=std::string::npos,
        "Casper Flip guide differs from held input");
    require(trickpedia::browse({"kickflip",-1,-1}).size()>=3,"search");
    trickpedia::Query controller_query;
    for(unsigned key:{10u,8u,2u,10u,5u,11u,8u,15u})trickpedia::search_key(controller_query,key);
    require(trickpedia::browse(controller_query)==trickpedia::browse({"kickflip",-1,-1}),"controller and keyboard searches differ");
    require(trickpedia::search_key(controller_query,39) && controller_query.search=="KICKFLIP","finishing search lost query");
    trickpedia::search_key(controller_query,37);require(controller_query.search=="KICKFLI","controller erase");
    trickpedia::search_key(controller_query,38);require(controller_query.search.empty(),"controller clear");
    controller_query.search=std::string(64,'A');trickpedia::search_key(controller_query,0);
    require(controller_query.search.size()==64,"controller query exceeded field bound");
    controller_query.search="caf\xc3\xa9";trickpedia::search_key(controller_query,37);
    require(controller_query.search=="caf","controller erase split physical keyboard UTF-8 input");
    require(trickpedia::browse({"",-1,0}).empty(),"unverified family advertised verified");
    const auto specials=trickpedia::browse({"",7,2});require(specials.size()>=3,"planned specials missing");
    for(const auto* t:specials)require(t->executor==TrickExecutor::none,"planned special substitutes handler");
    auto proposed=*specials.front();proposed.binding_count=1;
    auto& sequence=proposed.bindings[0];sequence.pattern=BindingPattern::sequence;sequence.variant=proposed.id;
    sequence.sequence={{{{StepKind::direction,0,TrickDirection::down},{StepKind::then},
        {StepKind::hold,TrickControls::mask(TrickControls::grab)},{StepKind::together},
        {StepKind::press,TrickControls::mask(TrickControls::flip)},{StepKind::then},
        {StepKind::release,TrickControls::mask(TrickControls::grab)}}},7,350};
    proposed.special={ArcadeTrick::ollie,"airborne","","continue the current combo"};
    const auto special_diagram=trickpedia::diagram(proposed,sequence);
    require(special_diagram.proposed && special_diagram.window_ms==350 &&
        trickpedia::diagram_text(special_diagram,label)=="Down -> hold B + X -> release B","special sequence diagram");
    require(special_diagram.condition.find("after Ollie")!=std::string::npos,"preceding trick missing");
    require(trick_status(proposed)==TrickStatus::planned && registry_handler_present(proposed),"proposed sequence became executable");
    require(manual_pair_trick(1,-1)==ArcadeTrick::manual && manual_pair_trick(-1,1)==ArcadeTrick::nose_manual,"manual registry binding");
    require(neutral_flip_trick()==ArcadeTrick::kickflip,"neutral production binding");
    const auto& turn=required_trick(ArcadeTrick::ground_half_turn);
    require(turn.executor==TrickExecutor::ground_turn,"executable ground turn missing");
    const auto turn_diagram=trickpedia::diagram(turn,turn.bindings[0]);
    require(turn_diagram.window_ms==333 && turn_diagram.steps.back().buttons==(1u<<9) &&
        turn_diagram.steps.front().direction==TrickDirection::down,"ground turn guide differs from recognizer descriptor");
    const auto* boneless=trick_definition(ArcadeTrick::boneless);
    const auto steps=trickpedia::diagram(*boneless,boneless->bindings[0]);
    require(steps.window_ms==footplant_repeat_ms && trickpedia::diagram_text(steps,label)=="Up -> release direction -> Up -> A","multi-stage diagram");
    require(trick_definition(ArcadeTrick::nosegrab_alternate)==trick_definition(ArcadeTrick::nosegrab),"duplicate pose identity");
    const auto native_kick=trickpedia::native_card_guidance(*trick_definition(ArcadeTrick::kickflip),label);
    require(!native_kick.inputs.empty() && native_kick.inputs.front().find("X")!=std::string::npos,
        "native card did not reuse the production flip binding");
    require(native_kick.status=="Experimental","native card overstated unverified gameplay");
    const auto native_planned=trickpedia::native_card_guidance(proposed,label);
    require(native_planned.status=="Planned" && native_planned.inputs.size()==1 &&
        native_planned.inputs.front().find("not available yet")!=std::string::npos,
        "planned native card advertised an executable sequence");
    const auto native_casper=trickpedia::native_card_guidance(*trick_definition(ArcadeTrick::casper),label);
    require(native_casper.inputs.size()>=3 && native_casper.inputs.back().find("Ollie out")!=std::string::npos,
        "native Casper guidance omitted its exit");
    const auto native_casper_flip=trickpedia::native_card_guidance(*trick_definition(ArcadeTrick::casper_flip),label);
    require(native_casper_flip.inputs.back()=="During Casper; returns to Manual.",
        "Casper Flip guidance used the entry phase instead of the held phase");
    require(trickpedia::native_card_trick("ID_SKATEPEDIA_OLLIE")->id==ArcadeTrick::ollie &&
        trickpedia::native_card_trick("ID_SKATEPEDIA_KICKFLIP")->id==ArcadeTrick::kickflip,
        "observed native title identifiers no longer match the registry");
    require(!trickpedia::native_card_trick("ID_SKATEPEDIA_UNKNOWN") &&
        !trickpedia::native_card_trick("ID_OTHER_KICKFLIP"),"unrecognized native title matched");
    struct NativeMapping {std::string_view title;ArcadeTrick trick;bool nollie;};
    for(const auto& sample:std::array{
        NativeMapping{"ID_SKATEPEDIA_BS_POPSHUVIT",ArcadeTrick::pop_shove_it,false},
        NativeMapping{"ID_SKATEPEDIA_360_POPSHUVIT",ArcadeTrick::shove_it_360,false},
        NativeMapping{"ID_SKATEPEDIA_INWARDHEEL",ArcadeTrick::inward_heelflip,false},
        NativeMapping{"ID_SKATEPEDIA_LASERFLIP",ArcadeTrick::heelflip_360,false},
        NativeMapping{"ID_SKATEPEDIA_NOLLIE",ArcadeTrick::ollie,true},
        NativeMapping{"ID_SKATEPEDIA_NOLLIE_KICKFLIP",ArcadeTrick::kickflip,true},
        NativeMapping{"ID_SKATEPEDIA_N_VARIALKICKFLIP",ArcadeTrick::varial_kickflip,true},
        NativeMapping{"ID_SKATEPEDIA_N_LASERFLIP",ArcadeTrick::heelflip_360,true},
        NativeMapping{"ID_SKATEPEDIA_N_360INWARDHEEL",ArcadeTrick::inward_heelflip_360,true},
        NativeMapping{"ID_SKATEPEDIA_GRIND_BS5050",ArcadeTrick::grind_50_50,false},
        NativeMapping{"ID_SKATEPEDIA_GRIND_FSNOSE",ArcadeTrick::nosegrind,false},
        NativeMapping{"ID_SKATEPEDIA_GRIND_BS50",ArcadeTrick::grind_5_0,false},
        NativeMapping{"ID_SKATEPEDIA_GRIND_FSSALAD",ArcadeTrick::salad,false},
        NativeMapping{"ID_SKATEPEDIA_GRABFS",ArcadeTrick::indy,false},
        NativeMapping{"ID_SKATEPEDIA_GRABBS",ArcadeTrick::basic_bs_grab,false},
        NativeMapping{"ID_SKATEPEDIA_GRABDOUBLE",ArcadeTrick::double_grab,false},
        NativeMapping{"ID_SKATEPEDIA_GRABNOSEGRAB",ArcadeTrick::nosegrab,false},
        NativeMapping{"ID_SKATEPEDIA_GRABNOSEBONE",ArcadeTrick::fs_nosebone,false},
        NativeMapping{"ID_SKATEPEDIA_GRABWEDDLE",ArcadeTrick::weddle,false},
        NativeMapping{"ID_SKATEPEDIA_GRABTUCKKNEE",ArcadeTrick::tuck_knee,false},
        NativeMapping{"ID_SKATEPEDIA_GRABFSSHIFTYTAILGRAB",ArcadeTrick::tail_fs_shifty,false},
        NativeMapping{"ID_SKATEPEDIA_GRABBSSHIFTYTAILGRAB",ArcadeTrick::tail_bs_shifty,false}}) {
        const auto binding=trickpedia::native_card_binding(sample.title);
        require(binding.trick && binding.trick->id==sample.trick && binding.nollie==sample.nollie,
            "observed native variant did not resolve to its own binding");
    }
    for(const auto title:{"ID_SKATEPEDIA_FS_POPSHUVIT_UNDERFLIP",
        "ID_SKATEPEDIA_NOLLIE_FRONTFOOTIMPOSSIBLE","ID_SKATEPEDIA_BACKFOOTIMPOSSIBLE",
        "ID_SKATEPEDIA_NOLLIE_BS_POPSHUVIT","ID_SKATEPEDIA_NOLLIE_METHOD"})
        require(!trickpedia::native_card_binding(title).trick,"missing or ambiguous variant borrowed another trick");
    const auto nollie_guidance=trickpedia::native_card_guidance(*trick_definition(ArcadeTrick::kickflip),
        [](std::uint32_t b){return b==TrickControls::trigger_mask(0)?std::string("LT"):label(b);},ArcadeTrick::double_grab,true);
    require(nollie_guidance.inputs[nollie_guidance.inputs.size()-2]=="Tap LT before the Ollie to select Nollie; tap again for normal setup."&&
        nollie_guidance.inputs.back().find("Hold LT selects Pressure setup")!=std::string::npos,
        "Nollie card distinguishes tap selection from held Pressure without inventing a supported Pressure launch");
    const auto trigger_label=[](std::uint32_t b){return b==TrickControls::trigger_mask(0)?std::string("LT"):
        b==TrickControls::trigger_mask(1)?std::string("RT"):label(b);};
    const auto& revert=required_trick(ArcadeTrick::revert);
    require(revert.executor==TrickExecutor::native_revert&&revert.bindings[0].context==BindingContext::qualified_vert_landing,
        "Revert keeps its exact native identity while its display binding requires a qualified vert landing");
    const auto revert_diagram=trickpedia::diagram(revert,revert.bindings[0]);
    require(revert_diagram.condition.starts_with("Landing from a qualified vert air")&&
        revert_diagram.condition.find("also during an admitted manual")==std::string::npos,
        "Revert diagram cannot advertise ordinary ground or Manual admission");
    const auto revert_guidance=trickpedia::native_card_guidance(revert,trigger_label);
    require(revert_guidance.inputs[1]=="Press LT or RT at touchdown from a qualified vert air."&&
        revert_guidance.inputs.back().find("RT selects Switch")!=std::string::npos&&
        revert_guidance.inputs.back().find("RT requests Pivot / Nose Pivot")!=std::string::npos,
        "native Revert card explains exclusive landing, ground Switch and Manual Pivot trigger contexts");
    for(const auto id:{ArcadeTrick::manual,ArcadeTrick::nose_manual}){
        const auto guidance=trickpedia::native_card_guidance(*trick_definition(id),trigger_label);
        require(guidance.inputs.back().find(id==ArcadeTrick::manual?"RT requests Pivot":"RT requests Nose Pivot")!=std::string::npos,
            "native Manual card shows its contextual Pivot without relabeling it as Revert");
    }
    std::cout<<trick_registry.size()<<" canonical tricks: registry and guide checks passed; native UI/gameplay acceptance remains separate\n";
}
