# Owned native AIR submission

Experimental generic SDK interface: `reskate.input.program_air_motion`.

Required permissions: `input.write`, `skater.control`, `input`, `skater.read`,
`world.raycast`, `world.physics.observe`. Each permission is checked before
submit, poll, rollout or cancellation. No addresses or callable native handles cross
the sandbox boundary.

An RT clearance begin request can include `landing = {x, y, z}` in metres.
After clearance, one remaining ray can probe 20 cm above to 20 cm below
that location. The nearest authenticated static hit must agree within 6 cm.
For a near-vertical receiver the three terminal rays described below
instead select a horizontal probe extending 12 cm on each side of the
requested point. The static hit must lie within 2.5 cm of the hint,
within 5 mm of its height and face along the measured corridor.
Only the measured normal can guide the physical drive down a transition.
The probe shares the current ray and cast budgets. Missing evidence leaves
the ordinary flight path intact. Level Out omits the hint.

After successful submission, assistance follows the same unselected
flight toward that face during descent. A verified vertical receiver
can begin pitching near the apex so the board clears the coping. It preserves native position and
fakie direction. On an ordinary face the drive adds up to 2.5 radians per
second. On a steep face with measured upward normal component 0.12 to
0.35, the target uses wheel height and falling speed to approach the
tangent before contact. This correction uses up to 7 radians per second,
including any progress already supplied by the native drive. Both paths
respect the measured angular budget and give no landing credit.
For a verified lip with an upward component below 0.12 the target
approaches the wall tangent, up to 88 degrees nose-down. The drive
aims to reach that angle before the horizontal braking step, using the
same angular budget at 30, 60 and 120 Hz.

After RT submits the trajectory, the original held trigger can overlap
a subsequent B grab for that airborne episode. The grab owns the board
while held. Pitch must reacquire the same flight after release. A new
press or a changed action still conflicts.

On a confirmed stationary rail flip the ordinary 2.5 rad/s drive may
start during the short lift of a descending RT drop. This requires
the actual initialized actor, an uninterrupted departure from a held
rail and a measured downhill face. An upward release still published
as a rail frame supplies no approach speed. The quiet samples before
the release supply the height for any subsequent rollout calculation.

The AIR201 preparation callback updates the world and inverse motion
targets while preserving the local transform. The subsequent board drive
must match the original physics frame, the prepared board and the
published reference. Both stages independently check the current actor,
world and input. Only the second stage can authorize a correction of
horizontal speed. The native solver retains the physical body poses.

For a steep receiver, the native writer may reduce excess horizontal
travel during descent. It requires a rising transition in wheel
history, the same unselected flight and a fresh pitch request. The last
three rays after the swept arc must clear vertical strips 12 cm downhill
of the verified target, at centre and 30 cm on each side. Each extends
from 1.60 m above the target to 12 cm above it. Missing evidence,
a changed world owner, a new input or contact suppresses correction.
For a vertical lip the wheel can cross the entire arrival window in
one physics step. When this would happen, one preparatory brake may slow
outward travel above the coping. The wheel must still be on course to
clear the edge even if the next write never happens. Only the immediately
following physics step can complete the adjustment after braking. It must
confirm the new trajectory, renew pitch and pass the full checks again.
The final turn toward the wall requires the front wheel to have already
cleared its plane by more than one radius. Both steps together can change
speed along the approach by at most 4 m/s. Neither alters downward speed,
sideways motion, position or spin.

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

A configured control 15 rail approach has one distinct terminal state,
`trajectory_submitted`. The authenticated AIR setter accepted the bounded
query and the post-submit check passed. The receipt carries the query vector
in `trajectory_velocity` and omits `velocity`. No direct body velocity was
published. Native AIR retains selection, collision response and drive.
Only subsequent physical observations can establish a catch. All original
input, clearance, expiry and one-attempt checks still apply.

Passing nil cancels pending work for this caller. Replacing/cancelling the query,
reconfiguring/releasing the input program, losing gameplay input or changing the
native owner also withdraws authority. The input claim is never restored.
A later frame or fresh geometry cannot replay an attempted sequence.

The gameplay adapter reconciles asynchronous receipts with their retained
original proposal before processing the next physics-history page. A delayed
receipt records historical submission without changing newer motion or landing
observations. It does not invent an execution sample or treat queueing as a
completed flight handoff. Native acceptance of this migration remains outstanding.


