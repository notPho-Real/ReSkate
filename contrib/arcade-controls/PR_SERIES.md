# Single Arcade Controls PR preparation

## Current mandatory mechanic checkpoint — AC23, 2026-12-04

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

Earlier dependency checkpoints below retain their original scope; the current
checkpoint above supersedes statements that Casper phase dispatch is staged.

One combined contribution, not separately submitted SDK PRs. Internal dependency
sections below remain independently reviewable. Maintainer feedback is welcome
in the PR; it is not a prerequisite to preparing the implementation.

Not submitted. Based on official main `086fb03ea3ffe416f858fe48c34fcf4bb7aab6aa`.
The historical integration branch is a working reference, not the PR diff.

## Mandatory pose-authoring dependency

The animation SDK group additionally exposes existing bounded pose solving and
phase baking. Luau selects targets and keys; native Animation Studio retains rig
composition, limb solving, support-height fit and clip interpolation. Existing
animation permission, placement protection and clip quota apply. Actual host
fixtures passed Windows execution in 47047880665. This enables mandatory
Casper migration but does not itself complete physical balance or scoring.
The shipped Lua key builder now uses this surface, including existing cosmetic
board bounds, mixed easing and reversal/envelopes. Its real-host comparison with
retained authored clips passed Windows execution in 47047880665. This remains
part of the mandatory Casper delivery, not an optional example.

## Mandatory contribution and playtest scope

The single Arcade Controls contribution and separately installable plugin include
Wallplants and Casper. Their migrations are release gates, not optional follow-ups.
Native activation is resolved. Casper is connected in source; unfinished
Wallplant dispatch remains a mandatory implementation gate. Ground RT Switch is
the sole agreed major-mechanic deferral.

Wallplant qualification/selection belongs in Luau; existing contact, local
geometry, trajectory, physical plant and rebound execution remain in reusable
SDK capabilities. Casper selection, balance and presentation belong in Luau;
reuse authenticated native animation, physical support and exclusive balance
ownership. Preserve controls, timing, map independence, scoring and cancellation.

Before owner-ready/public POC status, the actual plugin with historical C++ mode
OFF must demonstrate physical wallplant and rebound into a trick/combo, plus
sustained controllable Casper and exit into trick/Manual continuation. Verify
native scoring, conflicting-action cancellation and stock restoration.
No render-only pose or generic impulse substitutes for either mechanic.
Preserve historical source/evidence and reuse its mechanisms without redesign.

## Controlled animation dependency

The single contribution includes narrow permission-gated access to the existing
controlled clip player: idle acquisition, exact plugin-owned tickets, phase
replacement, renderer acknowledgment and cancellation. Reuse native 150 ms
expiry and playback; do not add another animator. The generic interface is useful
to animation editors and externally clocked pose tools as well as the mandatory
Casper migration. It never admits physical balance or records a trick.

The production bridge passes 21 ownership/cleanup checks. API and plugin-fixture
translation units compile locally; Windows fixture execution and native plugin
use remain pending. Permission denial, foreign/stale tickets, exact 64-bit
identities and phase receipt mismatch are explicit regression cases.

Casper branch selection has also moved into Luau, with 720 comparisons against
the retained state machine. Admission, drag and selection total 5,040 passing
checks. The selected phase still requires native physical/playback admission
before any completion or scoring claim.

The Luau phase coordinator now preserves entry, indefinite held balance, flip
exit and direct return using the existing SDK controlled clip player. Its 8,820
original-step comparisons against the retained state machine pass at 30/60/120 Hz,
including six-second holds, range motion, spin, renderer acknowledgment delays,
owner/support loss and duplicate-step rejection. Exit credit requires a renderer
receipt for the current phase; a request alone earns no credit. Cleanup releases
only its owned ticket and generated joined clip. These are offline phase results,
not physical Casper or native scoring acceptance.

The same animation dependency now includes a bounded native pose snapshot:
read-only before overrides, correlated to a complete local owner, returned as an
ordinary cached clip with separate animation and original physics receipts.
It reuses the current permission, cache quota, call budget and observation lease;
editors can use it without gameplay policy or a second recording slot. Production
bridge checks pass; full Windows and native plugin validation remain pending.

The existing physical hold/return continuity now lives in the generic native
`ContactHoldContinuity` helper. The Wallplant wrapper still supplies its accepted
160 ms duration and preserves its complete command. Native owner, original-step,
stance/selection, contact-to-AIR generations, release grace and cancellation
checks are unchanged. The helper admits neither input nor geometry or physical
writes. Retained hold, runtime, combo, controller-publication and Luau-policy
fixtures pass. The plugin query/plant/rebound connection is still required.

## Architecture cover note

Alternative control systems need physical input history and native action
lifecycles that remain valid across controller polls, physics steps and client
ticks. ReSkate already supplies controller replacement, native clips, camera
leases, physics events, geometry queries and score observations. This proposal
extends those facilities only where their contracts cannot preserve timing or
ownership.

Arcade Controls will own its fixed layout, trick selection, pushing policy, combo
rules and presentation in a separately distributed Luau plugin. The SDK will not
contain its bindings or a built-in mode. No raw memory, arbitrary native execution,
unrestricted state writes, console execution or progression authority is exposed.

The first patch can stand alone. The control-session/action contracts in
[the capability proposal](CAPABILITIES.md) are being implemented and validated before owner playtesting.
Each later patch must be independently useful and include a minimal plugin
example, permission-denial tests and explicit cleanup behavior.

## First review section

**Title:** Skater: read authenticated defaults from active animation descriptors

