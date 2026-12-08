# Arcade Controls monitor handoff — December 5, 2026

## Repair packaging — December 7

The matching existing runtime build802 (run47977789560, source52babd48) completed
successfully; reuse its artifact rather than rebuilding unchanged native code.
This includes the prior same-flight Manual landing correction and preparation
refusal receipts. Native owner acceptance remains separate.

The recorder now serializes each observation once when collected and keeps only
immutable serialized records. Saving encodes one header, not the full retained
history. An injected serializer failure is isolated from gameplay and reported
as a diagnostic loss. The regression fails before the correction and passes
afterward; the composed Luau suite passes. This removes the identified bulk
serialization work; native save latency and file-write time still need measurement.

The packaged Luau source includes the natural coping grind meter, prior narrow
Wallplant input correction, post-bail recovery, and the improved diagnostic paths.
This is a repair candidate, not acceptance of all four owner reports. No native
gameplay tests, new runtime build, or installation occurred during preparation.


## Deck connectivity restored — December 7

Read-only reconnection succeeded. All 42 installed files exactly match package
385041c0; both incident report hashes are unchanged. No installation or gameplay
input. Retrieved ReSkate.log.1, ReSkate.log.2 and the session log; the current log
alone began after the incidents.

Rotated native log now corroborates the coping episode: at native ms3109871657,
the original history label mask includes 50-50 Grind (bit25); original physics
at ms3109871634/1666 is state401, owner14, holding=false. Installed standalone
code has no grind-meter route. This is correlated recognition/presentation and
physical evidence, not a proved native-producer occurrence identity or GPU ack.

Native hold/rebound records exist for occurrences226 and431 before the retained
failed-attempt windows; no hold-entry/rebound for failed requests603/605 appears
in the retrieved log. Do not label those requests successful plants or assume
a hold cancellation caused their bail. The geometry/preparation refusal is still
not recorded in the installed receipt.

Both automatic incident saves exceeded the callback budget (423 ms and411 ms).
They occur after the reported wipeout stops; they do not establish the cause of
the preceding failures. Recorder performance needs attention before further
owner testing. The four gameplay issues remain open; the connectivity blocker
is cleared.


## Current investigation — native access blocked, December 7

No four-issue resolution or owner-readiness claim. The read-only Deck evidence
request failed because steamdeck.local could not be resolved. The pinned transport
has only that hostname; no input or console action was sent. Hardware handoff
remains revoked with no queued actions. Await Deck connectivity for native logs
and current reports; do not repeat CI polling.

Additional confirmed diagnostic defect: incident_debug sampled native_sequences
inside its 50 ms throttle, while NativeScoreViewReader invalidates continuity on
an unqueried client tick. The recorder now queries every client tick and retains
every sequence revision and HUD score/manual transition, plus its heartbeat.
A regression fails before this correction and passes afterward, including a
score reset within the heartbeat and explicit observation loss. Composed Luau
checks pass using the retained VM. This corrects diagnostic continuity, not a
proven gameplay combo-reset cause.

Exact incident-2 replay through current grind_balance yields views on all 17
saved rail-family steps (about 532 ms between first and last) and none on the
other 365 steps. This verifies coping input-to-view coverage without a Y edge;
native recognition, screen rendering and physical balance acceptance remain open.
No new gameplay policy was introduced during this investigation.


## Incident replay and offline verification — December 7

Installed 385041c0 rejects the exact incident-1 airborne A because native Ollie
selection 1 clears to -1 between capture and poll (action revision 114 to 115).
The same owner, flight, contact and selection identity remain. Narrow completion
qualification now permits exactly this one-revision transition; other selections,
flips, stance/mode changes, stale input and different flights remain rejected.
Exact saved-edge replay: installed code submits zero requests; corrected code
submits one. This proves admission routing only, not physical plant acceptance.

The quick-landing Manual regression fails against the installed header and passes
against the new header; 15,662 native support-turn checks pass offline. Retained
Luau VM checks pass for input/balance/recovery composition and grind lifetimes.
Actual entry-point testing exposed a new recorder startup regression; event
registration now follows compatible gameplay acquisition. 21,152 presentation/
lifecycle checks pass. Grind stick normalization now matches retained production
deadzone 7849 and asymmetric int16 scaling, with regression coverage.

