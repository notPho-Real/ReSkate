#include "Extension/ArcadeMode/arcade_vert_air.h"
#include <cstdio>
#include <limits>
using namespace dingosdk::arcade_mode;
namespace {
NativeInputFrame edge_origin;
const char* boolean(bool x){return x?"true":"false";}
void number(float x) {
    if(std::isnan(x))std::printf("(0/0)");
    else if(std::isinf(x))std::printf(x>0?"math.huge":"-math.huge");
    else std::printf("%.9g",static_cast<double>(x));
}
void vector(SurfaceGeometryVector v) {
    std::printf("{");for(unsigned i=0;i<3;++i){if(i)std::printf(",");number(v[i]);}std::printf("}");
}
void frame(const NativeInputFrame& n) {
    std::printf("{valid=%s,owner_episode=\"%llu\",contact_revision=\"%llu\",action_revision=\"%llu\","
        "step=\"%llu\",airborne_episode=\"%llu\",air_departure=\"%llu\",selection_revision=\"%llu\","
        "sampled_at=%llu,state=%u,mode=%u,contacts=%u,request_flags=%u,airborne=%s,rail_family=%s,flip_known=%s,flip_id=%d}",
        boolean(n.valid),static_cast<unsigned long long>(n.owner_generation),
        static_cast<unsigned long long>(n.contact_generation),static_cast<unsigned long long>(n.action_generation),
        static_cast<unsigned long long>(n.physics_step),static_cast<unsigned long long>(n.airborne_episode),
        static_cast<unsigned long long>(n.air_departure),static_cast<unsigned long long>(n.selection_generation),
        static_cast<unsigned long long>(n.sampled_at),n.state,n.mode,n.contacts,n.stance_and_push,
        boolean(n.airborne),boolean(n.rail_family),boolean(n.flip_known),n.flip_id);
}
void observation(const VertObservation& o) {
    std::printf("{native=");frame(o.native);std::printf(",position=");vector(o.position);
    std::printf(",velocity=");vector(o.velocity);std::printf(",up=");vector(o.up);
    std::printf(",contact_normal=");vector(o.contact_normal);
    std::printf(",enabled=%s,supported=%s,contested=%s,ramp_valid=%s,has_shape=%s}",
        boolean(o.enabled),boolean(o.supported),boolean(o.contested),boolean(o.native_ramp.valid),
        boolean(o.contacted_shape.world!=0));
}
void result(const VertLandingWindow& w,const NativeInputFrame& n) {
    const auto now=n.sampled_at;
    std::printf(",origin=");frame(edge_origin);
    std::printf(",expected={available=%s,ready=%s,pending=%s,support_at=%llu,deadlines={",
        boolean(w.available(n,now)),boolean(w.ready(n,now)),
        boolean(w.contact_publication_pending(InputNativeContext::from_frame(n),now)),
        static_cast<unsigned long long>(w.support_publication_at()));
    for(const auto age:{0u,99u,100u,101u,150u,151u,179u,180u,181u,249u,250u,251u,430u,431u}) {
        auto current=n;current.sampled_at=now+age;
        std::printf("%llu,",static_cast<unsigned long long>(
            w.deadline(InputNativeContext::from_frame(n),now,current,now+age)));
    }
    std::printf("},air_deadlines={");
    for(const auto age:{0u,99u,100u,101u,150u,151u,179u,180u,181u,249u,250u,251u,430u,431u}) {
        auto current=n;current.sampled_at=now+age;
        std::printf("%llu,",static_cast<unsigned long long>(w.deadline(
            InputNativeContext::from_frame(edge_origin),edge_origin.sampled_at,current,now+age)));
    }
    std::printf("}}},\n");
}
void observe(VertLandingWindow& w,const VertObservation& o) {
    if(o.native.airborne)edge_origin=o.native;
    w.observe(o);std::printf("{op=\"observe\",value=");observation(o);result(w,o.native);
}
}
int main() {
    std::puts("return {");
    for(const auto hz:{30u,60u,120u})for(const auto large:{false,true})
    for(unsigned style=0;style<4;++style)for(unsigned fault=0;fault<35;++fault) {
        const std::uint64_t base=large?9007199254740993ULL:1;
        const auto tick=1000u/hz;
        VertObservation o;o.native.valid=true;o.native.owner={1,2,3,4,5};
        o.native.owner_generation=o.native.contact_generation=o.native.action_generation=base;
        o.native.physics_step=base;o.native.airborne_episode=base;o.native.air_departure=base;
        o.native.selection_generation=base;o.native.selection_object=17;o.native.flip_known=true;o.native.flip_id=-1;
        o.native.sampled_at=1000;o.native.state=201;o.native.mode=2;o.native.airborne=true;
        o.position={0,.1f,0};o.velocity={2,-1,3};o.enabled=true;o.up={0,1,0};
        o.native_ramp.valid=true;o.contacted_shape.world=1;o.contact_normal={0,1,0};
        edge_origin=o.native;VertLandingWindow w;w.begin(o);std::printf("{events={{op=\"begin\",value=");observation(o);result(w,o.native);
        do{o.native.sampled_at+=tick;++o.native.physics_step;observe(w,o);}while(o.native.sampled_at<1200);
        VertPatch patch;patch.valid=true;patch.samples[0].point={0,0,0};patch.samples[0].query_normal={0,1,0};
        const auto approached=w.approach(o.native,patch);
        std::printf("{op=\"approach\",value=");observation(o);
        std::printf(",patch={valid=true,point={0,0,0},normal={0,1,0}},returned=%s",boolean(approached));result(w,o.native);
        if(style==1 || style==3) {
            const auto accepted=w.publication(o.native,o.native.sampled_at+tick);
            std::printf("{op=\"publication\",value=");observation(o);
            std::printf(",at=%llu,returned=%s",static_cast<unsigned long long>(o.native.sampled_at+tick),boolean(accepted));result(w,o.native);
        }
        o.native.sampled_at+=tick;++o.native.physics_step;
        o.native.airborne=false;++o.native.air_departure;o.native.state=100;o.native.mode=1;o.native.contacts=0xc000;
        o.supported=style!=1;
        if(style==2 || style==3){o.contact_normal={0,0,1};o.up={0,0,1};}
        switch(fault) {
        case 1:++o.native.owner_generation;break;
        case 2:o.native.mode=3;break;
        case 3:o.native.rail_family=true;break;
        case 4:o.native.valid=false;break;
        case 5:++o.native.airborne_episode;break;
        case 6:--o.native.air_departure;break;
        case 7:o.native.state=504;break;
        case 8:o.native.physics_step=base;break;
        case 9:o.native.sampled_at=999;break;
        case 10:o.position[0]=std::numeric_limits<float>::quiet_NaN();break;
        case 11:o.velocity[0]=std::numeric_limits<float>::infinity();break;
        case 12:o.enabled=false;break;
        case 13:o.contested=true;break;
        case 14:o.contact_normal={0,0,0};break;
        case 15:o.contact_normal={0,-1,0};break;
        case 16:o.up={0,-1,0};break;
        case 17:o.velocity={0,-1,0};break;
        case 18:o.contacted_shape.world=0;break;
        case 19:o.native.flip_known=false;break;
        case 20:o.native.flip_id=2;break;
        case 21:o.native.selection_object=18;++o.native.selection_generation;break;
        case 22:o.native.stance_and_push=0x20;break;
        case 23:o.native.contacts=0;break;
        case 24:o.native.sampled_at+=101;break;
        case 25:o.native.sampled_at+=5001;break;
        case 26:o.native.state=103;o.native.contacts=0x4000;break;
        case 27:o.native.state=101;break;
        case 28:o.native.mode=0;break;
        case 29:o.native.mode=2;break;
        case 30:o.native_ramp.valid=false;break;
        case 31:o.native.contacts=0x8000;break;
        case 32:o.native.selection_object=0;o.native.selection_generation=0;break;
        case 33:o.supported=false;break;
        case 34:o.contact_normal={0,1000000,0};break;
        default:break;
        }
        if(style==3) {
            const auto accepted=w.support_publication(o);
            std::printf("{op=\"support_publication\",value=");observation(o);
            std::printf(",returned=%s",boolean(accepted));result(w,o.native);
        }
        observe(w,o);
        o.native.sampled_at+=tick;++o.native.physics_step;o.supported=true;o.contact_normal={0,1,0};o.up={0,1,0};
        observe(w,o);
        o.native.sampled_at+=99;++o.native.physics_step;observe(w,o);
        o.native.sampled_at+=151;++o.native.physics_step;observe(w,o);
        std::puts("}},");
    }
    std::puts("}");
}
