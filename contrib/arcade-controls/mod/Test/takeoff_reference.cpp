#include "Extension/ArcadeMode/arcade_vert_air.h"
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
void event(VertAirController& controller,const VertObservation& o) {
    controller.observe(o);
    const auto& n=o.native;
    std::printf("{value={native={valid=%s,owner_episode='%llu',step='%llu',sampled_at=%llu,"
        "state=%u,mode=%u,airborne=%s,rail_family=%s,airborne_episode='%llu',air_departure='%llu',"
        "airborne_started_known=%s,airborne_started_at=%llu},seconds=",
        boolean(n.valid),static_cast<unsigned long long>(n.owner_generation),
        static_cast<unsigned long long>(n.physics_step),static_cast<unsigned long long>(n.sampled_at),
        n.state,n.mode,boolean(n.airborne),boolean(n.rail_family),
        static_cast<unsigned long long>(n.airborne_episode),static_cast<unsigned long long>(n.air_departure),
        boolean(n.airborne_started_known),static_cast<unsigned long long>(n.airborne_started_at));
    number(n.physics_seconds);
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
    const char* phase="unsupported";
    switch(controller.phase()) {
    case VertPhase::idle:phase="idle";break;
    case VertPhase::rising_support:phase="rising_support";break;
    case VertPhase::native_air:phase="native_air";break;
    case VertPhase::cancelled:phase="cancelled";break;
    default:break;
    }
    std::printf("},phase='%s',eligible={",phase);
    for(const auto age:{0U,150U,151U,4000U,4001U})
        std::printf("%s,",boolean(controller.eligible(n,n.sampled_at+age)));
    std::puts("}},");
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
    std::puts("}");
}
