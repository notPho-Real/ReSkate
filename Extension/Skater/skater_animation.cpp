#include "display_turn.h"
#include "skater_animation.h"
#include "Extension/AnimationStudio/board_geometry.h"
#include "body_pose.h"
#include "body_contact.h"
#include "joint_check.h"
#include "owned_playback_hold.h"
#include "pose_seed_stamp.h"
#include "board_pose.h"
#include "Engine/Core/Log/logging.h"
#include "Engine/Game/Build/20260929/no_bail.h"
#include "Engine/Game/Build/20260929/native_skater.h"
#include "Engine/Game/Build/20260929/skater_state.h"
#include "Extension/Multiplayer/Remote/native_pose_layout.h"
#include "Extension/Multiplayer/Remote/native_skater.h"
#include "Extension/Skater/pose_offset.h"
#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <format>
#include <map>
#include <mutex>

// The pose paths first written for Animation Studio (PR 297: on_animation, on_render,
// on_board_render, on_send), for clips plugins play; see the header.
namespace dingosdk::skater_animation {
namespace {
using namespace anim_studio;
using logging::Channel;
using logging::Level;

// ---- guarded memory --------------------------------------------------------------------------------
constexpr std::uintptr_t highest_user = 0x00007fffffffffffULL;
bool peek(std::uintptr_t address, void* out, std::size_t size) noexcept {
    if (address < 0x10000 || address > highest_user - size) return false;
    __try {
        std::memcpy(out, reinterpret_cast<const void*>(address), size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool poke(std::uintptr_t address, const void* data, std::size_t size) noexcept {
    if (address < 0x10000 || address > highest_user - size) return false;
    __try {
        std::memcpy(reinterpret_cast<void*>(address), data, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class T> std::optional<T> read(std::uintptr_t address) noexcept {
    T value{};
    if (!peek(address, &value, sizeof(T))) return std::nullopt;
    return value;
}
using NativeBone = pose_replay::NativeBone;

double now_seconds() noexcept {
    static const double frequency = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) / frequency;
}

// ---- transforms ------------------------------------------------------------------------------------
// One transform after another (parent, then child in the parent's frame); uniform scale.
Joint compose(const Joint& parent, const Joint& child) noexcept {
    const float k = (parent.scale[0] + parent.scale[1] + parent.scale[2]) / 3.0f;
    const auto moved = rotate(parent.rotation, {child.position[0] * k, child.position[1] * k, child.position[2] * k});
    Joint out;
    out.position = {parent.position[0] + moved[0], parent.position[1] + moved[1], parent.position[2] + moved[2]};
    out.rotation = normalised(multiply(parent.rotation, child.rotation));
    const float c = (child.scale[0] + child.scale[1] + child.scale[2]) / 3.0f;
    out.scale = {k * c, k * c, k * c};
    return out;
}
// `world` seen from `parent`'s frame.
Joint relative(const Joint& parent, const Joint& world) noexcept {
    const float k = std::max((parent.scale[0] + parent.scale[1] + parent.scale[2]) / 3.0f, 1e-4f);
    const auto back = conjugate(parent.rotation);
    const auto d = rotate(back, {world.position[0] - parent.position[0], world.position[1] - parent.position[1], world.position[2] - parent.position[2]});
    Joint out;
    out.position = {d[0] / k, d[1] / k, d[2] / k};
    out.rotation = normalised(multiply(back, world.rotation));
    const float c = (world.scale[0] + world.scale[1] + world.scale[2]) / 3.0f;
    out.scale = {c / k, c / k, c / k};
    return out;
}
Joint joint_of(const NativeBone& b) noexcept {
    Joint j;
    j.scale = {b.scale[0], b.scale[1], b.scale[2]};
    j.rotation = b.rotation;
    j.position = {b.position[0], b.position[1], b.position[2]};
    return j;
}
// The board's rig (board_pose.h): 16 bones, 0 its reference, 1 its place in the world, 2 the deck's
// mount, which carries the deck, the trucks and the wheels.
constexpr std::uint32_t board_bones = 16;
constexpr std::size_t board_mount_joint = 2;
Joint board_parent(const std::array<NativeBone, board_bones>& b) noexcept { return compose(joint_of(b[0]), joint_of(b[1])); }

// ---- a clip on the floor (Play::floor; from Animation Studio, PR 297) -------------------------------------
// The board under the feet, as when riding. The game's clips leave the board where the animators had it,
// and the game's foot placement puts the feet on it: before the pop and after the landing their feet
// sink into the board or float over it by up to 6 cm. Riding, the feet (joints 343 and 10) are 0.104 m
// above the board's mount. So on the ground the board goes that far under the lower foot; in the air it
// is the clip's own, with a short blend at the pop and the landing.
constexpr float feet_above_board = 0.104f, board_blend = 0.06f;
constexpr std::uint16_t left_foot_joint = 343, right_foot_joint = 10;
float on_ground_share(const Clip& clip, float seconds) noexcept {
    const float up = clip.takeoff, down = clip.landing;
    if (up < 0 || down <= up || seconds <= up || seconds >= down) return 1;
    if (seconds < up + board_blend) return 1 - (seconds - up) / board_blend;
    if (seconds > down - board_blend) return (seconds - (down - board_blend)) / board_blend;
    return 0;
}
// Where a board touches the ground, in its mount's frame: the tips of its nose and tail (the kicks rise
// a little) and the bottoms of its four wheels; a board at rest stands on its wheels with its mount
// 0.087 m up. Its up is the axis nearest the placement joint's up, its length the one nearest the line
// of the feet, both from the board at the clip's start. Kept per clip.
using BoardShape = board_geometry::Shape;
using board_geometry::lowest_point;
const BoardShape& board_shape(const Clip& clip) {
    thread_local const Clip* cached = nullptr;
    thread_local BoardShape shape;
    if (cached == &clip) return shape;
    cached = &clip;
    std::vector<Joint> pose(clip.joints);
    clip.sample(0, pose);
    Joint board;
    (void)clip.sample_board(0, board);
    shape = board_geometry::from_pose(pose, board);
    return shape;
}
// `board` (under the placement joint) under the feet of `pose` (the clip's at `seconds`), only while it
// lies flat: at the pop the back foot stands on the tail and the board is steep. Full up to 8 degrees of
// tilt, none from 20.
Joint board_on_feet(const Clip& clip, float seconds, std::span<const Joint> pose, Joint board) noexcept {
    const float tilt_cos = rotate(board.rotation, board_shape(clip).up)[1];
    const float flat = std::clamp((tilt_cos - 0.9397f) / (0.9903f - 0.9397f), 0.0f, 1.0f);
    const float share = on_ground_share(clip, seconds) * flat;
    if (share <= 0 || pose.size() <= left_foot_joint) return board;
    const auto placed = world(pose, placement_joint);
    const float left = relative(placed, world(pose, left_foot_joint)).position[1];
    const float right = relative(placed, world(pose, right_foot_joint)).position[1];
    const float want = std::min(left, right) - feet_above_board;
    if (std::isfinite(want)) board.position[1] += (want - board.position[1]) * share;
    return board;
}

// ---- the skater ------------------------------------------------------------------------------------
// The local skater's physics state (no_bail.cpp's selector): component +0x70 the core, core +0x3c0 its
// context, context +0x1414 the state. In the air on the board: 200, 201.
std::optional<bool> in_the_air(std::uintptr_t base, std::uintptr_t component) noexcept {
    const auto core = read<std::uintptr_t>(component + 0x70);
    if (!core || !*core) return std::nullopt;
    const auto type = read<std::uintptr_t>(*core);
    if (!type || *type != base + addr::no_bail::bail_core_vtable) return std::nullopt;
    const auto context = read<std::uintptr_t>(*core + 0x3c0);
    if (!context || !*context) return std::nullopt;
    const auto value = read<std::uint32_t>(*context + addr::skater_state::physics_state_offset);
    if (!value) return std::nullopt;
    return std::find(addr::skater_state::board_air_states.begin(), addr::skater_state::board_air_states.end(), *value) !=
           addr::skater_state::board_air_states.end();
}
// The game's name for the trick the skater is doing ("ollie", "kickflip"): the animation holder
// (component +0xa0) -> +0x20 -> +0x250 -> +0x98, a C string (found 2026-10-18 for PR 297; right from
// 0.05 s after takeoff and through the whole air). Empty when the chain or the text looks wrong.
std::string trick_of(std::uintptr_t component) noexcept {
    const auto holder = read<std::uintptr_t>(component + 0xa0).value_or(0);
    const auto a = holder ? read<std::uintptr_t>(holder + 0x20).value_or(0) : 0;
    const auto b = a ? read<std::uintptr_t>(a + 0x250).value_or(0) : 0;
    const auto c = b ? read<std::uintptr_t>(b + 0x98).value_or(0) : 0;
    char text[49]{};
    if (!c || !peek(c, text, 48)) return {};
    std::string name;
    for (std::size_t i = 0; i < 48 && text[i]; ++i) {
        const char ch = text[i];
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == ' ' || ch == '-')) return {};
        name += static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch + 32 : ch);
    }
    return name.size() >= 2 ? name : std::string{};
}
// The board's upward speed (m/s): its physics' root body (skater_state.h).
std::optional<float> board_up_speed(std::uintptr_t base, std::uintptr_t component) noexcept {
    namespace st = addr::skater_state;
    const auto core = read<std::uintptr_t>(component + 0x70).value_or(0);
    const auto holder = core ? read<std::uintptr_t>(core + st::board_holder_offset).value_or(0) : 0;
    const auto physics = holder ? read<std::uintptr_t>(holder + st::board_physics_offset).value_or(0) : 0;
    if (!physics || read<std::uintptr_t>(physics).value_or(0) != base + st::board_physics_vtable) return std::nullopt;
    const auto bodies = read<std::uintptr_t>(physics + st::physics_bodies_offset).value_or(0);
    if (!bodies || read<std::uint32_t>(bodies).value_or(0) != st::board_body_count) return std::nullopt;
    if (read<std::uintptr_t>(bodies + st::body_owner_offset).value_or(0) != physics) return std::nullopt;
    const auto v = read<std::array<float, 3>>(bodies + st::body_velocity_offset);
    if (!v || !std::isfinite((*v)[1])) return std::nullopt;
    return (*v)[1];
}
std::string pop_of(float air) {
    if (!(air > 0)) return {};
    return air < 0.45f ? "low" : air < 0.65f ? "mid" : "high";
}

// ---- what the client thread asks -------------------------------------------------------------------
struct Plan {
    std::optional<Play> play;
    double started{};
    double controlled_until{};
    float display_radians{};
    std::optional<float> board_height; // keep_on_board(), with the controlled clip
    float from{};               // the clip's seconds at `started`
    std::optional<float> held;  // paused at these seconds of the clip
    std::uint64_t serial{};
    std::uint64_t hold_deadline{},hold_released_at{};
    std::vector<Replacement> replacements;
    bool allowed{};
    float record_seconds{}; // > 0: record this long, from the next update
    std::uint64_t record_serial{};
    std::optional<arm_reach::Goal> reach;
    double pose_until{};
    double reach_until{}, joints_until{}; // now_seconds() until which the reach holds, and the joints are read
    double local_pose_until{};            // ...and the whole pose is (local_pose())
    std::optional<BoardMount> board_mount; // board_mount(), until board_mount_until
    double board_mount_until{};
    Shown reach_shown{};
    std::optional<carry::Goal> carry;       // carry(), until carry_until
    double carry_until{};
    bool carry_push{};
    Shown carry_shown{};
    std::vector<std::uint16_t> joints_read; // joint(): the joints asked for, in order
    std::vector<PoseOffset> offsets;        // pose(), until offsets_until
    float offsets_weight{1};
    double offsets_until{};
    Shown offsets_shown{};
    bool offsets_still{};                   // the game's animation held under the pose
    // A pose for the other players alone, kept beside the one above: a first-person plugin draws its
    // own arms on its own screen and sends the others a whole third-person body. While it is live,
    // the pose above is drawn here and not sent.
    std::vector<PoseOffset> others_offsets; // pose(.., Shown::others), until others_until
    float others_weight{1};
    double others_until{};
};
// The game menu's character room (PR 297's studio room): the spot of the menu's skater, how far from
// it a rig counts as in the room, and the room's floor (measured 2026-10-10 on Stadium 1 and San
// Vansterdam, PR 230).
constexpr std::array<float, 3> room_spot{1.0f, -69.04f, -5.25f};
constexpr std::array<float, 3> room_reach{2.0f, 2.0f, 2.0f};
constexpr float room_floor = -69.99f;
constexpr std::uint16_t ground_joint = 375; // the skater's Ground joint: on the floor he stands or rides on
std::atomic<bool> room_watch{}, room_shown{};
std::atomic<double> room_seen_at{-1e9}, room_restore_until{};
// The menu skater's facing (its placement's rotation): the local skater faces the same way, as the room's camera expects.
std::mutex room_facing_mutex;
Quat room_facing{0, 0, 0, 1};
bool room_facing_valid{};
// Separate from the rig-writing plan: observing a menu pose never takes its ownership.
std::atomic<double> preview_until{};
struct PreviewSample {
    Joint place;
    std::uintptr_t entity{};
    double at{-1e9};
    std::uint64_t sequence{};
};
std::mutex preview_mutex;
std::atomic<double> native_pose_until{};
std::atomic<std::uint64_t> controlled_ticket{};
std::atomic<double> controlled_until{};
std::atomic<std::uintptr_t> native_pose_entity{};
std::mutex native_pose_mutex;
NativePose native_pose_sample;
double native_pose_at{};
std::uint64_t native_pose_generation{}, native_pose_sample_generation{}; // native_pose_mutex
std::array<PreviewSample, 2> preview_samples;
// The joints asked for as last evaluated (joint()), for the client thread.
std::mutex joints_mutex;
std::vector<std::pair<std::uint16_t, Joint>> joints_now;
std::uintptr_t joints_component{};
double joints_at{};
std::uint64_t joints_sequence{};
std::mutex pose_mutex;
PoseObservation pose_now;
double pose_at{};
// The whole pose as the game animated it (local_pose()), and when it was read.
std::vector<Joint> local_pose_now;
double local_pose_at{-1e9};
// The whole pose as it was last handed to the renderer (drawn_pose()), read while it is asked for.
std::atomic<double> drawn_pose_until{};
std::vector<Joint> drawn_pose_now;
double drawn_pose_at{-1e9};
// The client thread's: each joint asked for and when it was last.
std::vector<std::pair<std::uint16_t, double>> joints_asked;
std::mutex plan_mutex;
std::shared_ptr<const Plan> plan_now = std::make_shared<Plan>();
Plan plan_draft; // the client thread's, published as plan_now
std::atomic<double> render_seed_until{};
NativePose render_seed_sample; // native_pose_mutex
PoseSeedStamp render_seed_stamp;
double render_seed_at{};
std::uintptr_t render_seed_holder{};
std::shared_ptr<const Plan> render_seed_plan;
// Remember the upstream mount's before/after pair so an unchanged buffer
// cannot feed its previous visual mount back into a new native seed.
std::mutex board_seed_mutex;
struct BoardSeedUnderlay {
    PoseSeedStamp owner;
    std::uintptr_t buffer{};
    std::array<NativeBone, board_bones> before{}, written{};
    double at{};
};
BoardSeedUnderlay board_seed_underlay;
std::shared_ptr<const Plan> plan() {
    std::lock_guard lock(plan_mutex);
    return plan_now;
}
void publish() {
    auto next = std::make_shared<const Plan>(plan_draft);
    std::lock_guard lock(plan_mutex);
    plan_now = std::move(next);
}
std::atomic<std::uint64_t> finished_serial{}; // the play the animation thread saw finish
std::mutex playback_evidence_mutex;
PlaybackEvidence playback_observed;
bool observe_playback(std::uint64_t ticket,unsigned phase,float time=0) {
    if(!ticket)return false;
    std::lock_guard lock(playback_evidence_mutex);
    auto& evidence=playback_observed;
    if(evidence.ticket!=ticket)return false;
    if(phase==0 && std::isfinite(time)) {
        if(!evidence.samples)evidence.first_sample=time;
        evidence.last_sample=time;
        if(evidence.samples!=UINT64_MAX)++evidence.samples;
    } else if(phase==1 && evidence.writes!=UINT64_MAX)++evidence.writes;
    else if(phase==2) {
        if(evidence.draws!=UINT64_MAX)++evidence.draws;
        evidence.feet_valid=false;
        evidence.contact.reset();
    }
    return true;
}
std::mutex recorded_mutex;
std::shared_ptr<const Clip> recorded; // under recorded_mutex
std::atomic<bool> record_running{};

// ---- the animation thread's own ----------------------------------------------------------------------
struct Live {
    std::atomic<std::uintptr_t> base{}, component{}, board_holder{};
    std::vector<NativeBone> bones;
    std::vector<Joint> pose, custom, scratch;
    std::vector<Joint> sent; // the pose the others are sent, when it is not the one drawn (Shown)
    // A pose that asked for the body held still: the pose the game had when it first asked, and when
    // it was last used (taken again after half a second without).
    std::vector<Joint> still;
    double still_at{-1};
    float carry_push{};      // how much a foot is down pushing, eased (carry's push_straightens)
    // In the room: the placement written for the last render, and the game's own one before it.
    Joint room_written, game_placement;
    bool room_written_valid{}, game_placement_valid{};
    std::array<NativeBone, board_bones> board{};
    bool board_ok{};
    // A clip played on the floor (Play::floor): the floor's height, taken again for each new clip.
    float floor{};
    bool floor_valid{};
    const Clip* floor_clip{};
    // A game trick played as a replacement.
    bool game_air{};
    double game_takeoff{}, game_landing{-1};
    int game_ground{};
    float predicted_air{};
    const Replacement* game_trick{};
    std::shared_ptr<const Plan> game_plan; // keeps game_trick alive
    // Recording.
    std::atomic<std::uint64_t> record_serial{};
    double record_start{-1}, record_until{};
    Clip taking;
    bool taking_board{true}, was_air{};
    std::uint64_t failures{};
};
Live& live() {
    static auto* l = new Live;
    return *l;
}
void observe_preview(std::uintptr_t animation_interface, bool skater) {
    const double now = now_seconds();
    if (now > preview_until.load(std::memory_order_acquire) || animation_interface <= addr::native_skater::render_animation_interface_offset) return;
    const auto layout = multiplayer::read_native_pose_layout(peek, live().base.load(std::memory_order_acquire), animation_interface - addr::native_skater::render_animation_interface_offset, 512);
    if (!layout.buffer || layout.count != (skater ? skeleton_joints : board_bones)) return;
    std::array<NativeBone, 4> bones{};
    if (!peek(layout.buffer, bones.data(), sizeof(bones))) return;
    auto place = compose(joint_of(bones[0]), joint_of(bones[1]));
    if (!skater) place = compose(compose(place, joint_of(bones[2])), joint_of(bones[3]));
    if (!finite(place)) return;
    // The same measured room bounds used by hide_in_room; gameplay rigs are excluded.
    for (std::size_t i = 0; i < 3; ++i)
        if (!(std::abs(place.position[i] - room_spot[i]) < room_reach[i])) return;
    std::uintptr_t entity{};
    if (!skater) {
        try {
            entity = multiplayer::read_native_board_render_owner(peek, live().base.load(std::memory_order_acquire),
                animation_interface - addr::native_skater::render_animation_interface_offset);
        } catch (...) {} // Pose observation remains available when material ownership cannot be proved.
    }
    std::lock_guard lock(preview_mutex);
    auto& sample = preview_samples[skater ? 1 : 0];
    sample.entity = entity;
    sample.place = place;
    sample.at = now;
    ++sample.sequence;
}
// The pose to draw, from the animation thread to the render publication.
struct Pending {
    std::mutex mutex;
    std::uintptr_t buffer{};
    std::uint32_t first{}, last{};
    std::vector<NativeBone> bones; // [first, last)
    // Instead of bones: an offset-only pose, put on [first, last) as the body physics left it when drawn.
    std::vector<pose_offset::Delta> deltas;
    std::vector<PoseOffset> replay; // place/kept-child requests resolved on the current render pose
    float replay_weight{};
    std::vector<std::pair<std::uint16_t, pose_offset::Written>> written; // the render thread's, a joint each
    std::uintptr_t written_buffer{};
    std::uintptr_t written_interface{}, written_component{};
    double at{}, copied_at{};
    PlaybackFrame sample, drawn_sample, copied;
    // What the buffer held where the pose was written for the render, put back once the renderer has
    // copied the pose (on_drawn). The game does not set every part of every joint again before the next
    // animation update; it only puts back a stored pose after two of every three renders (2026-10-25, a
    // guard page on the buffer). Left in the buffer, the pose drawn went into the game's own passes and
    // into the next pose posed from it: a scale on top of the scale (a forearm at 0.001 was at 1e-6 the
    // next frame, and on to 0), an offset on the spine counted twice, its children placed against the
    // hips' posed scale, every third update; and it stayed when the pose ended (Filmer's own-view
    // forearm, 2026-10-22: the arms gone after Filmer stopped, and on foot the body physics lost the
    // skater).
    std::vector<NativeBone> game; // [game_first, game_first + size)
    std::uint32_t game_first{};
    std::uintptr_t game_buffer{}, game_interface{};
    std::uint64_t play_ticket{}, written_ticket{};
    std::uint64_t contact_ticket{};
    std::optional<Vec3> contact_anchor;
    std::optional<Quat> contact_rotation;
    std::optional<arm_reach::Placed> contact_attempt;
    Vec3 left_foot{}, right_foot{};
    std::uintptr_t feet_component{};
    bool feet_valid{};
    bool contact_reachable{};
    bool contact_body_frame_applied{};
    std::optional<PlaybackEvidence::Contact> contact_evidence;
    void clear_pose() {
        bones.clear();
        deltas.clear();
        replay.clear();
        written.clear();
        sample = {};
        play_ticket = 0;
        contact_ticket = 0;
        contact_anchor.reset();
        contact_rotation.reset();
        contact_attempt.reset();
        contact_evidence.reset();
        feet_valid = contact_reachable = contact_body_frame_applied = false;
    }
};
Pending& pending() {
    static auto* p = new Pending;
    return *p;
}
// Where the board's mount goes in the world, and how much of that.
struct PendingBoard {
    std::mutex mutex;
    Joint mount;
    float weight{};
    double at{};
    std::vector<BoardMount::Bone> bones; // a plugin's own places for bones under the mount (board_mount)
};
PendingBoard& pending_board() {
    static auto* p = new PendingBoard;
    return *p;
}
PoseSeedStamp seed_owner() {
    auto& l = live(); // Caller holds native_pose_mutex.
    return {l.base.load(std::memory_order_acquire), native_pose_entity.load(std::memory_order_acquire),
        l.component.load(std::memory_order_acquire), l.board_holder.load(std::memory_order_acquire),
        native_pose_generation};
}
bool seed_plan_clear(const Plan& p, double now) {
    return p.allowed && !board_pose::mount_modified() && !p.play && p.replacements.empty() && !record_running.load(std::memory_order_acquire) &&
        !(p.reach && now < p.reach_until) && !(p.carry && now < p.carry_until) &&
        !(p.board_mount && now < p.board_mount_until) &&
        (p.offsets.empty() || now >= p.offsets_until) &&
        (p.others_offsets.empty() || now >= p.others_until) &&
        !room_shown.load(std::memory_order_acquire) &&
        now >= room_restore_until.load(std::memory_order_acquire);
}
// Called before this render puts any overlay on the body. Read both rigs twice;
// a partially updated native buffer is never published as an entry seed.
void capture_render_seed(std::uintptr_t component, std::uintptr_t holder, const Pending& pending_pose) {
    const double at = now_seconds();
    if (at >= render_seed_until.load(std::memory_order_acquire)) return;
    const auto snap = plan();
    if (!seed_plan_clear(*snap, at) || !pending_pose.bones.empty() || !pending_pose.deltas.empty() ||
        !pending_pose.replay.empty() || !pending_pose.written.empty()) return;
    {
        auto& board = pending_board();
        std::lock_guard lock(board.mutex);
        if (board.weight > 0) return;
    }
    PoseSeedStamp owner;
    {
        std::lock_guard lock(native_pose_mutex);
        owner = seed_owner();
    }
    if (owner.component != component || !pose_seed_current(owner, owner, at, at)) return;
    const auto body = multiplayer::read_native_pose_layout(peek, owner.base, holder, 512);
    const auto board = multiplayer::read_native_pose_layout(peek, owner.base, owner.board_holder, 64);
    if (!body.buffer || body.count != skeleton_joints || !board.buffer || board.count != board_bones) return;
    thread_local std::array<NativeBone, skeleton_joints> bones, checked_body;
    std::array<NativeBone, board_bones> deck{}, checked_board{};
    {
        // Serialize with our board writer. Native changes are caught by the
        // second read; no engine lock or physics write is introduced here.
        std::lock_guard lock(board_seed_mutex);
        if (!peek(body.buffer, bones.data(), sizeof(bones)) ||
            !peek(board.buffer, deck.data(), sizeof(deck)) ||
            !peek(body.buffer, checked_body.data(), sizeof(checked_body)) ||
            !peek(board.buffer, checked_board.data(), sizeof(checked_board)) ||
            std::memcmp(bones.data(), checked_body.data(), sizeof(bones)) ||
            std::memcmp(deck.data(), checked_board.data(), sizeof(deck))) return;
        const auto& under = board_seed_underlay;
        if (under.owner == owner && under.buffer == board.buffer &&
            std::memcmp(&deck[1], &under.written[1], sizeof(NativeBone)*(board_bones-1)) == 0) {
            if (!pose_seed_current(under.owner, owner, under.at, at)) return;
            deck = under.before;
        }
    }
    const auto body_after = multiplayer::read_native_pose_layout(peek, owner.base, holder, 512);
    const auto board_after = multiplayer::read_native_pose_layout(peek, owner.base, owner.board_holder, 64);
    if (body_after.buffer != body.buffer || body_after.count != body.count ||
        board_after.buffer != board.buffer || board_after.count != board.count ||
        read<std::uintptr_t>(component + addr::native_skater::component_animation_holder_offset).value_or(0) != holder || plan() != snap) return;
    if (!seed_plan_clear(*snap, now_seconds())) return;
    NativePose sample;
    sample.joints.reserve(skeleton_joints);
    for (const auto& bone : bones) {
        const auto joint = joint_of(bone);
        if (!finite(joint)) return;
        sample.joints.push_back(joint);
    }
    for (std::size_t i = 0; i <= board_mount_joint; ++i)
        if (!finite(joint_of(deck[i]))) return;
    sample.board = relative(world(sample.joints, placement_joint),
        compose(board_parent(deck), joint_of(deck[board_mount_joint])));
    if (!finite(sample.board)) return;
    sample.base = owner.base; sample.entity = owner.entity;
    std::lock_guard lock(native_pose_mutex);
    if (!pose_seed_current(owner, seed_owner(), at, now_seconds())) return;
    sample.sequence = render_seed_sample.sequence + 1;
    render_seed_sample = std::move(sample);
    render_seed_stamp = owner; render_seed_at = at; render_seed_plan = snap; render_seed_holder = holder;
}

// What other players get of the local skater: the same joints as the renderer.
struct SentPose {
    std::mutex mutex;
    std::uintptr_t component{};
    std::uint32_t first{}, last{};
    std::vector<Joint> joints;
    double at{};
};
SentPose& sent_pose() {
    static auto* value = new SentPose;
    return *value;
}

void finish_recording(Live& l) {
    record_running.store(false, std::memory_order_release);
    l.record_start = -1;
    auto clip = std::make_shared<Clip>(std::move(l.taking));
    l.taking = {};
    if (clip->times.size() < 2) return;
    if (!l.taking_board) clip->board.clear();
    std::lock_guard lock(recorded_mutex);
    recorded = std::move(clip);
}
void record_frame(Live& l, double at, const std::optional<bool>& air) {
    if (l.record_start < 0) {
        l.record_start = at;
        l.taking = {};
        l.taking.joints = skeleton_joints;
        l.taking_board = true;
        l.was_air = air && *air;
    }
    const float t = static_cast<float>(at - l.record_start);
    l.taking.times.push_back(t);
    l.taking.frames.insert(l.taking.frames.end(), l.pose.begin(), l.pose.begin() + skeleton_joints);
    const auto placement = world(l.pose, placement_joint);
    if (l.board_ok) l.taking.board.push_back(relative(placement, compose(board_parent(l.board), joint_of(l.board[board_mount_joint]))));
    else l.taking_board = false;
    const bool up = air && *air;
    if (up && !l.was_air && l.taking.takeoff < 0) l.taking.takeoff = t;
    if (!up && l.was_air && l.taking.takeoff >= 0 && l.taking.landing < 0) l.taking.landing = t;
    l.was_air = up;
    if (at >= l.record_until || l.taking.times.size() >= 900) finish_recording(l);
}

// The game's own board in this placement. The board's buffer still holds what the last
// draw put there, and what was under it is kept beside it.
std::optional<float> native_board_height(const Live& l, const Joint& placement) {
    if (!l.board_ok) return std::nullopt;
    auto deck = l.board;
    {
        std::lock_guard lock(board_seed_mutex);
        const auto& drawn = board_seed_underlay;
        if (drawn.buffer && std::memcmp(&deck[1], &drawn.written[1], sizeof(NativeBone) * (board_bones - 1)) == 0) deck = drawn.before;
    }
    const auto board = relative(placement, compose(board_parent(deck), joint_of(deck[board_mount_joint])));
    if (!finite(board)) return std::nullopt;
    return board_height(board);
}

// The clip sampled at `seconds` (l.custom, its board `board`) moved onto the floor where the skater stands
// (Play::floor): the joints hanging from the placement joint get the clip's rise and turn since its first
// frame, as the game places the skater from that joint and it is never written; the rise puts the board's
// lowest point on the floor before the takeoff and after the landing, and between them follows the arc
// of a jump as long as the clip's air, unless the clip rises by itself (as a recording does), never under
// the floor. The floor is the Ground joint's height, taken again for each new clip and while in the air.
void place_on_floor(Live& l, const Clip& clip, float seconds, const Joint& placement, Joint* board, bool airborne) {
    if (&clip != l.floor_clip) {
        l.floor_clip = &clip;
        l.floor_valid = false;
    }
    if (!l.floor_valid || airborne) {
        l.floor = world(l.pose, ground_joint).position[1];
        l.floor_valid = std::isfinite(l.floor);
    }
    const auto& shape = board_shape(clip);
    // The height of the board's lowest point at `t` in the clip's own space, and its placement joint's.
    const auto board_y = [&](float t, float& placed_y) {
        l.scratch.resize(clip.joints);
        clip.sample(t, l.scratch);
        const auto placed = world(l.scratch, placement_joint);
        placed_y = placed.position[1];
        Joint rel;
        return clip.sample_board(t, rel) ? lowest_point(compose(placed, board_on_feet(clip, t, l.scratch, rel)), shape)
                                         : world(l.scratch, right_foot_joint).position[1] - 0.18f;
    };
    const std::span<const Joint> sampled(l.custom.data(), std::min<std::size_t>(l.custom.size(), clip.joints));
    if (board) *board = board_on_feet(clip, seconds, sampled, *board);
    const auto& start = clip.frame(0)[placement_joint];
    const auto& now_clip = l.custom[placement_joint];
    const auto turn = normalised(multiply(conjugate(start.rotation), now_clip.rotation));
    float placed_now{}, placed_up{}, placed_down{};
    const float low_now = board_y(seconds, placed_now);
    float rise_y = now_clip.position[1] - start.position[1];
    if (l.floor_valid) {
        const float up = std::max(clip.takeoff, 0.0f), down = clip.landing > up ? clip.landing : up;
        if (seconds <= up || seconds >= down || down <= up) rise_y = l.floor - low_now;
        else {
            const float s_up = l.floor - board_y(up, placed_up), s_down = l.floor - board_y(down, placed_down);
            const float u = (seconds - up) / (down - up);
            const bool own_jump = placed_now - (placed_up + (placed_down - placed_up) * u) > 0.12f;
            const float air = down - up;
            const float arc = own_jump ? 0.0f : 9.81f * air * air / 8.0f * 4 * u * (1 - u);
            rise_y = std::max(s_up + (s_down - s_up) * u + arc, l.floor - low_now);
        }
        rise_y += placed_now - placement.position[1];
    }
    const auto rise = rotate(conjugate(l.pose[placement_joint].rotation), {0, rise_y, 0});
    for (std::size_t i = 2; i < sampled.size(); ++i) {
        if (parent(static_cast<std::uint16_t>(i)) != placement_joint) continue;
        auto& j = l.custom[i];
        const auto moved = rotate(turn, j.position);
        for (std::size_t a = 0; a < 3; ++a) j.position[a] = rise[a] + moved[a];
        j.rotation = normalised(multiply(turn, j.rotation));
    }
    if (board) {
        const auto moved = rotate(turn, board->position);
        for (std::size_t a = 0; a < 3; ++a) board->position[a] = rise[a] + moved[a];
        board->rotation = normalised(multiply(turn, board->rotation));
    }
}

// What a clip's pose did, for one log line every 2 s while a clip plays (the size of a game trick's
// skater changed back and forth fast in the room): animation updates, renders that drew the clip's pose
// and renders that did not (it was stale or the buffer had moved), the scale and height written, and
// other skeletons the room hid.
struct Probe {
    std::mutex mutex;
    int updates{}, drawn{}, stale{}, moved{}, hidden{};
    float place_scale[2]{1e9f, -1e9f}, hips_scale[2]{1e9f, -1e9f}, hips_y[2]{1e9f, -1e9f}, root_scale[2]{1e9f, -1e9f};
    // From one update to the next: the most the hips moved, and the body's size (head to right foot).
    float size[2]{1e9f, -1e9f}, times[2]{1e9f, -1e9f};
    // The live skater's placement joint above his Ground joint, and the hips above the placement, as
    // the game posed him (a game clip holds its placement at the hips).
    float place_above[2]{1e9f, -1e9f}, hips_above[2]{1e9f, -1e9f};
    float hips_step{}, size_step{}, last_size{-1};
    Vec3 last_hips{1e9f, 1e9f, 1e9f};
    // Per joint, the most its local turn (degrees) and place (mm) changed from one update to the next:
    // in the game's pose as it came in, and in the pose written.
    std::vector<Joint> last_in, last_out;
    std::vector<float> in_turn, in_move, out_turn, out_move;
    static float angle(const Quat& a, const Quat& b) {
        const float d = std::abs(a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]);
        return 2 * std::acos(std::min(d, 1.0f)) * 57.29578f;
    }
    static float apart(const Vec3& a, const Vec3& b) {
        return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])) * 1000;
    }
    static void step(std::span<const Joint> now, std::vector<Joint>& last, std::vector<float>& turn, std::vector<float>& move) {
        turn.resize(now.size());
        move.resize(now.size());
        if (last.size() == now.size())
            for (std::size_t i = 0; i < now.size(); ++i) {
                turn[i] = std::max(turn[i], angle(now[i].rotation, last[i].rotation));
                move[i] = std::max(move[i], apart(now[i].position, last[i].position));
            }
        last.assign(now.begin(), now.end());
    }
    // The three joints that changed most, as "joint:turn/move".
    static std::string worst(const std::vector<float>& turn, const std::vector<float>& move) {
        std::vector<std::size_t> order(turn.size());
        for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::sort(order.begin(), order.end(), [&](auto a, auto b) { return turn[a] + move[a] * 0.1f > turn[b] + move[b] * 0.1f; });
        std::string out;
        for (std::size_t k = 0; k < std::min<std::size_t>(3, order.size()); ++k)
            out += std::format("{}{}:{:.1f}deg/{:.0f}mm", k ? " " : "", order[k], turn[order[k]], move[order[k]]);
        return out;
    }
    void range(float (&r)[2], float v) {
        r[0] = std::min(r[0], v);
        r[1] = std::max(r[1], v);
    }
    void reset() {
        updates = drawn = stale = moved = hidden = 0;
        for (auto* r : {&place_scale, &hips_scale, &hips_y, &root_scale, &size, &times, &place_above, &hips_above}) (*r)[0] = 1e9f, (*r)[1] = -1e9f;
        hips_step = size_step = 0;
        std::fill(in_turn.begin(), in_turn.end(), 0.0f);
        std::fill(in_move.begin(), in_move.end(), 0.0f);
        std::fill(out_turn.begin(), out_turn.end(), 0.0f);
        std::fill(out_move.begin(), out_move.end(), 0.0f);
    }
};
Probe& probe() {
    static auto* p = new Probe;
    return *p;
}

