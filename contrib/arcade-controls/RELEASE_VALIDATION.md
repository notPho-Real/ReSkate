# Independent release validation — 2026-12-04

Review baseline: local `arcade-controls-luau` at `38de7b60`; preserved transfer
branch at `83a22e4d`. No remote freshness claim, hardware session, installation,
authority acquisition or runtime build. Core's branch was not edited.

## Shortest path to owner gameplay

1. Consolidate the AC24 ownership correction into one Windows candidate. Existing
   offline production checks are recorded in STATUS; Windows compilation remains
   required. Do not use AC23's DLL to claim confirmation of this correction.
2. First run the existing focused Manual/Pivot chain. A failure returns work to
   source analysis; do not spend the remaining session repeating dependent combos.
3. On success, reuse that candidate for the compatible recipes below, serially.
   Preserve separate trial baselines, input captures and banks within one session.
4. Finish lifecycle trials last, restore exactly, then deliver the public plugin
   and matching PR-representative runtime with identities and remaining limitations.

AC23 Wallplant and Casper pose/continuation evidence remains accepted as recorded.
Do not repeat pose discovery absent an affected change. Current candidate gameplay
regressions and final exact-candidate acceptance remain required. Ground RT Switch
alone is deferred. Transfer recovery is a separate Core scope decision, not a new
owner-playtest prerequisite introduced by this review.

`NATIVE_ACCEPTANCE.json` is an AC01 historical record (840c245b), not the current
package verdict. CAPABILITIES opens with AC23 while STATUS opens with AC24; consume
STATUS's current blocker and exact receipts, not the first successful table found.

## Recipes for Core's authorized runner

These are acceptance specifications, not executable plans or authority grants.
Retain the existing numerical thresholds and original edge deadlines. Bind the
existing reviewed worker/fixture to the candidate before execution; do not invent
new timings from this table. For every trial authenticate Mega Park, local rider,
original input, loaded DLL, public/observed package identities, historical C++ OFF,
and actual physics cadence plus cached local step. Capture complete ordinals with
zero loss. A request, state 101, ticket, score label or screenshot alone cannot pass.

| Trial | Required observations and pass gate | Negative control / stop |
|---|---|---|
| Manual → Pivot → Manual → Ollie → Flip → bank | Reuse AC24 setup; continuous physical one-truck support, measured board and hips 180, continuing Manual through the real 9.2 s Ollie deadline, ascending native Flip actor, supported landing and new native bank before OFF/menu. Record original RT and full delivered turn trajectory. | No RT must not Pivot; stale/unrelated action cannot admit a new turn. Both-truck support, missing rotation or lost owner withholds downstream inputs. Test both balance/stance directions in affected offline coverage; retain required native direction cases. |
| Vert → Revert → Manual → ascending Flip → bank | Reuse AC01/P50 physical recipe, rebound to current identities. Qualify curved departure, real landing contact, measured board/hips Revert, seamless handoff and uninterrupted physical Manual; native Flip and bank belong to the same active line. | No trigger establishes native return; duplicate/expired trigger cannot gain another continuation. A later reacquired Manual or bank after OFF fails the chain. Label-link grading is supporting evidence, not physical rotation. |
| Level Out | Both LT and RT, ascent and descent, same qualified vert fixture; compare original and resulting physical velocity/orientation and actual supported exit. Preserve speed/delta bounds and no descent-to-ascent reversal. Include apex/low-speed cases required by retained suite. | No-input return; obstruction, incomplete footprint, stale query and ordinary Ollie must not authorize a transfer. A submitted velocity is not a landing. |
| Grind | Existing rail fixture: native rail contact/family and sustained grind, intended exit to native AIR/Flip if required, supported landing, new pre-OFF native bank. Compare entry/exit with baseline, retain rail owner evidence. | Near miss and stale rail evidence cannot pass from HUD or grind request. Stop on changed rail/map/owner. |
| Casper Flip | Start from accepted physical Manual/Casper setup, issue the retained Casper Flip sequence, observe actual native actor and intended rendered transition, physical continuation/landing and native bank. Separate custom Casper score from native credit. | Wrong order, stale edge, release/cancel and loss of support must not replay a Flip or retain pose/drag. AC23 direct Manual-return Kickflip is not Casper Flip acceptance. |
| Camera / stance | Ordinary physical 180 in both stance directions; correlate board/hips completion, native stance, heading and camera before/during/after landing; verify subsequent directional control. | No spin baseline, aborted/bail spin, and plugin OFF establish stock behavior. Ground RT Switch remains deferred; do not substitute it for ordinary 180. |
| Lifecycle | Exercise OFF, unload/reload, map change, owner replacement, input conflict; also retain existing focus/menu, disconnect, bail and error-stop gates. Trigger cancellation during pending and active work, then verify stock control and clean re-enable. | Held input across re-enable cannot become a new edge; old tickets/queries cannot execute; no retained pose, drag, pad masking or owned settings. Verify exact file/settings/database-sidecar restoration, stopped processes, plugin removal and rollback preservation. |

