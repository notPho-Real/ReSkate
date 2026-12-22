#include "arcade_input_jump_idle_tests.h"
#include "arcade_takeoff_followup_tests.h"
#include "Extension/ArcadeMode/arcade_gesture.h"
#include "Extension/ArcadeMode/arcade_native_events.h"
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>
using namespace dingosdk::arcade_mode;
namespace {
unsigned checks{};
void check(bool value, const char* reason) {
    ++checks;
    if (!value) { std::cerr << "FAIL: " << reason << '\n'; std::exit(1); }
}
std::vector<PreparedGesture> catalog() {
    std::vector<PreparedGesture> result;
    for (const unsigned id : {1u, 2u, 3u, 4u, 16u}) {
        const bool nollie = id == 16;
        result.emplace_back(static_cast<std::uint8_t>(id), nollie, GestureContext::ground,
            std::vector<AuthoredStickStep>{{0, 0, static_cast<std::int16_t>(nollie ? 32767 : -32767)},
                {18, 25000, 28000}, {21, 0, 0}, {24, 0, 0}});
    }
    return result;
}
struct Harness {
    InputSession session;
    std::vector<PreparedGesture> prepared{catalog()};
    InputAdmission admission{};
    Harness() {
        admission.gameplay = admission.authored = admission.manual_safe = admission.action_fresh = true;
        admission.manual_balance_admitted = true;
        admission.may_start = admission.inspected_stance = true;
        admission.action_mode = ActionExperiment::classic;
        admission.pose = SkatePose::riding; admission.catalog = prepared;
    }
    NativeGesture::Output poll(std::uint64_t now, PhysicalInputSample physical = {}) {
        admission.tick = now / 17;
        return session.poll(now, physical, 0, 0, admission);
    }
};
// Adapter-only fixtures explicitly supply a qualified touchdown. This is not a
// geometry assertion and must never be the default for ordinary ground RT.
TriggerRouting mock_landing_revert() {
    return {nullptr,[](void*,const TriggerPress& press,const InputNativeContext&,std::uint64_t) noexcept {
        return press.channel()==1 && press.context==InputContext::ground ?
            TriggerDecision{TriggerOwner::landing_revert,press.press.at+1,true}:TriggerDecision{};
    }};
}
void native_adapters() {
    Harness h;
    h.poll(0);
    auto out = h.poll(17, {0x1000});
    check(out.authored_playback && out.requested_id == 1 && out.right_y == -32767, "shared A edge starts unchanged native crouch setup");
    check(h.poll(170, {0x1000}).right_y == -32767, "held A retains authored setup");
    out = h.poll(204);
    check(out.authored_playback, "release uses existing native playback timeline");
    h.session.reset(); h.poll(300); h.admission.pose = SkatePose::air;
    out = h.poll(317, {0x4000, -25000, 0});
    check(out.requested_id == 2 && out.authored_playback, "airborne flip uses exact existing native mapping and prepared path");
    h.admission.pose = SkatePose::riding;
    check(!h.poll(334).authored_playback, "landing cancels airborne authored ownership");
    h.session.reset(); h.admission.pose = SkatePose::air; h.poll(400);
    out = h.poll(417, {0x2000, 25000, 0});
    check(out.action.requested && out.action.owned && out.action.trick == ArcadeTrick::basic_bs_grab &&
        out.action.pad.right_trigger == 255 && !out.action.pad.owns_left_stick, "basic grab adapter owns only measured channels with actual identity");
    check(h.poll(916, {0x2000}).action.pad.right_trigger == 255, "basic grab remains held before the former fixed duration");
    check(h.poll(917, {0x2000}).action.pad.right_trigger == 255, "basic grab holds beyond old fixed500ms duration");
    check(h.poll(934).action.pad.right_trigger == 0, "physical release begins explicit native neutral");
    check(!h.poll(968).action.owned, "basic grab releases ownership after its34ms neutral tail");
    check(!h.poll(985).action.requested, "held B cannot replay after native recipe completes");
    h.admission.pose = SkatePose::riding;
    check(h.poll(1002, {0x2000}).buttons == 0, "grounded B remains Arcade-only and cannot publish native brake");
    { Harness landing;landing.admission.triggers=mock_landing_revert();
    const auto landing_poll=[&](std::uint64_t now,PhysicalInputSample pad={},unsigned mode=1){
        landing.admission.native_context={true,true,{1,1,1},now+1,now};
        landing.admission.native_context.flip={true,-1,100,100,mode,0,1,1,1};
        return landing.poll(now,pad);
    };
    landing_poll(1000);
    out = landing_poll(1017, {0, 0, 0, 0, 255});
    check(out.action.owned && out.action.pad.right_y == 0 && out.action.request_kind == 3,
        "explicitly qualified touchdown RT reaches the LS revert path without a crouch or grab");
    check(landing_poll(1047, {0, 0, 0, 0, 255}).action.pad.left_x == 24575,
        "qualified landing retains the stock40ms ramp instead of snapping immediately to full side");
    check(landing_poll(1057, {0, 0, 0, 0, 255}).action.pad.left_x == 32767,
        "landing reaches full side at the original stock boundary");
    for(unsigned t=1064;t<2017;t+=17)landing_poll(t, {0,0,0,0,255});
    check(!landing_poll(2017, {0,0,0,0,255}).action.owned, "revert releases within its fixed bound without repeated held-trigger commands");
    landing.session.reset(); landing_poll(2300,{},2);
    out = landing_poll(2317, {0, 0, 0, 0, 255},2);
    check(!out.action.owned && !out.action.pad.owns_left_stick && !out.action.pad.owns_right_stick,
        "unqualified native mode cannot own revert sticks even with a touchdown reservation");
    }
    h.session.reset(); h.poll(1400);
    h.poll(1417, {0x8001}); h.admission.pose = SkatePose::air;
    out = h.poll(1451, {0x8001});
    check(out.phase == 1 && out.right_y == 20000 && !out.authored_playback, "held ground-to-air Y retains measured partial board tilt");
    h.admission.pose = SkatePose::grind;
    check(h.poll(1485, {0x8001}).right_y == 20000, "native rail engagement preserves held alignment");
    check(h.poll(1519).phase == 0, "Y release restores neutral synthetic alignment");
    h.session.reset(); h.admission.pose = SkatePose::air; h.poll(1600);
    out = h.poll(1617, {0x8004});
    check(out.unsupported && !out.phase, "unverified lateral rail selection never substitutes a partial vertical method");
}
void one_journal_and_boundaries() {
    Harness h; h.poll(0);
    h.poll(17, {0, 0, 25000}); h.poll(34, {0, 0, -25000});
    check(h.session.history().events().size() == 3, "manual uses the session's single journal");
    h.admission.pose = SkatePose::air; h.poll(51, {0x4000, -25000, 0});
    h.poll(68, {0x2000}); h.poll(85, {0x8000}); h.poll(102, {0, 0, 0, 0, 255});
    bool button{}, vertical{}, trigger{};
    for (const auto& event : h.session.history().events()) {
        button = button || event.token.source == InputSource::buttons;
        vertical = vertical || event.token.source == InputSource::direction;
        trigger = trigger || event.token.source == InputSource::triggers;
    }
    static_assert(InputHistory::capacity == 100, "the shared input journal must have 100 entries");
    check(button && vertical && trigger, "all action families share one event/consumption domain");
    for (unsigned boundary = 0; boundary < 5; ++boundary) {
        Harness test; test.poll(0); test.poll(17, {0x1000});
        if (boundary == 0) test.admission.gameplay = false;
        if (boundary == 1) test.admission.offboard = true;
        if (boundary == 2) test.admission.pose = SkatePose::bail;
        if (boundary == 3) test.session.reset();
        auto out = test.poll(boundary == 4 ? 16 : 34, {0x1000});
        check(!out.authored_playback && !out.action.owned && !out.phase, "hard boundary cancels all native owners");
        test.admission.gameplay = true; test.admission.offboard = false; test.admission.pose = SkatePose::riding;
        out = test.poll(100, {0x1000});
        check(!out.authored_playback && !out.requested_id, "held-through-boundary A cannot become a fresh press");
    }
    auto input_storage=std::make_unique<ArcadeInput>();auto& input=*input_storage; input.enable(true);
    input.poll(0, 0, 0, 0, 0, 0, 0, true, true);
    input.enable(false);
    const auto off = input.poll(0, 17, 0xf30f, -30000, 20000, 12000, -14000, true, true);
    check(off.buttons == 0xf30f && off.right_x == 12000 && off.right_y == -14000 && !off.phase,
        "Arcade OFF restores all physical output channels without a second recognizer");
    check(native_combo_tuning().combo_link_grace_s == .75f && native_combo_tuning().revert_link_grace_s == 1.1f,
        "runtime750/1100ms combo tuning remains independent of input dispatch");
}
void unsupported_branches() {
    for (unsigned variant = 0; variant < 8; ++variant) {
        constexpr std::array first{14u, 14u, 13u, 13u, 13u, 15u, 15u, 15u};
        constexpr std::array second{13u, 15u, 14u, 15u, 13u, 15u, 14u, 13u};
        Harness h; h.admission.pose = SkatePose::manual; h.poll(0);
        h.poll(17, {static_cast<std::uint16_t>(1u << first[variant])}); h.poll(34);
        const auto out = h.poll(85, {static_cast<std::uint16_t>(1u << second[variant])});
        check(out.unsupported && !out.phase && !out.action.owned && !out.requested_id,
            "every unsupported contextual branch emits no substitute native recipe");
        const auto& diagnostic = h.session.diagnostic();
        check(diagnostic.dispatched && diagnostic.dispatch[0].disposition == InputDisposition::unsupported &&
            diagnostic.dispatch[0].request.variant == variant + 1, "branch selection remains separate from performed native identity");
    }
    Harness h; h.admission.pose = SkatePose::manual; h.admission.observed_balance_branch = 2; h.poll(0);
    h.poll(17, {0x8000}); h.poll(34); const auto out = h.poll(85, {0x8000});
    check(out.unsupported && h.session.diagnostic().dispatch[0].request.variant == 6,
        "observer-supplied branch context evaluates the next generic branch without inventing native IDs");
}
void balance_transition_contracts() {
    constexpr std::array first{14u, 14u, 13u, 13u, 13u, 15u, 15u, 15u};
    constexpr std::array second{13u, 15u, 14u, 15u, 13u, 15u, 14u, 13u};
    constexpr std::array target{13u, 0u, 0u, 14u, 0u, 0u, 255u, 0u};
    for (unsigned i = 0; i < first.size(); ++i) {
        Harness h; h.admission.pose = SkatePose::manual; h.admission.observed_balance_branch = i + 1; h.poll(0);
        h.poll(17, {static_cast<std::uint16_t>(1u << first[i])}); h.poll(34);
        const auto out = h.poll(85, {static_cast<std::uint16_t>(1u << second[i])});
        const auto& diagnostic = h.session.diagnostic();
        check((out.unsupported || (target[i] == 255 && diagnostic.unresolved_definition)) && !out.phase && !out.manual.owns && !out.requested_id,
            "excluded current branch preserves unsupported or unresolved execution without native pose fabrication");
        check(target[i] == 255 ? diagnostic.dispatched == 0 : diagnostic.dispatched == 1 && diagnostic.dispatch[0].request.variant == target[i],
            "duplicate fallback rows retain their original table and exclusion order");
        const auto recognized = diagnostic.recognized;
        h.poll(102);
        check(h.session.diagnostic().recognized == recognized && h.admission.observed_balance_branch == i + 1,
            "return consumption does not repeat or advance independently supplied native context");
    }
    Harness excluded; excluded.admission.pose = SkatePose::manual; excluded.admission.observed_balance_branch = 9;
    excluded.poll(0); excluded.poll(17, {4}); excluded.poll(34); excluded.poll(51, {8});
    check(!excluded.poll(85, {0x4000}).unsupported,
        "current triple target is excluded before matching without consuming its candidate events");

    for (unsigned mode = 0; mode < 4; ++mode) {
        Harness h; h.poll(0);
        if (mode == 1) h.admission.pose = SkatePose::air;
        h.poll(17, {0x4000, mode == 1 ? std::int16_t{-25000} : std::int16_t{0}, 0});
        if (mode == 2) { h.admission.gameplay = false; h.poll(34); h.admission.gameplay = true; }
        h.admission.pose = SkatePose::manual;
        const auto out = h.poll(mode == 3 ? 317 : 85, {0x8000});
        check(out.unsupported == (mode == 0),
            "admitted balance preserves eligible prefix but rejects consumed, hard-reset and expired history");
        if (mode == 0) check(h.session.diagnostic().dispatch[0].request.variant == 2,
            "unconsumed pre-contact X joins post-contact Y in the shared journal");
        if (mode == 1) {
            bool used{};
            for (const auto& event : h.session.history().events())
                if (event.token.source == InputSource::buttons && event.token.code == 14 && event.token.edge == InputEdge::press)
                    used = event.owners == 1;
            check(used, "balance entry preserves existing category ownership instead of clearing or restoring events");
        }
    }
}
void manual_readiness_contracts() {
    const auto setup = [](Harness& h, bool airborne) {
        h.session.set_schedule(AuthoredPlaybackSchedule::absolute_ticks);
        h.poll(0); h.poll(17, {0x1000}); h.poll(34);
        if (airborne) h.admission.pose = SkatePose::air;
        h.admission.tick = 2;
        h.session.poll(51, {0, 0, 25000}, 0, 0, h.admission);
        const auto out = h.session.poll(68, {0, 0, -25000}, 0, 0, h.admission);
        check(out.authored_playback && !out.manual.owns && !out.manual.request,
            "safe manual recognition waits behind native execution without owning any manual output");
        const auto pending = h.session.pending_manual();
        check(pending.action == InputAction::manual && pending.recognized_at == 68 &&
            pending.unbounded == !airborne && (pending.unbounded || pending.deadline == 768),
            "production exposes safe pending recognition independently of native actuation ownership");
    };
    for (bool airborne : {false, true}) {
        Harness h; setup(h, airborne);
        h.admission.tick = 5;
        h.session.poll(85, {}, 0, 0, h.admission); // Deliver the existing authored neutral.
        const auto out = h.session.poll(102, {}, 0, 0, h.admission);
        check(out.manual.owns && out.right_y == -20000 && !out.authored_playback &&
            out.manual.request_at == (airborne ? 68u : 102u),
            "safely deferred manual starts only after existing owner delivers neutral, preserving its proper clock");
    }
    Harness ground; setup(ground, false);
    ground.session.poll(1000, {}, 0, 0, ground.admission);
    ground.admission.tick = 5; ground.session.poll(1017, {}, 0, 0, ground.admission);
    check(ground.session.poll(1034, {}, 0, 0, ground.admission).manual.owns,
        "ground pending selection has no invented one-millisecond expiry while context stays safe");
    Harness air; setup(air, true);
    air.admission.tick = 5; air.session.poll(766, {}, 0, 0, air.admission);
    auto out = air.session.poll(767, {}, 0, 0, air.admission);
    check(out.manual.owns && out.manual.request_at == 68, "air readiness at699ms retains original recognition timestamp");
    check(air.session.poll(768, {}, 0, 0, air.admission).manual.owns &&
          !air.session.poll(769, {}, 0, 0, air.admission).manual.owns,
        "deferred native air actuation includes700ms and expires afterward without renewal");
    Harness expired; setup(expired, true);
    expired.session.poll(769, {}, 0, 0, expired.admission);
    check(expired.session.diagnostic().dispatched == 1 && expired.session.diagnostic().dispatch[0].disposition == InputDisposition::expired,
        "native inclusive air deadline expires explicitly even while execution is busy");
    expired.admission.tick = 5; expired.session.poll(785, {}, 0, 0, expired.admission);
    check(!expired.session.poll(802, {}, 0, 0, expired.admission).manual.owns,
        "expired readiness cannot execute after the owner becomes available");
    Harness landing; setup(landing, true); landing.admission.pose = SkatePose::riding;
    landing.admission.tick = 5; landing.session.poll(85, {}, 0, 0, landing.admission);
    out = landing.session.poll(102, {}, 0, 0, landing.admission);
    check(out.manual.owns && out.manual.request_at == 102, "safe delayed landing begins the separate native settling clock");
    landing.admission.pose = SkatePose::manual;
    check(landing.session.poll(119, {}, 0, 0, landing.admission).manual.confirmed,
        "delayed landing still requires independently supplied native contact confirmation");
    for (unsigned boundary = 0; boundary < 8; ++boundary) {
        Harness h; setup(h, true);
        if (boundary == 0) h.admission.manual_safe = false;
        if (boundary == 1) h.admission.external_owner = true;
        if (boundary == 2) h.admission.gameplay = false;
        if (boundary == 3) h.admission.pose = SkatePose::grind;
        if (boundary == 4) h.admission.pose = SkatePose::bail;
        if (boundary == 5) h.admission.pose = SkatePose::unknown;
        const PhysicalInputSample interruption = boundary == 6 ? PhysicalInputSample{0x2000} :
            boundary == 7 ? PhysicalInputSample{0, 0, 0, 255, 0} : PhysicalInputSample{};
        h.session.poll(85, interruption, 0, 0, h.admission);
        h.admission.manual_safe = h.admission.gameplay = true; h.admission.external_owner = false;
        h.admission.pose = SkatePose::air; h.admission.tick = 5;
        h.session.poll(102, {}, 0, 0, h.admission);
        check(!h.session.poll(119, {}, 0, 0, h.admission).manual.owns,
            "unsafe or hard-boundary cancellation never revives safely buffered input");
    }
}

void unsupported_contexts() {
    Harness missing; missing.admission.authored = false; missing.poll(0);
    auto out = missing.poll(17, {0x1000});
    check(out.unsupported && !out.phase && !out.requested_id,
        "missing authored catalog cannot synthesize an unverified fallback jump");
    Harness lab; lab.admission.action_mode = ActionExperiment::grabs; lab.admission.pose = SkatePose::air; lab.poll(0);
    lab.poll(17, {0x2004}); lab.poll(34, {4}); lab.poll(85, {0x2004});
    check(!lab.poll(264, {4}).action.requested, "explicit lab selector defers repeated named selection without ownership");
    out = lab.poll(265, {4});
    check(out.action.requested && out.action.trick == ArcadeTrick::method && out.action.owned,
        "explicit lab selector retains its existing named recipe adapter after shared recognition");
    Harness lip; lip.admission.observed_lip = true; lip.poll(0);
    out = lip.poll(17, {0x8000});
    check(out.unsupported && !out.phase && !out.action.owned &&
        lip.session.diagnostic().dispatch[0].request.action == InputAction::lip_request,
        "independently supplied lip context recognizes request but cannot fabricate native execution");
    for (unsigned branch : {0u, 2u, 6u}) {
        Harness h; h.admission.pose = SkatePose::manual; h.admission.observed_balance_branch = branch; h.poll(0);
        h.poll(17, {0x4000}); h.poll(34); out = h.poll(85, {0x4000});
        check(out.unsupported && h.session.diagnostic().dispatch[0].request.variant == (branch == 0 ? 22 : branch == 2 ? 42 : 51),
            "posture extra repeated press precedes generic branch matching");
        Harness left; left.admission.pose = SkatePose::manual; left.admission.observed_balance_branch = branch; left.poll(0);
        out = left.poll(17, {0, 0, 0, 255, 0});
        check(!out.unsupported&&!out.action.owned&&!out.authored_playback&&!left.session.diagnostic().dispatched,
            "balance LT reserves setup selection and never dispatches the retired branch-spin binding");
    }
}

void jump_release_metadata() {
    for (unsigned duration : {0u,5u,50u,199u,200u,250u}) for (bool nollie : {false,true}) for (bool rail : {false,true}) {
        Harness h; h.admission.nollie=nollie;
        if (rail) { h.admission.pose=SkatePose::grind; for(auto& gesture:h.prepared) gesture.context=GestureContext::from_grind; }
        h.poll(0); h.poll(10,{0x1000}); h.admission.nollie=!nollie;
        const auto out=h.poll(10+duration);
        check(out.jump.released && out.jump.setup_admitted && out.jump.nollie==nollie && out.jump.from_rail==rail,
            "release metadata preserves the admitted setup context and press stance");
        check(out.jump.pressed_at==10 && out.jump.released_at==10+duration && out.jump.charge_ms()==(duration>200?200:duration),
            "charge uses physical timestamps with a fixed200ms ceiling");
        check(!h.poll(300+duration).jump.released,"one physical release cannot manufacture a second launch token");
    }
    Harness lip;lip.admission.observed_lip=true;lip.poll(0);const auto no_lip_actor=lip.poll(10,{0x1000});
    check(no_lip_actor.unsupported && !no_lip_actor.phase && !no_lip_actor.authored_playback && !no_lip_actor.requested_id,
        "lip exit cannot substitute ordinary grounded authored setup without an admitted lip actor");
    Harness absent; absent.admission.authored=false;absent.poll(0);absent.poll(10,{0x1000});
    const auto out=absent.poll(60);
    check(out.jump.released && !out.jump.setup_admitted && !out.authored_playback && !out.requested_id,
        "missing setup assets preserve recognition without fabricating native launch admission");
    Harness blocked;blocked.poll(0);blocked.poll(10,{0x1000});blocked.admission.pose=SkatePose::air;blocked.admission.flip_ready=false;
    blocked.poll(20,{0x5000,-25000,0});const auto released=blocked.poll(30,{0x4000,-25000,0});
    check(released.jump.released && released.jump.setup_admitted && released.jump.charge_ms()==20,
        "a waiting flip cannot swallow physical release of an admitted setup");
    check(!blocked.poll(40).jump.released,"imperative release acknowledgment removes the blocked queued release");
}

void repeated_air_safety() {
    for(unsigned step:{17u,34u}) {
        InputSession session;InputAdmission a{};const auto prepared=catalog();
        a.gameplay=a.authored=a.action_fresh=a.inspected_stance=a.may_start=true;
        a.action_mode=ActionExperiment::classic;a.pose=SkatePose::air;a.catalog=prepared;
        unsigned dispatched{};
        const std::array<unsigned,3> times=step==17?std::array{153u,357u,561u}:std::array{170u,476u,578u};
        for(unsigned now=0;now<1000;now+=step) {
            a.tick=now/step;
            const auto buttons=static_cast<std::uint16_t>(((now>=150&&now<200)||(now>=350&&now<400)||(now>=550&&now<600))?0x4000:0);
            const auto out=session.poll(now,{buttons,static_cast<std::int16_t>(now>=100?-25000:0),0},0,0,a);
            const auto& d=session.diagnostic();
            for(std::size_t i=0;i<d.dispatched;++i) {
                const auto& event=d.dispatch[i];check(dispatched<times.size() && now==times[dispatched],
                    "identical physical traces preserve recognition separately from authored readiness at both cadences");
                const bool extra=dispatched==1;
                check(event.request.action==InputAction::flip && event.request.presses==(extra?2u:1u) &&
                    event.request.direction==4 && event.request.direction_inherited==extra,
                    "only an admitted parent extra inherits direction; fresh held-direction actions remain ordinary");
                check(extra ? event.disposition==InputDisposition::unsupported && out.unsupported && !out.requested_id :
                    event.disposition==InputDisposition::started && out.requested_id==2,
                    "unsupported repetition never substitutes a native identity or advances its parent table");
                ++dispatched;
            }
        }
        check(dispatched==3,"every physical air action has exactly one terminal dispatch disposition");
    }
}

void airborne_setup_eligibility() {
    Harness h;h.admission.pose=SkatePose::air;h.poll(0);
    const auto press=h.poll(10,{0x1000});
    check(!press.authored_playback && !press.requested_id && !press.phase,
        "a lingering ground admission deadline cannot start a grounded setup after observed takeoff");
    check(!h.poll(50,{0x1000}).authored_playback,"held airborne input cannot create a grounded setup later");
    const auto release=h.poll(80);
    check(release.jump.released && !release.jump.setup_admitted && !release.authored_playback,
        "physical release remains observable but cannot claim a native setup that was never admitted");
    h.admission.pose=SkatePose::riding;check(h.poll(100,{0x1000}).authored_playback,
        "a fresh grounded physical press can start the existing native setup");
}

void queued_grab_identity() {
    // F07/F10/I10: immutable recognized identity is distinct from live readiness.
    for (unsigned step : {17u,34u}) for (bool legacy_nollie : {false,true}) {
        Harness h; h.admission.pose=SkatePose::air;
        const auto poll=[&](std::uint64_t now,PhysicalInputSample physical) {
            h.admission.native_context={true,true,{1,1,1},now+1,now,false,true,1,0};
            return h.poll(now,physical);
        };
        poll(0,{});
        check(poll(step,{0x4000,-25000,0}).authored_playback,"queued Grab fixture has an existing Flip owner");
        h.admission.nollie=legacy_nollie;
        poll(2*step,{0x2000,-25000,0});
        check(h.session.pending_grab().action==InputAction::grab && !h.session.pending_grab().nollie,
            "legacy caller Nollie flags cannot substitute for actual selected launch provenance");
        const auto recognized=h.session.pending_grab();
        h.admission.nollie=!legacy_nollie;
        unsigned terminal{};
        for (unsigned now=3*step;now<1200;now+=step) {
            const auto out=poll(now,{0x2000,-25000,0});
            if(out.action.requested&&out.action.owned)check(out.action.trick==ArcadeTrick::basic_bs_grab,
                "a later launch-family change cannot relabel the queued basic Grab identity");
            const auto& diagnostic=h.session.diagnostic();
            for(std::size_t i=0;i<diagnostic.dispatched;++i) if(diagnostic.dispatch[i].request.action==InputAction::grab) {
                const auto& event=diagnostic.dispatch[i];
                check(event.request.nollie==recognized.nollie && event.request.input_sequence==recognized.input_sequence && event.request.recognized_at==2*step &&
                    event.disposition==InputDisposition::started,"queued Grab starts without identity or timestamp renewal after its prior Flip owner releases");
                ++terminal;
            }
        }
        check(terminal==1 && h.session.pending_grab().action==InputAction::none,"held Grab cannot replay the admitted queued request");
    }
}

void manual_exit_jump_ownership() {
    // D09/B01/B03/I13/I15: exercise the existing facade across actor handoff,
    // rather than infer a native hop from a separate release-metadata fixture.
    for(unsigned step:{17u,34u})for(bool nose:{false,true})for(bool pad:{false,true}) {
        Harness h;
        const auto physical=[&](std::uint16_t face,int sign) {
            return PhysicalInputSample{static_cast<std::uint16_t>(face | (pad?(sign>0?1u:sign<0?2u:0u):0u)),0,
                static_cast<std::int16_t>(pad?0:sign*25000)};
        };
        const int first=nose?-1:1;
        h.poll(0);h.poll(step,physical(0,first));h.poll(2*step);
        const auto entered=h.poll(3*step,physical(0,-first));
        check(entered.manual.owns && entered.right_y==(nose?20000:-20000),"human reversal enters the selected Manual/Nose owner");
        h.admission.pose=nose?SkatePose::nose_manual:SkatePose::manual;
        h.admission.nollie=nose;
        check(h.poll(4*step,physical(0,-first)).manual.owns,"independently admitted balance retains its owner");
        const auto setup=h.poll(5*step,physical(0x1000,-first));
        check(!setup.manual.owns && setup.authored_playback && setup.requested_id==(nose?16:1),"fresh A transfers input ownership from balance to the captured setup family");
        h.admission.nollie=!nose;
        const auto release=h.poll(6*step,physical(0,-first));
        check(release.jump.released && release.jump.setup_admitted && release.jump.nollie==nose &&
            release.jump.pressed_at==5*step && release.jump.released_at==6*step,"balance exit keeps physical release and original setup identity");
        h.admission.pose=SkatePose::air;
        for(unsigned now=7*step;now<30*step;now+=step) {
            const auto held=h.poll(now,physical(0,-first));
            check(!held.jump.released && !held.manual.owns,"held exit direction cannot recreate balance or replay the jump release");
        }
    }
}

// Production Session composition: these fixtures supply existing adapter data
// and fresh observations; requested IDs do not establish native occurrence.
using ConformanceRecord = void(*)(const char*,std::uint64_t,const NativeGesture::Output&,
    const UnifiedInput::Diagnostic&,const InputHistory&);
ConformanceRecord conformance_record{};
struct ConformanceSession {
    InputSession session; InputAdmission admission{};
    std::vector<PreparedGesture> prepared;
    std::uint64_t step{}, episode{1}; bool air{true}; const char* trace{"air-query"};
    ConformanceSession() {
        for (const auto& row : literal_trick_table) if (row.family==TrickFamily::flip && row.presses==1) {
            const auto id=native_flip_id(row.trick,false);
            prepared.emplace_back(id,false,GestureContext::ground,
                std::vector<AuthoredStickStep>{{0,0,-32767},{18,25000,28000},{21,0,0},{24,0,0}});
        }
        prepared.emplace_back(std::uint8_t{1},false,GestureContext::ground,
            std::vector<AuthoredStickStep>{{0,0,-32767},{18,25000,28000},{21,0,0},{24,0,0}});
        admission.gameplay=admission.authored=admission.action_fresh=admission.inspected_stance=true;
        admission.may_start=true;admission.action_mode=ActionExperiment::classic;admission.pose=SkatePose::air;
        admission.catalog=prepared;session.set_recognition_capture(true);
    }
    NativeGesture::Output poll(std::uint64_t now,PhysicalInputSample physical={}) {
        const bool next_air=admission.pose==SkatePose::air;
        if(next_air&&!air)++episode;air=next_air;
        admission.tick=now/17;
        admission.native_context={true,true,{1,1,1},++step,now,false,air,episode,episode};
        admission.native_context.flip.state=air?200u:100u;admission.native_context.flip.mode=1;
        const auto out=session.poll(now,physical,0,0,admission);
        if(conformance_record)conformance_record(trace,now,out,session.diagnostic(),session.history());
        return out;
    }
};
PhysicalInputSample conformance_direction(std::int16_t code,bool pad,std::uint16_t face=0) {
    std::uint16_t bits{};
    if(code==4||code==1||code==7)bits|=4;
    if(code==6||code==3||code==9)bits|=8;
    if(code==8||code==7||code==9)bits|=1;
    if(code==2||code==1||code==3)bits|=2;
    return {static_cast<std::uint16_t>(face|(pad?bits:0)),
        static_cast<std::int16_t>(pad?0:bits&4u?-25000:bits&8u?25000:0),
        static_cast<std::int16_t>(pad?0:bits&1u?25000:bits&2u?-25000:0)};
}
void production_air_query_matrix() {
    for(bool pad:{false,true})for(auto code:{7,9,1,3,8,2,4,6})
    for(bool held:{false,true})for(bool unrelated:{false,true})for(auto age:{499u,500u,501u}) {
        ConformanceSession h;h.trace=held?"held-direction":"released-direction";
        h.poll(0);h.poll(1,conformance_direction(static_cast<std::int16_t>(code),pad));
        if(!held)h.poll(2);
        if(unrelated)h.poll(3,conformance_direction(static_cast<std::int16_t>(held?code:0),pad,0x0100));
        const auto out=h.poll(age+1,conformance_direction(static_cast<std::int16_t>(held?code:0),pad,0x4000));
        const bool expected=held||(!unrelated&&age<500);
        const auto& d=h.session.diagnostic();
        check(d.recognition_count==1,
            "actual Session applies held/released direction windows and the press-only intervening barrier for every ordinary flip direction");
        if(expected) {
            const auto& request=d.recognition[0].request;
            const auto id=native_flip_id(air_selection(TrickFamily::flip,static_cast<std::int16_t>(code),1).trick,false);
            check(request.form==InputForm::ordinary && request.direction==code && request.presses==1 &&
                request.physical_pressed_at==age+1 && out.requested_id==id && out.authored_playback,
                "source row selection and existing native request ID remain distinct from native completion");
            bool consumed{};for(const auto& event:h.session.history().events())
                if(event.token==InputToken{InputSource::buttons,14,InputEdge::press})consumed=event.owners==InputConsumption::regular;
            check(consumed,"only successful ordinary Session matching commits its face category");
        } else check(out.requested_id==2&&d.recognition[0].request.form==InputForm::neutral_press,"expired direction falls back to the new physical neutral X press, never its stale variant");
    }
    for(auto age:{499u,500u,501u})for(bool released:{false,true}) {
        ConformanceSession h;h.trace="face-before-direction";
        h.admission.input_policy=InputPolicy::compatibility();
        h.poll(0);h.poll(1,{0x4000});
        if(released)h.poll(2);
        const auto out=h.poll(age+1,{static_cast<std::uint16_t>(released?0:0x4000),-25000});
        check((out.requested_id==2)==(age<500),"production held-face and compatibility released-face queries retain the original500ms direction window");
    }
    for(auto code:{4,6,8,2})for(auto age:{299u,300u,301u})for(bool pad:{false,true}) {
        ConformanceSession h;h.trace="directional-triple";
        h.poll(0);h.poll(10,conformance_direction(static_cast<std::int16_t>(code),pad));h.poll(20);
        h.poll(30,conformance_direction(static_cast<std::int16_t>(code),pad));
        const auto out=h.poll(age+10,conformance_direction(static_cast<std::int16_t>(code),pad,0x4000));
        const auto& d=h.session.diagnostic();check(d.recognition_count==1,"triple boundary always resolves exactly one installed air row");
        check((d.recognition[0].request.form==InputForm::repeated_direction)==(age<300),
            "strict300ms directional triple precedes its independently eligible ordinary fallback");
        check(age<300?out.unsupported&&!out.authored_playback:out.authored_playback,
            "unpublished directional-prefix actor remains unsupported while an ordinary native request can run");
    }
    for(auto cadence:{17u,34u})for(unsigned phase=0;phase<cadence;++phase)for(bool pad:{false,true}) {
        ConformanceSession h;h.trace="sample-phase";unsigned selected{};
        for(unsigned now=phase;now<700;now+=cadence) {
            const auto out=h.poll(now,conformance_direction(static_cast<std::int16_t>(now>=100?4:0),pad,
                static_cast<std::uint16_t>(now>=300&&now<400?0x4000:0)));
            selected+=out.requested_id==2;
        }
        check(selected==1,"every30/60Hz sample phase issues exactly one native request for a held direction and physical face press");
    }
}
void production_order_and_boundary_matrix() {
    for(auto cadence:{17u,34u})for(auto code:{4,6,8,2})for(bool simultaneous:{false,true}) {
        ConformanceSession h;h.trace="triple-tail-order";h.admission.input_policy=InputPolicy::compatibility();h.poll(0);
        h.poll(cadence,conformance_direction(static_cast<std::int16_t>(code),false));h.poll(2*cadence);
        if(!simultaneous) {
            h.poll(3*cadence,{0x0100});const auto early=h.poll(4*cadence,{0x4000});
            check(!early.authored_playback&&h.session.diagnostic().recognition_count==0,
                "an intervening press blocks the base released-pair row before the either-order triple completes");
        }
        const auto out=h.poll(5*cadence,conformance_direction(static_cast<std::int16_t>(code),false,0x4000));
        const auto& d=h.session.diagnostic();
        check(d.recognition_count==1&&d.recognition[0].request.form==InputForm::repeated_direction&&
            d.recognition[0].request.recognition->footprint.count==4&&out.unsupported&&!out.authored_playback,
            "actual Session ordered triple allows either terminal order or simultaneous tail, ignoring unrelated presses without inventing a native actor");
    }
    for(auto age:{332u,333u,334u})for(bool pad:{false,true}) {
        ConformanceSession h;h.trace="ground-triple-boundary";h.admission.pose=SkatePose::riding;
        h.poll(0);h.poll(10,conformance_direction(2,pad));h.poll(20);h.poll(30,conformance_direction(2,pad));
        const auto out=h.poll(age+10,conformance_direction(2,pad,0x0200));
        check((out.ground_turn.serial!=0)==(age<333),
            "published ground-turn triple uses its own strict333ms query, without borrowing the Manual55ms allowance");
    }
    for(auto cadence:{17u,34u}) {
        ConformanceSession h;h.trace="switch-busy-cancellation";h.admission.pose=SkatePose::riding;
        h.poll(0);h.poll(cadence,{0x1000});
        const auto request=h.poll(2*cadence,{0x1000,0,0,0,255});
        const auto& before=h.session.diagnostic();
        check(!request.action.owned&&before.recognition_count==1&&
            before.recognition[0].request.action==InputAction::switch_stance&&before.dispatched==1&&
            before.dispatch[0].disposition==InputDisposition::cancelled,
            "ground RT selects Switch and cannot interrupt an owned crouch or fall back to Revert");
        const auto next=h.poll(3*cadence,{0x1000,0,0,0,255});
        const auto& after=h.session.diagnostic();
        check(!next.action.owned&&after.dispatched==0,
            "held RT cannot replay the cancelled Switch command");
    }
}

void production_queue_and_release_matrix() {
    for(auto cadence:{17u,34u})for(bool land:{false,true}) {
        ConformanceSession h;h.trace="pending-readiness";h.admission.flip_ready=false;
        h.poll(0);h.poll(cadence,{0x4000,-25000});const auto original=h.session.diagnostic().recognition[0].request;
        h.poll(2*cadence,{0,-25000});h.poll(1000,{0,-25000});
        if(land)h.admission.pose=SkatePose::riding;
        h.admission.flip_ready=true;const auto out=h.poll(1000+cadence,{0,-25000});
        const auto& d=h.session.diagnostic();
        check(land?!out.requested_id:out.requested_id==2,"original queued flip has no invented readiness expiry, while landing cancels before actuation");
        check(land ? d.dispatched==0 : d.dispatched==1 && d.dispatch[0].request.recognized_at==original.recognized_at &&
            d.dispatch[0].request.first_input_at==original.first_input_at && d.dispatch[0].disposition==InputDisposition::started,
            "readiness preserves original identity; flight withdrawal clears pending work before dispatch without fabricating a callback receipt");
    }
    for(auto cadence:{17u,34u}) {
        ConformanceSession h;h.trace="held-grab-release";h.poll(0);
        const auto start=h.poll(cadence,{0x2000});check(start.action.owned&&start.action.trick==ArcadeTrick::basic_bs_grab,
            "default classic Session publishes the existing held basic primitive, not a named grab identity");
        check(h.poll(cadence+1000,{0x2000}).action.pad.right_trigger==255,"held primitive remains active without a second physical press");
        const auto release=h.poll(cadence+1100);
        check(release.action.owned&&release.action.pad.right_trigger==0,"physical release enters the existing neutral tail without claiming a reference minimum-init gate");
        check(!h.poll(cadence+1134).action.owned,"existing neutral tail releases channels at its fixed34ms boundary");
        check(!h.poll(cadence+1200).action.requested,"a released face cannot replay the primitive");
    }
    // A simultaneous match is separate from native channel readiness.
    ConformanceSession h;h.trace="simultaneous-queue";h.poll(0);h.poll(10,{0,-25000});
    const auto out=h.poll(20,{0x6000,-25000});const auto& d=h.session.diagnostic();
    check(d.recognition_count==2&&d.recognition[0].request.action==InputAction::flip&&d.recognition[1].request.action==InputAction::grab&&
        out.requested_id==2&&h.session.pending_grab().recognized_at==20,
        "the live Session recognizes independent simultaneous rows in table order while only the first actor starts");
    for(unsigned now=30;now<1000;now+=17)h.poll(now,{0,-25000});
    const auto later=h.poll(1000,{0,-25000});
    check(h.session.pending_grab().recognized_at==20&&!later.action.owned&&later.action.result==DispatchResult::unavailable,
        "released waiting primitive retains semantic intent but cannot invent its missing initialization/out actor");
}

void production_session_boundary_matrix() {
    for(auto cadence:{17u,34u})for(unsigned actor=0;actor<5;++actor)for(bool rollback:{false,true}) {
        ConformanceSession h;h.trace=rollback?"session-clock-rollback":"session-bail";
        h.admission.export_rail_requests=true;
        h.admission.pose=actor==1||actor==2||actor==3?SkatePose::air:SkatePose::riding;
        if(actor==4)h.admission.triggers=mock_landing_revert();
        const auto pose=h.admission.pose;
        const PhysicalInputSample commands[]{{0x1000},{0x4000,-25000},{0x2000},{0x8000},{0,0,0,0,255}};
        const auto physical=commands[actor];h.poll(1000);const auto start=h.poll(1000+cadence,physical);
        check(actor==0||actor==1?start.authored_playback:actor==3?start.rail.held:start.action.owned,
            "current Session endpoint starts before its independent bail or clock-loss boundary");
        const auto recognized=h.session.diagnostic().recognized;
        if(!rollback)h.admission.pose=SkatePose::bail;
        const auto stopped=h.poll(rollback?999:1000+2*cadence,physical);
        check(!stopped.authored_playback&&!stopped.action.owned&&!stopped.rail.held&&!stopped.command_busy,
            "bail and clock rollback withdraw supported actors before another native dispatch");
        check(h.session.diagnostic().recognition_count==0 && h.session.diagnostic().recognition_omitted==0 &&
            h.session.diagnostic().recognized==recognized,
            "a hard Session boundary cannot republish the preceding poll's recognition attempts");
        h.admission.pose=pose;const auto held=h.poll(1000+3*cadence,physical);
        check(!held.authored_playback&&!held.action.owned&&!held.rail.held,
            "hard-boundary held input is rebaselined without becoming a new command");
    }
}

struct ConformanceFacade {
    NativeInputState producer; NativeInputOwner owner{1,2,3,4,5}; ArcadeInput input{true};
    std::vector<PreparedGesture> prepared{catalog()}; unsigned cadence{17};const char* trace{"bound-facade"};bool flip_ready{true}, manual_ready{};
    std::uint32_t air_contacts{};NativeFlipSelection selection{true,-1};TriggerRouting triggers{};
    ConformanceFacade(){input.enable(true);input.set_recognition_capture(0,true);}
    NativeGesture::Output poll(std::uint64_t now,unsigned state,PhysicalInputSample physical={},bool publish=true) {
        if(publish) {
            NativeRequestSample sample{};sample.valid=true;sample.state=state;sample.crouch_mode=1;
            sample.words[1]=state==100?0xc000u:air_contacts;
            const auto frame=producer.observe(now,owner,sample,selection);
            input.publish_native_context(frame);input.publish_authority(now,frame.owner_generation,1,true);
        }
        const auto pose=state==200?SkatePose::air:state==401?SkatePose::grind:SkatePose::riding;
        const auto out=input.poll(0,now,physical.buttons,physical.x,physical.y,0,0,true,true,false,0,
            physical.lt>30||physical.rt>30,false,true,now/cadence,false,prepared,false,manual_ready,pose,
            false,false,false,false,flip_ready,false,physical.lt,physical.rt,ActionExperiment::classic,true,true,false,
            {},{},{},{},{},{},{},{},{},triggers);
        if(conformance_record)conformance_record(trace,now,out,*input.input_diagnostic(0),*input.history(0));
        return out;
    }
};
void entry_wallplant_air_followup() {
    for (unsigned cadence:{8u,17u,34u}) for (bool ready:{false,true}) {
        auto fixture=std::make_unique<ConformanceFacade>();auto& h=*fixture;h.cadence=cadence;
        h.poll(1000,200);
        check(h.poll(1000+cadence,200,{0x4000}).requested_id==2,
            "wallplant fixture begins with the production airborne kickflip");
        const auto now=1000+2*cadence;
        h.poll(now,200,{0x1000});
        const auto proof=h.input.native_context(now);
        const auto journal=h.input.history(0)->events();
        std::uint64_t sequence{};
        for (const auto& event:journal) if(event.token==InputToken{InputSource::buttons,12,InputEdge::press})sequence=event.sequence;
        const auto count=journal.size();const auto last=journal.back().sequence;
        check(sequence && h.input.authored_air_followup(now,proof)==2,
            "A request alone leaves the existing airborne flip lineage intact");
        for(unsigned bad=0;bad<9;++bad) {
            auto invalid=proof;auto when=now;auto identity=sequence;
            if(bad==0)invalid.valid=false;
            if(bad==1)++invalid.owner.core;
            if(bad==2)++invalid.owner_generation;
            if(bad==3)++invalid.airborne_episode;
            if(bad==4)++invalid.air_departure;
            if(bad==5)invalid.airborne=false;
            if(bad==6)when+=151;
            if(bad==7)identity=0;
            if(bad==8)identity=last+1;
            check(!h.input.acknowledge_wallplant_entry(when,invalid,identity,when),
                "unproven stale foreign or mismatched wallplant receipt cannot retire the actor");
            check(h.input.authored_air_followup(now,proof)==2,"invalid receipt preserves the first flip lineage");
        }
        check(h.input.acknowledge_wallplant_entry(now,proof,sequence,now),"authenticated same-flight entry retires old air intent once");
        check(!h.input.acknowledge_wallplant_entry(now,proof,sequence,now),"repeated receipt cannot retire another action");
        check(!h.input.authored_air_followup(now,proof) && h.input.history(0)->events().size()==count &&
            h.input.history(0)->events().back().sequence==last,
            "receipt preserves physical journal and does not create a native airborne trick");
        h.flip_ready=ready;
        auto out=h.poll(now+cadence,200,{0x4000});
        const auto& diagnostic=*h.input.input_diagnostic(0);
        check(diagnostic.recognition_count==1 && diagnostic.recognition[0].request.presses==1,
            "fresh post-rebound X is a separate flip, never the pre-wallplant double-flip child");
        check(!out.jump.setup_started && !out.jump.released && !out.native_flip_request,
            "post-rebound air gesture creates neither a second launch nor a ground-pop native bridge request");
        check(ready ? out.requested_id==2 : !out.requested_id,"post-rebound flip respects genuine native readiness");
        if(!ready) {
            h.flip_ready=true;out=h.poll(now+2*cadence,200,{0x4000});
            check(out.requested_id==2,"queued post-rebound flip starts once readiness returns without a new edge");
        }
        check(!h.input.acknowledge_wallplant_entry(now+2*cadence,proof,sequence,now+2*cadence),
            "old receipt cannot cancel the new post-rebound actor");
    }
}
void held_wallplant_entry_followup() {
    ArcadeInput input(true);input.enable(true);input.set_recognition_capture(0,true);
    NativeInputState tracker;const NativeInputOwner owner{1,2,3,4,5};const auto prepared=catalog();
    const auto publish=[&](std::uint64_t at,unsigned state) {
        NativeRequestSample sample{};sample.valid=true;sample.state=state;
        sample.crouch_mode=state==100?1u:2u;sample.words[1]=state==100?0x8000u:0;
        const auto frame=tracker.observe(at,owner,sample,{true,-1,0x1234},false,1.f/30);
        input.publish_native_context(frame);input.publish_authority(at,frame.owner_generation,1,true);
        return frame;
    };
    const auto poll=[&](std::uint64_t at,unsigned state,std::uint16_t buttons,bool holding) {
        publish(at,state);
        return input.poll(0,at,buttons,0,0,0,0,true,!holding,false,0,false,false,true,
            at/17,false,prepared,false,true,state==100?SkatePose::riding:SkatePose::air,
            false,false,false,false,true,false,0,0,ActionExperiment::classic,true,true,false);
    };
    poll(1000,201,0,false);
    check(poll(1017,201,0x4000,false).requested_id==2,"held-plant fixture owns initial airborne flip lineage");
    poll(1034,201,0x1000,false);const auto origin=input.native_context(1034);
    std::uint64_t edge{};
    for(const auto& event:input.history(0)->events())
        if(event.token==InputToken{InputSource::buttons,12,InputEdge::press})edge=event.sequence;
    check(edge&&input.authored_air_followup(1034,origin)==2,"entry requires existing physicalA and preserves prior flip until brake acknowledgment");
    const auto contact=publish(1067,100);
    const auto from=InputNativeContext::from_frame(origin);
    const auto to=InputNativeContext::from_frame(contact);
    for(unsigned fault=0;fault<9;++fault) {
        auto rejected=to;auto at=1067u;
        switch(fault) {
        case 0:++rejected.generations.owner;break;
        case 1:++rejected.generations.action;break;
        case 2:++rejected.airborne_episode;break;
        case 3:++rejected.air_departure;break;
        case 4:rejected.flip.id=2;break;
        case 5:++rejected.flip.object;break;
        case 6:rejected.flip.stance=0x20;break;
        case 7:at=1185;break;
        case 8:rejected.flip.state=103;break;
        }
        check(!wallplant_entry_lineage(from,rejected,at,at),"entry retirement rejects foreign stale competing or unrelated contact");
    }
    check(!input.acknowledge_wallplant_entry(1067,origin,edge+100,1067),"unrecorded input cannot borrow entry lineage");
    const auto journal_size=input.history(0)->events().size();
    check(input.acknowledge_wallplant_entry(1067,origin,edge,1067),"real native201 to100 entry retires lineage under original150ms lease");
    check(!input.acknowledge_wallplant_entry(1067,origin,edge,1067),"entry retirement is exactly once");
    check(input.history(0)->events().size()==journal_size,"entry retirement preserves physical journal");
    poll(1067,100,0x1000,true);poll(1100,100,0,true);
    const auto repeated=poll(1133,200,0x1000,true);
    check(!repeated.jump.setup_started&&!repeated.jump.released,"hold-era freshA does not create second launch");
    poll(1166,201,0x1000,true);poll(1199,201,0x1000,true);
    const auto release=poll(1232,201,0x1000,false);
    check(!release.jump.setup_started&&!release.jump.released&&!release.requested_id,
        "heldA across160ms release cannot synthesize a new action");
    check(!input.acknowledge_wallplant_entry(1232,origin,edge,1232),"expired original entry remains expired afterrelease");
    poll(1265,201,0,false);
    const auto followup=poll(1298,201,0x4000,false);
    const auto& diagnostic=*input.input_diagnostic(0);
    check(followup.requested_id==2&&diagnostic.recognition_count==1&&diagnostic.recognition[0].request.presses==1,
        "fresh currentAIR X after160ms is independent flip, not pre-wall doubleflip lineage");
    check(!followup.jump.setup_started&&!followup.jump.released&&!followup.native_flip_request,
        "fresh posthold flip uses no fallback Ollie or synthetic native launch");
    check(!input.acknowledge_wallplant_entry(1298,origin,edge,1298),"old entry cannot cancel fresh posthold actor");
}
void delayed_wallplant_entry_receipt() {
    ConformanceFacade h;h.poll(1000,200);h.poll(1017,200,{0x1000});
    const auto origin=h.input.native_context(1017);
    std::uint64_t edge{};
    for(const auto& event:h.input.history(0)->events())
        if(event.token==InputToken{InputSource::buttons,12,InputEdge::press})edge=event.sequence;
    h.poll(1100,200,{0x1000});h.poll(1166,200,{0x1000});
    // The real policy consumed at edge age149ms; input delivery acknowledges
    // later, without changing either recorded physical or native timestamp.
    const auto current=h.input.native_context(1166);
    check(!h.input.acknowledge_wallplant_entry(1183,origin,edge,1184),"future consumption timestamp is never historical authority");
    check(!h.input.acknowledge_wallplant_entry(1183,origin,edge,1016),"consumption cannot precede original native proof");
    check(!h.input.acknowledge_wallplant_entry(1183,origin,edge,1168),"event expired at consumption cannot retire via late receipt");
    check(h.input.acknowledge_wallplant_entry(1183,origin,edge,1166),"149ms consumed edge retires after150ms under authenticated active hold");
    check(h.input.native_context(1183).sampled_at==current.sampled_at&&origin.sampled_at==1017,
        "delayed retirement never renews current or original sample timestamps");
    check(!h.input.acknowledge_wallplant_entry(1183,origin,edge,1166),"delayed exact receipt remains once-only");
}
void grounded_manual_readiness_wait() {
    InputNativeContext context{true,true,{1,1,1},1,1000};
    context.flip.state = 101; context.flip.mode = 1;
    check(context.manual_ground_wait(1150) && !context.manual_ground_wait(1151),
        "ground recognition uses the original producer lease without renewing it");
    for (unsigned invalid = 0; invalid < 7; ++invalid) {
        auto rejected = context;
        if (invalid == 0) rejected.required = false;
        if (invalid == 1) rejected.valid = false;
        if (invalid == 2) rejected.flip.mode = 0;
        if (invalid == 3) rejected.flip.state = 103;
        if (invalid == 4) rejected.airborne = true;
        if (invalid == 5) rejected.rail_family = true;
        if (invalid == 6) rejected.generations.owner = 0;
        check(!rejected.manual_ground_wait(1000),
            "ground queue waiting requires a fresh positive owner and exact supported ground mode");
    }
    for (auto cadence : {17u, 34u}) for (bool pad : {false, true})
    for (bool nose : {false, true}) for (bool second_ready : {false, true}) {
        auto fixture = std::make_unique<ConformanceFacade>(); auto& h = *fixture;
        h.manual_ready = true; h.cadence = cadence;
        const auto first = conformance_direction(static_cast<std::int16_t>(nose ? 2 : 8), pad);
        const auto second = conformance_direction(static_cast<std::int16_t>(nose ? 8 : 2), pad);
        h.poll(1000, 100);
        const auto before = h.poll(1000 + cadence, 101, first);
        check(!before.manual.owns && !before.right_y,
            "known transitional ground records direction without actuating the native stick");
        h.poll(1000 + 2 * cadence, 101);
        const auto recognized_at = 1000 + 6 * cadence;
        const auto recognized = h.poll(recognized_at, second_ready ? 100u : 101u, second);
        const auto* diagnostic = h.input.input_diagnostic(0);
        check(diagnostic->recognition_count == 1 &&
            diagnostic->recognition[0].request.action == (nose ? InputAction::nose_manual : InputAction::manual) &&
            diagnostic->recognition[0].request.recognized_at == recognized_at,
            "the actual native-bound facade retains the first edge through grounded readiness delay");
        check(recognized.manual.owns == second_ready,
            "recognition alone cannot grant native output while transitional ground remains unready");
        if (!second_ready) {
            // Ground queue has no invented pair-window expiry after recognition.
            for (auto t = recognized_at + cadence; t < recognized_at + 500; t += cadence) h.poll(t,101);
            const auto waiting = h.poll(recognized_at + 500, 101);
            check(!waiting.manual.owns && !waiting.right_y,
                "ground pending intent waits beyond the pair window without native output");
            const auto delivered = h.poll(recognized_at + 500 + cadence, 100);
            check(delivered.manual.owns && delivered.right_y == (nose ? 20000 : -20000) &&
                delivered.manual.request_at == recognized_at + 500 + cadence,
                "fresh readiness starts the existing typed actuator and its delivery clock once");
        } else check(recognized.right_y == (nose ? 20000 : -20000),
            "first-edge readiness recovery retains existing manual and nose native polarity");
    }
    for (unsigned boundary = 0; boundary < 7; ++boundary) {
        auto fixture = std::make_unique<ConformanceFacade>(); auto& h = *fixture;
        h.manual_ready = true;
        h.poll(1000,100); h.poll(1017,101,{0,0,25000}); h.poll(1034,101);
        if (boundary == 0) h.input.enable(false);
        if (boundary == 1) ++h.owner.core;
        const auto stopped = h.poll(boundary == 2 ? 1200 : 1051,
            boundary == 3 ? 999u : boundary == 4 ? 401u : 101u,
            boundary == 5 ? PhysicalInputSample{0x2000} :
            boundary == 6 ? PhysicalInputSample{0,0,0,255,0} : PhysicalInputSample{}, boundary != 2);
        check(!stopped.manual.owns,"readiness waiting never overrides a lifecycle or physical conflict boundary");
        if (boundary == 0) h.input.enable(true);
        const auto second = h.poll(boundary == 2 ? 1217u : 1068u,100,{0,0,-25000});
        check(!second.manual.owns,"cancelled transitional input cannot reappear when native readiness returns");
    }
    for (unsigned boundary = 0; boundary < 8; ++boundary) {
        auto fixture = std::make_unique<ConformanceFacade>(); auto& h = *fixture;
        h.manual_ready = true;
        h.poll(1000,100); h.poll(1017,101,{0,0,25000}); h.poll(1034,101);
        h.poll(1051,101,{0,0,-25000});
        check(h.input.input_diagnostic(0)->recognition_count == 1,
            "cancellation negative begins with an actually recognized waiting ground request");
        if (boundary == 0) h.input.enable(false);
        if (boundary == 1) ++h.owner.core;
        const auto now = boundary == 2 ? 1202u : 1068u;
        const auto state = boundary == 3 ? 999u : boundary == 4 ? 200u : boundary == 5 ? 401u : 101u;
        h.poll(now,state,boundary == 6 ? PhysicalInputSample{0x2000} :
            boundary == 7 ? PhysicalInputSample{0,0,0,255,0} : PhysicalInputSample{},boundary != 2);
        if (boundary == 0) h.input.enable(true);
        const auto recovered = h.poll(now + 17,100,{0,0,-25000});
        check(!recovered.manual.owns,
            "owner loss stale producer OFF unknown departure rail and physical conflicts retire pending intent");
    }
    for (auto age : {219u,220u,275u,276u,449u,450u,451u}) {
        auto fixture = std::make_unique<ConformanceFacade>(); auto& h = *fixture;
        h.manual_ready = true;
        h.poll(1000,100); h.poll(1017,101,{0,0,25000}); h.poll(1034,101);
        for (auto t = 1051u; t < 1017+age; t += 17) h.poll(t,101);
        const auto out = h.poll(1017+age,100,{0,0,-25000});
        check(out.manual.owns == (age <= InputTiming::manual_throw_pair_ms),
            "ground readiness waiting retains the physical450ms reversal window");
    }
}
void manual_transition_continuity_negatives() {
    auto h_storage=std::make_unique<ConformanceFacade>();auto& h=*h_storage;
    h.poll(1000,100); h.poll(1017,100,{0,0,12800});
    const auto before=InputNativeContext::from_frame(h.input.native_context(1017));
    h.poll(1034,200,{0,0,12800});
    const auto after=InputNativeContext::from_frame(h.input.native_context(1034));
    check(after.ordinary_air_transition(before,1034),"one fresh same-owner ordinary takeoff preserves physical journal continuity");
    for(unsigned boundary=0;boundary<14;++boundary){
        auto rejected=after;
        if(boundary==0)rejected.required=false;
        if(boundary==1)rejected.valid=false;
        if(boundary==2)++rejected.generations.owner;
        if(boundary==3)++rejected.generations.action;
        if(boundary==4)++rejected.generations.contact;
        if(boundary==5)++rejected.airborne_episode;
        if(boundary==6)++rejected.air_departure;
        if(boundary==7)++rejected.flip.mode_generation;
        if(boundary==8)rejected.flip.state=999;
        if(boundary==9)rejected.rail_family=true;
        if(boundary==10)rejected.flip.stance|=0x40u;
        if(boundary==11)++rejected.flip.object;
        if(boundary==12)rejected.flip.id=2;
        if(boundary==13)rejected.physics_step=before.physics_step;
        check(!rejected.ordinary_air_transition(before,1034),
            "unknown owner state selector mode or hidden episode excursions cannot retain a first edge");
    }
    check(!after.ordinary_air_transition(before,1168),"transition continuity cannot renew the older native frame lease");
    for(unsigned boundary=0;boundary<4;++boundary){
        auto n_storage=std::make_unique<ConformanceFacade>();auto& n=*n_storage;n.manual_ready=true;n.poll(1000,100);n.poll(1017,100,{0,0,12800});
        if(boundary==0)++n.owner.core;
        if(boundary==1)n.poll(1034,999,{0,0,12800});
        if(boundary==2)n.poll(1034,401,{0,0,12800});
        if(boundary==3){n.poll(1034,200,{0,0,12800});n.poll(1051,100,{0,0,12800});}
        const auto out=n.poll(boundary==3?1068u:1051u,200,{0,0,-13057});
        // Observed ordinary landing/takeoff cycles retain real physical history;
        // unknown, owner and rail excursions do not.
        check(out.manual.owns==(boundary==3),"only positively observed ordinary transitions preserve an unfinished physical pair");
    }
    for(auto face:{std::uint16_t{0x2000},std::uint16_t{0x4000}}){
        auto n_storage=std::make_unique<ConformanceFacade>();auto& n=*n_storage;n.poll(1000,100);n.poll(1017,100,{face,-25000});n.poll(1034,100,{0,-25000});
        n.poll(1051,200,{0,-25000});const auto out=n.poll(1068,200,{face,-25000});
        const auto* d=n.input.input_diagnostic(0);
        check(d->recognition_count==1 && d->recognition[0].request.presses==1,
            "retained ground face cannot seed a repeated air action across takeoff");
        check(out.authored_playback||out.action.owned,"new air face remains independently eligible after ground-face retirement");
    }
}
void manual_context_window_contracts(){
 for(bool nose:{false,true})for(unsigned cadence:{17u,34u})for(bool ending_air:{false,true})for(unsigned age:{219u,220u,275u,276u,300u,399u,400u,449u,450u,451u}){
  auto fixture=std::make_unique<ConformanceFacade>();auto& h=*fixture;h.manual_ready=true;h.cadence=cadence;
  const short first=nose?-13057:12800,second=nose?12800:-13057;
  h.poll(1000,ending_air?100u:200u);h.poll(1017,ending_air?100u:200u,{0,0,first});
  for(auto now=1017+cadence;now<1017+age;now+=cadence)h.poll(now,200,{0,0,first});
  const auto out=h.poll(1017+age,ending_air?200u:100u,{0,0,second});
  const bool expected=ending_air ? age<InputTiming::manual_throw_pair_ms : age<=InputTiming::manual_throw_pair_ms;
  check(out.manual.owns==expected,"ground and air share450ms physical pairing without rewriting an existing edge");
  if(expected)check(out.manual.from_air==ending_air&&out.manual.recognized_at==1017+age,
       "cross-context recognition records its actual query context and immutable recognition time");
 }
}
void production_facade_matrix() {
    for(auto cadence:{17u,34u})for(unsigned actor=0;actor<5;++actor)for(unsigned boundary=0;boundary<5;++boundary) {
        auto h_storage=std::make_unique<ConformanceFacade>();auto& h=*h_storage;h.cadence=cadence;h.trace="bound-owner-lifecycle";
        if(actor==4)h.triggers=mock_landing_revert();
        const auto state=actor==1||actor==2||actor==3?200u:100u;
        const PhysicalInputSample commands[]{{0x1000},{0x4000,-25000},{0x2000},{0x8000},{0,0,0,0,255}};
        const auto physical=commands[actor];h.poll(1000,state);const auto start=h.poll(1000+cadence,state,physical);
        check(actor==0||actor==1?start.authored_playback:actor==3?start.rail.held:start.action.owned,
            "actual bound facade publishes jump/flip/basic-grab/rail and explicitly qualified touchdown Revert endpoints");
        auto now=1000+2*cadence;
        if(boundary==0)h.input.enable(false);
        if(boundary==1){auto menu=physical;menu.buttons|=0x10;h.poll(now,state,menu);}
        if(boundary==2)now=1000+cadence+151;
        if(boundary==3)++h.owner.core;
        const auto stopped=h.poll(now,boundary==4?999u:state,physical,boundary!=2);
        check(!stopped.authored_playback&&!stopped.action.owned&&!stopped.rail.held&&!stopped.command_busy,
            "OFF/menu/provider loss/native owner change/unknown state withdraws all currently published command owners");
        check(h.input.input_diagnostic(0)->recognition_count==0 && h.input.input_diagnostic(0)->recognition_omitted==0,
            "facade cancellation leaves no old current-poll recognition rows for a telemetry consumer");
        if(boundary==0)h.input.enable(true);
        now+=cadence;const auto held=h.poll(now,state,physical);
        check(!held.authored_playback&&!held.action.owned&&!held.rail.held,
            "restored actual facade baselines a held-through command rather than manufacturing a fresh press");
        h.poll(now+cadence,state);const auto rearmed=h.poll(now+2*cadence,state,physical);
        check(actor==0||actor==1?rearmed.authored_playback:actor==3?rearmed.rail.held:rearmed.action.owned,
            "a genuine release and fresh press rearm the supported endpoint through the actual native-bound caller");
    }
    for(auto cadence:{17u,34u}) {
        auto jump_storage=std::make_unique<ConformanceFacade>();auto& jump=*jump_storage;jump.cadence=cadence;jump.trace="bound-jump-release";
        jump.poll(1000,100);jump.poll(1000+cadence,100,{0x1000});
        const auto released=jump.poll(1000+2*cadence,200);
        check(released.jump.released&&released.jump.setup_admitted&&released.jump.pressed_at==1000+cadence&&
            released.jump.released_at==1000+2*cadence&&!released.jump.from_rail,
            "actual bound ordinary jump retains its admitted original press and physical release across takeoff");
        check(!jump.poll(1000+3*cadence,200).jump.released,"bound release is published once independently of the held setup actor");
        auto rail_storage=std::make_unique<ConformanceFacade>();auto& rail=*rail_storage;rail.cadence=cadence;rail.trace="bound-rail-handoff";
        rail.poll(1000,200);const auto ticket=rail.poll(1000+cadence,200,{0x8000});
        const auto pad=rail.input.sample_native_rail(ticket.rail,1000+cadence,true);
        check(ticket.rail.held&&pad.owns_right_stick&&!pad.button_mask,
            "actual generic rail ticket reaches the existing alignment adapter without claiming named grind identity");
        const auto release=rail.poll(1000+2*cadence,200);
        check(!release.rail.held&&release.rail.request.input_sequence==ticket.rail.request.input_sequence&&
            release.rail.request.physical_released_at==1000+2*cadence,
            "actual rail release preserves ticket identity and its independently observed physical edge");
        auto contact_storage=std::make_unique<ConformanceFacade>();auto& contact=*contact_storage;contact.cadence=cadence;contact.trace="bound-rail-exit-veto";
        contact.poll(1000,401);const auto exit=contact.poll(1000+cadence,401,{0x1000});
        check(!exit.jump.setup_started&&!exit.authored_playback&&!exit.requested_id&&exit.unsupported,
            "recognized rail A cannot borrow a ground recipe when the exact from-grind actor is absent");
        auto ground_storage=std::make_unique<ConformanceFacade>();auto& ground=*ground_storage;ground.cadence=cadence;ground.trace="bound-ground-turn";
        ground.poll(1000,100);ground.poll(1000+cadence,100,{0,0,-25000});
        ground.poll(1000+2*cadence,100);ground.poll(1000+3*cadence,100,{0,0,-25000});
        const auto turn=ground.poll(1000+4*cadence,100,{0x0200,0,-25000});
        check(turn.ground_turn.serial&&turn.ground_turn.requested_at==1000+4*cadence&&!turn.authored_playback&&!turn.action.owned,
            "active down/down/shoulder table publishes one typed ground-turn command through the bound facade");
    }
}

void auxiliary_mode_contract() {
    for(auto cadence:{17u,34u})for(auto mode:{ActionExperiment::off,ActionExperiment::observe,ActionExperiment::grabs,
        ActionExperiment::revert_frontside,ActionExperiment::revert_backside,ActionExperiment::classic}) {
        ConformanceSession h;h.admission.pose=SkatePose::riding;h.admission.action_mode=mode;
        const bool revert=mode==ActionExperiment::classic||mode==ActionExperiment::revert_frontside||mode==ActionExperiment::revert_backside;
        if(revert)h.admission.triggers=mock_landing_revert();
        h.poll(1000);const auto out=h.poll(1000+cadence,{0,0,0,0,255});
        check(out.action.owned==revert&&out.action.requested==revert&&out.action.consume_rt==revert,
            "RT ownership, recognition and physical masking use the same published action mode");
        check(h.session.diagnostic().recognition_count==(revert?1u:0u),
            "grab-only and observation modes do not publish a ground RT action table");
        for(const auto& event:h.session.history().events())if(event.token==InputToken{InputSource::triggers,1,InputEdge::press})
            check(event.owners==(revert?InputConsumption::trigger:0u),"qualified touchdown owns the trigger category; an unpublished RT table leaves its edge unconsumed");
        if(revert) {
            check(out.action.request_kind==(mode==ActionExperiment::revert_backside?4u:3u),
                "existing frontside/backside recipe selection remains separate from observed native identity");
            check(!h.poll(1000+cadence+1000,{0,0,0,0,255}).action.owned,
                "held RT cannot renew the existing bounded recipe lifetime");
        }
    }
    // The actual caller supports selecting this experiment only while disabled.
    for(auto cadence:{8u,17u,34u})for(auto mode:{ActionExperiment::grabs,ActionExperiment::classic,ActionExperiment::revert_backside})
    for(bool actuator:{false,true}) {
        NativeInputState producer;NativeInputOwner owner{1,2,3,4,5};auto input_storage=std::make_unique<ArcadeInput>(true);auto& input=*input_storage;
        unsigned switches{};
        const InputAdapter stance_change{&switches,[](void* context,const InputRequest& request) noexcept {
            if(request.action!=InputAction::switch_stance || request.trigger.owner!=TriggerOwner::switch_stance)
                return InputDisposition::unsupported;
            ++*static_cast<unsigned*>(context);return InputDisposition::started;
        }};
        input.enable(true);input.set_recognition_capture(0,true);
        const auto poll=[&](std::uint64_t now,std::uint8_t rt) {
            NativeRequestSample sample{};sample.valid=true;sample.state=100;sample.crouch_mode=1;sample.words[1]=0xc000;
            const auto frame=producer.observe(now,owner,sample,{true,-1});
            input.publish_native_context(frame);input.publish_authority(now,frame.owner_generation,1,true);
            return input.poll(0,now,0,0,0,0,0,true,true,false,0,rt>30,false,false,now/cadence,false,{},false,false,
                SkatePose::riding,false,false,false,false,true,false,0,rt,mode,true,true,false,
                {},{},{},{},{},{},{},{},{},{},actuator?stance_change:InputAdapter{});
        };
        poll(1000,0);const auto out=poll(1000+cadence,255);
        const bool enabled=mode!=ActionExperiment::grabs;
        check(!out.action.owned&&!out.action.requested&&out.action.consume_rt==enabled&&switches==(enabled&&actuator?1u:0u)&&
            input.input_diagnostic(0)->recognition_count==(enabled?1u:0u),
            "ordinary ground RT cannot start a hidden Revert, including when its stance actuator is unavailable");
        const auto dispatched=switches;
        actuator=true;
        const auto held=poll(1000+2*cadence,255);
        check(!held.action.owned&&!held.action.requested&&switches==dispatched,
            "an unsupported ground RT stays consumed if an actuator later becomes available while held");
    }
}

void auxiliary_release_handoff_contract() {
    for(bool cancel:{false,true}) {
        ConformanceSession h;h.poll(0);check(h.poll(10,{0x2000}).action.owned,"known held primitive starts before a physical release handoff");
        check(h.poll(20).action.pad.right_trigger==0,"release enters the existing software neutral tail");
        const auto blocked=h.poll(30,{0x2000});
        const auto original=h.session.pending_grab();
        check(original.action==InputAction::grab&&original.physical_pressed_at==30&&original.recognized_at==30&&
            blocked.action.owned&&blocked.action.pad.right_trigger==0,
            "a real repress during neutral retains its own edge while the old actor still owns release");
        if(cancel)h.admission.external_owner=true;
        const auto next=h.poll(54,{0x2000});
        if(cancel) {
            check(!next.action.owned&&h.session.pending_grab().action==InputAction::none,
                "known competing ownership cancels both release and queued repress without a stale handoff");
            h.admission.external_owner=false;
            check(!h.poll(60,{0x2000}).action.owned,"held input through cancellation cannot revive the withdrawn repress");
            h.poll(70);check(h.poll(80,{0x2000}).action.owned,"fresh release/press rearms after ownership cancellation");
        } else {
            const auto& d=h.session.diagnostic();
            check(next.action.owned&&next.action.pad.right_trigger==255&&d.dispatched==1&&
                d.dispatch[0].request.recognized_at==original.recognized_at&&
                d.dispatch[0].request.physical_pressed_at==original.physical_pressed_at,
                "known software release completion admits the original queued repress once, without retimestamping");
            h.poll(100);check(!h.poll(134).action.owned,"second release independently finishes its own software neutral tail");
        }
    }
    ConformanceSession h;h.admission.pose=SkatePose::riding;h.admission.triggers=mock_landing_revert();h.poll(0);
    check(h.poll(10,{0,0,0,0,255}).action.owned,"explicit touchdown RT begins one existing native recipe request");
    check(h.poll(20).action.owned,"RT is a press request; physical release alone does not cancel an admitted recipe");
    h.poll(30,{0,0,0,0,255});const auto& waiting=h.session.diagnostic();
    check(waiting.recognition_count==1&&waiting.recognition[0].request.recognized_at==30,
        "a second genuine RT edge is distinct from a held repeat while the first actor is busy");
    h.poll(40,{0,0,0,0,255});
    check(h.session.diagnostic().dispatched==1&&h.session.diagnostic().dispatch[0].disposition==InputDisposition::expired,
        "existing bounded RT handoff expiry cannot renew the already active recipe");
    check(!h.poll(1010,{0,0,0,0,255}).action.owned,"repeated RT cannot extend the first bounded ownership window");
    check(!h.poll(1030,{0,0,0,0,255}).action.requested,"held RT does not recreate an expired pending request");
    h.poll(1040);check(h.poll(1050,{0,0,0,0,255}).action.owned,"release and fresh press after completion starts one new recipe");
}

void native_pending_and_active_flights(){
    for(auto cadence:{17u,34u})for(bool grab:{false,true})for(bool transition:{false,true})
    for(bool release:{false,true})for(std::uint64_t delay:{201u,701u,2001u}){
        auto fixture=std::make_unique<ConformanceFacade>();auto& h=*fixture;h.cadence=cadence;h.flip_ready=false;
        h.trace=transition?"pending-state-transition":"pending-continuity";
        const auto face=static_cast<std::uint16_t>(grab?0x2000u:0x4000u);
        const auto held=static_cast<std::uint16_t>(face|(grab?0x1000u:0u));
        h.poll(1000,200);
        const auto recognized_at=1000+cadence;
        const auto initial=h.poll(recognized_at,200,{held,-25000});
        const auto* diagnostic=h.input.input_diagnostic(0);
        const auto action=grab?InputAction::grab:InputAction::flip;
        const InputRequest* request{};
        for(std::size_t i=0;i<diagnostic->recognition_count;++i)
            if(diagnostic->recognition[i].request.action==action)request=&diagnostic->recognition[i].request;
        check(request && request->unbounded && request->generation_mask==5 && request->recognized_at==recognized_at,
            "actual native-bound ordinary air requests are unbounded and retain owner/action correlation");
        const auto original=*request;
        check(!initial.authored_playback && !initial.action.owned,"recognized waiting work owns no active native channels");
        bool cancelled{};
        for(auto now=recognized_at+cadence;now<recognized_at+delay;now+=cadence){
            const auto buttons=release?static_cast<std::uint16_t>(grab?0x1000u:0u):held;
            const auto waiting=h.poll(now,transition?201u:200u,{buttons,-25000});
            check(!waiting.authored_playback && !waiting.action.owned,"waiting work cannot turn age or a held input into native readiness");
            const auto* current=h.input.input_diagnostic(0);
            for(std::size_t i=0;i<current->dispatched;++i)if(current->dispatch[i].request.action==action){
                const auto& event=current->dispatch[i];
                check(transition && !cancelled && event.disposition==InputDisposition::cancelled &&
                    event.request.recognized_at==original.recognized_at && event.request.generations==original.generations,
                    "same-flight state transition reports original pending identity cancelled by changed action generation");
                cancelled=true;
            }
        }
        h.flip_ready=true;
        const auto ready=h.poll(recognized_at+delay,transition?201u:200u,{release?std::uint16_t{0}:face,-25000});
        const bool starts=!transition && !(grab && release);
        check((grab?ready.action.owned:ready.authored_playback)==starts,
            "delayed readiness has no invented200ms expiry; a retired generation or unsupported released grab cannot start");
        const auto* current=h.input.input_diagnostic(0);
        if(starts)check(current->dispatched==1 && current->dispatch[0].disposition==InputDisposition::started &&
            current->dispatch[0].request.recognized_at==original.recognized_at &&
            current->dispatch[0].request.physical_pressed_at==original.physical_pressed_at,
            "fresh readiness dispatches the immutable original request beyond query and preparation windows");
        if(grab && release && !transition)check(ready.action.requested && ready.action.result==DispatchResult::unavailable,
            "released waiting grab retains semantic intent but explicitly lacks native minimum-init/out execution");
        check(cancelled==transition,"200to201 changes pending action authority even while the physical flight remains continuous");
        if(transition){
            check(!h.poll(recognized_at+delay+cadence,201,{release?std::uint16_t{0}:face,-25000}).command_busy,
                "generation-cancelled held face cannot resurrect its old pending command");
            h.poll(recognized_at+delay+2*cadence,201);
            const auto fresh=h.poll(recognized_at+delay+3*cadence,201,{face,-25000});
            check(grab?fresh.action.owned:fresh.authored_playback,"genuine release and repress rearms within the current verified air state");
        }
    }
    for(auto cadence:{17u,34u})for(bool selection_change:{false,true}){
        auto fixture=std::make_unique<ConformanceFacade>();auto& h=*fixture;h.cadence=cadence;h.flip_ready=false;h.trace="pending-native-authority";
        h.poll(1000,200);h.poll(1000+cadence,200,{0x4000,-25000});
        const auto before=h.input.native_context(1000+cadence);
        if(selection_change)h.selection.id=2;else h.air_contacts=0x4000;
        h.poll(1000+2*cadence,200,{0x4000,-25000});
        const auto after=h.input.native_context(1000+2*cadence);
        const auto* diagnostic=h.input.input_diagnostic(0);
        check(before.airborne_episode==after.airborne_episode && before.air_departure==after.air_departure &&
            (before.action_generation!=after.action_generation)==selection_change &&
            (before.contact_generation!=after.contact_generation)==!selection_change,
            "native producer distinguishes selection authority from same-flight wheel contact changes");
        check(selection_change?diagnostic->dispatched==1 && diagnostic->dispatch[0].disposition==InputDisposition::cancelled:
            diagnostic->dispatched==0,"pending requests bind action authority without treating every wheel change as action cancellation");
        h.flip_ready=true;
        if(selection_change)h.selection.id=-1;
        const auto ready=h.poll(1000+3*cadence,200,{0x4000,-25000});
        check(ready.authored_playback==!selection_change,"fresh readiness preserves wheel-only pending work but cannot revive retired selection authority");
    }
    for(auto cadence:{17u,34u})for(bool grab:{false,true}){
        auto fixture=std::make_unique<ConformanceFacade>();auto& h=*fixture;h.cadence=cadence;h.poll(1000,200);
        const auto face=static_cast<std::uint16_t>(grab?0x2000u:0x4000u);
        const auto started=h.poll(1000+cadence,200,{face,-25000});
        check(grab?started.action.owned:started.authored_playback,"active-flight control starts a supported existing adapter");
        const auto before=h.input.native_context(1000+cadence);
        const auto continued=h.poll(1000+2*cadence,201,{face,-25000});
        const auto after=h.input.native_context(1000+2*cadence);
        check(before.airborne_episode==after.airborne_episode && before.air_departure==after.air_departure &&
            before.action_generation!=after.action_generation && (grab?continued.action.owned:continued.authored_playback),
            "active channels follow continuous flight identity across200to201 independently of pending action-generation cancellation");
        const auto departed=h.poll(1000+3*cadence,100,{face,-25000});
        check(!departed.authored_playback && !departed.action.owned,"actual native departure retires the old active flight channels");
    }
}

}
void native_revert_stances() {
 for(bool mirrored:{false,true})for(short x:{short{-25000},short{25000}}) {
  Harness h;NativeInputState producer;NativeInputOwner owner{1,2,3,4,5};NativeRequestSample raw{};
  raw.valid=true;raw.state=100;raw.crouch_mode=1;raw.words[1]=0xc000;
  h.admission.inspected_stance=false;h.admission.mirror_x=mirrored;h.admission.triggers=mock_landing_revert();
  auto poll=[&](std::uint64_t now,unsigned state,unsigned rt){
   raw.state=state;raw.words[0]=mirrored?0u:0x20u;
   auto f=producer.observe(now,owner,raw,{true,-1});
   h.admission.native_context=InputNativeContext::from_frame(f);h.admission.action_fresh=state==100;
   return h.poll(now,{0,x,0,0,static_cast<std::uint8_t>(rt)});
  };
  poll(1000,100,0);auto out=poll(1017,100,255);
  check(out.action.owned,"valid native stance does not require a particular stance bit value");
  out=poll(1047,101,255);
  check(out.action.owned && (out.action.pad.left_x>0)==((x>0)!=mirrored),"native101 continues the existing mirrored FS/BS recipe");
  for(unsigned t=1064;t<2017;t+=17)poll(t,101,255);
  check(!poll(2017,100,255).action.owned,"revert ownership expires without extending the recipe");
  check(!poll(2034,100,255).action.owned,"held RT cannot repeat");
  poll(2051,100,0);check(poll(2068,100,255).action.owned,"released RT rearms a successive revert");
  poll(2400,101,0);check(!poll(2417,101,255).action.owned,"transitional slide does not admit a new revert");
 }
}
void established_manual_revert_retains_pressure() {
 for(bool nose:{false,true})for(unsigned cadence:{8u,17u,33u}) {
  Harness h;NativeInputState producer;NativeInputOwner owner{1,2,3,4,5};NativeRequestSample raw{};
  raw.valid=true;raw.crouch_mode=1;
  auto poll=[&](std::uint64_t now,unsigned state,short y=0,unsigned rt=0) {
   const bool established=now>=1000 && state==100 && now<1200;
   raw.state=state;raw.words[1]=established?(nose?0x8000u:0x4000u):0xc000u;
   const auto f=producer.observe(now,owner,raw,{true,-1},false,0,{true,now>=1800});
   h.admission.native_context=InputNativeContext::from_frame(f);
   h.admission.balance_generations=h.admission.native_context.generations;
   h.admission.manual_balance_admitted=established;
   h.admission.pose=established?(nose?SkatePose::nose_manual:SkatePose::manual):SkatePose::riding;
   h.admission.manual_safe=h.admission.action_fresh=state==100;
   h.session.observe_manual_transition(h.admission.native_context);
   return h.poll(now,{0,0,y,0,static_cast<std::uint8_t>(rt)});
  };
  poll(900,100);poll(920,100,static_cast<short>(nose?-25000:25000));
  check(poll(940,100,static_cast<short>(nose?25000:-25000)).manual.owns,"physical pair begins the manual before revert");
  check(poll(1000,100).manual.confirmed,"original contact confirms the owned manual");
  check(poll(1100,100,0,255).action.owned,"verified manual starts RT");
  for(unsigned now=1200;now<1800;now+=cadence) {
   const auto out=poll(now,101);
   check(out.manual.owns && out.manual.request==(nose?1:-1),
    "native revert retains the manual actuator beyond the ordinary150ms contact timeout");
   check(out.right_y==(nose?20000:-20000),"native revert preserves original partial pressure");
  }
  const auto returned=poll(1800,100);
  check(returned.manual.owns && !returned.manual.confirmed,"return renews delivery while awaiting genuine successor contact");
  // Without successor contact, the transition lease must still expire.
  check(!poll(3001,100).manual.owns,"missing successor cannot retain manual pressure indefinitely");
 }
}
void manual_revert_publication_deadline() {
 for(bool nose:{false,true})for(unsigned lag:{0u,17u,33u})
 for(unsigned delay:{0u,1u,8u,16u,17u,33u,34u,149u,150u,151u}) {
  Harness h;NativeInputState producer;NativeInputOwner owner{1,2,3,4,5};NativeRequestSample raw{};
  raw.valid=true;raw.state=100;raw.crouch_mode=1;raw.words[1]=0xc000u;
  const auto native=[&](std::uint64_t at){h.admission.native_context=InputNativeContext::from_frame(producer.observe(at,owner,raw,{true,-1}));};
  native(900);h.admission.balance_generations=h.admission.native_context.generations;h.poll(900);
  native(920);h.poll(920,{0,0,static_cast<short>(nose?-25000:25000)});
  native(940);h.poll(940,{0,0,static_cast<short>(nose?25000:-25000)});
  raw.words[1]=nose?0x8000u:0x4000u;native(1000);
  h.admission.pose=nose?SkatePose::nose_manual:SkatePose::manual;
  h.admission.balance_generations=h.admission.native_context.generations;
  const auto established=h.poll(1000);
  check(established.manual.owns&&established.manual.confirmed,"deadline fixture establishes physical Manual authority");
  h.session.set_recognition_capture(true);
  raw.words[1]=0xc000u;native(1100-lag); // Native contact moves before its client publication.
  h.admission.manual_balance_admitted=false;
  const auto waiting=h.poll(1100,{0,0,0,0,255});
  const auto& captured=h.session.diagnostic();
  check(waiting.manual.owns&&!waiting.action.owned&&captured.recognition_count==1,
        "established Manual holds RS while the captured RT awaits fresh correlation");
  const auto request=captured.recognition[0].request;
  check(request.manual_direction==(nose?1:-1)&&request.manual_request_at==established.manual.request_at&&
        request.physical_pressed_at==1100&&request.input_sequence&&request.deadline==1250-lag&&
        request.inclusive_deadline&&request.generation_mask==7,
        "Manual RT preserves physical edge and exact origin, capped by original native evidence lease");
  if(delay>1){native(1101);h.poll(1101,{0,0,0,0,255});}
  // New current evidence may authorize delivery, but never renew the original deadline.
  native(1100+delay);h.admission.balance_generations=h.admission.native_context.generations;
  h.admission.manual_balance_admitted=true;
  const auto admitted=h.poll(1100+delay,{0,0,0,0,255});
  const bool expected=delay+lag<=InputTiming::native_sample_lease_ms;
  check(admitted.action.owned==expected,"Manual publication wait respects cadence gaps and exact inclusive native lease bound");
  const auto& dispatched=h.session.diagnostic();
  if(dispatched.dispatched!=1 || dispatched.dispatch[0].request!=request ||
     dispatched.dispatch[0].disposition!=(expected?InputDisposition::started:InputDisposition::expired))
   std::cerr<<"manual RT nose="<<nose<<" lag="<<lag<<" delay="<<delay<<" count="<<dispatched.dispatched
       <<" same="<<(dispatched.dispatch[0].request==request)<<" disposition="<<static_cast<unsigned>(dispatched.dispatch[0].disposition)<<'\n';
  check(dispatched.dispatched==1&&dispatched.dispatch[0].request==request&&
        dispatched.dispatch[0].disposition==(expected?InputDisposition::started:InputDisposition::expired),
        "waiting polls and newer observations cannot replace recognition identity or extend RT expiry");
  check(!h.poll(1101+delay,{0,0,0,0,255}).action.requested,"held RT cannot replay a dispatched or expired Manual edge");
 }
 for(bool nose:{false,true})for(unsigned fault=0;fault<11;++fault) {
  Harness h;NativeInputState producer;NativeInputOwner owner{1,2,3,4,5};NativeRequestSample raw{};
  raw.valid=true;raw.state=100;raw.crouch_mode=1;raw.words[1]=0xc000u;
  const auto native=[&](std::uint64_t at){h.admission.native_context=InputNativeContext::from_frame(producer.observe(at,owner,raw,{true,-1}));};
  native(900);h.poll(900);native(920);h.poll(920,{0,0,static_cast<short>(nose?-25000:25000)});
  native(940);h.poll(940,{0,0,static_cast<short>(nose?25000:-25000)});
  raw.words[1]=nose?0x8000u:0x4000u;native(1000);
  h.admission.pose=nose?SkatePose::nose_manual:SkatePose::manual;
  h.admission.balance_generations=h.admission.native_context.generations;
  if(fault==9)h.admission.manual_balance_admitted=false;
  const auto established=h.poll(1000);
  h.session.set_recognition_capture(true);
  raw.words[1]=0xc000u;native(1100);h.admission.manual_balance_admitted=false;
  h.poll(1100,{0,0,0,0,255});
  if(fault==9) {
   const auto& diagnostic=h.session.diagnostic();
   check(diagnostic.recognition_count==0,
         "unconfirmed Manual cannot select Pivot or borrow the ground Switch command");
  }
  if(fault==0)++owner.rig;
  if(fault==1)raw.words[1]=nose?0x8000u:0x4000u;
  if(fault==2)raw.state=101;
  if(fault==3)h.admission.pose=SkatePose::riding;
  if(fault==4)h.admission.external_owner=true;
  if(fault==5)h.admission.action_mode=ActionExperiment::off;
  if(fault==7 || fault==8) {
   h.session.cancel_manual();
   if(fault==8) {
    auto replacement=established.manual;++replacement.request_at;
    h.session.resume_manual_episode(replacement,h.admission.native_context);
   }
  }
  if(fault==10) {
   const auto hop=h.poll(1108,{classic_a,0,0,0,255});
   check(hop.jump.setup_started&&hop.authored_playback&&!hop.action.owned,
         "fresh A cancels a waiting Manual RT and immediately starts the ordinary owned pop");
  }
  if(fault!=6)native(1117);
  h.admission.balance_generations=h.admission.native_context.generations;h.admission.manual_balance_admitted=true;
  const auto at=fault==6?1251u:1117u;
  const auto refused=h.poll(at,{static_cast<std::uint16_t>(fault==10?classic_a:0),0,0,0,255});
  check(!refused.action.owned,
        "pending RT rejects changed native identity, exit, conflicts, stale evidence or replaced/unconfirmed Manual authority");
  if(fault==10) {
   check(refused.authored_playback&&!refused.action.requested,
         "returned balance correlation cannot revive RT or steal the newer A owner");
   const auto release=h.poll(1134);
   check(release.jump.released&&release.jump.setup_admitted&&!release.action.owned,
         "pending RT cancellation preserves the matching physical A release");
  }
 }
}
void native_manual_revert_links() {
 for(bool nose:{false,true})for(bool initial_fakie:{false,true})for(unsigned fault=0;fault<9;++fault) {
  Harness h;NativeInputState producer;NativeInputOwner owner{1,2,3,4,5};NativeRequestSample raw{};
  raw.valid=true;raw.crouch_mode=1;raw.words[1]=nose?0x8000u:0x4000u;
  auto poll=[&](std::uint64_t now,unsigned state,unsigned rt,bool switched){
   if(fault==3 && state==101)state=100; // Missing native transition, even if RT playback ran.
   raw.state=state;raw.words[0]=(switched || (fault==7 && now>=1834))?0x20u:0u;
   auto f=producer.observe(now,owner,raw,{true,-1},false,0,{fault!=8,initial_fakie!=(fault!=7 && now>=1834 && state==100)});
   h.admission.native_context=InputNativeContext::from_frame(f);
   h.admission.balance_generations=h.admission.native_context.generations;
   h.admission.manual_balance_admitted=state==100&&now<1300&&fault!=1;
   h.admission.pose=state==100&&now<1300?(nose?SkatePose::nose_manual:SkatePose::manual):SkatePose::riding;
   h.admission.action_fresh=state==100;h.admission.manual_safe=state==100;
   if(fault!=2)h.session.observe_manual_transition(h.admission.native_context);
   return h.poll(now,{0,0,0,0,static_cast<std::uint8_t>(rt)});
  };
  poll(1000,100,0,false);auto out=poll(1017,100,255,false);
  check(out.action.owned==(fault!=1),"only independently admitted Manual/Nose may transfer ownership to RT");
  if(fault==1)continue;
  check(h.session.pending_manual_revert(1017,h.admission.native_context),"admitted manual RT holds a bounded pending transition without claiming success");
  if(fault==6)h.admission.action_mode=ActionExperiment::off;
  poll(1100,101,0,false);poll(1200,101,0,false);poll(1300,101,0,false);
  if(fault==6)check(!h.session.pending_manual_revert(1300,h.admission.native_context),"action-mode cancellation cannot retain pending combo authority");
  if(fault==4)++owner.core;
  for(unsigned t=1317;t<1800;t+=17)poll(t,101,0,false);
  out=poll(fault==5?2600u:1834u,100,0,false);
  if(fault!=5)for(unsigned t=1851;t<2200;t+=17)out=poll(t,100,0,false);
  check(out.manual.owns==(fault==0),"manual handoff requires native transition, changed corroborated fakie state, same owner and bounded grace; leading foot need not change");
  if(fault==0)check(out.manual.request==(nose?1:-1)&&out.right_y==(nose?20000:-20000)&&!out.manual.confirmed,
   "handoff preserves original partial native RS without fabricating contact or balance confirmation");
 }
 for(bool nose:{false,true}) {
  ComboSession combo(native_combo_tuning());
  const auto first=nose?SkatePose::nose_manual:SkatePose::manual;
  const auto other=nose?SkatePose::manual:SkatePose::nose_manual;
  combo.step(first,.017f,0);combo.step(first,.017f,0,true);
  check(combo.model().state().combo_active&&combo.model().state().revert_pending,"native revert from manual opens existing bounded link grace");
  combo.step(SkatePose::riding,.2f,0);combo.step(other,.2f,0);
  check(combo.model().state().combo_active&&combo.model().state().balance_kind==BalanceKind::manual&&!combo.model().state().revert_pending,
    "independently observed opposite manual consumes revert grace without banking");
  combo.step(other,.017f,0,true);combo.step(SkatePose::riding,.2f,0);combo.step(first,.2f,0);
  check(combo.model().state().combo_active&&!combo.failed_section(),"both directions can chain twice in one combo");
  combo.step(SkatePose::bail,.017f,0);check(!combo.model().state().combo_active,"native bail still fails a linked manual combo");
 }
}

