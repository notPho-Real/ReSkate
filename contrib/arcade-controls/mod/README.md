# Arcade Controls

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
compiled candidate for unaffected regressions. See [exact identities and gates](../STATUS.md).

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
is deferred. See [exact candidate and receipts](../STATUS.md).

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
lifecycle/core regressions must pass before delivery. See [current evidence](../STATUS.md)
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
intact. See [AC19 evidence](../STATUS.md) for exact runtime/package/CI identities and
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
Luau lifecycle/compound-gameplay replays pass. See [current evidence](../STATUS.md)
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

The native query dependency now supports the standalone original-AIR scope and
the retained map-independent wall/anchor geometry. Physical plant/hold/rebound
dispatch is still being connected. A green dependency DLL or packaged Lua
policy does not constitute Wallplant or Casper gameplay acceptance. The shared
physical hold now uses the command's immutable timing through orientation and
rebound; the Lua policy retains 160 ms. This does not yet connect Wallplant entry.


Alternative control and gameplay system for ReSkate.

This is an **experimental Luau gameplay package** for the matching experimental
runtime. It is not owner-ready. AC12 verified activation, push, Ollie and ascending
Kickflip on its exact runtime/package pairing; remaining gameplay paths require
their own native acceptance. The accepted historical baseline remains separate.

## Installation for development validation

Install the matching experimental ReSkate runtime with the owned input-program,
contact, camera, clearance and AIR-motion APIs. Extract the `arcade-controls`
folder into ReSkate's Mods folder and grant its listed permissions. Open
PLUGINS → Arcade Controls, select Enable, then close the menu. It starts OFF
and uses the primary controller (slot 0). Do not enable the historical C++
Arcade implementation alongside it.

Disable releases input and camera ownership. Owner/focus loss, map changes and
unload stop gameplay; a new explicit Enable is required. Removing the mod
restores the ordinary package configuration. The accepted updater is unchanged.

## Current scope and limitations

The actual entry point connects the Luau input vocabulary, Ollie/Nollie setup,
ascending flips, repeated flips, grabs, rail requests, automatic push,
Manual/Nose and Pivot, balance HUD, camera, vert recognition, landing Revert
requests, bounded native AIR handoff and LB/RB preparation/airborne rotation. Source, replay and real Luau VM tests
cover these connections. They still require exact-package native acceptance;
a queued request or submission receipt is not proof of successful gameplay.

The compiled animation-authoring dependency adds placement-space sampling,
bounded limb/support solving and native phase baking. casper_pose.lua now selects
the existing entry, balance range and exit keys through these SDK operations.
It loads in the real Luau VM; Windows host pose-parity tests passed in
CI 47047880665. The live Casper coordinator now connects those clips with the
governing balance, native material resistance and custom model credits. Physical
Casper and legitimate native combo settlement still need exact-package testing.
Both required mechanics remain unavailable for owner acceptance until their
complete standalone gameplay paths are native-tested.

Wallplants and Casper are mandatory in the owner-playtest package and initial
public POC. Native activation is resolved and Casper is enabled in source.
Wallplant's physical dispatch and contact-aligned pose are source-connected;
native acceptance remains unfinished. This development package is
not the intended owner deliverable. Both must be enabled and native-tested here
with the historical C++ mode disabled.

