#include "Extension/ArcadeMode/arcade_wallplant.h"
#include <cstdio>
#include <limits>
using namespace dingosdk::arcade_mode;
namespace {
const char* boolean(bool x){return x?"true":"false";}
void number(float x) {
    if(std::isnan(x))std::printf("(0/0)");
    else if(std::isinf(x))std::printf(x>0?"math.huge":"-math.huge");
    else std::printf("%.9g",static_cast<double>(x));
}
void vector(SurfaceGeometryVector v) {
    std::printf("{");for(unsigned i=0;i<3;++i){if(i)std::printf(",");number(v[i]);}std::printf("}");
}
void identity(const char* name,std::uint64_t value) {
    std::printf("%s=\"%llu\",",name,static_cast<unsigned long long>(value));
}
void native(const NativeInputFrame& n) {
    std::printf("{required=true,valid=%s,",boolean(n.valid));
    identity("owner_episode",n.owner_generation);identity("contact_revision",n.contact_generation);
    identity("action_revision",n.action_generation);identity("step",n.physics_step);
    identity("airborne_episode",n.airborne_episode);identity("air_departure",n.air_departure);
    std::printf("sampled_at=%llu,airborne=%s,rail_family=%s,airborne_started_known=%s,airborne_started_at=%llu}",
        static_cast<unsigned long long>(n.sampled_at),boolean(n.airborne),boolean(n.rail_family),
        boolean(n.airborne_started_known),static_cast<unsigned long long>(n.airborne_started_at));
}
struct Fixture {
    WallplantPolicy policy;
    WallplantFrame frame{};
    WallplantContact contact{};
    WallplantPress press{};
    bool contact_current{true},geometry_current{true};
    Fixture(std::uint64_t base,float angle,float translation) {
        auto& n=frame.native;
        n.valid=true;n.owner={1,2,3,4,5};n.owner_generation=base;
        n.contact_generation=2;n.action_generation=3;n.physics_step=base;
        n.sampled_at=1000;n.airborne=true;n.airborne_episode=base;n.state=201;n.mode=2;
        n.airborne_started_known=true;n.airborne_started_at=800;
        frame.now=1000;frame.ground_clearance=2;
        frame.enabled=frame.focused=frame.controller_owned=frame.takeoff_observed=frame.clearance_known=true;
        frame.geometry.owner={1,2,3,4,5};frame.geometry.client_context=6;frame.geometry.world=7;
        frame.geometry.world_generation=1;frame.geometry.self_entity=2;frame.geometry.self_generation=1;
        frame.geometry.phase=SurfaceGeometryPhase::client;
        const auto c=std::cos(angle),s=std::sin(angle);
        frame.velocity={-12*c-5*s,-2,-12*s+5*c};
        contact.normal={c,0,s};contact.point={translation,2,translation};
        contact.body={7,10,1};contact.identity=base;contact.collision=contact.static_world=true;
        press.sequence=base;press.fresh_a=true;sync();
    }
    void sync() {
        auto& n=frame.native;auto& g=frame.geometry.native;
        g.required=g.valid=true;g.generations={n.owner_generation,n.contact_generation,n.action_generation};
        g.physics_step=n.physics_step;g.sampled_at=n.sampled_at;g.airborne=n.airborne;
        g.airborne_episode=n.airborne_episode;g.air_departure=n.air_departure;
        contact.native=n;contact.geometry=frame.geometry;contact.sampled_at=frame.now;
        contact.approach_velocity=frame.velocity;press.native=g;press.pressed_at=frame.now;
    }
    void advance(std::uint64_t ms) {
        frame.now+=ms;frame.native.sampled_at=frame.now;++frame.native.physics_step;sync();
    }
    void emit(bool collision=false,bool cancel=false) {
        if(cancel)policy.cancel();
        NativeRequestSample live{};live.valid=true;live.state=201;live.crouch_mode=2;
        WallplantCollisionResponseProof proof{{frame.native,live,false},live,
            press.sequence,contact.identity,7,contact.sampled_at};
        WallplantPolicyDecision diagnostic;
        const auto command=policy.step(frame,contact,press,nullptr,&diagnostic,collision?&proof:nullptr);
        std::printf("{cancel=%s,frame={now=%llu,native=",boolean(cancel),static_cast<unsigned long long>(frame.now));
        native(frame.native);
        std::printf(",enabled=%s,focused=%s,controller_owned=%s,competing_owner=%s,"
            "takeoff_observed=%s,clearance_known=%s,separated=%s,geometry_current=%s,ground_clearance=",
            boolean(frame.enabled),boolean(frame.focused),boolean(frame.controller_owned),boolean(frame.competing_owner),
            boolean(frame.takeoff_observed),boolean(frame.clearance_known),boolean(frame.separated),boolean(geometry_current));
        number(frame.ground_clearance);std::printf(",velocity=");vector(frame.velocity);
        std::printf("},contact={current=%s,",boolean(contact_current));identity("identity",contact.identity);
        std::printf("sampled_at=%llu,normal=",static_cast<unsigned long long>(contact.sampled_at));vector(contact.normal);
        std::printf(",approach_velocity=");vector(contact.approach_velocity);
        std::printf(",collision_response=%s,reconstructed=false},press={fresh_a=%s,",
            boolean(collision),boolean(press.fresh_a));identity("sequence",press.sequence);
        auto origin=frame.native;origin.valid=press.native.valid;origin.owner_generation=press.native.generations.owner;
        origin.contact_generation=press.native.generations.contact;origin.action_generation=press.native.generations.action;
        origin.physics_step=press.native.physics_step;origin.sampled_at=press.native.sampled_at;
        origin.airborne=press.native.airborne;origin.rail_family=press.native.rail_family;
        origin.airborne_episode=press.native.airborne_episode;origin.air_departure=press.native.air_departure;
        std::printf("pressed_at=%llu,native=",static_cast<unsigned long long>(press.pressed_at));native(origin);
        std::printf("},reason=\"%s\",ready=%s",diagnostic.reason,boolean(bool(command)));
        if(command) {
            std::printf(",hold_ms=%llu",static_cast<unsigned long long>(command.hold_duration_ms));
            std::printf(",after=");vector(command.after);std::printf(",normal=");vector(command.normal);
            std::printf(",reflected=");vector(command.reflected);std::printf(",hold_forward=");vector(command.hold_forward);
        }
        std::puts("},");
    }
};
}
int main() {
    std::puts("return {");
    for(unsigned orientation=0;orientation<32;++orientation)
    for(unsigned fault=0;fault<36;++fault)for(const bool large:{false,true}) {
        const std::uint64_t base=large?9007199254740993ULL:1;
        Fixture fixture(base,static_cast<float>(orientation)*.196349540849362f,large?1234.f:-987.f);
        auto& n=fixture.frame.native;auto& frame=fixture.frame;auto& hit=fixture.contact;auto& press=fixture.press;
        bool response=false;
        switch(fault) {
        case 1:frame.enabled=false;break;
        case 2:frame.focused=false;break;
        case 3:frame.controller_owned=false;break;
        case 4:frame.competing_owner=true;break;
        case 5:frame.clearance_known=false;break;
        case 6:frame.ground_clearance=std::nextafter(24*.0254f,0.f);break;
        case 7:frame.ground_clearance=24*.0254f;break;
        case 8:n.airborne_started_known=false;break;
        case 9:frame.takeoff_observed=false;break;
        case 10:frame.now+=151;break;
        case 11:frame.now+=150;break;
        case 12:frame.velocity[0]=std::numeric_limits<float>::quiet_NaN();break;
        case 13:press.fresh_a=false;break;
        case 14:press.sequence=0;break;
        case 15:--press.native.sampled_at;frame.now+=150;break;
        case 16:++press.native.generations.action;break;
        case 17:++press.native.generations.contact;break;
        case 18:++press.native.generations.owner;break;
        case 19:++press.native.air_departure;break;
        case 20:++press.native.physics_step;break;
        case 21:press.pressed_at=1001;break;
        case 22:press.pressed_at=799;break;
        case 23:hit.static_world=false;fixture.contact_current=false;break;
        case 24:hit.normal={.8f,0,0};break;
        case 25:hit.normal={std::sqrt(1-.11f*.11f),.11f,0};break;
        case 26:hit.approach_velocity={0,0,0};break;
        case 27:for(auto& v:hit.approach_velocity)v=-v;break;
        case 28:frame.velocity={hit.normal[0]*.2f,-2,hit.normal[2]*.2f};break;
        case 29:frame.velocity={hit.normal[0]*.2f,-2,hit.normal[2]*.2f};response=true;break;
        case 30:frame.velocity={hit.normal[0]*20,-2,hit.normal[2]*20};response=true;break;
        case 31:frame.geometry.world_generation=0;fixture.geometry_current=false;break;
        case 32:n.rail_family=true;break;
        case 33:press.native.rail_family=true;break;
        case 34:press.native.valid=false;break;
        case 35:hit.motion_query=true;hit.collision=false;break;
        }
        std::puts("{");fixture.emit(response);std::puts("},");
    }
    // One session exercises edge watermarks, repeat separation and owner turnover.
    for(const bool large:{false,true}) {
        const std::uint64_t base=large?9007199254740993ULL:1;
        Fixture fixture(base,0,0);std::puts("{");
        fixture.emit();fixture.emit(false,true); // Cancellation cannot replay.
        fixture.advance(999);++fixture.press.sequence;fixture.frame.separated=true;
        ++fixture.contact.identity;fixture.emit();
        fixture.advance(1);++fixture.press.sequence;fixture.emit();
        fixture.advance(1001);++fixture.press.sequence;fixture.frame.separated=false;fixture.emit();
        ++fixture.frame.native.owner_generation;fixture.sync();++fixture.press.sequence;
        fixture.emit();std::puts("},");
    }
    std::puts("}");
}
