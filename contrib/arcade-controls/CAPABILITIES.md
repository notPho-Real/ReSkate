# Arcade Controls: SDK and plugin boundary

## Current checkpoint — AC33

See [MONITOR_HANDOFF.md](MONITOR_HANDOFF.md) for the current feature/evidence matrix.
The candidate is packaged locally; both shoulder rotations and grind-pop
continuation now have scoped native evidence. Preserve the accepted earlier
mechanics and lifecycle receipts. **Full agreed-feature acceptance remains open:**
Level Out submission and supported return do not prove the intended physical
leveling response. Packaging is not a waiver of that requirement. Ground Switch
and full transfers remain outside this release gate. Earlier checkpoints below
are historical, not the current pending-test list.

## Previous mandatory mechanic checkpoint — AC23, 2026-12-04

Both required mechanics now have standalone Luau pose and continuation evidence
on green `4796856a`, with historical C++ gameplay OFF. Wallplant completed a
192 ms physical hold, measured planted pose, rebound, ascending native Kickflip,
supported landing and **320-point pre-OFF native bank**. Casper showed its intended
body/board pose and stable HUD, **5.345 seconds of continuous physical balance**,
direct Manual return, ascending native Kickflip and **64-point pre-OFF native bank**.
Custom Casper points remain separate from native scoring. Both captures were
complete; exact restoration preserved all 248 rollback sets.

Luau owns gameplay policy; the generic SDK fit preserves native leg lengths and
the existing physical hold/rebound owner. Focused tests and full integration CI
pass. Renderer measurements corroborate pose, not collision support.

The package is not owner-ready until the remaining standalone Pivot, grind, full
vert combo, Casper Flip and lifecycle/stock-restoration regressions pass. Only
direct ground RT Switch is deferred. Preserve accepted evidence and use the same
compiled candidate for unaffected regressions. See [exact identities and gates](STATUS.md).

## Previous mandatory mechanic checkpoint — AC22, 2026-12-04

Both mandatory mechanics remain enabled in standalone Luau with historical C++
gameplay OFF. On the unchanged green `42450b53` DLL, Wallplant now completed a
165 ms physical hold, rebound, ascending native Kickflip, supported landing and
a **319-point native bank before OFF**. All **10,598** controller records were
retained. Exact restoration preserved all 246 rollback sets.

AC21's Casper support/return and 169-point pre-OFF bank remain verified. Neither
bank proves authored pose: Wallplant's fixed-hips contact reach and independent
Casper body/board pose acceptance remain open. A shared native-length two-foot
pose fit now passes focused offline tests; Windows/native validation is pending.
Physical contact, hold, rebound and balance authority remain unchanged.

This is not an owner-playtest package yet. Complete both pose gates and the
remaining integrated lifecycle/core regressions; direct ground RT Switch alone
is deferred. See [exact candidate and receipts](STATUS.md).

## Previous mandatory mechanic checkpoint — AC21, 2026-12-04

Wallplants and Casper remain mandatory, enabled standalone Luau features with
historical C++ gameplay OFF. Only direct ground RT Switch is deferred.
This is not yet an owner-playtest package.

Green `42450b53` now demonstrates Casper entry/hold/direct return with **5.278
continuous seconds of physical one-truck support**, an ascending native Kickflip,
supported landing and a new **169-point native bank before OFF/menu**. All 10,600
controller records were retained. Casper's model-only custom points remain
separate; independent authored pose acceptance is still required.

Wallplant's 10,598-record trial failed its approach prerequisite before plant
input: the runner admitted a slower takeoff than the successful AC20 reference
and reached the wall below required clearance. Correct the runner without
changing physical acceptance thresholds or rebuilding runtime. Contact-pose
reach and the changed native airborne continuation route remain open.

Luau retains selection policy. The SDK reuses the single deterministic input
owner and authenticated physical release to route contact follow-ups through
the existing native AIR gesture. Focused tests and full CI pass. Exact native
acceptance for that route remains required. Both complete mechanics and focused
lifecycle/core regressions must pass before delivery. See [current evidence](STATUS.md)
for exact DLL/package/CI identities, receipt hashes and restoration.

## Previous mandatory mechanic checkpoint — AC19, 2026-12-03

Wallplants and Casper are mandatory standalone-plugin features, enabled with
historical C++ gameplay OFF. Ground RT Switch alone is deferred. This package
is not owner-ready.

Green `2822516a` established corrected Manual acquisition, Casper entry/hold/
return receipts with 5.602 seconds of sampled one-truck support, and a native
ascending Kickflip followed by landing. Its new 156-point bank occurred after
automatic observation-loss shutdown, so uninterrupted pre-OFF banking remains
unaccepted. Wallplant physical hold/rebound completed, but contact pose reach
and follow-up native Flip initialization failed. Both controller captures were
complete and exact restoration preserved all 239 rollback sets.

The remaining work is precise native read/transport failure diagnosis, valid
contact-pose reach and native actor continuation—not removal of either mechanic.
Existing geometry, ownership, timing, physical thresholds and cancellation stay
intact. See [AC19 evidence](STATUS.md) for exact runtime/package/CI identities and
the distinction between physical evidence, animation receipts and acceptance.

## Previous mandatory mechanic checkpoint — AC18, 2026-12-03

Wallplants and Casper are mandatory standalone-plugin features with historical
C++ mode OFF. Ground RT Switch alone is deferred; the package is not owner-ready.

AC18 used the green `2dab4199` DLL and matching Lua package. The physical
Wallplant hold/rebound and supported landing completed without the former
velocity spike. All 10,593 controller records were retained. Planted pose
selection and the follow-up native Flip still failed; no complete combo bank
is claimed. Exact restoration preserved all 237 rollback sets.