The native graph can list an unbound Boolean whose value comes from its asset
default. Treating that as unavailable hides genuine false/true observations.
Read the default only after authenticating descriptor type, secondary type,
zero key type, getter address and getter fingerprint, and a stable key reread.

Keep upstream's named descriptor discovery unchanged: an unbound descriptor
found elsewhere in memory does not establish ownership by the active rider.
Allocated but unoccupied pages also remain unknown. Shared defaults never expose
a writable address or become animation-property write targets.

**Scope:** the per-build Boolean getter contract, a generic read-only helper,
active-graph integration in `animation_values::read`, and plugin regression tests.
Exclude all Arcade gameplay, actor experiments, hardware runners and extracted
assets. Existing `skater.read` permission and permission-denial tests apply;
the plugin still receives values rather than native addresses.

**Example:** a plugin with `skater.read` requests an allowlisted named animation
property and distinguishes an absent value from an observed false Boolean.
This patch grants no ability to initiate a transition or write a default.

**Failure and cleanup:** unknown getter/type, changed descriptor key, unoccupied
bound slot or unlisted unbound descriptor returns unavailable. There is no new
hook, lease, persistent mutation or unload work.

**Verification:** the integrated source passes 268 offline native-orientation
checks. The merged plugin fixture adds a globally discovered/unbound negative
case and retains active-graph true/false and wrong-getter cases. Windows plugin
tests and DLL build passed in integration CI 46483583661, source
5ac2f6a302c92888c68d30c3aac96e8fc56f7f04 (149 preflight, 140 integration tests).
The isolated proposed patch has not had its own Windows build. Existing
native captures are inherited observations on the earlier DLL; they are not
native acceptance of this patch.

The native articulated-target composition used by Wallplants now delegates to
shared orientation-target helpers: coherent target/inverse rebasing, independently
bounded body-reference conversion and prepared drive-target matching. Existing
validators, origin handling, angle limits, numerical correction and failure
outputs are unchanged. The actual production-wrapper/controller regression passes.
This is an internal execution dependency, not a new script writer or migrated
Wallplant acceptance; the permission-bound query/plant/rebound connection remains.
It is subsequent to the 518474bb build and will be batched into the next compiled
native connection rather than triggering another full build alone.

## Remaining groups

| Order | Capability | Minimal example and tests | Native boundary |
|---|---|---|---|
| 2 | Physical controller journal and exclusive session | Physical tap counter without losing between-tick edges; denied read/write authority, controller replacement, expiry/overflow, focus/unload | Existing controller route; never run Luau in polling hooks |
| 3 | Typed native action requests and lifecycle | One supported native action with actual initialization receipt; stale/foreign/consumed input, unsupported action, cancellation | Native scheduler/actor admission; no arbitrary invocation |
| 4 | Riding support and bounded balance/turn/trajectory ownership | Read-only truck support viewer, then one supported balance request; owner/bail/unload and physics-step races | Existing validated support and native motion consumers |
| 5 | Missing geometry ownership/clearance facts | Surface eligibility viewer; rotated/translated fixtures and true obstruction negatives | Existing world query owner and contact publication |
| 6 | Native score lifecycle observations | Native bank display from authoritative settlement; bail and delayed revisions | Existing native score/trick observers; display never creates bank |

API names, permission names, request budgets and rule schema remain proposals.
Do not open six placeholder PRs or claim their tests have already been written.

## Prepared internal input dependency

A four-file patch against official main contains only EventJournal, EventPattern /
EventMatch / match_sequence, their independent regression test and CMake registration.
It applies cleanly without the Arcade adapter, development history or gameplay policy.
Patch SHA-256: 96ffc603ddf19ae6477f74c300cb317d3777309cdc85be705abf6ab51564740a.
Its generic regression compiles independently and passes 24,109 offline checks.

This is an internal dependency of the proposed controller-session API, not a
completed script capability or a submission-ready controller-session PR. No
plugin authority exists yet, so no new permission is declared. Session ownership,
permission-denial and unload tests and a working plugin example must accompany
the later API boundary; they must not be claimed from these C++ fixtures.

## Wallplant policy extraction checkpoint

The Luau qualification and response-selection port has 8,870 comparisons against
the retained C++ policy, including cancellation and repeat input. It is an
unconnected migration component, not a playable Wallplant implementation.
Generic native contact/hold/rebound integration and actual standalone native
acceptance remain mandatory. Casper balance admission, material selection and native-loss-aware drag now have
4,320 retained-policy comparisons. The physical target origin composition used
by Wallplants is extracted into the existing generic orientation helper, with
production wrapper invariants. Neither grants a new plugin writer; native
animation/physical ownership and gameplay connections remain unfinished in this
same initial contribution scope.

## Generic animation join dependency

Expose the existing Animation Studio phase-join operation through
`reskate.animation.join`, using the existing `skater.animation` permission,
clip cache, quota and cleanup. Existing edit/trim APIs cannot join from a
sampled source pose without reproducing this math in the plugin. The new
operation only prepares a clip; it grants no playback or physical authority.
See [the contract and minimal example](CAPABILITIES.md#generic-clip-phase-join).
Actual plugin regression cases are implemented; Windows execution is pending.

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


The input SDK group also includes a narrowly bounded supported-input reservation:
caller-declared prefix/terminal controls, exact original support identity, short
readiness and acknowledgment expiry, exclusive journal claims and release cleanup.
It allows script phase selection to retain an existing physical balance hold.
It does not grant support, playback or score completion. This is part of the
mandatory Casper connection; live readiness must follow actual pose preparation,
not package presence. Source replay passes; the new host fixtures await Windows.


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
