# Arcade Controls integration status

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


## Owner rejection remains open — December 7 investigation

All four reports remain release blockers: intermittent Manual balance meters,
combo/count resets mid-chain, Wallplant failure/bail, and missing grind meters
during natural vert-coping entry. None is accepted or resolved by the Manual
admission finding. Post-bail Arcade-mode continuity also remains unaccepted.

The installed standalone program does not route through legacy ComboSession;
its Casper credits are local bookkeeping, not a completed score-HUD integration.
Installed 385041c0 has no standalone grind meter route. Neither finding explains
all reported intermittent behavior without identifying the actual native and
rendered timeline. Keep historical C++ mode disabled.

Current diagnostic-only work preserves decision/score/HUD records before routine
physics snapshots under file byte pressure, reports losses by kind and ring
overwrites, and records distinct meter submission rejection reasons. Existing
captures lost 1,276/1,269 records to byte pressure. A regression reproduces loss
of an early refusal/score event in old code and passes with the retention change.
Composed Luau tests pass in the retained VM. These changes are uncommitted and
not installed; no gameplay fix or native acceptance is claimed.

Native recognition producer, local-owner binding, termination timing, and the
Wallplant hold/refusal preceding the observed bail remain unproven. Public trick
events are HUD-derived, not direct recognition callbacks. Preserve separate
evidence for each failure; do not replace the architecture with those events or
a new parallel gameplay state machine.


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


## Owner-playtest candidate — AC33, 2026-12-05

**Packaged for limited owner evaluation; full agreed-feature acceptance remains open.**
See [the monitor handoff](MONITOR_HANDOFF.md) for current proof, gaps and next work.
The owner requires working features with evidence; the unqualified readiness claim
was too broad. Level Out physical-response acceptance is still incomplete.

Runtime source `6be01f68c5fd8d1529760d332b9d07937a629d95`
uses green full-integration CI **47546142318**; no unchanged rebuild was run.
Standalone Luau remains the gameplay owner; historical C++ gameplay stays OFF.
Local delivery: `Arcade-Controls-AC33-owner-playtest/START-HERE.md` in the engineering artifacts.

Both native shoulder directions pass the same reviewed complete-Ollie rule:
LB **154.696° board / 169.296° hips**, RB **−157.993° / −160.799°**.
Both have complete original controller capture, supported same-owner returns,
native fakie, post-turn steering and selected-camera evidence, then ascending
Flip-2 and supported continuation. RB independently banks **124 native points**.
LB's observed 214-point bank is **not accepted** because one non-atomic score-array
read changed; that strict verifier failure remains in evidence. Original AIR-only
verdicts also remain intact; they are not substituted for the shared interval.

AC32 grind correction is accepted for native traversal (**1.526 m / 0.355 s**),
pop → ascending Flip → supported landing and a new **30-point native bank**, with
correlated video. AC33 changes only shoulder holding; this unchanged rail scope
is retained, without claiming a new AC33 rail execution or grind-to-Manual.
Preserve AC23–AC29 Wallplant, Casper, Casper Flip, Manual/Pivot, Nollie, two complete
vert lines, Level Out and lifecycle scopes, plus AC31's focused Manual/Pivot/A
regression. No unaffected acceptance sweep was repeated.

AC33 activation/OFF, normal close, exact baseline restoration and preservation of
all **263 rollback sets** passed. Hardware authority is revoked. Closure SHA-256:
`2a3199c7e9c996ea0bea9e8e131bf4546200e05edce2240116240b4fc83a68ac`.
The delivered ZIP changes only README readiness/limits; all other 39 files match
the native-tested public package. Runtime DLL SHA-256:
`f1c0bb92837f0ffb115a119868eabf45bfccba687c884ab52415fd522ecc3683`.

Ground Switch and full transfers are independent of this release gate. Level Out
evidence proves attributable submission and supported return, not horizontal final
board pose or exposed final actuator completion. Optional catalog variants remain
unverified. Earlier status entries below retain their historical scope.


## Current regression — AC31, 2026-12-05