No Deck input or gameplay testing. Build 801 is not a delivery candidate: it
predates these corrections. Do not claim all owner issues resolved. Incident 2's
pending contact preparation needs the newly exposed native refusal evidence;
flat-ground count loss still lacks score-transition evidence.


## Repair batch — December 7, awaiting CI

Implemented same-flight Manual request handoff when landing precedes first output;
it still requires original deadline/flight and subsequent real support admission.
Added Luau grind dynamics and horizontal meter from original rail samples, including
natural coping entry, with current-owner/freshness checks before one-shot endpoint.
This is new standalone coverage, not proof that it explains every intermittent HUD.

Recovery now requalifies changing observer epochs and clears failure notification
on successful restart. Recording adds native score/line transitions, post-stop evidence
and static contact-preparation refusal reasons. New regression cases are staged for
CI; no autonomous gameplay tests or installation. Historical C++ mode remains OFF.

A changed runtime build is necessary for the native Manual handoff and receipt fields;
the installed DLL cannot exercise these changes. Full integration is the next gate.
Flat-ground count loss remains unresolved: neither retained incident includes score
transitions. Do not claim restored counts or native acceptance without that evidence.


## Owner incidents — December 7 follow-up

Two original automatic wipeout captures preserved locally. Incident 2 records
stop owner episode 14 while the same tick control_state already reports 15;
wipeout recovery cancels at that comparison. Local recovery patch now restarts
neutral qualification on observer epoch changes instead of permanently disarming.
Map/unload/Disable cancellation remains. Patch is not built, installed or tested.

Incident 2: Wallplant 603 remains pending then refused without physical hold;
605 is submitted before wipeout. Refusal reason is absent from this API receipt.
Do not call these successful plants or blame the owner's repeated A input.
Both captures end at automatic stop; they do not capture post-bail recovery.

HUD scope gap: standalone Lua only draws the owned Manual balance model. There
is no grind HUD path. Independent native Manual admission without a held plugin
actuator is excluded by balance_input's holding requirement. These routes need
explicit coverage rather than synthetic HUD persistence. Flat-ground trick-count
loss remains unresolved; these captures do not establish its cause.

L5-to-F8 saved in the observed ReSkate Steam Input profile with original backup;
live activation not verified. No gameplay inputs or native tests were performed.


## Installed for owner testing — December 7, 2026

Candidate 385041c0 passed full-integration build 800 (47751154901).
Installed all 42 exact packaged Luau files on the Deck after stopped-process and
exclusive hardware-lock checks. Installed file hashes and the complete prior-plugin
backup were verified. Compatible AC33 runtime retained and hash-verified; no C++
source changed. Package SHA-256:
eab39af7d63219f9ecf06d2a55d1af13e3bd3549f1c8e1e4a8739c16325cc9fc.

No game launch or gameplay tests performed. Owner must approve the added file-storage
permission on plugin reload. L5 captures incidents when mapped to F8; the plugin
page also provides Save recent diagnostic. Owner acceptance remains pending.


## Follow-up source scrub — December 6

Reviewed original input recognition/claims, contact preparation and hold authority,
repeat admission, animation lifetime, native balance admission/delivery/episodes,
Lua dynamics/endpoints, HUD identity, Casper/Pivot interaction, and stop/recovery.
Existing upstream/fork survey and retained native mechanisms remain authoritative.

Two source-level defects corrected: a completed Wallplant retained its repeat latch
across verified all-wheel riding returns unless an empty contact publication was
seen; and Lua Manual endpoint suppression keyed only on input sequence, allowing
an old closed episode to suppress a later episode sharing that sequence. Reset the
Wallplant latch only after a later valid riding return with no pending plant; bind
Manual closure to both sequence and episode. Same-flight repetition still requires
observed separation. Native geometry, input ownership and bail safeguards stay intact.
HUD diagnostics now include the current native receipt and model/closed episode
identities. Regression cases were added for CI, not executed locally at owner request.

