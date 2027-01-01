#pragma once
// RT just after a landing that a grab let go of late hides from us.
// AC361 on the Deck: the step that landed read the air's mode and no trick, the
// next one read "no trick", and one truck carried the board for 325 ms more.
// RT 27 ms after the touchdown was refused, because reading the trick again
// counted as a new action.
static void late_grab_revert_cases() {
    using namespace dingosdk;
    namespace cp=control_program;
    for(unsigned hz:{30u,60u})for(unsigned late:{2u,14u,27u,45u})for(bool grab:{false,true})
    for(std::string_view after:{"same landing","a trick","stance","second change","riding"}) {
        const unsigned gap=1000/hz,land=1000,both=land+325;
        cp::cancel_all();fixture::rider={1,2,3,4,5};fixture::reset_frame();
        fixture::native_ready=fixture::gesture_permitted=fixture::motion_available=true;
        fixture::diagnostic_active=false;
        auto def=definition();def.capture_triggers=3;def.observe_motion=true;
        def.balance=skater_control::BalancePolicy{1200,1000,500,0xf030,0x9030,3,0};
        def.support_turn=skater_control::SupportTurnPolicy{1500,150,17};
        skater_control::State native;input::PadOutput pad{};
        const unsigned first=land-450+450%gap;
        const auto touchdown=[&](unsigned at){return at>=land && at<land+gap;};
        const auto publish=[&](unsigned at) {
            // "riding": the same unread step, but not as the one that lands.
            skater_control::Sample sample{true,at<land?201u:100u,at<land || (touchdown(at) && after!="riding")?2u:1u};
            sample.words[1]=at<land?0:at<both?0x8000:0xc000;
            if(after=="stance" && at>=land+gap)sample.words[0]|=0x20;
            const int trick=after=="a trick" && at>=land+gap?3:-1;
            const std::uintptr_t object=after=="second change" && at>=land+3*gap?7:6;
            fixture::observed=native.observe(at,{1,2,3,4,5},sample,{!(grab && touchdown(at)),trick,object},false,1.f/static_cast<float>(hz));
            if(fixture::listener)fixture::listener({fixture::rider,sample,{},fixture::observed,at,1.f/static_cast<float>(hz),false});
        };
        publish(first-2*gap);publish(first-gap);
        check(cp::configure("test",def,first-gap).empty(),"config");
        bool turned=false,unread=false;std::uint64_t sequence{};const unsigned press=land+late,until=press+430;
        for(unsigned step=first;step<land+700;step+=gap) {
            publish(step);
            for(unsigned at=step+1;at<step+gap;++at) {
                if(at!=press && (at-step)%8!=1)continue;
                pad.right_trigger=at>=press && at<press+80?255:0;
                cp::observe(0,pad,at,true);
                const auto edge=cp::press("test",17,0,false,at);
                if(!sequence && edge) {
                    unread=edge->origin.valid && !edge->origin.flip_known;
                    if(cp::support_turn("test",{17,edge->sequence,until,skater_control::RevertSide::frontside,true},at).empty())sequence=edge->sequence;
                }
                if(sequence && !turned && step>=both && at<until)
                    turned=cp::support_turn("test",{17,sequence,until,skater_control::RevertSide::frontside},at).empty();
            }
        }
        if(after=="same landing") {
            if(!turned)std::cerr<<hz<<" RT +"<<late<<" grab="<<grab<<" unread="<<unread<<'\n';
            check(turned,"RT just after a landing turns once both trucks are down, also after a late grab");
        }
        if(unread && after!="same landing")check(!turned,"only reading no trick again is the same landing");
        cp::release("test");
    }
}