## Guided transfers

`reskate.input.guided_transfers` is true when the host can steer a Spine
Transfer or Acid Drop after launch. Add `guide` to a submit whose clearance
used `require_lip` and the three-ray corridor:

```lua
guide = {lever = .70, gap = .12, settle = .12, rate = 6.5}
```

`lever` is the distance from the board to the rider's flight target in metres
(.3 to 1.2). `gap` is the board's distance from the wall on arrival (.04 to
.5). `settle` is how long the finished pose is held, in seconds (0 to .4).
`rate` is the turn limit in radians per second (2 to 7).

The host keeps the flight's own height. On each AIR201 step it moves the
rider's target across the lip and turns the board about the lip until it
faces down the wall. It stops at the first contact, a new owner or a different
flight, or after 2.4 seconds. A flip or grab suspends it. Later presses do not
end it. The receipt still reports only the launch. It cannot prove a landing.

## Optional landing speed recovery

After a submitted right-trigger flight reaches a matched downhill transition,
the caller may ask once for a grounded rollout on that ticket. Pass the original
ticket, first wheel-supported riding step and unit slope normal.

```lua
local receipt, why = reskate.input.program_air_motion({
    operation = "rollout",
    ticket = submitted.ticket,
    step = landing.context.step,
    normal = landing_normal,
})
```

The six motion permissions still apply. Poll with the same ticket. A pending
request has made no change. Admission requires the first supported step within 200 ms. Ordinary
slopes have a 200 ms execution window. A vertical entry (normal Y from 0
to 0.12, with 0.00001 tolerance below zero for floating-point noise) requires a matching steep wheel and a board pointing down the wall
in either stance at touchdown. It allows up to
850 ms to ride through the bend. Each step must show fresh wheel evidence
on the same static surface. Speed recovery requires at least 0.5 m of
descent and stable two-truck support on the flat. The writer rejects
conflicting motion, a new owner or a different flight. A submitted rollout
reports the resulting velocity and original sequence. It cannot prove the
next physics step adopted the change, award a trick or consume a new input.

The SDK sets the speed budget from the last two consistent approach samples
projected across the lip. For a Manual, both samples must confirm the
same truck, original press and supported balance episode. Near vertical,
a small sideways drift and the residual approach back toward the wall
are allowed only during descent. The normal flat exit checks still apply.
The rollout can recover losses plus up to 0.65 m/s, bounded
by 11.5 m/s total across the lip and at most 5 m/s or 90% of existing forward
speed added in one step. A verified stationary coping launch onto a steep
face can instead recover up to 80% of the measured drop's gravitational
speed, capped at 7 m/s. Each body gets the same horizontal component.
Vertical and lateral motion and angular velocity remain unchanged.

## Supported turns during an owned balance episode

The existing permission-gated input.program_turn also accepts an optional
balance_episode exact decimal string. It must equal both the original press's
episode and the current genuinely supported balance episode. A balanced request
cannot reserve landing support and must keep its original 150 ms deadline.
The same native Pivot actuator, contact checks and balance output owner execute
it. No body rotation is written by Luau.

An admitted Pivot still needs a new stance, a measured board turn and
a supported successor. A backward-to-forward Pivot can end with the hips
trailing the board. That path requires independent motion along the same
line before and after the turn, a 165–195 degree board rotation, at least
90 degrees of rotation in the hips in the same direction, and two support
samples after input delivery. A later RT press can only retire a previous
turn trace after the corresponding support transition has settled.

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


## Supported input reservations

An optional input.program definition can declare:

    balance_input = {
        prefix = 14, control = 15, window_ms = 300,
        cancel_controls = 0x31330,
    }

The numbers are plugin policy. Both channels must be distinct captured/observed
buttons 4–15; the terminal must already be a declared balance cancellation
button. The recognition window is 1–2000 ms. Conflict masks contain only original
button/trigger channels and cannot include the prefix or terminal.

After preparing its actual phase resources, the owner may renew
input.program_hold("balance_input", true, {input_sequence=balance.input_sequence}).
All four existing input.write, skater.control, input and skater.read permissions
apply. Renewal requires the exact currently supported balance input and a fresh
controller observation. The readiness lease expires after 100 ms.

