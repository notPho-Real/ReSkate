# Transfer acceptance runner

`lab/transfer_sequences.py` reuses `release_sequences.run_trial` and the existing
transfer facade prepare/waiters/finish/checkpoint protocol. `matrix()` returns 36 trials:
all three transfers, both fixture travel directions, open/narrow geometry,
landing/airborne Kickflip continuation, and four cancellations per transfer.
`recipe(..., hz=30|60|120, trigger='lt'|'rt')` selects additional cadence/input
coverage. Core alone schedules native execution. These are independent of the
owner-playtest gate and need no new installation or launch per trial.

The module is not installed on hardware. `lab/transfer_observer.lua` wraps the
owning observer's existing input calls before Program construction. Pass
existing reskate JSON/files/time/log services, candidate/session/epoch/owner
pins, a unique capture name and filename. The observer needs the existing
`files` permission. Call `finish()` from its normal stop path before unload.
It retains immutable proof projections, writes one bounded file, refuses a prior
file, and never installs a timer or independent poller. Identical page ranges
are retained once only when the complete snapshotted result agrees; changed
duplicates and lost history fail. Overflow is explicit and cannot accept.
Call `observe_alignment()` from the existing observer tick for cancellation
trials. At most once per 64 ms it brackets a read-only AIR receipt with two
unclaimed program_press reads. Both bounds are retained as `observed_before`
and `observed_at`; a cleared receipt must have been read after the cancellation
input, not merely have a later upper bound. No input or geometry authority is acquired. Repeated
unrelated press and enabled status calls are excluded from the capture.

Core's normal file retrieval supplies that file and its digest to
`transfer_capture.finish(spec, worker_receipt, fixture, path, digest, pins,
log_rows)`. In the existing `_read_logs_once`, immediately after
`out['logs'].extend(batch)`, call `transfer_capture.record_log_batch(out, batch)`.
Use `out['transfer_capture_markers']` as log_rows. Current AC27 timestamps AC15
only; this explicit hook extends that same collector read, not another thread.
The wrapper emits one small cursor marker per second plus a final marker
(at most two/sec). The collector requires each marker to identify a retained
native page and uses its host timestamp as an upper bound. Delayed file
retrieval never becomes capture time. A bank before the covering marker fails
closed. Reserve these two lines within the existing observer log budget.

The pinned-VM test runs this wrapper, production PhysicsInput, JSON-file
decoding, collector binding and grader at 30/60/120 Hz. JSON/files services
are modeled; real SDK permissions and filesystem I/O still need native checks.
It also drives the actual composed Program.poll for 36 seconds at 120 Hz
(20-second trial, 14-second bank tail, 2-second baseline), with the full SDK row
schema: 18,361 press/status calls retain 5,942 events, 10,766,105 encoded event
bytes and a 12,196,191-byte file. This fits the 12 MiB event/14 MiB file limits
and the SDK's 16 MiB JSON budget. The unprojected schema reproduced overflow.
The recorder omits balance/publication diagnostics and unused contact metadata;
it preserves full context/motion, input context/controls and every wheel
contact's required proof fields, including contradictory wheel contacts.
Duplicate comparison still uses the complete original page. This run uses
the recovered Core integration plugin at `ad6e11e8` via `--plugin-root`, not a
copied implementation. The default Core-only package also passes.
The volume fixture holds a native balance receipt with unknown input capture;
it exercises actual composed callback traffic and bounded AIR sampling, not
36 seconds of active transfer gameplay. Geometry-search receipts are excluded
except final clearance. Native active-transfer timing remains unverified.
Lifecycle release/status timestamps remain supplied by Core's native capture:
reskate.time.now and program_press.observed_at use different clocks. The
adapter never assumes a common epoch. There is no second polling loop.
Missing destination capture or physical waiters withholds input. Lifecycle
finish must release the program immediately after the short live-AIR trial,
before the observed installed lease expires, then perform the existing stock
packet check. Positive finish retains the post-landing trick and bank tail.

`lab/transfer_acceptance.py evidence.json` grades retained data offline and exits
nonzero on rejection. The JSON contains `recipe` keyword arguments, `receipt`,
and `fixture`. Synthetic tests are schema/negative-control tests, not native
acceptance. Run `python3 test_transfer_sequences.py` alongside existing release
sequence tests.

Receipt bindings:

* Capture `program_steps` as the versioned `transfer-proof-v1` projection above.
  The adapter validates cursors/loss before repacking unchanged proof rows into
  `physics_pages` (32 rows/batch, at most 256 batches), with conservative maximum
  covering-marker host timestamps in parallel
  `physics_page_ns`. Preserve every sequence/step; gaps or loss reject. Contiguous
  physical steps are this acceptance criterion, not an API promise. This is
  retained history, not permission to emit every row through the console.
* Bind exact candidate/source hashes, session/epoch/owner, original press,
  complete 72-cast clearance and AIR submission results as `trigger_receipt`,
  `clearance_receipt`, `motion_receipt`. Existing controller capture must be
  complete. A submission alone never proves body adoption or landing.
* `fixture` pins candidate, review SHA, exclusive nonoverlapping source and
  destination regions, surface normals, travel direction and current Mega Park
  geometry. Both original wheel pairs must publish authenticated static contacts
  inside the reviewed region. Raw memory bytes, UI labels and group IDs joined
  across flight cannot establish destination identity. Unreviewed or ambiguous
  geometry must fail the prerequisite.
* Native scoring uses existing Core previous-line records and host timestamps,
  a pretrial baseline and `trial_start_ns`/`menu_reopened_ns`. A persistent new
  line must first appear after captured destination landing, physical Kickflip
  continuation and supported return, before menu/OFF.
* For cancellation, pair existing AIR polls with native-clock observations as
  `alignment_polls: [{observed_before, observed_at, receipt}]`. Requires the SDK
  `alignment_expires` field from `fc46515d0d85ed46d7fe4589e8069dc3168cb880` and
  alignment fix `bb4635679997df05034a86432ec51684153ef0e5`.
  Enabled input cancellation needs prior installed alignment and then zero on
  the exact sequence/ticket before original expiry, original A input and later
  native motion. OFF/unload/map instead retain synchronous native release
  `{ok, session, cause, observed_at}` and completed subsequent program-status
  read `{read_completed, value: null, observed_at}`, plus existing qualified
  raw-equals-returned stock packet evidence. UI OFF alone never qualifies.

Native execution remains pending until Core binds these authenticated captures
and reviews physical fixtures. No DLL or gameplay acceptance is claimed by the
Python tests.