Neither correction is proven to explain the owner's specific failed attempts.
Native Manual admission can exist without an owned balance actuator, whereas the Lua
meter requires a holding receipt; incident capture must distinguish that route
from lease loss, episode change or a stopped plugin. Do not dismiss right-stick input.
Repeated A is excluded from hold-conflict cancellation, but a newer edge before native
preparation executes can replace the original claim; this remains a timing hypothesis,
not a demonstrated reason to change arbitration. No speculative native changes made.

Start full integration, report the build, then stop. No further local tests, Deck
interaction or installation until the owner returns. Owner acceptance remains declined.


## Owner rejection — December 6, 2026

**Wallplants, Manuals/HUD and overall Arcade Controls are rejected by the owner.**
Earlier scripted passes do not override these owner failures. AC33 is installed
on the Deck for evaluation, with all 40 public plugin files and the runtime verified.
Legacy gameplay was initially enabled by the owner; it was subsequently confirmed
OFF while the Lua plugin was active. Later failures must not be dismissed as setup.

Captured owner incidents: a right-stick Manual with a missing HUD (cause unresolved);
one Wallplant with observed native hold/rebound followed by another attempt ending
in wipeout with no second native plant writer recorded (admission cause unresolved);
and wipeout shutting off the entire Lua session (source-confirmed lifecycle behavior).
The owner reports repeated A presses. Do not substitute an unproven input explanation.

A compatible Lua-only diagnostic/recovery patch is prepared locally. It records
original input history, physics/contact/balance snapshots, every considered Wallplant
A edge and request/receipt, HUD draw state and control-stop reasons. F8 (map Deck L5
to F8) or the plugin's Save recent diagnostic button writes a bounded retrospective
file; control-stop also saves automatically. Eight 4 MiB slots retain up to 45 seconds
within a 2048-record cap, with explicit limits. Files remain inside the plugin sandbox.
Neutral, same-owner, grounded post-wipeout reacquisition is tested offline; intentional
Disable/map/unload and foreign-owner changes must not auto-enable controls.

Recorder/recovery, composed native-program and actual entry-point tests passed using
the retained Luau VM before the owner requested no further agent testing. The attempted
installation refused because Skate/launcher were still running; no files changed.
The owner now requests: start the build, report its link and STOP. Do not poll, test,
close the game or install until the owner reports build completion. The patch is not
native-accepted. Wallplant and Manual/HUD causes remain unresolved. Candidate causes
are repeat-plant separation admission and balance receipt/episode loss; these are
hypotheses, not established explanations. Added diagnostics distinguish them.


## Current decision

The AC33 candidate is built, locally packaged and available for limited owner
evaluation. **Full agreed-feature acceptance is not complete.** The owner expects
every agreed feature to work with proof. Do not treat packaging, successful API
submission, a HUD label or a narrowed evidence scope as a waiver of that requirement.
The previous unqualified “ready” statement was too broad.

Runtime source: `6be01f68c5fd8d1529760d332b9d07937a629d95`, branch
`arcade-controls-luau`. Full integration CI **47546142318** is green. Do not poll
that run or rebuild unchanged code. This documentation update is not a new runtime.
Historical C++ gameplay remains OFF. Ground Switch and full transfers remain
independent of this release gate under the owner's explicit scope.

## Evidence and gaps

| Requirement | Evidence actually available | Decision |
| --- | --- | --- |
| Basic controls, Ollie/Flip | Retained native execution; AC33 both post-rotation flights have ascending native Flip-2 and supported return | Preserve accepted scope |
| Wallplant; Casper | AC23 physical hold/pose/rebound or balance/continuation and native banks | Preserve accepted scope |
| Casper Flip; Manual/Pivot | AC26–27 accepted compounds; AC31 focused Manual/Pivot/A regression | Preserve accepted scope |
| Nollie | AC29 original input, native actor17 and bank | Preserve accepted scope; do not infer all optional variants |
| Vert combo repeatability | AC27 two complete vert lines | Demonstrated in those retained trials; not a statistical reliability claim |
| Airborne rotation | AC33 LB 154.696° board / 169.296° hips; RB −157.993° / −160.799°. Both pass the SAME reviewed complete-Ollie 150–210° / ≤30° disagreement rule, with support, native fakie, original steering and selected-camera observations | Scoped native pass; retain original AIR-only verdicts, including LB failure |
| Rotation follow-up score | RB exact new 124-point native active-to-previous bank. LB observed 214 but strict scorer refused one non-atomic array-change read | RB proven; LB bank NOT accepted. No substituted HUD/model score |
| Grind → pop → Flip → landing | AC32 1.526 m traversal / 0.355 s, upward exit, 12 ascending Flip-2 samples, 146 supported landing samples, new 30-point bank and correlated video | Accepted on AC32. AC33 changes shoulder holding only; retain unchanged rail evidence. No new AC33 rail execution or direct grind-to-Manual claim |
| Level Out | AC28 RT / AC29 LT original input, clearance, attributable native submission and supported return | PARTIAL. Intended physical leveling response/final result is not conclusively demonstrated. Remains an agreed-feature acceptance gap |
| Lifecycle / stock restoration | Retained AC28 host/OFF/camera, AC29 OFF map-owner replacement; AC33 clean activation/OFF, normal close and exact restoration | Preserve exact observed scope; active-across-map cancellation is not implied |
| Final package | Matching installer and 40-file public Luau ZIP exist locally and hashes pass | Package exists; does not close the physical Level Out gap |

