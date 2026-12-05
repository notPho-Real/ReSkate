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

The consolidated executable path is `run_release_workers.py`, using
`lab/release_worker_adapter.py` over Core’s existing frozen `execute` transport.
It serializes 49 fixed operations: setup, Plugins tab, page and trial for eleven
scenarios, then a stationary setup/page flow, stock OFF/unload and same-map reload.
Each existing worker retains its ExperimentSession lock and watchdog. One candidate
installation, game launch and final restoration serve the batch. Collection never
sets native acceptance to PASS; Core independently grades the retained evidence.

Preparation and integration (no DLL rebuild):

1. Run `prepare_release_workers.py --preparation <AC25 preparation> --observed
   <AC25 observed> --output <new directory> --rail-setup <Core reviewed setup>`.
   This requires the reviewed feedback worker 13810a44 and rate64 observation ZIP 5ba0d7e4
   (99,907 bytes, full file manifest 8d614567). It refuses the older Pivot template or
   a different package. Core verifies the installed package after its reviewed
   unload/reload and copies `RELEASE_PREREQUISITES` into authority's
   `release_prerequisites` before executing the batch. These pins are prerequisites,
   not native acceptance. Preparation corrects the 101 bail predicate, binds signed
   Level Out predicates and mirrors the RB rotation edge. It refuses changed schedules.
   Comment tokens are removed with exact AST and compiled-code equality; strings,
   docstrings and line numbers remain intact. Map-reset's inner watchdog is 150s,
   reserving 30s inside the unchanged 180s outer limit for cleanup and receipt return.
   The first setup enters from Core-observed gameplay. Later setups close the
   cancelled plugin page with the retained Insert edge before reset commands;
   the setup then reopens the page for Plugins/page/trial. Unknown setup preambles
   are refused, including an owned-rail setup without this reviewed entry flow.
   Select scenarios with repeated `--scenario` to omit unavailable fixtures.
2. Core binds the emitted templates through its existing process/candidate/fixture
   procedure. Unbound tokens are rejected before the adapter sends any input.
   The removed rail is never assumed present; a fresh owned geometry/reset receipt
   remains mandatory. Neither preparation nor this branch acquires authority.
3. `bind_release_transport.py <existing transport> <new transport copy>` extends
   only its fixed operation and LZMA-loader lists. All existing authority, package,
   worker, timeout and no-replay checks remain byte-identical. Core reviews/pins
   that copy and the payloads in its existing session; do not replace an active
   transport during another operation.
4. Core runs `run_release_workers.py --transport <pinned copy> --authority
   <existing handoff-authority.json> --checkpoint <new receipt file>` using the
   same selected scenarios. Existing started/result/uncertain markers prevent
   replay. The entry point verifies the transport hash before loading it. Every
   final bound worker's exact LZMA loader size is checked before the first operation;
   the existing strict 64KiB guard remains unchanged. Trials explicitly retain 120s
   outer timeouts and raw receipts.

The adapter refuses explicit native bails/offboard states, observer failures,
unconfirmed neutralization, error-only scoring observations and explicit failed
native assessments before the next reset. This is a failure gate, not a replacement
for Core's independent mechanic acceptance review. On failure its checkpoint marks
`cleanup_required`, `cleanup_owner=Core` and whether remote completion is unknown.
It never retries or starts teardown input while a previous remote worker may still
be finishing. Core confirms completion and uses its existing serialized close,
restore and preservation procedure. The normal lifecycle test tail is not full
session teardown and is not claimed to have run after an earlier failure.

`test_release_worker_adapter.py` executes the complete entry point with an inert
filesystem transport, tests every ordered job and checkpoint, and injects source,
map, capture, input-condition, authority and lifecycle failures. The offline run
never contacts hardware. `test_release_preparation.py` verifies that transport
binding changes only two literal lists and refuses changed Level Out schedules.

Level Out ascent now arms at nominal1.05s after the original approach gate;
descent retains2.35s. Both retain the700ms wait and100ms trigger hold. The old
2.35s schedule misses ascent in retained P50/P51. `replay_levelout_gates.py
<CAPTURE.json>...` verifies both signed windows against original native velocity,
owner, AIR201, contact and freshness evidence. Apex is neither signed case.
This replay establishes prerequisites, not acceptance of new physical inputs.

The default templates preserve the historical runup. For Core's newer reviewed
trials, pass `prepare_release_workers.py --worker FIXED_JOB=REVIEWED_FILE` for
each replacement trial. Overrides keep their timing and predicates, but receive
the same AST/bytecode-verified comment compaction and final loader preflight.
They cannot replace setup, lifecycle or package prerequisites, and the Manual
feedback worker still requires its exact reviewed pin. Core must review and bind those exact
workers through its existing procedure. In particular, the newer 2.4-second
stock-push approach needs its corresponding reviewed Level Out gate timings;
historical template preparation does not establish that approach as native-ready.
Raw JSON is the default, including Core's current 2.4-second stock-push worker.
Only for a reviewed compact trial envelope, pass `run_release_workers.py
--compressed-receipt-job FIXED_TRIAL_JOB` (repeat if needed).
This selects the existing frozen transport's strict decompression checks, and
does not introduce another decoder or permit arbitrary job names. The offline
entry-point regression exercises all 49 jobs with mixed receipt modes.

Lifecycle bindings use the retained `stock-off-unload.template.py` and
`same-map-reset.template.py`. They require complete input/camera capture footers,
stock raw/returned packet equality and fresh unload/reload/map receipts. The OFF
path is menu-mediated focus withdrawal, not a direct active-lease cancellation.
The independent active-owner/stale-input tests remain required offline evidence.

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
