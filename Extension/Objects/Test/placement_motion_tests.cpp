// The motion rules of reskate.objects.physics on a placement's two copies (placement_motion.h):
// which copies may be claimed or mirrored, and what a released server copy is put back in.
#include "Extension/Objects/placement_motion.h"
#include <iostream>
#include "Extension/Objects/rail_launch.h"
#include <map>
#include <limits>
#include <type_traits>

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
void candidates() {
    namespace c = dingosdk::placement_adapters::candidate;
    using Decision = c::RailEntryDecision;
    namespace grind = dingosdk::game::build::v20260929::arcade_grind_transition;
    c::Observation sample{};
    sample.owner = {0x10000, 2, 3, 4, 5};
    sample.policy = {Decision::deny, 0, 1, 2, 0, 60, 144, 100};
    sample.cache = 1;
    sample.receiver = 2;
    sample.actor = 3;
    sample.actor_table = sample.owner.base + 4096;
    sample.pair = 1;
    sample.at = 62;
    sample.count = 3;
    sample.family = sample.state = 100;
    auto launch = sample;
    launch.state = launch.policy.state = 103;
    launch.policy.unassisted_launch = true;
    launch.policy.unassisted_epoch = 9;
    launch.count = 0;
    check(c::unaided_takeoff(launch,launch) && !c::withhold(launch,launch), "projected rail is distinct from local contact");
    auto refreshed = launch;
    refreshed.policy.at = refreshed.at;
    check(c::unaided_takeoff(launch,refreshed),"newer up poll during scoring belongs to the same uninterrupted run");
    for (unsigned fault = 0; fault < 18; ++fault) {
        auto live = launch;
        switch (fault) {
        case 0: live.policy.decision = Decision::stock; break;
        case 1: live.policy.decision = Decision::allow; break;
        case 2: live.policy.decision = Decision::unknown; break;
        case 3: live.policy.unassisted_launch = false; break;
        case 4: ++live.policy.sequence; break;
        case 5: ++live.policy.owner_generation; break;
        case 6: ++live.policy.controller; break;
        case 7: ++live.policy.session; break;
        case 8: ++live.policy.step; break;
        case 9: ++live.policy.unassisted_epoch; break;
        case 10: ++live.world; break;
        case 11: ++live.actor; break;
        case 12: ++live.count; break;
        case 13: live.state = 404; break;
        case 14: live.disabled = true; break;
        case 15: live.at += 17; break;
        case 16: live.actor_table = live.owner.base + grind::transition_vtable; break;
        default: ++live.owner.context; break;
        }
        check(!c::unaided_takeoff(launch,live),"changed, attached and ambiguous approaches retain native adjustment");
    }
    namespace layout = c::contract;
    namespace curve = c::trajectory;
    namespace target = dingosdk::game::build::v20260929::grind_target;
    constexpr std::uintptr_t object = 0x100000, root = 0x200000, record = 0x300000;
    constexpr auto packet = object+layout::first_packet;
    launch.owner = {0x10000,2,0x400000,0x500000,0x600000};
    launch.actor = 0x700000;
    launch.actor_table = launch.owner.base+layout::pop_vtable;
    std::map<std::uintptr_t,std::uintptr_t> fields{
        {launch.owner.core+layout::pop_actor,launch.actor},{launch.actor+layout::pop_trajectory,object},
        {launch.owner.rig,launch.owner.context},{launch.owner.core+grind::core_context,launch.owner.context},
        {launch.actor+grind::actor_context,launch.owner.context},
        {launch.owner.context+target::request_flags,0},{launch.owner.context+target::contact_pair,0},
        {launch.owner.core+target::root,root},{root+target::target,record},{record+target::targeting,0},
        {launch.owner.core+curve::core_object,object},{object+curve::object_context,launch.owner.context},
        {object+curve::curve_selected,0},{object+curve::query_pending,1},{object+layout::air_update,0},
        {object+layout::refinement,0},{object+layout::accepted_edge,0},{object+layout::pass_index,0},
        {object+layout::winner_index,UINT16_MAX},{object+layout::row_count,13},{object+layout::alternate_row,0},
        {object+layout::row_ready,0},{object+layout::winning_row,0},{object+layout::has_edges,1},
        {object+layout::projected_edges,1}};
    std::uintptr_t unavailable{};
    const auto observe = [&](bool scoring) {
        return c::Takeoff{launch,c::launch_row(launch,scoring,[&](std::uintptr_t at,auto& value) {
            if(at==unavailable || !fields.contains(at))return false;
            value=static_cast<std::remove_reference_t<decltype(value)>>(fields.at(at));
            return true;
        })};
    };
    const auto origin = observe(false);
    check(origin.row.object==object && !observe(true).row.object,"row may finish asynchronously");
    fields[object+layout::row_ready]=1;
    check(observe(false).row==origin.row,"ready before selection also valid");
    fields[object+curve::query_pending]=0;
    fields[object+layout::pass_index]=1;
    fields[object+layout::winner_index]=0;
    const auto score = observe(true);
    check(score.row==origin.row && !observe(false).row.object,"first ranked row for this player only");
    for(const auto& field:fields) {
        unavailable=field.first;
        check(!observe(true).row.object,"any missing link retains original correction");
    }
    unavailable=0;
    for(const auto key:{record+target::targeting, object+layout::refinement, object+layout::accepted_edge,
            object+layout::air_update, object+layout::winning_row, object+layout::winner_index,
            object+layout::alternate_row, launch.owner.context+target::contact_pair}) {
        fields[key]=1;
        check(!observe(true).row.object,"existing target, contact or another scoring pass");
        fields[key]=0;
    }
    for(float hz:{30.f,60.f,120.f})for(float side:{-1.f,1.f}) {
        c::Contribution term{{-.04f,3.3f,-6.2f,0.f},{.21f*side,.06f,-.02f,0.f},16,1.f/hz,999.f};
        check(c::suppress_adjustment(origin,score,packet,term),"matched original no-button launch");
        check(!c::suppress_adjustment(origin,score,packet+16,term),"not another row");
        for(unsigned fault=0;fault<8;++fault) {
            auto bad=term;
            switch(fault) {
            case 0: bad.frames=0; break;
            case 1: bad.limit=0.f; break;
            case 2: bad.dt=0.f; break;
            case 3: bad.shift[0]=std::numeric_limits<float>::quiet_NaN(); break;
            case 4: bad.velocity[1]=std::numeric_limits<float>::infinity(); break;
            case 5: bad.shift={}; break;
            case 6: bad.shift={1e-21f,0,0,0}; break;
            default: bad.frames=-1; break;
            }
            check(!c::suppress_adjustment(origin,score,packet,bad),"never redirect untrusted arguments");
        }
    }
    for (const auto state : {100u, 101u, 103u, 200u, 201u}) {
        auto before = sample;
        before.state = before.policy.state = state;
        before.family = state < 200 ? 100 : 200;
        check(c::withhold(before, before), "deny newly proposed approach without a press");
        auto after = before;
        after.policy.decision = Decision::allow;
        after.policy.sequence = 23;
        check(!c::withhold(before, after), "a press during the gather admits the original candidate");
        check(c::withhold(after, before), "a release before evaluation withdraws admission");
        check(!c::withhold(after, after), "held same press admits original");
        after.policy.decision = Decision::unknown;
        check(c::withhold(before, after), "a stale poll on the still-bound owner cannot grant a catch");
        after.policy.decision = Decision::stock;
        check(!c::withhold(before, after), "disabled during the gather is stock");
        before.policy.state = 103;
        check(c::withhold(before, before), "first AIR can precede original observer publication");
        if (state < 200) {
            before.policy.state = 201;
            check(!c::withhold(before, before), "no grant from an earlier flight after landing");
        }
    }
    for (const auto state : {0u, 99u, 102u, 104u, 202u, 300u, 400u, 401u, 402u, 403u,
                             404u, 405u, 406u, 499u, 504u, 601u, 701u}) {
        auto row = sample;
        row.policy.state = state;
        check(!c::withhold(row, row), "no previous attachment or unclassified publication");
        row.state = state;
        row.family = state / 100 * 100;
        check(!c::withhold(row, row), "no switches, contact, exits or unrelated states");
    }
    for (const auto table : grind::contact_vtables) {
        auto row = sample;
        row.actor_table = row.owner.base + table;
        check(!c::withhold(row, row), "a still-attached actor is stock even on state mismatch");
    }
    auto changed = sample;
    changed.actor_table = changed.owner.base + grind::transition_vtable;
    check(!c::withhold(changed, changed), "transition actor is protected");
    auto reject = [&](auto change) {
        auto row = sample;
        change(row);
        check(!c::withhold(sample, row), "unknown or changed owner and stale witnesses cannot change the game");
    };
    reject([](auto& r) { r.actor = 0; });
    reject([](auto& r) { r.actor_table = 0; });
    reject([](auto& r) { r.actor++; });
    reject([](auto& r) { r.world++; });
    reject([](auto& r) { r.pair++; });
    reject([](auto& r) { r.owner = {}; });
    reject([](auto& r) { r.owner.context++; });
    reject([](auto& r) { r.owner.core++; });
    reject([](auto& r) { r.owner.entity++; });
    reject([](auto& r) { r.owner.rig++; });
    reject([](auto& r) { r.policy = {}; });
    reject([](auto& r) { r.policy.controller++; });
    reject([](auto& r) { r.policy.session++; });
    reject([](auto& r) { r.policy.owner_generation++; });
    reject([](auto& r) { r.policy.step++; });
    reject([](auto& r) { r.cache++; });
    reject([](auto& r) { r.receiver++; });
    reject([](auto& r) { r.disabled = true; });
    reject([](auto& r) { r.count = 0; });
    reject([](auto& r) { r.count = 101; });
    reject([](auto& r) { r.count = 2; });
    reject([](auto& r) { r.at--; });
    reject([](auto& r) { r.at += 17; });
    reject([](auto& r) { r.state = 101; });
    reject([](auto& r) { r.family = 400; });
    // Fake the verified input reads and result construction. The original
    // is invoked once even on denial. Stale output cannot survive, and
    // previously returned lists and other skaters' candidates are unchanged.
    c::EmptyList original_list{4, 8, 9};
    c::EmptyReceiver original{4, 5, &original_list};
    unsigned calls = 0, result = 999;
    const auto output = reinterpret_cast<std::uintptr_t>(&result);
    const auto receiver = reinterpret_cast<std::uintptr_t>(&original);
    for (const auto empty : {true, false, true, true, false}) {
        const auto prior = calls;
        auto native = [&](std::uintptr_t self, std::uintptr_t destination, std::uint8_t mode) {
            ++calls;
            const auto& copy = *reinterpret_cast<const c::EmptyReceiver*>(self);
            check((self != receiver) == empty && copy.context == 4, "only a withheld read is private");
            if (!copy.cache) {
                check(false, "candidate cache must be readable");
                return destination;
            }
            check((copy.cache != &original_list) == empty, "unaltered candidate cache");
            check(destination == output && mode == 1, "native mode and destination are preserved");
            *reinterpret_cast<unsigned*>(destination) = copy.cache->count;
            return destination;
        };
        check(c::invoke(native, receiver, output, 1, 4, empty) == output && calls == prior + 1, "one native call");
        check(result == (empty ? 0u : 9u), "fresh result on alternating calls");
        check(original.cache == &original_list && original_list.count == 9 && original.reserved == 5,
              "gathered list and receiver remain unmodified");
    }
}
}