The original controller path uses the existing sequence matcher. A same-episode,
same-owner/contact/action/stance prefix followed by the terminal provisionally
shields that terminal from cancellation. Nothing is claimed automatically.
The script must claim both original presses within 100 ms, then keep readiness
renewed while the terminal remains held. Claiming input proves no animation or
gameplay result; failed phase admission must explicitly withdraw readiness with
the same call and false. Partial claims cannot perpetuate a hold.

Other conflicting controls, support loss, expiry, owner/stance change and unload
retire the reservation. Release retires the terminal without ending the otherwise
valid balance. A rejected or released held edge cannot be revived by renewing
readiness; a consumed prefix cannot start another branch. The normal balance
lease, physical support checks and original endpoint behavior remain unchanged.

## Supported scalar resistance

input.program_resistance(request) requires input.write, input, skater.control
and skater.read. The request contains exact decimal string input_sequence and
balance_episode, plus finite numbers soft_limit, hard_limit, linear, quadratic
and above_limit. Limits are metres/second, linear loss is metres/second squared,
and quadratic coefficients multiply speed squared and original-step seconds.
Ordered positive limits are bounded by 100; linear by 100; quadratic coefficients
by 1. Zero drag is permitted.

The existing independently supported balance must still hold the exact input
and episode. Renewal lasts 100 ms and does not renew or fabricate balance.
nil revokes the caller's lease. Another plugin cannot revoke it. The same
permission checks precede renewal and cancellation.

The fixed original post-velocity callback applies the loss once per original
step. It preserves vertical/articulated motion and heading, credits collision
loss, never adds speed and never reverses travel. Unknown fast arrivals remain
native-owned until speed falls below the supplied soft limit. Support,
stance/action/owner changes, conflicts, stale original input, expiry and failed
native publication revoke execution; unload discards the budget. A missed
interval re-primes from actual velocity. Coefficient renewal preserves the
budget, so a caller cannot repeatedly erase collision loss. A successful lease
is not physical execution, trick completion or scoring evidence.

This exposes the retained resistance accounting, not a custom trick actuator.
The live Casper caller now supplies same-step material policy and binds its
controlled phase to this service. Native gameplay acceptance remains separate.


A request may include materials, an array of at most 32 distinct
{material="Metal", linear=0.75} pairs. Labels are printable copied names of
1–63 bytes; linear uses the same 0–100 bound. This requires observe_contacts in
the owned input program. No user-supplied packed material ID or native pointer
is accepted.

The physics executor resolves the current native contact through the live
world grid and requires a new original publication within the preceding/current
physics interval, with matching owner and cadence. Missing, mixed, stale or
unsupported material evidence uses the default linear coefficient. A script
tick cannot authenticate a material or extend the native evidence lifetime.
Original program_steps contact rows expose the optional support_material label
as copied read-only evidence; it is not itself an execution capability.

## Context exclusions and animated resistance lifetimes

A grounded input rule may set exclude_balanced=true. It excludes original
balance-tagged input from that rule using the existing matcher forbidden tags;
it adds no timing window or input delay. Other contexts cannot use this field.
A/held selection and AIR rules retain their existing admission.

A resistance request may include animation_ticket, an exact nonzero decimal
owned-player token. This additionally requires skater.animation permission.
The bridge verifies the requesting plugin owns that ticket; the original
physics writer checks the player's atomic lifetime both before reading and
before publishing motion. A lost player retires the lease and its budget.
Changing the bound ticket resets the old budget. No clip ID, raw native pointer
or Boolean animation-state assertion can substitute for ownership.

## Original contact response observations

Original physics contact records now include velocity_before and velocity_after
from the single completed native board processor. The shared contact feed can
retain states 200/201 as well as riding states 100/103, with unchanged permission,
source identity, publication age and original-step correlation. AIR reads require
the producing thread and unchanged selected state; they cannot use riding's
passive cross-worker readback exception. A landing, replaced owner/publication,
released subscription or expired record invalidates the AIR observation.

These copied vectors are measurements, not velocity requests. They grant no
collision-response suppression, geometry eligibility, contact hold or rebound.
The mandatory Wallplant path must still acquire its existing query and physical
transaction authority independently.