**Not owner-ready; AC31 closed and exactly restored.** Exact source
`ee056f94bcefbcf7b75a4e65ec36f568818e30c4` passed
[development CI 47516691866, run 797](https://github.com/notPho-Real/ReSkate/actions/runs/47516691866).
Provenance is **development / diagnostic-only**, not full integration.
Standalone Luau is active; historical C++ gameplay remains OFF. Accepted
AC23–AC29 evidence retains its recorded scope.

DLL SHA-256 `53d04142ce4f7cb738a4a7347aed7554f187ba166d1575a32d4084029d2c9b78`
(50,419,200 bytes); installer
`9e1fa79de17e24225b8278805434abb179c338a7e1ff05cf58747587e8fbbd86`.
Public package `277f3b9654eaa7496a6c0c4ea6f1828b7bd0706ae8463dfa8600ffe9f449dc66`;
observer package `5866fc776f227a14bac1a12da091d3a2bd0a72d7a3e08681aefef58860e612b7`.
Both contain 40 files; stripping the retained observer additions reproduces
all new public-package bytes exactly.

* **Shoulder output recovers; combined rotation acceptance remains open.** LB
  maps **96/100** held packets, versus zero in AC30, with mode confirmation
  after **16 ms**. Its original AIR-only measurement, **149.46° board /
  180.62° hips**, fails; the reviewed shared complete-Ollie interval passes
  at **151.063° / 169.846°**, with **18.784°** disagreement. RB maps **99/99**
  held packets. Its original AIR-only interval passes at **−156.110° /
  −151.150°**, but the same complete-Ollie rule fails at **−152.574° /
  −143.494°**: hips are **6.506°** short. Both intervals remain in evidence;
  these separate passes do not establish combined rotation acceptance.
  Native hips counterrotate **7.656°** before RB, explaining the interval
  difference. AC30's zero-mapped negative also fails the shared rule
  (**−0.043° / −7.192°**). Steering and selected-camera gates pass within
  their observed scope; fakie observations remain separate.
* **RB banking is independently observed.** A new authoritative **124-point
  native bank (102 + 22)** excludes the prior 218-point baseline. Controller
  capture is complete, **10,598/10,598**. This does not satisfy the failed
  complete-Ollie rotation gate. A bounded 450 ms hold is being prepared for
  a later trial with unchanged physical bounds; it has not been executed.
* **Later Flip, landing and bank remain independently observed.** Seven
  ascending native Flip-2 samples reach **+4.419 m/s**, followed by supported
  landing and **124 new native bank points**. Controller capture is complete,
  **10,597/10,597**. These results do not satisfy the failed rotation gate.
* **Grind traversal passes a partial gate; pop still fails.** There are **19**
  native 401/403 rows over **0.734 s**, with **3.217 m** of traversal and a
  partial **39-point native bank**; capture is complete, **10,599/10,599**.
  Reviewed video frames show the 50-50 grind, traversal, leaving the rail and
  39-point bank; they do not show a Flip.
  The previous shutdown of the entire plugin is fixed. Actual pop is refused with
  mode-changed status **64**: original state 401/mode 2 versus current
  state 401/mode 0, at **11 ms** age. No grind-pop-Flip acceptance is claimed.
* **Owned rail cleanup completed.** Native undo removed the exact generation 5,
  revision 7 fixture to revision 9; it is absent and the editor is closed.
* **Manual compound passes its scoped native gate.** Physical Manual lasts
  **3.255016 s** before RT, with **103 qualified samples** and one unavailable
  read bracketed by **66.933 ms**. Physical Pivot measures **187.856° board /
  167.330° hips**, with **20.526°** disagreement; the turn completes while
  support and balance remain held in the same episode. Successor Manual has
  **100 qualified samples** and two uncertain reads bracketed by **39.615 /
  67.206 ms**, with no observed both-truck putdown. These observation gaps
  remain below the existing **150 ms** bound; they are not omitted from review.
  Eleven ascending native Flip-2 samples reach **+4.124 m/s**, followed by
  **183 stable four-wheel return samples**. A new authoritative **218-point
  native bank (117 + 101)** excludes the prior 39-point baseline and persists
  for **49 stable observations**, with zero score-read errors. Controller
  capture is complete, **10,598/10,598**.

LB receipt: `d4f6aa8d8bbb6317ed3a17b7d9d8a207e775f8b2c0eb70718444d3ddee22cab9`.
RB receipt: `94ad9f54558faf3ffd4abeea920e0e1fed2af1e775b7a921ebba0ce518f89312`.
Grind receipt: `bcc72fbde84004fa4bf9a0151092bd507a2178721c4ff98ef478d023cd31f3dc`.
Cleanup receipt: `e4b3fb74e5390ec4890572791eba0a52634953739860d0df0e965f59adbf7174`.
Manual compound receipt: `1b29832427308f4d877545e5e3abc721781a6e8fc943d5c2f1ed589f2ccdfc4a`.

The subsequent rail-pop correction is integrated as `46d65bff`. It preserves
original input timestamps and passes **103,011 development checks** under
sanitizers, **102,159 release checks**, and the actual Luau tests. Native
validation remains pending; the AC31 results above belong to `ee056f94`.

AC31 closed normally and restored source `7c2cd257` / DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.
All **260 rollback sets** remain preserved, including all prior 259 unchanged.
Closure receipt: `ed45e6d5abea70034e59db8ba66dd96981f6dea572e97dcde4bebdc7e5cd5c97`.

## Integrated runtime — bounded publication continuity

Source through `9a709fdc` includes four P0
corrections for unavailable live-action publications:

* Already admitted shoulder holds retain fresh original ownership without
  admitting a new edge or emitting replacement stick output from a missing
  live action.
* Selected rail pressure retains its original owner across a publication gap;
  replacement pressure still requires a correlated live action.
* An already accepted balance-input pair retains its existing reservation.
  Missing publications neither recognize a new pair nor renew the native
  hold leases; the original 100 ms expiry remains enforced.
* An owned Casper phase retains fresh original Manual support and its controlled
  animation frame across duplicate client polls. Such polls do not advance
  animation, claim input or renew drag; stale evidence, owner changes, invalid
  support and cancellation still release the phase.

The combined production control program passes **98,235 checks** under both
strict compilation and AddressSanitizer/UndefinedBehaviorSanitizer. Actual Luau
composition tests pass, including Manual/Casper/Flip/Manual at 30/60/120 Hz;
**18,671** presentation and **20,724** package/lifecycle checks also pass.
Full integration CI passed for `5d4041d8`; changed-candidate native verification
is in progress below. No AC26 result is attributed to these new source changes. Historical C++
gameplay remains OFF, and physical admission thresholds are unchanged.

## Pre-AC31 source checkpoint

The subsequent native outcomes are recorded in the AC31 section above.

Source through `37410597` fixes two demonstrated input-lifecycle defects:

* The pending shoulder path accepts only the authenticated released Ollie/Nollie
  it already owns while that native gesture finishes. An exact delayed original
  callback cannot cancel the edge merely because its publication clock predates
  the input. The original 150 ms bound, native permissions and current-frame
  output requirements remain unchanged; the right-stick gesture is untouched.
* Luau advances past an unowned A edge with unavailable original context without
  selecting a trick or shutting down the whole program. Owned setup failures,
  lost history and actual controller/rider revocation still fail closed.

The composed C++ suite passes **100,605 release / 101,226 dev checks** under
AddressSanitizer/UndefinedBehaviorSanitizer and warnings as errors, including
both shoulders and Ollie/Nollie at 30/60/120 Hz. The complete existing Luau
composition suite passes, including the retained completed-Ollie-to-rail-input
sequence. Both new regression cases fail against their preceding implementation.
At this checkpoint, these fixes had **not** received native acceptance. The
planned development build also added bounded rejected rail-pop context to
distinguish admission failure from observer publication without changing native
eligibility.

## Previous regression — AC30, 2026-12-05

**Not owner-ready; AC30 closed and exactly restored.** Exact source
`c3a91cf2ed103e5451d9397aa4f6b4ad302fd3f1` passed
[full integration CI 47509771735](https://github.com/notPho-Real/ReSkate/actions/runs/47509771735).
The installed and mapped DLL is
`e6d8b0abcdff66df8ed5d6258fb6fe169352af93540f3ffa7c6c01f7720855d9`
(50,417,152 bytes). The experimental installer SHA-256 is
`6bdb9e5cbcdbeff0f896ada827ff942f83bda53015742d23e8bd90058af84777`.
The unchanged standalone observer package `801fb8ea1c48770d16d313798ac79cca06428af0c5697adda213723965a0259d`
is loaded; historical C++ gameplay remains OFF.

* **Ordinary LB rotation still fails on this exact candidate.** The original
  edge retains the same mode-change refusal (64); all **100 held packets**
  return zero LX. Physical board rotation is **−1.648°**, hips **+3.580°**.
  The physical review retains **44 valid AIR samples**, with no gap above the
  unchanged 150 ms limit. Source-causal investigation remains separate;
  the integrated correction is not native-accepted by this result.
* **Later Flip, landing and bank pass independently.** There are **10 ascending
  native Flip-2 samples**, reaching **+4.143 m/s**, followed by a four-wheel
  native riding return at **4.896 s** and **151 supported rows** through
  **20.891 s** with the same owner. A new **114-point native bank (2 + 112)**
  transfers from active to previous line and persists in **38 stable
  observations** before OFF; the previous zero-point line is excluded.
  These facts do not satisfy the failed half-turn gate.
* Controller capture is **10,597/10,597**, zero drops, complete ordinals and no
  runner or score-read errors. All **317 selected-camera observations** are
  valid, but they precede menu cleanup and do not establish native camera
  writer restoration. No new OFF-camera acceptance is claimed; accepted
  AC28/AC29 restoration evidence retains its separate scope.

Native receipt SHA-256:
`230f26af57155898ea524d86cd3e31373ce241b85fd02d80bd8aed36ae22ac11`.
* **Actual grind traversal passes only a partial gate.** The independent trace
  has 13 native 401 and four 403 samples over 0.602 seconds, with 2.608 metres
  of board travel along the rail and stable physical contact/pose snapshots.
  Sampled video shows the two-truck grind and subsequent supported rollout.
  The native line banks **37 new points**, excluding the prior 114-point line,
  and persists for 48 observations. Controller capture is **10,598/10,598**,
  zero drops.
* **Grind-to-pop-to-Flip fails.** The second A edge reaches the native controller,
  but Luau stops the entire program because its original input context is
  unavailable. The physical owner stays unchanged. After two masked packets,
  the remaining 61 A packets pass through as stock input. No positive upward
  pop-out or native Flip-2 follows. The narrow plugin correction must refuse
  an unusable unowned edge without treating it as global ownership loss.
  Native pop admission remains a separate acceptance gate.
* **Observation limits remain explicit.** The background grind sampler first
  reports rail 101 ms after the controller gate. The gate itself already retains
  a full independent physical snapshot before A, including stable board/hips
  poses and native truck contacts. The original verifier omitted that witness;
  a focused offline correction recognizes it without moving timestamps or
  changing physical thresholds. Nine missing/unstable/foreign-contact negatives
  still reject; AC30 now reaches and still fails the actual positive-Y pop gate.
  The exact original A correlation mismatch was not exported, and sampled native
  shape identity has not been attributed to the owned fixture.

Grind receipt SHA-256:
`96c9d83fb6c3d3d139e1b13a86ade8ac714524bb43e982c23f4e0203615aa6a4`.

The exact test rail was removed through native editor undo (generation 5,
revision 7 to 9, absent, editor closed). Normal shutdown and restoration returned
source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.
Current file identities, sizes, preferences, score pack and plugin metadata
match the pre-session snapshot. All **258 rollback sets**, including every
prior set, are intact; the experimental plugin is absent and game/launcher
processes are stopped.

| Closure evidence | SHA-256 |
| --- | --- |
| Immutable session closure | `abe099286d22587a8a72d0de499c8f9edb36daae850eafa668a1bd2340b4dc2e` |
| Owned rail removed | `0dad4c8f8533bd5db1ae9ab7443fd7ebccaf7cac3a712617ce18352235a10af3` |
| Normal close | `3878d11e4e500e7c661b8890f77ce3c55251551f0d23ea1fd8c53d6a354a78ca` |
| Exact restoration | `946a73569a6d3bc3c0c7289ff2bc3ee28ca87c179e13a69fcd4040a8b7a87e3d` |
| Final preservation | `32aa20b376befa9414ba7940a0121d4952eee70ee985135586fa043b91435123` |

Next: correct the own-Ollie shoulder conflict and ordered-input shutdown,
then validate rotation and grind continuation on one changed development
candidate. Accepted AC23–AC29 mechanics retain their recorded scope.

## Previous regression — AC29, 2026-12-05

**Not owner-ready; AC29 closed and exactly restored.** The development diagnostic
from `704c8601`, DLL
`fa8ab9363c874d8cd08b60b6da6bc6efd69238ca9106c20030666665923ec7ca`,
was installed and its mapped image verified for this session. The unchanged
standalone Luau observer package `801fb8ea1c48770d16d313798ac79cca06428af0c5697adda213723965a0259d`
loaded successfully. Historical C++ gameplay remains OFF.

* **Airborne rotation failure reproduced with a causal witness.** The fresh
  original LB edge was at native time 2,878,336,351 ms. The same locked read
  retained a valid 13 ms-old native frame: action 200, mode 0, no contact,
  known jump and airborne episode. The live read still had action 200, but
  mode 2. The only failed correlation predicate was **mode_changed (64)**.
  Owner, state, contact, stance, freshness and timestamp predicates passed.
* All **100 packets over 400 ms** retained zero returned LX. Physical board
  rotation was **−1.65°**, hips **+3.60°**, and fakie stayed false. Later valid
  publications did not recover the rejected original edge.
* Capture was **10,600/10,600**, zero drops, with no runner errors. The reset
  authenticated Mega Park, stationary native riding and matching 30 Hz physics
  and cached clocks.
* A later ascending native Kickflip and supported landing were observed.
  This trial does not add bank acceptance: two non-atomic score-array reads
  changed during sampling. That observation limitation does not establish a
  gameplay banking defect; the accepted AC27 transactions retain their scope.
* The narrow original-edge admission correction is now source-integrated.
  It preserves strict general action correlation and immutable input history,
  proves actor/conflict ownership at the physical edge, and emits no steering
  until a current native frame confirms the same jump within the original
  150 ms deadline. Release, ownership/conflict loss and contradictory native
  observations cancel the pending claim. Production tests pass **98,901**
  release and **99,522** development checks; actual observer tests pass **194**
  in both configurations, under warnings-as-errors and ASan/UBSan. These include
  the retained AC29 publication sequence and both shoulders at 30/60/120 Hz.
  The correction is not installed or native-accepted yet. It is committed as
  `c3a91cf2ed103e5451d9397aa4f6b4ad302fd3f1`;
  [full integration CI 47509771735](https://github.com/notPho-Real/ReSkate/actions/runs/47509771735)
  was pending at AC29 closure and has since passed for AC30 above. No new DLL
  was installed during AC29.
* **LT Level Out:** original LT reached native action 201 and was exclusively
  claimed for its flight. All **72 clearance probes** passed before native motion
  submission. The physical trace contains **46 AIR samples**, peak height
  **6.115 m**, then a four-wheel return at **5.116 s** and **192 consecutive**
  native riding rows. Capture completed **11,198/11,198**, zero drops.
  This establishes input admission and supported return, not a horizontal-level
  pose or an exposed final native actuator acknowledgement. A later offboard
  state begins **6.146 s after supported return**; the whole coast is not accepted.
* **Explicit LT-tap Nollie:** LT alone remained grounded across **22 physical
  samples**. Subsequent A charge/release executed native Nollie **16**, then X
  executed native Nollie Kickflip **17** while rising at **4.100 m/s**. The same
  owner returned to supported riding at **2.689 s** and remained there for all
  **184 subsequent samples**. The authoritative native score banked a new
  **15 points** before OFF; the previous 118-point bank was excluded. Original
  controller capture completed **10,598/10,598**, zero drops. No synthetic trick
  request substituted for the physical LT/A/X sequence.

**Map reload and stock restoration passed with separately retained setup corrections.**
Native load 3 activated the same approved map in **7.05 seconds**. Stock Y mounted
the skater after the normal offboard spawn; the test teleport also required a
normal remount. The final continuation completed **2,651/2,651 controller
records**, zero new drops, with **1,480** qualified second-edge packets matching
all seven original input fields. LT was present in **88/88** first-edge and
**87/87** second-edge packets on the same controller. All **90** camera
observations contained no plugin writer. Controls stayed OFF.

The first load attempt typed a malformed path because the runner omitted slash
and underscore key names; explicit key names corrected it. Subsequent setup
failures demanded mounted state 100 while stock gameplay was correctly on foot
in state 504. The completed continuation used the existing stock mount and
unchanged physical thresholds. No map was reloaded again to fix that setup.
These were runner defects, not demonstrated plugin gameplay defects. This
establishes OFF map/owner replacement and stock restoration, not an active
program surviving across a map load; cancellation remains separately covered.

| Native receipt | SHA-256 |
| --- | --- |
| Rejected malformed load attempt | `fe770f00b0007713ffefc4bafeaa80203c12c5658c6ced96300480e5e1ef1535` |
| Actual load 3; stock offboard arrival | `81fd95ddc98bc1e6a9e54e5565d6b56d5f221772c384a538c514b95b3b8d6683` |
| Stock mount; teleport offboard arrival | `7046afbf3e024f0bbf96d6e5fdd2babc1a688ba39795e19503f8248018ea2bd2` |
| Final mount, complete capture and stock/camera pass | `bd768d9448177bfbf9bdfd9fafeddb141de2483db6397d7b379ffdc37fca7c51` |

LT Level Out receipt SHA-256:
`49eb6f331dc14f2a31d061bff8a128bee5e88082c8ff38c4bc8201435faf67c7`.
Nollie receipt SHA-256:
`649d6d168be24f46b0e31f4596fa1cdad6880b3b402653f6312190cfc29f8df1`.
These native results belong to the installed `704c8601` diagnostic DLL above,
not to the newly integrated shoulder correction.

Diagnostic receipt SHA-256:
`4585b3586fe43fa8493d11585bca3651d6507fd7a772b8456768953e2516f6a6`.
The exact `704c8601` development CI/artifact identities are retained below.

**No actual grind trial occurred.** The owned rail reached its authenticated
asset, transform, generation/revision and stationary reset. The development-only
geometry diagnostic armed, but its sampling gate still requires historical C++
Arcade mode to be enabled. With that mode correctly OFF, it timed out with zero
samples. This is an observer limitation, not a demonstrated rail geometry or
playability defect. The 129-ray diagnostic remains unverified; it is not a
substitute for actual native rail contact, traversal, pop, Flip, landing and bank
acceptance. Historical C++ mode was not enabled to bypass the gate.

**AC29 closed normally and was exactly restored.** The owned rail was removed
before closure (generation 8, revision 10 to 12, then absent). Original source
`7c2cd2576b468baa6110f87058108fcf71fe6a6a` and DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`
were restored, along with exact current files, preferences and plugin metadata;
the score pack is unchanged and the test plugin is absent. All **257 rollback
sets**, including every prior set, remain intact. Game and launcher processes
are stopped and AC29 transport authority is revoked. The `c3a91cf2` correction
was not installed or native-accepted during AC29; its AC30 result is recorded above.

| Closure evidence | SHA-256 |
| --- | --- |
| Owned rail cleanup | `460c31b95f3bab58d693158ea3dd1da17fe0f20f4f4487a1f9b183a0eca62b49` |
| Exact restoration | `7bff66a0eaaa9f9cea2b6153e0d4589e6a5eeef6612a5ec09ee9b8468baef9de` |
| Final preservation | `91e6596060a942bc13630fab0c4965ad42ee5269150b69ac2f0a118d1cddc853` |
| Closed session | `876a75f92c0ceab1c8539a87c49876ac6bf610228eba89b0954e10b7842c8ee5` |

## Previous regression — AC28, 2026-12-05

**Proof of concept remains blocked; not owner-ready.** AC28 uses unchanged
runtime source `5d4041d80c92c0695ba9840a77fd51c51c56ada7` and DLL SHA-256
`e1b738143b58a79327b4d22e087e9067a8e9ab80f79d4ecb7e1553a7a0e7c7f6`.
[Full integration CI 47475333400 passed](https://github.com/notPho-Real/ReSkate/actions/runs/47475333400).
The private observer package is
`801fb8ea1c48770d16d313798ac79cca06428af0c5697adda213723965a0259d`.
Native plugin activation completed cleanly; historical C++ gameplay remains OFF.

* **Ordinary 180 failed:** the original early-AIR LB edge had no valid native
  action frame. Later current/captured AIR frames became valid, but the original
  edge remained invalid. All 100 held packets over 400 ms returned neutral LX.
  Physical rotation was **−1.65° board / +3.58° hips**, with fakie still false.
  Complete capture **10,598/10,598** and no runner errors establish the observed
  failure; a longer hold did not recover the original edge. The cause of the
  invalid original action frame is not yet established.
* A later ascending native Kickflip and new **114-point native bank** passed
  independently. They do not satisfy the failed half-turn acceptance gate.
* **RT Level Out: attributable submission and supported return observed.** The
  original RT edge produced claim 17 for owner 6 / flight 3, with **72/72 clear
  probes** and native submission within its deadline. The first four-wheel native
  riding return was at **5.159 seconds**, followed by **190 same-owner supported
  rows** through 11.202 seconds. Capture completed **11,197/11,197**. This supports
  the immediate return only: a later offboard state at 11.340 seconds makes the
  whole coast unclean. Across all 33 same-owner AIR rows, board pitch changed
  continuously from **87.10° to 70.51°**, then **70.12°** at supported return.
  The preserved controller hands subsequent alignment to native AIR.
* **LT parity was withheld by the physical approach gate; no LT edge was sent.**
  The approach was slower than RT (**5.59 versus 7.03 m/s**), with a lower measured
  peak (**3.967 versus 6.176**). Capture completed **11,198/11,198**, and the trial
  ended OFF. This is a test prerequisite failure, not evidence of a plugin LT
  failure; a fresh clean OFF observation is required before the next reset.
* **Natural no-trigger vert return observed:** the first withheld-LT trial
  nevertheless contains 18 physical native AIR samples, ascent and descent,
  then supported riding. Native riding observations continue for 13.661 seconds
  after the last AIR publication, without a bail state. Original LT and RT remain
  zero throughout the complete capture. This is narrow natural-return evidence,
  not LT Level Out acceptance or a new scoring result.
* A longer LT approach did not resolve the apex prerequisite. Retained input
  proves the runner released forward before its conditional approach wait, so
  the extra runway added coasting. A separate attempt stopped before input
  because its target check still used the old reset position. Both are retained
  as test setup defects; production timing and physical gates are unchanged.
* **User OFF and camera ownership restoration passed retained replay.** All
  **5,960 unblocked** original/returned controller pairs match across seven
  gameplay fields. The initial verifier incorrectly included menu-blocked
  packets; all **760 blocked** pairs satisfy upstream neutralization and packet
  marking instead. Input capture is **10,598/10,598**; camera capture is **89/89**
  with owned writes followed by restoration and no resumed writes.
* **Host unload/reload occurred:** the off command was acknowledged, the on
  command requested source rechecking, and a fresh native host loaded the plugin
  at 01:34:30.519. The initial observer checked before this asynchronous step.
  Post-load capture is **2,651/2,651**, with all **2,428 unblocked** pairs matching.
  Its first LT press reached kernel/SDL but was absent from original native
  input; other fingerprint inputs arrived. This remains an unresolved delivery
  limitation before SDK output, not evidence of Arcade output leakage.
* **Post-load stock/camera passed a bounded same-controller diagnostic:** all
  **2,432 unblocked** pairs match and **68 blocked** pairs satisfy neutralization.
  The first LT edge was absent in 88 positive-stick packets; the second fresh
  edge was present in all **87**, with complete RT/A/X inputs. Capture is
  **2,651/2,651**, zero drops. OFF-camera capture is **90/90**, with no plugin
  writes or unexpected reacquisition. This establishes the tested restoration
  behavior without claiming the first-edge translation mechanism is resolved.
* Steam's idle screen initially withheld that diagnostic before any input.
  Read-only inventory authenticated the unchanged game; one guarded Escape
  restored game focus. The accepted transaction followed that measured recovery.
* **AC28 closed normally and was exactly restored.** Original source
  `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
  `02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`,
  current files, preferences and plugin metadata match the preserved baseline.
  All **256 rollback sets** remain intact. No owned rail was created, and AC28
  authority is revoked. Closure receipt SHA-256:
  `e0bcac22fbe5ae6781b8f5866183324b6142b1eece3fa9aadfc705705e82d17c`.
  Prior accepted results retain their original scope.

Development diagnostic source
`704c8601a3d08e551aa47f87d572db8fe7b2cb17` passed
[CI 47503643958](https://github.com/notPho-Real/ReSkate/actions/runs/47503643958).
Its seven development gates passed; this was **not full integration**. Runtime
artifact **15926576330**, Deck artifact **15927030392**, DLL SHA-256
`fa8ab9363c874d8cd08b60b6da6bc6efd69238ca9106c20030666665923ec7ca`
(50,414,080 bytes), installer SHA-256
`c4df517ac5e17e88686d0120402c58210080f563e17c32b60703cb1fa6b71083`.
Downloaded archive digests, source fingerprint and embedded installer DLL match.
AC28 used the 5d DLL and is closed. The diagnostic is now installed and observed
in AC29 above; its causal correction remains unimplemented in the installed DLL.

The diagnostic preserves the same locked live sample and correlation mismatch
for a rejected original shoulder edge without changing admission, timestamps or
output. Focused dev/release program and observer tests passed with sanitizers.
The causal rotation defect remains unresolved; this build does not fix it.

Additional AC28 receipt SHA-256 values:

* User-OFF capture:
  `6b72698e3dfcd7b59343fd3c91f99adb36e788b264d1a594b06d8acde6b4ac96`.
* Observed host reload and post-load capture:
  `265f527810684f7e2f9613f049bc65aea8a7fd5a60808e669d47772c0f26f882`.
* No-input focus refusal:
  `72a82b05f0b326d76e0af09a0a59f77ad170109a87cdd693f05b1f02dc42197e`.
* Accepted post-load stock/camera:
  `3d212d2ffd3287602847092a4e422a936dda20939117fdb15f828078e02b0b75`.

Ordinary-rotation receipt SHA-256:
`39ae0fb9c03d99affe4b575a64ce6b66d943443e0ae8ac72e01a278ededf9282`.

## Previous regression — AC27, updated 2026-12-05

**Not owner-ready; AC27 closed and exactly restored.** Runtime source
`5d4041d80c92c0695ba9840a77fd51c51c56ada7`;
[full integration CI 47475333400 passed](https://github.com/notPho-Real/ReSkate/actions/runs/47475333400).
Runtime artifact **15915686500**, Deck artifact **15915463358**.
DLL SHA-256 `e1b738143b58a79327b4d22e087e9067a8e9ab80f79d4ecb7e1553a7a0e7c7f6`
(50,412,032 bytes); embedded and recomputed source fingerprint
`164505f1031cb4bc25fa1c60d07ea65df3bda7334390fc268337c3ae3cd65298`.
Experimental installer SHA-256
`1a24873ed8c6bd5ed11114ebd16b84555fcc95d19f847547f5420bc2620fffca`.
Public standalone plugin ZIP SHA-256
`f39ea770d3280ff6d1ecbeb4ec16dddc9f7cff6af3e0d141cb27e6753c217bf1`
(98,561 bytes). Native testing uses an insertion-only private observer package
`bf506383eb9a0cb3e4365287d3eecee4c1289bb4e3c0cf798f690101543278d2`;
stripping the five observation insertions reproduces the public package.

* **First complete vert line passed:** genuine vert takeoff, original RT,
  independently measured physical board/hips Revert **168.47° / 157.09°**,
  uninterrupted one-truck successor admission (29 qualified samples), then
  **3.391 seconds / 123 qualified samples** of physical Manual with no
  uncertain support samples. Ollie and ascending native Kickflip reached
  **+2.112 m/s**; 133 supported landing samples followed. A new authoritative
  **403-point bank (2 + 176 + 225)** was observed 36 times before OFF.
* Controller capture **11,195/11,195**, zero drops/overflow and complete ordinals.
  Original physical-Revert and seamless-handoff predicates independently replay
  exactly. No log-rate warning or pre-OFF control cancellation occurred.
* The private observer now bounds PROGRAM logging and resets its counter per
  activation. This resolves the observed AC26 feedback gap without changing
  gameplay timing or relaxing freshness/physical thresholds.

* **Second complete vert line accepted:** unchanged runtime, bounded private
  admission observer. Physical Revert **167.42° board / 153.93° hips**, 26
  uninterrupted successor-support samples, then **3.405 seconds** of Manual.
  Of 96 samples, 93 were qualified and three reported a pose changing during
  the read; all three retained stable rear-truck contact. Maximum gap between
  qualified samples was **91.85 ms**, below the unchanged 150 ms limit.
  Ascending native Kickflip appeared in nine samples (**+4.522 m/s** maximum);
  117 supported four-wheel landing samples followed. A new **510-point native
  line (112 + 173 + 225)** transferred from active to previous line and persisted
  in 33 observations before OFF. All **11,197** controller records were retained.
* **Focused rotation output verified:** all 72 original LB-held packets returned
  the intended native steering, beginning at the first edge. The new observer
  proves valid matching original/current AIR ownership. Independent physical
  measurements reached **137.31° board / 167.32° hips**, followed by supported
  fakie landing. This establishes actuation, not the full-180 acceptance gate.
  It does not explain the earlier neutral-output trial or establish that an
  observation-only change corrected gameplay.
* **Lifecycle runner correction:** the earlier 20-second mask-127 capture was
  rejected before capture admission. Standalone controller-only capture uses
  mask 96; corrected workers are prepared, not native-accepted. Camera ownership
  and restoration passed 90/90 observations independently. Stock input parity
  and host unload/reload remain pending.
* The additional observer changes only bounded logs in one module; stripping
  them restores the original observer byte-for-byte. Normal Plugin Manager
  approval produced a fresh native host-load acknowledgement. Immediate console
  re-enable after changing files could approve a cached fingerprint; this is a
  test-deployment limitation, not evidence of a gameplay defect. Steam idle focus
  and a missing private runner helper were corrected without runtime changes.

* **Casper Flip accepted:** exact original X/Y entry and X/X exit; **5.167
  seconds / 162 physical balance samples**, ten fresh renderer frames through
  the complete 0.6-second flip, successor Manual, ascending native Kickflip,
  supported landing and a new **60-point native bank (40 + 20)**. All **10,598**
  controller records retained. Sampled native video shows held Casper, body
  lift and board flip, return to Manual with stable HUD, and airborne follow-up.
  Initial entry animation is covered by retained AC23 evidence; custom model
  points are excluded from native scoring.
* **Natural vert return evidenced:** genuine AIR followed by **6.397 seconds**
  of supported riding (174 qualified four-wheel samples). A later wipeout
  occurred 1.31 seconds after the recipe ended, after coasting far beyond the
  landing area; its cause is unproven and the entire passive tail is not
  accepted as clean. Capture **11,199/11,199**; no LT/RT input.
* **Earlier airborne rotation failed:** original LB was held in authenticated AIR, but
  the returned stick remained neutral throughout. Full sampled yaw confirms
  no hidden half/full turn: maximum excursion **4.28° board / 18.80° hips**,
  with unchanged fakie state. Camera observations (329), ascending Kickflip and
  a new **114-point native bank** passed independently; post-180 interpretation
  remains unverified. Capture **10,598/10,598**, clean focus-triggered OFF.
* **LT Level Out executed once:** original LT, matching native AIR owner/frame,
  qualified claim, complete clearance query and SDK motion submission within
  the original deadline. Physical velocity and board pitch changed; the board
  then caught the ramp lip in native state 404 (Nose Blunt Stall), without a
  four-wheel ground landing. Capture **11,196/11,196**, no replay or pre-OFF
  cancellation. This proves actuation, not the required complete return.
  The following RT setup refused the stationary stall because its reset admits
  only riding/off-board states; RT input was withheld. Reset recovery is a
  test-runner issue distinct from the Level Out landing limitation.
* **Earlier repeatability failure remains unexplained:** two observer defects were isolated and
  corrected without changing runtime or physical limits: an irrelevant torn
  hips read before measurement, and omission of an authentic earlier state101
  entry-gate sample. A subsequent complete-evidence trial still failed genuine
  Manual admission: physical Revert passed **167.64° / 157.32°**, but the first
  ground return had Manual intent 0 and both-truck contact. The identical
  original gesture produced no replacement native right-stick pressure.
  The retained program sequence advances to the recognized terminal input,
  localizing the failure after recognition and before native balance preparation;
  the precise refusal remains under investigation.

Second complete-line receipt SHA-256:
`d318880a399c773143e9285d9b12eff7f1e07194f0d62507b61bdd7fa82030e3`.
Focused rotation receipt SHA-256:
`4bebe8ea5f8a6bdd7498b476ee8dd9f0412ac07b25c528cedb54a8a6669c7388`.
Additional private observer ZIP SHA-256:
`801fb8ea1c48770d16d313798ac79cca06428af0c5697adda213723965a0259d`.
No runtime rebuild or new CI was needed for observation and runner corrections.
The session is closed: original DLL, settings, preferences and plugin metadata
match the pre-install snapshot; all **254 rollback sets** are preserved, and the
experimental plugin is absent. The restored-fingerprint approval card initially
blocked normal close; choosing Keep off allowed normal closure without forced
termination. Core hardware authority is revoked.
Closure receipt SHA-256:
`8c8038bd163379dd67001c5e45d100a8b5bcc8620be636a0b16b67ecc54f5443`.

Casper Flip receipt SHA-256:
`b4d7522bc8e506b4d12542a214ef28304c57b87c264a947bbcddabae566f2963`.
Camera/rotation receipt SHA-256:
`611e2dbf4ee32d23b95262574ef3a1a9866aeb2082a9c31d203dad59f3eb3653`.

First complete-line receipt SHA-256:
`0dcf27d7aed6c14e11d77724f85a46ad93050730267be520cdb8ea6b079724ff`.
The first repeat retained all **11,198** controller records but never became
airborne: its approach peaked at **2.942 m**, below the lip, versus **5.365 m**
in the successful flight. RT and later inputs were withheld. This is a failed
takeoff prerequisite, not evidence of a Revert/Manual handoff regression.
A test-only alternative starts 3 m farther from the ramp; native acceleration,
the controller sequence and physical acceptance thresholds are unchanged.

The longer-run-up trial reached native AIR and a seamless physical Manual
successor, but the observer rejected one explicitly unstable hips read before
state101, outside the measured rotation interval. Feedback never started and
the trial later bailed; full-line acceptance is not claimed. Offline replay
retains **170.54° board / 160.64° hips** and unchanged seamless-support proof.
The observer correction removes only that redundant pre-measurement check;
every measured turn row still requires stable hips, and owner, stance, maximum
sample gap, rotation and physical-support thresholds remain unchanged. The
accepted first result reproduces exactly and eight negative controls pass.

Repeatability, LT/RT Level Out, qualified airborne rotation, grind continuation
and lifecycle regressions remain in progress. The accepted AC26
Manual/Pivot line and AC23 Wallplant/Casper evidence remain preserved.
Direct grounded Switch remains deferred. This is an experimental fork candidate;
the accepted updater and upstream repository are unchanged.

## Previous regression — AC26, 2026-12-04

**Not owner-ready.** Standalone Luau gameplay remains active with historical C++
gameplay OFF. Accepted AC23 Wallplant and Casper evidence is preserved.

Runtime source `e82a9b84a40f395f5e57d47ea17267ef73242263`;
[full integration CI 47466440208 passed](https://github.com/notPho-Real/ReSkate/actions/runs/47466440208),
including Windows runtime, integration, Deck packaging and release eligibility.
Runtime artifact **15911665975**, Deck artifact **15912115611**.
DLL SHA-256 `1d432872c20491105c0831f9bc366d300502300f9f1e309db6cb2e69dc779ad8`
(50,412,032 bytes); embedded and independently recomputed source fingerprint
`c9cfd1dab109520eb16ea9b2507c49183af3a7b21a0853f5472251dee9d6deba`.
The package used for these AC26 receipts was the AC23 package. Private observer package
`5ba0d7e4d1a09aa0c0f1ca354ef0ba5646756ffec4639ea951dad27111b2d3ef`
changes logging only.

* **Accepted Manual compound:** 3.292 seconds of physical Manual, original RT,
  physical Pivot (independent board **187.31°**, hips **166.44°**), same-episode
  successor balance, Ollie and ascending native Kickflip (**+4.023 m/s**),
  supported landing, then a new authoritative **231-point bank (119 + 112)**
  before OFF. All **10,598** controller records retained; zero drops/overflow.
  One unavailable repeated read and one rear-wheel-plus-body contact were
  independently classified; neither demonstrates a front-truck putdown.
  No gameplay visual HUD screenshot is claimed.
* **Landing Revert correction confirmed physically:** the first vert trial
  completed independent board/hips rotation **174.9° / 166.0°**. It then had a
  genuine **118 ms native / 108 ms externally sampled both-truck gap** before
  Manual support. All **11,194** records retained. Later Ollie/Flip were withheld;
  no complete-line bank is claimed.
* **Causal runner correction:** the unchanged legacy gesture schedule left only
  149 ms of native Manual preparation, versus approximately 300 ms in retained
  seamless references. A single variant opened the existing fresh-owner
  state101 gate immediately after original RT release, preserving gesture
  intervals and physical thresholds. The same DLL passed the original physical
  Revert and seamless Manual-entry predicates, with **28** uninterrupted
  qualified samples over **0.837 seconds**. Physical Manual remained supported
  for **54 qualified samples over 1.716 seconds before cleanup**. AC15 observer
  logging exceeded **50 lines/second**, leaving a **233 ms** balance-meter gap.
  The unchanged freshness guard stopped feedback before Ollie/Flip; physical
  support remained intact. Capture **8,384/8,384**, zero drops. Full three-second
  continuation and bank remain unverified.
* **LT Level Out observation limit:** genuine vert flight, one fresh original
  airborne LT edge, supported landing and **11,198/11,198** capture are verified.
  The private observer omitted native clearance/submission receipts, so Level
  Out execution itself is unverified. No production failure follows solely
  from this missing observation.

Manual compound receipt SHA-256:
`eed0380e8db91ce821a929779cf17660af3844cab2feb9653da8d4a8e6801d33`.
First vert receipt SHA-256:
`13c6281a0ae6ad610614386662cc4158dcfe0de66096a2006b4babf6fc830d06`.
Early-101 continuation receipt SHA-256:
`7da4ef247f0d629a9a0700b0ff2c135e1c1d1f7b58ff076a57ed0e1b8332a42f`.

The AC26 session is closed and the original installation restored. Its captures
and rollback sets remain preserved.
Next: correct observer completeness, finish the full vert line and repeatability,
then Level Out, qualified rotation, grind continuation, Casper Flip and lifecycle.
Direct grounded Switch remains deferred. No physical acceptance threshold changed.

## Previous regression — AC25, 2026-12-04

### Session closed; consolidated runtime building

Runtime source `e82a9b84a40f395f5e57d47ea17267ef73242263` contains the two
bounded ownership corrections below.
[Full integration CI 47466440208](https://github.com/notPho-Real/ReSkate/actions/runs/47466440208)
is running. Targeted, Linux, macOS and Linux integration checks passed; Windows
compilation and packaging remain pending. No native result below is attributed
to this untested new DLL.

Additional same-`38de7b60` results:

* Ordinary-180/camera trial retained **10,600** controller records and **306**
  valid camera observations. The shoulder edge occurred during launch state103,
  after A release and before AIR, so it qualified neither prewind nor a fresh
  airborne edge. No 180 acceptance is claimed. The corrected runner waits for
  authenticated AIR before the original shoulder gesture; gameplay is unchanged.
* That trial independently demonstrated an ascending native Kickflip
  (**+4.14 m/s** vertical velocity), supported landing and a new **114-point**
  native bank before OFF. Selected camera follow remained coherent during
  ordinary travel and steering. Post-180 interpretation remains unverified.
* Grind preparation placed one owned rail, then its position observer compared
  a native skater-origin height with a physical board/root height. The failed
  setup stopped before mounting or grind input. The runner correction uses the
  measured physical baseline; native fixture ownership and tolerances remain
  unchanged. This is a test setup defect, not a demonstrated grind defect.
* Exact native editor undo removed that owned rail. The game and launcher
  closed normally. Original DLL, settings, preferences, score pack and plugin
  metadata exactly match the pre-session baseline; the plugin is absent.
  All **251** rollback sets are preserved and Core session authority is revoked.
  Both private observer packages and complete captures remain archived.

Closure receipt SHA-256:
`65fed57df6bd36aa29bd165266b2cdf542e680229727ec172fff83fb7937739c`.
Restoration receipt SHA-256:
`022b05babc27845659ae8606aa2e78673fcd6386fade9f8d49f6db6475feaa3a`.

Next installation: verify the changed Manual/Pivot and landing-Revert paths,
then complete Level Out, qualified rotation, grind continuation, Casper Flip
and lifecycle regressions with independent resets and native scoring baselines.
Direct grounded Switch remains deferred; accepted AC23 evidence remains intact.

### Earlier follow-up — same runtime, quieter observer

* Observer package `5ba0d7e4d1a09aa0c0f1ca354ef0ba5646756ffec4639ea951dad27111b2d3ef`
  is installed with the same DLL. Removing its two private logging blocks
  reproduces exact AC23 gameplay modules; the other 38 files are unchanged.
* The fresh-process Manual attempt stopped at entry, before RT/A/X. Original
  input matched the prior successful gesture, but output ended after 236 ms.
  Capture retained all **10,598** records; no logging-limit warning occurred.
* A generic source defect was reproduced: an unavailable live action read
  erased recent native push recovery. The correction preserves that bounded
  evidence; genuine original invalidity, owner changes and expiry still cancel.
* The longer stock-push run-up achieved genuine vert flight and native return.
  Landing RT qualified and delivered the correct Revert actuator trajectory,
  but output ended at **156 ms**, before crossing/completion. Independent board
  and hips measurements reject a physical 180; all **11,196** records retained.
* A second production regression reproduces cancellation of an already admitted
  supported turn across a live-action publication gap. The fix extends the same
  authenticated original-frame contract already used by physical Pivot. Neither
  fix changes physics thresholds, admission or missing-action acknowledgement.
  Both regressions fail before their respective fixes; **96,877** production
  checks pass after both. Exact native causation remains an inference pending
  changed-candidate confirmation. Source through `9a67f6fa` awaits Windows/CI.
* Independent no-trigger return passed its scoped gate: native AIR, supported
  return, then **153** stable same-owner four-wheel samples over **4.829 s**,
  max gap 64.7 ms through nominal trial end. All triggers stayed zero; capture
  **11,196**, zero drops. A later coast collision at 11.119 s is preserved
  separately and is not claimed as a clean full observation tail.
* The LT Level Out attempt withheld LT because its slower approach never became
  airborne. All **11,198** records retained; original physics stayed state100.
  This establishes neither Level Out failure nor acceptance. Identical RT is
  withheld pending a reliably qualified takeoff.

At this earlier checkpoint, Core retained exclusive hardware authority. Both
observer packages and preference snapshots have since been preserved and the
final rollback completed, as recorded above.

**Not owner-ready. Accepted AC23 Wallplant and Casper evidence is preserved.**
Historical C++ gameplay remains OFF; all trials use the standalone Luau plugin.

Runtime source `38de7b60446ad1e7758692ac5658b40751018291`;
[development CI 47455919277 passed](https://github.com/notPho-Real/ReSkate/actions/runs/47455919277):
178 Windows tests and targeted/platform/package checks passed. Full consolidated
integration remains outstanding. DLL SHA-256
`a92e74c3a24b8e31bdeb1ced4be54ff46454288acd1052e7e290d1e453e27d48`,
50,412,032 bytes; runtime artifact 15906791332, Deck artifact 15906312019.
Installer SHA-256
`90d40a20cb8604e0642fe6059e73d488932f3b7aa7d567607903c467bbfdb5e5`.
Public gameplay package remains the AC23 package identified below.

* **Source correction confirmed in game:** the previously interrupted owned
  Pivot now completes. A 3.437-second physical Manual preceded original RT.
  Native completion measured board 189.16°, hips 169.28°, physical support true,
  no rejection; independent observations measured 189.99° / 172.99°.
  The same Manual episode continued for 1.730 seconds (66 samples).
* **Full compound chain remains unverified:** private TURN and balance logging
  exceeded the plugin's 50-lines/second limit. Missing balance telemetry stopped
  the feedback runner before Ollie/Flip. This is an instrumentation interruption,
  not evidence that the physical Pivot failed. All 7,919 controller records were
  retained, with zero drops. An earlier complete 7,529-record trial also stopped
  in runner feedback before completion evidence.
* **Observer correction:** a private package bounds TURN/Casper heartbeats and
  emits completion changes once. At 30/60/120 Hz, simulated rolling output stays
  below the log limit; gameplay policy and DLL are unchanged. Stopped package
  replacement preserves both original preference snapshots and observer packages.
* **Vert prerequisite:** 11,198/11,198 controller records retained, zero drops.
  The first approach gate withheld RT/A/X because stock pushing reached only
  4.03 m/s on flat ground. P50 reached 9.27 m/s and the rising transition with
  its historical movement implementation. A standalone stock-push run-up is
  being corrected; no landing-Revert gameplay conclusion follows from this trial.
* **Hardware:** current game and launcher closed normally for observer
  replacement; candidate DLL remains installed under exclusive Core authority.
  That intermediate replacement was followed by the verified final rollback
  recorded above.

Next: finish the Pivot → Ollie → ascending Flip → native bank line with reliable
telemetry, then the complete vert line and remaining Level Out, grind, Casper Flip,
stance/camera and lifecycle regressions. No physical threshold was relaxed.

Pivot follow-up receipt SHA-256: `ea5106fa64d9d916a25b77be837c7d5a291fd719288804fee498575a81a4c83c`.

## Previous regression — AC24, 2026-12-04

**Not owner-ready. AC23 Wallplant and Casper acceptance remains preserved.**
AC24 exercised the standalone Manual/Pivot chain on the same green
`4796856a17697ea442209ad3bf6dbfa96bb42b51` runtime and package identified below,
with historical C++ gameplay OFF.

* **Verified:** 130 consecutive physical Manual samples over **3.444 seconds**,
  maximum gap 69.3 ms. All **10,598** expected controller records retained and
  drained, complete ordinals, zero drops/overflow.
* **Failed:** original RT began the native turn trajectory, but its final
  controller output stopped after **140 ms**, before the bottom/crossing
  portion. Native state 101 appeared, but no physical 180 completed; support
  returned to both trucks. The continuing-Manual gate withheld Ollie and Flip.
  This is not a Pivot or compound-bank pass.
* **Source correction:** the production fixture reproduces cancellation when
  the live action is temporarily uncorrelated with original physics. An already
  admitted balance turn now retains its bounded output using the existing
  authenticated original-owner frame. New requests remain blocked; missing
  action evidence cannot acknowledge successor delivery. Freshness, actor
  conflicts, physical cancellation and OFF remain enforced.
* **Offline verification:** the new regression fails before the correction and
  passes afterward across both stance directions, both balances and 30/60/120 Hz.
  **89,474 production checks** and all four affected CTest groups pass.
  Windows compilation and changed-candidate native confirmation remain pending.
* **Instrumentation:** 474 of 475 independent board/hips reads were valid; the
  unstable read was rejected. These external observations are non-atomic.
  Exact native causality of the reproduced publication gap remains to be
  confirmed. No physics threshold was relaxed.
* **Runner correction:** balance feedback now runs until the actual 9.2-second
  Ollie deadline, instead of stopping at seven seconds. Seven focused checks
  pass; this does not change gameplay timing.
* **Restoration:** original DLL, settings, preferences, score pack and plugin
  metadata exactly restored, plugin absent and processes stopped. All **250**
  rollback sets preserved; Core hardware authority revoked.

Next: compile the ownership correction, validate the same focused Pivot chain,
then continue the outstanding vert combo and lifecycle regressions. Do not
repeat AC23 pose acceptance without an affected change.

Trial receipt `2d1d3afab49e2dd04ec441bf4923d52e1bc5e9532effcd6219d962bf40331c91`;
closure `6ce000f9cbe2e18783f19ee492d49e1e6f0b654628912daf9ba9c2b8749ebb77`;
final preservation `e3b60b32fce6a29489ead56a95aaab1a72db844439a58446c2996124b4621d58`;
restore `e451918bef8a0631d4d3a79a7f9ada43050ad0b6337c191584540505842aa16a`.

## Accepted native checkpoint — AC23, 2026-12-04

**Wallplants and Casper are enabled in standalone Luau; historical C++ gameplay
remained OFF. Both missing pose gates now have native evidence. The complete
owner-playtest package still awaits the integrated regressions below.**

Tested source `4796856a17697ea442209ad3bf6dbfa96bb42b51`;
[full CI 47443103718 passed](https://github.com/notPho-Real/ReSkate/actions/runs/47443103718).
DLL SHA-256 `dbb6f3b2aab0e4cd307cfc04cca1eb44aa9acd1a2404ddc959e2ef2a01507b9f`
(50,411,008 bytes), runtime artifact `15901468711`, Deck artifact `15902320162`.
Installer SHA-256 `21dd074f805b56a75391f6ef9a3ff06a8cade31b752d6251b26e8fdba79f61db`.
Public plugin ZIP `dcd7f2a745bb1d4a0be05229288b7d4ab57a2030ffcced7a9a63f654082df019`;
private observed ZIP `3c112d1992b61cfd4c20f512ca33424cc55d1a3614eecaac157bfc1e9f88d703`.
Observed modules add read-only evidence; gameplay policy matches the public package.
Loaded DLL, original input, Mega Park and native 30 Hz were authenticated.

| Boundary | Native result | Qualification |
|---|---|---|
| Wallplant pose and physical hold | Three actual renderer measurements; final two target errors below **0.000008 m**, no contact-pose refusals. Video shows the planted foot and retained board foot. Independently measured **192 ms physical hold**, seven physical targets and committed rebound. | The generic fit preserves native limb lengths and the proven physical driver. Render measurements alone are not collision evidence. |
| Wallplant continuation | Native Kickflip ID 2 in **85 AIR samples**, first vertical velocity **+13.303 m/s**, then **102 supported landing samples** and a new **320-point native bank**. | Bank appeared at 17.317 s and persisted for 28 observations before the menu at 22.481 s. |
| Casper pose and continuity | In-hold image shows the intended inverted-board/body pose and stable Casper HUD, matching the retained reference. **205 consecutive physical one-truck samples over 5.345 s**, maximum gap 73.3 ms; held balance magnitude at most 0.055. Direct Manual return, Ollie, ascending native Kickflip and supported landing completed. | Native Manual support and authored board presentation remain separate mechanisms. This does not claim inverted collision geometry. |
| Casper banking | New **64-point native line**, comprising native sequences of 42 and 22 points; observed 52 times starting at 18.023 s, before the menu at 26.957 s. Native Kickflip appeared in 28 AIR samples, first vertical velocity +3.527 m/s. | Casper custom points remain model-only and are not included as native trick credit. External score reads are non-atomic; repeated native-model agreement is retained. |
| Capture | Casper **10,599** and completed Wallplant **10,593** expected/retained/drained records; complete ordinals, zero drops/overflow. | No capture-completeness defect in either completed transaction. |
| Initial Wallplant prerequisite | First approach reached only 4.6 m/s; the existing gate withheld all jump/plant input. Its complete 10,597-record capture showed the runner neutralizing forward input at the nominal two-second condition boundary. | Runner-only correction extended initial approach to 2.8 s. All later edge intervals, speed/heading/clearance gates and runtime source remained unchanged; the corrected approach passed. |
| Restoration | Original source/DLL, preferences including database sidecars, settings, score pack and plugin metadata exactly restored; plugin absent, game/launcher stopped. All **248 rollback sets** preserved; Core authority revoked. | A separate bounded Switch diagnostic may run only under its own exclusive handoff. |

The generic paired-contact fit and shared selection/playback path passed
**155,671 focused checks**, five affected host targets, and full Windows/Linux
integration CI. No physical admission threshold was relaxed. The development-only
renderer observer is bounded and absent from release builds.

Remaining owner gates: standalone Manual/Pivot compound combo, grind entry/exit,
complete Vert → Revert → uninterrupted Manual → ascending Flip → native bank,
Casper Flip and relevant cancellation paths, ordinary 180 stance/camera behavior,
and explicit OFF/unload/map/owner/input-conflict restoration. Preserve these
accepted pose/continuation receipts; repeat only when an affected change or a
specific remaining acceptance question requires it. Ground RT Switch alone is
deferred. No upstream PR or accepted updater was changed.

Casper receipt `d2333e73d025737fee6ed605d501ae28c878a87a3187be7b3be3acb09349fbb3`;
Wallplant receipt `ca341390c5ade91cf609c8dfa2eb1a78f4ef9c09684a93aa1c4352e90d79e144`.
Closure `ebff031889d1b539a8bc8fa4beb1e002ddf38284a88b0d006a7d8061c90c41af`;
final preservation `488000798efacec2af6a2fec0b007c6cacbf4c18c631826cb422f7d36d164119`;
restore `3e2f6d25caff6783bac8b2944c110103f5b582a707acb6ec76a166bb282491ad`.

## Previous native checkpoint — AC22, 2026-12-04

**Wallplants and Casper remain mandatory; the package is not owner-ready.**
AC22 used the exact green AC21 runtime and plugin identities below:
source `42450b53ea9f573e3bf9de4f7d4bf0bd43a5828b`, DLL
`b3bff6304110d861fadc703ba7fdff34c4936a1299e66c884933ea47779a8930`,
[CI 47211427108](https://github.com/notPho-Real/ReSkate/actions/runs/47211427108).
Historical C++ gameplay remained OFF.

| Boundary | Demonstrated result | Remaining issue |
|---|---|---|
| Wallplant physical continuation | 6.299 m/s approach, 165 ms physical hold, outward/upward rebound, native Kickflip ID 2 in 96 AIR samples with initial vertical velocity +9.716 m/s, then 105 supported landing samples. | Contact pose is not yet accepted. Preserve the demonstrated physical driver. |
| Native scoring | A new **319-point native bank**, observed 28 times beginning at 17.392 s. Menu opened at 22.568 s; no earlier plugin shutdown. | This verifies the native contact-to-Flip route, not custom model points or authored pose. |
| Capture | **10,598** expected, retained and drained records; complete ordinals, zero drops/overflow. | None in the completed transaction. |
| Contact posing | Four attempts rejected all 306 clip samples; nearest leg deficits 0.369–0.416 m. Fixed hips left the wall about 1.2 m away from a leg reaching about 0.85 m. | Correct body fitting without stretching limbs or changing proven physical hold geometry. |
| Runner | Initial new 7 m/s ceiling rejected 7.002 m/s and withheld every jump/plant input. Restoring the original maximum while retaining the corrected 6 m/s minimum allowed the completed trial. | Runner-only correction; no runtime rebuild or relaxed physical gate. |
| Restoration | Original source/DLL, preferences, score pack and plugin metadata exactly restored; all **246** rollback sets retained. | Core session closed and authority revoked. |

AC21's Casper support/return, ascending Flip and **169-point pre-OFF native
bank** remain accepted as detailed below. Independent Casper body/board pose,
Wallplant contact pose and the remaining integrated lifecycle/core regressions
are still mandatory. Ground RT Switch alone is deferred.

Current source adds a generic, minimum hips translation constrained by both
native leg spans, retaining the other foot endpoint, native placement and bone
lengths. Selection and held playback share the same solver; impossible contacts
and invalid inputs refuse atomically. Zero-weight blending leaves the incoming
pose untouched. Existing one-axis authoring lowering cannot correct this
horizontal reach deficit; the native two-bone solver is reused. This is a
presentation fit to separately owned physical contact, not new physics authority.
Focused synthetic selection/playback and transformed-geometry tests pass.
The changed solver still requires Windows compilation and native pose evidence.
The first integration run, `47442179746`, was deliberately cancelled before
native use: existing plugin drawn-pose reads return the native underlay. The
replacement candidate includes at most eight development-only reports from the
existing renderer contact receipt, with held-owner, draw freshness and expiry
checks. It reports actual drawn endpoints separately from physical acceptance;
release builds omit this diagnostic. No new plugin API or physics owner is added.

Trial receipt `fc149957766d50cbdadf76092b79f429cb6985425df7ac9da90504d4097cbe9e`;
closure `7fed8e0431a17a753748114d786894ae7f70ccc4da58049a63d746b6cb5837ae`;
final preservation `c2a34e2af1afcde3ce174be055cc2a386ab9aaf94af347273356c9c10bf63c73`;
restore `2c13d38eeb3395626a3c5b984a26de02797c39d9b65d7f52daa943bbf2242e36`.

## Previous native checkpoint — AC21, 2026-12-04

**Wallplants and Casper remain mandatory in the standalone Luau plugin, with
historical C++ gameplay OFF. Only direct ground RT Switch is deferred.
The package is not owner-ready.**

Exact tested source `42450b53ea9f573e3bf9de4f7d4bf0bd43a5828b`;
[full CI 47211427108 passed](https://github.com/notPho-Real/ReSkate/actions/runs/47211427108).
DLL SHA-256 `b3bff6304110d861fadc703ba7fdff34c4936a1299e66c884933ea47779a8930`
(50,401,280 bytes), runtime artifact `15780526130`, Deck artifact `15779364310`.
Installer SHA-256 `02efde52865e2fba0c1f5985885b88dc9a8ab813e2e039e607496adc72d1a799`.
Public plugin ZIP `b5ffe6c3039082fd14e3e417ba494e04312fd1707c96cfdc6b2463982edcfe1c`;
private observed ZIP `e3dabd581f453e3b96868eb148364ca253946de644a1c10cb3d15d43d258a36c`.
The observed package adds bounded read-only program/joint logging; gameplay
policy and actuators match the public package. Native map and 30 Hz physics
cadence, loaded DLL and original controller inputs were authenticated.

| Boundary | Actual result | Remaining gate |
|---|---|---|
| Casper support and continuation | Entry, hold and direct Manual return; 205 consecutive valid one-truck samples over **5.278 seconds**, with unchanged freshness checks. Balance stayed within 0.038 of center. Ollie-out produced native Kickflip ID 2 in 32 AIR samples, first vertical velocity +2.841 m/s, then supported landing. | Independent authored body/board pose acceptance and remaining lifecycle regressions. Phase/ticket observations alone do not establish physical pose. |
| Native bank | A new **169-point native line**, containing two native sequences, appeared 18.699 s into the trial and persisted for 49 observations. Plugin remained active through banking; menu opened at 27.126 s, then input-ownership cancellation occurred. | Casper's separate model-only 639 custom points are **not** this native bank. External score reads are non-atomic; repeated native-model agreement is retained. |
| Controller capture | Casper: **10,600** expected/retained/drained. Wallplant: **10,598**. Complete ordinals, zero drops and overflow. | No capture-completeness failure. The Casper worker emitted raw JSON while the caller expected an envelope; retained bytes were decoded offline without replay. |
| Wallplant approach | No plant was attempted: the runner admitted 4.600 m/s versus AC20's 6.299 m/s, then reached the wall below its existing 0.75 m clearance. The contact gate timed out and withheld plant/Flip input; native wipeout followed. | Test prerequisite failure; it does not exercise or disprove the changed rebound-to-Flip route. Correct speed qualification before repeating. AC20's contact-pose reach defect remains unresolved. |
| Setup and cleanup | A menu consumed the initial stock remount. Screenshot established the cause; closing that menu allowed the bounded remount without another teleport. Normal game close and exact restoration succeeded; all **245 rollback sets** preserved. | No restoration failure. Core hardware authority revoked. |

Source changes on this candidate separate a readable unpublished client action
from transport-owner loss, without granting action authority. A fresh Flip after
authenticated completed contact release uses the existing native authored AIR
gesture through the same deterministic stick owner, instead of the exhausted
jump-transition evaluator. Ordinary immediate Ollie/Nollie-to-Flip is unchanged.
Binding, flight, original press/release, receipt, conflict and cancellation checks
remain mandatory. Focused tests passed: **89,450 production control-program
checks**, the production controller-route regression and 240 observation checks.
Full CI is green; post-Wallplant native actor execution is still unverified.

Casper receipt `d02efb52d31ab6030584ce39215b47e770aec0922561c9ea20e290ee2edc2471`;
Wallplant receipt `5e573b53a53a2adc785ee8e3e514f8b56a2e0c6dcd7be0195ebbe411e95ea5b7`.
Closure `b96a2cf9da35aac4b0f6c1182a83a36f315afc0380c60f4669013cf07643ec2b`;
final preservation `0cf27e2b6f0ec7ec30d63c495087999df3134043403ca440a8b27280c9b00381`.
Original source `7c2cd2576b468baa6110f87058108fcf71fe6a6a` and DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`
are restored, including exact settings, preferences, score pack and plugin metadata;
plugin absent, game/launcher stopped.

Next: qualify the retained successful approach speed offline, then obtain the
missing native contact geometry and rebound continuation on this same green DLL.
Do not rebuild runtime for runner-only corrections or repeat accepted Casper
banking without a new reason. Resolve physical pose gates and complete focused
integrated core/lifecycle regressions before owner delivery.

## Previous mandatory mechanic checkpoint — AC20, 2026-12-03

**Not owner-ready. Wallplants and Casper are mandatory, enabled standalone Luau
features; historical C++ gameplay remains OFF. Only direct ground RT Switch is
deferred.** AC19 Casper evidence is retained below and was not repeated.

Exact tested source `ad5cefc407c7e3d14960d34694607bc462cbebb7`;
[full CI 47193651085 passed](https://github.com/notPho-Real/ReSkate/actions/runs/47193651085).
DLL SHA-256 `99558e7dbb7cbe7870308be74836bb94f414ba5685e8a5b3a2bf0bbb251f0272`
(50,399,744 bytes), runtime artifact `15771754410`, Deck artifact `15771714674`.
Installer SHA-256 `d7d528bd09de112f0ff68e343af83dcd4fd95cbfa930af0ef685769425bd007b`.
Public plugin ZIP `d288a64456e440464b8c209bc2e47de35b8250bee354fb5b86417f48574e160d`;
observed ZIP `7a76c94f78558d9187df820054e93168a4779aa18ce1fe364b8eede8c86e2c05`
adds only the retained read-only program logger. Gameplay Lua matches AC19.

One focused Mega Park/native-30-Hz Wallplant trial completed with **10,597
expected, retained and drained controller records**, complete ordinals, no drops
or overflow. Physical hold lasted 170 ms. The loaded DLL and original inputs
were authenticated; trial source metadata now also checks the installed receipt.

| Boundary | Native finding | Action / acceptance |
|---|---|---|
| Contact pose | All 306 authored samples failed reach. Closest leg range ended at 0.847005 m; target distance was 1.218332 m, a 0.371328 m deficit. Later hold samples also failed. | Actual geometric failure, not a missing clip or stale-pose diagnosis. Preserve reach and collision checks; correct physical placement before accepting Wallplant. |
| Follow-up Flip | Original X delivered native Kickflip intent, but the matching launch evaluator had **zero advancing evaluations** before expiry; no actor initialization. | Existing launch route is insufficient for this rebound transaction. Do not alter input timing or claim a Flip from intent. |
| Later cancellation | First recorded refusal: live native action state unpublished. Owner resolution and reads succeeded; the fresh original physics owner still existed. | Corrected the transport/action distinction below. Exact-candidate native regression remains required. |
| Cleanup | Normal close; original DLL, preferences, score pack and plugin metadata exactly restored; plugin absent; all 241 rollback sets preserved. | Core authority revoked before the bounded Switch handoff. |

The follow-up source correction treats a live zero action selector like other
uncorrelated action phases: it grants **no action authority**, but does not
revoke a still-fresh, unchanged, authenticated transport owner. Failed reads,
owner replacement, the existing 150 ms deadline, invalid original physics
publication, bail and OFF still revoke ownership. No timing grace or held-edge
replay was added. Focused tests passed: 79,670 production control-program checks
and 240 shared-observation checks, including 30/60/120 Hz zero-state cases and
negative ownership/freshness cases. This correction is **offline-tested, not
yet Windows-compiled or native-verified**; the green identity above is AC20.

Closure `b33c418a6ee0ec858affe7ace193d8b8f96dc4cd456ebcca19a8f079fd0aceb4`;
final preservation `1f2118e9dc1d9b6ceaebee0df4fa44f89413f378b0e22dcd27b56e11698ac201`.
Remaining mandatory gates: physically reachable plant/pose and native airborne
continuation; uninterrupted Casper continuation/banking and physical animation
acceptance; focused integrated plugin lifecycle/core regressions. Do not remove
either mechanic to produce an owner-test package.


## Previous mandatory mechanic checkpoint — AC19, 2026-12-03

**Not owner-ready. Wallplants and Casper remain mandatory and enabled in the
standalone Luau package. Historical C++ gameplay was OFF. Ground RT Switch alone
remains deferred.**

Exact runtime/plugin source: `2822516a192ac7a211ff25deb3cbcf8ab9de2030`;
[full CI 47180115742 passed](https://github.com/notPho-Real/ReSkate/actions/runs/47180115742).
DLL SHA-256 `dbced9df65e78e8fa0342d73f4481aa7a1a71afa82d6d46a016fc46c42070e68`
(50,396,672 bytes), runtime artifact `15766405111`, Deck artifact `15763803083`.
Installer SHA-256 `c007e8d868c1cbe25866ae5932859707e9dfff44d22b44ebc2d7e83fe2b2fe9d`.
Public plugin ZIP `294464cbf2588574cdeca0999d68bead71442ae955d85d38d1ec7d1a81c70a52`;
observed ZIP `7a0ea90fadc0e0dee4902134a4dafd5b998d35d19a11e0ac4a927a6aca1eec65`
differs only by the retained read-only program observer.
Mega Park, native 30 Hz and the loaded DLL were authenticated.

| Path | Demonstrated native result | Remaining gate |
|---|---|---|
| Casper acquisition/continuation | The retained push-proof correction admitted Manual. Controlled entry, hold and direct-return receipts completed; 217 independent samples covered 5.602 s of continuous one-truck support, with maximum sampling gap 75.4 ms. Original return and Ollie gates passed. | Complete physical/animation acceptance and uninterrupted settlement remain required; a player ticket alone is not pose proof. |
| Ascending Flip after Casper | Native Kickflip actor observed in 22 AIR samples; first upward velocity 4.120689 m/s, followed by supported landing. | Preserve this evidence; do not repeat the unchanged acquisition investigation. |
| Native score | A new 156-point bank appeared relative to the trial baseline. | It appeared after automatic plugin shutdown. This does **not** establish required uninterrupted pre-OFF banking; custom Casper points are separate. |
| Wallplant | Original airborne A; 161 ms physical hold/release, peak upward speed 11.864545 m/s. | Authored sample could not reach the actual surface. Follow-up Flip reached native intent but never initialized; no complete Wallplant/Flip line accepted. |
| Capture | Casper 10,598/10,598 and Wallplant 10,596/10,596 retained/drained records; complete ordinals, zero drops/overflow. | Capture completeness passed for both trials. |
| Shared shutdown | Both sessions later stopped with native owner observation unavailable. Nearby physics publications remained fresh and retained the same sampled owner episode. | Exact failed live read or transport predicate was not recorded. No evidence justifies relaxing ownership or freshness checks. |
| Restoration | Game/launcher closed; original DLL, settings, preferences, score pack and plugin metadata exactly restored, plugin absent, all 239 rollback sets preserved. | Exclusive authority revoked before the bounded Switch handoff. |

Closure `3bfc1d5583a6886333e64be2063ef343ccc707f5afc38eb07967686c9b122f09`;
final preservation `f17b07e09dea88aabc448bf0a04b731d44da9c06ee9ad1f4f185734e46f0115a`.
Restored source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.

AC19 trial headers retained an old source label from the runner template. Both
trials independently authenticated the exact loaded DLL above; originals remain
unchanged, with a separate source-correspondence receipt. The next runner checks
the installed commit before sending input. This is a metadata defect, not a
different tested runtime.

The next source change preserves the first failed native transport/read predicate.
Development-only contact diagnostics retain the existing solver's scalar reach
deficit; bounded Flip diagnostics distinguish delivered intent from advancing
actor evaluation and initialization. These changes do not alter admission,
physical thresholds, expiry, native actor selection or cleanup.
Focused checks pass: 79,670 production controller, 222 shared observation,
38,989 contact-animation, 44 native Flip ticket and 38 property-admission checks.
Windows preflight on `74052516` exposed an overload collision with existing
one-argument native consumers. The original observer signature is now retained;
detailed failure reads use an explicit two-argument overload. Gameplay predicates
are unchanged. The 47 controlled-clip, 457 local-surface-scope and 79,670
production controller checks pass with the preserved interface. The superseded
run was cancelled to avoid completing an unusable candidate. Windows compilation
and native verification remain pending.
Next: one focused Wallplant run on the compiled diagnostic candidate to identify
these remaining causal gaps, then correct the demonstrated mechanism offline.
Do not rerun the entire accepted baseline or declare either mandatory feature complete.

## Previous mandatory mechanic checkpoint — AC18, 2026-12-03

**Owner-playtest readiness: blocked. Wallplants and Casper are mandatory.**
Both remain enabled in the standalone plugin; the historical C++ mode was OFF
throughout this trial. Ground RT Switch alone remains deferred.

AC18 tested runtime and plugin source
`2dab419986f82e7bf3a2baff25b8d9c7bbdeaf7c`,
[green full CI 47164424990](https://github.com/notPho-Real/ReSkate/actions/runs/47164424990).
DLL SHA-256 `499ec44e1f59c8aedfd03cba3f87c323d5c6439057b7551597541d0e8e541975`;
installer `803d0ec2553b390c663740355ba62abfb2fe6ca0736d3cbe2bb69545f2f88ab8`.
Runtime artifact `15758437441`; Deck artifact `15756903855`.
Observed plugin ZIP `ff929fedf59b2ba5cc6979323c3431ce3442978f24fc3f57a4b734daaffe3cf6`.
Mega Park, native 30 Hz and exact loaded DLL were authenticated.

| Path | Native result | Remaining issue |
|---|---|---|
| Wallplant physical hold/rebound | Original airborne A; 168 ms hold/release; peak upward speed 12.980458 m/s; supported landing without sampled bail. The previous 202.56 m/s spike did not recur. | Planted animation refused contact selection. This is partial physical evidence, not complete Wallplant acceptance. |
| Follow-up X | Physical X retained during ascent. Native animation still reported Ollie while the separate selection journal had retired to `-1`. No Kickflip executed. | Dispatcher rejected the retired selection. Source now independently authenticates the same native Ollie/Nollie actor at the original edge and dispatch; no inferred identity from `-1`. Native retest required. |
| Capture | 10,593 expected/retained/drained records; complete ordinals; zero drops or overflow. | Capture completeness passed for this trial. |
| Late ownership refusal | Native owner observation became unavailable about 10.5 seconds after the X attempt, during the settling tail. Sampled owner identity stayed unchanged. | Separate observation gap; not evidence that owner replacement caused the Flip failure. Exact producer remains unresolved. |
| Scoring | No complete Wallplant-to-Flip line or authoritative bank established. | A displayed 37-point Ollie is not combo acceptance. |
| Casper | Not rerun on this DLL because AC17's Manual acquisition defect already has a changed-runtime correction. | Verify corrected acquisition, sustained physical Casper, exit, continuation and banking on the next compiled candidate. |
| Restoration | Original DLL, settings, preferences, score pack and plugin metadata exactly restored; experimental plugin absent; game/launcher closed. All 237 rollback sets preserved. | Exclusive session authority revoked before hardware handoff. |

Closure `ba7ecce52b0d8d78057f7e8c021c5e48d31d6b622297d1a47612366e67a997d2`;
final preservation `d5e3a3f84f9c56b67f3b1ea640f9d9608c3a8f81e2b7676e3d10ae0352145517`.
Restored source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.

Subsequent source verification: the production retired-selection replay fails
before the fix and passes afterward, including native Nollie identity, changed
actor/owner/action/physics publication, missing observation, held input and OFF.
79,656 controller checks, 15,649 support-turn checks and 38,988 contact animation
checks pass. Actual Luau original-input, Wallplant cancellation, composed
Manual/Casper/Flip and package lifecycle replays pass.
Contact refusal now distinguishes invalid native/authored pose, board-support
failure and unreachable surface. Reach limits and native hold deadlines are
unchanged; this diagnostic improvement does not establish a planted pose.
These corrections and the retained push-proof fix require a new Windows build
and native acceptance. Next: build once, test corrected Casper acquisition and
Wallplant actor continuation, and resolve the precise planted-pose refusal.

## Previous mandatory mechanic checkpoint — AC17, 2026-12-03

**Owner-playtest readiness: blocked. Wallplants and Casper remain mandatory.**

The Wallplant AIR-route, pose-retry and D-pad capture corrections at
`2dab419986f82e7bf3a2baff25b8d9c7bbdeaf7c` passed
[full CI 47164424990](https://github.com/notPho-Real/ReSkate/actions/runs/47164424990).
Runtime artifact `15758437441`; Deck artifact `15756903855`.
DLL SHA-256 `499ec44e1f59c8aedfd03cba3f87c323d5c6439057b7551597541d0e8e541975`;
installer `803d0ec2553b390c663740355ba62abfb2fe6ca0736d3cbe2bb69545f2f88ab8`.
Provenance, all required gates, gameplay fingerprint and embedded installer DLL match.
This build has not yet established native acceptance of those fixes.

AC17 tested only the compatible Luau change: runtime `94d93894` / DLL
`f23155a768ee9de169de9cdaa505d8a62f5485bae5c08599bfaea41f7edcc331`,
plugin source `2dab4199`, observed ZIP
`ff929fedf59b2ba5cc6979323c3431ce3442978f24fc3f57a4b734daaffe3cf6`.
Historical mode stayed OFF; Mega Park and native 30 Hz were authenticated.

| Operation | Evidence | Remaining action |
|---|---|---|
| Casper prerequisite | All 10,600 controller records retained with complete ordinals, no drops/overflow. Manual pressure reached 49 final packets over 192 ms; a queued native push then published the opposite truck. Acquisition ended without a physical Manual. | The runner correctly withheld the Casper chord. No sustained Casper, continuation or bank claimed. D-pad correction's effect on AC16 owner replacement remains unverified. |
| Causal comparison | AC16's requested truck admitted balance; AC17's late native push cancelled initial acquisition. Historical `manual_input_pose` already distinguishes push contact from balance. | Restore that missing distinction in the generic executor using existing bounded native push evidence; preserve actual contact for independent admission and established episodes. |
| Focused correction | The new production-executor replay fails before the correction and passes afterward. 15,649 support-turn checks and 79,410 production controller checks pass, including 30/60/120 Hz, opposite contacts, expiry and OFF restoration. | Subsequent native verification required. No new timing window or relaxed physical threshold. |
| Restoration | Normal close; original DLL, preferences, score pack and plugin metadata exactly restored; plugin absent. All 235 rollback sets preserved. | Exclusive session authority revoked; no hardware overlap. |

Closure `fe058efcf51385bb93f0f3b52921ed9e4f057d9b5976a55e09f7627bf15bbe74`;
final preservation `49b1bcc3a0ca0879bc098fff3e471e713e8fad7d2065caa0f5e365db39b9f066`.
Restored source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.
A further production replay publishes a physics step between original capture
and final controller output. Re-polling the shared push observer with the older
captured frame reproduced loss of recovery authority. Output now retains the
proof from that original capture, with reset on program replacement/cleanup.
The same 79,410 controller checks and 15,649 support-turn checks pass.
Superseded full CI `47172353745` for `316cb247` was deliberately cancelled
to avoid completing a candidate missing this correction; it is not a test failure.

Ground RT Switch alone remains deferred. Next: corrected native Wallplant rebound
and Casper's push-to-Manual acquisition, then sustained pose, continuation and banking.

## Previous mandatory mechanic checkpoint — AC16, 2026-12-03

**Owner-playtest readiness: blocked. Wallplants and Casper remain mandatory.**

AC16 reused exact runtime source `94d93894345476444881584d2ce9d7269cefbecd`,
green CI `47143025740`, DLL
`f23155a768ee9de169de9cdaa505d8a62f5485bae5c08599bfaea41f7edcc331`,
installer `b0c297b71d67712257d77ef098c9c7b394de06c9b01a541715bc22de8b159f00`,
and observed plugin `65145c489d7cf2ffd929aa15235f5988c435f679b82ab6ae486577f9d3a4afc3`.
Runtime artifact `15748714908`; Deck artifact `15749470704`.
Historical C++ gameplay stayed OFF; Mega Park and native 30 Hz were authenticated.
Only the runner's measured wall-plane approach and owner-failure observation changed.

| Operation | Native evidence | Classification / next action |
|---|---|---|
| Wallplant | Original airborne A admitted a physical hold and release after about 166 ms. Controller capture 10,598/10,598, zero drops/overflow, complete ordinals. | Contact pose refused reach. Rebound readback initially matched the request, then vertical velocity rose to 202.56 m/s. This is a gameplay failure, not an accepted Wallplant or continuation. |
| Casper | Genuine Manual and controlled entry with a live, near-centered balance HUD; final balance elapsed 0.567 s. All 40 X/Y packets masked; controller capture 7,575/7,575, zero drops/overflow, complete ordinals. | Core physics and rig pointers changed while player/entity/core stayed the same. Owner cancellation is correct. Entry did not establish sustained Casper, exit, continuation or banking. |
| Observation | Failure receipt records the replaced native owner fields. Last valid physical sample preceded the failure read by 58 ms. | Actual owner replacement is demonstrated; its producer and exact intervening transition remain unobserved. Do not retarget the observer or keep the old owner alive. |
| Restoration | Normal close; exact original files, preferences, score pack and plugin metadata; experimental plugin absent. All 233 rollback snapshots preserved. | Independent final preservation verified; exclusive authority revoked. |

Closure SHA-256:
`8842687b865e23ffe9d54936120b46b029481ed5a5626923579187cf560e1fcc`.
Final preservation:
`9cc0982cd13fb40340af1c897726c68426481cf695ac846ea48c54ee4c3e68d2`.
Restored source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.

Subsequent source correction: AIR201 Wallplant release now uses the existing
native AIR trajectory update and consumer notification, as the verified vert
path already does. Ground departure remains separate; already-submitted
departures are not submitted again. Trajectory preparation requires an explicit
route, preventing accidental fallback to a ground pop.

Lua now retries only the transient contact-pose reach refusal while the same
physical hold is active. The SDK independently rechecks its original deadline
and owner; acquisition and permanent refusal still spend the attempt. This
restores the retained native player's retry-until-acquired behavior.

Focused production wrapper/trajectory tests and actual Luau original-input,
pose retry, cancellation and composed Manual/Casper/Flip replays pass. Windows
integration and native acceptance of these subsequent fixes remain pending.
No physical thresholds, map-specific geometry or accepted vert behavior changed.
A second source correction captures D-pad directions in the Luau layout.
Retained AC15/AC16 packets prove that the balance directions also reached stock
output. Upstream documents D-pad session-marker activation, a plausible cause
of the observed native owner replacement. Original directional history remains
available to the plugin; OFF, focus loss and owner loss restore stock output.
The duplicate delivery is proven and fixed in source. Its responsibility for
Casper teardown still needs corrected-candidate native verification; no pose,
balance or owner-authentication threshold was relaxed. Ground RT Switch alone remains deferred.

## Previous mandatory mechanic checkpoint — AC15, 2026-12-03

**Owner-playtest readiness: blocked. Wallplants and Casper remain mandatory.**

Exact native-tested source: `94d93894345476444881584d2ce9d7269cefbecd`.
[Full CI 47143025740](https://github.com/notPho-Real/ReSkate/actions/runs/47143025740)
passed every required gate. Runtime artifact `15748714908`; Deck artifact
`15749470704`. DLL SHA-256:
`f23155a768ee9de169de9cdaa505d8a62f5485bae5c08599bfaea41f7edcc331`
(50,393,600 bytes). Installer:
`b0c297b71d67712257d77ef098c9c7b394de06c9b01a541715bc22de8b159f00`.
Public plugin ZIP:
`f47b37bfc4344f28044b58d115ef51ef62f145e73934e1d39125efd8435f49eb`.
The equivalent gameplay package with bounded read-only observation was
`65145c489d7cf2ffd929aa15235f5988c435f679b82ab6ae486577f9d3a4afc3`.
Historical C++ gameplay stayed OFF. Mega Park, loaded DLL and native 30 Hz were authenticated.

| Operation | Verified result | Remaining gate |
|---|---|---|
| Setup | Corrected menu handling reached genuine ground support on the first mount. | No runtime change needed for the earlier masked setup. |
| Wallplant | The corrected deadline admitted the original airborne-A request into the native queue. All 10,598 controller records retained, zero drops/overflow. | No physical plant/hold/rebound before native wipeout. Identify the first native execution refusal; queue admission is not gameplay acceptance. |
| Casper | Genuine one-truck Manual admitted the original X/Y sequence. Controlled entry and hold ran with a live balance meter; the final reported balance elapsed was 1.033 s. All 40 captured X/Y packets were masked from stock output. | Native owner observation became unavailable; the independent physical observer's owner check also failed. Continuation aborted. No three-second balance, exit, Ollie/Flip, landing or bank accepted. |
| Capture | Casper retained all 7,568 emitted controller records, zero drops/overflow. | Its physical sampler stopped at the owner-check failure; controller completeness does not make that physical trace complete. |
| Restoration | Normal close; original DLL, exact preferences, plugin metadata and score pack restored; experimental plugin inactive. All 232 rollback snapshots preserved. | Hardware lease revoked; no additional gameplay trial without a new causal finding. |

Closure SHA-256:
`18ac39d8af792972d2ee7143cbfc6b0a4dde219159d2b4f74fabe04fe9a1ea55`.
Independent final preservation:
`de8a4ebf74584a6a45b48a182b7385e20bffdca950092caf3c6c0d2948f4c473`.
Restored source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.

Next: compare the retained physical/input transitions with the existing native
contact executor and animation owner contracts. Distinguish the gameplay
ownership loss from the observer's consequent abort; do not relax either
mechanic's physical acceptance. Ground RT Switch alone remains deferred.

## Previous mandatory mechanic checkpoint — AC14, 2026-12-03

**Owner-playtest readiness: blocked. Wallplants and Casper remain mandatory.**

Native-tested source: `f4551ac117d1a8a1ceaf58fe7fb0dd09a0f6a09b`.
[Full CI 47127458201](https://github.com/notPho-Real/ReSkate/actions/runs/47127458201)
passed all required Windows, integration and packaging gates. Runtime artifact
`15738824232`; Deck artifact `15739517674`. DLL SHA-256:
`ee2ee7731fcbbffa8b9fd76b2d14f6e98084cffa5c840d680d06585d1a4dbcc9`
(50,393,088 bytes). Installer SHA-256:
`cf3383fa601bc6d6b19d1e17bb9af11da7296dcd3f2de6d5f892852fb2e8f305`.
Public plugin ZIP: `7faa91a2ec8f8869a0bf70648c331de7ad501871a2b3ca0e4f07ee31cd02cb46`.
AC14 used the same gameplay with bounded read-only observation:
`1901d7551cfaf96dbfc38f5c414ca4ee562cae812bae723de75166ed09ddbb2b`.
The historical C++ mode remained OFF; Mega Park and the native 30 Hz step were authenticated.

| Operation | Native evidence | Result / next action |
|---|---|---|
| Setup | First stock remount was masked by an inadvertently opened menu. Screenshot confirmed it; closing the menu and remounting at the retained position established native ground support. | Runner state mismatch corrected without a runtime rebuild or repeated teleport. |
| Wallplant | Native Ollie/AIR and fresh airborne A; 10,598/10,598 controller records, zero drops/overflow. Specific refusal: `original motion observation is unavailable`. | No plant/rebound accepted. The retained source step preceded A by 12 ms; Lua's edge+150 ms deadline exceeded the independent snapshot limit. The subsequent source correction caps both deadlines, leaving SDK geometry and ownership checks unchanged. |
| Casper | Original Manual preparation reached native one-truck support, but the program lost ownership before a valid balance-meter episode. All 10,598 controller records retained with zero drops/overflow. | Entry gate withheld X/Y. No Casper entry, sustained balance, continuation or bank accepted. Preserve the native revocation reason through the existing permission-gated status API before another focused trial. |
| Cleanup | Normal close; exact original DLL, preferences, score pack and plugin metadata restored. Experimental plugin archived and inactive; all 231 recovery snapshots preserved. | Independent preservation verified; hardware authority revoked. |

Closure SHA-256:
`54c4043629630e724e69b55a8d33e94b301c557c9c9d2c703ff8f3e4c67458eb`.
Final preservation SHA-256:
`ab053822d206ded4f0f5b2b73c1b84f55db4956bb9e4d71f1b5a1c7e501c576f`.
Restored source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.

The next source passes 75,946 production input-program checks, 425 Wallplant
input/receipt checks, composed Manual/Casper/Flip tests at 30/60/120 Hz and
20,724 package presentation/lifecycle checks. Changed plugin API/test objects
compile with warnings as errors. Windows compilation and native acceptance of
these subsequent changes are pending. This does not relax physical thresholds,
accept a model score as a native bank, or defer either mandatory mechanic.
Direct ground RT Switch remains the only agreed major mechanic deferral.

## Previous mandatory mechanic checkpoint — AC13

**Owner-playtest readiness: blocked. Wallplants and Casper are mandatory.**

Exact native-tested source: `c380bb883642cea2c83ff3874f81ae55ef06bb5e`.
[Full CI 47111569584](https://github.com/notPho-Real/ReSkate/actions/runs/47111569584)
passed, including Windows runtime/integration and experimental packaging.
Runtime artifact: `15726964869`; DLL SHA-256
`c6cbd74037da9548da48cc395732540219797b518179e2bfdf04938f3adcaaa7`
(50,390,528 bytes). Experimental installer SHA-256:
`911567e45ba45ecdeb58caea3c46bee74003090a0e73a98dd2baf230c5b1e774`.
Public plugin ZIP SHA-256:
`59e5970eb222b8fa8e7a584e21e3bc7c7a2759a72abb2c851f537d4588d63300`.
AC13 used that gameplay package plus bounded read-only observation
(`8c3b2a3af6eca5987e8de67ee2696c2efd4ce6b06e55287d1d2f09c31ae3768f`).
The historical C++ mode remained OFF.

| AC13 operation | Native result | Classification / next action |
|---|---|---|
| Initial Wallplant approach | All 10,598 input records retained; approach timed out before A | Runner assumed a faster approach. Recorded speed was about 4.6 m/s; corrected starting distance offline. |
| Corrected Wallplant approach | Both approach gates passed; native AIR201 observed; jump height reached 1.209 m. Fresh airborne A reached Lua, but no physical hold was admitted. All 10,598 records retained, zero drops/overflow. | Actual standalone contact request refusal: `owned native contact motion is unavailable`. Preserve the failing trace and expose the underlying queue rejection; no physical thresholds changed. |
| First Casper recipe | Plugin activated; runner rejected three guarded phases before gameplay | Harness allowed only two phases. Fixed its validator and error cleanup, preserving the total time bound. |
| Corrected Casper recipe | Native Manual support appeared; all 6,502 input records retained, zero drops/overflow. Feedback stopped before X/Y because a fresh balance-meter record was unavailable. | Observer prerequisite failure, not a demonstrated Casper animation failure. Seed refusal on the first supported step is insufficient evidence of a lasting pose defect. Require fresh meter admission before feedback/entry, then evaluate Casper. |
| Session cleanup | Normal close succeeded after closing the plugin menu; exact prior DLL, preferences, score pack and plugin metadata restored. All 229 rollback snapshots preserved. | Experimental package archived and inactive; hardware authority revoked before the separate Switch handoff. |

Private AC13 closure SHA-256:
`d411bc7ebe725ef602dc991acc59fe82ea2719b73ffd4f56d85500bcfb9db2be`.
Independent final preservation receipt:
`2a53240ec480e98435d9339c7158f754e6081e231bfba490510c38fb4af24ef1`.
Restored DLL SHA-256:
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`
(source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`).
Raw captures remain private; no game assets or local paths are published here.

The contact API now preserves the native queue's specific refusal through its
existing permission boundary. Ownership, expiry and physical admission predicates
are unchanged. Focused host validation passes 75,898 production input-program
checks and 47 actual controlled-player bridge checks. Changed API/test objects
compile with warnings as errors. The updated runtime still requires Windows
compilation; these checks do not resolve or accept Wallplant gameplay.

The previous generated controlled-player fixture defect is fixed. The exact
`c380bb88` full run passed; the earlier intermittent crash-fixture cause remains
unestablished. It is not a current failing gate on that compiled candidate.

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

Focused host checks pass for native contacts (including missing capability
fingerprints), the unified program, original callback routing, physical hold/
release/combo, unchanged animation and existing Wallplant/Casper Luau replays.
The geometry bridge passes 104,547 checks under address/undefined sanitizers.
These tests cannot establish real physical execution or native banking.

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

Follow-up source fixes idle Casper journal cursors: X/Y/LT/RT now advance through
the common inspected prefix, so unrelated steering cannot falsely expire an
idle reader. Quick-input tests and a 1,200-event unrelated-history replay pass.

Native chooser/contact-reconstruction authority now resides in the generic
contact_motion header. Historical Wallplant adapters use the same predicates;
physical transaction, hold, runtime and callback suites pass. This does not yet
connect the standalone Wallplant plant/rebound actuator.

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

Updated 2026-12-03 (Pacific). Alternative control and gameplay system for ReSkate.
This migration branch is experimental; the owner candidate must include Luau gameplay.
The validated 840c245b integration remains preserved independently.

## Latest compiled dependency checkpoint

The latest verified green dependency source is
**5bdfd0a1cbe9667447c1572b4af180eebcea9ed5**, all required jobs passed in
[CI 47084351732](https://github.com/notPho-Real/ReSkate/actions/runs/47084351732).
Runtime artifact **15709237895**, Deck artifact **15708448933**.
DLL SHA256 **2fcb122b2aa80f3e24ead5b75b8e3d33c7384773e8344f682e452a3dae999619**
(50,283,520 bytes); installer SHA256
**24e5656aea23ea5957ad37fbbef07a9c8336f4077f07abc5aaf89938083a4df2**.
Source/DLL and embedded installer identity checks passed. It was not installed
or native-tested. Subsequent prepared-contact source changes are not in this DLL.

Earlier retained dependency:

The composed Casper source **7ea93b4a3193ee32f24770c6ec63929f30c29749**
passed all required jobs in
[CI 47068296505](https://github.com/notPho-Real/ReSkate/actions/runs/47068296505),
including Windows preflight/full integration and installer verification.
Runtime artifact **15702851336**, Deck artifact **15701399802**.
DLL SHA256 **7f4dfff2a97ec0f76af96d051256936a7b42426cfc790ab2a393aa93590aaeb1**
(50,263,552 bytes); installer SHA256
**b9ca0be50ac87e999d191209a5b2f64a0a27fb20a9eee285b4df5b7d31e4940c**.
Downloaded archive digests, source/run metadata and embedded installer DLL all
match. Neither artifact was installed or native-tested. Follow-up source
39cb9a9e and the generic surface-query extraction are not in this DLL.
AC12 remains the latest native-tested standalone pairing; owner readiness is false.

## Corrected integration failures

Surface-query source 97726c86 failed full
[CI 47077805654](https://github.com/notPho-Real/ReSkate/actions/runs/47077805654).
Windows preflight passed, but full runtime compilation exposed two stale
forward declarations of the extracted contact proof. They now alias the shared
native proof. The original-AIR scope fixture also shadowed a global helper under
MSVC /W4 /WX; its local name is corrected without weakening warnings.
The full integration run passed 173 tests; the missing scope executable could
not run. No qualified DLL or installer was produced from that failed run.

The existing Wallplant test now compiles the real public/native header order
(the Windows client header is checked on Windows). The corrected scope and
Wallplant suites pass locally. Hold/authority source 78e309d2 and these compile
corrections are included in source 5bdfd0a1 and
[CI 47084351732](https://github.com/notPho-Real/ReSkate/actions/runs/47084351732),
passed all required jobs, including full Windows integration and Deck installer
verification. The subsequent response-helper and preparation-bridge changes
are not in that DLL. Exact-candidate native Wallplant/Casper acceptance remains
outstanding; a green build does not close those gates.

## Retained compiled dependency checkpoints

Commit 518474bb1a049aa1a05c326d9ca17791d86e4d80 passed full
[CI 47047880665](https://github.com/notPho-Real/ReSkate/actions/runs/47047880665):
177 Windows preflight and all 174 integration tests, Linux integration, targeted
checks and Deck packaging. Runtime artifact 15693651223; Deck artifact 15693551561.
DLL SHA256 82cb7d40802c4ffe10c68f9208cccab7a5c9fa3cebb83994ceb91ff03e972a7d
(50,200,576 bytes). Installer SHA256
cffe60b5cdd53ae6790b842cd0e012adb252cff4db24ee835b22baf6a520e979.
Exact runtime, embedded installer DLL and 805 gameplay-fingerprint inputs verified;
fingerprint 57c7212f077658336b22e8227c18211bec84b35d2bda3ed9a64bd1917c1b2891.
The gameplay fingerprint is not a whole-source identity; exact Git/DLL identities
also apply. Provenance is integration-built, not owner-accepted. No installation
or native trial was performed. AC12 remains the latest native-tested pairing.

The real Windows host executed the Casper body/board pose parity fixture
successfully. This qualifies pose construction and the generic animation
dependencies offline, not physical Casper execution. Pivot/trigger-lifetime
source 64dafedbe24a72c6c121f0096931e03a04984d34 is in
[CI 47053457504](https://github.com/notPho-Real/ReSkate/actions/runs/47053457504);
all required jobs now pass, including full Windows integration and Deck packaging.
That later build has not been installed or native-tested. Live-pose preparation
source 7f408d484c6293e542c0c3ea1cd4d58feacede91 is in
[CI 47057896991](https://github.com/notPho-Real/ReSkate/actions/runs/47057896991);
Windows preflight passed; full integration failed because the controlled-clip
fixture lacked the new can_play stub. Supported-resistance source a5ad88fc also
failed CI 47061420054: the callback fixture lacked its resistance dispatch seam.
Both fixture omissions are corrected and their extracted-production tests pass
locally. Neither failed run produced a qualified installable candidate.
The corrected composed Casper build subsequently passed; its exact identities
are recorded in the current compiled checkpoint above.

The next Wallplant dependency corrects an observation gap: the shared original
contact feed previously discarded AIR publications. It now exposes completed
AIR contacts with original before/after velocity, preserving same-thread,
owner/state/serial/age checks. Riding retains its existing cross-worker contract;
AIR cannot borrow that exception. Seven affected native-contact, control and
Luau ramp/landing/takeoff/Wallplant suites pass. These facts authorize no
collision suppression or physical plant by themselves.

## Mandatory mechanic connection checkpoint

The package allowlist and manifest correction is published as 26958a18. The
development ZIP includes all staged Wallplant/Casper modules and their animation
permission; it is not an owner candidate.

Casper's existing X→Y entry/return and X→X Flip policies now read and claim the
shared native input journal. Original sequence order, balance episode, owner,
contact/action identity and 300/200 ms windows are retained. Original presses
retire across phase changes, cancellation and lost history. Focused actual-Luau
checks cover 30/60/120 Hz polling, quick input and refused claims. This selector
is staged until the physical coordinator is connected; it grants no animation,
support, movement or scoring by itself.

The standalone Pivot selector now runs in Luau. It submits the exact original
RT sequence, original direction and physical balance episode to the existing
native turn actuator; the competing automatic balanced-RT rule is removed.
Production replay passes Manual, both Pivot directions, successor support,
Ollie/Flip and OFF. Permission/parser fixtures compile locally; Windows and
exact-candidate native acceptance remain pending.

Casper's preheld-trigger veto and held rotation remainder through exit are now
Luau policy, with original-input/phase regressions. The generic SDK now has a caller-declared, briefly leased supported-input
reservation. Production replay verifies that an original same-episode prefix can
protect the conflicting terminal while Lua claims both edges. Ordinary Y,
partial claims, expiry, conflicts, stance/owner changes and unload still retire
the reservation. All 74,955 production control checks pass, including the new
30/60/120 Hz cases; API and host fixtures compile with warnings as errors.
This subsequent source awaits Windows execution. The live Casper coordinator
must lease readiness only after its pose/player and physical services are ready.
The staged Casper coordinator must also run before Pivot dispatch and preserve
one contextual owner. The native support/drag and scoring connections remain
required. Wallplant still needs its geometry/hold/rebound service connection.
Both remain mandatory enabled native acceptance gates, with the old mode OFF.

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
The actual plugin now prepares these resources during genuine supported Manual,
and stop/map/owner cleanup releases them. It does not enable the X/Y reservation
or begin playback until the physical phase coordinator is connected.
Physical drag/scoring and phase dispatch remain to connect; Wallplant's
query/plant/rebound path also remains mandatory.

## Supported drag connection

The SDK now leases bounded scalar resistance on an independently supported
balance input/episode. The existing post-velocity physics callback evaluates
caller-selected coefficients against current body velocities. Collision loss
is credited once; no Lua callback writes a delayed velocity or changes heading.
Original-step deduplication, support/action/owner changes, lease expiry,
failed publication and OFF retire execution. No balance duration is imposed.

Production replay passes at 30/60/120 Hz; the retained drag comparison passes
2,304 intervals across four friction values and four starting speeds. The API
and real-host permission-denial fixtures compile with warnings as errors;
Windows execution and exact-DLL native observation remain pending. The retained
mode delegates only its scalar budget to the extracted helper; its policy is
unchanged. Casper's live phase/scoring caller remains to connect; the surface connection is described below.

Casper phase cancellation also retains failed native ticket/cache releases,
blocks fresh playback, and retries cleanup without losing the original owner.
Actual Luau regression and existing phase parity pass.

Wallplant query/plant/rebound and Casper remain mandatory standalone native
acceptance gates. This is a dependency checkpoint, not an owner-ready package.

## Current development connection

Latest native-tested runtime: f616d7eb86a2db8da9a9b754ba8bc303bcd80017 (AC12 below).
The preceding AC11 development pairing is retained here for comparison:
Development [CI 47019573494](https://github.com/notPho-Real/ReSkate/actions/runs/47019573494)
passed runtime compilation, 177 Windows preflight tests, targeted/portable checks
and Deck packaging. This is a development build, not a full integration gate.

| Component | Identity |
| --- | --- |
| Runtime artifact | 15678943624 |
| DLL | 50,164,736 bytes; SHA256 22958f116be52d4a19d97781a0e4a994c718712b8d83dd9a5694a7ac3c126d7b |
| Deck artifact | 15679428358 |
| Installer | SHA256 2c3e9a0d844738f566b68be8241115ece40b14e416421fa8bbe213fa76fa1a5a |
| Tested Luau source | 5a9831229db0dd4eec0741e5eb334b22521bac6a |
| Tested Luau package | 29 files; SHA256 0183afb64f7aec46ecc83ee6ead97f022d3ad487fc4847615f5a4b2c04facff0 |
| Gameplay source fingerprint | afb92bf2bfb24475973c9d2cbba3a530e7590d7c29c6986329f41ff32cf5172d |

The installer contains the exact DLL; all 804 source fingerprint inputs were
checked. The activation-isolation package remains unchanged from AC08/AC09.
The accepted updater remains unchanged.

**Owner-ready: no.** AC12 below supersedes AC11 for standalone acquisition,
supported push, native Ollie and immediate ascending Kickflip. Historical P50/P51 and AC01–AC03
acceptance remains on its exact preserved candidates, not this Luau package.
Wallplants and Casper are mandatory owner-playtest and initial public POC gates:
migrated, enabled and native-tested with historical C++ mode OFF. Direct grounded
RT Switch alone remains deferred.

## AC12: standalone ascending Kickflip accepted

Runtime f616d7eb86a2db8da9a9b754ba8bc303bcd80017 passed full
[CI 47030022816](https://github.com/notPho-Real/ReSkate/actions/runs/47030022816):
177 Windows preflight and all 173 integration tests, portable checks and packaging.
Runtime artifact 15685334205; Deck artifact 15686112517.
DLL SHA256: 65345dc0feb806186b634abf25117b83a3981292c71bbb42fa082ce4b169a57f
(50,167,808 bytes).
Installer SHA256: 9844fc176f6eeb946444dc4a27bcb435771dd034ea194c36511170fdedf0a9b8.

AC12 used the same activation package with bounded read-only program tracing:
SHA256 8c523fd2941467eb0b3c8a300b569f8deeed91691d61e98bed3b4e593e06d80c.
Historical C++ gameplay stayed OFF. Exact loaded DLL, native Mega Park descriptor,
supported push, normal plugin approval and both 30 Hz clocks passed.

Original X arrived 32 ms after A release. The receipt retains X across a missing
action-correlation publication, then reports request, intent and actor initialization.
The native evaluator selected Kickflip ID 2. Independent physical samples show
approximately 360 degrees of continuous projected board roll, four inverted-board
samples while still ascending, approximately 1.038 m rise and supported landing.
All 6,361 controller events were produced, drained and retained without drops,
overflow or ordinal gaps.

No ownership loss appears in the continuous gameplay log or the pre-menu tail.
The nil status and stop message occur only in the final post-menu log. This does
not prove whether opening the menu or subsequent test-controller teardown caused
cancellation; neither is evidence of loss during the accepted line. The native
HUD showed 75 points, but authoritative combo banking remains a separate gate.

Exact Core 7c2cd257 / DLL 02a21a49, raw profile database/WAL/SHM, settings,
receipt, launcher, plugin metadata/absence and score pack are restored; all
224 rollback sets remain intact. A stale 222-set assertion in the read-only final
observer was corrected to the authenticated inventory; restoration itself passed
on its first attempt. Independent verification passed, both processes are stopped,
and the hardware lease is revoked. Closure SHA256:
bcab343c19ffbf472cffea98c1f3c5539d59a4ad0a3a3c78d8f594d21f679783.

This accepts activation, push, Ollie and ascending Kickflip on this exact pairing.
It does not accept the complete owner candidate: mandatory Wallplant and Casper
physical connections and remaining standalone gameplay regressions are unfinished.

## AC11: native launch restored; follow-up ordering correction

Exact loaded DLL, normal plugin approval, native custom-map identity, supported
ground setup and both 30 Hz clocks passed with historical C++ gameplay OFF.
All 6,359 controller events were produced, drained and retained with contiguous
ordinals, zero drops and no overflow. A held approximately 250 ms and X arrived
32 ms after release. Unlike AC10, the final controller packets now carry the
native crouch and pop stick endpoints.

Independent physical samples show 100 → 103 → 200 → 201 → 100, positive vertical
velocity, approximately 1.115 m of vertical rise and supported return. Native
selection reports Ollie identity 1; no Kickflip identity 2 was observed. The HUD
shows Ollie and five points, but this does not establish authoritative combo
banking. A later input-ownership loss message also remains to attribute; it must
not be dismissed as menu cleanup without aligned timing evidence.

The fully published native departure sequence passes production replay. Adding
a temporary action-correlation gap or publication-before-listener ordering
reproduces a separate dispatch defect: a valid original X was consumed before
the owned launch listener could validate AIR. The correction retains that
unconsumed footprint until existing native continuity checks catch up. It
neither renews expiry nor permits execution with missing observations. Ordinary
and Nollie identities and an owner-replacement negative control pass. This
proves the ordering defect offline; AC11 lacks the internal program receipt
needed to establish that it caused this particular native failure.

Seven focused control/observer/native-request and actual-Luau suites pass.
Consolidated CI 47028919600 reached Windows preflight but rejected two replay
locals shadowing earlier fixture variables under /W4 /WX. Their names are
corrected without runtime changes; the corrected fixture still passes 74,594
production checks. Replacement full CI 47030022816 passes all 173 integration
tests; AC12 confirms the native correction below.
Exact-candidate native ascending Flip and continuing ownership remain required.
Do not rerun the unchanged candidate merely to obtain the same failure.

The worker returned intact plain JSON; the caller incorrectly selected envelope
decoding. Offline strict decoding recovered the original receipt and screenshot
without repeating input. This was an observation transport mismatch, not capture
loss or a gameplay result.

Normal close, first rollback and independent preservation checks passed:
exact Core 7c2cd257 / DLL 02a21a49, raw profile database/WAL/SHM, launcher
settings/receipt, plugin metadata and score pack restored; all 222 rollback sets
preserved. Both processes are stopped and the hardware lease is revoked.
Closure SHA256:
76f47323022483fad47355d1f47cc6f39dc2374007b93c21e5e1c4fda8aee6ca.

## Mandatory package contents

The package allowlist now includes Wallplant policy and all Casper balance,
phase, motion and pose modules. The standalone manifest declares the existing
animation permission, and the shipped-manifest host fixture checks access.
Native activation is already resolved; these mechanics remain unconnected while
physical migration proceeds, not deferred from the deliverable. No owner-ready
package is claimed from source inclusion.

## Current pose-migration qualification

Luau pose source 518474bb1a049aa1a05c326d9ca17791d86e4d80 is published; full
[CI 47047880665](https://github.com/notPho-Real/ReSkate/actions/runs/47047880665)
is running. This includes the real host comparison of the shipped Casper pose
module against the retained authoring implementation. No candidate acceptance
is inferred until that comparison and the physical connection are complete.

## Native contact hold migration checkpoint

The existing physical hold/return continuity now lives in the generic native
`ContactHoldContinuity` helper. The Wallplant wrapper still supplies its accepted
160 ms duration and preserves its complete command. Native owner, original-step,
stance/selection, contact-to-AIR generations, release grace and cancellation
checks are unchanged. The helper admits neither input nor geometry or physical
writes. Retained hold, runtime, combo, controller-publication and Luau-policy
fixtures pass. The plugin query/plant/rebound connection is still required.

The native articulated-target composition used by Wallplants now delegates to
shared orientation-target helpers: coherent target/inverse rebasing, independently
bounded body-reference conversion and prepared drive-target matching. Existing
validators, origin handling, angle limits, numerical correction and failure
outputs are unchanged. The actual production-wrapper/controller regression passes.
This is an internal execution dependency, not a new script writer or migrated
Wallplant acceptance; the permission-bound query/plant/rebound connection remains.
It is subsequent to the 518474bb build and will be batched into the next compiled
native connection rather than triggering another full build alone.

## Casper Luau and native-pose checkpoint

Luau phase migration is committed in 6ede32256c9ec8697462f8cf5805d426ae23e3c2.
All 5,040 admission/material/drag/selection and 8,820 original-step phase
comparisons pass. The Luau coordinator also preserves the existing supported
hold when native exit-clip preparation refuses or throws, matching the retained
C++ exception boundary. Focused actual-Luau regressions pass without a runtime
rebuild or another hardware trial. Six-second holds remain supported; three seconds is only the
acceptance minimum.

The generic snapshot API now exposes the existing fresh pre-override native
pose as an ordinary cached clip with independent animation/physics receipts.
It validates complete owner continuity, freshness and finite body/board data,
uses the existing animation permission and budgets, and takes no playback or
recording slot. The extended actual-production bridge passes 43 checks; API and
host-fixture compilation passes with warnings as errors. Full Windows host
execution passed in 47041350840. This is a dependency, not Casper gameplay acceptance.

The existing authored pose controls are also generated into casper_motion.lua
by the same bounded motion-data compiler. All 238 binary32 scalar values match
the retained compiled C++ tables in the actual Luau VM; all three generator tests
pass and the historical C++ output is unchanged. No new motion or game asset is
introduced. This migrates data, not live pose solving or physical support.

The existing animation sampler now exposes placement-relative native rig
composition for the pose policy, without duplicating the skeleton in Luau or
changing recorded root data. API and host-fixture compilation passes; Windows
fixture execution is pending for this subsequent dependency. The running
9746b73f build does not include this later sampler addition.

The next authoring dependency exposes the existing two-bone reach, support-height
fit, composed turns and phase baker through bounded `animation.solve` and
`animation.bake` operations. Placement and limb lengths remain protected; both
use the existing animation permission and clip cache. Production/API and actual
host fixtures compile with warnings as errors. Host execution and the new
runtime build remain pending; this is not live Casper or physical acceptance.

The actual Casper pose/key construction now lives in casper_pose.lua: physical
foot ordering, existing targets, entry, linear balance range, reverse return and
flip exit. It calls native rig sampling, limb/support solving and phase baking;
root placement and original authored controls remain protected. The module loads
in the actual Luau VM. Host comparison against retained clips across both foot
orders and anatomical sizes is compiled but execution remains pending. This is
not yet connected to the live balance/input path or native-tested. The retained
Casper authoring and Animation Studio suites also pass after the backward-compatible
baker extension. The complete dependency/policy batch now requests full integration
qualification; these later changes are not in the green 9746b73f DLL.

Next connections remain seed freshness, physical balance/drag and native
scoring for Casper, plus physical query/plant/hold/rebound for Wallplants. Both
must run in the standalone plugin with historical C++ mode OFF before owner testing.

## Controlled animation migration dependency

The SDK now exposes its existing bounded clip player to Luau with exact
owner-scoped tickets, native 150 ms expiry, continuous phase replacement and
read-only renderer receipts. It borrows only an idle player and preserves newer
external playback during stale cancellation. Stop/unload and throwdown
exclusion are covered by the actual production bridge replay: 21 checks pass.
Full Windows compilation passed in CI 47032351722 on 2bd1eda7. The production
bridge test passed; 173 of 174 integration tests passed. The host fixture failed
because its shortened test clip retained only one sample. The fixture now includes
an intermediate sample, preserving the existing minimum-two-frame trim contract.
This is a test-data correction; runtime source is unchanged. Development
CI 47038170242 passed on 5ad94f9dbd31adaf2bd7288ce5735ea74dd1aff7:
runtime compilation, 177 Windows preflight tests, targeted/macOS/Linux checks
and Deck packaging. It skipped full integration tests and release eligibility;
the corrected host fixture still needs that gate. Runtime artifact 15688104156
and Deck artifact 15688435207 are development outputs, not owner candidates.

The new snapshot and generic native contact-continuity changes are batched in
9746b73f5f9b69d3e4a1b64bfe7888e20159ecbe, full integration CI 47041350840.
Runtime compilation, targeted and portable checks, all 174 Windows integration
tests and packaging passed. Exact artifact receipts are recorded above. No
hardware trial is needed for this extraction alone.

The preserved 5ad94f9d development DLL is 50,177,536 bytes, SHA256
729d071293ab6e2e32802d0c44d262d293755a917df490615615914c2b139d31.
Installer SHA256: 85fb80073faf06b888a313d43aa7b55e8de3e13ef142ef22a395e3a367d678e5.
Archive hashes, source provenance, all 804 gameplay-fingerprint inputs and
embedded installer DLL equality are independently verified. This build is
not installed or native-accepted; AC12 remains the latest native-tested pairing.

Casper branch selection is now in Luau too: Manual entry, held flip exit and
direct return preserve the retained branch/context/generation checks. The actual
C++ state machine supplies 720 additional comparisons, including unavailable
playback and missing clips; all 5,040 admission/material/drag/selection checks
pass. Selection itself neither claims input nor credits a completed trick.

The Luau phase coordinator now preserves entry, indefinite held balance, flip
exit and direct return using the existing SDK controlled clip player. Its 8,820
original-step comparisons against the retained state machine pass at 30/60/120 Hz,
including six-second holds, range motion, spin, renderer acknowledgment delays,
owner/support loss and duplicate-step rejection. Exit credit requires a renderer
receipt for the current phase; a request alone earns no credit. Cleanup releases
only its owned ticket and generated joined clip. These are offline phase results,
not physical Casper or native scoring acceptance.

This does not enable Casper by itself. Live pose authoring, the physical
balance/drag connection and native scoring continuation remain required.
Wallplant contact/hold/rebound connection also remains required. Both are
mandatory release gates, with the historical C++ implementation disabled.

The activation correction stays pinned separately to f616d7eb86a2db8da9a9b754ba8bc303bcd80017,
full integration CI 47030022816. Targeted, macOS, Linux and Linux integration
checks, Windows preflight, all 173 integration tests and packaging passed.
AC12 above supplies exact-candidate ascending Flip evidence using the prepared
read-only diagnostic.

## AC10: complete capture; push-to-launch admission isolated

Normal plugin approval, exact loaded DLL, native Mega Park identity, mounted
support and both 30 Hz clocks passed with historical C++ gameplay OFF. Supported
pushing reached 4.00 m/s before A. All 6,361 controller events were produced,
drained and retained with contiguous ordinals, zero drops and no overflow.
The continuous rotation-aware reader corrected AC09's retention gap.

Original A was held for approximately 250 ms; X followed release by approximately
32 ms. The plugin masked both buttons but emitted no launch right-stick output.
All 292 physical samples remained state 100 at ground height; there is no native
Ollie or Flip acceptance. The retained acquisition log has no stop during the
gameplay interval. The ownership-loss message appears after menu reopening.

At A, native pushing was still active, but the last returned push X was about
192 ms earlier. Production launch admission incorrectly used the 100 ms output
lease as the lifetime of that native push. The new actual-production fixture
reproduces this rejection before the correction.

The follow-up keeps the output lease unchanged. Only original native physics
publications can retain delivered push ownership, within the existing 200 ms
contact-recovery bound. This admits interruption of a continuous owned push
without emitting additional X or fabricating a new A edge. Unowned, expired,
conflicting-stick and interrupted-state cases still refuse admission. Ordinary
and Nollie selections pass at 30/60/120 Hz, including an ongoing push beyond the
output lease. Eleven focused input/ownership and actual-Luau suites pass.
Development CI 47018643865 passed targeted Windows and portable checks, but
Windows preflight rejected a shadowed local name in the new regression fixture
under /W4 /WX. The test-only name is corrected; runtime behavior is unchanged.
Windows compilation passed on da36a698; AC11 confirms the native launch correction above.

AC10 closed and restored exact Core 7c2cd257 / DLL 02a21a49, raw profile
database/WAL/SHM, launcher settings/receipt, plugin metadata and score pack.
All 220 rollback sets were independently verified. Two cleanup-only defects
were retained separately: the open overlay intercepted the first normal-close
request; the rollback worker omitted its newly created snapshot from the expected
inventory and refused before restoration writes. Closing the observed overlay
and correcting the exact inventory completed cleanup. Neither is gameplay
acceptance or grounds to loosen restoration checks.

Closure SHA256:
3c599f1b55578e9d2086e32392190ceb70e518e4158c394e4b06fbe4854bccab.
The hardware lease is revoked; the Switch diagnostic is queued between Core
sessions. Next: validate the push handoff correction, then complete mandatory
physical Wallplant and Casper SDK connections.

## Mandatory migration checkpoint

The activation candidate remains pinned to da36a698e74865fdcefe11d333ac7e797b7423c1,
development CI 47019573494. Its 177 Windows preflight tests and targeted/portable
checks, runtime compilation and Deck packaging pass. Subsequent migration source is
separate from that candidate and has not been native-tested.

Wallplant physical target origin composition now lives in the existing generic
orientation helper. The retained native wrapper keeps all admission checks and
uses the same calculation. Its production regression passes, including rigid
scene rotation/translation invariants; this does not connect the Luau policy.

Casper now owns its per-step drag selection in Luau as well as support/material
policy. The retained C++ comparison covers 30/60/120 Hz, materials, fast arrivals,
native slowdown, stops and invalid/interrupted steps: 4,320 comparisons pass.
It grants no native write, scoring or animation receipt. Physical execution and
both mandatory standalone feature acceptance gates remain unfinished.

A generic `animation.join` API exposes the existing phase-join helper under
`skater.animation`, preserving the clip quota and starting no playback. The
plugin fixture adds continuity, board, quota and permission-denial cases; their
full plugin-fixture execution passed in full CI 47030022816. Earlier development CI 47023237977 on
34a3552147576709423ac7a7dd28871496e26232 passed runtime compilation, 177 preflight
tests and packaging; that preflight does not execute the full plugin fixture.
The follow-up also rejects a destination clip whose timeline starts after zero,
with a synthetic fixture. Both changed translation units compile locally.
Local full-plugin linking is blocked in
unchanged console code by missing floating-point `std::from_chars` support.
This is a build-tool limitation, not a native gameplay result.

## AC09: native push restored; ownership and capture failures isolated

Normal approval, Mega Park identity, exact loaded DLL, mounted support and both
30 Hz clocks passed with historical C++ gameplay OFF. All 296 native samples
authenticated the unbound IsGrabbing default as false. Neutral then forward input
produced supported movement at 4.98 m/s before A, confirming the native-default
admission correction. Original/final controller packets show the push output.

All scheduled A/X inputs were delivered, but no airborne state was observed.
The plugin logged loss of native input ownership before any menu reopening.
The retained samples kept one rider identity. At the first packet reverting to
stock output, the poll crossed a physics publication boundary. This supports
investigating transport timing; it does not independently identify every internal
cancellation predicate or prove that the launch actuator was admitted.

The production observer regression reproduces a concrete race: the controller
timestamp precedes the latest frame by 1 ms, so the old transport check rejects
the unchanged owner. It fails before the correction. The corrected paired read
checks transport freshness under the observer lock at read time while action
correlation retains the original physical timestamp. Future action frames remain
unavailable; the 150 ms limits, owner/bail boundaries and input journal are
unchanged. Eleven focused ownership, input and Luau suites pass. Exact-candidate
Windows compilation passed on da36a698; AC11 confirms the native launch correction above.

Capture produced/drained 6,361 events with zero drops and complete=true, but the
reader retained only 5,812: ordinals 912–1460 are missing during the blocking
movement operation. The later A/X and ownership-loss boundary is retained.
This is a log-draining defect, not a lossless capture or proof of dropped native
controller input. Correct the runner independently; do not relax completeness.

AC09 closed normally. Exact Core 7c2cd257 / DLL 02a21a49, launcher settings/receipt,
raw profile database/WAL/SHM, plugin metadata and score pack were restored and
independently checked. All 219 rollback snapshots remain intact. Game and launcher
are stopped; the lease is revoked. Closure SHA256:
01bfc831137a00d5632360f4a50d5e7a69d48df409eb166f33543e3b544393ff.

Next: validate the ownership correction with a continuously drained controller
capture; then complete the mandatory physical Wallplant and Casper SDK connections.

## Mandatory Wallplant and Casper completion

AC12 resolved the activation blocker. Continue migrating existing wallplant
qualification/selection and Casper selection/balance/presentation into Luau.
Reuse authenticated native contact, geometry, trajectory, planted hold/rebound,
animation, physical pose and balance ownership through generic SDK interfaces.
Preserve existing controls, timing, map-independent eligibility, scoring and
the single input/animation owner. Historical source and native evidence remain
intact; neither mechanic is replaced with a cosmetic pose or generic impulse.

The actual standalone package must demonstrate wallplant entry, physical plant,
rebound, airborne trick and combo continuation; Casper entry, sustained
controllable physical balance, exit and trick/Manual continuation. Both require
native combo/scoring evidence, conflicting-action cancellation and stock
restoration with historical C++ mode disabled. Direct ground RT Switch is the
only agreed major-mechanic deferral. No owner-ready package may omit either.

## Wallplant migration checkpoint

The Luau qualification/response policy now mirrors retained C++ decisions in
8,870 comparisons: rotated/translated fixtures, original input expiry and
generation mismatches, clearance/approach boundaries, outward solver response,
repeat separation, cancellation and 64-bit identities above Luau's exact
integer range. Binary32 response arithmetic retains the original trajectory.

This module is not wired into gameplay or included in the activation-isolation
ZIP yet. The existing native geometry admission, single-use transaction, planted
hold/rebound and cancellation must be exposed through the generic ownership
service and connected before native acceptance. No native mechanism or accepted
C++ baseline changed.

Casper's Luau physical-balance admission and material-drag selection now match
the retained C++ rules in 1,080 comparisons. They preserve Manual/Nose support,
stance/push exclusion, original observation age and same-step material ownership.
This is also an unconnected component: trick selection, owned native animation,
physical pose execution, balance presentation and combo scoring still require
integration and native testing. Both full migrations remain mandatory.

## AC08: native acquisition confirmed; push admission correction

Runtime 37f8140f / DLL e1a885a8 (full identity above) was paired with plugin
5a9831229db0dd4eec0741e5eb334b22521bac6a, package SHA256
0183afb64f7aec46ecc83ee6ead97f022d3ad487fc4847615f5a4b2c04facff0.
Normal approval, native map/owner verification, supported ground and both 30 Hz
physics clocks passed. The plugin emitted its successful acquisition receipt;
no stop was logged before menu reopening. The corrected forward-input trial
remained stationary across 121 physical samples, so A/X was withheld.

A separate controller-only capture, with gameplay translation OFF, retained
2,649 of 2,649 events with zero drops and complete=true. Forward input reached
slot 0 (150 records at left-Y 23998); slot 1 remained neutral. This rules out the
suspected slot mismatch. It does not establish push or trick execution.

The retained native observation has a zero binding key for IsGrabbing.
The generic gesture admission guard previously required an allocated property
cell. This revision reuses the SDK's authenticated native Boolean-default
contract for those exact GUID-authenticated action descriptors. Both true and
false defaults are preserved. Missing allocated cells, invalid bytes, changed
getter fingerprints and recycled identities still refuse admission; no rider
property is written. The production-reader fixture and existing action-owner
and actual-Luau regressions pass (five targeted suites). CI 47003922864 passed the portable and targeted checks, but Windows preflight
rejected two fixture globals shadowing extracted production locals under /WX.
This test-only follow-up renames those globals without changing runtime code;
Windows validation passed on dd005fc7; AC09 confirmed supported native push.
The separate ownership failure and incomplete log retention are recorded above.

AC08 closed normally and independently restored exact Core 7c2cd257 / DLL
02a21a49, profile database/WAL/SHM, settings/receipt, plugin metadata and score
pack. All 217 rollback sets remain intact; both processes are stopped and the
lease is revoked. Closure SHA256:
a4526396705205f8e6ede1a5fa389237ddb992de761a26283b637c1f78f8d909.

Wallplant and Casper migrations remain mandatory and unaccepted on the standalone
plugin. The separate Switch diagnostic is queued between Core hardware sessions.

## AC07: invalid push prerequisite identified; no gameplay failure inferred

AC07 paired the unchanged green 37f8140f DLL with plugin source
5dbd40234c659282e1bed78b1e4e90926e0df671, archive SHA256
aa1b32d1960f9b739a59d1a97d5063480907dab080dc053b021f74bd1b2a74cc.
Normal plugin approval, authenticated native setup and 30 Hz clocks passed.
Its 189 physical samples remained supported and stationary; A/X was withheld.

**The runner prerequisite was wrong.** The actual shipped `push.lua` first arms
on neutral and then requires forward/steering movement. Neutral explicitly
returns false. AC06/AC07 waited for automatic acceleration while supplying only
neutral, so neither trial establishes an auto-push defect. Existing actual-Luau
push parity tests confirm this contract; production movement is unchanged.
The next valid runner must supply neutral, then forward-stick input, retain that
physical delivery, and establish supported movement before testing A-release/X.

The new UI retained `native input ownership was lost` after menu reopening.
That observation alone cannot establish a preceding ownership defect: reopening
the menu legitimately cancels the program. AC07 also exposed a real reporting
bug in 5dbd4023: the logger arguments were reversed. Upstream requires
`reskate.log(message, level)`. This revision corrects that call and the entry-point
fixture. All three affected actual-Luau push/program/entry-point suites pass.
No native physics, input timing, support thresholds or runtime DLL changed.

Relevant logs from all three rotated files were retained privately. AC07 closed
normally and restored exact source 7c2cd257 / DLL 02a21a49 (full hash below),
profile database/WAL/SHM, settings/receipt, plugin metadata and score pack.
All 216 rollback sets remain intact, both processes are stopped and the lease
is revoked. Closure receipt SHA256:
bcd45f0e4e64ab93acd5a143d2c6166fb9d2730ae486006409272a4d69e0fd8e.

## AC06: activation observation and exact restoration

The exact runtime/package above loaded on the authenticated test map through
normal plugin permission approval. Initial setup refused before gameplay input
because Steam held outer Gamescope focus. A read-only observation identified the
existing Steam window; the bounded focus recovery then passed the original
strict checks. Native setup reached supported, stationary state 100 with both
physics clocks at 1/30 second. This was a runner prerequisite, not a gameplay
defect or reason to rebuild the runtime.

One Enable attempt produced no supported automatic push during a three-second
neutral observation. All 189 retained physical samples remained state 100;
maximum speed was 0.000151 m/s. The guard withheld A/X, so AC06 provides no Ollie,
ascending Flip, combo or bank acceptance. The page returned OFF without the
previous catalog error. The cause of the missing activation remains unresolved:
opening the menu itself cancels ownership, so the final OFF label does not
establish when or why the program stopped. No unchanged trial was repeated.

Offline review found a concrete reporting defect: returned policy/ownership
failures called cleanup while discarding the reason. The Luau correction retains
the first reason through cleanup and emits one normal plugin warning before the
page is reopened. A fresh successful Enable clears the old reason. Actual-Luau
program and entry-point tests pass for ownership loss, absent physics history,
history reset, input loss, no automatic reacquisition, and nonrepeating logging.
This plugin-only correction does not change native physics or require a DLL
rebuild. Its native result is still pending.

AC06 closed normally. Independent read-only preservation checks confirm the
exact original runtime, launcher settings/receipt, profile database/WAL/SHM,
plugin metadata, score pack and all 215 rollback sets. The experimental plugin
is archived outside the active Mods folder. Game and launcher are stopped;
the hardware lease is revoked.

| Restoration evidence | Identity |
| --- | --- |
| Restored Core source | 7c2cd2576b468baa6110f87058108fcf71fe6a6a |
| Restored DLL SHA256 | 02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6 |
| AC06 closure receipt SHA256 | 28c91c011208ce804a1a70b9d0c12c7955305dd4d195492d6d6721547aeab6f8 |

Next: correct the proven runner prerequisite on this same compiled runtime and
establish native launch/flip behavior, then complete migrated immediate
Flip, Manual/Pivot, grind, full vert combo/bank, natural-180 stance/camera and
OFF/unload/map/owner restoration. No further Switch investigation or catalog
expansion is part of Core work.

## AC05: first-enable catalog race and exact restoration

AC05 used runtime d8caf364f3a099cdb213d983caee1f23e5b7360a
(DLL SHA256 eeff33e52501a122a0f723eec8a19f951c87639f6db96b36681b5365d03b89a5)
and package SHA256 791ab16c60e058717e3259d529cebea7def8446bc0d928f0818194558a7ee74a on the authenticated test map.
The plugin loaded through the normal permission UI. Enable then failed with
`installed native gesture catalog is unavailable` before reserving input.
All 135 retained physical samples were native state 100; the trial showed stock
pushing, not a migrated Ollie or Kickflip. No gameplay acceptance is inferred.

The first causal divergence is the synchronous configure call immediately after
starting the existing asynchronous installed-asset loader. A null catalog was
treated as final failure before the loader completed. This is a demonstrated
activation defect, not evidence that the native flip actuator failed. The
display-gesture loader later logged 36 definitions in 138 ms; that log alone
does not prove completion of the separate strict execution catalog.

The correction exposes bounded `input.program_prepare()` readiness through the
existing permission-gated plugin API. Luau waits without acquiring a controller
or requesting an action; it configures once after readiness and input ownership.
OFF, unload and map replacement cancel pending enable. A completed load failure
requires a fresh Enable. There is no fixed sleep, synthetic successful request,
new loader or replacement input engine. Completion is read before the published
catalog so a concurrent successful publication cannot be mistaken for failure.

The actual Luau lifecycle suite passes loading/readiness/cancellation at
30/60/120 Hz. API and host-test translation units compile with warnings as errors;
host fixtures check each missing permission, all readiness states and no input
reservation. Windows runtime compilation subsequently passed in 37f8140f; AC06 above records
the remaining native activation obstacle. The unchanged failed candidate was not retried.

AC05 closed normally and restored the exact pre-session DLL, launcher settings,
installation receipt, profile database and plugin metadata. The experimental
package was archived in rollback storage; all 213 rollback sets remain intact.
Preferences and score pack are unchanged; both game and launcher are stopped,
and the hardware lease is revoked.

| Restoration evidence | Identity |
| --- | --- |
| Restored Core source | 7c2cd2576b468baa6110f87058108fcf71fe6a6a |
| Restored DLL SHA256 | 02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6 |
| AC05 closure receipt SHA256 | 6d2fdc623d3aa46dd7457e594acb978d43599efa09e1423bf7c5f8f3326f1484 |

Private physical captures and rollback receipts remain outside Git. Historical
P50/P51 and AC01–AC03 acceptance remains preserved on their exact candidates.

Follow-up ownership review identified a real migration mismatch: the launch
admission gate rejects an initializing flip or active grab, whereas native
left-stick steering may coexist with this program's own action. AIR steering now
uses a separate bounded internal admission check for the exact pending ticket or
independently authenticated owned grab. Ground preparation retains the original
launch gate. Directional grab selectors, foreign actors and missing native
properties still exclude spin; no extra actor is launched.

The corrected production service passes 73,700 checks, including a submitted
flip parent and trigger-only versus directional grabs. The actual native actor
admission implementation passes 44 checks, including foreign sessions/tickets,
missing properties and replaced animation blocks. The preceding source
166785f1bdc083ab2cd31f22fe5d3bcf981c34bd was submitted for full integration in
[46972711676](https://github.com/notPho-Real/ReSkate/actions/runs/46972711676);
it is not the corrected ownership candidate and has not been installed.
Its matching Luau archive SHA256 is
791ab16c60e058717e3259d529cebea7def8446bc0d928f0818194558a7ee74a.
The green d8caf364 runtime above contains this causal ownership correction.

The fixed Luau program now declares LB/RB preparation and airborne rotation
through bounded native left-stick mappings in the existing input engine.
Ground preparation emits no rotation; fresh AIR presses have no preparation
delay. Landing, expired preparation and ownership loss retire the original hold.
Opposed buttons and native action ownership cannot deliver two commands.
The source uses no additional physics writer, input hook or angular-velocity
override. Rejected edges cannot become delayed commands after a conflict clears.

The production input service passes 73,670 checks, including 30/60/120 Hz,
long holds, immediate AIR presses, strict preparation boundaries, rejected-edge
retirement, cancellation and complete stock-packet restoration. All four affected
actual-Luau suites pass. The API and included host fixture compile with warnings
as errors; the latter tests malformed declarations and independent permission
denial. Windows host execution now passes in d8caf364. Exact-candidate native
rotation/stance acceptance remains pending. This migration does not reopen the accepted historical baseline.


The activated package had an installation blocker: its original motion/contact
subscription requires both `events.physics` and `events.physics.geometry`, but
the manifest omitted them. Both are now declared. A host regression loads the
actual shipped manifest and Luau definition through the API parser, with six
missing-permission negative cases and unload cleanup. It compiles with warnings
as errors; Windows host execution now passes in d8caf364. The 19,387 actual-package
presentation/lifecycle checks pass. This is a package correction, not native
gameplay acceptance; the earlier package hash remains historical evidence.

Full run [46959917696](https://github.com/notPho-Real/ReSkate/actions/runs/46959917696)
now completed its Windows runtime build and complete integration tests
successfully. Its separate generated preflight-fixture failure was fixed in
`41cb4e9201625129de986bf2a18b9bee3c64a79e`.
Corrected development run
[46963412903](https://github.com/notPho-Real/ReSkate/actions/runs/46963412903)
completed successfully, including Windows runtime/preflight. Its source is
41cb4e9201625129de986bf2a18b9bee3c64a79e; Deck artifact 15652432089
has archive SHA256 8743587c096570b570777a2d6bc593b4c1ee59f1b4fe61992a0fbdac25d5f3c5.
No new Core candidate has been installed.


Full integration run [46954079161](https://github.com/notPho-Real/ReSkate/actions/runs/46954079161)
for `08032824abc783a6253d554c9e552b72ec5818d9` passed Linux integration,
Linux/macOS checks and targeted tests. Windows preflight exposed a second
generated fixture missing the shared body-publication header: the Manual
reservation consumer. Its generator now includes the actual helper. All six
variants compile, and all 12 focused execution/source-correspondence tests pass.
The full Windows build subsequently passed, including its integration tests;
the failed independent Windows preflight still prevents a green candidate.

The generic native AIR execution handoff is now implemented. An already claimed
physical input and completed, owned clearance ticket can queue one bounded
motion request. The existing post-velocity physics callback revalidates the
original owner, input, deadline and source motion, then uses the shared native
AIR preparation and body publisher. Query replacement/cancellation, session
replacement, OFF/focus loss and unload revoke pending work. Failure never
rearms the original input. A submitted receipt records native publication;
it does not claim physical adoption, a successful landing or score banking.

The Luau API and host tests compile with warnings as errors. Tests cover denial
of each of the six permissions, exact ticket identity, malformed numeric input
and invalid native receipts. Windows host execution is pending. The actual
production input service passes 70,127 checks, including foreign cancellation,
owner loss, conflicting input, expired geometry and at-most-once execution.
Shared motion rebase passes 5,218 strict ASan/UBSan body-motion checks, 10,696
vert checks and 603 AIR-execution checks; the three existing focused Luau
takeoff/program/clearance suites pass.

The native API/backend was published as
`1aaa1ab50a0fa5f6770da3290a85213378d1232a`; full integration
[46959917696](https://github.com/notPho-Real/ReSkate/actions/runs/46959917696)
passed policy, targeted, Linux/macOS and Linux integration. Windows preflight
found the generated physics-wrapper fixture lacked the new executor stub.
That fixture now compiles and verifies dispatch order, with 703 wrapper-order
checks and the existing 894 controller-route checks passing. The production
callback also explicitly yields to a qualified wallplant entry before its hold
is published; a planted entry and generic AIR submission cannot share a callback.
The full Windows build of the preceding source subsequently passed. Corrected
development runtime/preflight validation is required before installation.

The preceding standalone gameplay package is from
`57b8d9135a6a0cc41c830e1e514bc848d76d2950`. Its archive contains exactly 29
allowlisted files, 67,072 bytes; SHA256
`9c6bc1c76aef2363d289cf320034940bbd09570575d49c471c96d2ddb4cdc447`.
Each packaged file is independently hashed in its receipt. It is default OFF,
native-unverified and not owner-ready. Plugin-only publication deliberately
reused the running native build instead of rebuilding identical C++.


The Luau flight adapter now submits the completed query once, polls the owned
native receipt and reconciles it without replaying motion calculations against
a later client frame. Delayed receipt handling preserves newer AIR and landing
observations, their velocity and support history. Refusal retains natural
flight; neither refusal nor completion can replay the input. The existing
takeoff/program/clearance suites pass, including both triggers at 30/60/120 Hz
and new pending/refused/malformed/delayed receipt cases. The takeoff suite
reports 1,076,159 total policy/adapter checks, not native execution evidence.

The standalone package now activates this real Luau program through explicit
Enable/Disable controls. It starts OFF, waits for gameplay focus after Enable,
and cancels pending activation on map change/unload. The actual entry point and
program pass 19,387 presentation/lifecycle checks, including focus,
single-activation, OFF, owner loss and cleanup.
Packaging includes the complete required module closure and excludes tests and
private artifacts. This does not enable the historical C++ gameplay mode.

The next candidate validation gate is the exact compiled runtime and actual Luau
package in game, including native banking, compound combos, ordinary-180 stance,
steering and restoration. Wallplant/Casper policy migration remains unfinished
and disabled in this package, with development implementations preserved.
These mandatory features are not yet migrated or accepted; their unfinished
state blocks owner-playtest and initial public POC readiness. The new API/backend and Luau handoff have no native
acceptance yet. Dedicated grounded Switch remains independent and is not the
initial POC gate.


The generic skater-frame reader now accepts equal mirroring/preferred-mirroring
Boolean publications. The previous complementary-bit check rejected valid
Goofy frames. The integrated correction from `c97bc5a6` preserves Boolean-domain,
native context/export, owner and repeated-read checks; it does not interpret
a stance bit as physical foot placement. Core's 348 native-orientation checks
pass with strict warnings and ASan/UBSan. The Switch actuator and its separate
publication machinery are not included. Exact migrated native stance/steering
acceptance remains pending.


Source `ba827dd96317fab03d883f11682969b36d4cc9a3` exposes read-only
`input.program_clearance` through the existing input-program permissions plus
world query permissions. Each complete footprint binds to the caller's
session/epoch, original press and native step. Polling uses an opaque ticket.
Every call spends the existing logical-ray and native-cast budgets, including
failed calls. Closing ownership and original-deadline checks can revoke a
completed query. No input is consumed and no native action is authorized.

The Luau flight controller now connects to this API. It retains the existing
72-ray, .2-second immediate footprint and original 50 ms plan lifetime. Partial,
expired, obstructed or mismatched results cannot stage a plan. A completed
matching receipt stages geometry only; it does not release native flight,
submit AIR, renew the trigger or manufacture a takeoff. The original trigger
and session identity survive continuation across callbacks.

Verification: the three focused takeoff, composed-program and clearance CTest
suites pass with the actual Luau VM. The new connection exercises both triggers
and 30/60/120 Hz continuation, cancellation and malformed receipts. The API and
host-test translation units compile locally with warnings as errors; 104,117
production geometry/query checks pass with ASan/UBSan. Host tests cover all six
missing permissions, exact identities, malformed requests and shared budgets.
Windows host execution, runtime compilation and Deck packaging passed in
[CI 46927550052](https://github.com/notPho-Real/ReSkate/actions/runs/46927550052)
for `ba827dd96317fab03d883f11682969b36d4cc9a3`. Policy, targeted, Linux and macOS
checks also passed. Separate Linux integration and publication were skipped.
The Luau caller connection is published as `efbb807e99ad2b3a21e0a4bf218e2f741635f5b0`;
it changes no compiled runtime and passed the focused Luau tests.

| ba827dd9 archive | Artifact ID | Bytes | SHA256 |
|---|---:|---:|---|
| Deck installer | 15634110947 | 27,170,242 | `a54c078ef3b104dbf893f3bfb0c20dbae8ed0a4b31604f39796f888862056e94` |
| Runtime | 15633486799 | 26,926,349 | `62b804a8b7e9cb862fdacb56273bd7a4f59b14160f9f3e3f9669986af49c5094` |
| Launcher | 15634280415 | 3,229,393 | `8293692eb250b0aa03d1ed340b0a09e5f9756e4d9cac5c25aed3b426e51445c4` |

These are archive hashes, not extracted DLL identities or native acceptance.
Local host linking still encounters the recorded macOS standard library
floating-point `from_chars` limitation; Windows executed the actual host suite.

The existing native trajectory preparation is now shared in
`Extension/Skater/native_trajectory.h`. The accepted launch/wallplant/vert caller
delegates to the same preparation body, preserving native owner checks, query
selection order, fresh rig parameters and closing read validation. AIR leaves
both unfinished and ready queries to the native solver and never requests pop
shaping. This internal bridge has no plugin entry point or action authority.
The production-composed caller passes strict warnings and ASan/UBSan, including
new AIR packet/ownership negatives; the existing AIR notification replay passes
33 checks. The extraction is published as
`7a0ee74eff9d383394ccc800f91c87c63067efdf`; Windows tests, runtime compilation,
targeted, Linux, macOS and Deck packaging passed in
[CI 46930594834](https://github.com/notPho-Real/ReSkate/actions/runs/46930594834).
The full upstream integration and crash-capture jobs were not selected in this
development run. Separate Linux integration and accepted-channel publication
were also skipped. Green development gates do not establish release-candidate
acceptance or resolve the independently observed Windows crash-capture failure.
No resulting DLL has been installed or native-accepted.

| 7a0ee74e archive | Artifact ID | Bytes | SHA256 |
|---|---:|---:|---|
| Deck installer | 15636326051 | 27,168,927 | `dfa6564d57abd8680c9c6d01a9edfe9e5275486e24f89f2710b2e8aca4892d44` |
| Launcher | 15635911207 | 3,229,390 | `7d7d19e41beaa740782ba99e11cabcb495b02f6946321734d0bd169f6b36b968` |
| Runtime | 15635855535 | 26,926,342 | `3a9dd293da4b5b74222391a9f5fdcb2fa313d2f91abb86e1b466597f05155634` |

These archive hashes do not identify an extracted DLL. The later `b174a3b5`
Luau cleanup and `2adc348f` body-staging extraction are not native-accepted by
this run; the latter awaits the next compiled integration batch.

A Luau lifecycle defect is corrected: losing native input ownership now runs
the existing full cleanup path instead of discarding Lua handles. This releases
retained clearance state and camera ownership. A failed release blocks
reacquisition and is retried only by explicit stop/unload. Startup does not
repeat an already failed owner-loss cleanup. The actual Luau composed-program
suite passes query retention, owner loss, OFF, map unload, plugin unload,
input-release failures and independent camera-release failures. These are
offline lifecycle results; native restoration remains a migrated-candidate gate.

The accepted copied-body staging calculation is shared in
`Engine/Game/Skater/body_motion.h`. The old controller delegates to it without
changing arithmetic, physical bounds or relative body motion. This is an
internal value operation; native ownership, commit and action admission remain
with the existing writer. Strict ASan/UBSan runs pass the existing 603 air-motion,
10,696 vert and 2,749 motion-publication checks. This source-only extraction is
reserved for the next compiled integration batch; it has no separate native
acceptance claim.

The existing body-publication loop is shared in
`Extension/Skater/native_body_motion.h`. Current motion and trajectory callers
delegate without changing vector order, pending flags or per-body completion.
The supported-build header owns the flag masks and field offsets. The generic
helper grants no native phase, input claim or ownership; its caller must retain
those checks. A failed copy propagates without reporting the partial body
complete. Strict ASan/UBSan verification passes 5,136 checks across selected
linear/angular channels and failure at every write in the 32-body batch.
Runtime compilation remains part of the next integrated source batch.

The previously reproduced Windows crash-capture gate failure has a standalone
source correction integrated from `3309eb23`: helper captures use the existing
optional process snapshot for fatal captures as well as stuck-load captures,
retaining live fallback and original exception context. The stronger fixture
checks the original instruction pointer, other running threads and snapshot
receipt. Its source passed three Windows repetitions and full CI 46935276745
on the independent branch. Exact Core full integration is pending; this
change includes no Switch actuator or private research.

Native AIR submission and public package activation remain unfinished.
No new Core DLL has been installed. This is not native gameplay acceptance
or an owner-ready package.


Source `73b3f500f5890b8097e13ae9c8beb75998e53f7f` adds a bounded internal
clearance transaction. It
copies the full supplied footprint, spends the existing shared 64-cast budget
immediately before each native call (including failed calls), and retains the
unfinished ray and authenticated local exclusions across callback boundaries.
Every continuation checks the original deadline, original and previous context,
world/rider/self bindings and current exclusions. No partial result is clear.
The synchronous client-scope wrapper cancels even a completed result if its
closing ownership fence fails. Legacy geometry callers retain their existing
unbudgeted internal contract; no footprint or physical threshold changed.

Verification: 104,102 production geometry/query checks and 198 client-scope
checks pass with strict warnings, ASan and UBSan; four focused CTest suites pass.
Coverage includes all 72 obstruction positions, shared-budget boundaries,
failure/cleanup accounting, original deadline expiry, changed self exclusions,
world/rider replacement and completed-result revocation. Windows integration
passed in [CI 46922175563](https://github.com/notPho-Real/ReSkate/actions/runs/46922175563).
Policy, targeted, Linux, macOS, Windows tests, runtime build and Deck packaging
passed. The separate Linux integration job and publication were skipped by the
workflow. No resulting DLL has been installed or native-accepted. This is an internal SDK connection: public
permission/session binding, Luau delivery and native AIR submission remain
unfinished. It is not owner-ready or new native gameplay acceptance.

The green 73b3f500 archives are:

| Archive | Artifact ID | Bytes | SHA256 |
|---|---:|---:|---|
| Deck installer | 15632055477 | 27,157,826 | `f904ed8f8dcf9ebd35c8582e3206696f1b7542ba4de1da5db77e649b70f3edca` |
| Runtime | 15631635623 | 26,908,763 | `401f56b77dd0ea0f30d2a02a43c84cb7d2b9c119a90b7bd51ad106ff78911eb3` |
| Launcher | 15630968539 | 3,229,394 | `9ac59e085c42c23bbfa109e22d5d61715f0e1334caf24417faa3cc27e525e000` |

Archive hashes are not extracted DLL identities or native gameplay evidence.


The SDK now has a synchronous authenticated client query scope independent of
legacy mode enablement. It opens only around existing plugin client callbacks
and closes before queued teleport delivery. Queries use the original native
physics observer, shared world/rider/self checks and authenticated owner readers;
the entry world generation/context cannot change underneath a request.
No raw identity or callback is exposed to Luau. Existing ray budgets are unchanged.

Verification: 180 checks of the production scope/fence functions pass with
strict warnings, ASan and UBSan. Four focused CTest suites pass (scope,
original observer, contacts and missing component capability). They cover entry
and post-query rider/world replacement, stale/future physics, changed flight
episodes, callback closure, nested scope cleanup, and 30/60/120 Hz continuity.
The new connection explicitly retains frame-to-rider identity and compares all
projected observation fields. The actual Windows runtime build passed for
`e3bf71c176dfdf4e0183289c2f73636243da7987` in
[CI 46915037208](https://github.com/notPho-Real/ReSkate/actions/runs/46915037208);
all gates passed, including Windows tests, runtime and Deck packaging. No new
Core DLL was installed or native-accepted.

| e3bf71c1 archive | Artifact ID | Bytes | SHA256 |
|---|---:|---:|---|
| Deck installer | 15626451476 | 27,157,353 | `2a6a3b5fa9c390b65f91e124fba1798be27ef0e933ef6d1db4be0e491c9d8bb2` |
| Runtime | 15626255917 | 26,908,928 | `08ccee9f59c3cc30b0b8559a2816e02655fcbf166ca15d32888261d7bb67638a` |
| Launcher | 15625146542 | 3,229,398 | `9766891b64e820ea8bd355d89da0ff0bd36c68ee878efa240902f97de2f91117` |

These identify archives, not extracted DLLs or native gameplay results.

This makes the shared query backend available to internal SDK consumers; it
does not yet expose a complete 72-ray Luau transaction or authorize native AIR.
Those execution/budget connections and package activation remain required.


The native contact service now owns the existing static-world and local
skater/board component query readers. Legacy geometry delegates to these shared
readers. Shape/body/owner generations, reciprocal component registration and
double-read checks are retained; local exclusions require a separately
authenticated component capability. Missing component fingerprints do not
disable basic contact observations or static owner qualification.

The actual production-source fixture passes 103 contact/query checks and 15
missing-capability checks with strict warnings, ASan and UBSan. Both focused
CTest suites pass. This completes another internal dependency for the Luau
clearance connection; it adds no plugin memory access and does not connect or
authorize native AIR execution. Full verification passed in
[CI 46901926746](https://github.com/notPho-Real/ReSkate/actions/runs/46901926746)
for source `0c125bc96b2d29c1d5436d358ff3e9ae72e972dc`: policy, targeted tests,
Linux tests, macOS lab, Windows tests, runtime build and Deck packaging.
No resulting DLL has been installed or native-accepted.

| Earlier 0c125bc9 archive | Artifact ID | Bytes | SHA256 |
|---|---:|---:|---|
| Deck installer | 15619260923 | 27,157,578 | `1b185e9352bcee1f73106b96e1589c74b1ba4c1f28b7f6239fe9a878ae7b1652` |
| Runtime | 15617182202 | 26,908,721 | `7e905fd16fb642dbd26a7edca6b9b8c2cc2e530991f0237c61488f81cda377c3` |
| Launcher | 15616757533 | 3,229,392 | `e436928de0ae48b310097a54c7c4b8eb5345b03d3121f607d015fe523e6d845e` |

These are archive identities. The full native query scope, AIR writer and public
Luau activation remain incomplete; the package is not owner-ready.

Previous green packaged source checkpoint:
`3822a39127a72376d910cab235ca50617d009ab4`, following Luau lifecycle correction
`95d021b87293a85382fd2c9c361ee0b7eaa584c1`.
[Full integration CI 46889128758](https://github.com/notPho-Real/ReSkate/actions/runs/46889128758)
is fully green: policy, targeted validation, Windows tests, Linux
tests/integration, macOS lab, full Windows runtime/integration and Deck packaging.
No resulting DLL has been installed or native-accepted. The worktree is
preserved separately from the accepted gameplay baseline.

| Archive | Artifact ID | Bytes | SHA256 |
|---|---:|---:|---|
| Deck installer | 15611905054 | 27,157,459 | `060a353812817c5eef0d66addfdfb671616bc6e17ff1fa8f2b078a49cbf054d0` |
| Runtime | 15611442225 | 26,908,717 | `bd55e391f18dd12837084935563db520a621ac1befbb928fcb251d1bc64df5fe` |
| Launcher | 15610563103 | 3,229,396 | `59f976d1fd99d9391e50dc177841c28254618bd7994b1a267fce2adcb9836a1c` |

These are CI archive identities, not extracted DLL hashes or gameplay evidence.
Owner testing still requires the native query/AIR connection, public package
activation and exact-package native regressions.

The shared native surface-query dependency is extracted into the SDK's
World layer. Existing gameplay geometry calls that same implementation through
compatibility aliases; local-component exclusions, static-owner validation,
nearest-hit selection, world/owner fences and result cleanup are unchanged.
The footprint and gameplay admission policies remain in their original caller.
This removes the query backend's dependency on Arcade types so the Luau
connection can reuse it with the generic native observation context.

The retained geometry/vert fixture passes 95,842 checks under ASan/UBSan,
using a fixture-backed replacement for Windows memory reads. The three affected
vert, wallplant and full-footprint Luau CTest suites also pass. An operation-level
comparison confirms the extracted backend differs only in types, templates and
named per-build offsets. Full Windows compilation and integration passed in the
run above. This internal C++ extraction adds no plugin
memory access, permission or public API and does not yet connect Luau clearance.
Existing plugin query budgets and the full 72-ray requirement are unchanged.



The development Luau program now binds to the host's tick, draw, map-unload
and plugin-unload events. It releases ownership on the first gameplay callback
error; the host normally logs ordinary errors before its repeated-error stop.
Failed startup after native acquisition also releases input. Camera cleanup
and input cleanup run independently, and a failed release prevents another
enable until explicit cleanup succeeds. Ticks never auto-enable after a map,
owner or error cancellation.

Verification: the real Luau composed-program suite passes, including startup
observation failure, tick/draw faults, map/unload, repeated callbacks, camera
release failure and refused/thrown input cleanup. This is source/offline
verification only. Public entrypoint activation remains gated on the native
query/AIR dependencies below; no new DLL or native acceptance is claimed.

The live Luau adapter now claims eligible original LT/RT flight edges through
the existing permission-gated SDK journal and starts the retained bounded
request policy. It requalifies the returned native context after the atomic
claim. Lost/changed identity stops the program; a context that advanced out of
flight retains consumption without executing a landing or ground command.
Expiry preserves valid native flight/landing history and never renews the
original 150 ms deadline.

Verification: 1,075,109 takeoff/flight/adapter checks pass, with both triggers,
claim refusal, identity changes, context changes, expiry and repeated polling.
The setup and composed-program suites also pass, including existing
30/60/120 Hz launch and foreign-trigger ownership checks. This connects input
ownership, not native AIR execution. No C++ or DLL changed; the remaining
query/writer/lifecycle dependencies below still block owner testing.

The plugin now generates the retained Level Out swept-ray footprint in Luau:
12 intervals at six board/body offsets, including apex fallback, descending
motion and zero-ray rejection. Sampling is a proposal only; it grants no
clearance, native ownership or execution.

Verification: the unchanged production sampling function, compiled with strict
warnings, ASan and UBSan, agrees with the real Luau implementation in 1,945,957
checks. Both affected CTest suites pass; existing takeoff/flight/trigger checks
remain green. No gameplay C++ or installed DLL changed, and no new native
acceptance is claimed.

The connection must preserve the complete 72-ray transaction. Existing plugin
queries allow 64 native casts per tick; neither dropping rays nor treating a
partial batch as clear is acceptable. Bounded batching must retain the original
request/plan deadlines and native owner, world and exclusion revalidation.
This query connection, the native AIR writer and complete package lifecycle
remain prerequisites for migrated owner testing.

The Luau flight controller now retains the complete bounded Level Out request
lifecycle: immutable original press, query staging, motion/cadence checks, native
submission receipt checks, and supported landing. Stale plans withdraw only
their proposal; an expired request preserves independently proven flight and
landing history when its original observation remains valid. Busy publishers
withdraw execution until a newer original frame confirms continuation.

Verification: the existing strict-warning ASan/UBSan C++ oracle and real Luau
controller pass 1,075,031 checks, including repeated requests, 30/60/120 Hz,
query rejection, ownership changes and exact native handoff identities.
This is policy migration, not a native execution or clearance grant. The
permission-gated AIR writer/query connection and exact-package gameplay
acceptance remain required before owner testing.

The flight controller now also retains the accepted ramp-relative direction
and estimates gravity only from consecutive original physics intervals.
Horizontal impulses, cadence gaps and changed gravity follow the retained
native policy. The strict-warning ASan/UBSan oracle and real Luau controller
pass 1,055,183 combined checks at 30/60/120 Hz. This completes these policy
inputs; it does not add a native trajectory writer or grant execution.

The Luau Level Out velocity and orientation proposals now match the retained
native implementation, including zero-speed apex behavior, descending motion,
the existing kinetic/impulse limits and the 2.5 rad/s orientation limit.
The existing takeoff/trigger suite passes 925,142 checks with the real Luau VM
and a strict-warning ASan/UBSan native oracle. Translation is preserved and
proposal generation cannot claim clearance, execution or persistent ownership.
This is migrated policy only: native AIR execution and clearance still need
connection before the package can be enabled for owner testing.

Previous fully packaged SDK checkpoint is 2fd0b1c287e55f523164d4e26765e9ad3e701aaa.
[CI46819758131](https://github.com/notPho-Real/ReSkate/actions/runs/46819758131)
is fully green, including Windows host tests, runtime and Deck packaging.
Deck archive 15575264402 is 27,158,232 bytes, SHA256
b41fd8ca2496a4843e68c40ed8da83a6a8f401cdf1e31f714abc83b5f3ac3e3f.
Runtime archive
15574638762 is26,908,731 bytes, SHA256
996b03c9897244c1abb3a693538a40e5960d8fe0da62dbffcf52ad7027a8c91f.
Launcher archive15575412722 is3,229,393 bytes, SHA256
9f696ebd29d66ca7e0873cffd91608bbc13038e5058b4520bd38a138eaf80005.
These are archive identities, not an installed DLL or native acceptance.
The Lua support-refusal correction is published in09dc0ce3334bf18045f9ec57950c7b4ff67fc706.

The subsequent Lua-only correction reserves an eligible landing edge before
attempting execution, even when geometry is already ready. A newer native
wheel observation may refuse support without discarding the reservation or
turning Arcade Controls off. Only a fresh original frame may retry, within the
same deadline; ownership/provenance failures still stop the program. The real
Lua adapter and retained native policy pass917,549 checks, including this
contact-publication race and unchanged-frame retry suppression. Both affected
CTest suites pass. This changes no runtime DLL and does not justify another
full Windows build.


The live Lua landing adapter now runs before ground setup and passes the same
journal cutoff to the launch policy. Its trigger qualifier retains original
LT/RT provenance, landing priority and immutable deadlines from the accepted
controller. The generic native supported-turn API can reserve that original
press while contact is still publishing, then independently admit the existing
physical turn. Reservation alone produces no motion. Expiry, conflicting
controls and ownership loss cannot replay the edge as Nollie or Pivot.

Original physical balance episode is now available to the plugin. A reserved
turn holds off competing Manual admission while preserving the existing
direction events for its successor. No Revert trajectory or support threshold
was replaced, and ground RT remains deferred.

Verification: 69,845 production control-program checks pass with strict warnings,
ASan and UBSan, including LT/RT, 30/60/120Hz, four-second balance continuation,
pending Manual input, quick releases, expiry and ownership interruption.
917,546 retained-native/Luau checks pass, including the live adapter's exact
request and refusal paths. Actual API and host permission-test translation units
compile. All seven affected CTest suites pass. A new regression caught and
corrected a snapshot-time race: landing now passes its complete original input
snapshot to setup, so queued quick taps cannot become older than setup's clock.
Windows CI for this SDK source checkpoint is fully green as recorded above.

Remaining: bounded native AIR handoff/Level Out and approach-query connection,
complete lifecycle/package activation, then exact migrated-package native
regressions. The public plugin entrypoint remains gated; this is not an
owner-ready playtest build. Prior P50/P51 and AC01–AC03 acceptance remains
preserved and is not attributed to this migrated implementation.


The Lua departure controller now also retains the accepted chained
ground/original200/live201/idle publication contract, including the two-step
confirmation correction. Push completion can preserve history but cannot
change leading foot or admit flight. Later original physics must confirm the
same actor, episode, exact generations and immutable100ms start.

The combined controller passes351,510 comparisons with the retained native
policy at30/60/120Hz, including large identities, repeated publications, wrong
successors and expired confirmation. The fresh strict-warning ASan/UBSan
oracle passes. Next is the live plugin trigger/turn connection; the public
package remains gated and these are not native gameplay acceptance claims.


Lua now preserves the accepted physical ramp continuation across contact-mask
publication churn and composes takeoff with the existing landing window. It
retains original-AIR/live-ground touchdown, P43's first-original-ground recovery,
busy-reader physical support and later correlated landing confirmation. Original
deadlines, actor/generation checks and physical thresholds remain unchanged.
Mixed publication evidence cannot execute Revert or become a ground setup edge.

The actual retained controller and Lua agree in253,338 comparisons at30/60/120Hz,
including large exact identities and invalid support/ownership cases. The fresh
strict-warning ASan/UBSan oracle passes; existing ramp, landing and composed
native-program suites pass. This is a Lua-only checkpoint and requires no new
DLL build. Takeoff's multi-publication AIR confirmation and bounded native
flight/Revert execution still need connection before migrated native acceptance.


The native publication boundary now preserves original input and later live
body/contact facts separately. Double-checked native owner/sample/publisher
correlation rejects stale, changing or unrelated reads; mismatching body state
still cannot enter canonical motion or balance admission. A permission-gated
publication record and Lua adapter preserve original AIR alongside live ground
without inventing input authority. This is source-implemented, not yet connected
to the flight actuator or native-accepted.

Verification: 43,361 production controller checks and 164 observer checks pass
with strict warnings, ASan and UBSan. Six affected CTest suites pass, including
3,699 ramp/adapter checks, 45,360 takeoff comparisons and the existing landing
and native-program regressions. Actual API and host permission-denial/serialization
test translation units compile. The boundary is published in4a25929dfa7f3e7661817bf3c9c8f590ee9a9ae4;
[CI46813691669](https://github.com/notPho-Real/ReSkate/actions/runs/46813691669)
is fully green: Windows host tests, runtime, Deck packaging and all required
checks passed. Runtime archive15573568436 is26,908,493 bytes, SHA256
5cd678630027174675551b8c2e67d9a95fd2595ef034105eb5fc04d864125a87.
Deck archive15573721218 is27,156,490 bytes, SHA256
3938656efc6c668432c0b2c39df76764cc49772e3e468284fb5d71ba537b8cf3.
These are archive identities, not migrated native acceptance.


A remaining vert migration gap is now source-implemented: the generic contact
observer supplies opaque continuity revisions across original publications.
The accepted ramp departure policy must recognize the same authenticated
surface when one wheel drops out; publication-local groups cannot establish
that. The new bounded cache preserves exact shape/body/owner incarnations
without exporting addresses or granting execution authority. Missing reads,
owner changes and expiry retire continuity. Lua ramp observations now retain
these revisions and copied support geometry for the flight policy.

Verification: 88 production contact-observer checks pass with strict warnings,
ASan and UBSan; 43,025 controller checks and 3,668 Lua ramp checks pass.
Existing landing and native-program suites pass. Actual plugin API and host
regression translation units compile. Exact new Windows CI remains required.
The contact capability is published in deb6cd2ea100a1b024f1ee0edd6166714563f34a;
[CI46810664699](https://github.com/notPho-Real/ReSkate/actions/runs/46810664699)
is fully green, including Windows host tests, runtime and installer packaging.
Runtime archive15572160644 is26,908,649 bytes, SHA256
fa3105fbfbc3e83421b41b72ca71cfc8e3a9ed7256837135e9f5c828ce9d2eec.
Deck archive15571553375 is27,154,024 bytes, SHA256
0b67de04cdf28a7f29e9374ea825a66be71bc1f6645aac01f68167fb97ead7cf.
These identify archives, not a native-accepted migrated candidate.

The next Lua module, vert_takeoff.lua, now retains the existing curved-ramp
departure and correlated original AIR recognition. It preserves supported
single-wheel departure using the new authenticated revisions, rejects unrelated
surfaces, retains exact large frame identities and copies original observations.
45,360 comparisons against the actual retained native controller pass at
30/60/120 Hz, including delayed departure, missing AIR provenance, owner/episode
changes and repeated publications. It changes no DLL and is not active yet.

Next: preserve the accepted native publication-gap repair in the Lua boundary,
then connect bounded native flight/Revert execution and run exact-package
gameplay regressions. The public package is still not an owner-playtest candidate.

The next vert migration dependency is implemented: the generic native observer
now publishes opaque selection continuity independently of action revisions.
Trick changes and contact/mode publication retain that identity; missing reads,
owner changes, bail and interrupted observations retire it. Lua receives the
known/unknown native flip observation and original airborne start time without
game pointers or new execution authority.

The plugin's vert_landing.lua now ports the existing landing-window policy:
approach reservation, original AIR-edge provenance, delayed ground/contact
publication, curved support and fixed Revert deadlines. It matches the retained
C++ implementation in586,111 replay comparisons across30/60/120Hz, large exact
generation identities, four publication sequences and35 valid/invalid cases.
The observer passes162 strict ASan/UBSan checks; affected controller and retained
vert suites pass. Actual plugin API and permission-denial/serialization test
translation units compile locally. Full Windows execution and runtime packaging
now pass for90eedd6e. This policy is not yet activated in gameplay.

The landing policy is published in90eedd6ead2d14cdd88cf9454cb8172d8cdd99a0;
[CI46806727516](https://github.com/notPho-Real/ReSkate/actions/runs/46806727516)
is fully green, including Windows host tests, runtime and Deck packaging.
Runtime archive15568799697 is26,900,669 bytes, SHA256
5e2add79ea0476e4f7bba4060963a598beeca6438877d89d8131bceb58eb00ef.
Deck archive15571120138 is27,151,228 bytes, SHA256
5f461af78a5ff7fe8e43e0760cedf52bd4eb6636fa748bdbeda6318f5f311b75.
These are archive identities, not installed DLL or native acceptance. A subsequent Lua-only connection adapts original history rows to
the landing observation. It preserves the native distinction between eligible
wheel support and the optional static-world owner metadata needed to establish
a ramp pair. Missing or stale contact publication does not erase an otherwise
valid AIR/ground observation. The adapter and existing geometry pass3,655
checks, including ground publication followed by physical support and the
original Revert deadline. This addition changes no DLL code.

A focused replay exposed and fixed a Lua trigger-ownership defect: claimed
means that the shared journal edge was consumed; it does not mean setup owns
it. Setup now records only claims it acquired itself. A foreign landing/transfer
LT cannot become Nollie or Pressure. Claiming also stays inside the common
journal prefix and after the subscription boundary, so a delayed channel read
or startup-held LT cannot create a fresh setup. The failing pre-fix fixture and
passing corrected fixtures are retained privately. Actual Lua launch, setup,
push, six-second balance, camera and cancellation regressions pass. These Lua-only
changes require no rebuild of the unchanged90eedd6e runtime.




The original-physics contact connection is now source-implemented and
offline-tested. A plugin can request its own permission-gated subscription,
retaining original completed wheel-contact publications alongside the captured
input and native context. Reconfiguration, OFF, bail and owner replacement
retire that subscription. Legacy consumer cleanup cannot revoke it.

Lua receives authenticated contact facts and publication-local identity groups,
never native pointers or action authority. The existing static-world owner
reader is shared unchanged; missing metadata remains unknown. Body0 root
position is reported separately from body8's orientation-reference position.
The ramp policy now consumes this history format, preserving its original
geometry thresholds and rejecting stale, foreign-state or unsupported records.
The fixed native history performs no per-step allocation; bounded client pages
are copied on the heap.

Verification: eleven affected local suites pass. The production contact observer,
projection and actual legacy adapter pass57 strict ASan/UBSan checks; the native
control program passes43,025. Lua ramp parity and history-adapter checks total
3,591. Native root/reference readers reject invalid pools, changed owners and
bad matrices. Actual Lua API and permission-denial test translation units compile
locally; their Windows execution is pending for this connection.

A source review caught a migration-only mismatch: exact float equality at the
new contact/history join was stricter than the accepted native path. The join
and Lua adapter now retain its eight-float-epsilon tolerance. Native quantized
30/60/120 Hz intervals and rejection immediately outside the bound are tested.
This is not a new input delay or an enlarged physical acceptance threshold.

The preceding observer extraction is published as
ecabadcec4043e009e1cd1789bef58638bdca360,
[CI46800801877](https://github.com/notPho-Real/ReSkate/actions/runs/46800801877).
All required gates passed, including full Windows tests, runtime compilation
and experimental installer packaging. Runtime archive15566344085 is26,893,604
bytes, SHA256 b97bb392ca5ed99ad84ee5f29cb13fba46ef473ac365587658fee9be95959a17.
Deck package archive15566389013 is27,138,725 bytes, SHA256
0591847ce0afd942aeec4c5c757f1aee96336e0cbaed6d2362853e42abd70f6f.
Launcher archive15567960351 has SHA256
b5af74614789ce06fc8d6602561afb1d8565be57e2200a05336b4c845f7bf75b.
These are archive identities, not measured installed DLL identities or native
gameplay acceptance. No Deck session was opened.

The connected contact/root history and preserved timestep tolerance are
published through7d3dc83fba89a2c0bcbcff8f7aaa25c7d6345fe2.
[CI46803141809](https://github.com/notPho-Real/ReSkate/actions/runs/46803141809)
is fully green: full Windows host tests, targeted, Linux, macOS and policy
checks, runtime compilation and installer packaging. Runtime archive15569690258
is26,899,487 bytes, SHA2566208c39510b5c43dd099e2de6fb1d148295cbbb1f6a3875a080ae98cc1a6a51e.
Deck archive15568502725 is27,149,825 bytes,
SHA2569a8d46b669447a4495504d9d399bfb5240d3d8f8162628e9add8e5b91d24ca9a.
These identify CI archives, not an installed migrated gameplay acceptance.
The newer selection/landing source must establish its own full CI result.

## Isolated Switch handoff S21 — closed before pose trial

Frozen diagnostic source 0ab9922a0a6f5aa0baffda94c51662384d620adc
passed CI 46845918245. DLL SHA256
1b7978a8aea1eb91e9473775758e48608b8b28e3a7af422b4f4ddd393509a27e
is 50,475,520 bytes. It was not integrated into Core.

Two preflight-only attempts refused protected process descriptors and a
preallocated WAL tail, respectively. Authenticated process-role checks and
independently compared SQLite recovery corrected these preparation limitations
offline. The third preflight passed, installed the frozen DLL and prepared the
existing preferred-stance setting. Normal launcher startup then refused
“Save database changed during backup.” Skate never started; no pose request or
native Switch trial ran.

The separate engineer reproduced that refusal offline: changing the prepared
database from DELETE to WAL during launcher backup changes its data-version
observation. The corrected staging path was subsequently reviewed and exercised in
attempt 4 below. No launcher guard or gameplay runtime was weakened; Retry was not used.

The launcher was closed normally. Original database, WAL and SHM bytes were
restored exactly, along with source 7c2cd2576b468baa6110f87058108fcf71fe6a6a,
DLL SHA256 02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6,
launcher/settings/install receipt, logical preferences and score package.
All 202 earlier rollback records and the new backup are preserved (203 total).
Final preservation confirms both game and launcher stopped. An extra
diagnostic-identity observer was mistakenly invoked after restoration and
refused; the independent final preservation check passed against the correct
restored identity.

Closure receipt SHA256
8f968c886777087e71d1ecbf1dbd823352b4f7d1c244621c7c926137bfe445d7.
Hardware authority is revoked, with no queued inputs. This is a closed
preparation failure, not a gameplay defect or acceptance result. Existing
P50/P51 and AC01–AC03 evidence remains preserved.

### S21 attempt 4 — launch corrected; source gate refused

The independently reviewed WAL-compatible helper passed 205 offline checks
and completed normal native startup on the same frozen diagnostic DLL above.
Exact loaded identity and Mega Park were verified. One ordinary mount reached
stable riding support.

The pose worker refused before any trial push or pose request. Saved preference
and native SkaterGoofy both reported Regular, while native Mirrored and
BoardBackwards were both true. Its non-atomic pose sample measured left-leading
feet (right-minus-left along board reference: -0.34253 m), but this does not
establish the required original-physics source alignment. The frozen gate was
preserved; no input replay, flag forcing or second trial occurred. This is a
source-initialization mismatch requiring the Switch engineer's offline
interpretation, not evidence that the actuator worked or failed.

The game closed normally. Exact original source 7c2cd257 and DLL 02a21a49
were restored, including raw database/WAL/SHM, preferences, score package,
launcher/settings/receipt and all 204 rollback records. Both processes are
stopped; hardware authority is revoked with no queued inputs.
Closure SHA256:
57111a1c27e7e5def0247415161fadc5c3a56412b15d039a59137ad75f7063f9.
Core's Luau integration remains independent of the deferred Switch actuator.

### S21 attempt 5 — compositor-focus refusal; no pose trial

The reviewed source selector now recognizes the stock Regular tuple retained
in attempt 4. Its worker passed 176 independent offline checks. The diagnostic
DLL and WAL-compatible preparation helper were unchanged.

Normal startup completed. Setup then refused the Gamescope focused-app check,
after its process/starttime and game-window checks passed. It sent no gameplay
input and collected no pose samples; the pose worker was never invoked.
The failing assertion did not retain the actual root property, so its precise
focus state is unproven. The normal-close worker subsequently completed its
reviewed focus/close path. No gate was relaxed and no retry occurred.

Exact original DLL 02a21a49 and source 7c2cd257, raw database/WAL/SHM,
preferences, score package, launcher/settings/install receipt and all 205
rollback records are verified restored. Both processes are stopped and the
exclusive lease is revoked. Closure SHA256:
4bd00d665b3674c194bf80de6484c07fca1b1a650c79076eb623f1525ea0eb7b.
This is a setup/observation failure, not an actuator result. Core work resumes
on the Luau integration; no additional Switch slot is queued.

### S21 attempt 6 — physical source refused after stock push

The same frozen diagnostic source 0ab9922a and DLL
1b7978a8aea1eb91e9473775758e48608b8b28e3a7af422b4f4ddd393509a27e
passed startup, exact loaded-image/map checks, measured focus and stationary
source admission. The stationary negative control did not start a pose job.
After the normal push, the measured left-leading source requirement failed;
the worker refused the positive pose request. All 68 samples are retained.
This is a source-preparation refusal, not evidence of actuator success or failure.
No retry occurred.

Exact original source 7c2cd257 and DLL 02a21a49, raw database/WAL/SHM,
preferences, score package and all 206 rollback records are verified restored.
Both processes are stopped and diagnostic authority is revoked. Closure SHA256:
d187eaf964954f3092eb1e8cfeb13aa6064926e3e6a06a449ba4fc81d82b2cd3.
The Switch engineer continues source-admission analysis offline. No hardware
trial is queued; Core continues the Luau integration.

### S23 attempt 3 — native foot exchange observed; persistent Switch still unverified

The bounded observer correction reused source
3309eb2343642a63289b4f3715add7575b4a0b7c and DLL SHA256
6ea642dc42bcd99c047937f119080366bf98c6b5bd5b83bb4b260a6c0765cc5a.
It retained 77 complete source-admission snapshots (eight ready), 275 samples and
1,514 diagnostic records, with no worker/observer error. One complete native
BEGIN/END interval ran through parent transaction 380. Independent physical
leading-foot crossing was observed on steps 2721–2729; speed and board/travel
direction remained coherent. Normal restoration followed the bounded interval.

This is a positive native pose/foot-placement reference, not accepted persistent
Switch: persistent stance commitment was disabled, physical support remains
unverified, and per-line diagnostic draining is not proven complete. Raw receipt
SHA256 is b2e62b5e0c7c9838fb4ca2486fef00d101d4fd8cb6cd25792af6021ecc0ae103;
parent analysis is 5408af497e1ae74dfd56c3f57e9fd9ab65d917f9b3dfb237c70aef1a93b9a599.
The independent Switch engineer owns the next actuator work; it is not integrated.

The exclusive session is closed. Exact restoration returned source
7c2cd2576b468baa6110f87058108fcf71fe6a6a and DLL SHA256
02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6,
including settings, installation receipt, profile database and score state.
Both game processes stopped; 212 rollback sets remain preserved. Closure receipt:
d0998af64dd53f568e8966687de9823de3e771676d0e852a158321f49cf3a7f1.
This did not rerun or modify the accepted Core combo baseline.

### S23 attempt 2 — bounded source readiness expired; exact baseline restored

The same `3309eb2343642a63289b4f3715add7575b4a0b7c` DLL
`6ea642dc42bcd99c047937f119080366bf98c6b5bd5b83bb4b260a6c0765cc5a`
was tested once with the reviewed observer correction (170 offline checks).
An exact concurrent-pose read refusal resets readiness within the original
deadline; the physical thresholds, native first-step gate and input recipe
remain unchanged. The native preparation then produced 78 observations, eight
individually ready, but no complete consecutive qualification interval. No
moving stance request or native BEGIN occurred. This establishes neither
actuator failure nor physical Switch success.

The retained capture contains 145 samples and 525 log lines, with no collector
error. Derived readiness rows do not retain their exact underlying source
snapshots, so a pose/board observation mismatch remains a hypothesis, not a
demonstrated gameplay defect. Per-line diagnostic draining is still unverified.
A preparation SSH connection timed out before remote execution; a separate
read-only recovery observation authenticated the existing launcher state before
continuing. No prior input was repeated.

Original wire SHA256:
`86a5176c7c321a6c44043784cce954edfc56913a5137b44c824f2528e4b4d360`.
Decoded raw receipt:
`e320af6fadf3af039a00a8fca18964b78304f8827811717651800c4eff57ba00`.
Consumer receipt:
`ad8421b55c2f3ff2a21f6aac9292da494c5601a919189425881bc790684ca065`.

The prior `7c2cd2576b468baa6110f87058108fcf71fe6a6a` installation and DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`,
settings, database/WAL/SHM and scoring package were restored exactly. Both
processes are stopped, all 211 rollback sets are retained, and hardware authority
is revoked. Closure receipt:
`26cfa406d5cbda2c5a7ff216de3c6ff716d2a5196d9c3978077677a1afbeedfa`.
Further source-preparation analysis belongs to the independent Switch engineer.
Core returns to native flight migration; no unchanged hardware repeat is queued.

### S23 attempt 1 — source observation refused; exact baseline restored

Candidate `3309eb2343642a63289b4f3715add7575b4a0b7c` passed full
[CI 46935276745](https://github.com/notPho-Real/ReSkate/actions/runs/46935276745):
150 Windows preflight and 138 integration tests, runtime and installer packaging.
Runtime artifact `15639889900`, archive SHA256
`0560a5fb2ee172eaddbc3af52b26014b91cbbc82fa7dcfc90fc857d0e52128e0`;
the exact 50,514,944-byte DLL was
`6ea642dc42bcd99c047937f119080366bf98c6b5bd5b83bb4b260a6c0765cc5a`.
This isolated diagnostic is not the migrated Core candidate.

Exact loaded DLL and native Mega Park identity passed. Stock mount settled at
native state 100. The stationary parent-conversion negative issued no native
BEGIN. After the unchanged stock push, the first source-qualification snapshot
reported `final_pose.valid=false`, `pose_changed_during_read`. Board reference
body 8 remained repeatedly stable; state 100, contact mask 49152 and basis 0
remained observed. The runner stopped before sending the moving pose request.
There was no native BEGIN and no retry. This is an observation limitation,
not demonstrated actuator failure or physical stance acceptance.

All 68 samples and 484 filtered diagnostic lines are retained privately.
The original wire and strict decoded receipt agree; this does not claim
per-line diagnostic-drain completeness. Receipt identities:

- Wire: `f946dc3d1367cb4b26cd8369c5febf1bb1afa85faa4c98e941760bbe92c203bb`.
- Decoded raw (1,646,144 bytes):
  `b0aa36f5ee39b907ddd044abc59a5647fdd1e800bbf42d93b11eda8d7168869b`.
- Consumer: `22b7cb2a07db5cddc4761349b2f52e4af1f8a5d45abdd2888d0efcb05c112407`.
- Closed session: `4d8039d5631de59330f3d2dac4f1855943654ffd6f5d187a825821ce8aaa2989`.

Normal close and independent final preservation verified restored source
`7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`,
exact settings/install receipt, profile database/WAL/SHM and score pack.
All 210 rollback sets remain; both processes stopped and authority revoked.
The Switch engineer owns the retained-read analysis. Core resumed the Luau
native-write extraction; dedicated ground Switch remains outside its POC gate.

### S22 attempt 1 — native window complete; baseline restored

Frozen source `6a866c46f8b4948b4eaf52923420f3515d760f6f` and DLL
`f46c883fae2c0df623413d731468d74ea219ef2da3963773ff0bcc9480020299`
completed one reviewed authored-channel comparison. Native map, loaded DLL,
focus, normal mount and source checks passed. The receipt contains 273 samples,
75 preparation observations and one positive BEGIN. Original-physics source
corroboration passed with measured left lead +0.345193 m; the native interval
was 10..32, with restoration forwarded at job 13. Subsequent physical analysis
found 11 advancing/composed native jobs: authored-only mapping removed the
motion-target half-turn, but did not produce a physical leading-foot exchange.
The minimum travel-relative foot separation was -0.000506 m (near side-by-side),
ending at +0.347248 m. This is not accepted Switch or persistent stance commitment.
Physical-review SHA256:
`c70fda4bb20c4ef5e5cdcdab982ad91d0de8ed1f8d55e1c7b78861cf9e10305d`.

The receiver initially rejected the renamed S22 sequence because its copied
decoder still expected S21. This was an observation defect after successful
worker return. The retained envelope was decoded offline with only the expected
label corrected, preserving the raw size, hash, schema and identity checks.
Seven decoder identity/hash checks passed. No gameplay was rerun.

Capture SHA256:
`2eb0d390b11269969e34afbaece520d1745dabbb649151ae959374b524a829e8`.
Exact raw receipt SHA256:
`4267b08910be7d1194ba041de1d13dcfbe6ed1e06a9481d0b98795ae08abcdd0`.
Closure SHA256:
`d315b1c274994952a53150b63faf9c598116ab688135d5539f4c9fcf6401deb8`.

Original source `7c2cd2576b468baa6110f87058108fcf71fe6a6a`, DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`,
profile DB/WAL/SHM, settings and scores were restored exactly. All 208 prior
rollback records are unchanged; 209 records now exist. Both processes stopped,
exclusive authority revoked. No further hardware trial is queued.

### S22 preparation — completed offline review

The frozen authored-channel comparison passed Core review. The exact worker
and setup match the reviewed S21 package after accounting only for the declared
source/labels, mapping flag and confirming BEGIN assertions. Source qualification,
normal input recipe, native bounds, cancellation and restoration are unchanged.
All 136 admission, 22 focus and 184 policy checks passed, plus 64 independent
30/60/120 Hz continuity checks. Native mapping ownership was source-reviewed;
native execution and physical stance remain unverified.

Reviewed source `6a866c46f8b4948b4eaf52923420f3515d760f6f` has successful
[CI 46862088200](https://github.com/notPho-Real/ReSkate/actions/runs/46862088200).
DLL `f46c883fae2c0df623413d731468d74ea219ef2da3963773ff0bcc9480020299`,
worker `c0494041a9e5d6293b887ec4682a6e920616c8127593f4d67f395ee86fb5ffc4`,
and protocol `8d5728e83a8460515a9c147fe87170c9f6014d9e35302763514dbf6889ae56f7`
are pinned. Core review receipt:
`bab1c853f687ce356aaf06a428557e90828189930d8780bdba119f82b54fabae`.

No lease, installation or hardware slot was opened. Any later session requires
fresh process, preference, rollback and exclusive-authority bindings. Switch
remains separate; Core's Luau query/AIR connection retains priority.

### S21 attempt 8 — completed native diagnostic; restored

The frozen diagnostic source `0ab9922a0a6f5aa0baffda94c51662384d620adc`,
DLL `1b7978a8aea1eb91e9473775758e48608b8b28e3a7af422b4f4ddd393509a27e`,
and reviewed worker `907e9db74f3765718efab8b067c1070af8756185f3ecc6ee54f1af1685d98ba9`
completed one bounded positive window after native map, focus, loaded-DLL,
normal mount, stationary negative and prepared-source checks.
There were 268 observations and 72 preparation observations; no worker error.
Original-physics source corroboration passed. The retained native interval was
10..32 and restoration forwarding was observed. Physical stance completion and
persistent stance commitment are **not accepted**; separate skeleton/contact
analysis belongs to the Switch engineer. No production actuator is integrated.

Capture SHA256:
`b3332f7264ec1e17714f09f973649fc6fb28d441b8f7ebfe438e36ee60f87817`.
Exact transported receipt SHA256:
`09b9727a2c869847c27ff018fd361f07508b6ef05972a044944fdcc687971afc`.
Closure SHA256:
`25358d0bf55550874d45a55e88544cd08db1a8777d9b6fb71e1fdb0c81308e29`.

Source `7c2cd2576b468baa6110f87058108fcf71fe6a6a` and DLL
`02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`
were restored exactly. Profile DB/WAL/SHM, preferences, scores and all 207
prior rollback records are preserved; there are 208 records after this session.
Both processes are stopped and exclusive authority is revoked. This diagnostic
does not alter the accepted Core baseline or prove migrated Luau gameplay.

### S21 attempt 7 — bounded preparation refused; exact failure sample missing

The frozen diagnostic source 0ab9922a and DLL 1b7978a8 were unchanged.
Startup, exact loaded-image/map checks, stationary mounting and the stationary
negative control passed. After the normal push, 12 external observations over
about 211 ms refused the measured posture. The contact/basis admission guard
then asserted before any positive pose request. All 79 collector samples are
retained; no native pose BEGIN occurred and no second native trial ran.

The exact observation that tripped that assertion was not retained. Nearby
collector samples report state 100, both contact bits and no disqualifying basis
bit. This is an instrumentation gap and source-admission refusal, not demonstrated
loss of native support or evidence about the stance actuator. The independent
engineer owns offline comparison and preserving failed observations before any
future experiment; no physical threshold was relaxed.

Runner-only corrections fixed stale session-specific preference backup/lease
bindings after snapshot reuse was safely refused before preference mutation.
All 27 new path checks pass. A compact transport encoding reproduces the exact
reviewed worker bytes within the existing command limit; native code and timing
are unchanged. Both local pre-transport refusals remain in the private evidence.

Exact original source 7c2cd257 and DLL 02a21a49, raw database/WAL/SHM,
preferences, settings, launcher and score state are restored. All 206 previous
rollback records and the new record 207 are verified. Both processes stopped;
exclusive authority is revoked and no trial is queued.

Private capture SHA256:
8fb483ede550a0f0f7bef2e89a7b340ee8ad064a9c50f03249025862c3f9a9f9.
Closure SHA256:
ee463011bbc0a3a99438b324daf490202b61a4bcc17a3fe263c1e0e96cb5875b.

## Isolated Switch handoff S20 — closed

The separate engineer's diagnostic used source
b7cdbe7fb4febee5cffed46f1961fcb673d6d5ba, green CI 46829551095,
and DLL SHA256
c5d4653fc1bffa2b2374132a1ed189ed66818cd57c8747c59716c66ee5641da4
(50,463,744 bytes). A read-only loaded-game audit authenticated local-model
ownership and the selected placement and delta-trajectory channel sets before
the single bounded pose trial. Both engineers reviewed that gate.

The trial completed without worker errors: 11 compositions, 46 original
physics rows and native restoration job 13. There was no physical foot-lead
exchange, so Switch remains unaccepted. The external observer retained 199
samples, including 132 after command start and about 1.51 seconds after command
return. An initial exhausted-buffer diagnosis compared different clock domains
and was retracted; it is not a capture failure. Rig-target observation was
unavailable because its fingerprint did not match. That instrumentation
limitation is not evidence of successful motion preservation. No retry occurred.

Exact prior source 7c2cd2576b468baa6110f87058108fcf71fe6a6a and DLL
02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6
were restored. Files, preferences and score package match preflight; all
201 earlier rollback contents and the new S20 backup are preserved (202 total).
Both processes stopped, exclusive authority was revoked and no work is queued.
Private closure receipt SHA256:
c2824aad2e26642bfc3f0b5ca9b1e1e932cf11a444db93eae6251a096b18b733.
This diagnostic is not Core migration acceptance; Switch development remains
with the separate engineer.

## Isolated Switch handoff S19 — closed

One diagnostic used source 9988e3b0af4afabb2ba0583465a6d6df82a0630e,
green CI 46819790045, DLL 50,460,672 bytes / SHA256
813bb3357ed52c1bc63691af4b2d5a9963038bcf1080e0d71f0d5bd675b2a1a4.
The trajectory-preserving composition option was the changed hypothesis.
Normal mounting and exact loaded DLL/map checks passed. All 201 external
samples and 46 original physics rows were retained; 11 native compositions
covered authored samples 10–32, with restoration forwarded and zero dropped
rows. No worker error, retry or persistent stance write occurred.

The separate engineer's retained-capture analysis found no physical foot-lead
exchange and an approximately 179.996-degree placement turn. The selected
composition mask therefore did not preserve the observed placement. This is
diagnostic failure evidence, not Switch or migrated gameplay acceptance.
Further composition investigation remains with the separate engineer.

Both processes closed normally. Exact source
7c2cd2576b468baa6110f87058108fcf71fe6a6a and DLL
02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6
were restored. Launcher/settings/receipt, preferences, score data and all 201
rollback snapshots were verified. Transport authority is revoked; nothing is
queued. Private closure SHA256:
69935cb3e3dd91b2e7cd1edd52b1c6dd591bdefe4bc95f857fc346cfe989c88b.

## Isolated Switch handoff S18 — closed

One source-aligned100% native-clip diagnostic ran on source
60d1c814d8f583d1f002356f08f45556383d8322, CI46810405236,
DLL50,457,600 bytes / SHA256
6c47e599a9fd9f6274cadf827a93dd942e22df1b1a8ef6456f6f66712f78a678.
The corrected first-job wait allowed11 native clip samples from authored10→32,
followed by restoration job13. All46 native jobs and199 external samples were
retained; no failed jobs or dropped native rows were reported. The stationary
negative refused. No automatic retry or persistent stance write occurred.

Physical lead did not exchange: original-step right-minus-left along travel
remained positive (about0.00593–0.38944m), with stable travel speed and board
axis. This establishes clip execution, not a working bidirectional Switch.
The separate Switch engineer owns the remaining native composition dependency.

Both processes closed normally. Exact source
7c2cd2576b468baa6110f87058108fcf71fe6a6a and DLL
02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6,
launcher/settings/receipt, preferences, score data and all200 rollback snapshots
were verified restored/preserved. Authority is revoked; no actions are queued.
Private closure SHA256:
ad8a60326038b0bb9919fa414aa96351710d15baa057641db939002de9299ba9.

## Isolated Switch handoff S17 — closed

S17 reused S16's b3b7b4a36b1c4a9f3c70e58f37ea443b686eb927 DLL,
SHA256 ae673e818b3c7f7c56e2ad156b5f87918ddd04221e597a74134efa780b315090.
One source-aligned full-strength request was issued after the stationary
negative control and ordinary push. Both source observations agreed on mirroring;
201 external samples and46 native job rows were retained with no dropped rows.

No clip job executed. The first job observed the original source step at104ms
old and entered restoration-only state; a fresh step arrived1ms later but did
not recover admission. The interval expired with elapsed=0, failed=true and
retired=true. This is a diagnosed pre-execution admission failure, not evidence
that the clip cannot exchange foot lead. The Switch engineer owns the correction;
no retry or Core stance implementation followed.

Both processes stopped; exact source7c2cd257/DLL02a21a49 restoration, preferences,
score data and all199 rollback snapshots were verified. Authority is closed.
Closure SHA256:
bac8323231fb1ed9669cbfd47a21c70b4b12e570c22cbb607a88f43ddf960d46.
The handoff's missing staged DLL and previous-session output filename were
corrected locally before diagnostic input; frozen workers were not changed.

## Isolated Switch handoff S16 — closed

The separate diagnostic used b3b7b4a36b1c4a9f3c70e58f37ea443b686eb927,
green CI46800964418, DLL50,392,576 bytes / SHA256
ae673e818b3c7f7c56e2ad156b5f87918ddd04221e597a74134efa780b315090.
Its25% interval retained201 samples,11 composed native jobs from authored
phase10 through32 and the original-graph restoration job12. No dropped rows,
cancelled job, level departure or persistent stance commitment was reported.
The brief one-truck observations preceded the pose command during ordinary
push recovery; all133 post-command samples retained two-truck masks. These
non-atomic contact reads are not new gameplay support acceptance.

The conditional full interval refused its moving-admission prerequisite before
any pose request. No extra push or retry occurred. This is a test setup
limitation, not evidence that the mirrored clip failed. Switch remains isolated
from the Core implementation and is not an initial POC blocker.

Exact rollback restored source7c2cd2576b468baa6110f87058108fcf71fe6a6a,
DLL02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6,
settings, preferences and score assets; all198 rollback records are preserved.
Both processes stopped, authority revoked and queues empty. Private closure
receipt SHA256a472e40e84b87d6d224e47151d77df152213dd73847cad1dcc29829c810714fb.
No extracted assets or private captures are included in this contribution.

Remaining: finish Lua vert flight/landing policy and its connection to bounded
native execution, activate the representative standalone gameplay package,
then run exact-candidate native regressions. The accepted Core and integrated
gameplay receipts below remain unchanged. This is not yet owner-ready.

## Previous compiled checkpoint

The prior plugin source is 9c930689722a05825609cb9a4b1ae1e57f17c90e.
The previous fully green compiled runtime is a0d060d6f909fcfadb1c6d66b55c07f62eddbe22.
All required [46791915844](https://github.com/notPho-Real/ReSkate/actions/runs/46791915844)
gates passed: targeted and full Windows tests, Linux/Mac checks, runtime and
experimental installer packaging. The later plugin-only parity batch passed
locally without rebuilding unchanged runtime code.

Runtime artifact15563096876 has archive SHA256
0cc5a648b2e629eba8b4dec6a11b47ec4054f399f393c4b4d0222c8d8d6e1809.
Deck package artifact15563971398 has archive SHA256
3334b22335446b8dd50eb219005d9a591b233ef2d83286843524a24405d6661c.
These are archive identities, not independently measured installed DLL hashes.
This migrated candidate has not received native gameplay acceptance.

This checkpoint adds opt-in motion observations to the original physics
history. Lua receives board-reference pose axes/position and native velocity
from the same callback as the original input/context, behind the existing
physics/geometry permissions. Missing data is unknown; owner replacement
denies old-session access. Duplicate dispatch and client polling cannot
resample the interval. The existing Pivot read is shared, not duplicated.
This is a migration dependency, not vert gameplay acceptance. The later
connection above supplies wheel/contact observations; the Lua vert controller
remains unfinished.

The plugin-only batch migrates ramp-support qualification to
ramp_support.lua. The existing parity harness compares it with the retained
vert_ramp_contacts implementation: 3,569 checks pass, including translations,
yaw rotations, ramp slopes, distinct eligible owners, missing identities,
normal/spacing boundaries and invalid data. Binary32 operation ordering and
physical thresholds are preserved. The policy does not execute movement,
claim triggers or infer contact from board pose.

The dependency identified at that checkpoint was independent access to the
completed board collision publication, current-handle authentication and exact
cross-worker record corroboration. The connection above now provides those
facts without enabling the legacy gameplay mode or substituting a cached pose.
Its native execution and callback cost still require exact-candidate checks.

The preceding c9e7a48401bd613821732a8349396e489598d0fb passed all required
[46782672386](https://github.com/notPho-Real/ReSkate/actions/runs/46782672386)
gates. Its Deck package artifact15558617827 has archive SHA256
30d3a097db1e547d4cfce2165f430ce4dd84aae2533f3d950b82a3a8e1ee9af1.
This is the package archive identity, not a measured DLL identity or migrated
native acceptance. The validated 840c245b gameplay baseline remains separate.

The published migration batch connects the existing supported-turn executor to
program_turn, a narrow permission-checked Lua request. It atomically consumes
one original captured press and retains the native100→101→100 balance handoff.
A held consumed LT/RT is not a new successor conflict; release/repress is.
Original AIR input can execute only after authenticated support in the same
flight lineage. Gameplay context qualification remains plugin-owned.

Balance delivery is now acknowledged after final packet arbitration. An
overwritten partial hold or neutral cannot grant successor support or retire
an undelivered hold. This fixes an observation-order risk in the migrated
controller without changing the accepted native turn trajectory.

The b080ac7c production controller passed 42,936 strict ASan/UBSan checks,
including both trigger channels, AIR/ground provenance, 30/60/120Hz,
four-second simulated balance, repeated claims, interruption and OFF.
The supported-turn suite passes 10,640 strict checks; all eight affected compiled suites pass. Actual API and permission
test translation units compile; b080ac7c Windows host execution passed.
These are offline routing/ownership results, not migrated native acceptance.
The subsequent motion-history change passes 42,969 strict ASan/UBSan controller
checks, including 30/60/120 Hz sampling, opt-out, unavailable/state-mismatched/
nonfinite data, original-step retention, owner replacement and OFF. Its API
and permission-test translation units compile locally; exact a0d060d6 Windows
host execution and runtime compilation also passed.

Lua vert geometry/landing qualification and public package activation remain
unfinished. This branch is not yet an owner-playtest candidate.

The bounded S15 diagnostic used separate Switch source
1a47a5fa8a4a264197717de5568fc0473c6f6bd9 and DLL
26d57cf56b951fcc5a27d887a2379e3df9bf1dcea93affe64767679992f3e4db
(50,392,064 bytes), green CI46790033309. It is not integrated into Core.
Mega Park, loaded DLL identity, native owner and stationary state100 setup
passed. The stationary negative rejected execution. One native push and one
25% unmirrored request completed one bounded diagnostic invocation. Three
native clip jobs constructed, advanced, composed and retired with zero drops.
Only ticks10→12→14→16 executed; the intended10..34 authored trajectory and
restoration tail did not complete. The worker's native_window_complete flag
means matched BEGIN/END invocation receipts, not full clip completion.
All130 samples were retained with no worker/observer error and state100.
The separate physical analysis measured travel-relative foot spacing changing
0.34417→0.29167→0.27357m across original physics steps2927→2929, with stable
board direction and approximately4.9666m/s travel. Mirroring and riding-Switch
remained false. The Switch engineer owns the remaining termination/source-
ownership investigation offline; no further hardware run is justified yet.
This is partial physical clip execution, not persistent stance acceptance.

S15 is closed. Source7c2cd2576b468baa6110f87058108fcf71fe6a6a and DLL
02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6
were restored exactly. Settings, install receipt, launcher, preferences and
score pack match. All196 prior snapshots plus new snapshot197 were verified.
Both processes stopped and hardware transport authority is revoked.
Private closure receipt SHA256:
fb30b9b7a585e358204126cc29350f2f3284e2b002d2b44ad21051ed2e971efa.
No accepted Core gameplay sequence was rerun or modified by this diagnostic.

The bounded S14 diagnostic reused source85491ea750f5f434b6e44de01f9fa1eea6d3ab5c,
DLL e39e331908821aadfa61a6bfb6b3eca54a04f475842014f55e33d30aabb1f20a.
Setup passed native level/owner/state100 gates and raw body prerequisites.
All237 diagnostic samples were retained without observer errors. The moving
native travel gate passed, but service initialization was attempted without
reaching readiness; no complete pose window executed. The separate Switch
engineer traced a suspected live-hook authentication conflict and owns its
offline correction. This does not establish Switch or migrated gameplay
acceptance, and no diagnostic retry was made.

S14 is closed. Exact source7c2cd2576b468baa6110f87058108fcf71fe6a6a and DLL
02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6 are restored.
Original settings, install receipt, launcher, preferences and score pack match.
All195 previous rollback snapshots and the new S14 snapshot196 were verified.
Both processes stopped; hardware authority is revoked and the return receipt
is recorded. Private closure receipt SHA256:
ea4796a49661f5fe1be4f63e848ace1624912769ee25772cc58e8677daa282ce.
P50/P51 and AC01–AC03 acceptance remains preserved and was not rerun.

The shared SDK now carries partial balance preparation through the original
native supported-turn episode. It uses the existing Revert trajectory and
100→101→100 reservation. Caller-supplied bounded windows remain required.
Actual delivered partial RS plus the original return permit successor
attribution; subsequent physical support observations still admit balance.
Neither request completion nor a stance flag is physical-turn evidence.

The new suite passes 10,598 strict ASan/UBSan checks across 30/60/120 Hz,
both directions and turn sides, interrupted ownership/selection/contact,
undelivered preparation and identical late physics publication. The existing
production controller still passes 16,695 strict checks. Eight compiled
affected suites pass. This is an internal SDK connection; the Lua vert policy
and public package activation are still unfinished.

Rail-pressure source f1af934ad68d50626ed5a3aef05abe85385a9d22 completed
[46775075782](https://github.com/notPho-Real/ReSkate/actions/runs/46775075782)
successfully. Rail-pop source 3ae60bf09e3cdc274b0760e359a804651c079fb2
[46776939815](https://github.com/notPho-Real/ReSkate/actions/runs/46776939815)
exposed an MSVC C4459 parameter collision in the camera diagnostics include
path. The parameter is renamed without changing behavior; exact Windows
verification of the correction is pending. Its successful host and targeted
jobs do not make that source a green candidate.

The independent S13 diagnostic is closed with source
7c2cd2576b468baa6110f87058108fcf71fe6a6a and DLL
02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6 restored.
Exact settings, installation receipt, launcher, score data, preferences and
195 rollback snapshots were verified. Setup reached genuine native support;
237 diagnostic samples were retained, but no complete native pose window
was established. No Switch or migrated gameplay acceptance is claimed.
The accepted P50/P51 and AC01–AC03 gameplay receipts remain unchanged.


The connected rail-pop batch now selects the installed from-grind recipe from
Lua's original A press. It reuses the accepted rail departure and early-release
proof, including actual native Ollie/Nollie/Quick-Ollie identity. A ground recipe
is not used as a substitute. Original rail-origin flip/grab presses can wait
only behind this exact released pop; failed proof cannot fall back to an
ordinary AIR request. A fixed recipe does not ask Lua to reselect its action.

The prior admitted rail-pressure owner is retired when its pop replaces it.
A still-held original grind button therefore cannot cancel the following grab;
release/repress remains a fresh conflicting command. Native grab ownership and
physical B release survive the pop selector ending. This migration initially
read cached press ownership instead of the actual preceding pressure lease;
the production fixture exposed that error and the handoff now uses the lease.

All six affected suites pass. Production control passes 16,695 strict ASan/UBSan
checks, including 30/60/120 Hz, three native departure identities, early release,
queued rail-origin followups, missing release, changed selector/jump, expired
proof, interrupted ground/owner/actor and held-versus-repressed grind input.
This is original-input and actuator-routing evidence, not native grind/flip,
physical support or banking acceptance. Exact Windows and native gates remain.


The rail-input migration reuses the retained native pressure/alignment adapter
through a generic SDK primitive; Lua owns the Y bindings and directional policy.
Original Y releases, competing commands, native owner changes, missing physical
steps, stale evidence and OFF retire the same exclusive stick owner. An input
poll can consume an already published physics frame before listener dispatch;
the identical delayed callback cannot cancel it or advance playback twice.
No named grind, native contact or score success is inferred from pressure output.

Six focused suites pass, including the production controller, actual Lua module
and four retained rail suites. The production controller passes 16,590 strict
ASan/UBSan checks; actual API and host-test translation units compile. The following batch connects rail pop and follow-up action handoff; exact-candidate
native regression remains unfinished.
This change does not activate the public presentation-only package.

Manual handoff source cd4cb1f3187bc81f654f4f4f1061e897c29bf683 is published.
CI [46772246508](https://github.com/notPho-Real/ReSkate/actions/runs/46772246508)
has completed successfully, including Windows tests and runtime compilation.


Repeated-input/axis source 28b0b30c0c8f0a1524f24c433d7c0177bd51a90b is
published; integration run [46770811850](https://github.com/notPho-Real/ReSkate/actions/runs/46770811850)
is running. The following combo-handoff correction is offline-verified:
an original Manual gesture may wait behind its own pending flip or released
grab's native catch. The journal footprint is consumed once and retained only
within the existing air-request deadline and same native flight. Neither the
gesture timestamp nor direction qualification is renewed. Landing, changed
owner/flight, conflicting input, supersession and missing history retire it.
The fresh-direction recognizer itself is unchanged. The actual production
controller suite passes 16,501 strict ASan/UBSan checks, including timely,
expired, landing, interrupted and held-versus-released grab cases. This remains
request/ownership evidence; native combo banking is not inferred.

Published source cc5638eeaa7d04949b33c90f7f8584762dd09e9d connects the
Lua camera/input lifetime and corrects the shared-grab runtime compile.
Its integration run [46767343856](https://github.com/notPho-Real/ReSkate/actions/runs/46767343856)
has passed all required jobs, including the Windows runtime and packaging gates.
That build does not establish migrated gameplay acceptance; the public package
is not yet a representative owner-playtest candidate.

The current repeat-input batch connects Lua-declared double/triple Kickflip and
Heelflip rules to the retained native held gesture. Two original extra presses
can queue while the first actor is pending. Native Prepare history remains
visible during that wait; the held actor uses the original count-based catch,
timing limits and measured neutral fast path. No second base actor is submitted.
The shared read-only observer has exclusive caller cleanup, so legacy OFF cannot
disable plugin observation. Its native reads and actor callbacks were compared
exactly against cc5638ee after namespace/service-boundary relocation.

This batch also fixes camera-axis delivery: generic axis capture reserves RS for
the plugin while preserving pre-mask input for Lua and leaving ground steering
unchanged. OFF releases all axes. The production input tests pass 16,478 strict
ASan/UBSan checks, including queued input, catch, wrong/missing/future observations,
Prepare-window retirement, owner/stance/contact interruption and axis restoration.
All 11 focused suites pass; the new observer boundary and retained held-flip
tests are included. Real API and permission-test units compile locally.
Windows runtime and exact-candidate native verification remain required.

The preceding shared-grab run
[46758212953](https://github.com/notPho-Real/ReSkate/actions/runs/46758212953)
passed all 159 integration tests, Windows preflight, Linux and Mac checks, but
**failed the runtime compile**: native_grab.cpp retained one obsolete Pilot type
in family_entry_index. Commit e621a558 corrects it to the shared Profile type.
That error is also present in 89b44c3a; neither commit is an installable candidate.

Eight existing single-press grab bindings use the original B edge/release,
exact Ollie/Nollie handoff and shared actor service. Unsupported Madonna remains
unavailable. The focused production controller matrix previously passed 16,292
strict sanitizer checks; native actor execution is not inferred from dispatch.

The current camera connection moves follow/orbit policy into Lua while reusing
upstream camera ownership, native entity-root capture and learned framing.
New generic camera APIs provide read-only framing, an authenticated input-bound
native anchor, and a binding to the exact input session plus configuration epoch.
Camera application independently checks native/controller ownership, menus,
focus and 150 ms output renewal. Invalid bindings do not silently become ordinary
camera writes. Explicit release, OFF and unload retain upstream restoration.

Direct comparisons against the retained orbit implementation and upstream
follow-heading class pass 308,840 scalar checks, including 30/60/120 Hz, repeated
poses, travel reversals, teleports and rigid-transform invariants. Real Lua
camera fixtures exercise original right-stick input, recenter, native-direction
changes, missing anchor, stale input, replacement, refused writes and OFF.
All eight focused suites pass. The actual production controller/binding matrix
passes 16,305 checks under strict warnings and ASan/UBSan, including the camera
lease expiry predicate. Actual API and host-test translation units compile
locally; full Windows host-test execution remains pending. API/permission tests require exact decimal session identities
and deny missing camera, input-write, skater-control or skater-read permissions.
Windows runtime compilation and exact-candidate native acceptance remain pending.

S12 coordination is closed: restored Core 7c2cd257 / DLL 02a21a49 remained
installed throughout. The read-only worker first failed on a missing socket
import before asset resolution; a preserved one-import correction captured all
12 requested samples. They were off-board state 504, so no riding/support or
Switch acceptance is claimed. Exact DLL/settings/receipt/launcher, all 194
rollbacks, score pack and semantic preferences matched after normal close.
Private capture and closure receipts remain on the SSD; none are packaged.

The public package still activates only presentation. Repeated-grab/rail,
vert, complete combo handoffs, rotation and complete lifecycle/packaging
remain owner-candidate gates; direct ground Switch remains separately deferred.
The preserved gameplay acceptance baseline has not been modified or retested.
The new camera connection still needs exact-candidate native regression.

## Previous integration checkpoint

The Pivot/HUD source aabd3f5aaa7e222a8da1662a4c3fe1d37985c081 passed all gates in
[46748052230](https://github.com/notPho-Real/ReSkate/actions/runs/46748052230),
including the Windows runtime, integration tests and experimental installer.
This is compilation/integration evidence, not migrated native gameplay acceptance.

The directional-flip/native-score source 5d433e8eeaace63d945192ed2162e07c843a84e8
compiled its runtime in [46751442810](https://github.com/notPho-Real/ReSkate/actions/runs/46751442810);
157 of 158 integration tests passed. The plugin-host fixture incorrectly reused
one package ID and unchanged fingerprint while expecting each new flip script
to load. The fixture now creates a fresh host for each existing identity.
Production reload behavior is unchanged. Its Windows host fixture passed in
the later 159-test shared-grab run. The initially cancelled Mac job had no execution steps; only
that job was retried.

The native grab actor service now lives in Extension/Skater with an exclusive
caller session. Stale or foreign tick, output, request and cleanup calls cannot
affect a later owner. The retained controller uses a compatibility adapter and
the same three native Initialize/Evaluate observers in their original order.
The existing 57 grab profiles, 26 fingerflip transition identities, physical
selectors, entry/catch playback and held-input release logic are shared SDK
implementation. No trick variants, native timing changes or second actor system
were added. Addresses and fingerprints remain in supported-build headers.

Nine affected input, grab, repeated-flip and catalog suites pass locally.
The retained native-grab suite passes 20,830 checks under strict warnings and
ASan/UBSan; the actual service-boundary/observer-adapter fixture passes 47.
All profile fields and shared lease/fingerflip bodies were compared against
the preceding source after explicit type/lookup relocation. The corrected real
host-test translation unit compiles locally. Windows runtime validation of this
extraction and its exact-candidate native acceptance remain pending.

The public plugin entrypoint remains presentation-only. Lua launch, push,
directional single-flip, Manual/Nose and Pivot policies are connected in the
development program. Grab service connection, repeated-flip/rail/vert routing,
complete combo observation, camera/rotation and complete lifecycle/package
acceptance still prevent owner readiness. Dedicated ground Switch remains
independent and deferred. Next: connect original held grab input to the shared
service, preserving physical release, catch and controller-owner cancellation.

### Latest coordinated hardware receipt

The bounded Switch S11 diagnostic installed source
071871d04bec10ff8302bb4bb707c9287f8dbe31,
DLL SHA-256 7ee0dc1522722aee580b7a773d80a396f68af5baeb6d87a5e692536b8e5a9f29.
It stopped before any pose action or push when its TwoFeetOnBoard prerequisite
was false. That value was subsequently identified as an asset-default lookup,
not authoritative physical support. No Switch execution or new Core acceptance
is claimed. An early-failure log-baseline defect also included historical rows;
those rows cannot be attributed to S11.

The session is closed. Exact Core source
7c2cd2576b468baa6110f87058108fcf71fe6a6a and DLL SHA-256
02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6
were restored, with the original settings/installation receipt, unchanged
preferences and score pack, and all 194 rollback snapshots preserved.
The private closure and preservation receipts remain on external storage.
Accepted P50/P51 and AC01–AC03 receipts below remain unchanged.

## Earlier implementation checkpoints

The 280af192 full integration run
[46727108775](https://github.com/notPho-Real/ReSkate/actions/runs/46727108775)
built the runtime and installer but failed Windows preflight. The failure was
the retained Manual rollback generator searching the old adapter for a predicate
now owned by the shared native episode class. The generator now mutates that
actual class and wraps it with the current adapter; its build dependencies also
track the new source. All 31 affected lifecycle, reservation and score-phase
tests pass locally. This was a test-generation defect, not native gameplay evidence.

The development Luau program now declares original opposing-throw Manual/Nose
Manual entry. Native execution composes the existing pressure, contact admission
and sole episode owner, and exposes original support receipts. The Luau balance
policy consumes original physics intervals, suspends integration during contact
rebound, renews only its exact input, and rejects stale endpoint results. Putdown
and bail use native owned endpoints; No Bail and owner replacement checks remain.
Supported balance can hand its same stick owner to Ollie and an immediate flip.

Focused production tests cover six-second normal/Nose holds at 30/60/120Hz,
original delivery versus physical admission, Ollie/flip continuity, exact endpoint
ownership and OFF restoration. Real Luau VM tests cover the policy connection,
six-second corrected episodes, contact suspension and delayed endpoints.
Host tests add schema, exact identities and all four permission-denial cases.
All 14 focused input/plugin/core suites pass. The 5,474 production checks also
pass strict warnings and ASan/UBSan; actual plugin API and host-test translation
units compile locally. Full Windows validation is pending the next CI run.
This source is not native-verified. Physical Pivot acceptance, vert-to-balance handoff, native combo
bank integration and activation of the complete gameplay plugin remain migration
work. No owner-ready candidate or new physical acceptance is claimed.

### Follow-up parity and lifecycle work

Published Manual connection: 73902f8c8ac15ae76a86fa4f390f62da938e7e27,
[CI 46739023217](https://github.com/notPho-Real/ReSkate/actions/runs/46739023217).
All gates passed, including Windows preflight, full runtime/integration and installer.
The subsequent 601215ddffef0a4866a66da0cf547b275173f7d4 parity/lifecycle batch
is published in [CI 46741525153](https://github.com/notPho-Real/ReSkate/actions/runs/46741525153);
all gates passed, including Windows runtime/integration and installer.

A retained-source comparison corrected two migration differences: original
right-stick camera input no longer cancels native balance pressure, and missing,
future or stale original controls suspend Lua dynamics instead of counting as
neutral intervals. Putdown now reuses the retained physical release owner and
keeps native neutral output until subsequent original contact establishes exit.
Auto-push remains suppressed throughout that release. Native impact cleanup now
checks and cancels its exact request serial under the same native lock.

The accepted Revert/Pivot playback is shared with the SDK, byte-identical except
for namespace; the legacy controller aliases that same implementation. Its 6,748
strict sanitizer checks and the original Revert/Manual LT/RT handoff suite pass.
The shared physical release passes 164 strict sanitizer checks. All 31 affected
lifecycle, HUD, reservation and score-phase compositions pass after extraction.
The 5,496 production input-program checks pass strict warnings and ASan/UBSan.
The composed Lua poll covers original interval consumption, support suspension,
six-second normal/Nose balance, delayed endpoints and push suppression.
No new native gameplay acceptance is claimed for these follow-ups.

### Native Pivot connection

The development Luau program now declares contextual RT Pivot direction.
A generic terminal-direction condition retains the original input direction;
the SDK requires independently supported balance and the same original native
owner/frame. Ordinary ground RT remains deferred and never executes a Revert.

Both the accepted controller and the new connection now share the exact native
101-to100 successor-history implementation. The turn retains the original
balance input/episode and native RS pressure, then requires two consecutive
original successor contacts before restoring support. Lua suspends dynamics
during the turn and retains its meter. A new regression identified and fixed
admission after an expired Lua balance-renewal lease.

The production fixture covers six-second Manual/Nose episodes, both native
mirroring states, front/back turns, continued balance, Ollie and immediate
takeoff flip at 30/60/120Hz. It also covers missing orientation/support,
native conflicts, owner replacement, held triggers, stale observation,
expired renewal and unload. 14,940 checks pass strict warnings and ASan/UBSan; all 15 affected input, Lua,
lifecycle and retained Revert handoff suites pass. Actual API/host-test translation units compile; host tests include invalid
directions and all four permission-denial cases. These are delivery and
ownership tests, not new native physical Pivot acceptance. Board/body rotation,
native score and complete migrated gameplay remain exact-candidate native gates.

### Physical turn evidence and Luau meter

Published Pivot connection: 005f2b4e8e06297900260fd7d6fdb09a01d18f97,
[CI 46745581173](https://github.com/notPho-Real/ReSkate/actions/runs/46745581173).
Windows preflight rejected an implicit int-to-int16 conversion in the new test
direction list under warnings-as-errors. The fixture now uses an explicitly
typed array. Other preflight gates passed; this is a test-compilation correction.

The next source batch connects the retained physical Pivot verifier to the
original physics callback's native board-reference and hips observations.
Pointer-free receipts distinguish tracking, rejected evidence and observed
physical turn, retaining the unchanged board/body thresholds and successor gate.
Missing body data rejects evidence while preserving independently valid input
and balance ownership. No score or bank is inferred. The composed production
fixture passes 15,025 checks, including delayed hips convergence and missing
motion; strict warnings and ASan/UBSan pass. API and host-test units compile;
host tests retain exact 64-bit identities and permission denial.

The Manual meter now lives in the development Luau module using the existing
overlay API. It retains the previous layout, physical lean direction, distinct
bail/putdown endpoints and stable position while native turn support is pending.
The real Luau runner covers valid/invalid sources, endpoint direction, scaling
and support suspension. Public gameplay activation and native visual acceptance
remain pending; this is not a replacement presentation-only owner candidate.

### Native score observation boundary

Physical evidence and Luau meter batch: aabd3f5aaa7e222a8da1662a4c3fe1d37985c081,
[CI 46748052230](https://github.com/notPho-Real/ReSkate/actions/runs/46748052230).
Linux, policy, lab and targeted gates passed; Windows gates were still running
at this update.

The next batch exposes a read-only, pointer-free projection of the existing
authenticated native scoring records under `events.tricks`. It preserves native
values and observation/owner provenance without claiming a bank callback.
Repeated reads share an original client-tick sample; missing data, replacement
owners and observation gaps establish a new baseline. Old score records cannot
be presented as fresh completion evidence. The standalone projection test passes;
the actual API and host-test translation units compile locally. Host tests cover
permission denial, unavailable data and exact identities above the Luau integer
precision boundary. No migrated native combo banking is claimed.

### Existing directional flip migration

The development Lua program now declares the existing eight single-press flip
identities by original terminal direction, including neutral Kickflip. The native
identity table is shared with the retained C++ registry; the SDK owns no
controller-to-trick direction policy. Ordinary and Nollie requests keep their
exact supported IDs through the existing actor service. Immediate released-pop
follow-ups use that same identity without waiting for a script callback.

All 16 focused input, Lua, balance, native request and score suites pass.
The production fixture covers analog/D-pad direction, both pop types, retained
input identity after direction changes, cancellation and all eight identities
through existing immediate-pop/selector-retirement/invalid-flight cases.
Actual API and host-test translation units compile. Host tests exercise each
semantic name; the existing permission gate remains unchanged. No repeated-flip,
grab, rail or vert migration is claimed by this batch, and no new native gameplay
acceptance is claimed.

## Latest migration checkpoint

Latest downloaded and identity-verified migration build:
515ea98c836ba0052ccb93c2e3ab352947fe8455,
[CI 46716077741](https://github.com/notPho-Real/ReSkate/actions/runs/46716077741).
Windows preflight, full integration (156 tests), runtime, installer, Linux and
lab gates passed. The retained artifact receipt verifies source/run provenance,
x64 PE identity and exact equality between runtime and installer DLLs.

- DLL SHA-256: cab778b759054f0be0306124ba19773773d092cf7aaa6af2d412f5644fdc5542
  (47,245,824 bytes).
- Runtime artifact: 15529405744.
- Installer artifact: 15529625015.
- Installer archive SHA-256:
  10fc855422ad706d3c732a1e8b6957c85ce7c1287550505c5b271563dd22e04e.
- Installer file SHA-256:
  ca00b0ea87279afde805e631b0110deff2ff5aaebae8e08c1bdc122fba28fe41.
- Installed: no. Native verified: no. Owner-ready: no.

The earlier 04c0b66d Windows test-fixture narrowing failure was corrected by
74ac6c98. Its failed CI receipt and the previously verified 32059fdd artifacts
remain preserved, including the identity-verified 74ac6c98 build. No accepted
release or native baseline was overwritten.

Published setup/launch source: 2dc387a594865c455ebf07db25bd0e0077b810fa.
[CI 46706589441](https://github.com/notPho-Real/ReSkate/actions/runs/46706589441)
is fully green, including Windows preflight, full integration, runtime and installer.
Its runtime artifact is 15523663174 and installer artifact is 15523348528;
those archives have not yet received a local DLL-identity receipt.
Immediate-flip source 081cc226980474051bfcce00fb68589b242016ec is published,
with [development CI 46710559096](https://github.com/notPho-Real/ReSkate/actions/runs/46710559096).
Source ef5f75e2 preserves owned holds across publication gaps and binds Lua policy
time to original controller capture rather than client read time.

Native push source e826c700 connects the actual Lua automatic-push policy
to a generic native push hold in the same exclusive input program. It uses the
existing stock button and upstream board-motion observation, never a velocity
write. The 100ms renewal lease stops on stale capture, physical conflicts,
native ownership/interlock loss or unload. The existing measured 200ms push
contact-recovery rule is shared unchanged with the accepted controller.

An original launch can interrupt its own delivered push through one-truck
recovery. Only that owned transition may accept the native push bit clearing;
leading-foot changes, a restarted push and unrelated one-truck support still
refuse. The original X retains its own pop through native AIR. Luau owns neutral
arming and movement intent; native code owns bounded input delivery/admission.

Native push and publication-gap batch:
515ea98c836ba0052ccb93c2e3ab352947fe8455,
[CI 46716077741](https://github.com/notPho-Real/ReSkate/actions/runs/46716077741)
is green; runtime and installer identities are verified above. No installation
or native acceptance is claimed for it.

The Manual balance dynamics are now ported to an independent Luau policy module.
It consumes original admitted physics intervals rather than client-frame time,
preserves binary32 scalar updates and the local drift stream, and transfers
retained dynamics to a verified successor without restarting the balance clock.
Exact replay against the preserved C++ policy passes normal/Nose episodes at
30/60/120Hz, six-second simulations, neutral/held input, first-second protection,
successor transfer, reset/re-entry, invalid samples and both endpoints.
This is policy equivalence only. Native support/admission is connected in the current development batch above;
Pivot delivery/handoff is connected in the development batch above; native
physical acceptance remains outstanding. No physical Manual acceptance is inferred.

The SDK now retains 256 original physics intervals for the active input owner
and exposes bounded 32-row pages. Cursor session/epoch/sequence identities are
exact strings. Input carries the same normalized digital state used by the
journal; Lua does not create another normalizer. A capture newer than an interval
is explicitly unavailable for that interval. Duplicate dispatch, overflow,
replacement and unload are covered. The Luau consumer stops on lost history
instead of filling missing time with a cached frame.

The accepted native balance hold and contact-admission classes are now reusable
SDK capabilities. Existing Arcade wrappers retain their input-conflict policy,
700ms unbound-air request and 1200ms initial acquisition limits. Original
confirmed-contact continuation, transition-link proof and no gameplay duration
timeout are preserved. Existing balance-entry/join and controller session/
lifecycle suites pass against the shared classes. Public balance action delivery and Pivot handoff
are connected in the development batches above. These internal classes do not grant
plugins a way to manufacture a delivery or completion receipt.

The interval adapter passes 306 checks (also strict ASan/UBSan); all fourteen
affected input/plugin/core suites passed before the balance extraction, and the
four affected native balance/core suites passed after it. The preserved balance-entry
suite also passes 6,700 checks under strict ASan/UBSan. The final normalized
input metadata and composed Manual-control replay pass their focused rerun.
Actual host API and permission-test translation units compile locally. Windows
preflight passed for published c661b156eafebff86374a72dd974973d7eae4b21;
its runtime build also passed in
[CI 46722506846](https://github.com/notPho-Real/ReSkate/actions/runs/46722506846).
Native gameplay remains unverified for this migration batch.

The directional throw matcher now shares the accepted Manual recognition
contract with the generic input program. Lua declares the cone and pair window;
native capture annotates existing edges without introducing a second input
stream. Diagonal jitter cannot renew the first throw, and late cone entry keeps
the original command timestamp. Original context and whole-pair consumption
remain mandatory. The accepted controller uses the same helper; no gameplay
threshold or physical support rule changes. Native Manual action wiring is now in the current batch above; this matcher
checkpoint alone does not claim migrated physical balance acceptance.
All fourteen affected input/plugin/core suites and the original physical-event
suite pass. Strict ASan/UBSan passes for the shared matcher and all 324 production
input-program checks; actual plugin API/permission-test translation units compile.

The accepted sole Manual episode owner is now a shared native capability.
The preserved adapter keeps its original pose names, complete resume diagnostic
and 500ms airborne-retention policy. The SDK owns original support history,
independent Pivot board/hips evidence and positive termination boundaries.
No physical threshold changes. The retained Manual/Pivot lifecycle suite passes
218,279 checks under strict ASan/UBSan, including added exact resume-provenance
checks. Controller session/lifecycle regressions also pass. This extraction
does not enable a second Manual actuator or claim new native acceptance.

### Implemented migration source

The permission-gated immutable input program reuses the existing journal,
sequence matcher, physical edge ordering and exclusive native action session.
Bindings, priorities, gates and capture masks come from Luau. Recognition and
gesture delivery run at original controller capture; no script runs there.

Original press/release claims retain physical timestamps, native provenance,
exact string identities, exclusive consumption and ordered history. Overflow
is explicit. Multiple quick LT taps survive a client callback. The standalone
Luau setup, push, selection and presentation modules are in mod/; their real VM
and parity tests are part of CTest. The entrypoint still exposes presentation
only, so it cannot be mistaken for a completed gameplay package.

The shared installed-gesture catalog and native stick scheduler are reused.
Explicit Ollie/Nollie rules deliver held setup and its exact physical release,
using only original physics steps as the playback clock. A quick tap delivers
setup before the flick. An original AIR flip waits for its own delivered pop
endpoint without losing its timestamp. Delivery receipts never claim native
trick execution, physical support, landing or scoring.

Occupied destination controllers leave the old program, journal and request
intact. Valid moves preserve the native session and baseline held input.
Focus, disconnect, owner/scene changes, native service loss and unload restore
input. Configuration attempts are budgeted before parsing; cancellation is
never throttled.

This follow-up corrects a publication race: configuring from a newly published
native frame can precede dispatch of that same frame. Its late dispatch now
neither cancels the new owner nor advances playback twice. Stock grabbing is
also read independently from its authenticated native property: the legacy
grab interlock alone stops reading that property when its mode is OFF.
Unknown native grabbing refuses gesture execution. The existing property GUID
is shared; no new address, state write or authored animation is introduced.

### Verification and remaining work

The setup/launch handoff and immediate flip follow-up pass 286 production
input-program checks under strict warnings and ASan/UBSan, plus all thirteen
affected CTest suites. The accepted-controller session suite retains its 14,255
checks; its lifecycle suite now passes 1,240 checks. Real Luau
tests cover original A/LT ordering, complete taps between 30/60/120 Hz callbacks,
Pressure classification, frozen release identity, exact large sequence IDs,
history loss, concurrent capture publication, a missing A-release observation
and delayed original input publication after a client read. The push wiring is
exercised in the real VM at 30/60/120Hz. Real native-state producer fixtures cover
normal/Nollie push-to-pop-to-flip, push-bit retirement before/after release,
leading-foot changes, a restarted push and expired support. The actual plugin API
and host permission-test translation units compile locally; Windows host-test
execution is pending for this new change. Native gameplay has not been rerun.

Luau selects the installed Ollie/Nollie identity from the same original journal.
A native held command awaits its initial decision for at most 150 ms; unchanged
selection releases at native cadence without another script callback. A new LT
dependency invalidates a stale choice; a physical hold deadline prevents a
short-press choice from executing as Pressure. Unsupported selection delivers
no substitute recipe. Original A release freezes the selected identity.
An authenticated publication gap now retains only an already admitted hold.
New selection and release wait for current correlation; native ownership loss
or an independent action interlock still cancels it. Original missing frame
flags remain missing. The native receipt includes the original packet and its
capture time/context at the same journal cutoff, so later client read time does
not invalidate delayed physical events.

The client callback latency and actual native cancellation behavior still need
exact-candidate measurement; offline delivery tests do not prove a jump.

Ground X at or after the owned A release now waits for that native pop's
observed forward AIR transition. It keeps original ground provenance and the
same physical timestamp, including a shared A-release/X packet or a sequence
completed before Lua's first decision. The accepted released-jump continuity
predicate is shared with the preserved controller. Native selection retirement
retains ordinary/Nollie identity; reversed phases, unrelated tricks and selector
replacement cannot lend a later flight. The actual native rising check remains.

A pre-existing lifecycle fixture failed identically against the published
pre-extraction source. Its negative Manual pair was 408 ms, inside the current
450 ms window; it also expected obsolete ground Revert/regular consumption and
confused enabled button capture with OFF restoration. Test-only corrections now
use the existing threshold, Switch trigger ownership, and explicit exact OFF
restoration. No runtime Manual timing, physical threshold or ground RT actuator
was changed.

Initial program launch admission covers two-truck ground and its own bounded
native push recovery. Manual/rail launches remain to connect.
Balance/Pivot, vert, camera and remaining native actions are not fully
driven by the plugin yet. Pressure has no supported native actuator.
The native flip startup composition retains its existing grab interlock.

Next: connect remaining balance/action ownership through
the generic service, then run focused native regressions on a representative
migrated package. The presentation-only entrypoint remains disabled for gameplay.
The accepted controller is independently recoverable. Ground Switch remains
deferred to its independent engineer.

[API contract](../plugin-input-program.md) · [Architecture](ARCHITECTURE_PROPOSAL.md)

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


## Exclusive hardware coordination: S28

The independent Switch engineer completed one bounded diagnostic on source
09c1b12e, DLL 6d24083fd1c2f7bc58c5cbb948a8b60ea7213dfb1f46e4c898964c4591f6eb8c.
The forward state retained 30 native ticks; the reverse failed its source-profile
guard after a coordinate-conversion discrepancy. No round-trip or production
Switch acceptance is claimed. This does not alter the sole agreed mechanic
deferral. Exact Core 7c2cd257 / DLL 02a21a49, preferences and score pack were
restored, all 224 predecessors plus the new rollback were retained, both
processes stopped and hardware authority revoked. Closure SHA256:
a2cae93da13717ef4a7e882d2ba8f657e9ab41e64873222f237884aa7717abe9.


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
