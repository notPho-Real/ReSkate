#include "Extension/ArcadeMode/arcade_vert_air.h"
#include <cstdio>
#include <limits>
using namespace dingosdk::arcade_mode;
namespace {
void number(float value) {
    if(std::isnan(value))std::printf("(0/0)");
    else if(std::isinf(value))std::printf(value>0?"math.huge":"-math.huge");
    else std::printf("%.9g",static_cast<double>(value));
}
void vector(SurfaceGeometryVector value) {
    std::printf("{");
    for(unsigned i=0;i<3;++i){if(i)std::printf(",");number(value[i]);}
    std::printf("}");
}
void sample(const std::array<VertRampContact,3>& contacts,SurfaceGeometryVector board,SurfaceGeometryVector up) {
    const auto result=vert_ramp_contacts(contacts,board,up);
    std::printf("{board=");vector(board);std::printf(",up=");vector(up);std::printf(",contacts={");
    for(const auto& c:contacts) {
        std::printf("{point=");vector(c.point);std::printf(",normal=");vector(c.normal);
        std::printf(",shape={world=\"%llu\",index=%u},owner=\"%llu\"},",
            static_cast<unsigned long long>(c.shape.world),c.shape.index,
            static_cast<unsigned long long>(c.owner.value));
    }
    std::printf("},expected=");
    if(!result.valid)std::printf("false");
    else {
        std::printf("{point=");vector(result.point);std::printf(",normal=");vector(result.normal);std::printf("}");
    }
    std::puts("},");
}
}
int main() {
    std::puts("return {");
    // Equivalent translations/yaws, slopes and contact identities use the
    // retained production policy as the oracle, including strict boundaries.
    for(float offset:{0.f,12.f,-700.f})for(unsigned yaw=0;yaw<12;++yaw)
    for(float slope:{0.f,.4f,1.3f,1.5707963f})for(unsigned fault=0;fault<12;++fault) {
        const float a=static_cast<float>(yaw)*.5235988f;
        SurfaceGeometryVector board{offset,2,offset*.5f};
        SurfaceGeometryVector up{std::sin(a)*std::sin(slope),std::cos(slope),std::cos(a)*std::sin(slope)};
        std::array<VertRampContact,3> contacts{};
        for(unsigned i=0;i<2;++i) {
            const float side=i==0?-.3f:.3f;
            contacts[i]={{board[0]+side*std::cos(a),board[1],board[2]-side*std::sin(a)},
                up,{9,10+i,3},{}};
            contacts[i].owner.value=7+i;
        }
        switch(fault) {
        case 1:contacts[0].owner={};break;
        case 2:contacts[1].shape.world=10;break;
        case 3:contacts[1].shape.index=UINT32_MAX;break;
        case 4:contacts[1].normal={0,-1,0};break;
        case 5:contacts[1].normal={1,1,1};break;
        case 6:contacts[1].point=contacts[0].point;break;
        case 7:contacts[1].point[1]+=2;break;
        case 8:contacts[0].normal[0]=std::numeric_limits<float>::quiet_NaN();break;
        case 9:board[0]=std::numeric_limits<float>::infinity();break;
        case 10:up={0,-1,0};break;
        case 11:contacts[2]=contacts[1];contacts[1].owner={};break;
        default:break;
        }
        sample(contacts,board,up);
    }
    for(float separation:{.14999998f,.15f,.15000002f,1.4999999f,1.5f,1.5000001f})
    for(float height:{0.f,1.0999999f,1.1f,1.2f}) {
        std::array<VertRampContact,3> contacts{};
        contacts[0]={{-separation*.5f,0,0},{0,1,0},{1,1,1},{}};
        contacts[0].owner.value=1;
        contacts[1]={{separation*.5f,0,0},{0,1,0},{1,2,1},{}};
        contacts[1].owner.value=2;
        sample(contacts,{0,height,0},{0,1,0});
    }
    std::puts("}");
}
