# Validation patch integration

Cherry-pick the validation branch onto Core's candidate branch. No runtime rebuild
is required for these Python-only changes. Do not change the installed reviewed
runner implicitly: its normal external bundle review/digest update still applies.

Offline commands (from repository root):

```
python3 -B contrib/arcade-mode/test_release_sequences.py
python3 -B contrib/arcade-mode/test_robot.py
python3 -B contrib/arcade-mode/test_trick_batch.py
python3 -B contrib/arcade-mode/test_repair_balance_gate.py
```

`lab/release_sequences.py` runs retained evdev delta sequences through the existing
`ExperimentSession.run`. AC24 supplies Manual/Pivot timings and feedback through
9.2 seconds. AC23 supplies Casper entry/return timings; the Flip variant changes
the second pair to X/X, matching `casper_input.lua`. AC01 supplies the five-gate
vert/Revert/Manual sequence without changing its edge spacing. Four Level Out
variants use qualified ascending/descending gates; these variants are prepared
sequences, not previously accepted native captures.

Import `release_sequences`, keep one already verified ExperimentSession open,
and call `run_batch(session, worker)`. The worker adapter must supply:

* `waiters`: named physical predicates from the retained AC24/AC01 workers. Every
  required name is resolved before the first input. These predicates must verify
  original owner/freshness and the corresponding physical condition; never replace
  them with generic riding checks. New Level Out predicates remain to bind.
* `prepare(spec)`: verify candidate, Mega Park, local owner, physics cadence and
  fixture; arm/drain capture and establish a separate score baseline per trial.
* `configure_feedback(interval)`: configure the existing balance feedback in the
  nominal replay clock, excluding accumulated condition waits. None disables it.
* `finish(spec, delivery)`: retain captures, observe the bounded 14-second bank
  tail before OFF/menu and independently grade physical and native score evidence.
  Return `accepted: true` only after every required gate passes.
* `checkpoint(receipts)`: persist each result before another fixture begins.

Any unmet native outcome stops this batch; no failed input is replayed. Preparation
and collection stay in the reviewed worker rather than a second transport. The
dispatcher performs no installation, game launch, rollback or authority operation.
The retained fixture setup, observer, source/DLL/package pinning and final exact
restoration remain mandatory. This is not yet an end-to-end bound hardware bundle.

The subsequently located AC25 preparation supplies the owned Mega Park rail setup,
ordinary-180 and lifecycle workers. The catalog now includes its exact grind-pop-
Flip, LB rotation/steer/Flip and stock-packet schedules; RB is the mirrored shoulder
variant. `verify_release_preparation.py <AC25 preparation directory>` independently
compares six event schedules via AST literals without executing worker code.
All six comparisons pass. LT is evdev axis2, RT axis5; neither is a shoulder.

Outstanding bindings are the shared worker adapter, signed ascent/descent Level Out
predicates and lifecycle interventions. Reuse AC25's `stock-off-unload.template.py`
and `same-map-reset.template.py` after gameplay. Menu-mediated OFF/unload proves
focus then unload, not direct active-lease cancellation. The old rail was removed;
Core must establish a new owned fixture using the retained create/geometry/reset
checks. No existing coordinates or object identity are assumed live.
Do not present this patch as complete end-to-end hardware acceptance coverage.

Independent migration replay on the unchanged production modules passed using the
existing host reference binaries and pinned Luau VM: 1,076,159 takeoff/flight/live
adapter checks, 586,111 landing checks, 1,945,957 clearance checks, Casper policy,
phase, journal and seed checks, plus composed Manual/Casper/Flip/Manual at
30/60/120 Hz. These are offline results, not native acceptance. No reproducible
production defect was found in those runs; no speculative gameplay fix is included.

The AC25 Casper worker does have a reproduced runner defect: its bail assertion
rejects states101/102. SDK `balance_turn_link.h` identifies101 as native turn
progress. `repair_balance_gate.py INPUT OUTPUT` creates a separate corrected
worker, changing only that assertion to the retained bail range500..503. Existing
state100, one-truck, freshness, owner, phase and timeout gates are untouched;101
waits rather than passing. The utility refuses unknown, duplicate or already
corrected predicates. Core's original worker is never edited. Review and bind the
new copy through the usual frozen worker procedure; no DLL rebuild is needed.