int main() {
    candidates();
    using namespace dingosdk::placement_motion;
    constexpr int fixed = abi::motion_fixed, keyframed = abi::motion_keyframed, dynamic = abi::motion_dynamic;

    check(client_claimable(fixed), "a fixed client replica may be claimed");
    check(!client_claimable(keyframed), "a keyframed client replica is moved by something else");
    check(!client_claimable(dynamic), "a dynamic client replica is simulated already");
    check(!client_claimable(unseen), "an unread client replica is not claimable");

    // The server copy no longer decides whether a claim is made.
    check(server_mirrorable(fixed), "a fixed server copy is mirrored");
    check(server_mirrorable(keyframed), "a keyframed server copy is mirrored");
    check(!server_mirrorable(dynamic), "a dynamic server copy is left to the game");
    check(!server_mirrorable(unseen), "an unread server copy is not written");

    check(server_restore(fixed) == fixed, "a fixed copy goes back fixed");
    check(server_restore(keyframed) == keyframed, "a keyframed copy goes back keyframed, not fixed");
    check(server_restore(dynamic) == unseen, "a copy the claim never wrote is not restored");
    check(server_restore(unseen) == unseen, "a copy never read is not restored");
    check(server_restore(7) == unseen, "an unknown motion is never written back");

    // Claimed again before the old restore ran: the new claim owes the copy what the old one did.
    check(inherit(unseen, fixed) == fixed, "a new claim takes over the motion still owed");
    check(inherit(unseen, unseen) == unseen, "nothing owed leaves the new claim to read the copy");
    check(inherit(keyframed, fixed) == keyframed, "a claim that already read the copy keeps what it read");

    // A server copy without a body (solo play) follows by transform instead of ending the claim.
    check(server_mirrorable(bodiless), "a bodiless server copy is mirrored by its transform");
    check(server_restore(bodiless) == bodiless, "a bodiless copy goes back to its layout pose by transform");
    check(inherit(unseen, bodiless) == bodiless, "a new claim takes over a bodiless copy still owed its restore");
    check(!client_claimable(bodiless), "a client replica without a body is never claimed");
    static_assert(bodiless != unseen, "bodiless is not mistaken for unread");
    check(body_motion(fixed) && body_motion(keyframed) && body_motion(dynamic), "the game's motions may be written to a body");
    check(!body_motion(bodiless) && !body_motion(unseen) && !body_motion(7), "only real motions are written to a body");

    if (failures) return 1;
    std::cout << "placement motion: all checks passed\n";
    return 0;
}