// ---- the animation thread ------------------------------------------------------------------------
void on_animation(std::uintptr_t component) noexcept {
    auto& l = live();
    if (!component || component != l.component.load(std::memory_order_acquire)) return;
    const auto error = GetLastError();
    try {
        const auto snap = plan();
        const bool wants_record = snap->record_seconds > 0 && snap->record_serial != l.record_serial.load(std::memory_order_acquire);
        const bool busy = record_running.load(std::memory_order_acquire) || wants_record;
        const double now = now_seconds();
        const bool reaching = snap->reach && now < snap->reach_until;
        const bool joints_wanted = (now < snap->joints_until && !snap->joints_read.empty()) || now < snap->local_pose_until;
        const bool joints_asked_for = now < snap->joints_until && !snap->joints_read.empty();
        const bool pose_wanted = now < snap->pose_until ||
            now < native_pose_until.load(std::memory_order_acquire) ||
            now < render_seed_until.load(std::memory_order_acquire);
        const bool posing = !snap->offsets.empty() && now < snap->offsets_until;
        const bool posing_others = !snap->others_offsets.empty() && now < snap->others_until;
        // (With a pose of their own for the others, the pose for everyone is this screen's alone.)
        const Shown offsets_shown = posing_others && snap->offsets_shown == Shown::everyone ? Shown::me : snap->offsets_shown;
        const bool carrying = snap->carry && now < snap->carry_until;
        const bool in_room = room_shown.load(std::memory_order_acquire);
        const bool mounting = snap->board_mount && now < snap->board_mount_until;
        // (The room's placement the last render left in the pose is taken back out by the updates after the
        // room, for as long as its own skater is given back: without it the body physics read the skater as
        // standing in the room, far under the map, and he fell from there when the room was left.)
        const bool after_room = now < room_restore_until.load(std::memory_order_acquire);
        if (!busy && !reaching && !carrying && !joints_wanted && !posing && !posing_others && !in_room && !mounting && !l.room_written_valid &&
            !after_room && !pose_wanted &&
            (!snap->allowed || (!snap->play && snap->replacements.empty()))) {
            std::lock_guard lock(pending().mutex);
            pending().clear_pose();
            SetLastError(error);
            return;
        }
        std::uintptr_t base{}, pose_entity{};
        std::uint64_t pose_generation{};
        {
            std::lock_guard lock(native_pose_mutex);
            if (component != l.component.load(std::memory_order_acquire)) {
                SetLastError(error);
                return;
            }
            base = l.base.load(std::memory_order_acquire);
            pose_entity = native_pose_entity.load(std::memory_order_acquire);
            pose_generation = native_pose_generation;
        }
        const auto holder = read<std::uintptr_t>(component + 0xa0);
        if (!holder || !*holder) throw std::runtime_error("the skater has no animation yet");
        const auto layout = multiplayer::read_native_pose_layout(peek, base, *holder, 512);
        if (!layout.buffer) throw std::runtime_error("the skater's pose is still loading");
        if (layout.count != skeleton_joints)
            throw std::runtime_error(std::format("the skater has {} joints, not the standard {}", layout.count, skeleton_joints));
        l.board_ok = false;
        if (const auto bh = l.board_holder.load(std::memory_order_acquire)) {
            const auto bl = multiplayer::read_native_pose_layout(peek, base, bh, 64);
            l.board_ok = bl.buffer && bl.count == board_bones && peek(bl.buffer, l.board.data(), sizeof(l.board)) &&
                         finite(compose(board_parent(l.board), joint_of(l.board[board_mount_joint])));
        }
        l.bones.resize(layout.count);
        if (!peek(layout.buffer, l.bones.data(), l.bones.size() * sizeof(NativeBone))) throw std::runtime_error("the skater's pose is unreadable");
        // The room's placement that the last render wrote stays in this buffer when the animation update
        // leaves joint 1 alone, and the body physics reads the buffer next: it took the skater for 269 m
        // below where he is and bailed him every 3.5 s. The game's own placement goes back first.
        const auto read_placement = joint_of(l.bones[placement_joint]);
        bool rooms = l.room_written_valid && read_placement.scale == l.room_written.scale && read_placement.rotation == l.room_written.rotation &&
                     read_placement.position == l.room_written.position;
        // A placement that stands in the room is the room's, the one last recorded or not. The pose stays in
        // the buffer after a render in the room, and a render that wrote an update's pose after the next
        // update had read the buffer left one this update never recorded: it was taken for the game's own
        // and put back as such from then on, so the body physics had the skater in the room for good, 269 m
        // under where he stood, falling, and the game set him up again every 3 s until the room was left
        // (the game's log of 2026-11-17: 64 teleports to the same spot, 3.17 s apart). The game never has a
        // skater of its own there (the menu's is another skeleton).
        if (!rooms && (l.room_written_valid || after_room)) {
            const auto stands = compose(joint_of(l.bones[0]), read_placement).position;
            rooms = std::abs(stands[0] - room_spot[0]) < 0.5f && std::abs(stands[2] - room_spot[2]) < 0.5f && stands[1] > room_floor - 5 &&
                    stands[1] < room_floor + 30;
            if (rooms) {
                static std::atomic<std::uint64_t> seen{};
                static std::atomic<double> said{-1e9};
                const auto count = seen.fetch_add(1, std::memory_order_relaxed) + 1;
                if (const double told = now_seconds(); told - said.load(std::memory_order_acquire) >= 10) {
                    said.store(told, std::memory_order_release);
                    logging::log(Level::info, Channel::skater,
                                 "Character room: the pose came back with a room placement that was not the last one recorded ({} so far); the game's own was put back.",
                                 count);
                }
            }
        }
        if (rooms) {
            if (l.game_placement_valid) {
                auto& b = l.bones[placement_joint];
                std::memcpy(b.scale.data(), l.game_placement.scale.data(), 12);
                b.rotation = l.game_placement.rotation;
                std::memcpy(b.position.data(), l.game_placement.position.data(), 12);
                (void)poke(layout.buffer + placement_joint * sizeof(NativeBone), &b, sizeof(NativeBone));
            }
        } else if (finite(read_placement)) {
            l.game_placement = read_placement;
            l.game_placement_valid = true;
        }
        if (!room_shown.load(std::memory_order_acquire)) l.room_written_valid = false;
        l.pose.resize(layout.count);
        for (std::size_t i = 0; i < layout.count; ++i) l.pose[i] = joint_of(l.bones[i]);
        if (pose_wanted && std::all_of(l.pose.begin(), l.pose.end(), anim_studio::finite)) {
            std::lock_guard lock(pose_mutex);
            pose_now.joints = l.pose;
            pose_now.component = component;
            ++pose_now.sequence;
            pose_at = now;
        }
        if (now < snap->local_pose_until) {
            std::lock_guard lock(joints_mutex);
            local_pose_now = l.pose;
            local_pose_at = now;
        }
        if (snap->play) {
            auto& pr = probe();
            std::lock_guard probe_lock(pr.mutex);
            Probe::step(l.pose, pr.last_in, pr.in_turn, pr.in_move);
            const auto placed = world(l.pose, placement_joint);
            pr.range(pr.place_above, placed.position[1] - world(l.pose, ground_joint).position[1]);
            pr.range(pr.hips_above, world(l.pose, hips_joint).position[1] - placed.position[1]);
        }
        const double at = now_seconds();
        const auto air = in_the_air(base, component);
        if (pose_wanted && l.board_ok) {
            const auto placement = world(l.pose, placement_joint);
            const auto board = relative(placement, compose(board_parent(l.board), joint_of(l.board[board_mount_joint])));
            if (pose_entity && finite(board) && std::all_of(l.pose.begin(), l.pose.end(), [](const auto& j) { return finite(j); })) {
                std::lock_guard lock(native_pose_mutex);
                // A client owner change during evaluation cannot relabel the
                // old body/board pose as the new skater's seed.
                if (pose_generation == native_pose_generation) {
                    native_pose_sample.joints = l.pose;
                    native_pose_sample.board = board;
                    native_pose_sample.base = base;
                    native_pose_sample.entity = pose_entity;
                    ++native_pose_sample.sequence;
                    native_pose_sample_generation = pose_generation;
                    native_pose_at = at;
                }
            }
        }
        // Recording: the pose as the game animated it, before anything here changes it.
        if (wants_record) {
            l.record_serial.store(snap->record_serial, std::memory_order_release);
            l.record_start = -1;
            l.record_until = at + std::clamp(snap->record_seconds, 0.2f, 10.0f);
            record_running.store(true, std::memory_order_release);
        }
        if (record_running.load(std::memory_order_acquire)) record_frame(l, at, air);
        // The character room: the skater drawn on its floor, facing as the menu's skater does, as high
        // above the floor as he is above his own ground. Everything after this hangs from it.
        if (in_room) {
            const auto live_placement = world(l.pose, placement_joint);
            Joint room = live_placement;
            {
                std::lock_guard lock(room_facing_mutex);
                if (room_facing_valid) room.rotation = room_facing;
            }
            const float above = live_placement.position[1] - world(l.pose, ground_joint).position[1];
            room.position = {room_spot[0], room_floor + above, room_spot[2]};
            if (const auto local = relative(l.pose[0], room); finite(local)) l.pose[placement_joint] = local;
        }

        const Clip* clip = nullptr;
        float t = -1, weight = 0;
        if (snap->allowed && snap->play && snap->play->clip && !snap->play->clip->empty() &&
            (!snap->controlled_until || at < snap->controlled_until)) {
            // A clip played in place from when it was asked for.
            const auto& p = *snap->play;
            clip = p.clip.get();
            const float elapsed = static_cast<float>(at - snap->started);
            const float blend = std::max(p.blend, 0.0f);
            const float run = snap->held ? *snap->held : snap->from + elapsed * std::max(p.speed, 0.05f);
            const float length = clip->duration();
            if (p.loop && length > 0) t = std::fmod(run, length);
            else t = std::min(run, length);
            weight = blend > 0 ? std::clamp(elapsed / blend, 0.0f, 1.0f) : 1.0f;
            if (!p.loop && !snap->held && run >= length) {
                const float after = (run - length) / std::max(p.speed, 0.05f);
                weight = std::min(weight, blend > 0 ? 1 - std::clamp(after / blend, 0.0f, 1.0f) : 0.0f);
                if (weight <= 0) finished_serial.store(snap->serial, std::memory_order_release);
            }
            if(snap->held && snap->hold_deadline) {
                const auto fading=owned_hold_weight(GetTickCount64(),snap->hold_deadline,snap->hold_released_at,blend);
                weight=std::min(weight,fading);
                if(fading<=0)finished_serial.store(snap->serial,std::memory_order_release);
            }
        } else if (snap->allowed && !snap->replacements.empty() && air) {
            // A game trick with a replacement: the clip plays on the body from the takeoff, blended in
            // and out, its air stretched to this one's.
            if (*air) {
                if (!l.game_air) {
                    l.game_air = true;
                    l.game_takeoff = at;
                    l.game_landing = -1;
                    l.game_trick = nullptr;
                    l.game_plan = snap;
                    l.predicted_air = 0;
                }
                l.game_ground = 0;
                if (l.predicted_air == 0 && at - l.game_takeoff >= 0.03) {
                    const double elapsed = at - l.game_takeoff;
                    const auto vy = board_up_speed(base, component);
                    l.predicted_air = vy && *vy > 0.3f
                                          ? static_cast<float>(std::clamp(2 * (*vy + 9.81 * elapsed) / 9.81 - elapsed, 0.15, 3.0)) : -1.0f;
                    l.game_trick = nullptr;
                }
                if (at - l.game_takeoff < 0.25 && l.game_plan) {
                    const auto name = trick_of(component);
                    const auto pop = pop_of(l.predicted_air);
                    const Replacement* found = nullptr;
                    for (const auto& r : l.game_plan->replacements)
                        if (r.trick == name && r.clip && (r.pop == pop || (r.pop.empty() && !found))) found = &r;
                    l.game_trick = found;
                }
            } else if (l.game_air && ++l.game_ground >= 3) {
                l.game_air = false;
                l.game_landing = at;
            }
            if (const auto* trick = l.game_trick) {
                const auto& c = *trick->clip;
                const float speed = std::max(trick->speed, 0.1f);
                if (l.game_air && c.takeoff >= 0) {
                    float rate = speed;
                    if (l.predicted_air > 0 && c.landing > c.takeoff) rate *= (c.landing - c.takeoff) / l.predicted_air;
                    t = c.takeoff + static_cast<float>(at - l.game_takeoff) * rate;
                    weight = std::clamp(static_cast<float>(at - l.game_takeoff) / 0.08f, 0.0f, 1.0f);
                    if (c.landing > c.takeoff) t = std::min(t, c.landing);
                } else if (l.game_landing > 0 && c.landing >= 0) {
                    const float after = static_cast<float>(at - l.game_landing) * speed;
                    const float span = std::max(0.05f, std::min(0.35f, c.duration() - c.landing));
                    t = std::min(c.landing + after, c.duration());
                    weight = 1 - std::clamp(after / span, 0.0f, 1.0f);
                    if (weight <= 0) {
                        l.game_trick = nullptr;
                        l.game_plan.reset();
                        l.game_landing = -1;
                        t = -1;
                    }
                }
                if (l.game_trick) clip = &c;
            }
        }

        std::size_t first = 0, last = 0; // [first, last) of l.pose written
        // A pose over a body held still: every joint but the skater's placement as the game had it
        // when the pose first asked, so that none of the game's idle shows under it. The whole body
        // is then written, as a clip's is.
        if (posing && snap->offsets_still && !in_room) {
            if (l.still.size() != layout.count || at - l.still_at > 0.5) l.still = l.pose;
            l.still_at = at;
            for (std::size_t i = 2; i < layout.count; ++i) l.pose[i] = l.still[i];
            first = 2;
            last = layout.count;
        }
        Joint board_target;
        float board_weight = 0;
        // An owned clip can finish by fading to the native pose. A zero authored
        // weight still needs a rendered endpoint receipt; the entry blend must
        // have completed before that receipt can acknowledge playback.
        const bool controlled_sample = !in_room && snap->controlled_until && snap->play &&
            clip == snap->play->clip.get() && t >= 0 && weight >= .999f;
        if (clip && t >= 0) weight *= clip->weight(t);
        if (clip && t >= 0 && weight > 0) {
            const auto placement = world(l.pose, placement_joint);
            l.custom.resize(layout.count);
            std::copy(l.pose.begin(), l.pose.end(), l.custom.begin());
            clip->sample(t, std::span<Joint>(l.custom.data(), std::min<std::size_t>(l.custom.size(), clip->joints)));
            // A joint the clip only turns stands where the skater's own build has it.
            for (std::size_t i = 0; i < std::min<std::size_t>(l.custom.size(), clip->joints); ++i)
                if (clip->keeps_position(i)) l.custom[i].position = l.pose[i].position;
            Joint rel;
            const bool has_board = clip->sample_board(t, rel);
            if (snap->play && snap->play->floor && clip == snap->play->clip.get() && clip->joints > left_foot_joint)
                place_on_floor(l, *clip, t, placement, has_board ? &rel : nullptr, air && *air);
            if (snap->play && clip == snap->play->clip.get() && snap->display_radians != 0)
                (void)display_turn(l.custom, has_board ? &rel : nullptr, snap->display_radians);
            bool lifted = false;
            if (has_board && snap->play && clip == snap->play->clip.get() && snap->board_height)
                if (const auto height = native_board_height(l, placement))
                    lifted = display_lift(l.custom, rel, *height - *snap->board_height);
            if (has_board) {
                board_target = compose(placement, rel);
                board_weight = weight;
            }
            blend_body_pose(l.pose, l.custom, *clip, weight,
                snap->play && clip == snap->play->clip.get() && (snap->display_radians != 0 || lifted));
            first = 2;
            last = layout.count;
        }
        // [first, last) of a pose grown to take in [from, to).
        const auto widen = [](std::size_t& first, std::size_t& last, std::size_t from, std::size_t to) {
            if (last > first) {
                first = std::min(first, from);
                last = std::max(last, to);
            } else {
                first = from;
                last = to;
            }
        };
        // Joints turned, scaled and moved, or set to a place (pose_place.h), after the clip; then something
        // carried; then an arm reaching. Each goes into the pose drawn, the pose sent, or both (Shown), and
        // its joints join what is written (a joint's children too, when they are kept where they were).
        const auto pose_joints = [&](std::vector<Joint>& pose, std::size_t& first, std::size_t& last) {
            const auto changed = pose_replay::apply(pose, snap->offsets, snap->offsets_weight);
            if (changed.last > changed.first) widen(first, last, changed.first, changed.last);
        };
        const auto pose_others = [&](std::vector<Joint>& pose, std::size_t& first, std::size_t& last) {
            const auto changed = pose_replay::apply(pose, snap->others_offsets, snap->others_weight);
            if (changed.last > changed.first) widen(first, last, changed.first, changed.last);
        };
        if (carrying && snap->carry_push) {
            // Pushing on the board: the knees mostly straighten while the foot is down (eased, from the
            // pose as the animation left it).
            const float pushing = carry::pushing(std::span<const Joint>(l.pose.data(), l.pose.size()));
            l.carry_push += (pushing - l.carry_push) * 0.256f;
        } else {
            l.carry_push = 0.0f;
        }
        const auto carry_item = [&](std::vector<Joint>& pose, std::size_t& first, std::size_t& last) {
            auto goal = *snap->carry;
            goal.crouch *= 1.0f - 0.65f * l.carry_push;
            if (carry::carry(std::span<Joint>(pose.data(), pose.size()), goal).valid)
                widen(first, last, carry::written.front(), carry::written.back() + 1u);
        };
        const auto reach_arm = [&](std::vector<Joint>& pose, std::size_t& first, std::size_t& last) {
            const auto& goal = *snap->reach;
            if (arm_reach::reach(std::span<Joint>(pose.data(), pose.size()), goal).valid)
                widen(first, last, arm_reach::first_written(goal.hand), arm_reach::last_written(goal.hand) + 1u);
        };
        const auto for_everyone = [](bool on, Shown shown) { return on && shown == Shown::everyone; };
        // With no other layer to bake, keep the requests until drawing. Physics changes both the
        // joints and their placement after animation; cached local bones lose those changes and a
        // world goal moves with the newer placement. Other layers retain their existing baked path.
        const bool at_draw = posing && offsets_shown != Shown::others && last <= first && !in_room &&
                              !(carrying && snap->carry_shown != Shown::others) && !(reaching && snap->reach_shown != Shown::others);
        if (for_everyone(posing, offsets_shown)) pose_joints(l.pose, first, last);
        if (for_everyone(carrying, snap->carry_shown)) carry_item(l.pose, first, last);
        if (for_everyone(reaching, snap->reach_shown)) reach_arm(l.pose, first, last);
        // What only the others see goes on a copy that is sent; what only you see, on the pose drawn.
        const bool split = (posing && offsets_shown != Shown::everyone) || posing_others || (carrying && snap->carry_shown != Shown::everyone) ||
                           (reaching && snap->reach_shown != Shown::everyone);
        std::size_t sent_from = first, sent_to = last;
        if (split) {
            l.sent = l.pose;
            const auto apply = [&](Shown who, bool on, Shown shown, const auto& step) {
                if (!on || shown != who) return;
                if (who == Shown::others) step(l.sent, sent_from, sent_to);
                else step(l.pose, first, last);
            };
            for (const auto who : {Shown::others, Shown::me}) {
                apply(who, posing, offsets_shown, pose_joints);
                apply(who, posing_others, Shown::others, pose_others);
                apply(who, carrying, snap->carry_shown, carry_item);
                apply(who, reaching, snap->reach_shown, reach_arm);
            }
        }
        if (joints_asked_for) {
            const std::span<const Joint> pose(l.pose.data(), l.pose.size());
            thread_local std::vector<std::pair<std::uint16_t, Joint>> placed;
            placed.clear();
            for (const auto index : snap->joints_read)
                if (index < pose.size())
                    if (const auto w = anim_studio::world(pose, index); anim_studio::finite(w)) placed.emplace_back(index, w);
            std::lock_guard lock(joints_mutex);
            joints_now.swap(placed);
            joints_component=component;
            joints_at=at;
            ++joints_sequence;
        }
        // In the room the placement is written too (it is the room's), and nothing else need change.
        if (in_room) {
            if (last > first) first = std::min<std::size_t>(first, placement_joint);
            else first = placement_joint, last = placement_joint + 1u;
        }
        if (controlled_sample && weight == 0 && last <= first) {
            auto& p = pending();
            std::lock_guard lock(p.mutex);
            p.buffer = layout.buffer;
            p.first = p.last = 0;
            p.bones.clear();p.deltas.clear();p.replay.clear();
            p.at = at;
            p.sample = {snap->serial, 0, snap->play->clip, t,
                l.base.load(std::memory_order_acquire),
                native_pose_entity.load(std::memory_order_acquire), 0};
        } else if (at_draw && last > first) {
            thread_local std::vector<pose_offset::Delta> deltas;
            deltas.clear();
            const bool only_deltas = std::all_of(snap->offsets.begin(), snap->offsets.end(), [](const PoseOffset& o) { return !o.place && !o.keep_children && !o.scale_to; });
            if (only_deltas)
                for (const auto& o : snap->offsets)
                    if (o.joint >= 2 && o.joint < layout.count) pose_offset::add(deltas, o.joint, o.rotation, o.scale, o.offset, snap->offsets_weight);
            auto& p = pending();
            std::lock_guard lock(p.mutex);
            p.buffer = layout.buffer;
            p.first = static_cast<std::uint32_t>(first);
            p.last = static_cast<std::uint32_t>(last);
            p.bones.clear();
            p.sample = {};
            p.deltas = deltas;
            if (only_deltas) p.replay.clear();
            else p.replay = snap->offsets;
            p.replay_weight = snap->offsets_weight;
            p.at = at;
            p.play_ticket=0;
        } else if (last > first) {
            for (std::size_t i = first; i < last; ++i)
                if (!finite(l.pose[i])) throw std::runtime_error("a clip made a broken pose; nothing was written");
            for (std::size_t i = first; i < last; ++i) {
                auto& b = l.bones[i];
                const auto& j = l.pose[i];
                std::memcpy(b.scale.data(), j.scale.data(), 12);
                b.rotation = j.rotation;
                std::memcpy(b.position.data(), j.position.data(), 12);
            }
            if (in_room && first <= placement_joint && placement_joint < last) {
                l.room_written = joint_of(l.bones[placement_joint]);
                l.room_written_valid = true;
            }
            // Written when the pose goes to the renderer (on_render): the body physics rebuild this
            // buffer after the animation update.
            {
                auto& p = pending();
                std::lock_guard lock(p.mutex);
                p.buffer = layout.buffer;
                p.first = static_cast<std::uint32_t>(first);
                p.last = static_cast<std::uint32_t>(last);
                p.bones.assign(l.bones.begin() + static_cast<std::ptrdiff_t>(first), l.bones.begin() + static_cast<std::ptrdiff_t>(last));
                p.deltas.clear();
                p.replay.clear();
                p.at = at;
                p.sample = {};
                if (controlled_sample)
                    p.sample = {snap->serial, 0, snap->play->clip, t,
                        l.base.load(std::memory_order_acquire),
                        native_pose_entity.load(std::memory_order_acquire), 0};
                p.play_ticket=snap->play && clip==snap->play->clip.get() ? snap->serial : 0;
                observe_playback(p.play_ticket,0,t);
            }
            if (clip) {
                auto& pr = probe();
                std::lock_guard probe_lock(pr.mutex);
                ++pr.updates;
                pr.range(pr.root_scale, l.pose[0].scale[0]);
                pr.range(pr.place_scale, world(l.pose, placement_joint).scale[0]);
                const auto hips = world(l.pose, hips_joint);
                pr.range(pr.hips_scale, hips.scale[0]);
                pr.range(pr.hips_y, hips.position[1]);
                const auto head = world(l.pose, 103).position, foot = world(l.pose, 10).position;
                const float size = std::sqrt((head[0] - foot[0]) * (head[0] - foot[0]) + (head[1] - foot[1]) * (head[1] - foot[1]) +
                                             (head[2] - foot[2]) * (head[2] - foot[2]));
                pr.range(pr.size, size);
                pr.range(pr.times, t);
                if (pr.last_hips[0] < 1e8f) {
                    float d = 0;
                    for (std::size_t a = 0; a < 3; ++a) d += (hips.position[a] - pr.last_hips[a]) * (hips.position[a] - pr.last_hips[a]);
                    pr.hips_step = std::max(pr.hips_step, std::sqrt(d));
                }
                if (pr.last_size >= 0) pr.size_step = std::max(pr.size_step, std::abs(size - pr.last_size));
                pr.last_hips = hips.position;
                pr.last_size = size;
                Probe::step(l.pose, pr.last_out, pr.out_turn, pr.out_move);
            }
        } else {
            auto& p = pending();
            std::lock_guard lock(p.mutex);
            p.clear_pose();
        }
        // What the others are sent: the pose drawn, or its own copy (Shown). Other players are never
        // sent the room: from joint 2 on only.
        const auto& sent = split ? l.sent : l.pose;
        if (!split) sent_from = first, sent_to = last;
        if (sent_to > sent_from) {
            for (std::size_t i = sent_from; i < sent_to; ++i)
                if (!finite(sent[i])) throw std::runtime_error("a pose for the others was broken; nothing was sent");
            const std::size_t sent_first = std::max<std::size_t>(sent_from, 2);
            auto& sp = sent_pose();
            std::lock_guard sent_lock(sp.mutex);
            sp.component = component;
            sp.first = static_cast<std::uint32_t>(sent_first);
            sp.last = static_cast<std::uint32_t>(std::max(sent_to, sent_first));
            sp.joints.assign(sent.begin() + static_cast<std::ptrdiff_t>(sent_first), sent.begin() + static_cast<std::ptrdiff_t>(std::max(sent_to, sent_first)));
            sp.at = at;
        }
        // A plugin's own place for the board, when no clip has one: in the world, or under the skater's
        // placement as it is this update (in the room, the room's).
        bool mounted = false;
        if (mounting && board_weight <= 0 && l.board_ok) {
            board_target = snap->board_mount->with_skater ? compose(world(l.pose, placement_joint), snap->board_mount->place) : snap->board_mount->place;
            board_weight = std::clamp(snap->board_mount->weight, 0.0f, 1.0f);
            mounted = true;
        }
        auto& pb = pending_board();
        std::lock_guard lock(pb.mutex);
        pb.weight = board_weight > 0 && finite(board_target) ? board_weight : 0;
        pb.mount = board_target;
        pb.at = at;
        if (mounted) pb.bones = snap->board_mount->bones;
        else pb.bones.clear();
    } catch (const std::exception& e) {
        if (l.failures++ % 600 == 0) logging::log(Level::warning, Channel::skater, "Plugin animation: {}", e.what());
    } catch (...) {
    }
    SetLastError(error);
}