Source now authenticates the native Ollie/Nollie actor when its separate
selection object has retired, retaining original input and owner checks.
The Casper prerequisite fix preserves bounded native push recovery during
Manual acquisition. Both need changed-candidate native verification.
Precise contact refusal reasons will distinguish pose/support failure from
surface reach; physical admission thresholds remain unchanged.

Targeted production controller, support-turn, contact animation and actual
Luau lifecycle/compound-gameplay replays pass. See [current evidence](STATUS.md)
for exact DLL/package/CI identities, accepted results and remaining gates.

Wallplants and Casper remain required. Both must be enabled and native-tested in
the standalone plugin before owner playtesting or the initial POC. Direct ground Switch alone is
deferred. The historical C++ mode stays disabled in the migrated package.

The original-AIR physical adapter now carries immutable geometry/response/hold
parameters with the unified input reservation, closes its borrowed query before
physical writes, and adopts the result into the existing planted hold/rebound
driver. Original press and callback deadlines are preserved. Plugin ownership
is rechecked during hold, release and joint cleanup; historical mode OFF does
not cancel a different program's hold. These are source/offline results.

A concrete standalone blocker was removed: clean native request observation
previously required the historical mode's enabled flag. The generic contact
service now authenticates and reuses the same collector, impact and animation
checks without enabling that mode or overriding a native collision result.
Missing fingerprints refuse physical admission while preserving passive reads.

The permission-bound `input.program_contact_motion` operation is now connected
to live Luau airborne-A selection. Lua supplies the retained geometry bounds,
response coefficients, 160 ms hold, 150 ms original-edge expiry and one-second
repeat policy. Repeat entry requires a subsequent measured separation; missing
contacts do not prove separation. Native preparation independently validates
local geometry, clearance, ownership and the actual approaching velocity.

Queue submission and physical holding/released/cancelled receipts remain
separate. Cancellation targets the original sequence and cannot cancel a newer
vert request. Input release, OFF and unload share existing program cleanup.
Six permission-denial cases cover submit, poll and cancel. Targeted API/test
objects compile with warnings as errors; live Lua timing/receipt tests and the
existing Casper composition pass offline. Neither mechanic is native-accepted
in this candidate. The historical contact-aligned pose is now source-connected
through `animation.begin_contact`: Lua selects the same installed stationary
clip and its observed mirrored variant; reusable SDK sampling preserves the
authored support frame and reachable native body pose. The physical transaction
supplies the actual plane and original expiry. Scripts cannot extend the hold
or supply a fabricated contact. OFF/unload/cancellation release the same player.
Native clip selection, mirroring and cleanup have dedicated Lua replay; the
retained C++ alignment tests cover the shared sampler. Exact-candidate native
execution, visual quality, continuation, banking and stock restoration remain
required before either mechanic is accepted.
Wallplants and Casper remain mandatory owner-playtest and initial POC gates.

Casper is now connected to the live Luau program: original X→Y entry/return and
X→X Flip, existing controlled native clips, original-step animation timing,
surface-dependent native resistance, the governing Manual balance and its HUD.
Rotation triggers are claimed before ground setup/Pivot; broad ground flip/grab/
rail rules exclude original balanced inputs without delaying A or AIR flips.
Resistance can bind to the exact owned animation ticket, so native execution
stops when that player ends. Custom entry/Flip/hold credits retain 250/500/100-per-
second semantics and remain separate from authoritative native score banking.

The actual composed Program replay passes entry, sustained corrected balance
beyond three seconds, both rotation triggers, Flip and direct exits to Manual,
A cancellation, duplicate-client callbacks and OFF at 30/60/120 Hz. Existing
Casper parity/presentation tests pass. API/permission fixtures compile with
warnings as errors. These are offline results: exact-candidate physical Casper,
native combo settlement and restoration still require gameplay acceptance.
Both mechanics' migrated native acceptance remains a completion gate, not an
authorized deferral. Earlier connection checkpoints below are historical.

The generic native contact_motion checks now own original selection tickets,
imported one-truck publication correlation and reconstruction authority. Existing
Wallplant callers delegate unchanged. Completed AIR contact observations also
retain before/after velocities with producing-thread and live-state checks.
Neither internal proof nor copied geometry is accepted from a plugin table.
These dependencies pass the retained physical/ownership tests; the final
permission-bound plant/hold/rebound connection remains required.

The existing wall search, broad static patch and measured support-ray anchor
queries now use reusable SDK geometry, with caller-selected bounded dimensions.
Historical callers retain the exact accepted dimensions and thresholds. The
standalone original-AIR query scope reuses native/world ownership, worker TLS,
measured board/root data and the original one-step time budget; no Lua callback
runs on the physics thread. Geometry runs 104,254 retained/new checks under
address/undefined sanitizers. Actual extracted scope tests cover owner/world/
board changes, nested queries and 30/60/120 Hz expiry. This is query plumbing,
not a connected plant actuator or new native gameplay acceptance.

The shared native hold now consumes its immutable command duration for
orientation, drive expiry and rebound; the Lua policy and historical caller both
select 160 ms. Changed duration, rebound or anchor values are refused before drive
acquisition. Existing 30/60/120 Hz hold, runtime, physical wrapper and actual Lua
policy checks pass. The unified program also exposes internal current motion
authority without renewing input, merging transport with action validity, or
granting a physical writer. OFF, ownership changes and conflicts revoke it.
These are connection dependencies; standalone Wallplant dispatch remains unfinished.

The accepted horizontal reflection and speed-loss arithmetic now uses a shared
bounded response helper. Callers supply the coefficients; it grants no contact,
input or physical hold authority. Historical Wallplant calls retain their exact
values. Existing native-transaction tests and independent Luau policy parity
pass, including separate caller-selected response values and invalid operands.
The standalone physical dispatch is still unfinished.

