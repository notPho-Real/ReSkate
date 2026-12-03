#pragma once
#include "contact_motion_receipt.h"
#include "Extension/World/local_surface_scope.h"
#include "Extension/World/surface_patch.h"
#include "Engine/Game/Skater/plane_response.h"

// Internal bounded preparation for the existing anchored physical driver.
// Scripts select coefficients and geometry limits through an owned request;
// they cannot supply native surfaces, anchors, input proofs or callbacks.
namespace dingosdk::prepared_contact_motion {
struct Request : control_program::PreparedMotionParameters {
    control_program::PreparedMotionRequest input{};
    bool valid() const noexcept {
        return input.sequence && input.step && input.valid_until && input.control<18 &&
            input.cancel_controls<=0x3ffffu && control_program::PreparedMotionParameters::valid();
    }
};
struct Prepared {
    control_program::PreparedMotionExecution input{};
    local_surface_scope::Context context{};
    local_surface_scope::PreparedMotion measured{};
    surface_patch::ContactSample<local_surface_scope::Context> geometry{};
    body_motion::PlaneResponse response{};
    std::uint64_t started_at{},sampled_at{},hold_ms{};
};
enum class Result { waiting,refused,ready };
inline bool same_request(const control_program::PreparedMotionRequest& a,
        const control_program::PreparedMotionRequest& b) noexcept {
    return a.binding==b.binding && a.control==b.control && a.sequence==b.sequence &&
        a.step==b.step && a.valid_until==b.valid_until && a.cancel_controls==b.cancel_controls;
}
// The borrowed query scope closes before the physical driver can consume the
// result. Query-time validation must not run after body/drive writes and mistake
// those writes for a foreign change. The consumer still needs its own final
// native owner/geometry/velocity checks immediately before its first write.
inline Result prepare(const control_program::PreparedMotionExecution& execution,
        const Request& request,std::uintptr_t rig,std::uintptr_t caller,Prepared& output) noexcept {
    output={};
    if(!request.valid() || !same_request(request.input,execution.request) ||
       !execution.pressed_at || !execution.press_frame.valid || !execution.press_frame.airborne ||
       execution.press_frame.owner!=request.input.binding.owner ||
       execution.press_frame.owner_generation!=request.input.binding.owner_generation ||
       execution.press_frame.airborne_episode!=execution.frame.airborne_episode ||
       execution.press_frame.air_departure!=execution.frame.air_departure ||
       execution.pressed_at<execution.press_frame.sampled_at ||
       request.input.valid_until<execution.pressed_at ||
       request.input.valid_until-execution.pressed_at>150)return Result::refused;
    struct Query {
        const control_program::PreparedMotionExecution& execution;
        const Request& request;
        Prepared prepared{};
        Result result{Result::waiting};
    } query{execution,request};
    const auto visitor=+[](void* user,const local_surface_scope::Api& api,
            const local_surface_scope::Context& context,
            const local_surface_scope::PreparedMotion& measured) noexcept {
        auto& q=*static_cast<Query*>(user);
        const auto now=api.now(api.user);
        if(!measured.started_at || now<measured.started_at || now>=q.request.input.valid_until) {
            q.result=Result::refused;return false;
        }
        const std::array<surface_probe::Vec,1> supports{measured.board_offset};
        const auto geometry=surface_patch::query_contact(api,context,measured.root,
            measured.board_offset,measured.up,measured.velocity,q.execution.frame.physics_seconds,
            supports,q.request.geometry);
        if(api.now(api.user)>=q.request.input.valid_until) {q.result=Result::refused;return false;}
        if(!geometry.valid)return false;
        // Original AIR preparation has no authenticated prior solver response.
        // An outward velocity cannot be recast as a new reflected operation.
        const auto response=body_motion::horizontal_response(q.request.response,
            geometry.wall.query_normal,measured.velocity,measured.velocity,false);
        if(!response) {q.result=Result::refused;return false;}
        const auto completed=api.now(api.user);
        if(completed<now || completed>=q.request.input.valid_until) {
            q.result=Result::refused;return false;
        }
        q.prepared={q.execution,context,measured,geometry,response,measured.started_at,completed,q.request.hold_ms};
        q.result=Result::ready;return true;
    };
    const bool current=local_surface_scope::visit_prepared_motion(execution.frame,rig,caller,visitor,&query);
    if(!current)return query.result==Result::refused?Result::refused:Result::waiting;
    if(query.result!=Result::ready)return query.result;
    output=query.prepared;return Result::ready;
}
}