// What other players get of the local skater: the clip, as drawn here.
// What the others are sent of a joint: the pose's scale with its place, since a place under a scaled
// joint (keep_children, or one placed relative to another joint or the world) is worked out with that
// scale in it; sent without it, the joint landed up to a thousand times its distance away. And no
// joint further from its parent than any part of a body is: a place may be far off in the parent's
// frame, and the others would draw the skater's arms and head across the map.
constexpr float sent_scale_floor = 0.001f, sent_scale_ceiling = 10.0f, farthest_sent_joint = 4.0f;
void on_send(std::uintptr_t component, std::vector<multiplayer::Transform>& skater) noexcept {
    try {
        auto& sp = sent_pose();
        std::lock_guard lock(sp.mutex);
        if (component != sp.component || now_seconds() - sp.at > 0.15 || sp.last > skater.size()) return;
        for (std::uint32_t i = sp.first; i < sp.last; ++i) {
            const auto& j = sp.joints[i - sp.first];
            skater[i].rotation = j.rotation;
            auto position = j.position;
            const float length = std::sqrt(position[0] * position[0] + position[1] * position[1] + position[2] * position[2]);
            if (length > farthest_sent_joint)
                for (auto& axis : position) axis *= farthest_sent_joint / length;
            skater[i].position = position;
            for (std::size_t a = 0; a < 3; ++a) skater[i].scale[a] = std::clamp(j.scale[a], sent_scale_floor, sent_scale_ceiling);
        }
    } catch (...) {
    }
}