The unified input program now reserves original-AIR preparation work through
the same motion queue, consumed-input watermark and cancellation path as native
trajectory requests. Wrong-boundary callbacks cannot execute or spend it. A
no-contact query may wait only until the original physical-edge deadline;
reconfiguration, conflicts, landing and native refusal cannot replay that edge.
Focused production tests pass, including 30/60/120 Hz waiting/expiry. The shared
wall/floor/anchor query now composes the retained geometry checks, with all
104,407 geometry checks passing under address/undefined sanitizers. These
internal bridges do not yet enable the standalone physical hold.

Earlier dependency checkpoints below retain their original scope; the current
checkpoint above supersedes statements that Casper phase dispatch is staged.

Status: proposal for review, based on official main
`086fb03ea3ffe416f858fe48c34fcf4bb7aab6aa` and integration
`d89d1ab17ca5d8c427f33d4d31d72de72c828ab6`.
The owner approved staged extraction on 2026-11-30. Specific API schemas still
need incremental validation and maintainer feedback; no upstream PR is authorized.

## Finding

The existing plugin runtime covers much of the presentation, animation and
observation work. It does not expose the accepted controller-rate journal or the
native action/contact ownership needed for seamless balance handoffs. Moving the
current input loop wholesale into a tick callback would lose physical edges.
Wrapping the current C++ mode in an enable-plugin API would leave gameplay policy
in the SDK. Neither is the proposed migration.

Retain the proven journal and native admission code, extract reusable ownership
and execution capabilities, and supply bindings and selection rules from the
Arcade Controls plugin. Changes below require incremental regression, not a
mechanical rename. Existing upstream capability is reused unless its contract
fails a specific requirement.

## Implemented surface-query dependency

The existing guarded ray/result implementation now lives in
`Extension/World/surface_probe.h`, with internal value types in
`Engine/Game/World/surface_probe.h`. Arcade retains its geometry policies and
calls this implementation through compatibility aliases. A context supplies
authenticated observation freshness and scope guards; the backend still checks
world, shape/body ownership, local exclusions and result cleanup. This is a B
dependency, not a new Lua API or completion of SDK group 5. The generic
client scope is implemented below; permission-gated full clearance remains to connect.

The native contact service also supplies the shared static-world and local
component owner readers used by this backend. They preserve full owner
incarnations and reciprocal skater/board registration; local exclusions have
an independent native fingerprint gate. Legacy callers delegate to the same
implementation. The actual production reader is covered by recycled-identity,
foreign-owner, missing-capability and board-association tests.

## Mandatory POC mechanics

Wallplants and Casper are required in the owner-playtest candidate and initial
public POC. Temporary disabling is limited to activation isolation. Migrate
existing gameplay policy into Luau and reuse proven native execution through the
generic SDK; do not redesign either mechanic or weaken physical ownership.

| Required mechanic | Lua ownership | Reused native capability | Required native gate |
| --- | --- | --- | --- |
| Wallplant | Qualification, selection and combo policy with existing controls/timing | Authenticated local contacts, map-independent geometry/clearance, trajectory, physical planted hold and rebound | Entry → plant → rebound → airborne trick → combo continuation; conflicts, cancellation and stock restoration |
| Casper | Trick selection, balance dynamics and presentation with existing controls/scoring | Authenticated native animation, physically supported pose and exclusive balance/action ownership | Entry → sustained controllable balance → exit → trick/Manual continuation and legitimate combo scoring; cancellation and restoration |

Both gates run in the actual standalone plugin with historical C++ mode OFF.
Rendered pose, velocity impulse, request receipt or a historical native capture
cannot substitute for migrated physical gameplay. Direct ground RT Switch
remains the sole agreed major-mechanic deferral.

The first Wallplant policy port is implemented in wallplant_policy.lua and
offline-compared with the retained C++ policy. It consumes owner/episode-bound
facts; it cannot authenticate geometry or write physics. The native adapter
must preserve existing query/contact admission and one-shot hold/rebound
ownership. It remains unconnected and unaccepted; no new SDK API is claimed.
Casper balance admission and material-drag policy are similarly ported with
4,320 retained-policy comparisons, including native-loss-aware drag across
30/60/120 Hz, material classes, fast arrivals, stops and interruptions. Existing
Manual dynamics remain the governing balance model. The native animation and
physical-pose coordinator is now connected by casper_runtime.lua; its current
offline/native verification distinction is recorded above.

The Luau selector additionally matches 720 retained-state-machine cases for
entry, flip exit and direct return: correct balanced branches, original owner/
contact/action generations, unavailable playback and missing clips. Combined
with the existing support/drag cases, 5,040 comparisons pass. It returns a phase
selection only; native execution, input consumption and trick credit remain
separate responsibilities.

The Luau phase coordinator now preserves entry, indefinite held balance, flip
exit and direct return using the existing SDK controlled clip player. Its 8,820
original-step comparisons against the retained state machine pass at 30/60/120 Hz,
including six-second holds, range motion, spin, renderer acknowledgment delays,
owner/support loss and duplicate-step rejection. Exit credit requires a renderer
receipt for the current phase; a request alone earns no credit. Cleanup releases
only its owned ticket and generated joined clip. These are offline phase results,
not physical Casper or native scoring acceptance.

The physical Wallplant caller now reuses the generic orientation-target origin
composition helper. The original admission checks and calculated targets are
unchanged; production wrapper fixtures verify rigid scene transformations.
This internal extraction grants no plugin physics authority.

## Generic native contact continuity

The existing physical hold/return continuity now lives in the generic native
`ContactHoldContinuity` helper. The Wallplant wrapper still supplies its accepted
160 ms duration and preserves its complete command. Native owner, original-step,
stance/selection, contact-to-AIR generations, release grace and cancellation
checks are unchanged. The helper admits neither input nor geometry or physical
writes. Retained hold, runtime, combo, controller-publication and Luau-policy
fixtures pass. The plugin query/plant/rebound connection is still required.