void landing_revert_manual_preparation() {
 for(bool nose:{false,true})for(unsigned channel:{0u,1u})for(unsigned cadence:{8u,17u,33u})for(unsigned physical_successor:{0u,1u,2u})for(bool held_throw:{false,true}) {
  Harness h;
  h.admission.manual_balance_admitted=false;
  h.admission.triggers={nullptr,[](void*,const TriggerPress& press,const InputNativeContext&,std::uint64_t) noexcept {
   return press.context==InputContext::ground?TriggerDecision{TriggerOwner::landing_revert,press.press.at+1,true}:TriggerDecision{};
  }};
  std::uint64_t step=0;
  auto poll=[&](unsigned tick,unsigned state,short y=0,bool trigger=false,bool admitted=true) {
   const auto now=1000+cadence*tick;
   auto& n=h.admission.native_context;
   n={true,true,{1,1,state==101?2u:step>3?3u:1u},++step,now};
   n.flip={true,-1,100,state,1,0,step,1,1};
   n.contacts_known=true;n.contacts=0xc000u;
   h.admission.manual_balance_admitted=physical_successor && tick>=30;
   const bool observed_nose=nose!=(physical_successor==2);
   h.admission.pose=h.admission.manual_balance_admitted?(observed_nose?SkatePose::nose_manual:SkatePose::manual):SkatePose::riding;
   if(h.admission.manual_balance_admitted){n.contacts=observed_nose?0x8000u:0x4000u;n.generations.contact=2;}
   h.admission.balance_generations=n.generations;
   h.admission.manual_safe=state==100 && admitted;h.admission.manual_prepare=state==101;
   return h.poll(now,{0,static_cast<short>(held_throw&&y?-21000:0),y,static_cast<std::uint8_t>(trigger&&channel==0?255:0),
                           static_cast<std::uint8_t>(trigger&&channel==1?255:0)});
  };
  poll(0,100);
  check(poll(1,100,0,true).action.owned,"qualified LT/RT landing edge starts the existing Revert");
  poll(2,101);
  poll(3,101,static_cast<short>(nose?-25000:25000));
  poll(4,101);
  const auto prepared=poll(5,101,static_cast<short>(nose?25000:-25000));
  check(prepared.action.pad.owns_right_stick && prepared.action.pad.right_y==(nose?20000:-20000),
        "a recognized successor prepares partial native RS before landing Revert returns to100");
  check(!prepared.manual.owns && !prepared.manual.confirmed && prepared.manual.preparation,
        "Revert preparation neither confirms balance nor fabricates a Manual actuator");
  check(h.session.pending_manual().action==(nose?InputAction::nose_manual:InputAction::manual),
        "preparation retains the original queued Manual recognition for normal admission");
  for(unsigned t=6;t<30;++t) {
   const auto hold=poll(t,101,static_cast<short>(held_throw?(nose?25000:-25000):0));
   check(hold.action.pad.right_y==(nose?20000:-20000) && !hold.manual.confirmed,
         "the same native101 episode retains partial preparation without an invented balance result");
  }
  const auto waiting=poll(30,100,static_cast<short>(held_throw?(nose?25000:-25000):0),false,false);
  if(physical_successor==2) {
   check(h.session.pending_manual().action==InputAction::none && !waiting.manual.owns &&
         !waiting.action.pad.right_y,"opposite native balance cannot borrow the queued landing successor");
   h.admission.gameplay=false;
   check(!poll(31,100).action.owned,"OFF releases a rejected landing successor");
   continue;
  }
  check(waiting.action.pad.right_y==(nose?20000:-20000) && !waiting.manual.owns,
        "native100 preceding client admission retains only the existing input preparation");
  check(waiting.action.pad.owns_left_stick && !waiting.action.pad.left_x && !waiting.action.pad.left_y,
        "native Revert return retires its steering before delayed client Manual admission");
  const auto ground=poll(31,100,static_cast<short>(held_throw?(nose?25000:-25000):0));
  check(ground.manual.owns && ground.right_y==(nose?20000:-20000) && ground.manual.confirmed==(physical_successor==1),
        "native100 admits the unchanged pending Manual without a neutral RS gap; only actual balance confirms it");
  check(ground.action.pad.owns_left_stick==held_throw && ground.manual_entry_stick_reserved==held_throw,
        "landing admission reserves only the original still-held Manual throw");
  if(held_throw && physical_successor==1) {
   unsigned t=32;
   for(;t<32+6000/cadence;++t) {
    const auto held=poll(t,100,static_cast<short>(nose?25000:-25000));
    check(held.manual.owns && held.manual.confirmed && held.right_y==(nose?20000:-20000) &&
          held.manual_entry_stick_reserved && held.action.pad.owns_left_stick && !held.action.pad.left_x && !held.action.pad.left_y,
          "six-second balanced replay never replays the consumed diagonal as native steering");
   }
   const auto neutral=poll(t++,100);
   const auto fresh=poll(t,100,static_cast<short>(nose?25000:-25000));
   check(neutral.manual.owns && fresh.manual.owns && !neutral.action.pad.owns_left_stick &&
         !fresh.action.pad.owns_left_stick,"release preserves balance and restores fresh Manual steering");
   h.admission.gameplay=false;
   check(!poll(t+1,100).action.owned,"OFF releases the sustained handoff reservation");
   continue;
  }
  h.admission.gameplay=false;
  const auto off=poll(32,100);
  check(!off.manual.owns && !off.action.owned,"Arcade OFF releases landing preparation and normal Manual ownership");
 }
}
void landing_manual_reservation_guards() {
 auto frame=[](std::uint64_t time,std::uint64_t step,unsigned state,std::uint64_t action) {
  InputNativeContext n{true,true,{1,1,action},step,time};
  n.flip={true,-1,100,state,1,0,step,1,1};n.contacts_known=true;n.contacts=0xc000u;
  return n;
 };
 const auto origin=frame(1000,1,100,1);
 for(const auto& limits:{std::pair{0u,150u},std::pair{2001u,150u},std::pair{1500u,0u},std::pair{1500u,151u}}) {
  dingosdk::skater_control::SupportTurnPreparation<InputNativeContext> bounded(limits.first,limits.second);
  bounded.start(origin,1000);
  check(!bounded.started_at() && !bounded.observe(frame(1017,2,101,2),1017),
        "invalid caller windows cannot reserve a supported turn");
 }
 for(unsigned fault=0;fault<18;++fault) {
  LandingManualPreparation p;p.start(origin,1000);
  auto next=frame(1017,2,101,2);
  switch(fault) {
   case 0:next.required=false;break;
   case 1:next.valid=false;break;
   case 2:next.generations.owner=2;break;
   case 3:next.flip.object=101;break;
   case 4:next.flip.valid=false;break;
   case 5:next.flip.id=1;break;
   case 6:next.airborne=true;break;
   case 7:next.rail_family=true;break;
   case 8:next.airborne_episode=1;break;
   case 9:next.flip.mode=2;break;
   case 10:next.flip.stance=0x40;break;
   case 11:next.flip.state=200;break;
   case 12:next.generations.action=3;break;
   case 13:next.physics_step=1;break;
   case 14:next.sampled_at=1000;break;
   case 15:next.sampled_at=1018;break;
   case 16:next.flip.stance=0x80;break;
   case 17:p.cancel();break;
  }
  check(!p.observe(next,1017),"a foreign, invalid or unobserved Revert cannot prepare Manual input");
  check(!p.observe(frame(1034,3,101,2),1034),"a cancelled preparation cannot rearm in the later101 sample");
 }
 for(unsigned fault=0;fault<6;++fault) {
  LandingManualPreparation p;p.start(origin,1000);
  check(p.observe(frame(1017,2,101,2),1017),"original native101 with wheel support admits input preparation");
  auto next=frame(1034,3,100,3);
  if(fault==1)next.generations.action=2;
  if(fault==2)next.generations.action=4;
  if(fault==3)next.flip.object=101;
  if(fault==4)next.physics_step=2;
  if(fault==5)next.flip.mode=0;
  check(p.observe(next,1034)==(fault==0),"only the same native100 return retains input through publication");
  check(p.returned()==(fault==0),"only the same actor's next native100 publication permits input handoff");
  check(!p.observe(frame(1051,4,101,4),1051) && !p.returned(),"a later Revert cannot inherit the spent landing reservation");
 }
 LandingManualPreparation p;p.start(origin,1000);
 auto unsupported=frame(1017,2,101,2);unsupported.contacts_known=false;
 check(!p.observe(unsupported,1017),"missing wheel support grants no preparation output");
 unsupported=frame(1034,3,101,2);unsupported.contacts=0;
 check(!p.observe(unsupported,1034),"zero wheel support grants no preparation output");
 check(!p.observe(frame(1200,4,101,2),1200),"an input polling gap retires preparation");
 check(!p.observe(frame(1217,5,101,2),1217),"fresh samples cannot revive the expired input lease");
 p.start(origin,1000);p.observe(frame(1017,2,101,2),1017);
 check(p.observe(frame(1034,3,100,3),1034) && p.returned(),"matching return begins one publication lease");
 check(p.observe(frame(1100,4,100,3),1100) && p.observe(frame(1184,5,100,3),1184),
       "partial input may bridge the existing150ms publication boundary");
 check(!p.observe(frame(1185,6,100,3),1185) && !p.returned(),
       "repeated native100 observations cannot renew the original publication deadline");
}
void revert_crouch_ownership() {
 for(bool nose:{false,true})for(bool manual:{false,true})for(unsigned cadence:{8u,17u,33u}) {
  Harness h;NativeInputState producer;NativeInputOwner owner{1,2,3,4,5};NativeRequestSample raw{};
  raw.valid=true;raw.state=100;raw.crouch_mode=1;raw.words[1]=manual?(nose?0x8000u:0x4000u):0xc000u;
  if(!manual)h.admission.triggers=mock_landing_revert();
  auto poll=[&](std::uint64_t now,unsigned mode,unsigned rt,short y=0) {
   raw.words[1]=manual&&now>=1000?(nose?0x8000u:0x4000u):0xc000u;
   raw.crouch_mode=mode;const auto frame=producer.observe(now,owner,raw,{true,-1});
   h.admission.native_context=InputNativeContext::from_frame(frame);
   h.admission.balance_generations=h.admission.native_context.generations;
   h.admission.manual_balance_admitted=manual&&mode==1&&now>=1000;
   h.admission.pose=manual&&now>=1000?(nose?SkatePose::nose_manual:SkatePose::manual):SkatePose::riding;
   h.admission.action_fresh=mode==1;
   return h.poll(now,{0,0,y,0,static_cast<std::uint8_t>(rt)});
  };
  if(manual) {
   poll(900,1,0);poll(920,1,0,static_cast<short>(nose?-25000:25000));
   check(poll(940,1,0,static_cast<short>(nose?25000:-25000)).manual.owns,"manual actor owns RS before the verified revert transfer");
  }
  poll(1000,1,0);check(poll(1017,1,255).action.owned,"qualified touchdown or confirmed balance admits one RT actor");
  for(unsigned elapsed=cadence;elapsed<680;elapsed+=cadence) {
   const auto out=poll(1017+elapsed,0,255);
   check(out.action.pad.right_y==(manual?(nose?20000:-20000):0),
         "revert preserves confirmed partial manual pressure; ground revert never adds full crouch");
   check(out.action.owned&&out.action.consume_rt&&out.action.pad.right_trigger==0,
         "native setup crouch retains both stick ownership and RT masking at each cadence");
  }
  for(unsigned elapsed=680;elapsed<1000;elapsed+=cadence)poll(1017+elapsed,0,255);
  const auto ended=poll(2017,0,255);
  check(!ended.action.owned&&ended.action.consume_rt,"expired recipe cannot leak the original held RT into powerslide");
  check(!poll(2034,0,0).action.consume_rt,"physical release retires only the accepted trigger ownership");
  check(!poll(2051,0,255).action.owned,"unqualified crouch cannot start a new revert");
 }
}
void accepted_wallplant_handoff_ownership() {
    Harness h;std::uint64_t accepted{};
    h.admission.pose=SkatePose::air;
    h.admission.surface={7,9,true,true,false,false,0,{}};
    h.admission.extensions={&accepted,[](void* state,const InputRequest& request) noexcept {
        if(request.action!=InputAction::wall_command || request.variant!=1)return InputDisposition::unsupported;
        *static_cast<std::uint64_t*>(state)=request.input_sequence;
        return InputDisposition::started;
    }};
    h.poll(1000);h.poll(1017,{0x1000});
    check(accepted && h.session.busy(),"real accepted wallplant retains ordinary session ownership");
    check(!h.session.wallplant_controls_unowned(),"a second wallplant cannot steal the accepted extension");
    check(!h.session.wallplant_controls_unowned(accepted+1),"another input cannot borrow the pending wallplant");
    check(h.session.wallplant_controls_unowned(accepted),"collision can complete its exact accepted wallplant in the same poll");
    h.session.reset();h.admission.surface={};h.admission.pose=SkatePose::riding;
    h.poll(1100);h.poll(1117,{0x1000});
    check(!h.session.wallplant_controls_unowned(accepted),"old wallplant input cannot bypass a real crouch owner");
}
int main() {
    takeoff_followup_tests::run();
    accepted_wallplant_handoff_ownership();
    entry_wallplant_air_followup();held_wallplant_entry_followup();delayed_wallplant_entry_receipt();
    established_manual_revert_retains_pressure();manual_revert_publication_deadline();landing_revert_manual_preparation();landing_manual_reservation_guards();
    revert_crouch_ownership(); native_manual_revert_links(); native_revert_stances(); jump_idle_tests::run();
    grounded_manual_readiness_wait(); manual_context_window_contracts(); manual_transition_continuity_negatives();
    native_pending_and_active_flights(); auxiliary_mode_contract(); auxiliary_release_handoff_contract();
    production_session_boundary_matrix(); production_facade_matrix(); production_air_query_matrix(); production_order_and_boundary_matrix(); production_queue_and_release_matrix();
    manual_exit_jump_ownership(); queued_grab_identity(); airborne_setup_eligibility(); repeated_air_safety(); jump_release_metadata(); native_adapters(); one_journal_and_boundaries(); unsupported_branches(); unsupported_contexts(); balance_transition_contracts(); manual_readiness_contracts();
    std::cout << checks << " production input session checks passed\n";
    return 0;
}