// The room's own skater and board (the menu's): hidden while the local skater shows in the room, given
// back after it. A skater is hidden by a tiny scale on its placement joint (a move, or scale 0, can move
// the game's camera or hide the room), a board by scale 0 on every bone. The game does not set the
// scale again, so it is given back here (PR 297's hide_in_room).
void hide_in_room(std::uintptr_t animation_interface, bool skater) noexcept {
    const bool hide = room_shown.load(std::memory_order_acquire), watch = room_watch.load(std::memory_order_acquire);
    if (!hide && !watch && now_seconds() > room_restore_until.load(std::memory_order_acquire)) return;
    auto& l = live();
    const auto holder = animation_interface - 0xc0;
    const auto layout = multiplayer::read_native_pose_layout(peek, l.base.load(std::memory_order_acquire), holder, 512);
    if (!layout.buffer || layout.count != (skater ? skeleton_joints : board_bones)) return;
    std::array<NativeBone, 3> b{};
    if (!peek(layout.buffer, b.data(), sizeof(b))) return;
    const auto at = compose(compose(joint_of(b[0]), joint_of(b[1])), skater ? Joint{} : joint_of(b[2])).position;
    for (std::size_t i = 0; i < 3; ++i)
        if (!(std::abs(at[i] - room_spot[i]) < room_reach[i])) return;
    if (skater) {
        room_seen_at.store(now_seconds(), std::memory_order_release);
        // Its facing is taken while the walk looks for it, not once our skater shows: the Skaters page
        // still turns its own skater when the mouse drags (the plugin orbiting its camera), and ours
        // turned with it and sprang back when the drag ended.
        if (b[1].scale[0] >= 0.01f && !hide) {
            const auto placed = compose(joint_of(b[0]), joint_of(b[1]));
            std::lock_guard lock(room_facing_mutex);
            room_facing = placed.rotation;
            room_facing_valid = finite(placed);
        }
        const float scale = hide ? 0.001f : 1.0f;
        if ((b[1].scale[0] < 0.01f) == hide) return;
        if (hide) {
            auto& pr = probe();
            std::lock_guard probe_lock(pr.mutex);
            ++pr.hidden;
            // Said now and then: a skater hidden again and again is one something else keeps showing, and
            // the local skater's own must never be the one hidden.
            static std::atomic<double> said{-1e9};
            if (const double now = now_seconds(); now - said.load(std::memory_order_acquire) >= 10) {
                said.store(now, std::memory_order_release);
                const auto component = l.component.load(std::memory_order_acquire);
                const auto own = component ? read<std::uintptr_t>(component + 0xa0) : std::optional<std::uintptr_t>{};
                logging::log(Level::info, Channel::skater, "Character room: a skater standing in the room was hidden ({} hidden so far; it is {}the local skater's).",
                             pr.hidden, own && *own == holder ? "" : "not ");
            }
        }
        const std::array<float, 3> s3{scale, scale, scale};
        (void)poke(layout.buffer + sizeof(NativeBone), s3.data(), sizeof(s3));
        return;
    }
    const float scale = hide ? 0.0f : 1.0f;
    if ((b[2].scale[0] == 0.0f) == hide) return;
    for (std::uint32_t i = 0; i < layout.count; ++i) {
        const std::array<float, 3> s3{scale, scale, scale};
        (void)poke(layout.buffer + i * sizeof(NativeBone), s3.data(), sizeof(s3));
    }
}