The Wallplant qualification/response policy has been ported and compared offline
with the retained implementation. It is not connected to native plant/hold/rebound
execution in the earlier policy-only checkpoint. The live adapter above now
connects physical execution. All Wallplant and Casper policy/pose modules are explicitly
included in the package allowlist, with the required animation permission.
Packaging their source does not establish live execution or native acceptance.
The native hold/return ownership mechanism has been extracted for reuse without
changing the historical 160 ms hold or its physical publication checks.
Casper balance admission, material selection, per-step drag and branch selection
match the retained policy in 5,040 offline comparisons. Native slowdown is credited rather than
compensated by acceleration. They are not yet connected to the owned native
pose/animation and physical motion services.
A generic SDK connection to the existing expiring, exclusively owned clip player
is now source-implemented for the Casper migration. Its Luau phase coordinator
preserves entry, indefinite hold, exits, spin and renderer-acknowledged completion
in 8,820 original-step comparisons. It is not yet connected to the live entry
point, physical balance/drag or authoritative scoring. Pose construction is
source-implemented separately as described above.
The SDK also supplies a bounded fresh native-pose snapshot for live seed
preparation. It observes the body and board without taking the recording slot,
starting playback or claiming physical support. Live preparation and physical
execution remain to connect and native-test.
casper_motion.lua carries the unchanged authored pose controls, generated from
the same source as the preserved C++ tables. Its 238 scalar comparisons pass;
this data does not supply physical support or completed native pose solving.
These are development staging boundaries, not feature deferrals.

Wallplants must preserve physical entry, planted hold, rebound, map-independent
eligibility and trick/combo continuation. Casper must preserve authenticated
animation, sustained controllable physical balance, exit, trick/Manual continuity
and legitimate native scoring. Both require conflict cancellation and stock
restoration. Render-only poses and generic velocity impulses are insufficient.

Direct ground RT Switch is the sole agreed major-mechanic deferral. Native
Pressure execution remains unsupported; classified requests never silently
substitute another launch. Native banking, compound combos, steering and
restoration must be rechecked on the integrated candidate.

The 116 Trickpedia entries and 178 recipes describe existing source mappings.
They do not claim every listed feature is active or native-accepted in this
package. One fixed controller scheme is provided.

Permissions are limited to menu/overlay, original controller capture and
replacement, skater control/observation, original physics/contact observations,
world queries and camera ownership.
The package contains no native addresses, game assets or development captures.

GPL-3.0; see LICENSE.

## Historical migration notes

The notes below record development before the gameplay entry point was enabled.
Their presentation-only and remaining-connection statements describe those
earlier checkpoints; current package behavior is stated above.

## Development

The menu, search and control guide are ordinary Luau code. No game assets, native
addresses, credentials, telemetry or local machine paths belong in the package.
Keep native execution in reusable, permission-gated SDK capabilities as they are
introduced. Keep one fixed controller scheme.

GPL-3.0; see LICENSE.

## Gameplay migration

This branch adds the input-history consumer and LT setup policy in Luau. The setup
policy passes 2,490 comparisons against the retained C++ implementation. The complete compound gameplay path is not connected yet; this is not an owner-test
package. The owner candidate must include the actual gameplay migration proposed
for the single Arcade Controls contribution.

Named and rail-dependent trick selection now belongs to the plugin modules
`bindings.lua` and `selection.lua`. All 756 reference combinations and
invalid-input checks pass in the pinned Luau VM. The bindings contain semantic
trick keys only, with no native actor IDs or game assets. No catalog expansion.

The runtime connection remains incomplete. The development input program connects
original launch/setup input, automatic pushing, directional single flips,
ordinary double/triple Kickflip and Heelflip input, basic
and directional grabs, Manual/Nose, physical Pivot requests and input-bound
follow/orbit camera policy. The plugin captures both original right-stick axes
for the camera, preventing orbit input from leaking into stock flick controls.
Repeated input retains one base actor and uses the existing native held gesture
and catch observation; these are offline-tested connections awaiting exact native
acceptance. Owner testing
still requires the remaining supported actions, vert, complete combo/lifecycle
wiring and exact-candidate gameplay regression on the migrated implementation.

The development ramp-support policy is now in ramp_support.lua, preserving
the retained two-wheel contact qualification and binary32 thresholds. Its
3,699 parity/history/landing-adapter checks pass. The generic authenticated contact subscription
and separate board-root observation now feed its history adapter. This does not
yet activate native vert execution; board-reference pose alone cannot prove
ramp support. The adapter also retains a valid native frame when contact
publication is temporarily missing, while independently distinguishing wheel
support from the world-owner metadata needed for ramp qualification.