## Exact local evidence identities

Receipts are retained engineering artifacts, not committed game data. A monitor
with local access should read them; a remote-only monitor must say they are reported
local results and must not claim it independently inspected their bytes.

- AC33 LB receipt SHA-256: `2363a92840a141f926081f411c44c3bfdc0262a666a2c26249ef8b7844623f25`.
- AC33 RB receipt SHA-256: `2fc3405d0e97d76d1537bb805f64d0a1611948a48c69a0f0f253fa7acdd6a560`.
- AC32 grind receipt SHA-256: `ae3693109e81356314244978ac3e7e2dbea1f6f233bfc2a9436bf5cf8864c382`.
- AC31 Manual/Pivot receipt SHA-256: `1b29832427308f4d877545e5e3abc721781a6e8fc943d5c2f1ed589f2ccdfc4a`.
- AC33 closure SHA-256: `2a3199c7e9c996ea0bea9e8e131bf4546200e05edce2240116240b4fc83a68ac`.
- DLL: `f1c0bb92837f0ffb115a119868eabf45bfccba687c884ab52415fd522ecc3683`.
- Installer: `e90dd4528493d77f07c290c66396add6a6e66e01037413deaf382cf1cd0b4d79`.
- Packaged public ZIP: `5650d7de4cf74d8baee9c62602869d3a75fcdb302a3cfc62461328e4d5197f27`.

Artifact directory names: `Arcade-Controls-AC33-owner-playtest`,
`AC33-6be01f68-observed`, `AC32-ca6c3be9-observed` under the existing
`artifacts/arcade-controls-integration` root. The owner package has `START-HERE.md`,
`owner-provenance.json` and `engineering/rotation-acceptance.json`.
Its ZIP differs from the native-tested public ZIP only in README documentation;
the other 39 files are identical. The matching installer is unchanged.
All **263 rollback sets** are preserved. Hardware authority was revoked and the
baseline restored; the candidate is **not currently installed for owner play**.

## Next useful work and monitoring rules

1. Preserve accepted receipts. First address Level Out's missing physical-response
   proof using the existing source and observer contracts. Define the intended
   native response and independent positive/negative observations before a bounded
   trial; do not invent or relax thresholds after seeing a result. Reuse the green
   candidate unless a demonstrated code defect requires a change.
2. Distinguish feature acceptance from incidental instrumentation failures. Keep
   LB scoring unverified unless independently resolved; do not conceal its refusal.
3. Acquire a fresh exclusive hardware lease and fresh identities before any future
   trial. The completed AC33 lease cannot be reused. No autonomous retries.
4. Report separately: published source, local native receipts, package availability,
   installed hardware state, and outstanding functional proof. An unchanged branch
   head alone does not establish that no testing occurred.
5. No model-mediated polling, redundant compilation, history reconstruction or
   repeated unaffected tests. Use deterministic bounded scripts for long operations.
6. Do not resume Switch or transfer work to satisfy this Core release gate. Do not
   call all agreed features complete until the physical proof gap is resolved.

See [STATUS.md](STATUS.md) for the preserved historical record. This handoff
supersedes older unqualified readiness statements and stale pending-test lists.
