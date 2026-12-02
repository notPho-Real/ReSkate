# Owned native AIR submission

Experimental generic SDK interface: `reskate.input.program_air_motion`.

Required permissions: `input.write`, `skater.control`, `input`, `skater.read`,
`world.raycast`, `world.physics.observe`. Each permission is checked before
submit, poll or cancellation. No addresses or callable native handles cross
the sandbox boundary.

A caller first claims an original physical press through the existing input
journal and completes `input.program_clearance`. Submission accepts that query's
opaque decimal-string ticket, not a new owner, source frame or deadline:

```lua
local receipt, why = reskate.input.program_air_motion({
    operation = "submit",
    ticket = clearance.ticket,
    velocity = desired_velocity, -- three finite metres/second components
    gravity = measured_gravity,
    limits = {
        elapsed = .05, cadence = .00001,
        velocity = .3, position = .25,
    },
    cancel_controls = conflicting_buttons_and_triggers,
})
```

The numeric limits are caller-selected source-continuity tolerances; the API
also enforces format ceilings. It does not choose gameplay geometry, a trick,
a transfer direction or a new input expiry. The completed query retains its
original session, epoch, physical input sequence, native source step and
deadline. A final query check validates world/exclusion lifetime before queueing;
it cannot perform another cast or extend the deadline.

The fixed C++ executor runs at the existing post-velocity physics boundary.
It rejects changed owners, contacts/actions, stale input, conflicting native
actions, expired deadlines and motion inconsistent with the original sample.
The shared motion helper carries forward native velocity/gravity evolution
before preparing AIR and publishing the bounded body velocities. No angular
write, position teleport, scripted physics callback or persistent force is added.

Poll with `{operation="poll", ticket=clearance.ticket}`. States are `pending`,
`submitted`, `refused` or `none`; unavailable authority returns nil and a reason.
The receipt contains the original sequence, execution time, native frame
projection and applied velocity. `submitted` means the native AIR setter and
body publications completed. It does not prove solver adoption or gameplay
success. Partial publication is refused and never retried automatically.

Passing nil cancels pending work for this caller. Replacing/cancelling the query,
reconfiguring/releasing the input program, losing gameplay input or changing the
native owner also withdraws authority. The input claim is never restored.
A later frame or fresh geometry cannot replay an attempted sequence.

The gameplay adapter reconciles asynchronous receipts with their retained
original proposal before processing the next physics-history page. A delayed
receipt records historical submission without changing newer motion or landing
observations. It does not invent an execution sample or treat queueing as a
completed flight handoff. Native acceptance of this migration remains outstanding.