// A pose that was made and did not reach the picture is said (at most once in ten seconds): a plugin
// that poses the skater otherwise sees nothing, and nothing says why.
void say_not_drawn(const char* why, std::atomic<double>& last) noexcept {
    const double now = now_seconds();
    if (now - last.load(std::memory_order_acquire) < 10) return;
    last.store(now, std::memory_order_release);
    logging::log(Level::warning, Channel::skater, "Plugin animation: a pose was not drawn: {}.", why);
}

// The local skater's pose handed to the renderer: the clip's pose goes in now, over whatever the
// body physics left there, each joint's own lanes only (each bone's 4th lane stays).
void on_render(std::uintptr_t animation_interface) noexcept {
    auto& l = live();
    const auto component = l.component.load(std::memory_order_acquire);
    if (!component) return;
    const auto error = GetLastError();
    try {
        const auto holder = read<std::uintptr_t>(component + 0xa0);
        if (!holder || !*holder || animation_interface != *holder + 0xc0) {
            observe_preview(animation_interface, true);
            hide_in_room(animation_interface, true);
            SetLastError(error);
            return;
        }
        auto& p = pending();
        std::lock_guard lock(p.mutex);
        p.game.clear(); p.drawn_sample={}; // only ever what this render wrote over
        p.written_ticket=0;
        p.feet_valid=false;
        p.contact_reachable=false;
        p.contact_body_frame_applied=false;
        p.contact_evidence.reset();
        p.contact_attempt.reset();
        capture_render_seed(component, *holder, p);
        // The pose as the renderer is handed it, for a plugin that asks (drawn_pose): read before anything
        // here goes on it. A joint still holding what the last render put on it (the game did not set it
        // again) is given as it was before that.
        if (const double asked = now_seconds(); asked < drawn_pose_until.load(std::memory_order_acquire)) {
            const auto shown = multiplayer::read_native_pose_layout(peek, l.base.load(std::memory_order_acquire), *holder, 512);
            thread_local std::vector<NativeBone> bones;
            thread_local std::vector<Joint> pose;
            bones.resize(shown.count);
            if (shown.buffer && shown.count == skeleton_joints && peek(shown.buffer, bones.data(), bones.size() * sizeof(NativeBone))) {
                pose.resize(bones.size());
                for (std::size_t i = 0; i < bones.size(); ++i) pose[i] = joint_of(bones[i]);
                if (p.written_buffer == shown.buffer)
                    for (const auto& [joint, written] : p.written)
                        if (joint < pose.size()) pose[joint] = pose_offset::before_delta(pose[joint], written);
                std::lock_guard pose_lock(joints_mutex);
                drawn_pose_now = pose;
                drawn_pose_at = asked;
            }
        }
        const auto count = [](int Probe::*n) {
            auto& pr = probe();
            std::lock_guard probe_lock(pr.mutex);
            ++(pr.*n);
        };
        if (p.sample.ticket && p.bones.empty() && p.deltas.empty() && p.replay.empty() &&
            now_seconds() - p.at <= .1) {
            const auto layout = multiplayer::read_native_pose_layout(peek, l.base.load(std::memory_order_acquire), *holder, 512);
            if (layout.buffer == p.buffer && layout.count == skeleton_joints) {
                // The authored fade has ended. Acknowledge the native pose only
                // after its draw; never overwrite its post-physics bone buffer.
                p.drawn_sample = p.sample;
                p.game_interface = animation_interface;
            }
            SetLastError(error);
            return;
        }
        if ((p.bones.empty() && p.deltas.empty() && p.replay.empty()) || now_seconds() - p.at > 0.1) {
            if (!p.bones.empty() || !p.deltas.empty() || !p.replay.empty()) {
                count(&Probe::stale);
                // (One left behind by a pose that ended long ago is nobody's now.)
                static std::atomic<double> said{-1e9};
                if (now_seconds() - p.at < 5) say_not_drawn("the skater's animation has not been worked out since it was made", said);
            }
            SetLastError(error);
            return;
        }
        const auto layout = multiplayer::read_native_pose_layout(peek, l.base.load(std::memory_order_acquire), *holder, 512);
        if (layout.buffer != p.buffer || layout.count != skeleton_joints || p.last > layout.count || p.first >= p.last) {
            count(&Probe::moved);
            static std::atomic<double> said{-1e9};
            say_not_drawn("the pose the renderer was handed is not the one it was made for", said);
            SetLastError(error);
            return;
        }
        count(&Probe::drawn);
        if (p.written_buffer != layout.buffer || p.written_interface != animation_interface || p.written_component != component)
            p.written.clear();
        p.written_buffer = layout.buffer;
        p.written_interface = animation_interface;
        p.written_component = component;
        if (!p.replay.empty()) {
            // Reference joints can be outside the written interval. Resolve on the complete current
            // skeleton, then publish only the affected range with its unrequested native lanes intact.
            thread_local std::vector<NativeBone> drawn;
            thread_local pose_replay::Written candidate;
            drawn.resize(layout.count);
            if (!peek(layout.buffer, drawn.data(), drawn.size() * sizeof(NativeBone))) {
                SetLastError(error);
                return;
            }
            pose_replay::Range range;
            candidate = p.written;
            if (pose_replay::draw(drawn, p.replay, p.replay_weight, candidate, p.game, range) &&
                poke(layout.buffer + range.first * sizeof(NativeBone), drawn.data() + range.first, p.game.size() * sizeof(NativeBone))) {
                p.written.swap(candidate);
                p.game_first = range.first;
                p.game_buffer = layout.buffer;
                p.game_interface = animation_interface;
            } else p.game.clear();
            SetLastError(error);
            return;
        }
        thread_local std::vector<NativeBone> current;
        current.resize(p.last - p.first);
        if (!peek(layout.buffer + p.first * sizeof(NativeBone), current.data(), current.size() * sizeof(NativeBone))) {
            SetLastError(error);
            return;
        }
        p.game = current;
        if (!p.deltas.empty()) {
            for (const auto& d : p.deltas) {
                if (d.joint < p.first || d.joint >= p.last) continue;
                auto& b = current[d.joint - p.first];
                auto was = std::find_if(p.written.begin(), p.written.end(), [&](const auto& w) { return w.first == d.joint; });
                const auto before = pose_offset::before_delta(joint_of(b), was != p.written.end() ? std::optional(was->second) : std::nullopt);
                const auto after = pose_offset::apply(before, d);
                // As a broken clip writes nothing: a joint the renderer cannot draw is left as the game set it.
                if (!anim_studio::finite(after)) continue;
                std::memcpy(b.scale.data(), after.scale.data(), 12);
                b.rotation = after.rotation;
                std::memcpy(b.position.data(), after.position.data(), 12);
                if (was == p.written.end()) was = p.written.insert(p.written.end(), {d.joint, {}});
                was->second = {before, joint_of(b)};
            }
        } else {
            for (std::size_t i = 0; i < current.size(); ++i) {
                std::memcpy(current[i].scale.data(), p.bones[i].scale.data(), 12);
                current[i].rotation = p.bones[i].rotation;
                std::memcpy(current[i].position.data(), p.bones[i].position.data(), 12);
            }
        }
        // Physics can change placement between animation evaluation and draw.
        // Resolve an owned held endpoint against the placement read here, then
        // restore these render-only rotations through the existing on_drawn path.
        const auto contact_plan=plan();
        if(p.play_ticket && p.deltas.empty() && p.first==2 && p.last==skeleton_joints &&
           contact_plan->serial==p.play_ticket && contact_plan->allowed && contact_plan->held &&
           contact_plan->hold_deadline && contact_plan->play && contact_plan->play->contact) {
            const auto& play=*contact_plan->play;
            const auto elapsed=static_cast<float>(now_seconds()-contact_plan->started);
            const float entering=play.blend>0?std::clamp(elapsed/play.blend,0.f,1.f):1.f;
            const float weight=std::min(entering,owned_hold_weight(GetTickCount64(),contact_plan->hold_deadline,
                contact_plan->hold_released_at,play.blend));
            std::array<NativeBone,2> placement{};
            if(weight>0 && peek(layout.buffer,placement.data(),sizeof(placement))) {
                thread_local std::array<Joint,skeleton_joints> rendered;
                for(std::size_t i=0;i<placement.size();++i)rendered[i]=joint_of(placement[i]);
                // A levelled held contact owns its one blend from the current
                // native draw pose, not from the earlier animation blend.
                for(std::size_t i=0;i<current.size();++i)
                    rendered[i+2]=joint_of(play.contact->level_body?p.game[i]:current[i]);
                // Only for solving: the game's own scales are never written back.
                if(play.contact->level_body)(void)even_scales(rendered);
                if(p.contact_ticket!=p.play_ticket) {
                    p.contact_ticket=p.play_ticket;
                    const auto foot=world(rendered,play.contact->joint);
                    p.contact_rotation.reset();
                    p.contact_anchor=!play.contact->level_body && finite(foot)?arm_reach::plane_point(foot.position,
                        play.contact->point,play.contact->normal):std::nullopt;
                    if(play.contact->frame && !play.contact->level_body) {
                        const auto target=held_contact_target(rendered,*play.clip,play.at,
                            play.contact->joint,*play.contact->frame,play.contact->point,play.contact->normal,play.contact->level_body);
                        p.contact_anchor=target?std::optional(target->position):std::nullopt;
                        if(target)p.contact_rotation=target->rotation;
                    }
                }
                if(play.contact->level_body && play.contact->frame) {
                    std::optional<arm_reach::Placed> anchor;
                    if(p.contact_anchor && p.contact_rotation)
                        anchor=arm_reach::Placed{*p.contact_anchor,*p.contact_rotation};
                    p.contact_body_frame_applied=blend_held_surface_contact(rendered,*play.clip,play.at,
                        play.contact->joint,*play.contact->frame,play.contact->point,play.contact->normal,weight,anchor,&p.contact_attempt);
                    p.contact_reachable=p.contact_body_frame_applied;
                    if(p.contact_reachable) {
                        p.contact_anchor=anchor->position;p.contact_rotation=anchor->rotation;
                    }
                }
                // The limb-only path retains its existing endpoint. Levelled
                // contacts above commit their endpoint only after a full solve.
                if(p.contact_anchor && !play.contact->level_body) {
                    const auto reached=arm_reach::reach_joint(rendered,play.contact->joint,*p.contact_anchor,weight,p.contact_rotation);
                    p.contact_reachable=reached.valid && reached.reached;
                }
                if(p.contact_reachable)
                    for(std::size_t i=0;i<current.size();++i) {
                        current[i].rotation=rendered[i+2].rotation;
                        std::memcpy(current[i].position.data(),rendered[i+2].position.data(),12);
                    }
            }
        }
        if (poke(layout.buffer + p.first * sizeof(NativeBone), current.data(), current.size() * sizeof(NativeBone))) {
            p.drawn_sample=p.sample;
            p.game_first = p.first;
            p.game_buffer = layout.buffer;
            p.game_interface = animation_interface;
            p.written_ticket=p.play_ticket;
            const bool tracked=observe_playback(p.written_ticket,1);
            // Read only the two placement joints not owned by this clip. The
            // remaining transforms are the exact values just written above.
            // Publish this measurement only after the matching draw callback.
            if(tracked && p.first==2 && p.last==skeleton_joints && p.deltas.empty()) {
                std::array<NativeBone,2> placement{};
                if(peek(layout.buffer,placement.data(),sizeof(placement))) {
                    thread_local std::array<Joint,skeleton_joints> rendered;
                    for(std::size_t i=0;i<placement.size();++i)rendered[i]=joint_of(placement[i]);
                    for(std::size_t i=0;i<current.size();++i)rendered[i+2]=joint_of(current[i]);
                    const auto left=world(rendered,left_foot_joint);
                    const auto right=world(rendered,right_foot_joint);
                    if(finite(left) && finite(right)) {
                        p.left_foot=left.position;p.right_foot=right.position;
                        p.feet_component=component;p.feet_valid=true;
                        const auto measured_target=p.contact_attempt?std::optional(p.contact_attempt->position):p.contact_anchor;
                        if(contact_plan->serial==p.written_ticket && contact_plan->play && contact_plan->play->contact &&
                           contact_plan->play->contact->frame && measured_target) {
                            const auto& contact=*contact_plan->play->contact;
                            const auto foot=world(rendered,contact.joint);
                            if(finite(foot)) {
                                const auto normal=rotate(foot.rotation,contact.frame->normal);
                                auto reference=foot.position;
                                for(std::size_t k=0;k<3;++k)reference[k]-=normal[k]*contact.frame->clearance*foot.scale[0];
                                const auto target_error=std::hypot(foot.position[0]-(*measured_target)[0],
                                    foot.position[1]-(*measured_target)[1],foot.position[2]-(*measured_target)[2]);
                                p.contact_evidence=PlaybackEvidence::Contact{contact.joint,reference,normal,target_error,p.contact_reachable,p.contact_body_frame_applied};
                            }
                        }
                    }
                }
            }
            // In the room the pose is left in the buffer once it is drawn, as it was before a drawn pose was
            // taken back off (on_drawn). The game goes on to this buffer after the renderer has copied it to
            // decide whether the skater is in the picture at all: with his placement given back, he stood a
            // kilometre from the camera again, and the room showed his board and no skater. The animation
            // update puts the game's own placement back before the body physics reads it (room_written).
            if (room_shown.load(std::memory_order_acquire) && p.first <= placement_joint && p.deltas.empty()) p.game.clear();
        } else {
            p.game.clear();
        }
    } catch (...) {
    }
    SetLastError(error);
}

