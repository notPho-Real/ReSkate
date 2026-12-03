#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Copied response arithmetic only. Input/contact authentication, native phase,
// physical attachment, body staging and completion remain with their owners.
namespace dingosdk::body_motion {
struct HorizontalResponse {
    float minimum_incidence{},speed_loss{},minimum_speed{},vertical_speed{};
    float maximum_normal_y{},minimum_approach_speed{},zero_horizontal_speed{};
    bool valid() const noexcept {
        const std::array values{minimum_incidence,speed_loss,minimum_speed,vertical_speed,
            maximum_normal_y,minimum_approach_speed,zero_horizontal_speed};
        for(float value:values)if(!std::isfinite(value) || value<0 || value>=1000)return false;
        return minimum_incidence<=1 && maximum_normal_y<1 && minimum_speed>0 &&
            minimum_approach_speed>0 && zero_horizontal_speed>0;
    }
};
enum class PlaneResponseStatus {
    ready,invalid,normal,slope,approach,unproven_response,already_reached,result
};
struct PlaneResponse {
    PlaneResponseStatus status{PlaneResponseStatus::invalid};
    std::array<float,3> normal{},reflected{},direction{},velocity{};
    float current_normal{},target_normal{};
    bool approach_evaluated{},target_evaluated{};
    explicit operator bool() const noexcept {return status==PlaneResponseStatus::ready;}
};
// The caller chooses coefficients. Reflection uses the recorded incoming
// vector, not an already resolved solver velocity. A solver/selection response
// must be independently authenticated before permitting an outward source.
// No surface dimensions, input binding, hold duration or repeat policy lives here.
inline PlaneResponse horizontal_response(const HorizontalResponse& request,
        std::array<float,3> normal,const std::array<float,3>& incoming_velocity,
        const std::array<float,3>& current_velocity,bool response_authenticated) noexcept {
    PlaneResponse out;
    const auto fail=[&](PlaneResponseStatus status) {out.status=status;return out;};
    const auto finite=[](const std::array<float,3>& value) {
        for(float component:value)if(!std::isfinite(component) || std::abs(component)>=1000)return false;
        return true;
    };
    if(!request.valid() || !finite(incoming_velocity) || !finite(current_velocity))
        return fail(PlaneResponseStatus::invalid);
    const float length=std::hypot(normal[0],normal[1],normal[2]);
    if(!std::isfinite(length) || std::abs(length-1)>.01f)return fail(PlaneResponseStatus::normal);
    for(float& value:normal)value/=length;
    if(std::abs(normal[1])>request.maximum_normal_y)return fail(PlaneResponseStatus::slope);
    // Project the plane normal before reflecting. Vertical response remains
    // independently chosen, so an inclined plane cannot add horizontal energy.
    normal[1]=0;
    const float horizontal_length=std::hypot(normal[0],normal[2]);
    normal[0]/=horizontal_length;normal[2]/=horizontal_length;
    out.normal=normal;
    const auto dot=[&](const std::array<float,3>& value) {return value[0]*normal[0]+value[2]*normal[2];};
    const float incoming=-dot(incoming_velocity);
    const float approach_speed=std::hypot(incoming_velocity[0],incoming_velocity[2]);
    out.current_normal=dot(current_velocity);out.approach_evaluated=true;
    if(std::hypot(incoming_velocity[0],incoming_velocity[1],incoming_velocity[2])<
           request.minimum_approach_speed || !(incoming>0) || !(approach_speed>0) ||
       incoming/approach_speed<request.minimum_incidence)return fail(PlaneResponseStatus::approach);
    if(out.current_normal>0 && !response_authenticated)return fail(PlaneResponseStatus::unproven_response);
    out.reflected={incoming_velocity[0]+2*incoming*normal[0],0,incoming_velocity[2]+2*incoming*normal[2]};
    const float reflected_speed=std::hypot(out.reflected[0],out.reflected[2]);
    const float exit_speed=std::max(request.minimum_speed,reflected_speed-request.speed_loss);
    out.direction=reflected_speed>request.zero_horizontal_speed ?
        std::array<float,3>{out.reflected[0]/reflected_speed,0,out.reflected[2]/reflected_speed} :
        std::array<float,3>{-incoming_velocity[0]/approach_speed,0,-incoming_velocity[2]/approach_speed};
    out.target_normal=exit_speed*dot(out.direction);out.target_evaluated=true;
    if(out.current_normal>0 && out.current_normal>=out.target_normal)return fail(PlaneResponseStatus::already_reached);
    out.velocity={out.direction[0]*exit_speed,request.vertical_speed,out.direction[2]*exit_speed};
    if(!finite(out.velocity))return fail(PlaneResponseStatus::result);
    out.status=PlaneResponseStatus::ready;return out;
}
}
