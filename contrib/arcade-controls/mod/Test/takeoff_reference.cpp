#include "Extension/ArcadeMode/arcade_vert_trigger.h"
#include <cstdio>
#include <limits>
using namespace dingosdk::arcade_mode;
namespace {
const char* boolean(bool value){return value?"true":"false";}
void number(float value) {
    if(std::isnan(value))std::printf("(0/0)");
    else if(std::isinf(value))std::printf(value>0?"math.huge":"-math.huge");
    else std::printf("%.9g",static_cast<double>(value));
}
void vector(SurfaceGeometryVector value) {
    std::printf("{");for(unsigned i=0;i<3;++i){if(i)std::printf(",");number(value[i]);}std::printf("}");
}
std::uint64_t identity(SurfaceGeometryBody shape,const SurfaceGeometryWorldOwner& owner) {
    return shape.world && owner.value?shape.index*100ULL+shape.generation*10ULL+owner.value:0;
}
const char* phase_name(VertPhase phase) {
    constexpr const char* names[]{"idle","rising_support","native_air","requested","released","landed","cancelled","native_owned"};
    return names[static_cast<unsigned>(phase)];
}
void event(VertAirController& controller,const VertObservation& o,
        const NativeInputCorrelation* publication=nullptr,const NativeRequestSample* live=nullptr,std::uint64_t now=0,unsigned op=0) {
    bool retained=false;
    if(op==3)controller.unavailable(now,o.native.owner,o.enabled,o.contested);
    else if(publication) {
        if(op==1)retained=controller.publication_gap(*publication,*live,publication->observed.owner,now);
        else if(op==2)retained=controller.observe_landing_publication(o,*publication,*live,publication->observed.owner,now);
        else retained=controller.observe_ramp_publication(o,*publication,*live,publication->observed.owner,now);
    } else controller.observe(o);
    const auto& n=publication?publication->observed:o.native;
    if(publication)std::printf("{publication=true,op=%u,retained=%s,at=%llu,mismatches=%u,live={state=%u,mode=%u,contacts=%u,request_flags=%u},",
        op,boolean(retained),static_cast<unsigned long long>(now),publication->mismatches,
        live->state,live->crouch_mode,live->words[1]&0xc000,live->words[0]&0x60);
    else std::printf("{op=%u,at=%llu,",op,static_cast<unsigned long long>(now));
    std::printf("value={native={valid=%s,owner_episode='%llu',step='%llu',sampled_at=%llu,"
        "state=%u,mode=%u,airborne=%s,rail_family=%s,airborne_episode='%llu',air_departure='%llu',"
        "airborne_started_known=%s,airborne_started_at=%llu},seconds=",
        boolean(n.valid),static_cast<unsigned long long>(n.owner_generation),
        static_cast<unsigned long long>(n.physics_step),static_cast<unsigned long long>(n.sampled_at),
        n.state,n.mode,boolean(n.airborne),boolean(n.rail_family),
        static_cast<unsigned long long>(n.airborne_episode),static_cast<unsigned long long>(n.air_departure),
        boolean(n.airborne_started_known),static_cast<unsigned long long>(n.airborne_started_at));
    number(n.physics_seconds);
    std::printf(",extra={contact_revision='%llu',action_revision='%llu',mode_revision='%llu',"
        "flip_wait_revision='%llu',selection_revision='%llu',flip_known=%s,flip_id=%d,request_flags=%u,contacts=%u}",
        static_cast<unsigned long long>(n.contact_generation),static_cast<unsigned long long>(n.action_generation),
        static_cast<unsigned long long>(n.mode_generation),static_cast<unsigned long long>(n.flip_wait_generation),
        static_cast<unsigned long long>(n.selection_object),boolean(n.flip_known),n.flip_id,n.stance_and_push,n.contacts);
    std::printf(",enabled=%s,contested=%s,supported=%s,position=",boolean(o.enabled),boolean(o.contested),boolean(o.supported));
    vector(o.position);std::printf(",velocity=");vector(o.velocity);std::printf(",up=");vector(o.up);
    std::printf(",contact_point=");vector(o.contact_point);std::printf(",contact_normal=");vector(o.contact_normal);
    std::printf(",surface_revision='%llu'",static_cast<unsigned long long>(identity(o.contacted_shape,o.contact_owner)));
    if(o.native_ramp.valid) {
        std::printf(",native_ramp={point=");vector(o.native_ramp.point);std::printf(",normal=");vector(o.native_ramp.normal);
        std::printf(",contacts={");
        for(const auto& c:o.native_ramp.contacts)
            std::printf("{surface_revision='%llu'},",static_cast<unsigned long long>(identity(c.shape,c.owner)));
        std::printf("}}");
    }
    std::printf(",has_shape=%s,ramp_valid=%s",boolean(o.contacted_shape.world!=0),boolean(o.native_ramp.valid));
    const char* phase=phase_name(controller.phase());
    std::printf("},direction=");vector(controller.direction());
    std::printf(",gravity=");number(controller.gravity());
    std::printf(",phase='%s',eligible={",phase);
    for(const auto age:{0U,150U,151U,4000U,4001U})
        std::printf("%s,",boolean(controller.eligible(n,n.sampled_at+age)));
    std::printf("},landing={takeoff=%s,contact=%s,support_at=%llu,ready=%s,available=%s},triggers={",
        boolean(controller.landing().takeoff().valid),boolean(controller.landing().contact().valid),
        static_cast<unsigned long long>(controller.landing().support_publication_at()),
        boolean(controller.landing().ready(n,n.sampled_at)),boolean(controller.landing().available(n,n.sampled_at)));
    for(unsigned trigger=0;trigger<6;++trigger) {
        TriggerPress input;input.press.sequence=1;input.press.at=n.sampled_at;
        input.press.token={InputSource::triggers,static_cast<std::int16_t>(trigger%2),InputEdge::press};
        input.native=InputNativeContext::from_frame(n);
        input.context=n.rail_family?InputContext::rail:n.airborne?InputContext::air:
            ((n.state==100 || n.state==103) && n.mode<=1)?InputContext::ground:InputContext::unknown;
        input.owner=trigger%3==0?TriggerOwner::none:trigger%3==1?TriggerOwner::landing_revert:TriggerOwner::transfer;
        input.deadline=n.sampled_at+430;
        const auto result=qualify_vert_trigger(controller,input,input.native,n.sampled_at+(trigger>=3?151:0));
        std::printf("{owner='%s',deadline=%llu,ready=%s},",
            result.owner==TriggerOwner::landing_revert?"landing":result.owner==TriggerOwner::transfer?"transfer":"none",
            static_cast<unsigned long long>(result.deadline),boolean(result.ready));
    }
    std::printf("}},\n");
}
void ramp(VertObservation& o,SurfaceGeometryVector normal) {
    o.up=normal;o.native_ramp.valid=true;o.native_ramp.point=o.position;o.native_ramp.normal=normal;
    for(unsigned i=0;i<2;++i) {
        auto& c=o.native_ramp.contacts[i];
        c.point=o.position;c.point[2]+=i==0?-.3f:.3f;c.normal=normal;
        c.shape={9,10+i,3};c.owner.value=7+i;
    }
}
}
int main() {
    std::puts("return {");
    for(const unsigned rate:{30U,60U,120U})for(const bool large:{false,true})
    for(unsigned style=0;style<4;++style)for(unsigned fault=0;fault<18;++fault) {
        const auto base=large?9007199254740993ULL:1ULL;
        const auto tick=1000U/rate;
        VertObservation o;auto& n=o.native;
        n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=base;n.physics_step=base;
        n.sampled_at=1000;n.state=100;n.mode=1;n.contacts=0xc000;n.physics_seconds=1.f/static_cast<float>(rate);
        n.flip_known=true;n.flip_id=-1;
        o.enabled=o.supported=true;o.position={12,4.8f,-32};o.velocity={4,6.928203f,0};
        ramp(o,{-.8660254f,.5f,0});
        VertAirController controller;std::puts("{events={");event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;o.position[1]+=.2f;o.velocity={2,8,0};
        ramp(o,fault==1?SurfaceGeometryVector{-.8660254f,.5f,0}:SurfaceGeometryVector{-.9701425f,.2425356f,0});
        if(fault==2)o.velocity[1]=2;
        if(fault==3)o.position[1]-=.2f;
        if(fault==4)o.contested=true;
        if(fault==5)o.enabled=false;
        event(controller,o);
        if(style) {
            o.contacted_shape=o.native_ramp.contacts[0].shape;
            o.contact_owner=o.native_ramp.contacts[0].owner;
            o.contact_normal=o.native_ramp.normal;o.native_ramp={};
            if(style==2)++o.contacted_shape.index;
            if(style==3)o.supported=false;
            for(unsigned i=0;i<rate/5;++i) {
                ++n.physics_step;n.sampled_at+=tick;o.position[1]+=.02f;o.contact_point=o.position;
                event(controller,o);
            }
        }
        ++n.physics_step;n.sampled_at+=tick;n.state=200;n.contacts=0;n.airborne=true;
        n.airborne_episode=base;n.air_departure=base;n.airborne_started_known=true;n.airborne_started_at=n.sampled_at;
        o.supported=false;o.native_ramp={};
        switch(fault) {
        case 6:++n.owner_generation;break;
        case 7:n.airborne_started_known=false;break;
        case 8:n.airborne_started_at=999;break;
        case 9:n.sampled_at+=101;n.airborne_started_at=n.sampled_at;break;
        case 10:n.rail_family=true;break;
        case 11:n.mode=3;break;
        case 12:o.velocity[1]=2;break;
        case 13:n.valid=false;break;
        case 14:n.physics_seconds=0;break;
        case 15:o.position[0]=std::numeric_limits<float>::quiet_NaN();break;
        case 16:o.velocity[0]=std::numeric_limits<float>::infinity();break;
        case 17:n.physics_step=base;break;
        default:break;
        }
        event(controller,o);
        // Repeated publication, normal successor, episode replacement and landing.
        event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;++n.airborne_episode;event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;n.airborne=false;n.state=100;n.mode=1;n.contacts=0xc000;
        o.supported=true;ramp(o,{0,1,0});event(controller,o);
        std::puts("}},");
    }
    // Recorded ramp-contact churn: preserve fresh independent support while
    // original and live wheel masks differ. All other ownership stays exact.
    for(unsigned rate:{30U,60U,120U})for(bool large:{false,true})
    for(unsigned skip:{1U,2U,3U})for(unsigned fault=0;fault<=24;++fault) {
        const auto base=large?9007199254740993ULL:1ULL;
        const auto tick=(1000U+rate-1)/rate;
        VertObservation o;auto& n=o.native;
        n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=base;n.physics_step=base;
        n.contact_generation=n.action_generation=n.mode_generation=n.flip_wait_generation=base;
        n.selection_object=99;n.flip_known=true;n.flip_id=-1;
        n.sampled_at=1000;n.state=100;n.mode=1;n.contacts=0xc000;n.physics_seconds=1.f/static_cast<float>(rate);
        o.enabled=o.supported=true;o.position={12,4.8f,-32};o.velocity={4,6.928203f,0};
        ramp(o,{-.8660254f,.5f,0});
        VertAirController controller;std::puts("{events={");event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;o.position[1]+=.2f;o.velocity={2,8,0};
        ramp(o,{-.9701425f,.2425356f,0});event(controller,o);
        for(unsigned i=0;i<4;++i) {
            n.physics_step+=skip;n.sampled_at+=tick*skip;
            if(i){n.contacts=n.contacts==0xc000?0x8000:0xc000;++n.contact_generation;}
            o.position[1]+=.07f;ramp(o,{-.9701425f,.2425356f,0});
            auto physical=o;auto correlation=NativeInputCorrelation{n,NativeInputCorrelation::contacts_changed};
            auto& bad=correlation.observed;
            NativeRequestSample live{true,n.state,n.mode,{}};live.words[1]=n.contacts==0xc000?0x8000:0xc000;
            auto now=n.sampled_at+1;
            if(i==0)switch(fault) {
            case 1:++bad.owner_generation;break;
            case 2:++bad.airborne_episode;break;
            case 3:++bad.air_departure;break;
            case 4:++bad.selection_object;break;
            case 5:bad.flip_id=3;break;
            case 6:live.words[0]=0x20;break;
            case 7:live.words[1]=0;break;
            case 8:bad.contacts=0;break;
            case 9:live.state=201;break;
            case 10:live.crouch_mode=2;break;
            case 11:bad.physics_seconds*=2;break;
            case 12:bad.physics_step+=100;break;
            case 13:now=n.sampled_at+101;break;
            case 14:physical.supported=false;break;
            case 15:physical.native_ramp.valid=false;break;
            case 16:physical.contested=true;break;
            case 17:physical.enabled=false;break;
            case 18:physical.native_ramp.contacts[1].owner.value++;break;
            case 19:physical.native_ramp.contacts[1].shape.generation++;break;
            case 20:physical.velocity[1]=-3;break;
            case 21:physical.up={0,-1,0};break;
            case 22:physical.position[0]+=4;break;
            case 23:++bad.action_generation;break;
            case 24:bad.contact_generation=0;break;
            default:break;
            }
            event(controller,physical,&correlation,&live,now);
        }
        ++n.physics_step;n.sampled_at+=tick;n.state=200;n.contacts=0;n.airborne=true;
        n.airborne_episode=base;n.air_departure=base;n.airborne_started_known=true;n.airborne_started_at=n.sampled_at;
        o.supported=false;o.native_ramp={};event(controller,o);std::puts("}},");
    }
    // P29/P43 original publication patterns, through supported confirmation.
    for(unsigned rate:{30U,60U,120U})for(bool large:{false,true})
    for(unsigned style=0;style<3;++style)for(unsigned fault=0;fault<=27;++fault) {
        const auto base=large?9007199254740993ULL:1ULL;
        const auto tick=(1000U+rate-1)/rate;
        VertObservation o;auto& n=o.native;
        n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=base;n.physics_step=base;
        n.contact_generation=n.action_generation=n.mode_generation=n.flip_wait_generation=base;
        n.selection_object=99;n.flip_known=true;n.flip_id=-1;
        n.sampled_at=1000;n.state=100;n.mode=1;n.contacts=0xc000;n.physics_seconds=1.f/static_cast<float>(rate);
        o.enabled=o.supported=true;o.position={12,4.8f,-32};o.velocity={4,6.928203f,0};
        ramp(o,{-.8660254f,.5f,0});
        VertAirController controller;std::puts("{events={");event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;o.position[1]+=.2f;o.velocity={2,8,0};
        ramp(o,{-.9701425f,.2425356f,0});event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;n.state=201;n.mode=2;n.contacts=0;n.airborne=true;
        n.airborne_episode=base;n.air_departure=base;n.airborne_started_known=true;n.airborne_started_at=n.sampled_at;
        o.supported=false;o.native_ramp={};event(controller,o);
        for(unsigned i=0;i<rate/5+1;++i){++n.physics_step;n.sampled_at+=tick;o.velocity={0,-8.59f,.602f};event(controller,o);}
        const auto air=n;const auto start=n.sampled_at;
        NativeRequestSample live{true,100,1,{}};live.words[1]=0x4000;
        if(style) {
            auto original=air;++original.physics_step;original.sampled_at=start+24;
            NativeInputCorrelation gap{original,NativeInputCorrelation::state_changed|NativeInputCorrelation::mode_changed|NativeInputCorrelation::contacts_changed};
            event(controller,o,&gap,&live,start+61,1);event(controller,o,nullptr,nullptr,start+61,3);
        } else event(controller,o,nullptr,nullptr,start+59,3);
        auto ground=o;auto& g=ground.native;
        g.physics_step+=style?2:rate==30?2:3;g.sampled_at=start+(style?71:92);
        g.airborne=false;g.state=100;g.mode=1;g.contacts=0xc000;
        ++g.air_departure;++g.action_generation;++g.mode_generation;++g.flip_wait_generation;g.contact_generation+=2;
        ground.supported=true;ground.contact_normal={0,.24298023f,.9700312f};
        ramp(ground,ground.contact_normal);ground.contacted_shape=ground.native_ramp.contacts[0].shape;
        auto candidate=ground;auto& bad=candidate.native;auto now=start+(style?83:109);
        switch(fault) {
        case 1:candidate.supported=false;break;
        case 2:candidate.native_ramp={};break;
        case 3:++bad.owner_generation;break;
        case 4:++bad.airborne_episode;break;
        case 5:++bad.selection_object;break;
        case 6:bad.stance_and_push=0x20;break;
        case 7:bad.flip_id=2;break;
        case 8:candidate.contested=true;break;
        case 9:candidate.enabled=false;break;
        case 10:candidate.contact_normal={0,-1,0};break;
        case 11:candidate.velocity={0,0,0};break;
        case 12:++bad.action_generation;break;
        case 13:++bad.mode_generation;break;
        case 14:--bad.flip_wait_generation;break;
        case 15:bad.sampled_at=start+101;break;
        case 16:bad.physics_step=air.physics_step+rate/10+1;break;
        case 17:bad.physics_seconds*=2;break;
        case 18:bad.selection_object=0;break;
        case 19:bad.airborne=true;break;
        case 20:live.state=101;break;
        case 21:live.words[1]=0;break;
        case 22:live.words[0]=0x20;break;
        case 23:now=bad.sampled_at+101;break;
        case 24:bad.contact_generation=air.contact_generation;break;
        case 25:bad.contact_generation=air.contact_generation+4;break;
        case 26:bad.air_departure=air.air_departure;break;
        case 27:bad.sampled_at=start+58;break;
        default:break;
        }
        if(style==2){event(controller,o,nullptr,nullptr,now,3);event(controller,candidate);}
        else {
            NativeInputCorrelation churn{bad,NativeInputCorrelation::contacts_changed};
            event(controller,candidate,&churn,&live,now,2);
        }
        event(controller,o,nullptr,nullptr,now,3);
        ++g.physics_step;g.sampled_at=start+114;g.contacts=0x4000;++g.contact_generation;event(controller,ground);
        ++g.physics_step;g.sampled_at+=tick;g.contacts=0xc000;++g.contact_generation;event(controller,ground);
        std::puts("}},");
    }
    // Confirm the recorded grounded -> original200/live201 -> idle AIR
    // chain. The original100ms start never moves with later live observations.
    for(unsigned rate:{30U,60U,120U})for(bool large:{false,true})for(unsigned stance:{0U,0x20U})
    for(unsigned style=0;style<3;++style)for(unsigned fault=0;fault<22;++fault) {
        const auto base=large?9007199254740993ULL:1ULL;
        const auto tick=1000U/rate;
        VertObservation o;auto& n=o.native;
        n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=base;n.physics_step=base;
        n.contact_generation=n.action_generation=n.mode_generation=n.flip_wait_generation=base;
        n.airborne_episode=n.air_departure=base;n.stance_and_push=stance|0x40;
        n.selection_object=99;n.flip_known=true;n.flip_id=-1;
        n.sampled_at=1000;n.state=100;n.mode=1;n.contacts=0xc000;n.physics_seconds=1.f/static_cast<float>(rate);
        o.enabled=o.supported=true;o.position={12,4.8f,-32};o.velocity={4,6.928203f,0};
        ramp(o,{-.8660254f,.5f,0});
        VertAirController controller;std::puts("{events={");event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;o.position[1]+=.2f;o.velocity={2,8,0};
        ramp(o,{-.9701425f,.2425356f,0});event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;n.contacts=0x4000;
        NativeRequestSample live{true,200,1,{}};live.words[0]=stance|0x40;
        NativeInputCorrelation gap{n,NativeInputCorrelation::state_changed|NativeInputCorrelation::contacts_changed};
        if(fault!=1){event(controller,o,&gap,&live,n.sampled_at+1,1);event(controller,o,nullptr,nullptr,n.sampled_at+1,3);}
        ++n.physics_step;n.sampled_at+=tick;n.state=200;n.contacts=0;n.airborne=true;++n.airborne_episode;
        n.airborne_started_known=true;n.airborne_started_at=n.sampled_at;
        live.state=style?201:200;live.words[0]=stance;
        auto original=n;auto body=live;auto now=n.sampled_at+1;
        switch(fault) {
        case 2:++original.owner_generation;break;
        case 3:++original.selection_object;break;
        case 4:++original.airborne_episode;break;
        case 5:++original.air_departure;break;
        case 6:original.airborne_started_at-=tick;break;
        case 7:original.flip_id=3;break;
        case 8:original.contacts=0x4000;break;
        case 9:--original.physics_step;break;
        case 10:original.sampled_at-=tick;break;
        case 11:now=original.sampled_at+101;break;
        case 12:original.stance_and_push=stance;break;
        case 13:original.physics_seconds*=2;break;
        case 14:body.words[0]^=0x20;break;
        case 15:body.words[1]=0x4000;break;
        case 16:original.rail_family=true;break;
        case 17:original.airborne_started_known=false;break;
        case 18:original.valid=false;break;
        default:break;
        }
        gap={original,NativeInputCorrelation::stance_changed|(style?NativeInputCorrelation::state_changed:0U)};
        event(controller,o,&gap,&body,now,1);
        event(controller,o,nullptr,nullptr,now,3);
        // Replay of the same exact publication cannot advance or replace it.
        event(controller,o,&gap,&body,now+1,1);
        if(style==0) {
            ++n.physics_step;n.sampled_at+=tick;n.stance_and_push=stance;live.state=201;
            gap={n,NativeInputCorrelation::state_changed};event(controller,o,&gap,&live,n.sampled_at+1,1);
            event(controller,o,nullptr,nullptr,n.sampled_at+1,3);
        }
        if(style!=2) {
            ++n.physics_step;n.sampled_at+=tick;n.state=201;n.stance_and_push=stance;live.state=201;live.crouch_mode=2;
            gap={n,NativeInputCorrelation::mode_changed};event(controller,o,&gap,&live,n.sampled_at+1,1);
            event(controller,o,nullptr,nullptr,n.sampled_at+1,3);
        } else {
            ++n.physics_step;n.sampled_at+=tick;++n.action_generation;++n.mode_generation;n.contact_generation+=2;
        }
        ++n.physics_step;n.sampled_at+=tick;n.state=201;n.mode=2;n.stance_and_push=stance;
        if(fault==19)n.stance_and_push|=0x40;
        if(fault==20)++n.selection_object;
        if(fault==21)++n.air_departure;
        o.supported=false;o.native_ramp={};event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;event(controller,o);
        std::puts("}},");
    }

    // Consecutive original AIR samples establish gravity; gaps and native
    // horizontal impulses invalidate that estimate without inventing steps.
    for(unsigned rate:{30U,60U,120U}) {
        VertObservation o;auto& n=o.native;
        n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=1;n.physics_step=1;
        n.sampled_at=1000;n.state=100;n.mode=1;n.contacts=0xc000;n.physics_seconds=1.f/static_cast<float>(rate);
        n.flip_known=true;n.flip_id=-1;n.selection_object=99;
        o.enabled=o.supported=true;o.position={12,4.8f,-32};o.velocity={4,6.928203f,0};
        ramp(o,{-.8660254f,.5f,0});VertAirController controller;
        std::puts("{events={");event(controller,o);
        ++n.physics_step;n.sampled_at+=1000/rate;o.position[1]+=.2f;o.velocity={2,8,0};
        ramp(o,{-.9701425f,.2425356f,0});event(controller,o);
        ++n.physics_step;n.sampled_at+=1000/rate;n.state=200;n.contacts=0;n.airborne=true;
        n.airborne_episode=n.air_departure=1;n.airborne_started_known=true;n.airborne_started_at=n.sampled_at;
        o.supported=false;o.native_ramp={};event(controller,o);
        for(unsigned step=0;step<40;++step) {
            ++n.physics_step;n.sampled_at+=1000/rate;n.state=201;n.mode=2;
            const float gravity=step<20?9.81f:14.f;
            o.position=vert_math::position(o.position,o.velocity,gravity,n.physics_seconds);
            o.velocity[1]-=gravity*n.physics_seconds;
            if(step==10)o.velocity[0]+=.2f;
            if(step==15){++n.physics_step;n.sampled_at+=1000/rate;}
            event(controller,o);
        }
        std::puts("}},");
    }


    // Compare the complete original-edge lease and query/commit boundary.
    // These are policy calls, not simulated proof of native execution.
    for(unsigned rate:{30U,60U,120U}) for(unsigned fault=0;fault<32;++fault) {
        VertObservation o;auto& n=o.native;
        n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=9007199254740993ULL;n.physics_step=1;
        n.sampled_at=1000;n.state=100;n.mode=1;n.contacts=0xc000;n.physics_seconds=1.f/static_cast<float>(rate);
        n.flip_known=true;n.flip_id=-1;n.selection_object=99;
        o.enabled=o.supported=true;o.position={12,4.8f,-32};o.velocity={4,6.928203f,0};
        ramp(o,{-.8660254f,.5f,0});VertAirController controller;
        std::puts("{events={");event(controller,o);
        const unsigned tick=1000/rate;
        ++n.physics_step;n.sampled_at+=tick;o.position[1]+=.2f;o.velocity={2,8,0};
        ramp(o,{-.9701425f,.2425356f,0});event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;n.state=200;n.contacts=0;n.airborne=true;
        n.airborne_episode=n.air_departure=1;n.airborne_started_known=true;n.airborne_started_at=n.sampled_at;
        o.supported=false;o.native_ramp={};event(controller,o);
        ++n.physics_step;n.sampled_at+=tick;n.state=201;n.mode=2;event(controller,o);
        auto now=n.sampled_at;
        const auto edge=fault==1?now+1:fault==2?now-151:now;
        const std::uint64_t sequence=fault==3?0:9007199254740995ULL;
        SurfaceGeometryVector intent=fault==4?SurfaceGeometryVector{-1,0,0}:SurfaceGeometryVector{1,0,1};
        const bool requested=controller.request(n,now,edge,sequence,intent);
        std::printf("{flight_op='request',now=%llu,edge=%llu,sequence='%llu',intent=",
            static_cast<unsigned long long>(now),static_cast<unsigned long long>(edge),static_cast<unsigned long long>(sequence));
        vector(intent);std::printf(",accepted=%s,phase='%s'},\n",boolean(requested),phase_name(controller.phase()));
        if(requested) {
            const bool duplicate=controller.request(n,now,edge,sequence,intent);
            std::printf("{flight_op='request',now=%llu,edge=%llu,sequence='%llu',intent=",
                static_cast<unsigned long long>(now),static_cast<unsigned long long>(edge),static_cast<unsigned long long>(sequence));
            vector(intent);std::printf(",accepted=%s,phase='%s'},\n",boolean(duplicate),phase_name(controller.phase()));
        }
        if(fault==5)controller.unavailable(now,n.owner,true,false);
        if(fault==5)std::printf("{flight_op='unavailable',now=%llu,phase='%s'},\n",
            static_cast<unsigned long long>(now),phase_name(controller.phase()));
        auto plan=vert_level_out(o,controller.direction());plan.clear=fault!=6;
        const float gravity=fault==7?-1.f:fault==8?61.f:fault==9?std::numeric_limits<float>::quiet_NaN():9.81f;
        auto query=o;
        if(fault==10)query.native.flip_id=1;
        if(fault==11)query.native.flip_known=false;
        if(fault==12)query.velocity[0]=std::numeric_limits<float>::infinity();
        const bool staged=controller.stage(plan,query,now,gravity);
        std::printf("{flight_op='stage',now=%llu,clear=%s,gravity=",static_cast<unsigned long long>(now),boolean(plan.clear));
        number(gravity);std::printf(",flip_known=%s,flip_id=%d,velocity=",boolean(query.native.flip_known),query.native.flip_id);
        vector(query.velocity);std::printf(",accepted=%s,phase='%s'},\n",boolean(staged),phase_name(controller.phase()));
        const unsigned steps=fault==13?7U:1U;
        for(unsigned step=0;step<steps;++step) {
            ++n.physics_step;n.sampled_at+=tick;
            o.position=vert_math::position(o.position,o.velocity,9.81f,n.physics_seconds);
            o.velocity[1]-=9.81f*n.physics_seconds;
            if(fault==14)o.velocity[0]+=.4f;
            if(fault==15)o.position[0]+=.3f;
            if(fault==16)n.physics_seconds+=.00002f;
            if(fault==17)n.flip_id=1;
            if(fault==18)n.flip_known=false;
            if(fault==19)++n.owner_generation;
            event(controller,o);
        }
        now=n.sampled_at+(fault==20?151U:fault==21?51U:0U);
        const char* reason=nullptr;
        auto result=controller.consume(n,now,o.velocity,&reason);
        std::printf("{flight_op='consume',now=%llu,accepted=%s,reason='%s',phase='%s',velocity=",
            static_cast<unsigned long long>(now),boolean(static_cast<bool>(result)),reason,phase_name(controller.phase()));
        vector(result.velocity);std::printf(",normal=");vector(result.normal);std::puts("},");
        if(result) {
            auto submit=n;
            if(fault==22)++submit.action_generation;
            if(fault==23)++submit.contact_generation;
            if(fault==24)++submit.mode_generation;
            if(fault==25)++submit.selection_object;
            if(fault==26)submit.stance_and_push^=0x20;
            if(fault==27)submit.state=200;
            if(fault==28)result.velocity[0]+=.01f;
            if(fault==29)result.clear=false;
            if(fault==30)now+=51;
            if(fault==31)controller.unavailable(now,submit.owner,true,false);
            if(fault==31)std::printf("{flight_op='unavailable',now=%llu,phase='%s'},\n",
                static_cast<unsigned long long>(now),phase_name(controller.phase()));
            const bool committed=controller.submitted_native_level_out(submit,now,result);
            std::printf("{flight_op='submit',now=%llu,fault=%u,accepted=%s,phase='%s'},\n",
                static_cast<unsigned long long>(now),fault,boolean(committed),phase_name(controller.phase()));
            // Only the fixture applies the hypothetical transaction's velocity.
            // Native-owned articulation is not subjected to a Lua ballistic writer.
            o.velocity=result.velocity;
            ++n.physics_step;n.sampled_at+=tick;
            o.position=vert_math::position(o.position,o.velocity,9.81f,n.physics_seconds);
            o.velocity[1]-=9.81f*n.physics_seconds;event(controller,o);
            n.airborne=false;++n.air_departure;n.state=100;n.mode=1;n.contacts=0xc000;
            ++n.physics_step;n.sampled_at+=tick;o.supported=true;o.velocity={2,0,0};event(controller,o);
        }
        std::puts("}},");
    }

    // Port the existing Level Out proposal without granting native admission.
    const auto proposal=[](SurfaceGeometryVector velocity,SurfaceGeometryVector direction) {
        VertObservation observation;observation.velocity=velocity;
        const auto plan=vert_level_out(observation,direction);
        std::printf("{kind='level_out',velocity=");vector(velocity);
        std::printf(",direction=");vector(direction);
        std::printf(",admitted=%s,expected=",boolean(plan.action==VertAction::level_out));vector(plan.velocity);
        std::printf(",selected=");vector(plan.direction);
        std::printf(",clear=%s},\n",boolean(plan.clear));
    };
    for(float yaw:{0.f,.8f,2.4f,3.14159265f})
    for(float horizontal_speed:{0.f,.01f,2.f,12.f,49.f})
    for(float vertical_speed:{-8.f,-1.f,-.01f,0.f,.01f,1.f,8.f})
    for(float relative:{0.f,.6f,1.8f,3.14159265f}) {
        const SurfaceGeometryVector velocity{horizontal_speed*std::cos(yaw),vertical_speed,horizontal_speed*std::sin(yaw)};
        proposal(velocity,{std::cos(yaw+relative),0,std::sin(yaw+relative)});
    }
    for(float speed:{49.999f,50.f,50.001f})proposal({speed,0,0},{1,0,0});
    for(float size:{.000009f,.00001f,.000011f,1.f,100000.f})
        proposal({1,8,0},{size,0,0});
    for(float bad:{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),
                   -std::numeric_limits<float>::infinity(),100001.f}) {
        for(unsigned lane=0;lane<3;++lane) {
            SurfaceGeometryVector velocity{1,3,2};velocity[lane]=bad;proposal(velocity,{1,0,0});
            SurfaceGeometryVector direction{1,0,0};direction[lane]=bad;proposal({1,3,2},direction);
        }
    }
    proposal({1,8,0},{0,1,0});proposal({0,0,0},{1,0,0});

    for(float seconds:{1.f/30,1.f/60,1.f/120,0.f,.1f,.10001f,-.01f,
                       std::numeric_limits<float>::quiet_NaN()})
    for(SurfaceGeometryVector normal:{SurfaceGeometryVector{.8f,.6f,0},{0,1,0},{0,-1,0},{0,0,0},{0,.6f,.8f}})
    for(float yaw:{0.f,.8f,2.4f}) {
        std::array<float,16> target{std::cos(yaw),0,-std::sin(yaw),0,0,1,0,0,
            std::sin(yaw),0,std::cos(yaw),0,15,4,-32,1};
        auto expected=target;const bool admitted=vert_align_target(expected,normal,seconds);
        const auto matrix=[](const auto& values) {
            std::printf("{");for(unsigned i=0;i<16;++i){if(i)std::printf(",");number(values[i]);}std::printf("}");
        };
        std::printf("{kind='alignment',seconds=");number(seconds);
        std::printf(",normal=");vector(normal);std::printf(",target=");matrix(target);
        std::printf(",admitted=%s,expected=",boolean(admitted));matrix(expected);std::puts("},");
    }
    std::puts("}");
}