// The renderer has copied the pose: the buffer gets back what the game had there.
void on_drawn(std::uintptr_t animation_interface) noexcept {
    const auto error = GetLastError();
    try {
        auto& p = pending();
        std::lock_guard lock(p.mutex);
        if (animation_interface == p.game_interface && p.drawn_sample.ticket) {
            const auto sequence = p.copied.sequence;
            p.copied = p.drawn_sample;
            p.copied.sequence = sequence == UINT64_MAX ? sequence : sequence + 1;
            p.copied_at = now_seconds();
            p.drawn_sample = {};
        }
        if (!p.game.empty() && animation_interface == p.game_interface) {
            observe_playback(p.written_ticket,2);
            if(p.written_ticket && p.feet_valid && live().component.load(std::memory_order_acquire)==p.feet_component) {
                std::lock_guard evidence_lock(playback_evidence_mutex);
                if(playback_observed.ticket==p.written_ticket && playback_observed.component==p.feet_component) {
                    playback_observed.feet_drawn_at=GetTickCount64();
                    playback_observed.left_foot=p.left_foot;
                    playback_observed.right_foot=p.right_foot;
                    playback_observed.feet_valid=true;
                    playback_observed.contact=p.contact_evidence;
                }
            }
            if(poke(p.game_buffer + p.game_first * sizeof(NativeBone), p.game.data(), p.game.size() * sizeof(NativeBone)))
                p.written.clear(); // The restored native pose must not be mistaken for our previous overlay.
        }
        p.game.clear();
        p.written_ticket=0;
        p.feet_valid=false;
    } catch (...) {
    }
    SetLastError(error);
}

// The board as the game had it before the mount of the render that has just run on this thread went on
// (take_board_before_mount).
struct BoardBefore {
    std::uintptr_t animation_interface{};
    std::array<NativeBone, board_bones> bones{};
};
thread_local BoardBefore board_before;