The SDK receipt accepts a bounded caller-selected duration; the plugin will own
the gameplay choice. This internal extraction exposes no new Luau writer and
does not establish migrated physical Wallplant acceptance.

The native articulated-target composition used by Wallplants now delegates to
shared orientation-target helpers: coherent target/inverse rebasing, independently
bounded body-reference conversion and prepared drive-target matching. Existing
validators, origin handling, angle limits, numerical correction and failure
outputs are unchanged. The actual production-wrapper/controller regression passes.
This is an internal execution dependency, not a new script writer or migrated
Wallplant acceptance; the permission-bound query/plant/rebound connection remains.
It is subsequent to the 518474bb build and will be batched into the next compiled
native connection rather than triggering another full build alone.

## Generic pose solving and phase baking

`animation.solve(clip, at, operations)` samples an immutable native-rig clip into
a new two-frame pose clip. At most 64 ordered operations reuse Animation Studio:
`move` (existing movable editor joints only), `turn` (placement-space delta),
`rotation` (parent-local replacement), `reach` (authenticated rig chain, fixed
bone lengths), and `lower` (one to eight chains, at most 0.5 m support fit).
Root and placement cannot be edited and are restored unchanged. Targets and
offsets are finite and bounded to 10 m per axis. These are authored pose values,
not native contacts or physical support. A missing board track cannot be invented.

`animation.bake({{clip, at, time, weight}, ...}, {hz, ease})` reuses the existing
phase baker. Two to 64 keys start at zero and increase within 15 seconds; rate is
1–240 Hz (default 120), easing is smooth or linear. It preserves the SDK's
editable-joint mask and bounded weight envelope. Every source needs the native
rig and board track. Dense allocation is checked against the existing clip quota
first. Both calls require `skater.animation`; returned clips use ordinary
forget/unload cleanup. Neither call starts playback or grants game-state writes.

The actual host fixtures cover reach, support fit, turns, parent restoration,
immutable input/root, native bone lengths, baked endpoints, invalid chains and
arguments, cache refusal/release and permission denial. API and fixture compile
locally with warnings as errors; Windows execution passed in 47047880665. Casper selection
and key construction remain plugin responsibilities, with physical support and
score authority separately authenticated.

The sampler also returns `scale_axes`, retaining anisotropic scale alongside the
existing scalar `scale`. `animation.board_shape(clip, at)` supplies the six
existing cosmetic board/wheel bounds and up axis; it grants no contact authority.
Baked keys may choose their outgoing `ease` and `hz` independently, so an eased
entry and linear balance range share a clip without changing gameplay clocks.
Optional bake `reverse` reuses the original frame reversal; `fade_out={from,to}`
applies the original smooth envelope to the baked weights. Both remain data-only.

Casper's key construction is now Lua policy using these operations. The native
rig, two-bone solver and baker are reused, not recreated in the plugin. Its host
parity fixture compares generated body/board poses and envelopes with the retained
implementation; Windows execution passed in 47047880665. Physical support, drag,
credit and original input ownership still require the live connection.

## Generic clip phase join

`reskate.animation.join(destination, source, at[, seconds])` reuses the existing
Animation Studio phase-join helper. Permission: `skater.animation`. It returns
a new cached clip, preserving destination timing, marks and the tail after the
lead-in; both input clips remain immutable. The lead-in defaults to 0.1 seconds
and must be positive and at most 2 seconds. Source time must be finite and within
the source clip; joint counts must match. The destination must start at zero
and have positive duration so its lead-in can begin at the selected pose.
A source board track blends into an
existing destination board track, without inventing a missing track.

Existing clip memory limits are checked before allocation. Forget/unload uses
the existing cache cleanup. This operation starts no playback and grants no
physical support, input, scoring or native animation ownership. It enables
Luau to prepare continuous exits without duplicating the existing join math.

A minimal animation-editor example (permission declared in its manifest):

```lua
local joined = reskate.animation.join(exit_clip, held_clip, held_time, 0.1)
local info = reskate.animation.info(joined)
assert(info.duration == reskate.animation.info(exit_clip).duration)
reskate.animation.forget(joined)
```

The actual plugin fixture now covers source/board continuity, immutable inputs,
destination timing, invalid arguments, quota/release and permission denial.
Windows execution is pending. Local compilation stops in unchanged console
code because the installed macOS standard library lacks floating-point
`std::from_chars`; no SDK workaround is introduced for that toolchain.

## Owned clip clock and renderer receipt

The generic animation bridge now exposes the existing native controlled player:

* animation.begin_controlled(clip[, {blend, at, floor}]) borrows an idle player,
  returning an exact decimal ticket or nil, reason. At most 20 acquisitions per
  second share the existing control-call budget.
* animation.step_controlled(ticket, clip, seconds[, display_radians]) advances
  the owned time and optionally replaces its phase without restarting the blend.
  At most 240 steps per second; time must be within the clip and the finite
  display turn within one revolution.
* animation.controlled_frame(ticket) returns nil after ownership loss.
  While owned, {sequence, at, age, current_clip} distinguishes no fresh sample
  (sequence = "0") and an old phase from the current renderer acknowledgment.
  Reading does not renew the lease.
* animation.end_controlled(ticket) cancels only that plugin's matching ticket.
  Stop and unload release it too; stale cancellation cannot stop newer playback.

Every call requires the existing skater.animation permission. Tickets and
sample sequences are decimal strings, preserving all 64 bits without exposing
addresses. The native 150 ms expiry, owner/allowance invalidation and original
player remain authoritative. Ordinary play by the owner revokes its lease;
ordinary seek/pause do not bypass the controlled clock. Another plugin cannot
steal a current controlled clip.

For example, an animation editor may acquire a clip, step it from its tick,
inspect the actual renderer receipt and release it on completion. An interrupted
editor cannot leave that controlled pose held indefinitely. This API grants no
physical support, movement, contact, native trick credit or score authority.

