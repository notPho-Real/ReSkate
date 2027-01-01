#pragma once
// A fast drop that first touches the ramp too far down. Part of control_program_tests.
#include "Extension/Skater/transfer_guide.h"
#include <array>
#include <cmath>
#include <cstdio>
namespace fast_drop_cases {
using namespace dingosdk;
namespace g=transfer_guide;
inline int failed=0;
inline void check(bool ok,const char* what,const char* name=""){if(!ok){++failed;std::printf("FAIL %s %s\n",what,name);}}
// The rider's height over the lip on the last steps before the wheels touched, as
// logged on a Steam Deck. `low`: lost half its speed on the flat right after.
// `lean`: height of the lip's normal, .147 on the 2.1 m ramp and .035 on larger ones.
struct Drop {const char* name;float lean;bool low;std::array<float,18> height;};
inline constexpr Drop drops[]{
    {"AC316 spineend6 27",0.035f,false,{{2.511f,2.441f,2.359f,2.266f,2.162f,2.049f,1.924f,1.790f,1.644f,1.487f,1.317f,1.137f,0.944f,0.742f,0.529f,0.306f,0.073f,-0.169f}}},
    {"AC320 spineend7 53",0.035f,false,{{2.466f,2.388f,2.298f,2.196f,2.084f,1.960f,1.827f,1.682f,1.528f,1.360f,1.182f,0.993f,0.794f,0.584f,0.363f,0.133f,-0.107f,-0.359f}}},
    {"AC320t drop2 49",0.147f,false,{{11.606f,10.963f,10.310f,9.648f,8.975f,8.291f,7.595f,6.889f,6.172f,5.444f,4.705f,3.954f,3.192f,2.419f,1.634f,0.837f,0.029f,-0.792f}}},
    {"AC322 acidrail1 39",0.035f,false,{{2.986f,2.878f,2.759f,2.628f,2.486f,2.329f,2.159f,1.978f,1.785f,1.582f,1.367f,1.142f,0.907f,0.659f,0.399f,0.128f,-0.153f,-0.445f}}},
    {"AC322 acidrail5 19",0.035f,false,{{2.810f,2.685f,2.547f,2.395f,2.230f,2.054f,1.866f,1.668f,1.458f,1.238f,1.007f,0.766f,0.512f,0.249f,-0.025f,-0.310f,-0.606f,-0.912f}}},
    {"AC324r dive1 77",0.147f,true,{{11.152f,10.502f,9.842f,9.171f,8.489f,7.795f,7.091f,6.375f,5.647f,4.907f,4.158f,3.399f,2.630f,1.852f,1.063f,0.264f,-0.547f,-1.370f}}},
    {"AC324r dive2 215",0.147f,false,{{11.742f,11.103f,10.455f,9.795f,9.123f,8.441f,7.747f,7.042f,6.326f,5.598f,4.859f,4.112f,3.355f,2.588f,1.810f,1.022f,0.223f,-0.588f}}},
    {"AC324s sign1 37",0.147f,false,{{11.613f,10.971f,10.316f,9.649f,8.970f,8.280f,7.580f,6.872f,6.155f,5.425f,4.685f,3.934f,3.172f,2.400f,1.614f,0.818f,0.012f,-0.805f}}},
    {"AC324s sign2 259",0.147f,false,{{11.910f,11.275f,10.632f,9.975f,9.306f,8.625f,7.931f,7.224f,6.507f,5.779f,5.038f,4.288f,3.527f,2.756f,1.975f,1.183f,0.378f,-0.440f}}},
    {"AC324u flight18 148",0.147f,true,{{11.158f,10.506f,9.843f,9.170f,8.485f,7.791f,7.086f,6.370f,5.644f,4.907f,4.160f,3.403f,2.636f,1.856f,1.068f,0.269f,-0.540f,-1.360f}}},
    {"AC324u flight2 98",0.147f,true,{{11.316f,10.669f,10.010f,9.341f,8.660f,7.968f,7.264f,6.549f,5.824f,5.088f,4.343f,3.588f,2.823f,2.047f,1.260f,0.462f,-0.349f,-1.171f}}},
    {"AC324u flight8 198",0.147f,false,{{11.658f,11.022f,10.375f,9.716f,9.046f,8.365f,7.670f,6.964f,6.247f,5.518f,4.779f,4.030f,3.271f,2.500f,1.716f,0.919f,0.112f,-0.705f}}},
    {"AC324u lens1 224",0.147f,false,{{11.901f,11.262f,10.613f,9.954f,9.282f,8.600f,7.907f,7.202f,6.486f,5.758f,5.020f,4.273f,3.515f,2.748f,1.971f,1.182f,0.382f,-0.429f}}},
    {"AC324u lens2 366",0.147f,false,{{11.706f,11.064f,10.411f,9.748f,9.074f,8.390f,7.694f,6.987f,6.269f,5.540f,4.800f,4.048f,3.286f,2.514f,1.732f,0.940f,0.137f,-0.676f}}},
    {"AC324u pan1 409",0.147f,false,{{11.755f,11.121f,10.477f,9.823f,9.161f,8.485f,7.796f,7.094f,6.380f,5.655f,4.915f,4.166f,3.408f,2.639f,1.860f,1.070f,0.270f,-0.543f}}},
    {"AC324u pan3 449",0.147f,false,{{11.759f,11.120f,10.470f,9.809f,9.136f,8.452f,7.758f,7.051f,6.335f,5.609f,4.872f,4.126f,3.370f,2.603f,1.825f,1.035f,0.234f,-0.579f}}},
    {"AC324z dive1 107",0.147f,false,{{11.752f,11.114f,10.465f,9.804f,9.133f,8.449f,7.755f,7.050f,6.334f,5.608f,4.870f,4.122f,3.365f,2.598f,1.820f,1.032f,0.232f,-0.578f}}},
    {"AC324z tower1 258",0.147f,false,{{11.775f,11.136f,10.486f,9.825f,9.153f,8.469f,7.775f,7.069f,6.352f,5.624f,4.886f,4.139f,3.381f,2.614f,1.835f,1.046f,0.246f,-0.565f}}},
    {"AC324z tower3 392",0.147f,false,{{11.741f,11.102f,10.454f,9.794f,9.123f,8.440f,7.746f,7.042f,6.325f,5.597f,4.859f,4.112f,3.355f,2.588f,1.810f,1.022f,0.223f,-0.587f}}},
    {"AC324z dropout2 476",0.147f,false,{{11.737f,11.099f,10.449f,9.789f,9.117f,8.434f,7.740f,7.035f,6.318f,5.591f,4.855f,4.108f,3.352f,2.585f,1.808f,1.020f,0.220f,-0.590f}}},
    {"AC327 acidrail1 105",0.035f,false,{{2.908f,2.773f,2.627f,2.472f,2.306f,2.131f,1.945f,1.750f,1.545f,1.329f,1.105f,0.871f,0.618f,0.352f,0.075f,-0.213f,-0.512f,-0.827f}}},
    {"AC327 acidrail4 65",0.035f,false,{{3.067f,2.943f,2.808f,2.663f,2.513f,2.353f,2.182f,2.002f,1.813f,1.614f,1.405f,1.185f,0.955f,0.716f,0.466f,0.196f,-0.087f,-0.382f}}},
    {"AC327 acidrail5 85",0.035f,false,{{3.026f,2.899f,2.764f,2.623f,2.472f,2.311f,2.140f,1.959f,1.769f,1.568f,1.356f,1.134f,0.904f,0.663f,0.402f,0.128f,-0.157f,-0.455f}}},
    {"AC327 acidrail7 75",0.035f,false,{{2.930f,2.794f,2.648f,2.492f,2.326f,2.150f,1.965f,1.769f,1.563f,1.347f,1.122f,0.888f,0.635f,0.368f,0.091f,-0.198f,-0.498f,-0.812f}}},
    {"AC327 acidrail8 95",0.035f,false,{{3.023f,2.896f,2.761f,2.620f,2.469f,2.308f,2.136f,1.955f,1.764f,1.563f,1.351f,1.129f,0.899f,0.658f,0.397f,0.123f,-0.163f,-0.461f}}},
    {"AC327 spineend7 159",0.035f,false,{{2.460f,2.383f,2.295f,2.197f,2.088f,1.969f,1.840f,1.700f,1.549f,1.385f,1.210f,1.023f,0.825f,0.617f,0.399f,0.170f,-0.067f,-0.315f}}},
    {"AC331 acidrail4 95",0.035f,false,{{3.006f,2.891f,2.765f,2.623f,2.470f,2.305f,2.128f,1.940f,1.741f,1.532f,1.310f,1.077f,0.834f,0.580f,0.316f,0.041f,-0.244f,-0.541f}}},
    {"AC331 acidrail5 115",0.035f,false,{{3.020f,2.893f,2.756f,2.610f,2.458f,2.295f,2.123f,1.940f,1.749f,1.547f,1.335f,1.112f,0.881f,0.639f,0.386f,0.114f,-0.171f,-0.469f}}},
    {"AC331 acidrail7 105",0.035f,false,{{3.135f,3.013f,2.886f,2.749f,2.601f,2.443f,2.275f,2.098f,1.910f,1.712f,1.503f,1.285f,1.058f,0.812f,0.552f,0.280f,-0.003f,-0.299f}}},
    {"AC350 pack7 567",0.147f,true,{{11.359f,10.715f,10.060f,9.395f,8.719f,8.032f,7.333f,6.623f,5.901f,5.167f,4.423f,3.669f,2.904f,2.129f,1.342f,0.543f,-0.267f,-1.089f}}},
    {"AC350 pack7 573",0.147f,false,{{11.729f,11.092f,10.443f,9.785f,9.115f,8.435f,7.745f,7.043f,6.330f,5.604f,4.866f,4.118f,3.360f,2.592f,1.813f,1.022f,0.219f,-0.596f}}},
    {"AC241 acidcave7 122",0.035f,false,{{10.312f,9.709f,9.095f,8.470f,7.835f,7.190f,6.533f,5.866f,5.187f,4.495f,3.793f,3.079f,2.355f,1.621f,0.875f,0.118f,-0.652f,-1.431f}}},
    {"AC243 acidcave7 117",0.035f,false,{{10.670f,10.072f,9.462f,8.842f,8.210f,7.569f,6.916f,6.253f,5.580f,4.895f,4.199f,3.493f,2.774f,2.044f,1.303f,0.551f,-0.212f,-0.988f}}},
    {"AC244 acidcave7 129",0.035f,false,{{10.671f,10.072f,9.463f,8.843f,8.211f,7.570f,6.917f,6.254f,5.581f,4.896f,4.201f,3.494f,2.775f,2.045f,1.304f,0.552f,-0.211f,-0.987f}}},
    {"AC246 acidcave7 131",0.035f,false,{{10.448f,9.847f,9.235f,8.613f,7.981f,7.338f,6.684f,6.021f,5.345f,4.659f,3.960f,3.251f,2.530f,1.798f,1.056f,0.302f,-0.463f,-1.239f}}},
    {"AC250 acidcave7 90",0.035f,false,{{10.251f,9.645f,9.028f,8.400f,7.761f,7.112f,6.452f,5.782f,5.100f,4.408f,3.705f,2.989f,2.262f,1.524f,0.776f,0.017f,-0.752f,-1.533f}}},
    {"AC255 acidcave7 86",0.035f,false,{{10.391f,9.787f,9.172f,8.547f,7.911f,7.265f,6.607f,5.940f,5.261f,4.571f,3.871f,3.157f,2.433f,1.697f,0.950f,0.193f,-0.576f,-1.356f}}},
    {"AC256 acidledge1 5",0.035f,false,{{10.379f,9.777f,9.163f,8.537f,7.899f,7.249f,6.589f,5.920f,5.240f,4.549f,3.848f,3.135f,2.411f,1.675f,0.927f,0.167f,-0.605f,-1.385f}}},
    {"AC256 acidledge2 11",0.035f,false,{{10.401f,9.798f,9.182f,8.556f,7.918f,7.269f,6.611f,5.942f,5.262f,4.572f,3.871f,3.158f,2.435f,1.700f,0.954f,0.198f,-0.570f,-1.347f}}},
    {"AC256 acidpeak1 17",0.035f,false,{{13.169f,12.417f,11.655f,10.882f,10.098f,9.303f,8.498f,7.681f,6.852f,6.012f,5.160f,4.297f,3.422f,2.534f,1.638f,0.730f,-0.187f,-1.115f}}},
    {"AC261 acidledge1 305",0.035f,false,{{10.923f,10.333f,9.731f,9.118f,8.492f,7.855f,7.207f,6.548f,5.879f,5.200f,4.510f,3.810f,3.098f,2.375f,1.642f,0.897f,0.140f,-0.627f}}},
    {"AC261 acidledge2 311",0.035f,false,{{10.451f,9.850f,9.235f,8.609f,7.972f,7.324f,6.667f,5.999f,5.320f,4.630f,3.930f,3.218f,2.496f,1.762f,1.015f,0.256f,-0.516f,-1.298f}}},
    {"AC261 acidpeak2 323",0.035f,false,{{13.119f,12.366f,11.601f,10.826f,10.040f,9.243f,8.434f,7.614f,6.783f,5.940f,5.086f,4.220f,3.341f,2.451f,1.553f,0.644f,-0.276f,-1.205f}}},
    {"AC262 acidcave7 54",0.035f,false,{{10.352f,9.748f,9.133f,8.507f,7.871f,7.224f,6.566f,5.898f,5.219f,4.528f,3.827f,3.114f,2.389f,1.652f,0.905f,0.148f,-0.622f,-1.402f}}},
    {"AC262 acidnat3 10",0.147f,false,{{11.591f,10.950f,10.298f,9.636f,8.962f,8.277f,7.579f,6.872f,6.156f,5.430f,4.690f,3.939f,3.178f,2.403f,1.615f,0.817f,0.008f,-0.813f}}},
    {"AC267 acidcave7 349",0.035f,false,{{10.408f,9.804f,9.191f,8.566f,7.931f,7.285f,6.628f,5.961f,5.283f,4.593f,3.894f,3.181f,2.457f,1.722f,0.976f,0.219f,-0.549f,-1.328f}}},
    {"AC267 acidledge1 355",0.035f,false,{{10.591f,9.991f,9.379f,8.755f,8.120f,7.476f,6.820f,6.155f,5.478f,4.791f,4.093f,3.383f,2.662f,1.929f,1.185f,0.428f,-0.340f,-1.119f}}},
    {"AC267 acidledge2 361",0.035f,false,{{10.477f,9.875f,9.261f,8.635f,7.998f,7.352f,6.694f,6.027f,5.348f,4.659f,3.959f,3.247f,2.524f,1.789f,1.042f,0.283f,-0.487f,-1.267f}}},
    {"AC267 acidpeak1 367",0.035f,false,{{12.659f,11.900f,11.129f,10.348f,9.556f,8.754f,7.940f,7.116f,6.279f,5.430f,4.570f,3.698f,2.815f,1.919f,1.011f,0.093f,-0.835f,-1.770f}}},
    {"AC267 acidpeak2 373",0.035f,false,{{13.171f,12.418f,11.655f,10.880f,10.095f,9.299f,8.492f,7.673f,6.842f,6.001f,5.148f,4.282f,3.405f,2.516f,1.618f,0.710f,-0.209f,-1.137f}}},
    {"AC271 acidcave7 86",0.035f,false,{{10.169f,9.565f,8.949f,8.324f,7.687f,7.040f,6.382f,5.714f,5.034f,4.344f,3.640f,2.926f,2.201f,1.465f,0.720f,-0.037f,-0.805f,-1.584f}}},
    {"AC274 acidnat3 23",0.147f,false,{{11.651f,11.010f,10.359f,9.698f,9.027f,8.346f,7.656f,6.955f,6.242f,5.517f,4.777f,4.025f,3.261f,2.486f,1.700f,0.903f,0.095f,-0.727f}}},
    {"AC274 acidnat4 29",0.147f,false,{{11.670f,11.028f,10.377f,9.715f,9.044f,8.361f,7.667f,6.962f,6.246f,5.519f,4.781f,4.032f,3.272f,2.500f,1.716f,0.921f,0.114f,-0.706f}}},
    {"AC274 acidnat5 35",0.147f,false,{{11.719f,11.078f,10.428f,9.768f,9.097f,8.415f,7.722f,7.018f,6.303f,5.578f,4.841f,4.093f,3.334f,2.563f,1.780f,0.986f,0.180f,-0.638f}}},
    {"AC274 acidnat6 41",0.147f,false,{{11.443f,10.799f,10.146f,9.482f,8.807f,8.122f,7.426f,6.718f,6.000f,5.270f,4.529f,3.777f,3.013f,2.238f,1.451f,0.653f,-0.158f,-0.980f}}},
    {"AC274 acidnat7 47",0.147f,false,{{11.716f,11.076f,10.425f,9.765f,9.094f,8.412f,7.719f,7.015f,6.300f,5.574f,4.838f,4.089f,3.330f,2.559f,1.777f,0.982f,0.176f,-0.642f}}},
};
inline constexpr float deepest=1.f; // On the low ramp good landings touched at up to .98, bad ones from 1.09.
struct End {float height{},shift{},jump{};bool touched{};};
// Feeds the guide the native heights and returns where the last step ended.
// `touch`: how far under the lip this board meets the slope. `lost`: a step without us.
template<class Height>
End follow(float lean,int steps,float touch,float dt,Height height,int lost=-1) {
    landing_pitch::Face face;
    face.point={0,1.9f,0};face.normal={0,lean,-std::sqrt(1-lean*lean)};face.lip=true;face.gravity=9.81f;face.guide.on=true;
    const g::Vec n{0,0,-1};
    g::State state{};
    auto actual=g::pose(n,1.42f,1);
    End end{};
    unsigned gap=1;
    for(int i=0;i<steps;++i) {
        if(i==lost){++gap;continue;}
        const float h=height(i);
        const g::Vec native{0,h+face.point[1]+g::rim,-.95f};
        for(unsigned k=0;k<3;++k)actual[12+k]=(i?state.target[k]:native[k])-face.guide.lever*actual[4+k];
        g::Step out{};
        const g::Vec launch{0,(height(i+1)-h)/dt,0};
        if(!g::advance(face,state,native,launch,actual,dt,out,gap)){check(false,"the guide keeps the flight");return end;}
        gap=1;
        const float shift=out.target[1]-native[1];
        end.jump=std::max(end.jump,std::abs(shift-end.shift));
        end.shift=shift;end.height=h+shift;
        actual=out.reference;
        state={1,std::uint64_t(i+1),native,out.target,out.across,out.speed,out.lever,out.side,out.slide,out.reference,true};
        if(end.height<=-touch){end.touched=true;return end;}
    }
    return end;
}
inline void recorded() {
    int good=0,moved=0,low=0;
    for(const auto& drop:drops) {
        const auto& h=drop.height;
        const auto end=follow(drop.lean,18,drop.low?.56f:-h[17]-.001f,1.f/30,
            [&](int i){return i<18?h[static_cast<std::size_t>(i)]:2*h[17]-h[16];});
        const bool fast=h[16]-h[17]>.5f,low_ramp=drop.lean>.1f;
        if(drop.low) {
            ++low;
            check(end.touched && end.height>=-deepest,"a recorded fall touches near the lip:",drop.name);
        } else {
            ++good;moved+=std::abs(end.shift)>.001f;
            check(fast || end.shift==0,"a slow landing is left alone:",drop.name);
            check(!(h[17]<-.56f) || end.shift==0,"a landing well on the slope is left alone:",drop.name);
            check(low_ramp || (end.shift==0 && end.jump==0),"a drop onto a larger ramp keeps its exact height:",drop.name);
            check(!low_ramp || end.height>=-deepest,"a good landing stays near the lip:",drop.name);
        }
    }
    std::printf("recorded drops: %d falls, %d good landings, %d of those shifted\n",low,good,moved);
}
// Every place a step can end, at every speed and both step lengths.
inline void swept() {
    int runs=0,deep=0,slow=0,large=0;float most=0,jump=0;
    for(float lean:{.035f,.1305f,.147f})for(float fall=3;fall<=29.f;fall+=.5f)for(float rate:{1.f/30,1.f/60})for(float touch:{.43f,.56f})for(int part=0;part<40;++part) {
        const float per=fall*rate,start=-touch-per*static_cast<float>(part)/40;
        // Backwards from the step that touches without our help.
        const int count=std::min(static_cast<int>(1.2f/rate),static_cast<int>(.9f*fall/9.81f/rate));
        const auto height=[&](int i){const float t=static_cast<float>(count-1-i)*rate;return start+fall*t-.5f*9.81f*t*t;};
        const auto end=follow(lean,count+2,touch,rate,height);
        ++runs;
        check(end.touched,"every drop touches");
        if(lean<.1f) {large+=end.jump>0;continue;}
        if(per>.52f) {deep+=end.height<-deepest-.005f;most=std::max(most,std::abs(end.shift));jump=std::max(jump,end.jump);}
        else if(per<.48f) slow+=end.shift<0 || end.shift>0;
    }
    std::printf("swept drops: %d runs, %d too low, slow ones shifted %d, most %.2f m, %.3f m a step\n",runs,deep,slow,most,jump);
    check(!large,"a larger ramp never has a drop shifted");check(!deep,"no fast drop touches too low");check(!slow,"slow drops are left alone");
    check(most<.40f && jump<=.0501f,"the shift stays small and smooth");
}
// Pressed late there is less time: never make it worse. With time, a step may be lost.
inline void late() {
    int worse=0,deep=0,runs=0;
    for(float fall:{16.f,20.f,24.f,28.f})for(int count=2;count<30;++count)for(int lost:{-1,3})for(int part=0;part<40;++part) {
        const float per=fall/30,start=-.56f-per*static_cast<float>(part)/40;
        const auto height=[&](int i){const float t=static_cast<float>(count-1-i)/30;return start+fall*t-.5f*9.81f*t*t;};
        const auto end=follow(.147f,count+2,.56f,1.f/30,height,(count>lost+3)?(count-1-lost):-1);
        ++runs;worse+=lost<0 && end.height<std::min(start,-deepest)-.005f;
        if(count>12)deep+=end.height<-deepest-.01f;
    }
    std::printf("late presses: %d runs, %d worse than without, %d too low with time left\n",runs,worse,deep);
    check(!worse,"a late press is never made worse");check(!deep,"a lost step does not lose the landing");
}
inline int run(){failed=0;recorded();swept();late();return failed;}
}