// The board's pose, just before it goes to the renderer: the whole rig moved so its mount lands where
// the clip has it.
void on_board_render(std::uintptr_t animation_interface, std::uintptr_t /*render_data*/) noexcept {
    auto& l = live();
    const auto error = GetLastError();
    try {
        const auto bh = l.board_holder.load(std::memory_order_acquire);
        if (!bh || animation_interface != bh + 0xc0) {
            observe_preview(animation_interface, false);
            hide_in_room(animation_interface, false);
            SetLastError(error);
            return;
        }
        Joint target;
        float weight{};
        thread_local std::vector<BoardMount::Bone> placed; // the render thread's, kept between frames
        placed.clear();
        {
            auto& pb = pending_board();
            std::lock_guard lock(pb.mutex);
            if (pb.weight > 0 && now_seconds() - pb.at < 0.1) {
                target = pb.mount;
                weight = pb.weight;
                placed = pb.bones;
            }
        }
        // The trucks and wheels (every bone under the deck's mount) as they were when a clip took the
        // board: the game's board physics goes on moving them for its own deck, which the clip turns and
        // flips somewhere else, and they shook. Held, they ride the deck. The render thread's own.
        static std::array<NativeBone, board_bones> held{};
        static bool holding = false;
        // What the last render left in the board's pose, and the game's own board under it: a pose that comes
        // by again still holding it (the game did not set the board again) is the game's as it was then, not a
        // board of the game's to mount from or to give a plugin as the game's.
        static std::array<NativeBone, board_bones> written{}, under{};
        static bool wrote = false;
        board_before.animation_interface = 0;
        if (weight <= 0) holding = wrote = false;
        if (weight > 0) {
            PoseSeedStamp owner;
            { std::lock_guard lock(native_pose_mutex); owner = seed_owner(); }
            std::lock_guard seed_lock(board_seed_mutex);
            const auto layout = multiplayer::read_native_pose_layout(peek, l.base.load(std::memory_order_acquire), bh, 64);
            std::array<NativeBone, board_bones> b{};
            if (layout.buffer && layout.count == board_bones && peek(layout.buffer, b.data(), sizeof(b))) {
                if (wrote && std::memcmp(&b[1], &written[1], sizeof(NativeBone) * (board_bones - 1)) == 0) b = under;
                else under = b;
                // The board a plugin reads (reskate.board.bones) is the game's: a plugin that works its mount
                // out from the game's board (a trick's edit on top of it) was handed its own board of the frame
                // before, and the edit went on top of itself each tick (reported 2026-11-17: the wrong tricks).
                board_before.animation_interface = animation_interface;
                board_before.bones = under;
                if (!holding) {
                    held = b;
                    holding = true;
                }
                // The deck's mount too: placed from a mount the physics had moved, the deck and the
                // trucks under it came apart.
                for (std::uint32_t i = board_mount_joint; i < board_bones; ++i) b[i] = held[i];
                // A plugin's own places for bones under the mount (the trucks set at rest on the deck, a truck
                // turned by a key): held as taken, a truck stood however the game's board physics had it at
                // that moment, and a board taken while its trucks were turned kept them hanging off the deck.
                for (const auto& bone : placed) {
                    if (bone.bone <= board_mount_joint || bone.bone >= board_bones) continue;
                    auto& place = b[bone.bone];
                    if (bone.rotation) place.rotation = *bone.rotation;
                    if (bone.position) std::memcpy(place.position.data(), bone.position->data(), 12);
                }
                (void)poke(layout.buffer + board_mount_joint * sizeof(NativeBone), &b[board_mount_joint], (board_bones - board_mount_joint) * sizeof(NativeBone));
                const auto now_mount = compose(board_parent(b), joint_of(b[board_mount_joint]));
                Joint want = target;
                want.rotation = slerp(now_mount.rotation, target.rotation, weight);
                for (std::size_t i = 0; i < 3; ++i) want.position[i] = now_mount.position[i] + (target.position[i] - now_mount.position[i]) * weight;
                want.scale = now_mount.scale;
                const auto mount_local = joint_of(b[board_mount_joint]);
                const auto root_world = compose(want, relative(mount_local, Joint{}));
                const auto root_local = relative(joint_of(b[0]), root_world);
                if (finite(root_local)) {
                    auto& r = b[1];
                    r.rotation = root_local.rotation;
                    std::memcpy(r.position.data(), root_local.position.data(), 12);
                    (void)poke(layout.buffer + sizeof(NativeBone), &r, sizeof(NativeBone));
                }
                written = b;
                wrote = true;
                board_seed_underlay = {owner, layout.buffer, under, written, now_seconds()};
            }
        }
    } catch (...) {
    }
    SetLastError(error);
}

bool hooked{};
bool playback_requested{};
std::string failure;
std::uint64_t serial{};
std::uint64_t borrowed_play{};
}

void watch_room(bool on) noexcept { room_watch.store(on, std::memory_order_release); }
bool room_skater_seen() noexcept { return now_seconds() - room_seen_at.load(std::memory_order_acquire) < 0.5; }
bool shown_in_room() noexcept { return room_shown.load(std::memory_order_acquire); }
std::array<float, 3> room_floor_spot() noexcept { return {room_spot[0], room_floor, room_spot[2]}; }
void show_in_room(bool on) noexcept {
    if (room_shown.exchange(on, std::memory_order_acq_rel) && !on) room_restore_until.store(now_seconds() + 3, std::memory_order_release);
}
void play(std::optional<Play> clip) {
    controlled_ticket.store(0,std::memory_order_release);
    borrowed_play = 0;
    plan_draft.hold_deadline=plan_draft.hold_released_at=0;
    plan_draft.controlled_until = 0;
    plan_draft.display_radians = 0;
    plan_draft.board_height.reset();
    plan_draft.play = std::move(clip);
    plan_draft.started = now_seconds();
    plan_draft.from = plan_draft.play ? plan_draft.play->at : 0;
    plan_draft.held = plan_draft.play && plan_draft.play->paused ? std::optional(plan_draft.from) : std::nullopt;
    plan_draft.serial = ++serial;
    publish();
}
std::uint64_t try_play(Play clip) {
    if (!can_play() || !clip.clip || clip.clip->empty() ||
        !std::isfinite(clip.speed) || clip.speed <= 0 || !std::isfinite(clip.blend) || clip.blend < 0 ||
        !std::isfinite(clip.at) || clip.at < 0 || clip.at >= clip.clip->duration() ||
        clip.loop || clip.paused || serial == UINT64_MAX) return 0;
    play(std::move(clip));
    borrowed_play = plan_draft.serial;
    {
        std::lock_guard lock(playback_evidence_mutex);
        playback_observed={};playback_observed.ticket=borrowed_play;
        playback_observed.component=live().component.load(std::memory_order_acquire);
    }
    return borrowed_play;
}
std::uint64_t try_hold(Play clip,std::uint64_t deadline) {
    if(!can_play() || !owned_hold_deadline(GetTickCount64(),deadline) || !clip.clip || clip.clip->empty() ||
       !std::isfinite(clip.clip->duration()) || clip.clip->duration()<=0 ||
       !std::isfinite(clip.at) || clip.at<0 || clip.at>clip.clip->duration() ||
       !std::isfinite(clip.speed) || clip.speed<=0 || !std::isfinite(clip.blend) || clip.blend<0 || clip.blend>1 ||
       clip.loop || serial==UINT64_MAX)return 0;
    if(clip.contact && (clip.contact->joint>=clip.clip->joints || clip.contact->joint<2 ||
       !std::all_of(clip.contact->point.begin(),clip.contact->point.end(),
           [](float value){return std::isfinite(value) && std::abs(value)<1e6f;}) ||
       !arm_reach::plane_point(clip.contact->point,clip.contact->point,clip.contact->normal) ||
       (clip.contact->frame && !arm_reach::valid_contact_frame(*clip.contact->frame))))return 0;
    // Publish the pause and its expiry together; no intermediate unbounded
    // paused plan is ever visible to the animation thread.
    controlled_ticket.store(0,std::memory_order_release);
    plan_draft.controlled_until=0;
    plan_draft.display_radians=0;
    plan_draft.board_height.reset();
    clip.paused=true;borrowed_play=0;plan_draft.play=std::move(clip);
    plan_draft.started=now_seconds();plan_draft.from=plan_draft.play->at;
    plan_draft.held=plan_draft.from;plan_draft.serial=++serial;
    plan_draft.hold_deadline=deadline;plan_draft.hold_released_at=0;
    publish();borrowed_play=plan_draft.serial;
    {
        std::lock_guard lock(playback_evidence_mutex);
        playback_observed={};playback_observed.ticket=borrowed_play;
        playback_observed.component=live().component.load(std::memory_order_acquire);
    }
    return borrowed_play;
}
bool release_play(std::uint64_t ticket) {
    const auto released=owned_hold_release(ticket,borrowed_play,plan_draft.serial,plan_draft.hold_deadline,
        plan_draft.held.has_value(),plan_draft.hold_released_at,GetTickCount64());
    if(!released)return false;
    if(!plan_draft.hold_released_at) {
        plan_draft.hold_released_at=*released;publish();
    }
    return true;
}
std::optional<PlaybackEvidence> playback_evidence(std::uint64_t ticket) noexcept {
    try {
        std::lock_guard lock(playback_evidence_mutex);
        if(ticket && playback_observed.ticket==ticket)return playback_observed;
    } catch(...) {}
    return std::nullopt;
}
bool can_play() noexcept {
    return hooked && plan_draft.allowed && live().component.load(std::memory_order_acquire) && !playing();
}
std::uint64_t try_play_controlled(Play clip) {
    clip.paused = false;
    const auto ticket = try_play(std::move(clip));
    if (ticket) {
        plan_draft.held = plan_draft.from;
        plan_draft.controlled_until = now_seconds() + .15;
        controlled_until.store(plan_draft.controlled_until,std::memory_order_release);
        controlled_ticket.store(ticket,std::memory_order_release);
        publish();
    }
    return ticket;
}
bool seek_owned(std::uint64_t ticket, float seconds) {
    return seek_owned(ticket, seconds, 0);
}
bool seek_owned(std::uint64_t ticket, float seconds, float display_radians) {
    if (!std::isfinite(display_radians)) return false;
    if (!controlled_play_current(ticket) || !owns_play(ticket) || !plan_draft.held ||
        !std::isfinite(seconds) || seconds < 0 || seconds > plan_draft.play->clip->duration()) return false;
    plan_draft.held = seconds;
    plan_draft.display_radians = std::remainder(display_radians, 6.283185307179586f);
    plan_draft.controlled_until = now_seconds() + .15;
    controlled_until.store(plan_draft.controlled_until,std::memory_order_release);
    publish();
    return true;
}
bool keep_on_board(std::uint64_t ticket, float height) {
    if (!std::isfinite(height) || std::abs(height) > 4 || !controlled_play_current(ticket) || !owns_play(ticket)) return false;
    plan_draft.board_height = height;
    publish();
    return true;
}
bool replace_owned(std::uint64_t ticket, std::shared_ptr<const Clip> clip, float seconds) {
    if (!controlled_play_current(ticket) || !owns_play(ticket) || !plan_draft.held ||
        !clip || clip->empty() || !std::isfinite(clip->duration()) || clip->duration() <= 0 ||
        !std::isfinite(seconds) || seconds < 0 || seconds > clip->duration()) return false;
    plan_draft.play->clip = std::move(clip);
    plan_draft.held = seconds;
    // Keep started: blending again from the native pose would flash through
    // that pose between two continuous externally authored phases.
    plan_draft.controlled_until = now_seconds() + .15;
    controlled_until.store(plan_draft.controlled_until,std::memory_order_release);
    publish();
    return true;
}
bool controlled_play_current(std::uint64_t ticket) noexcept {
    return ticket && controlled_ticket.load(std::memory_order_acquire)==ticket &&
        now_seconds()<controlled_until.load(std::memory_order_acquire) &&
        controlled_ticket.load(std::memory_order_acquire)==ticket;
}
std::optional<PlaybackFrame> playback_frame(std::uint64_t ticket) noexcept {
    if (!controlled_play_current(ticket)) return std::nullopt;
    auto& p = pending();
    std::lock_guard lock(p.mutex);
    const double age = now_seconds() - p.copied_at;
    if (p.copied.ticket != ticket || !p.copied.sequence || age < 0 || age > .15)
        return std::nullopt;
    auto result = p.copied;
    result.age = age;
    return result;
}
std::optional<NativePose> native_pose() {
    const double now = now_seconds();
    native_pose_until.store(now + .15, std::memory_order_release);
    prepare_playback();
    std::lock_guard lock(native_pose_mutex);
    if (!native_pose_sample.sequence || native_pose_sample_generation != native_pose_generation || now < native_pose_at || now-native_pose_at > .15 ||
        native_pose_sample.entity != native_pose_entity.load(std::memory_order_acquire)) return std::nullopt;
    auto sample = native_pose_sample;
    sample.age = now-native_pose_at;
    return sample;
}
std::optional<NativePose> native_render_pose() {
    const double now = now_seconds();
    render_seed_until.store(now + .15, std::memory_order_release);
    prepare_playback();
    const auto snap = plan();
    if (!seed_plan_clear(*snap, now)) return std::nullopt;
    std::lock_guard lock(native_pose_mutex);
    if (!render_seed_sample.sequence || render_seed_plan != snap ||
        !pose_seed_current(render_seed_stamp, seed_owner(), render_seed_at, now) ||
        read<std::uintptr_t>(render_seed_stamp.component + addr::native_skater::component_animation_holder_offset).value_or(0) != render_seed_holder) return std::nullopt;
    auto sample = render_seed_sample;
    sample.age = now-render_seed_at;
    return sample;
}
void prepare_playback() noexcept { playback_requested = true; }
bool owns_play(std::uint64_t ticket) noexcept {
    return ticket && borrowed_play == ticket && plan_draft.serial == ticket && playing() &&
        (!plan_draft.controlled_until || now_seconds() < plan_draft.controlled_until);
}
void cancel_play(std::uint64_t ticket) {
    if (ticket && borrowed_play == ticket && plan_draft.serial == ticket) play(std::nullopt);
}
std::optional<float> play_time() {
    if (!plan_draft.play || !plan_draft.play->clip) return std::nullopt;
    if (plan_draft.held) return plan_draft.held;
    const auto& p = *plan_draft.play;
    const float run = plan_draft.from + static_cast<float>(now_seconds() - plan_draft.started) * std::max(p.speed, 0.05f);
    const float length = p.clip->duration();
    if (p.loop && length > 0) return std::fmod(run, length);
    return std::min(run, length);
}
void seek(float seconds) {
    if (!plan_draft.play || !plan_draft.play->clip) return;
    borrowed_play = 0;
    plan_draft.hold_deadline=plan_draft.hold_released_at=0;
    controlled_ticket.store(0,std::memory_order_release);
    plan_draft.controlled_until = 0;
    plan_draft.display_radians = 0;
    plan_draft.board_height.reset();
    const float t = std::clamp(seconds, 0.0f, plan_draft.play->clip->duration());
    if (plan_draft.held) plan_draft.held = t;
    else {
        // Playing on from there, already blended in.
        plan_draft.from = t;
        plan_draft.started = now_seconds() - std::max(plan_draft.play->blend, 0.0f);
        if (plan_draft.play->speed > 0) plan_draft.from -= std::max(plan_draft.play->blend, 0.0f) * plan_draft.play->speed;
    }
    publish();
}
void pause(bool paused) {
    if (!plan_draft.play || !plan_draft.play->clip) return;
    borrowed_play = 0;
    plan_draft.hold_deadline=plan_draft.hold_released_at=0;
    controlled_ticket.store(0,std::memory_order_release);
    plan_draft.controlled_until = 0;
    plan_draft.display_radians = 0;
    plan_draft.board_height.reset();
    if (paused == plan_draft.held.has_value()) {
        publish();
        return;
    }
    if (paused) plan_draft.held = play_time();
    else {
        const float t = *plan_draft.held;
        plan_draft.held.reset();
        seek(t);
        return;
    }
    publish();
}
bool playing() noexcept {
    if(plan_draft.play && plan_draft.held && plan_draft.hold_deadline &&
       owned_hold_weight(GetTickCount64(),plan_draft.hold_deadline,plan_draft.hold_released_at,
           plan_draft.play->blend)<=0)return false;
    return plan_draft.play.has_value() && finished_serial.load(std::memory_order_acquire) != plan_draft.serial &&
        (plan_draft.controlled_until == 0 || now_seconds() < plan_draft.controlled_until);
}
void pose(std::vector<PoseOffset> offsets, float weight, Shown shown, bool still) {
    // For the others alone: kept beside the pose drawn here, which it leaves as it is.
    if (shown == Shown::others) {
        plan_draft.others_offsets = std::move(offsets);
        plan_draft.others_weight = weight;
        plan_draft.others_until = plan_draft.others_offsets.empty() ? 0 : now_seconds() + 0.3;
        publish();
        return;
    }
    // (Let go for everyone: the others' own pose with it.)
    if (offsets.empty() && shown == Shown::everyone) {
        plan_draft.others_offsets.clear();
        plan_draft.others_until = 0;
    }
    plan_draft.offsets = std::move(offsets);
    plan_draft.offsets_weight = weight;
    plan_draft.offsets_shown = shown;
    plan_draft.offsets_still = still;
    plan_draft.offsets_until = plan_draft.offsets.empty() ? 0 : now_seconds() + 0.3;
    publish();
}
void reach(std::optional<arm_reach::Goal> goal, Shown shown) {
    plan_draft.reach = std::move(goal);
    plan_draft.reach_shown = shown;
    plan_draft.reach_until = plan_draft.reach ? now_seconds() + 0.3 : 0;
    publish();
}
bool take_board_before_mount(std::uintptr_t animation_interface, std::array<Joint, 16>& out) noexcept {
    if (!animation_interface || board_before.animation_interface != animation_interface) return false;
    board_before.animation_interface = 0;
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = joint_of(board_before.bones[i]);
    return true;
}
void board_mount(std::optional<BoardMount> mount) {
    plan_draft.board_mount = std::move(mount);
    plan_draft.board_mount_until = plan_draft.board_mount ? now_seconds() + 0.3 : 0;
    publish();
}
void carry(std::optional<carry::Goal> goal, bool push_straightens, Shown shown) {
    plan_draft.carry = std::move(goal);
    plan_draft.carry_push = push_straightens;
    plan_draft.carry_shown = shown;
    plan_draft.carry_until = plan_draft.carry ? now_seconds() + 0.3 : 0;
    publish();
}
std::optional<PreviewPose> preview_pose(bool skater) {
    const double now = now_seconds();
    preview_until.store(now + 0.5, std::memory_order_release);
    std::lock_guard lock(preview_mutex);
    const auto& sample = preview_samples[skater ? 1 : 0];
    if (now - sample.at > 0.25) return std::nullopt;
    return PreviewPose{sample.place, now - sample.at, sample.sequence};
}
std::uintptr_t preview_board_entity() {
    const double now = now_seconds();
    preview_until.store(now + 0.5, std::memory_order_release);
    std::lock_guard lock(preview_mutex);
    const auto& sample = preview_samples[0];
    return now - sample.at <= 0.25 ? sample.entity : 0;
}
std::optional<Joint> joint(std::uint16_t index) {
    if (index >= 395) return std::nullopt;
    const double now = now_seconds();
    std::erase_if(joints_asked, [&](const auto& asked) { return now - asked.second > 2.0; });
    const auto asked = std::find_if(joints_asked.begin(), joints_asked.end(), [&](const auto& a) { return a.first == index; });
    if (asked != joints_asked.end()) asked->second = now;
    else joints_asked.emplace_back(index, now);      // (any of the 395: there was a limit of 32 until 2026-11-17)
    std::vector<std::uint16_t> read;
    for (const auto& a : joints_asked) read.push_back(a.first);
    std::sort(read.begin(), read.end());
    if (read != plan_draft.joints_read || plan_draft.joints_until < now + 1.0) {
        plan_draft.joints_read = std::move(read);
        plan_draft.joints_until = now + 2.0;
        publish();
    }
    std::lock_guard lock(joints_mutex);
    for (const auto& [at, w] : joints_now)
        if (at == index) return w;
    return std::nullopt;
}
std::vector<Joint> local_pose() {
    const double now = now_seconds();
    if (plan_draft.local_pose_until < now + 1.0) {
        plan_draft.local_pose_until = now + 2.0;
        publish();
    }
    std::lock_guard lock(joints_mutex);
    if (now - local_pose_at > 0.5) return {}; // (no skater animating: an old pose is not his now)
    return local_pose_now;
}
std::vector<Joint> drawn_pose() {
    const double now = now_seconds();
    // (The renders are listened to while the animation's pose is asked for.)
    if (plan_draft.local_pose_until < now + 1.0) {
        plan_draft.local_pose_until = now + 2.0;
        publish();
    }
    drawn_pose_until.store(now + 2.0, std::memory_order_release);
    std::lock_guard lock(joints_mutex);
    if (now - drawn_pose_at > 0.5) return {}; // (no skater drawn: an old pose is not his now)
    return drawn_pose_now;
}
std::optional<arm_reach::Placed> hand(arm_reach::Hand side) {
    const auto at = joint(arm_reach::chain(side).back());
    if (!at) return std::nullopt;
    return arm_reach::Placed{at->position, at->rotation, at->scale[0]};
}
std::optional<JointObservation> joint_observation(std::uint16_t index) {
    (void)joint(index); // Keep the existing bounded subscription alive.
    const auto now=now_seconds();
    std::lock_guard lock(joints_mutex);
    if(!joints_component || joints_component!=live().component.load(std::memory_order_acquire) ||
       !joints_sequence || now<joints_at)return {};
    for(const auto& [at,w]:joints_now)
        if(at==index)return JointObservation{w,joints_component,now-joints_at,joints_sequence};
    return {};
}
std::optional<PoseObservation> pose_observation() {
    const auto now = now_seconds();
    if (plan_draft.pose_until < now + 1.0) {
        plan_draft.pose_until = now + 2.0;
        publish();
    }
    std::lock_guard lock(pose_mutex);
    if (!pose_now.component || pose_now.component != live().component.load(std::memory_order_acquire) ||
        !pose_now.sequence || now < pose_at || now - pose_at > .1 ||
        pose_now.joints.size() != skeleton_joints) return {};
    auto result = pose_now;
    result.age = now - pose_at;
    return result;
}
void set_replacements(std::vector<Replacement> list) {
    plan_draft.replacements = std::move(list);
    publish();
}
bool record(float seconds) {
    if (record_running.load(std::memory_order_acquire) || !(seconds > 0)) return false;
    plan_draft.record_seconds = std::min(seconds, 10.0f);
    plan_draft.record_serial = ++serial;
    publish();
    return true;
}
bool recording() noexcept {
    return record_running.load(std::memory_order_acquire) || (plan_draft.record_seconds > 0 && live().record_serial.load(std::memory_order_acquire) != plan_draft.record_serial);
}
std::shared_ptr<const Clip> take_recording() {
    std::lock_guard lock(recorded_mutex);
    return std::exchange(recorded, {});
}
std::string current_trick() noexcept {
    const auto component = live().component.load(std::memory_order_acquire);
    return component ? trick_of(component) : std::string{};
}