The original contact adapter also retains SDK surface_revision strings for
bounded equality across physics publications. Local group numbers remain
publication-local. The new revisions support the pending flight migration;
they do not activate native flight or authorize an action.

The separate publication adapter retains the original input frame alongside
authenticated live body/contact observations. It can describe original AIR
and live ground without relabeling either. Unknown, future and incompatible
contact data stay unavailable. This observation boundary does not execute
a Revert or give live state ownership of an earlier trigger edge.

The departure policy in vert_takeoff.lua recognizes genuine curved-ramp
takeoff and retained single-wheel support. It now composes the existing landing
window with ramp-contact publication continuation, original AIR/live ground,
P43's missed callback and busy-reader support. Chained takeoff confirmation
also preserves original200/live201, idle and push-completion lineage.
Its351,510 comparisons match the retained controller at30/60/120 Hz without
changing physical thresholds or original deadlines. Native execution remains
pending; this module is not enabled in the live program.

The landing-window policy in vert_landing.lua preserves original airborne
trigger provenance, contact-publication handoffs and fixed Revert deadlines.
Its586,111 replay comparisons match the retained C++ policy at30/60/120Hz,
including identities larger than Lua's exact numeric range. This is recognition
policy only: activation still requires the native execution connection and
exact-candidate gameplay acceptance.

Automatic-push selection is also ported to `push.lua`, with 1,874 comparisons
against the retained C++ policy: analog cone boundaries, 30/60/120 Hz sample
intervals, temporary native exclusions, invalid speed, and enable/menu/owner/clock
cancellation. It requests a held native push without imposing a cruise-speed cap.
Native support and exclusive controller admission remain outside the policy.
The development native program now connects this policy to the owned native push.

The development native connection compiles A and X bindings through the
permission-gated input program. The actual Luau setup policy selects native
Ollie/Nollie held recipes from original A/LT press and release records. It merges
both controls through a common journal cutoff, retains rapid taps between
callbacks, and freezes selection at the original A release. Held Pressure is
explicitly unsupported; it never selects a substitute launch.

An immediate ground X is now bound to that same released Ollie/Nollie and
retains its original timestamp while waiting for authenticated native ascent.
The SDK reuses the accepted native continuity checks; the backend independently
refuses non-rising execution. Pre-release and unrelated-flight negative controls
remain rejected. This is source/replay verification, not a native result.

Native code owns gesture timing and input cancellation. An unchanged release
does not wait for another script callback. A changed LT dependency or expired
tap decision cannot release the old recipe. Source tests cover 30/60/120 Hz
callbacks, exact large identities, native-decision races and history loss.
This remains offline evidence, not native launch or latency acceptance.

The preview entrypoint still does not enable gameplay. The development program now
connects Manual/Nose entry, native balance, physical Pivot evidence, Ollie-out and
the Luau balance meter. Vert, rail execution and complete combo/lifecycle integration
remain to connect before a representative owner candidate. Loss of native ownership
requires explicit reacquisition; the plugin never reinstalls held input on its
own. Ground Switch and native Pressure execution remain unavailable.

This directory is the standalone mod source within the single Arcade Controls
contribution. It is not built into the SDK runtime. With
DINGOSDK_BUILD_PLUGIN_TESTS enabled, CTest runs the actual Lua modules and compares
setup, push and selection against the preserved C++ reference policies.
SOURCE.json records the independently preserved package import. Subsequent
contribution edits belong here; this is not a generated runtime dependency.


The native-program development module now connects automatic pushing through
program_hold("push", ...) and the existing board.motion observation. It shares
the original controller journal and single output owner with setup, launch and
immediate flips. This remains incomplete gameplay wiring, not an owner-test
package; vert, compound combo handoffs and the remaining supported actions
still need their plugin execution paths. The connected camera and other migrated
paths also require exact-candidate native regression.

