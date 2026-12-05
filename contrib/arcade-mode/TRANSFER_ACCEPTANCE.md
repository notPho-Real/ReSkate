# Transfer acceptance runner

`lab/transfer_sequences.py` reuses `release_sequences.run_trial` and the existing
worker prepare/waiters/finish/checkpoint protocol. `matrix()` returns 36 trials:
all three transfers, both fixture travel directions, open/narrow geometry,
landing/airborne Kickflip continuation, and four cancellations per transfer.
`recipe(..., hz=30|60|120, trigger='lt'|'rt')` selects additional cadence/input
coverage. Core alone schedules native execution. These are independent of the
owner-playtest gate and need no new installation or launch per trial.

The module is not an installed capture adapter. Core binds its existing observer
and worker; no second polling loop or console line per physics row is needed.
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

* Keep bounded `program_steps` pages unchanged in `physics_pages` (32 rows/page,
  at most 128 pages), with their host monotonic capture timestamps in parallel
  `physics_page_ns`. Preserve every sequence/step; gaps or loss reject. This is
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
  `alignment_polls: [{observed_at, receipt}]`. Requires the SDK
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