void tick(std::uintptr_t base, std::uintptr_t component, bool allowed) {
    auto& l = live();
    std::uintptr_t pose_entity{}, pose_holder{};
    if (component && base) {
        // The skater's board (its own entity, with a 16-bone rig): its animation holder.
        std::uintptr_t holder{};
        try {
            const auto collection = read<std::uintptr_t>(component + 0x18).value_or(0);
            const auto entity = collection ? read<std::uintptr_t>(collection).value_or(0) : 0;
            pose_entity = entity;
            if (entity) holder = multiplayer::read_native_board(peek, base, entity).holder;
        } catch (...) {}
        pose_holder = holder;
    }
    if (plan_draft.controlled_until &&
        (!allowed || base != l.base.load(std::memory_order_acquire) ||
         component != l.component.load(std::memory_order_acquire) ||
         pose_entity != native_pose_entity.load(std::memory_order_acquire) ||
         now_seconds() >= plan_draft.controlled_until)) {
        // Gameplay/owner loss revokes the cross-thread receipt immediately;
        // the physics consumer need not wait for its next client callback.
        play(std::nullopt);
    }
    {
        std::lock_guard lock(native_pose_mutex);
        if (base != l.base.load(std::memory_order_acquire) || component != l.component.load(std::memory_order_acquire) ||
            pose_entity != native_pose_entity.load(std::memory_order_acquire) ||
            pose_holder != l.board_holder.load(std::memory_order_acquire)) ++native_pose_generation;
        native_pose_entity.store(pose_entity, std::memory_order_release);
        l.board_holder.store(pose_holder, std::memory_order_release);
        l.base.store(base, std::memory_order_release);
        l.component.store(component, std::memory_order_release);
    }
    if (allowed != plan_draft.allowed) {
        plan_draft.allowed = allowed;
        publish();
    }
    {
        static double next_probe = 0;
        const double t = now_seconds();
        if (plan_draft.play && t >= next_probe) {
            next_probe = t + 2;
            auto& pr = probe();
            std::lock_guard probe_lock(pr.mutex);
            if (pr.updates || pr.drawn || pr.stale || pr.moved)
                logging::log(Level::info, Channel::skater,
                             "Clip pose (2 s): {} updates, {} renders drew it, {} stale, {} on another buffer, {} room hides; root scale {:.4f}..{:.4f}, "
                             "placement {:.4f}..{:.4f}, hips {:.4f}..{:.4f} at height {:.3f}..{:.3f}; clip time {:.3f}..{:.3f}; head to foot {:.3f}..{:.3f} m; "
                             "most in one update: hips {:.3f} m, head to foot {:.3f} m; most changed coming in {}, written {}; live placement {:.3f}..{:.3f} m above the ground, hips {:.3f}..{:.3f} m above it{}",
                             pr.updates, pr.drawn, pr.stale, pr.moved, pr.hidden, pr.root_scale[0], pr.root_scale[1], pr.place_scale[0],
                             pr.place_scale[1], pr.hips_scale[0], pr.hips_scale[1], pr.hips_y[0], pr.hips_y[1], pr.times[0], pr.times[1],
                             pr.size[0], pr.size[1], pr.hips_step, pr.size_step, Probe::worst(pr.in_turn, pr.in_move),
                             Probe::worst(pr.out_turn, pr.out_move), pr.place_above[0], pr.place_above[1], pr.hips_above[0], pr.hips_above[1],
                             room_shown.load(std::memory_order_acquire) ? " (in the room)" : "");
            pr.reset();
        }
    }
    // A play that finished is over.
    if (plan_draft.play && finished_serial.load(std::memory_order_acquire) == plan_draft.serial) {
        plan_draft.play.reset();
        publish();
    }
    const double now = now_seconds();
    const bool wanted = playback_requested || plan_draft.play || !plan_draft.replacements.empty() || recording() ||
                        (plan_draft.reach && now < plan_draft.reach_until) || (plan_draft.carry && now < plan_draft.carry_until) ||
                        now < plan_draft.joints_until || now < plan_draft.local_pose_until || now < plan_draft.pose_until ||
                        (plan_draft.board_mount && now < plan_draft.board_mount_until) || now < preview_until.load(std::memory_order_acquire) ||
                        (!plan_draft.offsets.empty() && now < plan_draft.offsets_until) ||
                        (!plan_draft.others_offsets.empty() && now < plan_draft.others_until) || room_watch.load(std::memory_order_acquire) ||
                        room_shown.load(std::memory_order_acquire) || now < room_restore_until.load(std::memory_order_acquire);
    if (wanted && !hooked && base) {
        std::string detail;
        if (multiplayer::install_entity_hooks(base, detail)) {
            multiplayer::set_pose_override_listener(&on_animation);
            multiplayer::set_pose_override_render_listener(&on_render);
            multiplayer::set_pose_override_drawn_listener(&on_drawn);
            multiplayer::set_pose_override_board_listener(&on_board_render);
            multiplayer::set_local_pose_filter(&on_send);
            hooked = true;
            logging::write(Level::info, Channel::skater, "Plugin animation: listening to the skater's animation.");
        } else failure = "the animation hook is unavailable: " + detail;
    }
}

std::string status() {
    if (!hooked) return failure.empty() ? "not hooked (no clip asked for yet)" : failure;
    return std::format("hooked; {}playing, {} replacement(s){}", playing() ? "" : "not ", plan_draft.replacements.size(),
                       recording() ? ", recording" : "");
}
}