manual_balance.lua holds the migrated balance dynamics independently of scoring
and contact admission. Tests replay the retained policy through original physics
intervals with exact binary32 state comparisons, including successor transfer
and no three-second gameplay timeout. The development program connects it to
native balance ownership and the Lua meter; simulated continuity is not physical
gameplay acceptance.

Existing single-press directional flip selection is connected in the development
program: neutral/left Kickflip, right Heelflip, up Impossible, down Pop Shove-It,
and the existing diagonal Hardflip/Inward/Varial identities. Both ordinary and
Nollie actors use the shared native catalog. Original input direction is captured
at X, including immediate released-pop follow-ups. This is offline routing
evidence, not native acceptance of the migrated gameplay package.


The development program connects the existing basic BS, Melon, Nosegrab, FS Grab,
Tailgrab, Japan, Benihana and Airwalk bindings to the shared native grab service.
Original B holds/releases and native catch ownership survive quick taps and the
program's own Ollie/Nollie handoff. Unsupported Madonna remains unavailable.
The package entrypoint still does not activate this development program.


The development program also accepts the existing reskate.camera table as its
third constructor argument. Follow/orbit and recenter policy run in Lua, using
the native framing measurement and authenticated input-bound entity root.
The SDK retains exclusive camera writes, a 150 ms renewal limit and restoration.
This connection has offline parity/lifecycle evidence; it has not passed native
camera acceptance and is not yet enabled by the public presentation entrypoint.


The development Lua program now routes qualified landing LT/RT before ground
setup through the existing supported-turn API. Pending contact consumes a
bounded original-edge reservation without moving the board. Independent native
support is still required before Revert execution. Manual/Pivot provenance,
reservation cancellation and common-prefix launch handling are tested offline.
The generic native AIR handoff, approach queries and exact-package gameplay
acceptance remain incomplete; the public entrypoint stays presentation-only.

The staged Casper selector preserves X→Y entry/return and X→X Flip timing in
the shared input journal. It is not yet connected to live physical execution.
Casper and Wallplants remain mandatory for the owner-playtest package.


Manual Pivot selection now belongs to Luau and calls the shared supported-turn
SDK with the original RT direction and physical balance episode. This package
requires the matching updated experimental runtime; it must not be paired with
an older DLL that only accepts landing turns. Native verification is pending.


The next Casper connection uses a bounded SDK supported-input reservation, so a
qualified X→Y can retain the genuine Manual while Lua selects its phase.
Ordinary Y still cancels. The readiness lease must follow live pose preparation;
the mechanism is not enabled merely because the staged module is installed.
Both Casper and Wallplant remain mandatory native-tested delivery gates.


The package also includes casper_seed.lua: current-episode native pose
preparation, fresh foot-pose reauthoring at entry and owned cache cleanup.
Its matching runtime must provide animation.prepare_controlled(). The readiness
check prepares the existing player without taking animation ownership. The
actual plugin prepares these resources during supported Manual and releases
them on stop/map/owner cleanup. Gameplay phase dispatch remains staged until the
physical drag/scoring connection is complete; this is not owner-ready.


The matching SDK now also offers bounded, physics-rate supported resistance.
It preserves collision slowdown instead of applying delayed client-side
velocity deltas. Casper's live material/phase/scoring connection remains in
progress; this development package still does not enable that incomplete path.
Failed Casper player/cache cleanup retains ownership for retry and blocks
fresh playback. Both Casper and Wallplants must be enabled and native-tested
in this standalone package before owner playtesting.


Casper's original surface-dependent drag now uses the shared native contact
resolver and a Luau-authored material table. Selection occurs on the original
physics callback, with the existing ordinary fallback for unknown evidence.
This dependency is implemented and tested offline; phase/scoring integration
and native acceptance still precede owner-ready packaging.