The actual production bridge passes 21 nonactuating ownership checks, including
foreign and stale tokens, phase receipt identity, throwdown exclusion and newer
external playback preservation. The API and full plugin-fixture translation
units compile locally. Permission, exact-token, argument, budget and host-unload
fixtures are added; full Windows fixture execution is pending. This is a Casper
migration dependency, not standalone Casper gameplay acceptance.

## Native pose snapshot dependency

`reskate.animation.snapshot([seconds])` reuses the native pre-override pose reader
under the existing `skater.animation` permission. It returns an ordinary cached
clip and `{sequence, owner_episode, step, sampled_at, age}`, or nil and a reason.
The clip holds the sampled body and board for 0.01–15 seconds (default 1); this
duration does not start playback or grant a physical hold. All identity/timestamp
integers are exact decimal strings; age is seconds at the read.

The receipt correlates the original physics owner with a separately evaluated
animation sample; it does not assert simultaneous sampling or Manual support.
Freshness, complete local ownership, finite joints and the post-read owner check
are mandatory. Focus loss, stale/missing data or owner replacement refuses the
sample. The observer expires independently; no recording slot is taken.
Snapshots share the existing 20-per-second control-call budget and clip-memory
quota. `animation.forget` and plugin unload release their cached data. No native
address, memory writer, physical support or scoring authority is exposed.

An editor can sample a current pose, inspect or edit the resulting clip using
existing APIs, then forget it. Casper uses this dependency to avoid freezing a
cached pre-Manual or pushing pose; its live preparation and physical connection
remain to wire. The actual production bridge now passes 43 checks, including
owner replacement, nonfinite/incomplete poses and independent clip lifetime.
The API and plugin host fixture compile with warnings as errors. Full Windows
host execution and native plugin use remain pending.

## Placement-relative pose sampling

The existing `animation.sample` accepts an optional fourth argument:
`"parent"` (unchanged default) or `"placement"`. Placement sampling reuses the
native rig composition with recorded root/placement removed, as the retained
Casper authoring path already does. The board is already in that frame.
Cached clips remain unchanged. Body composition requires the supported native
rig; unknown clip hierarchies are refused instead of guessed. Permission remains
`skater.animation`. API and host-fixture compilation passes with warnings as
errors; full Windows fixture execution is pending. This supplies pose data,
not physical support or a new animation player.

## Capability matrix

A = reuse upstream; B = missing reusable native capability; C = plugin policy;
D = development-only; E = omit/defer. Mixed rows require an actual ownership split.
Complexity describes migration effort, not a delivery promise.

