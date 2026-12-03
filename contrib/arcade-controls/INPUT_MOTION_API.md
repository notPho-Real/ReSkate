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


## Supported turns during an owned balance episode

The existing permission-gated input.program_turn also accepts an optional
balance_episode exact decimal string. It must equal both the original press's
episode and the current genuinely supported balance episode. A balanced request
cannot reserve landing support and must keep its original 150 ms deadline.
The same native Pivot actuator, contact checks and balance output owner execute
it. No body rotation is written by Luau.

Original owner, contact/action generation, stance and airborne history must
remain coherent. Intervening ordinary physics steps are allowed; the actuator
starts from the independently read current physical pose. It does not reuse a
stale orientation. Foreign owners, missing support, changed episodes, competing
actions and previously consumed input refuse without starting another action.

input.program_press now exposes direction from the original physical press.
Its capture.controls.direction remains the current captured observation.
Gameplay chooses the turn side from the original field, then submits the exact
sequence and episode. Omit balance_episode for the existing landing path;
ordinary ground controls do not become a balance turn by supplying a label.

All existing input.write, skater.control, input and skater.read permissions apply.
Permission-denial, exact 64-bit identity and invalid-argument fixtures cover the
extension. Six-second native-state replay retains Manual support, both Pivot
directions, independent board/hips evidence, Ollie/Flip continuation and OFF
restoration. Actual native acceptance of the new Luau dispatch remains required.
