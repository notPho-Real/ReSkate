#include "Extension/ArcadeMode/arcade_vert_air.h"
#include "Engine/Game/Abi/orientation_target.h"
#include <cstdio>
using namespace dingosdk::arcade_mode;
namespace {
void vector(SurfaceGeometryVector value) {
    std::printf("{%.9g,%.9g,%.9g}",double(value[0]),double(value[1]),double(value[2]));
}
}
int main() {
    for(float seconds:{1.f/30,1.f/60,1.f/120})for(int angle=-100;angle<=100;++angle) {
        const float radians=static_cast<float>(angle)*.02f;
        const SurfaceGeometryVector normal{std::sin(radians),std::cos(radians),0};
        std::array<float,16> before{1,0,0,0,0,1,0,0,0,0,1,0,10,20,30,1};
        auto expected=before,actual=before;
        const bool wanted=vert_align_target(expected,normal,seconds);
        const bool result=dingosdk::game::orientation_target::align_normal(actual,normal,seconds,2.5f);
        if(wanted!=result || expected!=actual)return 1;
    }
    std::printf("return {\n");
    // Translation, both sides, opposite/angled/same ramp normals, rising/falling,
    // and independent distance/time samples exercise the retained classifier.
    for(float shift:{0.f,100.f})for(float side:{-1.f,1.f})
    for(float alignment:{-1.f,0.f,1.f})for(float height:{-2.f,0.f,2.f})
    for(float distance:{1.f,3.f,6.f,10.f})for(float vertical:{-6.f,-1.f,0.f,5.f,10.f})
    for(float seconds:{.5f,.8f,1.1f,1.4f,1.8f}) {
        VertObservation from;from.position={shift,4,shift};from.velocity={side*6,vertical,0};
        VertRampSupport origin;origin.valid=true;origin.point={shift,2,shift};
        origin.normal=alignment==0?SurfaceGeometryVector{0,.6f,.8f}:SurfaceGeometryVector{side*.8f*alignment,.6f,0};
        VertPatch patch;patch.valid=true;patch.samples[0].point={shift+side*distance,height,shift};
        patch.samples[0].query_normal={side*.8f,.6f,0};
        const SurfaceGeometryVector direction{side,0,0};
        const auto result=vert_destination(from,origin,patch,direction,9.81f,seconds);
        std::printf("{from={position=");vector(from.position);std::printf(",velocity=");vector(from.velocity);
        std::printf("},origin={valid=true,point=");vector(origin.point);std::printf(",normal=");vector(origin.normal);
        std::printf("},patch={valid=true,point=");vector(patch.center().point);std::printf(",normal=");vector(patch.center().query_normal);
        std::printf("},direction=");vector(direction);
        constexpr const char* names[]{"none","level_out","spine","hip","acid_drop"};
        std::printf(",seconds=%.9g,action=\"%s\",velocity=",double(seconds),names[static_cast<unsigned>(result.action)]);
        vector(result.velocity);std::printf(",cost=%.9g},\n",double(result.cost));
    }
    std::printf("}\n");
}