| Component / current implementation | Existing upstream equivalent | Ownership and required API | Timing / constraints | Complexity; regression risk; PR |
|---|---|---|---|---|
| Controller reads and replacement: `arcade_mode.cpp::remap_xinput`, `arcade_controller_route.h` | `Game::gamepad/write_pad`, `input::PadOutputs`, overlay XInput/HID hooks | A/B: reuse routes, focus gates, replacement lease; add generation-bound session ownership, not a second device stack | Original physical packet must be observed before replacement. Recheck actual controller/native owner at delivery | High; routing/restoration; SDK 2 |
| Physical journal: `InputHistory`, `InputEvents` | Tick snapshots and named action presses; no equivalent lossless physical-edge API | B: extract bounded timestamp/sequence journal; read cursor + explicit overflow and owner epoch, no raw pointers | Preserve ordering, original timestamps, expiry, consumption and held-baseline reset; no Luau on input thread | High; quick taps/context leakage; SDK 2 |
| Trigger arbitration: `InputSession`, `UnifiedInput`, setup/revert/vert controllers | No equivalent contextual arbitration | B/C: generic atomic event claim and action admission in SDK; fixed LT/RT precedence and tap/hold policy in plugin-installed rules | Single edge, single action; original context/episode survives publication order; cancellation on owner change/bail/OFF | High; accepted landing handoff; SDK 2–3 + plugin |
| Trick vocabulary and combinations: `arcade_input_policy.h`, `arcade_authored_gestures.*`, dispatch tables | `tricks.gesture` reads flick diagrams; not action execution | C for vocabulary/bindings; B for typed native action requests with lifecycle receipts | Select only verified native identity; queued is not initialized/completed; no arbitrary actor/native calls | High; repeated flips/actor routing; SDK 3 + plugin |
| Native action adapters: `arcade_native_*transition.*`, `arcade_action_runtime.h` | `flip_state`, `rail_target/select_rail_target`, `skater.frame` observe or select limited state | A/B: reuse observations and rail selector; expose supported actions through opaque owner-scoped handles | Admission at existing native boundaries, expiry and cancellation; actor identity stays private | High; animation/action ownership; SDK 3 |
| Auto-push and ground steering: `arcade_ground_motion*`, `arcade_mode.cpp` | `skater.push/cruise/set_velocity`, `launches::Shape` | A/C for policy; B only for missing bounded steering execution contract | Compare existing native push to cruise semantics; do not replace verified momentum/stance behavior on API-name similarity | Medium/high; steering and speed; SDK 4 + plugin |
| Launch, prewind and aerial rotation: spin/air-motion controllers | `shape_launch`, board velocity/spin, physics steps | A/B/C: use native launch service, add bounded rotation intent where missing; prewind/selection in plugin | Ground prewind never rotates; physics-step owner/episode and contact revalidation | High; ascent/landing; SDK 4 + plugin |
| Manual support: manual acquisition/step/physics/observation headers | Physics events and animation values lack authoritative riding truck/contact admission | B/C: generic riding support snapshot and native balance request/continuation; gesture/balance-game rules in plugin | Physical one-truck support, actuator-phase revalidation; three seconds is test minimum, no timeout | High; physical support/combo; SDK 3–4 |
| Pivot and landing Revert: revert input and existing actuator | No equivalent complete supported transition | B/C: bounded supported turn request with native balance successor; contextual policy in plugin | Preserve independent board/hips rotation, contact continuity and input claim | High; P50/P51 chain; SDK 4 + plugin |
| Vert flight and Level Out: `arcade_vert_air.h`, `arcade_vert_runtime.cpp` | Launch/physics observation and raycasts only partially equivalent | B/C: reusable contact/trajectory execution primitives; vert qualification and destination policy in plugin | Do not move native AIR handoff to delayed event callback; retain corrected publication history | High; takeoff/return; SDK 4–5 |
| Wallplants: surface geometry, native wall contact and hold/runtime | `world.raycast`, world entities/physics bodies | A/B/C: reuse generic queries; add missing static-world ownership/clearance results; wallplant rules in plugin | Fresh geometry/contact provenance; no map IDs; retain rotation/translation invariants | High; clearance/support; SDK 5 + plugin |
| Casper and pose playback: custom-flatland runtime/playback | Animation Studio `game_clips`, clip playback, pose placement and board pose | A/B/C: reuse clips and single-owner playback; separate physical balance from rendered pose; policy in plugin | Native assets only; rendered board orientation never establishes physical support | High; cancellation/support; SDK 3–4 + plugin |
| Native score and trick observation: `arcade_native_score*`, settlement/boundary | `score.current`, trick feed/watch, `tricks.label/record_as` | A/B: reuse native feed; expose missing action/settlement provenance only. C: combo presentation/rules | Bank evidence is native settled score before OFF, never HUD total; no progression writes | Medium/high; bank/bail; SDK 6 |
| Balance HUD, Trickpedia, menus, settings | `overlay`, `hud.score_line`, `ui`, storage, mod menu | A/C: ordinary plugin presentation, fixed control scheme; no new native menu mode | Presentation on client/draw tick; display-only score line must stay display-only | Medium; HUD lifetime; plugin |
| Camera follow/orbit/restoration: camera input/control + observer recovery | Plugin camera lease/cycle, native camera infrastructure | A/B/C: native camera ownership reused; follow/orbit policy migrated to Lua; framing and exact input-bound anchor/lease added | Source controller/owner must agree; release after unload/OFF/owner change | Medium/high; restoration; SDK 4 + plugin |
| Native bool defaults: `native_bool_default.h`, `animation_values.h` | Upstream named descriptor discovery and occupied-page reading | A/B: retain discovery, authenticate defaults only for active-graph listed descriptors; optional provenance exposure | Defaults read-only; an unoccupied allocated page is unknown; globally discovered defaults are not rider observations | Low; observer correctness; SDK 1 |
| Asset carrier/import and score-asset construction | Upstream boxed-value and mod-merge infrastructure | A/B: keep generic independent-type import only if tests demonstrate gap; C: presentation assets generated from owner install | No extracted game data shipped. Generic resource fixes separate from control APIs | Medium; merge correctness; separate resource PR |
| HIL, capture queues, actor diagnostics, telemetry, fixture generation | Existing dev tools and test targets | D: private evidence/runner; useful generic diagnostics only behind dev guards, tests beside capability | No research capture on production hot path by default; release-build negative checks | Medium; runtime overhead/security; dev/test PR only |
| Direct grounded stance-toggle experiment | No verified complete actuator in accepted baseline | E: agreed deferral; preserve independent source. No fake toggle or ground Revert | Correct ordinary native stance remains mandatory | Sole agreed major-mechanic deferral |
| Pressure execution | Exact native mechanism remains unsupported | Preserve classified request and explicit unsupported result; never substitute another launch | Not permission to defer an implemented mechanic | Native mechanism limitation |
| Historical release tooling, fork CI, local agent config, research/roadmap history | Upstream distribution and contribution rules | D/E: retain on development branch; exclude proposed SDK series and plugin ZIP | Never change accepted updater; package explicit allowlist only | Low; privacy/distribution; packaging only |
| Unrelated launcher/crash, multiplayer, trainer, profile and editor fixes | Mixed generic changes already in the development history | E for this initial contribution; independently useful fixes may get separate PRs with their tests | Keep in recovery/integration until individually assessed; do not bulk-submit | Separate review; outside control series |

`CONTRIBUTION_INVENTORY.json` inventories every changed path against official
main and assigns review ownership groups. It is a scoping inventory, not a claim
that every historical line has been audited or is safe to cherry-pick wholesale.

## Cadence and lifetime evidence

