#pragma once
#include "landing_pitch.h"
#include "transfer_guide.h"
#include "surface_ride.h"
#if defined(DINGOSDK_DEV_TOOLS)
#include "skater_physics.h"
#endif
#include "Engine/Game/Input/pad_output.h"
#include "Engine/Game/Input/physical_controls.h"
#include "Engine/Game/Input/event_journal.h"
#include "Engine/Game/Input/sequence_program.h"
#include "Engine/Game/Skater/action_delivery.h"
#include "Engine/Game/Skater/more_flips.h"
#include "Engine/Game/Skater/moves.h"
#include "Engine/Game/Skater/balance_execution.h"
#include "Engine/Game/Skater/native_control_state.h"
#include "Engine/Game/Skater/contact_sample.h"
#include "Engine/Game/Skater/body_motion.h"
#include "Engine/Game/Skater/resistance_budget.h"
#include "Engine/Game/Skater/plane_response.h"
#include "Engine/Game/World/surface_patch.h"
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dingosdk::control_program {
enum class Action : std::uint8_t { kickflip, heelflip, ollie, nollie, select_held, balance_rear, balance_front, balance_turn_frontside, balance_turn_backside, impossible, pop_shove_it, hardflip, inward_heelflip, varial_kickflip, varial_heelflip, grab, rail_align, rail_nose, rail_tail, flip_360,
    fs_shove_it, shove_it_360, fs_shove_it_360, heelflip_360, hardflip_360, inward_heelflip_360, front_foot_impossible, move };
constexpr const skater_actions::flips::Identity* flip_identity(Action action) noexcept {
    switch(action) {
    case Action::kickflip:return skater_actions::flips::find_any("kickflip");
    case Action::heelflip:return skater_actions::flips::find_any("heelflip");
    case Action::impossible:return skater_actions::flips::find_any("impossible");
    case Action::pop_shove_it:return skater_actions::flips::find_any("pop_shove_it");
    case Action::hardflip:return skater_actions::flips::find_any("hardflip");
    case Action::inward_heelflip:return skater_actions::flips::find_any("inward_heelflip");
    case Action::flip_360:return skater_actions::flips::find_any("flip_360");
    case Action::fs_shove_it:return skater_actions::flips::find_any("fs_shove_it");
    case Action::shove_it_360:return skater_actions::flips::find_any("shove_it_360");
    case Action::fs_shove_it_360:return skater_actions::flips::find_any("fs_shove_it_360");
    case Action::heelflip_360:return skater_actions::flips::find_any("heelflip_360");
    case Action::hardflip_360:return skater_actions::flips::find_any("hardflip_360");
    case Action::inward_heelflip_360:return skater_actions::flips::find_any("inward_heelflip_360");
    case Action::front_foot_impossible:return skater_actions::flips::find_any("front_foot_impossible");
    case Action::varial_kickflip:return skater_actions::flips::find_any("varial_kickflip");
    case Action::varial_heelflip:return skater_actions::flips::find_any("varial_heelflip");
    default:return nullptr;
    }
}
constexpr std::optional<Action> flip_action(std::string_view name) noexcept {
    for(unsigned i=0;i<=static_cast<unsigned>(Action::move);++i)
        if(const auto* identity=flip_identity(static_cast<Action>(i));identity && identity->name==name)return static_cast<Action>(i);
    return std::nullopt;
}
struct Rule {
    input::SequenceProgram::Rule pattern{};
    Action action{};
    bool after_release{}; // Retain a ground command only for this program's owned pop.
    std::uint32_t decision_controls{}; // Physical channels that invalidate a script selection.
    std::optional<std::int16_t> direction; // Normalized direction at the original terminal edge; zero is neutral.
    std::string grab; // Closed native profile name; never an animation address or ID.
    std::uint32_t cancel_controls{}; // Caller policy for conflicting original controls.
    std::optional<unsigned> modifier; // Required button on the original terminal sample.
    unsigned repeat_limit{1}; // Caller-declared native rotation target, at most three.
    std::uint64_t repeat_ms{}; // Original extra-press interval; never an actor timeout.
    bool pressed_again{}; // Only for the second press of its button within double_press_ms, in one flight.
    moves::Id move{}; // For Action::move, one of the game's own moves.
    std::uint64_t wait_ms{}; // How long a plant may wait for the game before its press is a jump. Zero is the usual time.
    // A second press of this rule's button within upgrade_ms gives this flip:
    // instead of the first while the game has not taken it, else behind it.
    std::optional<Action> upgrade;
    std::uint64_t upgrade_ms{};
};
// Bounded held native left-stick output. The caller chooses the physical
// channel, values and preparation policy; native owner/flight admission stays
// on the original controller thread. This does not write angular velocity.
struct AirStickBinding {
    unsigned control{};
    std::int16_t x{},y{};
    std::optional<unsigned> prepare_control;
    std::uint64_t preparation_ms{},neutral_delay_ms{};
    std::uint32_t cancel_controls{};
    bool valid() const noexcept {
        return control>=4 && control<16 && (x || y) && cancel_controls<=0x3ffffu &&
            !(cancel_controls&(1u<<control)) &&
            (prepare_control ? (*prepare_control>=4 && *prepare_control<16 &&
                *prepare_control!=control && preparation_ms>0 && preparation_ms<=500 &&
                neutral_delay_ms<=2000) : (!preparation_ms && !neutral_delay_ms));
    }
};
// A script may briefly reserve a conflicting balanced button after an exact
// original prefix. It must claim both edges while the same physical support
// remains valid. This supplies input arbitration, never balance or animation.
struct BalanceInputPolicy {
    unsigned prefix{},control{};
    std::uint64_t window_ms{};
    std::uint32_t cancel_controls{};
    bool valid() const noexcept {
        return prefix>=4 && prefix<16 && control>=4 && control<16 && prefix!=control &&
            window_ms>0 && window_ms<=input::SequenceProgram::maximum_window_ms &&
            cancel_controls<=0x3ffffu && !(cancel_controls&((1u<<prefix)|(1u<<control)));
    }
};
// A physical intent for prospective rail entry only. Already attached
// methods and their existing native writers have independent ownership.
struct RailEntryPolicy {
    unsigned control{};
    std::uint32_t cancel_controls{};
    // Optional. Retain native targeting but require input for takeoff assistance.
    bool require_launch_input{};
    // Optional, off at zero. A press let go this long ago still counts in the
    // flight it was made in, until it has caught a rail or anything else used it.
    static constexpr unsigned longest_tap_ms=250;
    unsigned tap_ms{};
    // Optional. Takeoff assistance that was held back for want of input is made
    // up for on the way down once the button is held in that same flight.
    bool late_launch_input{};
    // Optional, off at zero. So far beside the spot where he would land, a rail the game
    // does not aim at still takes him while the button is held.
    static constexpr unsigned longest_reach_cm=100;
    unsigned reach_cm{};
    bool valid() const noexcept {
        return control>=4 && control<16 && cancel_controls<=0x3ffffu && tap_ms<=longest_tap_ms && reach_cm<=longest_reach_cm &&
            (!late_launch_input || require_launch_input) && !(cancel_controls&(1u<<control));
    }
};
// How long a press may wait for the game to be able to take it. Without this a
// press is judged once, on the first read that matches a published step. A kind
// left at zero is handled as if there were no such policy.
struct PressWaitPolicy {
    static constexpr unsigned maximum_ms=1000;
    unsigned jump_ms{}; // Also for as long as the button stays down.
    unsigned air_ms{}; // A flip or grab, counted from the takeoff at the earliest.
    unsigned before_takeoff_ms{}; // A flip or grab pressed before its own jump has left the ground.
    bool during_hold{}; // Also take a flip or grab pressed while the jump button is down.
    // A jump button held in a Manual sets nothing up until it is let go, so the
    // Manual goes on. A crouch there drags the tail and stops the board.
    bool keep_balance{};
    // How long after its button is let go a jump off the ground keeps its launch
    // open for a flip while the board rises. 0 leaves the launch to the game.
    unsigned launch_ms{};
    // How long a flip or grab pressed with no direction waits for one, so that the
    // button and the direction may come in either order. 0 takes it as it came.
    static constexpr unsigned maximum_direction_ms=200;
    unsigned direction_ms{};
    bool valid() const noexcept {
        return direction_ms<=maximum_direction_ms && (air_ms || !direction_ms) && jump_ms<=maximum_ms && air_ms<=maximum_ms && before_takeoff_ms<=maximum_ms && launch_ms<=maximum_ms &&
            (jump_ms || air_ms) && (air_ms || !before_takeoff_ms);
    }
};
struct Definition {
    unsigned controller{};
    input::AxisGates gates{};
    std::optional<input::AxisProjection> axis_projection;
    std::optional<skater_control::BalancePolicy> balance;
    std::optional<skater_control::SupportTurnPolicy> support_turn;
    std::optional<BalanceInputPolicy> balance_input;
    bool observe_contacts{}; // Original completed wheel-contact observations.
    bool observe_motion{}; // Opt-in original physics geometry; no extra native writer.
    std::vector<unsigned> control_order;
    std::array<std::int16_t,8> direction_order{};
    std::uint16_t capture_buttons{};
    std::uint8_t capture_triggers{};
    std::uint8_t capture_axes{}; // Left X/Y, right X/Y; original observations remain intact.
    std::vector<Rule> rules;
    std::vector<AirStickBinding> air_sticks; // At most eight; no overlapping source rules.
    bool walk_controls{}; // Captured A -> native jump, Y -> mount on foot, LB+RB -> dismount.
    std::optional<RailEntryPolicy> rail_entry;
    std::optional<PressWaitPolicy> press_wait;
    // How soon the same button counts as pressed again, whichever rule took the
    // first press. Zero when no rule asks for it.
    static constexpr unsigned longest_double_press_ms=1000;
    unsigned double_press_ms{};
    bool stick_push{}; // Require original forward or steering intent for a push lease.
    // How long a delivered push stays down while nothing readable says that it
    // has ended. Zero lets go at the first reading that does not match.
    static constexpr unsigned longest_push_keep_ms=500;
    unsigned push_keep_ms{};
    // A grab that a landing cuts short leaves its family in the game, and the
    // next one comes out wrong. It is cleared first unless this is set.
    bool keep_left_over_grab{};
    // A one-foot grab let go shortly before a landing opens the hand at once,
    // so that he lands on his legs. With this it waits for the foot, as before.
    bool full_grab_exit{};
};
struct GestureDelivery {
    enum class Phase : std::uint8_t { unavailable, holding, releasing, delivered, cancelled, awaiting, unsupported };
    Phase phase{};
    std::uint64_t press_sequence{},release_sequence{},pressed_at{},released_at{};
    int native_id{};
};
struct StepCursor {
    std::uint64_t session{},epoch{},after{};
    bool operator==(const StepCursor&) const = default;
};
// The last claim is diagnostic only. Revisions expose overwritten
// observations without calling a logger from the controller hook.
struct TurnSuccessor {
    std::uint64_t revision{},parent{},first{},terminal{},at{},step{},owner{},air{},observed{},session{};
    int direction{};
    const char* reason{};
};
struct TurnJournal {
    std::array<TurnSuccessor,8> rows{};
    std::size_t count{};
    std::uint64_t lost{};
};
// Drain only on the client side. A teardown record owns no input state.
TurnJournal drain_turn_journal() noexcept;
// The last move asked for by name. Entered means that the game shows it.
struct MoveReceipt {
    moves::Id move{};
    moves::Phase phase{};
    std::uint64_t sequence{},at{};
};
struct Status {
    bool enabled{};
    std::uint64_t session{}, samples{}, matches{}, requests{}, last_sequence{}, last_input_at{};
    std::uint64_t activation_cursor{},decision_dependency{};
    skater_control::ActionDelivery::Snapshot delivery{};
    StepCursor physics_cursor{}; // Original activation boundary, never advanced by reads.
    skater_control::BalanceReceipt balance{};
    GestureDelivery gesture{}; // Input delivery only, never native trick completion.
    bool walk_controls{};
    TurnSuccessor successor{};
    MoveReceipt move{};
};
struct Capture {
    bool known{};
    bool push_permitted{}; // Native support observation, not proof of execution.
    std::uint64_t at{};
    input::PadOutput pad{};
    skater_control::Frame origin{};
    input::DigitalState controls{}; // Same normalization already used by this journal.
};
struct MotionSample {
    bool known{};
    std::array<float,3> board_position{},board_up{},board_forward{},velocity{};
    bool root_known{};
    std::array<float,3> root_position{};
};
// A separately timed live read may disagree with the original publisher.
// These copied facts never replace the original frame or admit an action.
struct PublicationSample {
    bool known{};
    std::uint64_t at{};
    std::uint32_t state{},mode{},contacts{},request_flags{},mismatches{};
    MotionSample motion{};
    skater_control::ContactSample support{};
};
struct PhysicsStep {
    std::uint64_t at{},sequence{};
    std::uint32_t owners{};
    // Independent counter edges witnessed by this step. Never an input.
    bool walk_runout{},walk_wipeout{};
    skater_control::Frame frame{};
    float seconds{};
    Capture input{};
    skater_control::BalanceReceipt balance{};
    MotionSample motion{};
    skater_control::ContactSample contacts{};
    PublicationSample publication{};
    // A rail exit can retain the pop selector even after a new controller
    // has committed and advanced. Never replace the observed selector.
    std::int32_t rail_flip{-1};
    std::int32_t air_flip{-1}; // Ordinary pop, never authorizes a rail exit.
#if defined(DINGOSDK_DEV_TOOLS)
    skater_physics::BoardRates rates{};
    // First refusal within this interval or the last confirming poll.
    // The reason always points at a static literal, never gameplay memory.
    struct RailInputProbe {
        const char* reason{};
        std::uint64_t at{},step{},press_at{},sequence{};
        unsigned buttons{},triggers{},mismatches{},live_contacts{};
        bool from_neutral{};
        // Set only for a successfully read but uncorrelated push poll.
        bool push_gap{};
        unsigned live_state{},live_mode{},live_stance_and_push{};
    } rail_input_probe{};
#endif
    std::uint64_t air_grab_sequence{}; // Original control edge of this exact evaluated actor.
    // Read-only actor receipt for the last AIR interval, carried once by
    // its first supported landing. Never an input or an airborne sample.
    std::uint64_t landing_grab_sequence{},landing_grab_at{};
    unsigned landing_grab{};
    unsigned air_grab{}; // One-based native grab profile, including one-foot variants.
    // Original single-button time, with separate read-only context only
    // when the adjacent rail publication confirms a live truck change.
    std::uint64_t rail_input_at{};
    skater_control::Frame rail_input_context{};
    // Ordered X transitions hidden within this step. Zero terminates a short batch.
    std::array<std::uint64_t,4> rail_x_edges{};
};
struct StepPage {
    enum class State { baseline,ready,reset,ahead };
    State state{};
    StepCursor cursor{};
    std::uint64_t lost{};
    // Client-side copy: avoid placing all 32 full contact records on the stack.
    // The physics ring itself stays fixed-capacity and allocation-free.
    std::vector<PhysicsStep> rows=std::vector<PhysicsStep>(32);
    std::size_t count{};
};
// Read-only original physics intervals and their original captured controls.
// It grants neither native support nor authority to replay an action.
std::optional<StepPage> steps(std::string_view owner,std::optional<StepCursor> cursor,std::uint64_t now) noexcept;
struct Press {
    input::ControlToken control{};
    std::int16_t direction{}; // Normalized direction at the original physical press.
    std::uint64_t sequence{},at{},release_sequence{},release_at{},observed_at{},cursor{},tail{};
    skater_control::Frame origin{},current{},release_origin{};
    Capture capture{};
    bool released{},claimed{},lost{},direct_candidate{};
    bool turned{}; // A turn on the ground used this press.
    std::uint64_t balance_episode{}; // Physical balance ownership at the original press.
    skater_control::Frame landing_truck{}; // Landing witness only, no general claim.
    // Read-only witness for a push lease already emitted, never an action or renewal.
    std::uint64_t push_lease_owner{};
};
// Read latest, read next after a cursor, or atomically claim an exact original
// press. Completed older presses remain claimable while the journal retains
// their whole footprint. A different press can never inherit the claim.
// This grants input ownership only, never native actor admission.
std::optional<Press> press(std::string_view owner,unsigned control,std::uint64_t sequence,
    bool claim,std::uint64_t now,bool next=false) noexcept;
// From when the press counts for this flight. A trigger held over the edge of the
// ground counts from there, like one pressed at that moment.
std::uint64_t flight_press_at(const Press& press) noexcept;
struct Decision {
    std::uint64_t press{},release{},through{},valid_until{};
    std::optional<Action> action; // No supported action: acknowledge without substitution.
};
// Select only an already recognized held command. Original physical identity,
// dependency edges and native owner are revalidated under the program lock.
std::string decide(std::string_view owner,Decision decision,std::uint64_t now);
// Ends only an exact currently supported owned balance input. Bail reuses the
// native owner-bound impact request; it grants no completion or scoring receipt.
std::string end_balance(std::string_view owner,std::uint64_t sequence,bool bail,std::uint64_t now);
struct SupportTurnRequest {
    unsigned control{};
    std::uint64_t sequence{},valid_until{};
    skater_control::RevertSide side{};
    bool reserve{}; // Consume the original edge without starting native execution.
    std::uint64_t balance_episode{}; // Exact original/current support episode; zero selects landing support.
    bool decline{}; // Policy skipped direct support. Never claims a press or starts an action.
    std::uint64_t landing_step{}; // Exact first-truck step for a confirmed landing only.
};
// Atomically claims an original captured press and starts the existing bounded
// native turn, or reserves only that edge until an explicit execution request.
// The plugin supplies contextual eligibility and its deadline;
// this service independently checks support, native ownership and conflicts.
std::string support_turn(std::string_view owner,SupportTurnRequest request,std::uint64_t now);
// Starts one of the game's own moves from an original press that nothing has
// claimed. A refusal leaves the press as it was.
struct MoveRequest {
    moves::Id move{};
    unsigned control{};
    std::uint64_t sequence{},valid_until{};
};
std::string request_move(std::string_view owner,MoveRequest request,std::uint64_t now);
// steer keeps left and right on the left stick from the game while the board
// rides, for a move in which the player's left and right mean something else.
// pull keeps down on the left stick from it in the same way. The game answers
// that with a turn of its own, which leaves the board sideways on a steep face.
// rest keeps the whole left stick from it, also in a stall on a rail, where down
// alone makes it drop back in. lip gives it down instead, whatever the player
// holds: the game stalls a board on a lip only while it has that.
enum class Hold : std::uint8_t { push, balance, balance_input, steer, pull, rest, lip };
// Bounded renewal in the existing reserved output stream. Native admission is
// rechecked on original input/physics observations; Lua supplies policy only.
std::string hold(std::string_view owner,Hold action,bool active,std::uint64_t now,std::uint64_t sequence=0);
// A short resistance lease is tied to an independently supported balance
// episode. The script selects coefficients, never a body velocity or heading.
// Native collision loss is credited at the original physics rate.
struct MaterialResistance {
    std::array<char,64> material{};
    float linear{};
    std::string_view label() const noexcept {
        for(std::size_t i=0;i<material.size();++i)if(!material[i])return {material.data(),i};
        return {};
    }
};
struct ResistanceRequest {
    std::uint64_t input_sequence{},balance_episode{};
    skater_control::ResistanceCurve curve{};
    std::array<MaterialResistance,32> materials{};
    std::size_t material_count{};
    std::uint64_t animation_ticket{}; // Optional owned-player lifetime, not a clip identity.
    bool valid() const noexcept {
        if(!input_sequence || !balance_episode || !curve.valid() || material_count>materials.size())return false;
        for(std::size_t i=0;i<material_count;++i) {
            const auto& entry=materials[i];const auto name=entry.label();
            if(name.empty() || !std::isfinite(entry.linear) || entry.linear<0 || entry.linear>100)return false;
            for(char ch:name)if(static_cast<unsigned char>(ch)<32 || static_cast<unsigned char>(ch)>126)return false;
            for(std::size_t prior=0;prior<i;++prior)if(materials[prior].label()==name)return false;
        }
        return true;
    }
    skater_control::ResistanceCurve selected_curve(std::string_view label) const noexcept {
        auto selected=curve;
        for(std::size_t i=0;i<material_count && i<materials.size();++i)
            if(materials[i].label()==label){selected.linear=materials[i].linear;break;}
        return selected;
    }
};
struct ResistanceExecution {
    skater_control::Frame frame{};
    ResistanceRequest request{};
    std::uint64_t valid_until{};
    skater_control::Frame previous{};
    std::uint64_t contact_subscription{},previous_material{};
};
// Null revokes only this owner's lease; renewal never extends balance itself.
std::string resistance(std::string_view owner,std::optional<ResistanceRequest> request,std::uint64_t now);
using ResistanceWriter=bool (*)(const ResistanceExecution&,skater_control::ResistanceBudget&,std::uint64_t&) noexcept;
void execute_resistance(std::uintptr_t core,std::uint64_t now,ResistanceWriter writer) noexcept;
// Internal native lifetime binding for other bounded services. Reading it
// consumes no input and grants no action admission. Epoch changes on reconfigure.
struct Binding {
    std::uint64_t session{},epoch{},owner_generation{};
    unsigned controller{};
    skater_control::Owner owner{};
    bool operator==(const Binding&) const = default;
};
std::optional<Binding> binding(std::string_view owner,std::uint64_t now) noexcept;
// Internal current controller/action authority for a native motion consumer.
// This contains original observations only. It neither claims an input nor
// authorizes a surface, hold, velocity write or an AIR/ground transition.
// A caller must retain and revalidate its own consumed-input/native receipt.
struct MotionAuthority {
    Binding binding{};
    Capture input{};
    skater_control::Frame transport{},action{};
};
// The binding is acquired through the existing owned program; it cannot survive
// OFF, owner replacement or reservation loss. Conflict bits use the program's
// physical button/trigger channels. No native identities are exposed to Lua.
std::optional<MotionAuthority> motion_authority(const Binding& expected,
    std::uint32_t cancel_controls,std::uint64_t now) noexcept;

// Internal handoff from an authenticated completed query. Public callers must
// additionally validate their permission, query ticket and world lifetime.
// The original journal claim is never released or renewed by this operation.
struct AirMotionRequest {
    Binding binding{};
    unsigned control{};
    std::uint64_t sequence{},step{},valid_until{};
    std::array<float,3> velocity{};
    float gravity{};
    body_motion::Limits limits{};
    std::uint32_t cancel_controls{};
    landing_pitch::Face face{}; // face.guide carries a guided transfer's bounded tuning.
    bool redirect_clear{}; // Extra terminal segments in the completed clearance batch.
    bool contact{}; // Set for a prepared contact motion only, never from a plugin's request.
    bool late_launch{}; // The game's own held back takeoff assistance, never from a plugin's request.
    float kept{};      // With late_launch: seconds the jump lasts longer for it.
    bool rail_reach{}; // With late_launch: to a rail the game does not aim at. May begin while he rises.
};
// Only the existing native physical target callback consumes this. No script
// pose, raw shape or normal crosses the public request/receipt boundary.
using PitchWriter=bool (*)(const skater_control::Frame&,const landing_pitch::Face&,void*) noexcept;
enum class PitchPass { prepare,drive };
struct PitchTrace {
    std::uint64_t sequence{};
    const char* reason{"authority"};
    std::uint64_t step{};
    const char* redirect{"inactive"};
    // Correlation evidence only. Never substitute the observed frame for an action.
    std::uint64_t observed_step{},observed_owner{};
    std::uint32_t live_state{},published_state{};
    bool live_known{},published_known{};
    std::uint32_t mismatches{};
    float spin{}; // The rider's own turn in a guided flight: 1 is full left.
    bool spun{};  // It turned at some point of this flight, a flip included.
    bool flip{};  // A flip is playing: it turns the board on top of the guide.
    bool grab{};  // The grab button is down and the hand is on the board.
    bool finished{}; // The writer has given the flight back to the game.
    bool carried{}; // The program was busy: this step goes on from the one before.
    bool coast{};   // This step has no reference of ours: keep the board on its way.
    bool busy{};    // The program was busy, and there was no step to go on from.
};
bool landing_pitch_armed(std::uintptr_t rig) noexcept;
bool execute_landing_pitch(std::uintptr_t rig,std::uintptr_t context,std::uint64_t now,
    PitchPass pass,PitchWriter writer,void* user,PitchTrace* trace=nullptr) noexcept;
struct AirMotionReceipt {
    // Only submitted certifies body publication. trajectory_submitted
    // carries the bounded AIR query velocity and no body-write claim.
    enum class State { none,pending,submitted,refused,trajectory_submitted };
    State state{};
    std::uint64_t sequence{},at{};
    skater_control::Frame frame{};
    std::array<float,3> velocity{};
    const char* reason{"none"}; // Static diagnostic text; no native identity or address.
};
// Input reservation for a bounded native operation at original AIR position
// preparation. The fixed C++ consumer must validate its own geometry, measured
// anchor and physical writer; this request supplies none of those authorities.
struct PreparedMotionRequest {
    // The wall is often met well after the press. The caller's deadline may
    // reach this far past it, and a query still needs the wall itself in reach.
    static constexpr std::uint64_t longest_press_ms=450;
    Binding binding{};
    unsigned control{};
    std::uint64_t sequence{},step{},valid_until{};
    std::uint32_t cancel_controls{};
};
// Caller-selected bounded contact operation. The physics consumer receives an
// immutable copy alongside its original input; a second queue cannot replace
// geometry/response parameters while an earlier operation is being executed.
struct PreparedMotionParameters {
    surface_patch::ContactRequest geometry{};
    body_motion::HorizontalResponse response{};
    std::uint64_t hold_ms{};
    // The wall is looked for along the way over the ground, however fast the
    // skater rises or falls, instead of along the whole velocity.
    bool level_probe{};
    bool valid() const noexcept {
        return geometry.valid() && response.valid() && hold_ms>0 && hold_ms<=1000;
    }
};
std::string queue_prepared_motion(std::string_view owner,const PreparedMotionRequest& request,
    const PreparedMotionParameters& parameters,std::uint64_t now);
// Queueing grants no physical result. This service never executes a native
// operation on the client or controller thread.
std::string queue_air_motion(std::string_view owner,const AirMotionRequest& request,std::uint64_t now);
std::optional<AirMotionReceipt> air_motion_receipt(std::string_view owner) noexcept;
// Revocation never restores the original input claim or permits its replay.
// A foreign owner cannot cancel another plugin's queued transaction.
void cancel_air_motion(std::string_view owner,std::uint64_t now,std::uint64_t expected_sequence=0) noexcept;
struct Rollout {
    std::array<float,3> axis{};
    float target{};
};
std::string queue_rollout(std::string_view owner,const Binding& binding,std::uint64_t sequence,
    std::uint64_t landing,const std::array<float,3>& normal,std::uint64_t now);
// A turn of the horizontal velocity with both trucks down (ground_motion.h).
struct GroundMotionRequest {
    Binding binding{};
    unsigned control{};
    std::uint64_t sequence{},step{},valid_until{};
    std::array<float,3> velocity{}; // Level, and never faster than the board rolls.
    std::uint32_t cancel_controls{};
    bool keep_spin{}; // Leave the wheels to the ground instead of turning their spin along.
};
std::string queue_ground_motion(std::string_view owner,const GroundMotionRequest& request,std::uint64_t now);
// A wall the caller has measured beside the rider. Pressing its button there, in the
// jump or just before, is meant for the wall: touching it is no fall (wall_brace.h).
struct WallBrace {
    Binding binding{};
    std::uint32_t controls{}; // A bit for each button that means this wall.
    std::uint64_t valid_until{};
    std::array<float,3> point{},out{}; // On the wall, and level away from it.
    bool unpressed{}; // Forgive a touch that comes before any press as well.
};
std::string brace_wall(std::string_view owner,const WallBrace& request,std::uint64_t now);
// A low step the caller has measured across the rolling rider's way. The board is lifted over it
// in time and keeps its level speed (step_up.h). A new one replaces it; it lasts one crossing.
struct StepUp {
    Binding binding{};
    std::uint32_t controls{}; // A bit for each button that wants the step itself, such as a grind.
    std::uint64_t valid_until{};
    std::array<float,3> point{},out{}; // On the face, and level away from it.
    float rise{}; // The top over the ground before it, in metres.
};
// What became of one named step, for the log. Taken once. A named step that is not lifted
// would look like one nobody named.
struct StepStory {
    bool on{};
    unsigned asked{},others{},writes{}; // The game's moves for him, for other skaters, and the lifts written.
    float rise{};
    std::uint64_t at{},after{};         // When it was named, and how many ms later it was over.
    const char* why{""};                // What ended it.
    // Every reason a move for him had for writing nothing, in the order they came.
    std::array<const char*,6> reasons{};
    std::array<unsigned,6> times{};
    void note(const char* reason) noexcept {
        for(std::size_t i=0;i<reasons.size();++i) {
            if(!reasons[i])reasons[i]=reason;
            if(reasons[i]==reason){++times[i];return;}
        }
    }
};
bool take_step_story(StepStory& story) noexcept;
std::string step_up(std::string_view owner,const StepUp& request,std::uint64_t now);
// Turns the board toward a direction in the current flight, with the game's own air
// steering: the left stick is held until the board will stop there. The player's own
// direction ends it. Nothing is written to the skater.
struct AirTurn {
    static constexpr std::uint64_t longest_ms=1500;
    Binding binding{};
    std::uint64_t episode{},valid_until{};
    std::array<float,3> toward{}; // Level and of length one.
    bool either{}; // The nearer end of the board may point there.
};
std::string turn_in_air(std::string_view owner,std::optional<AirTurn> request,std::uint64_t now);
struct AirMotionExecution {
    skater_control::Frame frame{};
    body_motion::Sample source{};
    AirMotionRequest request{};
    Rollout rollout{};
    bool redirect{},redirect_brake{};
    bool ground{}; // A level turn of the rolling board.
    bool lift{}; // The rolling board goes over a low step (step_up.h).
    bool keep_spin{};
    bool second_step{}; // The ground turn's first step was refused before any write.
    bool released_ollie{}; // Set only by the native static-deck launch witness.
    float redirect_spent{};
    // Only the fixed synchronous native writer may set a static refusal.
    mutable const char* refusal{"writer_refused"};
#if defined(DINGOSDK_DEV_TOOLS)
    skater_physics::BoardRates source_rates{};
    std::uint64_t queue_ordinal{};
#endif
    float lane_delta{}; // Signed perpendicular component of a single neutral drift trim.
    bool rail_trajectory{}; // Native-only delivery choice for an authorized Y approach.
};
#if defined(DINGOSDK_DEV_TOOLS)
namespace phase_trace {
// The receipt can retain the queued step on refusal. Copy the live execution
// evidence before returning, including failures before the writer is reached.
struct Result {
    std::uint64_t sequence{},owner{},execution{},receipt{},queued{},rebased{};
    std::uint64_t observed{},entered{},checked{};
    std::uint32_t mismatches{};
    body_motion::Sample source{};
    float gravity{},limit{};
    AirMotionReceipt::State state{};
    const char* reason{};
};
inline thread_local Result* active{};
struct Scope {
    Result result{};
    Result* prior{active};
    Scope() noexcept {active=&result;}
    ~Scope() noexcept {active=prior;}
};
struct Attempt {
    const AirMotionExecution& pending;
    const AirMotionReceipt& receipt;
    std::uint64_t execution,observed,entered,checked;
    std::uint32_t mismatches;
    ~Attempt() noexcept {
        if(!active || pending.request.control!=17 || !pending.request.face.lip)return;
        auto& r=*active;
        r.sequence=pending.request.sequence;r.owner=pending.frame.owner_generation;
        r.observed=observed;r.entered=entered;r.checked=checked;r.mismatches=mismatches;
        r.source=pending.source;r.execution=execution;r.receipt=receipt.frame.physics_step;
        r.state=receipt.state;r.reason=receipt.reason;r.queued=pending.queue_ordinal;
        r.gravity=pending.request.gravity;r.limit=pending.request.limits.velocity;
    }
};
}
#endif
// Only the existing post-velocity-update hook calls this private C++ bridge.
// No script callback or user-selected function/address can enter this phase.
// True from the fixed writer means trajectory/body submission, not adoption.
using AirMotionWriter=bool (*)(const AirMotionExecution&,std::array<float,3>&) noexcept;
void execute_air_motion(std::uintptr_t core,std::uint64_t now,AirMotionWriter writer) noexcept;
struct PreparedMotionExecution {
    skater_control::Frame frame{};
    body_motion::Sample source{};
    PreparedMotionRequest request{};
    skater_control::Frame press_frame{};
    std::uint64_t pressed_at{};
    Capture input{};
    PreparedMotionParameters parameters{};
    // This flight's own recorded motion before it lost speed, no older than
    // approach_ms. A touched wall takes the speed that led to it. A press just after the
    // touch waits up to three late steps for its turn (AC334 pack4: 132 ms after the touch).
    static constexpr std::uint64_t approach_ms=200;
    body_motion::Sample approach{};
};
// The existing preparation hook supplies rig and its authenticated return
// address. No plugin supplies a callback, pointer or native address. A query
// may wait within the unchanged physical-edge deadline; once any physical
// operation is attempted, failure must refuse rather than return waiting.
enum class PreparedMotionResult { waiting,refused,submitted };
using PreparedMotionWriter=PreparedMotionResult (*)(const PreparedMotionExecution&,std::uintptr_t rig,
    std::uintptr_t caller,void* user) noexcept;
void execute_prepared_motion(std::uintptr_t core,std::uintptr_t rig,std::uintptr_t caller,
    std::uint64_t now,PreparedMotionWriter writer,void* user) noexcept;

// Client-thread configuration/maintenance. Parsing and permissions belong to the
// plugin host. Unsupported actions and conflicting native/output owners refuse.
std::string configure(std::string_view owner,Definition definition,std::uint64_t now);
void release(std::string_view owner) noexcept;
void cancel_all() noexcept;
void tick(std::uint64_t now,bool permitted) noexcept;
std::optional<Status> status(std::string_view owner,std::string* why=nullptr) noexcept;
// Original outer native controller reads only. No Lua callback runs here.
// Observation precedes output masking; synthetic replacements are never input.
void observe(unsigned controller,const std::optional<input::PadOutput>& physical,
             std::uint64_t now,bool permitted) noexcept;
bool mask(unsigned controller,input::PadOutput& output) noexcept;
}