Independent review: prerequisites and outcomes are separated; downstream actions
must remain gated. All compound trials need independent physical continuity and
new native score settlement before shutdown. Non-atomic external measurements
need repeated agreement and explicit uncertainty, never interpolated success.
Do not batch map changes or destructive cancellation into a still-open score line.
Camera observations can accompany ordinary 180 trials; Level Out and vert combo
share setup but retain separate no-input controls. Flat Manual and Casper share
setup. Grind keeps its distinct fixture. Serialize input and console/telemetry jobs.

## Runner findings and avoided work

* AC24's seven-second balance-feedback cutoff was already corrected to the actual
  9.2-second deadline. Preserve its seven checks; do not create another timer.
* AC23 approach neutralization and AC22 speed-ceiling failures were prerequisite
  defects, not mechanic failures. Preserve the successful approach envelope and
  fail before plant input. Do not loosen geometry or speed thresholds to get a pass.
* AC21 raw-JSON/envelope mismatch should be resolved from retained bytes, never by
  replaying input. Validate the actual worker output contract offline before launch.
* `native_revert_link_result` could ignore an inactive event with NaN/infinite time:
  ordering comparisons and time-window filtering silently excluded it. This patch
  returns UNVERIFIED for non-finite/missing/non-numeric event clocks; regression
  mutations cover NaN and infinity. It does not strengthen label evidence into
  physical acceptance. External trusted bundle updates still require their normal
  review and digest pinning; editing this checkout does not update that runner.
* Runner/report/recipe changes need no DLL build. Luau-only changes need package
  identity and affected VM checks, not repeated native compilation. Compile once
  for the ownership fix, then reuse unless a native defect actually changes code.

## Transfer recovery audit

The preserved design is documented in
`../arcade-mode/research/vert-transfer-implementation.md`. It records a prior
whole-upstream/fork survey; this review did not independently repeat that survey.
Its native trials are not blanket transfer acceptance. Source exists in the
current tree too: do not cherry-pick the old branch wholesale over the SDK port.

`arcade_vert_air.h::vert_destination` supplies analytic reachability and category
policy: bounded velocity/energy change, descending approach, impact/along-surface
speed, downhill alignment; opposite normal gives Spine, angled gives Hip, lower
destination gives Acid Drop. `arcade_vert_runtime.cpp` samples distance and flight
time independently, requires three crest connection samples for Spine/Hip and
checks complete trajectory clearance. Preserve these tests and thresholds.

Current Luau `vert_input.lua::query_flight` calls only `Flight.level_out`, clears
an immediate 0.2-second footprint and submits through `program_air_motion`.
`vert_takeoff.lua::stage`, `submitted_native_level_out` and
`submitted_owned_level_out` explicitly constrain Level Out and reject destinations.
Changing a name or enabling an old switch therefore cannot recover transfers.

Required work, in dependency order:

1. Port destination classification, candidate ranking and distance/time search
   policy to Luau. Reuse vert_takeoff's origin qualification and vert_trigger's
   original 150 ms edge ownership; no second journal or trigger sampler.
2. Establish authenticated destination patch and crest facts through existing
   world query/local surface scope facilities. Confirm that exposed query results
   retain each static shape owner, freshness and world identity through execution.
   Where that contract is missing, add only a generic bounded SDK observation /
   validation primitive, permission-denial and stale/foreign-owner tests included.
   A Lua point/normal or a clear ray alone cannot stand in for owned support.
3. Reuse `program_clearance` and its shared cast budget, opaque ticket, original
   deadline and complete-footprint requirement for the full candidate path. The
   Level Out 0.2-second footprint cannot certify a 0.25–2.5-second landing arc.
   Candidate search must fit budgets/deadlines or refuse; do not extend the edge.
4. Generalize Luau staging and submission correlation to retained destination
   plans. Reuse `program_air_motion`, native_trajectory preparation and body_motion
   staging for the single write. Audit the current motion contract for destination
   physical-target alignment and planner reference velocity; expose only a bounded
   generic missing capability if demonstrated. Never restore the legacy controller
   beside this writer, continuously force velocity, or replace native gravity.
5. Retain destination/crest owner validation and cancellation through actual
   contact. Add destination-qualified physical landing and controllable-exit
   observation; a selected plan or predicted endpoint is not completion or score.
6. Replay the existing compound translated/rotated spine, hip, lower-transition,
   missing-crest and obstruction scenes through the Luau policy and shared SDK.
   Cover original-edge expiry, partial query, stale owner, unload and conflicting
   trick actors. Then one consolidated candidate build and bounded native trials
   for all three categories, actual contact/exit, flips/grabs/spins, native bank
   and OFF restoration. Retain separate no-trigger return and ground input controls.

Core review decisions: approve runner hardening independently; confirm candidate
and recipe bindings; schedule transfer implementation only within agreed scope.
The transfer plan is a source audit, not a claim that all generic query/alignment
contracts are already sufficient or that playable transfers have been recovered.
