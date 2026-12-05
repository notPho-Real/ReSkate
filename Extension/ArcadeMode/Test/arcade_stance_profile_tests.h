#include "native_animation_root_frame_fixture.h"
#pragma once
#include "Extension/ArcadeMode/arcade_stance_profile.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
namespace dingosdk::arcade_mode::stance_profile_test {
inline unsigned run() {
    unsigned checks{};
    const auto check=[&](bool result,const char* why){++checks;if(!result){std::fprintf(stderr,"FAIL stance profile: %s\n",why);std::exit(1);}};
    constexpr std::uintptr_t view=0x80000;
    for(bool goofy:{false,true})for(bool relative:{false,true})for(bool mirrored:{false,true})for(bool backwards:{false,true}) {
        const RidingStance source{goofy?PreferredRidingStance::goofy:PreferredRidingStance::regular,
            relative?RelativeRidingStance::switch_stance:RelativeRidingStance::natural};
        StanceProperties properties{NativeBoolObservation{goofy,view},NativeBoolObservation{mirrored,view},
            NativeBoolObservation{backwards,view},NativeBoolObservation{false,view},NativeBoolObservation{relative,view}};
        const auto profile=StancePoseProfile::capture(properties,view,source.leading());
        check(profile && profile->source==source && profile->target==source.opposite(),
              "physical lead and native relative value jointly identify both preferred stances");
        check(profile->source_mirrored==mirrored && profile->board_backwards==backwards,
              "observed animation conventions are not inferred from the stance label");
        check(!profile->clip_parent_conversion(),"a stance classification does not imply an animation root frame");
        for(bool positive:{false,true}) {
            auto frame=fixture_animation_root_frame(positive);
            const auto pair=fixture_animation_root_rotations(positive);
            const auto framed=StancePoseProfile::capture(properties,view,source.leading(),frame,pair);
            check(framed && framed->clip_parent_conversion()==(positive==framed->clip_mirrored()),
                  "owned animation rotation chooses conversion independently of stance labels");
            frame.local_x={1,0,0};frame.local_y={0,1,0};frame.local_z={0,0,1};
            const auto different=StancePoseProfile::capture(properties,view,source.leading(),frame,pair);
            check(different && different->clip_parent_conversion()==framed->clip_parent_conversion(),
                  "identity physics input does not replace the separately owned animation quarter-turn");
            check(!StancePoseProfile::capture(properties,view,source.leading(),frame)->clip_parent_conversion(),
                  "missing animation source cannot fall back to physics input");
            for(unsigned fault=0;fault<12;++fault) {
                auto bad=pair;
                if(fault==0)bad.current.value={0,0,0,1};
                if(fault==1)bad.defaults.value={0,0,0,1};
                if(fault==2)bad.current.value[0]=std::numeric_limits<float>::quiet_NaN();
                if(fault==3)bad.current.channel+=3;
                if(fault==4)bad.defaults.channel+=3;
                if(fault==5)bad.current.activity=0;
                if(fault==6)bad.defaults.activity=0xff;
                if(fault==7)bad.current.pose=bad.defaults.pose;
                if(fault==8)bad.definition=0;
                if(fault==9)bad.layout=0;
                if(fault==10)bad.defaults.offset+=16;
                if(fault==11)bad.current.value[3]=2;
                const auto invalid=StancePoseProfile::capture(properties,view,source.leading(),frame,bad);
                check(invalid && !invalid->clip_parent_conversion(),"missing or unsupported animation frame remains unavailable");
            }
            auto negated=pair;
            for(auto& value:negated.current.value)value=-value;
            for(auto& value:negated.defaults.value)value=-value;
            check(StancePoseProfile::capture(properties,view,source.leading(),frame,negated)->clip_parent_conversion()==
                  framed->clip_parent_conversion(),"quaternion sign does not change a coordinate frame");
            auto reversed_default=pair;reversed_default.defaults.value[1]*=-1;
            check(StancePoseProfile::capture(properties,view,source.leading(),frame,reversed_default)->clip_parent_conversion()==
                  !*framed->clip_parent_conversion(),"runtime default polarity participates in conversion");
        }
        check(profile->matches(properties,false) && !profile->matches(properties,true),"source is not a completed destination");
        check(profile->clip_mirrored()==(source.leading()==RidingFoot::right),"authored candidate polarity follows the physical destination");
        check(!StancePoseProfile::capture(properties,view,RidingFoot::unknown) &&
              !StancePoseProfile::capture(properties,view,source.opposite().leading()),
              "unknown or disagreeing physical foot configuration refuses classification");
        auto destination=properties;destination[1]->value=!mirrored;destination[2]->value=!backwards;
        check(profile->matches(destination,true,false) && !profile->matches(destination,true),
              "paired animation publication alone cannot supply persistent relative stance");
        destination[4]->value=!relative;
        check(profile->matches(destination,true),"destination requires actual relative publication");
#if defined(DINGOSDK_DEV_TOOLS)
        auto actual=destination;actual[3]->value=true;
        const auto observed=StanceObservedInverseSource::capture(*profile,actual,source.opposite().leading(),
            fixture_animation_root_frame(goofy),fixture_animation_root_rotations(goofy));
        check(observed && observed->valid() && observed->riding_fakie &&
              observed->profile.source==profile->target && observed->profile.target==profile->source,
              "DEV inverse names its actual derived source and immutable original destination");
        check(!profile->matches(actual,true) && !StancePoseProfile::capture(actual,view,source.opposite().leading()),
              "DEV source does not relax ordinary production matching or admission");
        for(unsigned index=0;index<actual.size();++index) {
            auto bad=actual;bad[index].reset();
            check(!StanceObservedInverseSource::capture(*profile,bad,source.opposite().leading(),
                fixture_animation_root_frame(goofy),fixture_animation_root_rotations(goofy)),
                "observed inverse still needs every occupied local property");
            bad=actual;bad[index]->view+=8;
            check(!profile->diagnostic_owned(bad,true),"derived observation cannot borrow a foreign source");
            if(index!=3) {
                bad=actual;bad[index]->value=!bad[index]->value;
                check(!profile->diagnostic_owned(bad,true),"owned preferred pair and relative properties stay exact");
            }
        }
#endif
        const auto reverse=StancePoseProfile::capture(destination,view,source.opposite().leading());
        check(reverse && reverse->target==source && reverse->target_mirrored()==mirrored &&
              reverse->matches(properties,true),"a subsequent original request reverses the same conventions");
        for(unsigned index=0;index<properties.size();++index) {
            auto bad=properties;bad[index].reset();
            check(!StancePoseProfile::capture(bad,view,source.leading()),"absent occupied source is unavailable");
            bad=properties;bad[index]->view+=8;
            check(!StancePoseProfile::capture(bad,view,source.leading()),"foreign inherited values cannot acquire local stance ownership");
            auto changed=destination;changed[index]->value=!changed[index]->value;
            check(!profile->matches(changed,true),"every changed destination invariant refuses completion");
        }
        auto fakie=properties;fakie[3]->value=true;
        check(!StancePoseProfile::capture(fakie,view,source.leading()),"fakie recovery cannot enter ordinary forward toggle");
        check(!StancePoseProfile::capture(properties,0,source.leading()),"missing local view refuses classification");
    }
    return checks;
}
}