Source contracts, not measured latency: `plugin_runtime::on_client_tick` calls
`Host::tick`; `Host::follow_game` drains retained physics events later on that
thread. `physics_step` is an ordered observation, not a synchronous physics hook.
The upstream queue retains at most 512 steps. `PadOutputs` holds one replacement
per controller for 100 ms and drops it on input loss or owner release.
`gamepad()` supplies the current physical sample, without an edge timestamp.
These limits are visible in current source and the
[input](https://docs.reskate.dev/plugins/api/input) and
[event](https://docs.reskate.dev/plugins/events) documentation.

No plugin callback cadence, p95 latency or execution-budget measurement has been
made on the integrated DLL yet. Do not quote client FPS as controller cadence.
Measure controller-edge → recognition → native admission/initialization separately,
and physics publication → plugin delivery separately. Use existing capture
receipts/counters; compare 30/60/120 Hz offline schedules, then one native
representative session when the boundary exists. Host interruption/time limits
remain enabled; timeout/unload must revoke native authority immediately.

## Proposed reviewable series

1. **Typed animation observation correctness.** Active-graph defaults with native
   getter fingerprints and unknown-vs-false semantics. No action authority.
   Existing plugin permission remains `skater.read`; add explicit provenance only
   if needed by clients. Tests: listed true/false defaults, wrong getter/type,
   unoccupied allocated page, unlisted discovery, permission denial.
2. **Deterministic controller sessions.** Extract the existing journal and generation
   checks into the input layer. Reuse `PadOutputs` ownership and overlay routing.
   Proposed `input.events` read permission and `input.control` opt-in execution
   permission; names and separation require maintainer feedback.
3. **Native action requests and receipts.** Typed supported catalog, bounded request
   lifetime, actual initialization/completion/cancel events. No raw action IDs chosen
   by script, native addresses, arbitrary calls or flag writes. Permission
   `skater.actions` proposed; validation at request and execution.
4. **Physical support and bounded movement.** Fresh riding support observations and
   narrowly scoped balance/turn/trajectory intents, reusing launch and animation
   ownership. Separate read authority from physical control. Do not expose generic
   unrestricted transforms as a workaround.
5. **Environment query completion.** General eligible-surface/clearance ownership
   facts absent from existing raycast APIs, backed by the current offline fixtures.
6. **Native score lifecycle observations.** Only missing authoritative settlement
   and event provenance, using `events.tricks`; no score-label-as-bank mechanism.

Each PR needs a small independent plugin example, positive and denied-permission
tests, stale/foreign-owner and unload tests, exact CI identity, and a truthful
native-verification section. Examples and Arcade Controls distribute separately;
ordinary gameplay plugins do not become SDK built-in modes.

## Architectural decision before substantial migration

Recommended: retain the proven native journal/admission kernel and make it accept
a bounded, immutable rule description installed by a plugin on the client thread.
The plugin owns control bindings, trick mappings, thresholds and contextual
precedence. Native code evaluates only validated generic matching, event claims,
ownership/freshness checks and supported actuator admission at their existing
cadences. No Luau callback runs in XInput, contact or physics hooks.

A proposed session is scoped to plugin identity + real controller + rider generation.
Rule installation is atomic; replacement invalidates pending intent without
turning held buttons into fresh presses. Requests carry opaque event/episode tokens,
deadline, supported action and bounded parameters. Native code rejects stale,
foreign, unsupported and consumed inputs; replies distinguish queued, initialized,
completed, cancelled and expired. A lease competes with existing input/animation/
physics owners, never silently takes over. Focus loss, unload, reload, error-stop,
map change, disconnect, bail and OFF cancel pending work and restore only state
still owned by that session.

The owner approved this staged direction on 2026-11-30. Start with small reusable
extractions, then validate the rule schema and capability boundaries and prepare
maintainer feedback material before committing to a large subsystem. Do not create a parallel interpreter, port the
entire mode blindly, or ship a plugin that merely enables hardcoded C++ gameplay.

The current merged DLL can establish upstream integration compatibility. It is
not yet the separately installable, architecturally aligned owner-test package.

## First extraction

The existing runtime now delegates its ring storage, event identity, clock
continuity, overflow accounting and transactional consumption to
`Engine/Game/Input/event_journal.h`. Arcade recognition, normalization, Manual
qualification, contextual precedence and expiry windows remain in their existing
owner for this step. There is one journal implementation, not a second input path.
The generic template contains no gameplay vocabulary or native actor references.

This is an internal C++ extraction, not a plugin API or a completed migration.
No new script authority or permission is introduced. The next boundary is a
generation-scoped read cursor and bounded immutable rule installation through
the existing plugin lifecycle and controller replacement ownership.

The journal now supplies bounded copy-out pages with explicit lost-event counts,
future-cursor rejection and cancellation epochs. A delayed callback cannot borrow
mutable ring storage or silently continue across a reset. This cursor is local
to one journal instance; the future plugin session must additionally bind it to
controller/rider ownership. No script-facing API or permission is claimed yet.

The accepted ordered sequence matcher and pattern/footprint types are now in
Engine/Game/Input/event_sequence.h, reused by the runtime adapter. The six-step
bound, latest-complete selection, ownership masks and exact time-boundary behavior
are unchanged. Tokens remain caller-defined; this SDK code contains no controller
layout, native action choice or gameplay context. Generic token/time invariants
and the existing production input suites pass. Specialized balance and held-input
recognition remain in their original owner pending a suitable bounded rule contract.

## Client query scope checkpoint

`Extension/World/local_surface_scope.h` now supplies an internal synchronous
client scope, using the existing Profile world locks, self query identity,
native observer and shared surface backend. It is independent of legacy mode
enablement and ends before queued teleports. It checks rider and world identity
before and after the visitor. This is a generic SDK dependency; no new Lua
permission/API or ray allowance is introduced. The complete bounded clearance
transaction and AIR submission remain to connect. Production-scope fixtures
pass 180 strict ASan/UBSan checks. The actual Windows runtime compiled in
CI 46915037208 for `e3bf71c1`; the full test and Deck package gates also passed.
No resulting Core DLL has been installed or native-accepted.


## Bounded clearance transaction checkpoint

The internal surface_clearance.h transaction copies at most 128 supplied rays;
the existing shared per-tick limit remains 64 native casts. It retains unfinished
rays and authenticated local exclusions, with original-deadline and complete
owner/world/self checks on each continuation. Native failures spend their casts,
and a partial footprint never reports clear. local_surface_clearance.h opens
it only through the authenticated client scope and revokes results if that
scope's closing fence fails. Geometry sampling and gameplay eligibility stay
with the caller. This adds no public API, permission or action authority.
The public permission/session binding is connected below; native AIR submission
remains unfinished. Production geometry and client-scope sanitizer fixtures pass.
Windows tests, runtime and packaging passed in CI 46922175563.


## Read-only control clearance interface

`input.program_clearance` connects the bounded transaction to the existing
program owner/session/epoch and a retained physical input/native step. It reuses
the six existing input-program and world-query permissions; each denial is
covered in the plugin-host suite. Logical rays and actual native casts spend
the same VM budgets as other world probes. Opaque tickets, original deadlines,
post-query session checks, unload and reconfiguration prevent retained results
from acquiring authority in another session. The interface grants no input
claim, action or trajectory write. The complete API contract is in
[plugin-input-program.md](../plugin-input-program.md#bounded-clearance-queries).
The Luau caller is connected in efbb807e. It preserves the complete footprint
and original lifetime, staging only a complete matching receipt. Both triggers
and 30/60/120 Hz continuation pass in the actual Luau VM. Windows host tests,
runtime and packaging passed for the API in CI 46927550052. Native AIR
submission remains unfinished; no query result authorizes movement.

The existing preparation body is shared in Extension/Skater/native_trajectory.h
for reuse by the native AIR writer. The accepted caller still performs original
physics-phase and ownership admission. Preparation reads the current native rig;
AIR does not consume pending work or use pop shaping. Production-composed
wrapper and notification replay tests pass. This is internal reuse, with no new
plugin API, new physics callback or native acceptance claim.

The accepted body staging calculation now lives in
`Engine/Game/Skater/body_motion.h`. The legacy controller delegates to the same
calculation. This supplies the native flight bridge with bounded all-body
validation and relative-motion preservation without another physics model.
It stages copied values only; no addresses, plugin API or new writer are exposed.
Existing air-motion, vert and ownership tests pass under sanitizers. The next
integrated runtime build must include this extraction before native acceptance.

Casper input connection: casper_input.lua now selects the existing X/Y phases
from exact original native-journal presses, retaining physical balance episode,
owner, contact/action identity, expiry and exclusive claims. It is staged until
support/drag and contextual trigger arbitration are connected; no native
acceptance is inferred. Both mandatory mechanics remain in the initial POC.


Contextual balance turns now use the existing generic input.program_turn API
with an exact balance_episode. Original direction is an observation field;
fixed RT selection is Luau policy. The native actuator, physical support and
exclusive input claim remain shared. This removes automatic Pivot dispatch
from the standalone definition so Casper can own its contextual triggers.
Y reservation, physical drag and the remaining mandatory connections are still
open; this is source/replay progress, not standalone mechanic acceptance.


## Supported input reservation for scripted branches

The SDK accepts a generic balance_input prefix/terminal policy and an expiring
program_hold("balance_input") readiness lease tied to an exact supported balance
input. The existing original journal and physical support owner remain sole
authorities. A complete fresh pair provisionally shields only its declared
conflicting terminal; both exact edges must be claimed before acknowledgment
expires. It never starts animation, creates support or records a trick.
This reuses the retained Casper reservation behavior without hardcoding X/Y
in the SDK. The plugin must withdraw readiness if phase admission fails.

Production replay passes positive/negative cases at 30/60/120 Hz; permission,
parser and exact-identity host fixtures compile. Windows execution is pending
for this source. Both mandatory live mechanic connections and native acceptance
remain outstanding.


## Casper live preparation connection

The retained native path prepares its idle clip player before accepting X/Y.
The generic animation.prepare_controlled() now exposes that existing preparation
and readiness check under skater.animation. It schedules the original client-tick
hook preparation, acquires no ticket, and preserves occupied playback. The first
gameplay request no longer needs to serve as an implicit preparation request.

casper_seed.lua now prepares clips only from a fresh pose following the current
physical balance episode. Owner, stance, support type, original step, age and
sample time must agree. Actual entry reauthors from the current native feet,
preserving the retained protection against a still-finishing push. Discovery
retries on new original steps with a bounded read budget, not a new input delay.
Cleanup failures retain their handles and block reuse until released.

Actual Lua freshness, reauthoring, refusal and cleanup fixtures pass at
30/60/120 Hz. The API and host permission/occupied-player fixtures compile with
warnings as errors; Windows execution remains pending for this source. This
module is a required live-connection dependency, not completed Casper gameplay.
The actual plugin now prepares these resources during genuine supported Manual
and releases them on stop/map/owner cleanup. X/Y reservation and playback remain
disabled until the physical phase coordinator is connected.
Physical drag/scoring and phase dispatch remain to connect; Wallplant's
query/plant/rebound path also remains mandatory.

## Supported resistance extraction

The generic SDK now supplies input.program_resistance: a short, permission-
gated lease on an existing physical balance input and episode. Luau chooses
bounded coefficients; the original native physics callback credits collision
slowdown and applies only the remaining horizontal loss. The historical mode
reuses the extracted scalar accounting with unchanged policy. Native ownership,
step ordering, cancellation and all four permission denials have regression
fixtures; local portable replay passes and real-host fixtures compile.

This belongs in the generic input/motion dependency group of the single PR.
No Casper names, inputs, material classification or phase rules enter the SDK.
The mandatory plugin connection still needs its live material/phase/scoring
caller and exact-candidate native verification. Wallplant remains equally
mandatory; neither feature is deferred from the owner POC.

Casper cleanup now retains a failed native player/cache release and blocks a new
phase until explicit cleanup succeeds. The actual Luau failure fixture passes.


## Original support material connection

The generic native contact service now reuses the retained material resolver.
It authenticates current static flat wheel support, source thread, world/grid,
native type, owner and complete publication before exposing a copied label.
Mixed, stale, recycled, non-flat, foreign-worker and unknown material evidence
remain unavailable. The legacy wrapper delegates to this same resolver.

Supported resistance can accept at most 32 caller-authored label/linear-loss
pairs. At the actual physics callback, the shared original material-step join
selects an override only for a new publication inside that native interval;
otherwise the default remains. No stale client velocity or cached material ID
enters the writer. Casper's existing 20 non-default surface labels and drag
values are now authored in Luau; the SDK contains no Casper surface policy.

Actual producer, retained material-step, supported-control and Lua fixtures pass;
API/host fixtures compile with warnings as errors. Windows/native acceptance for
this subsequent connection is pending. The enabled Casper phase/scoring caller
and Wallplant query/plant/rebound path remain required for owner readiness.
