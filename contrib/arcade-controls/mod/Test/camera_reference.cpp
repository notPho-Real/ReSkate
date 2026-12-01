#include "Extension/Multiplayer/Hud/follow_camera_heading.h"
#include "Extension/ArcadeMode/arcade_camera.h"
#include <cstdio>
#include <limits>
using dingosdk::arcade_mode::CameraOrbit;
namespace {
void number(float value) {
    if(std::isnan(value))std::printf("(0/0)");
    else if(std::isinf(value))std::printf(value>0?"math.huge":"-math.huge");
    else std::printf("%.9g",static_cast<double>(value));
}
template<std::size_t N> void array(const std::array<float,N>& values) {
    std::printf("{");for(auto value:values){number(value);std::printf(",");}std::printf("}");
}
void sample(CameraOrbit& orbit,unsigned id,const std::array<float,16>& follow,
            const std::array<float,3>& target,float x,float y,float dt,bool reset=false) {
    if(reset)orbit.reset();
    const auto result=orbit.update(follow,target,x,y,dt);
    std::printf("{id=%u,reset=%s,follow=",id,reset?"true":"false");array(follow);
    std::printf(",target=");array(target);std::printf(",x=");number(x);
    std::printf(",y=");number(y);std::printf(",dt=");number(dt);std::printf(",expected=");
    if(result)array(*result);else std::printf("false");
    std::puts("},");
}
}
int main() {
    std::puts("return {");
    unsigned id{};
    const std::array<float,3> target{12,2,-9};
    for(unsigned hz:{30u,60u,120u})for(float heading:{0.0f,.7f,1.57f,3.14f,-2.6f})
    for(float pitch:{-.6f,0.0f,.45f,1.4f}) {
        CameraOrbit orbit;++id;
        const float c=std::cos(heading),s=std::sin(heading),cp=std::cos(pitch),sp=std::sin(pitch);
        std::array<float,16> follow{c,0,-s,0,-s*sp,cp,-c*sp,0,s*cp,sp,c*cp,0,
            target[0]+s*cp*3.4f,target[1]+sp*3.4f,target[2]+c*cp*3.4f,1};
        for(unsigned tick=0;tick<hz*3;++tick) {
            const float x=tick<hz?.8f:tick<hz*2?-.9f:0;
            const float y=tick<hz?.75f:tick<hz*2?-.85f:0;
            sample(orbit,id,follow,target,x,y,1.0f/static_cast<float>(hz),tick==hz*2);
        }
    }
    CameraOrbit orbit;++id;
    std::array<float,16> follow{1,0,0,0,0,1,0,0,0,0,1,0,12,3,-6,1};
    for(float x:{0.0f,.199f,.2f,.201f,-.2f,-.201f,1.0f,2.0f,-2.0f})
        for(float dt:{0.0f,.008f,.016f,.033f,.05f,.2f,-.1f})
            sample(orbit,id,follow,target,x,-x,dt);
    for(float invalid:{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}) {
        sample(orbit,id,follow,target,invalid,0,.016f);
        sample(orbit,id,follow,target,0,invalid,.016f);
        sample(orbit,id,follow,target,0,0,invalid);
        for(unsigned i=0;i<16;++i) {auto bad=follow;bad[i]=invalid;sample(orbit,id,bad,target,0,0,.016f);}
        for(unsigned i=0;i<3;++i) {auto bad=target;bad[i]=invalid;sample(orbit,id,follow,bad,0,0,.016f);}
    }
    for(float distance:{.1f,.499f,.5f,15.0f,15.01f}) {
        auto pose=follow;pose[12]=target[0];pose[13]=target[1];pose[14]=target[2]+distance;
        sample(orbit,id,pose,target,1,1,.016f);
    }
    for(unsigned hz:{30u,60u,120u})for(float angle:{0.0f,3.14159265f,-2.4f}) {
        dingosdk::multiplayer::FollowCameraHeading heading;
        std::array<float,3> position{};
        const float x=std::sin(angle),z=std::cos(angle);
        heading.reset(position,x,z);++id;
        for(unsigned tick=0;tick<hz*4;++tick) {
            const float dt=1.0f/static_cast<float>(hz);
            if(tick==hz)position[0]+=1000; // Teleport is a baseline, not travel.
            else if(tick%3!=0)position[2]+=(tick<hz*2?5.0f:-5.0f)*dt;
            const auto expected=heading.update(position,dt);
            std::printf("{kind='heading',id=%u,reset=%s,position=",id,tick==0?"true":"false");array(position);
            std::printf(",x=");number(x);std::printf(",z=");number(z);
            std::printf(",dt=");number(dt);std::printf(",expected=");array(expected);std::puts("},");
        }
    }
    std::puts("}");
}
