# Arcade Controls integration status

Updated 2026-12-01 (Pacific). Alternative control and gameplay system for ReSkate.
This migration branch is experimental; the owner candidate must include Luau gameplay.
The validated 840c245b integration remains preserved independently.

## Latest migration checkpoint

The latest fully green published migration source is
1a1accd98f9b1daa51a43dc353caa4df9165eded,
[CI 46597090021](https://github.com/notPho-Real/ReSkate/actions/runs/46597090021).
Windows preflight, full integration (151 tests), runtime and packaging passed.
The downloaded x64 DLL and the installer's embedded DLL match exactly:
2985f7c26426ad8fbae339f75991c892cf941f54a664744353517bfd7ab498a6
(47,217,152 bytes). Runtime artifact: 15463576670.
Installer artifact: 15462474559; archive SHA-256:
06235cca86a44ec2516b77b819703facb952e65b5214044a8886b60bf370881a.
Installer file SHA-256:
9ea05c5f005b974de3955b0c3417cecea4af0c70032af302a92534f86b4df463.
No installation or native acceptance was performed on this migration DLL.
The packaged branch label was inherited from the earlier integration template;
source, DLL and CI identities are correct. This checkpoint corrects that label.

The ordered-journal follow-up 54eb2380 and standalone-mod import b265cbc7
are published in 32059fdddee9ec536734d6f302ceedbbc6a14532,
[CI 46601520440](https://github.com/notPho-Real/ReSkate/actions/runs/46601520440).
Windows preflight, targeted, Linux integration and lab checks passed; the full
runtime build is still running.

Current source connects a bounded immutable Luau input program to the existing
native flip service. Bindings, priorities, physical gates and capture masks come
from the plugin; recognition runs at original controller capture, without
scripting on the input thread. It reuses the event journal/matcher, shared edge
ordering, original native owner proof and exclusive action tickets. Legacy
trigger retention now uses the same general press-claim primitive while keeping
its contextual policy and expiry.

[The API contract](../plugin-input-program.md) documents both required permissions,
bounds, original-context semantics and cancellation. Focus loss, disconnect,
owner replacement, conflicting output, scene teardown and unload restore input.
Missing phase publication cannot give an old input new action authority.
Host tests cover schema and permission denial; production-adapter fixtures cover
requests and lifecycle, including Nollie-specific identity. All 15 focused
regression suites and 28 strict ASan/UBSan production-adapter checks pass locally.
The real host test translation units compile; full host execution and Windows
runtime validation are pending for this source.

This is the first limited native execution path, **not the completed gameplay
migration**. Launch/setup, balance/Pivot, vert, camera and remaining existing
actions still require connection. No migrated DLL has been installed or given
new native acceptance. The presentation package is not an owner-test candidate.
Dedicated ground Switch remains independently developed and deferred.

Publication 75f3f5f1965c032822cd75177783089867e884d1 started
[CI 46590763049](https://github.com/notPho-Real/ReSkate/actions/runs/46590763049).
Windows rejected private default constructors in the inline optional factories.
This checkpoint makes the empty bounded value constructors public; native
admission still requires a validated definition. No input behavior changed.

The native stick scheduler, held setup/release and delivered-neutral proof now
live in a shared SDK header. Legacy names alias the exact same implementation;
no timing constants, ownership or native thresholds changed. Existing playback,
model, session and readiness regressions pass. The standalone Luau binding
module uses the real new API and passes its VM cancellation checks. It remains
excluded from the preview entrypoint until the full gameplay connection is ready.

The follow-up ba88fc4b188508996e738179f2440ca64f209973 passed Windows
targeted, Linux integration and lab checks in
[CI 46591503860](https://github.com/notPho-Real/ReSkate/actions/runs/46591503860).
Windows preflight then identified missing declarations in the extracted
controller-capture fixture. This checkpoint fixes that fixture and checks actual
outer-hook delivery: original pad/time before replacement, synthetic-input
refusal, external ownership conflicts, disconnect, menu and overlay exclusion.
The complete rebuilt fixture and five related regression suites pass locally.

Installed native gesture definitions and recipe compilation now live in the
shared skater layer. The upstream asynchronous gesture loader prepares the
immutable execution catalog as well as its display diagrams. The preserved
controller aliases that catalog; its duplicate worker and recipe compilation
are removed. The strict decoder and scheduler are unchanged after type/namespace
renaming, and the decoder compiles under strict host warnings. Production-function
tests establish loading/failure distinction, one-time publication and retained
catalog lifetime. No extracted game data is included in source or packaging.

The next publication ec0b0b074bff6a1ac3fcd44f2a43914f5af5ed31 passed targeted,
Linux integration and lab checks in
[CI 46593535207](https://github.com/notPho-Real/ReSkate/actions/runs/46593535207).
Windows preflight found an MSVC name-shadow warning in the shared edge helper
when included by the controller-route fixture. The local variable is renamed
without changing edge behavior; the rebuilt route regression passes locally.

Current source adds original physical press/release claims to the same input
program journal, including immutable native provenance, exact string identities,
exclusive consumption and no-edge startup observations. Reads require input
and skater.read in addition to both execution permissions. Host tests exercise
all four permission denials, malformed identities and configuration rate limits;
release remains available after the control budget is exhausted. The production
adapter passes 38 focused checks. The standalone Luau module now uses these
claims for LT tap/hold setup and masks the claimed trigger from stock input.
Its VM tests cover quick sequences, original timestamps, held setup, ownership
changes and airborne-edge refusal. This selects setup; it does not yet execute
a native launch or unsupported Pressure action. No native acceptance is claimed.

Original press claims were published as
1a1accd98f9b1daa51a43dc353caa4df9165eded in
[CI 46597090021](https://github.com/notPho-Real/ReSkate/actions/runs/46597090021).
The previous ec0b0b07 runtime and packaging completed successfully; its overall
failure was the corrected preflight warning, not a runtime build failure.

The next source correction preserves multiple LT taps between Luau callbacks.
Ordered reads and exact historical claims reuse the same bounded journal;
overflow is explicit and cannot manufacture a partial tap. The Lua consumer
drains original presses in order before updating the retained hold. Startup
subscription does not consume an existing press. All 49 production checks pass under strict warnings and ASan/UBSan. The actual
Lua quick-tap/loss fixtures pass at 30/60/120 Hz callback cadence; exact Windows validation of
this follow-up remains pending. No native gameplay claim is added.

The standalone mod source now lives in mod/ within this single contribution,
with its independent import receipt preserved. Its real Lua modules, cancellation
and ordered-input tests and the existing setup/push/selection parity fixtures
are integrated into CTest using the already vendored Luau VM. The six integrated suites pass locally, including 2,490 setup, 1,874 push
and 756 selection parity checks. The install manifest still exposes presentation only: this is reviewable migration source,
not an enabled owner gameplay package.

A further ownership correction keeps a working input program and its native
request intact when a proposed destination controller is already occupied.
Successful moves retain the exclusive native session and baseline held input.
Native-service loss restores original controller output. Configuration attempts
are budgeted before schema traversal; cancellation remains unthrottled.
All 57 production-adapter checks pass, including ASan/UBSan; all ten focused
CTest suites pass. Both changed plugin translation units compile locally.
These follow-up ownership corrections still need exact Windows validation.

The next native capability accepts explicit Ollie/Nollie held-gesture rules from
the plugin program. It uses installed recipes, original physical press/release
timestamps, the existing stick scheduler and original physics cadence. A quick
tap delivers setup before release; repeated input polls cannot advance it.
The shared native actor/grab interlock prevents competing delivery. A valid
original AIR flip waits for its own delivered pop endpoint without losing its
timestamp or becoming a ground-command replay.

All 110 production program checks and 36 native actor/interlock checks pass
under strict warnings and ASan/UBSan; all eleven affected CTest suites pass.
The real plugin API and host-test translation units compile locally.
These are source/delivery claims only. This path initially admits ordinary
two-truck ground launches; Manual/rail launch admission and atomic LT setup
selection still need connection before enabling A in the gameplay plugin.
The existing accepted gameplay controller is unchanged. No new native acceptance
or owner-ready package is claimed.

Next: complete launch/setup and plugin action bindings, then run the essential
exact-candidate native regressions. Preserve the accepted native baseline while
this separate branch is under development.

## Preserved native baseline

Core source: `7c2cd2576b468baa6110f87058108fcf71fe6a6a`.
Published evidence: `cc5440630c53138593ab90fd414a2deb52c59fa8`.
Recovery tag: `arcade-controls-core-p50-p51-7c2cd257` (never move).
A verified self-contained recovery bundle and all native rollback artifacts are retained separately.

DLL SHA-256: `02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.
Full CI: [46325044244](https://github.com/notPho-Real/ReSkate/actions/runs/46325044244).
Installer artifact: `15336054471`; archive SHA-256:
`75081eaaa7203fc8c377b7ed5d2c3c68a9c680b4fafe9d461faadf97b8795090`.

[Native status](../arcade-mode/ENGINEERING_STATUS.md) and
[trial inventory](../arcade-mode/NATIVE_TRIALS.json) retain exact results through P52 and Switch S06.
P50/P51 accepted the full physical vert → landing Revert → Manual → ascending
Kickflip → supported landing → native bank, with complete capture, on the same DLL.
Manual durations: 3.410/3.408 seconds; native banks: 412/426 before OFF.
P52 additionally demonstrated 3.302 seconds of physical Nose Manual, Nollie
Kickflip ascent and a 336-point pre-OFF bank. These are inherited baseline results,
not native acceptance of this integration.

P48 remains a contrary mixed-truck contact observation. Its observer stopped the
trial, so natural persistence/recovery is unknown. No causal actuator defect or
observer artifact has been established. The landing-publication fallback is
replay-tested; accepted native trials did not demonstrate that exact fallback
branch. Neither limitation invalidates the observed P50/P51 transactions.
Do not repeat them on an unchanged DLL without a new reason.

## Upstream synchronization

Official main authenticated through Git and the official repository API:
`086fb03ea3ffe416f858fe48c34fcf4bb7aab6aa`.
Latest published stable release is separately `20261116`, commit
`8e4aefca153ce9cb622074ae4de05f81fa71d09c`.
These are different sources. The upstream commit is not signed.

Fork main was synchronized by merge `df8e6533b053ae16f6fa49389e58a19eca6edce8`;
its tree exactly equals official main. No history was rewritten.
The accepted updater and Core development branch remain unchanged.

Integration retains upstream descriptor discovery and bounded per-level retries.
Core's authenticated Boolean asset defaults remain available only through descriptors
listed by the active graph; globally discovered unbound descriptors remain unavailable.
Both upstream boxed-asset and Core asset-import/scoring tests remain registered.
Supported executable remains build 20260929.

## Current gates and next action

- Merge source validation: conflict markers and whitespace checked.
- Offline clang++ checks passed: orientation 268, vert 10,696, trigger dispatch 96,
  Manual step 13,560, and native score progress/settlement regression.
  These do not establish native gameplay or Windows compatibility.
- Integrated Windows compile, plugin tests, packaging: passed
  [46359570651](https://github.com/notPho-Real/ReSkate/actions/runs/46359570651),
  exact source `d89d1ab17ca5d8c427f33d4d31d72de72c828ab6`: 149 preflight and
  140 integration tests; accepted-channel publication skipped.
- Published POC corrections: `5ac2f6a302c92888c68d30c3aac96e8fc56f7f04`;
  [candidate CI 46483583661](https://github.com/notPho-Real/ReSkate/actions/runs/46483583661) passed all required gates:
  149 preflight and 140 integration tests. DLL and installer archive identities
  were independently verified against source and GitHub artifact receipts.
  DLL SHA-256: 65975482c0877b7acd1a845aa5bc1bd22146403cfd930759d1e5a414e107e3bf
  (47,122,432 bytes). Installer artifact: 15410714328; archive SHA-256:
  ea31d76eeae87a101dcb61e82d9fd9ca1a2cb98937b009287b00251e76793d10.
- Published input extraction: 53ea48d939306de0a23e3a5e8ed7c33a3b143268;
  [consolidated CI 46491248996](https://github.com/notPho-Real/ReSkate/actions/runs/46491248996)
  compiled the runtime and passed full integration, but Windows preflight failed:
  MSVC C4459 found the generic journal's claim parameter hiding a fixture global.
  The release gate correctly failed and installer packaging did not run.
  The parameter is now renamed without behavior changes. The generated ground-writer
  fixture passes 2,741 checks under the strict warning policy, alongside journal,
  input-session and physical-state tests. Corrected source:
  840c245bd6c2986e2d4c6478b5df3462064fedcf; [CI 46499845729](https://github.com/notPho-Real/ReSkate/actions/runs/46499845729)
  passed: 151 preflight and 141 integration tests, runtime build and installer packaging.
  DLL SHA-256: 675956447f931cd09e095a359325a999eb32b581e5cb1c2b42b61acb6aeee179
  (47,125,504 bytes). Installer artifact: 15420555388; archive SHA-256:
  45eef60db0d6195c3566f3e320239f3c571638fd5a87f756030ce02ff0eb8f3f.
- AC01 accepted the complete P50-reference physical combo on that exact integrated DLL;
  see [the native receipt](NATIVE_ACCEPTANCE.json) and checkpoint below.
- [Capability audit and proposed boundary](CAPABILITIES.md): complete initial inventory
  of 823 changed paths; [reviewable PR groups](PR_SERIES.md) prepared, not submitted.
  Owner approved staged deterministic-session extraction on 2026-11-30;
  specific API contracts remain subject to validation and maintainer feedback.
- Separate Luau presentation preview: implemented and independently packaged.
  Plugin source: b63087ae9c3aff10cce862496cb99a12c48c43f6.
  ZIP SHA-256: 1f7ba76f11fcbc2f8ecfbe44d573ead855aef59503d536792c63b797d1a9711b.
  It contains searchable Trickpedia entries and the fixed control guide (116 existing
  entries / 178 recipes), requests only menu permission, and passes 18,287 checks
  in the pinned Luau VM with bounded menu fixtures. Those fixtures are not native
  UI acceptance or a substitute for host permission-denial tests.
  It does not enable C++ gameplay, claim input, or constitute the completed gameplay plugin.
- [Maintainer-facing architecture draft](ARCHITECTURE_PROPOSAL.md): prepared, not submitted.
- Ground RT Switch: deferred from initial POC; independent engineer owns it.
  POC preparation disables the unverified native predicate actuator, so it cannot
  install its hook or reserve neutral controls. Original ground RT is consumed;
  Manual Pivot and qualified landing Revert retain their existing routing.
  The 14,255-check input-session regression passes, including unavailable-adapter
  and held-trigger no-replay cases at 30/60/120 Hz representative intervals.
- POC preparation also names both control-menu toggles and experimental installer dialogs
  Arcade Controls and fixes
  candidate metadata to identify current upstream. Historical metadata remains at
  the immutable published Core reference. Installer receipt names, backup paths and the accepted channel URL remain unchanged.
  The 15 focused installer/update/rollback tests pass.
  These edits are compiled and package-verified in the 5ac2f6a3 candidate.
- Native stance interpretation after ordinary rotations, landings and Reverts,
  controller restoration and plugin lifecycle remain POC gates.

The integrated baseline is built and package-verified. Reuse existing permission-gated APIs,
identify narrow deterministic native gaps, and prepare the plugin migration
proposal before any substantial new subsystem. Historical SDK-bound gameplay
is preserved here for integration comparison, not proposed wholesale upstream.
No upstream PR is submitted or authorized by this document.

## Journal extraction checkpoint

The runtime uses the extracted generic event journal for bounded storage,
sequence identity, clock continuity and atomic consumption. Recognition and
native dispatch retain their existing owners and cadence. No plugin control API
or second input engine has been introduced.

Offline checks pass: generic journal/cursor/sequence 24,109; existing event architecture 1,951;
production session 14,255 plus 648 takeoff and 326 jump-idle cases; source input
contract 2,981,393; trigger dispatch/input 96/66; digital Manual 3,605; rail handoff
166. The new generic test is registered in CMake and the active Windows preflight.

The additional physical-state fixture's pre-existing mismatch is corrected without
production edits: native positive-up boundary values, production diagonal Manual
qualification, and the existing 450 ms throw window are now explicit. Compatibility
and strict fixture boundaries remain covered, and sampling covers 30/60/120 Hz.
All 666 checks pass offline. Its old failures on unchanged and extracted source
remain retained; they were stale expectations, not a demonstrated gameplay defect.
The repaired physical-state fixture is now explicitly selected in Windows preflight;
it passed in the corrected 151-test Windows preflight. Existing compatibility/strict cases remain tests,
not selectable product control profiles.

The extraction passed the corrected full Windows build and integrated packaging.
AC01 now supplies targeted native acceptance on the extracted implementation.

The copy-out cursor additionally preserves between-tick edge timestamps, reports
overwritten events, and rejects continuation after cancellation or clock rollback.
The existing event and production-session suites pass again with these epochs.
The runtime also uses the generic bounded sequence matcher. Its caller retains
token meaning, priorities and recognition windows; the extracted code preserves
newest-complete selection, physical order, exact expiry boundaries and consumption
masks. Existing production input suites pass unchanged. This introduces no script
callback or new native authority.

Script permissions and owner-scoped session delivery remain the next boundary.

## Latest independent diagnostic handoff

S07 ran once on source `4440fabfe198fd1040a7aaa4b68d7bb0416e9d33`,
DLL SHA-256 `083cadb8523c2b8fd0b59fcdef74811cdba0d01ba343474f472d96ac09f4d969`,
green [CI 46356385235](https://github.com/notPho-Real/ReSkate/actions/runs/46356385235).
The stock reference returned 337 native samples without worker errors. Its supplied
analyzer found one complete commitment call route and 337 physical-body observations
without missing/rejected frames. This is diagnostic evidence for the independent
Switch engineer, not ground RT acceptance or an integration regression result.
The producer footer separately reports rows=3, dropped=3, actor_rows=182,
factory_rows=11 and blendspace_rows=0. The 24-frame commitment route is useful
diagnostic evidence, but this is not a lossless native transaction capture.
Controller-capture completeness and clock-domain correlation remain separate claims.

Reference receipt SHA-256:
`3542d48a1133fd3138495295ff0b6a3ed70dd96c927e6a09df0b0bb0794b6baf`.
Exact Core7c2 DLL/settings/receipt restoration passed; 189 rollback snapshots and
the score pack are preserved. The exclusive hardware lease is closed and revoked.
S08 has now completed after the Core regressions; investigation remains independently owned.

## AC01 integrated native checkpoint

Source 840c245b loaded with the verified DLL identity above. The unchanged P50
worker completed genuine vert flight, landing RT, physical Revert, seamless Manual
admission, 3.407 seconds of physical balance, Ollie, native Kickflip during ascent,
supported landing and a 427-point native bank observed 39 times before OFF.
Independent board/hips turn measurements were 171.82/158.93 degrees across 24 samples;
no physical threshold changed. All 4,735 controller records were retained, unique
and contiguous, with zero drops and no overflow.

The landing-publication fallback branch was observed once in this successful line.
It explicitly supplied no input authority. This closes the absence-of-execution
evidence gap for that branch, but does not prove the fallback was necessary to
admit this RT edge. P48's separate contact discrepancy remains unresolved.

Physical and score reads remain non-atomic. The handoff retained one uncertain
sample; the 138-sample Manual interval retained two uncertain samples and 136
qualified samples. The established verifier passed without treating uncertain
observations as qualified support or lowering thresholds. Balance telemetry has
bounded arrival freshness; native generation-clock correlation remains unverified.

The session closed normally. Exact Core DLL/settings/receipt restoration and all
190 rollback snapshots plus the score pack passed independent verification. The
exclusive lease is closed and revoked. Two runner-only defects were corrected:
a post-install check was scheduled before installation, and rollback template
rebinding omitted S07 from the expected inventory. Both guards stopped before the
respective mutation; all original receipts are retained. No runtime rebuild is needed.

Remaining owner-package gates: broader ordinary-180 stance/stock-control restoration
regressions; plugin host lifecycle and
permission/owner boundaries; staged gameplay policy migration. Manual/Pivot,
Nose Manual/Nollie and the representative camera/console-OFF path now pass in AC02. The separate
presentation preview is reproducibly packaged and tested, but does not enable or
replace gameplay. Ground RT Switch stays deferred and is not a POC blocker.

## AC02 core regression checkpoint

The same 840c245b DLL passed the retained Manual/Pivot sequence: 3.277 seconds of
physical Manual; 193.69/166.51 degrees of independent board/hips rotation at 698 ms;
supported fakie Manual continuation; native Kickflip ascending at 3.623 m/s;
supported landing; and a new 329-point bank observed 37 times before OFF. The
unchanged 180±30-degree rotation and 30-degree coherence limits passed. This older
physical recipe does not establish complete controller capture.

The Nose Manual line then passed with 3.308 seconds of front-only physical balance,
native Nollie 16 → Nollie Kickflip 17 during ascent at 3.950 m/s, supported landing
and a new 335-point bank observed 38 times before OFF. All 4,777 controller events
were retained, unique and contiguous, with zero drops. This is Nose Manual pop
evidence; the recipe does not press LT, so it does not newly verify LT tap setup.

Camera orbit reached both directions and recentered to 4.21 degrees. All 171 ON
ticks and 180 OFF ticks were retained; OFF had zero Arcade camera writes. Native
camera restoration on console focus withdrawal passed. Direct OFF of an actively
owned camera and every presented frame remain separate, unproven claims.

An earlier Nose trial stopped after all 13 scheduled inputs when a readiness read
aged to 114 ms during the passive tail. It retained 3.308 seconds of physical Nose
Manual and all 3,243 controller events. No new pre-OFF bank was observed. The
runner now permits bounded observation only after every input was delivered and
released, neutralization succeeded, and focus/owner remain valid. Fifteen offline
checks cover the retained failure and negative cases; all 89 existing functions,
active-input freshness checks, physical thresholds and session limits are unchanged.
The follow-up passed normally, without exercising that recovery branch. No runtime
source or DLL changed and no CI rerun was needed.

The score analyzer also now rejects an inherited previous-line bank using a
pre-trial native identity baseline. The first Nose trial's retained 329 points
belonged to the preceding Manual line; it is explicitly rejected as new evidence.
The valid AC01 427, Manual 329 and subsequent Nose 335 banks remain established.

Normal close and independent exact Core restoration passed. All 191 rollback
snapshots and the score pack are preserved; the hardware lease is closed/revoked.
The current [receipt](NATIVE_ACCEPTANCE.json) contains hashes for successful and
interrupted trials. No owner-ready package claim or public-updater change.

## AC03 integrated grind checkpoint

The unchanged 840c245b DLL passed the retained rail-entry/pop-out/Kickflip recipe.
Across 200 native samples with one owner, the sequence was riding → launch → air →
grind state 401 → pop-out → air → riding. The post-grind native Kickflip 2 appeared
during ascent at 3.156 m/s; two-truck supported landing was retained in 35 samples.
Both original native prerequisite gates passed, with no worker or observer errors.
Actual native and cached simulation steps were 1/30 second.

Three retained video stills corroborate rail support and the balance HUD, airborne
pop-out, and the native Kickflip label. The visible line total is not authoritative
banking evidence. This older recipe does not establish lossless controller capture,
a Manual follow-up, or repeatability; those are not inferred from this result.

The temporary native rail was removed through its exact owned map/generation/
revision/geometry record before normal game closure. Exact Core DLL/settings/
receipt restoration and all 192 rollback snapshots plus the score pack passed
independent verification. The AC03 lease is closed and revoked. No runtime source,
physical threshold, or DLL changed; no CI rerun was needed.

The separate S08 stock-push diagnostic has completed; see its qualified result below. Its runtime source is
8d059f9ab083b909788e5697fc0b0573c7297361, DLL SHA-256
b272f4e4191fe901a5596b614208d8fcc32528c033ffc0922a5868968f8fdd37
(50,330,624 bytes). Runtime build succeeded in 46507538206, whose broad preflight
failed on missing test fixture stubs. Fixture-only descendant e03acde6 passed
[tests-only CI 46514283870](https://github.com/notPho-Real/ReSkate/actions/runs/46514283870):
149 Windows preflight tests, 55 targeted tests, Linux and macOS. No runtime rebuild
or integration of the independent Switch actuator is implied.

## S08 coordinated diagnostic checkpoint

The independently built 8d059f9a diagnostic ran one stock push/release with Arcade
OFF, after AC03 was closed and restored. Its supplied worker changed only process
identity bindings. All three scheduled input events were delivered; 351 physical
samples and seven complete, local factory-context records were retained without
worker/observer errors. The supplied analyzer matched the local pose owner,
definition and retained input pair in all seven records. Provider pointers differed
in all seven, as expected for distinct native interfaces; this is not a lifetime
ownership grant or physical Switch acceptance.

The original producer footer reports zero dropped/unpaired factory records and
158 actor rows, but explicitly does not claim coverage of all native producers.
The controller capture retained all 2,650 unique, contiguous numbered records and
reported expected=drained=2,650, dropped=0 and overflow=false. It also reported
complete=false and a global drop counter change from 201 to 202. The entire
transaction is therefore not labeled lossless. No missing terminal record was
invented and no repeat trial was run. The independent Switch engineer received
the exact trace and its limitations for offline analysis.

The game closed normally. Exact Core DLL/settings/receipt restoration, all 193
rollback snapshots and the score pack passed independent verification. The S08
lease is closed/revoked. Integrated gameplay remains on the green 840c245b build;
the independent diagnostic DLL was not merged or left installed.

## Luau owner-playtest requirement

The owner clarified that their playtest must represent the proposed **single
Arcade Controls PR**, including its Luau gameplay migration. The old C++ gameplay
DLL is a preserved regression reference, not the owner-test deliverable.
Dedicated ground Switch remains deferred.

AC04 was cancelled before installation, launch or hardware access. AC01–AC03
remain unchanged on 840c245b. The device remains at the independently verified
S08 restoration, with all 193 rollback snapshots preserved.

Migration is isolated on `arcade-controls-luau`; the standalone package has a
separate `gameplay-migration` branch. Current implementation:

- Generic bounded original-controller history and a read-only `input.history`
  API using the existing event journal and permission model.
- Native capture publication before replacement/masking; no second recognizer or
  script callback in input hooks.
- Luau history consumption with bounded draining and cancellation on lost input.
- Luau LT setup policy preserving the existing physical tap/hold, charge, launch
  freeze and context/owner rules. Direct C++ reference replay: 2,490 checks pass.
- Portable history: 57 strict-warning checks pass. Luau history consumer: 12 pass.
  Production controller capture: 38,271 checks; telemetry: 4,431 checks.
  History also passes address/undefined sanitizers. The API and host-test
  translation units pass local compilation.

The actual plugin-host tests are added, including denied permission, but their
local full build is blocked by the installed macOS standard library's missing
floating-point `from_chars` in existing console parsing. This is not a gameplay
failure. Published input-history source 33a0c782b484cbc26e18be495be9609051db4e91 passed
[CI 46528955077](https://github.com/notPho-Real/ReSkate/actions/runs/46528955077):
152 Windows preflight and 142 integration tests, including actual plugin-host
execution, runtime compilation and installer packaging. DLL SHA-256:
7e2709f5292b1f7d5a88b58ac6f50adcf42012cfee805cd3cbd56b3e5955eddc
(47,138,816 bytes). Runtime artifact 15432229480, ZIP SHA-256:
9d2f7f8f3334386d30f7da42c39d0cc5cfa190882fe68b40f53f29e6ca191aa6.
Installer artifact 15432732973, ZIP SHA-256:
71692637eaf319aacf808972b166b535be2ae078f26b77760674d3fa3114c0e8.
The runtime/source identity was independently checked. It was not installed,
native-tested or offered as the Luau owner-playtest package.

The Luau modules are not yet wired to native action execution. Next is the
owner/episode-bound request and exclusive-consumption boundary, then connecting the migrated
bindings/selection and verifying unload, cancellation and native latency. Raw history alone cannot authorize a landing action. No migrated gameplay
acceptance, completed SDK architecture or owner-ready package is claimed.

Standalone Luau policy checkpoint: 9c2f7cd (following setup 76aaabf1 and
selection c1a64c5a). The existing named/grind selection matrix passes 756 reference
checks; automatic-push policy passes 1,874 reference checks. No new trick mappings
or cruise-speed limits were added. These modules are not connected to execution.

## Native ownership extraction checkpoint

The retained native observation state is now shared SDK code in
`Engine/Game/Skater/native_control_state.h`. It preserves the original physics
timestamps, rider/contact/action generations, airborne episodes, invalidation,
correlation and diagnostic mismatch reporting. Gameplay-specific client-phase
continuation stays in the existing adapter. There is no second native tracker.

The existing controller route is now `input::ControllerRoute`, with physical
sample and neutral-policy adapters. Controller ambiguity, finite explicit
selection, neutral arming, owner proof, freshness and revocation are unchanged.
Gameplay normalization remains outside the SDK routing kernel.

Eight affected existing test executables pass locally, including 98 native state,
47 native selection, 894 route checks and the production wrapper/capture fixtures.
The SDK headers also compile and execute independently with strict warnings and
without Arcade headers. These are internal C++ building blocks: no new script
permission, public native action API, native gameplay acceptance or owner-ready
candidate is claimed. Published extraction 8bbb2427afccccf44fda57890236e121989b42da is
green in [CI 46532878995](https://github.com/notPho-Real/ReSkate/actions/runs/46532878995),
including Windows tests, full runtime integration and installer packaging.

Next implementation boundary: one plugin-owned session using these existing
route and observation primitives, original-event claims and supported native
adapters. Session installation/replacement and unload must revoke pending
authority without manufacturing fresh edges. The preserved 840c245b DLL remains
the comparison baseline, not the requested Luau owner-playtest package.


## Native flip delivery boundary

The accepted native motion-entry reader is now a reusable SDK helper. Its
unchanged clip/tag offsets and GUIDs live in the supported-build header; the
existing adapter aliases the helper. Native pop/jump tag boundaries, sample
selection and bit preservation remain covered by the retained fixtures.

The existing flip actuator now records exact-ticket request, intent-write,
motion-commit and advancing-evaluation observations. `arm` returns the ticket;
a read requires that ticket and the same current native owner. Prediction
commits do not establish initialization. An initialized delivery does not claim
animation completion, a physical landing or banking. Old/overwritten tickets
are unavailable; cancellation cannot be revived by late callbacks.

Focused verification: 29 strict/sanitized delivery-state checks, 16,238 existing
neutral-flip production checks and 1,456 rail-pop checks pass. Actual native
callback compilation/acceptance remains pending the next consolidated runtime
batch. No public scripting command or new permission is exposed by this step.

Next: move the sole native observation producer behind the shared SDK boundary,
preserving the original callback and per-session cancellation; then connect
owner-bound plugin requests to the existing actuator. Do not use the cleanup-only
OFF observation as input authority or add a competing physics tracker.

## Shared physics producer and Luau observation

The sole input/action observation producer now lives in Extension/Skater/control_observer.
It retains the authenticated local physics callback, original sample clock,
native owner revalidation and the existing generation state. The legacy gameplay
controller consumes a session-local view; Arcade OFF cannot invalidate the
shared source needed by a separate plugin. A cancelled view cannot replay the
same native step. The cleanup-only motion observer remains cleanup-only.

The new read-only reskate.skater.control_state() uses skater.read and exposes
pointer-free original evidence with exact string identities. It neither creates
an input edge nor grants execution authority. Native addresses and fingerprints
are in generic supported-build headers, with compatibility aliases for the
preserved implementation.

All 35 selected offline regressions passed, including the exact producer,
consumer isolation, controller publication and production-composed Manual,
Pivot, HUD, camera, native score handoff and cancellation checks. The new view
and exact producer also passed 198/18 strict ASan/UBSan checks. Changed Luau API
and host-test translation units compile locally; the actual host now includes
permission denial and exact 64-bit identity tests. Windows runtime compilation,
host execution and native acceptance remain gates for this source batch.

Next: connect one plugin-owned action session to original journal claims and the
existing native adapters, then wire the already ported Luau setup, trick-selection
and push policies. The plugin is not yet a gameplay replacement; no new native
acceptance or owner-ready package is claimed.

## Native flip service checkpoint

Published observer/action-delivery source:
3134da9b9bfd0e4a27b7ff1e884bc349407e047a, CI 46538482966.
Its targeted checks and Linux integration passed. The Mac/Linux lab suites
failed one source-boundary test that still searched for the removed
validate_request_probe function and scanned unrelated logging code. The test is
corrected locally, explicitly checks its boundary, and also checks the shared
producer. All 18 telemetry contract tests pass; no runtime timing or physical
threshold was changed to address this test failure. Windows preflight also exposed MSVC C4459: the newly templated continuation
adapter's owner parameter shadowed a generated fixture global. That parameter
is renamed without changing behavior; warnings remain errors. Runtime build
and the corrected Windows gates remain pending.

The existing flip actuator now resides in the shared skater action service.
The legacy controller forwards to the same native lease and three hooks; its
grab interlock is retained as a required process-lifetime native dependency.
Existing actor selection, ascent admission, native commit/evaluation and cleanup
bodies were compared against the pre-extraction source after resolving the
relocated layout constants. Native GUIDs and fingerprints are unchanged.

Requests and caller cancellation now require the exact armed ticket. An old
request cannot acquire a newly armed lease, and stale caller cleanup cannot
cancel a later action. Actual production request/cancellation fixtures cover
foreign/zero/replaced tickets and availability, rider, AIR, ascent and grab
failures (16 checks, also strict ASan/UBSan). The native delivery,
immediate-flip entry and rail follow-up fixtures also pass. After the Windows
parameter rename, all 15 selected observation, native-state and production
Manual reservation tests pass, including their rollback controls. This is internal SDK execution infrastructure, not a public Luau
command or new native gameplay acceptance.

Remaining: exclusive plugin/session admission through the original input journal,
permission-gated supported-action requests, full gameplay policy wiring, exact
Windows compilation and native regression of the representative Luau package.
The preserved native baseline remains untouched.
