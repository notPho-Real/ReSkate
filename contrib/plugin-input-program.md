# Bounded native input programs

Experimental client API. Requires both input.write and skater.control.
This is the first limited native execution path, not the complete gameplay migration.

reskate.input.program_prepare() starts the existing once-only installed-asset
loader without reserving input or requesting an action. It returns loading,
ready or unavailable. Both input.write and skater.control are required.
This bounded readiness query is allowed while a menu owns input. A plugin may
wait for ready before configuration; it must cancel its pending enable on OFF,
unload or map replacement. Unavailable is a completed failure, not a retry signal.
Ready establishes catalog availability, not native action or gameplay acceptance.

reskate.input.program(definition) compiles an immutable binding program and reserves
one original XInput controller (0–3). Recognition runs at the existing original
controller capture, before replacements. No Luau callback runs on an input thread.
program(nil) releases only the calling plugin's program. Configuration attempts
use the existing shared skater-control budget (20 operations per second), before
traversing the bounded schema.
Cancellation is always available even after that budget is exhausted.

    local ok, why = reskate.input.program({
        controller = 0, capture_buttons = 0x4000, capture_triggers = 0,
        gates = {positive_x=13057, negative_x=12800,
                 positive_y=12800, negative_y=13057, trigger=31},
        control_order = {14},
        direction_order = {8,2,4,6,7,9,1,3},
        rules = {{action="kickflip", context="airborne", window_ms=300,
                  steps={{source="button", code=14, edge="press"}}}},
    })

This example requires a stock native Ollie/Nollie already in flight. It does not
map an Ollie button or demonstrate the complete immediate-flip line. A refused
native request consumes the command rather than replaying it after a transition.

A recognized airborne balance gesture can retain its already-consumed footprint
while this program's own flip initializes or a physically released grab catches.
Retention uses balance.air_request_ms and the unchanged original timestamp.
The same owner, stance and flight must remain current, and every claimed event
must still be retained in the journal. A fresh command of equal/higher priority
supersedes it. No pending gesture can acquire support by elapsed time or replay
after landing. Physical support and authoritative native scoring remain separate.

## Schema and bounds

- gates: required nonzero raw axis magnitudes (positive ≤32767, negative ≤32768)
  and trigger threshold ≤255. D-pad wins over analog direction.
- axis_projection: optional interpretation of original direction edges. axis is
  x or y; positive/negative are nonzero magnitudes bounded like gates;
  axis_multiplier/cross_multiplier are integers 1–16. Qualification requires
  abs(axis)*axis_multiplier >= abs(cross)*cross_multiplier and the signed
  magnitude gate. Exact D-pad cardinal overrides the stick; D-pad diagonals
  are not projected. There is one immutable projection per program.
- control_order: unique physical controls, button bits 4–15 and triggers 16/17.
  D-pad buttons use the canonical direction channel.
- direction_order: all eight distinct direction codes, 1–9 excluding 5. Order
  controls simultaneous direction-edge ordering; neutral is not an edge.
- capture_buttons: uint16 mask; capture_triggers: bits 1/2; capture_axes:
  bits 1/2/4/8 for left X/Y and right X/Y. Defaults zero. Replacement affects
  delivered controls only; original journal/camera observations stay intact.
  Other original controls pass through. OFF/unload releases every mask.
- rules: 1–128 entries, each with 1–6 steps. Step source is button, trigger or
  direction; edge is press or release. Codes are physical button bits 0–15,
  trigger channels 0/1, or canonical directions.
- opposed_axis: optional boolean for exactly two opposing cardinal direction
  presses on the configured projection axis. Requires allow_intervening=true
  and simultaneous=false. Recognition coalesces sideways jitter within the
  same throw, preserving both original sequence identities and timestamps.
  Entering the cone inside an unchanged direction annotates that original
  unconsumed press; it creates no edge and cannot refresh its original expiry.
  Only a newly pressed or newly qualified terminal throw can match. These
  rules do not grant a new native action or bypass original context admission.
- action: kickflip, heelflip, impossible, pop_shove_it, hardflip,
  inward_heelflip, varial_kickflip or varial_heelflip selects the existing
  authenticated airborne identity, including its actual Nollie equivalent. ollie or nollie delivers the corresponding installed native
  held gesture; neither is a Pressure substitute. select_held recognizes a held
  command whose typed action is selected later by the owning plugin.
- repeat_limit: optional 1 (default), 2 or 3, supported only by ordinary native
  Kickflip/Heelflip. repeat_ms is an explicit original-edge interval, 1–2000 ms,
  required for a limit above one and zero otherwise. The terminal press must be
  captured and observed by control_order. cancel_controls may declare competing
  original controls. Nollie variants retain their single native identity.
  Extra edges use the original journal and a bounded two-entry FIFO while the
  parent actor is pending. They extend one held native gesture; they never
  submit another base actor. Original Prepare history, native extra-rotation
  count and actor observations govern admission and withdrawal. Late, wrong,
  stale or caught observations cannot restart the action. The original native
  entry/lifetime limits and delivered-neutral timing are unchanged. Request
  totals are delivery evidence, never physical rotations or native score proof.
- decision_controls: optional 18-bit physical dependency mask for select_held.
  Dependencies must be observed in control_order and captured by the program.
- after_release: optional boolean for grounded or rail flip/grab rules. It retains an
  original command for this program's own released native pop.
- context: airborne, grounded or rail, evaluated from the original terminal edge.
  Recognition is separate from native authority. The initial flip actuator
  independently requires an authenticated AIR episode.
- window_ms: 1–2000; priority: uint16, lower first, definition order for ties.
  allow_intervening defaults true; simultaneous and inclusive_boundary default
  false. Numbers must be finite integers.

The program reuses the existing event journal and sequence matcher. Physical
timestamps, ordering, whole-footprint consumption and expiry remain intact.
Startup-held input establishes a baseline without presses. Missing original
context cannot be repaired by attributing a later observation to an old edge.
A publication gap may retain authenticated transport ownership but grants no
new native action authority. An already admitted held setup is retained while
that owner proof remains fresh; selecting or releasing a new action waits for
current correlation. Physics observations and independent native interlocks can
still cancel the hold. A missing original observation remains explicitly missing.

## Held airborne left-stick bindings

Optional air_sticks declares 1–8 held mappings in this same immutable program.
It additionally requires input and skater.read. Each entry contains:

- control: one distinct captured button bit 4–15, present in control_order.
  It cannot also appear in any sequence rule.
- x, y: required finite native integers −32768 through 32767; at least one
  must be nonzero. These replace native left-stick output, not body velocity.
- prepare_control: optional distinct captured button bit 4–15. If present,
  preparation_ms is 1–500 and neutral_delay_ms is 0–2000.
  Without this button, both times must be zero or omitted.
- cancel_controls: optional 18-bit original physical conflict mask. It cannot
  include this mapping's source button.

A fresh AIR press qualifies immediately in the authenticated native AIR episode.
Optional ground preparation requires the original source press while the declared
preparation button is held. It emits neutral left stick only after the strict
neutral-delay boundary; it never rotates on ground. Preparation refreshes from
original ground publications while its button is held, and can carry into only
the next contiguous AIR episode within its declared bound.

The engine exclusively claims the original source and release in the existing
journal. A rejected press never becomes newly eligible merely because a conflict
clears. An already admitted hold may temporarily yield to conflicting controls.
Landing, lost observation/ownership, expired preparation, OFF or replacement
retires the hold; only a fresh physical press can start another command.
Startup-held buttons establish a baseline. Balance, rail, owned turns, pending
AIR motion and native grab selectors retain precedence. Ambiguous simultaneous
mappings emit no replacement. Original controller and physics ordering stays
native; no script callback runs on either execution thread.

Air steering uses its own native admission check, not the launch-gesture gate.
It may coexist with this session's exact pending flip ticket, or a grab whose
native owner, flight and original lineage are independently current. An owned
grab with a directional selector or transition still excludes spin. Foreign
actors, replaced animation blocks and unknown native grab state refuse output.
This does not authorize another action while the native actor is busy.

This is input delivery, not proof of a completed physical rotation, supported
landing, correct stance interpretation or native scoring.

## Native held launch gestures

An ollie/nollie rule must terminate in a captured physical button press. For
example, a grounded rule with action="ollie", capture_buttons=0x1000 and a
terminal button 12 press supplies the installed ordinary launch gesture.
Changing the action to "nollie" selects the actual installed Nollie recipe.
The API refuses missing recipes before taking controller ownership.

The terminal press owns its exact physical release. Playback uses the existing
native gesture scheduler; only original physics observations advance its clock.
Even a tap completed between output polls must deliver its setup before release
on a later native tick. Repeated polls do not advance playback. A held setup has
no gameplay timeout. There is no raw stick recipe or native state write API.

Initial admission requires authenticated ordinary ground, both contact bits,
no push, the same native owner and no native grab or pending actor interlock.
This first path does not admit Manual or rail launches. Native bail, unrelated
flight, stance changes, owner loss or conflicting native ownership cancel it.
The current native stance flag only supplies the existing gesture mirroring;
this API does not change or reinterpret stance.

An original AIR flip can wait for its own delivered pop endpoint using the same
journal and expiry. A grounded flip rule with after_release=true can also retain
an edge at or after this program's physical release, including A release and X
in the same controller packet. The event keeps its original ground provenance.
It cannot execute until the native pop endpoint was delivered and the original
physics producer has observed its jump and uninterrupted forward AIR transition.
The native flip service still independently requires rising motion.

Every physics publication checks the shared released-jump continuity contract:
native owner, selector, stance, phase progression, action/contact/mode generations
and flight/departure episode. Selection retirement preserves that pop's identity;
intervening tricks, reversed phases, new selectors, landing or unrelated flights
cancel eligibility. A pre-release press cannot be borrowed. The rule's existing
window bounds both initial recognition and waiting. No new delay or fabricated
AIR timestamp is introduced. This is not native gameplay acceptance; the owner
plugin entrypoint still awaits the remaining core paths.

Status additionally returns gesture_delivery (unavailable, awaiting, holding, releasing,
delivered, cancelled, unsupported), exact-string gesture_press/gesture_release, numeric
gesture_pressed_at/gesture_released_at and gesture_id. These report controller
delivery, not native execution, airtime, physical support or scoring.
These launch rules use the same input.write + skater.control permissions and
cancellation path as other native programs.

## Script-selected held commands

A select_held rule has the same captured terminal-button and native admission
requirements. It masks the physical command but delivers no guessed recipe.
The owning plugin reads original events and calls:

    local ok, why = reskate.input.program_decide({
        press = original_press, release = original_release_or_zero,
        through = processed_sequence, action = "nollie", valid_until = 0,
    })

This requires input.write, skater.control, input and skater.read, before native
access. Decisions share the 20-per-second configuration/control budget, checked
before parsing. press, release and through are canonical decimal identity
strings (release may be "0"). action is ollie, nollie or unsupported; the latter
withdraws setup with no substitute recipe. valid_until is zero or an exact
nonnegative millisecond deadline on the original input clock.

The initial decision expires 150 ms after the original press. Native owner,
ground support, current stance, native interlocks and exact press/release are
revalidated atomically. through must cover the latest dependency edge and cannot
exceed the journal tail. Future validity is bounded by the 2000 ms input window.
A dependency edge invalidates the old choice; an unchanged physical release
uses native cadence without requiring another script callback. At a nonzero
deadline the old selection cannot release. Policy must acknowledge a new choice
or unsupported status. The physical release freezes dependency tracking and
deadline evaluation; later input cannot reinterpret it. Once release is
delivered, retargeting is refused.

Status returns activation_cursor and decision_dependency as exact strings.
Subscribe at activation_cursor, not a later tail that could lose a quick first
press. On an evidence-change or native-publication-pending refusal, reread the current
receipt; do not reinstall the program or manufacture an edge. Ending an
already-owned hold may freeze its selection from earlier authenticated evidence
within the native lease; it cannot repair a missing release observation or admit
a new LT setup. Native execution still requires current correlated authority. Plugin unload and the normal
native cancellation paths revoke pending decisions too.

The Arcade Controls Luau adapter merges A/LT records through one common journal
cutoff and applies its existing setup policy. Tap/hold classification and the
Pressure threshold remain plugin policy, not SDK rules. These tests establish
ordering and delivery only. Actual callback latency, physical crouch/launch and
unsupported setup withdrawal require native validation.

## Ownership and lifecycle

One local-player program owns one controller output reservation and one native
action session. Packet replacements, a second plugin or the legacy gameplay
action owner can refuse admission. Invalid definitions and occupied destination controllers are rejected before
replacing a working program. A successful controller change keeps the exclusive
native session, cancels its old action, releases the old output and baselines
held input. No competing input streams run simultaneously.

Disconnect, focus/menu exclusion, capture conflict, native owner replacement,
clock reversal, native-action service loss, scene teardown and plugin unload revoke ownership. The plugin
must explicitly acquire a fresh program afterward; held controls are baselined.
Original pad output becomes available on release. Asset discovery stays on the
existing client maintenance callback.

reskate.input.program_status() returns nil for another owner or no program.
When the caller's own program was revoked, its second result explains the first
native ownership loss. Repeated cleanup preserves that reason; acquisition starts
a new lifetime. Another plugin cannot read it. This is a refusal receipt, not
permission to reacquire automatically or replay held input.
Otherwise it returns enabled, decimal-string session, samples, matches, requests,
input_sequence and action_ticket; numeric input_at (milliseconds); and delivery.
Exact identities never pass through floating-point Lua numbers.

Delivery phases are unavailable, armed, requested, intent, committed,
initialized, cancelled and expired. A request or initialized actor does not
prove physical completion, landing or authoritative score banking.

No raw pointers, native addresses, arbitrary calls, console execution or
progression writes are exposed. Both APIs reject callers missing either
permission before accessing the game, including release and status.

## Original press claims

reskate.input.program_press(control) reads the retained original press for the
calling program. It additionally requires input and skater.read. control is a
physical button index 0–15 or trigger 16/17; only observed controls have presses.
Before the first edge, sequence is "0" and only current is meaningful. This
baseline never manufactures an edge from a held input.

The receipt contains decimal-string sequence/release_sequence, numeric at,
release_at and observed_at in the native monotonic millisecond domain, released,
claimed, and separate origin/current/release_origin native observations. release_origin is
meaningful only when released; it is the original release observation. Those observations
contain valid, owner_episode, contact_revision, action_revision, mode_revision,
flip_wait_revision, selection_revision, step, airborne_episode, air_departure,
sampled_at, state, mode, contacts, request_flags, airborne and rail_family.
All generation identities are exact decimal strings. No pointers are serialized.

selection_revision identifies uninterrupted observation of the same native
selection object. It remains stable when that object changes trick, or a
contact/mode/state publication changes action_revision. Missing selection reads,
object replacement, owner changes, bail and observation interruptions retire it;
a later observation cannot reuse the old generation. Unknown identity is "0".
This is correlation evidence, not an actor handle or proof of trick execution.
flip_known distinguishes a measured flip_id (including native idle -1) from
missing data, where flip_id is absent. airborne_started_known similarly gates
airborne_started_at, the original first observed physical AIR time. These
fields share the existing read permissions and confer no execution authority.

capture contains the latest original packet from this program's capture, read
atomically with tail: known, at, buttons, left_x, left_y, right_x, right_y,
left_trigger, right_trigger and context (the original native observation).
Axes are signed native 16-bit values and triggers are 0–255. known is false
until the first physical packet; context.valid can independently be false.
Use capture.at/context to advance input policy through that cutoff, not the
later client read's observed_at/current. Otherwise a delayed publication can
appear older than a policy clock incorrectly advanced by the client.
This is observation only, behind the same four permissions as press reads.

program_press(control, sequence) atomically claims that exact original press and
its release when present. sequence must be a canonical nonzero decimal string.
An expired, missing or already consumed press cannot acquire ownership.
A completed older press remains claimable while its whole footprint is retained;
claiming it cannot transfer ownership to a newer press.
Initial claims expire after the existing bounded 2000 ms journal window; an
already owned hold does not expire merely because the player keeps holding it.
Its later physical release is automatically consumed in the same journal.
Repeated claims by that same script owner are idempotent. A compiled action's
consumed footprint cannot also be claimed by script.

The claim authenticates native/controller ownership, not a gameplay context or
actor. Plugin policy must inspect origin and current separately. It must never
reinterpret an airborne edge as a later ground command. Missing original
publication remains missing; current cannot repair it. A claim performs no
jump, stance change, transfer or balance action. Reads and claims are bounded
frame operations and do not spend the configuration budget.

program_press(control, {after=cursor}) returns the next retained physical press
for that control, in original order, or nil when caught up. Every receipt has a
decimal-string cursor and tail. cursor identifies that press; tail is the
journal's current global sequence at the read. Subscribe from the program's
activation_cursor. For multiple controls, capture one tail before reading them,
process only that common prefix and advance idle cursors through that prefix.
This prevents later channel reads from skipping concurrent earlier events.
Drain ordered reads before updating the held press. This preserves multiple
complete taps between script callbacks. A history overrun or ahead-of-tail
cursor returns lost=true with sequence="0" and a new tail cursor: discard
pending policy state and baseline, without replaying retained fragments.
Script and compiled-action claims have distinct owner bits in the same journal.
No second recorder, synthetic event or scripting callback is added to input capture.

## Verification and remaining work

Production-adapter fixtures cover original-edge delivery, refused requests,
Nollie identities, competing ownership, release, disconnect, focus loss,
publication gaps and clock reversal. Host tests cover schema and both
missing-permission cases. Windows results are recorded in the integration
status. These fixtures do not establish native gameplay.

Ordinary held launch/setup is connected in the development module. Manual/rail
launches, repeated actions, balance, vert, camera and
other gameplay paths still need connection. Native flip-service startup still uses the
preserved runtime composition; removing that legacy dependency remains migration
work. Measure native callback cadence and end-to-end latency on the representative
migrated candidate before owner testing.


## Bounded steering hold

program_hold("steer", active) requires input.write, skater.control, input and
skater.read. While it lasts the game does not see left and right on the left
stick, so the board rolls on straight and a plugin can give the player's left
and right another meaning. The plugin still reads the real stick, and up and
down still reach the game. A renewal lasts at most 100ms. It is accepted only
while the board rides (state 100, on the ground) and ends by itself when the
board leaves that state. A false request is idempotent and cannot end another
plugin's hold. `reskate.input.steer_holds` is true on a host that has it.

## Stick holds for a lip

program_hold("rest", active) keeps the whole left stick from the game while the
board rides, turns on a face, brakes at a lip or stalls on one, and holds back
the nose and tail pressure of a direction pressed there. program_hold("lip",
active) gives the game straight down instead, which it stalls a board on a lip
with; it ends when the board is caught or leaves the ground. The script still
reads the real stick. Both last 100 ms, need the same permissions as "steer",
and exist when reskate.input.lip_holds is true.

## Bounded native push hold

program_hold("push", active) requires input.write, skater.control, input and
skater.read. It renews stock native push input in the caller's already reserved
program output; it does not create another controller writer or accept a
velocity. It is an O(1) renewal, like input.write, outside the configuration
rate budget. A renewal lasts at most 100ms and requires fresh original capture.
A false request is idempotent and cannot cancel another plugin's hold.

The capture receipt includes push_permitted from authenticated native riding
support. This is advisory: current ownership, contact and action interlocks are
checked again before renewal and delivery. Physical buttons/triggers, right-stick
preparation, stale observations, owner changes and cancellation revoke delivery.
Native one-truck push recovery uses the same bounded support contract as the
preserved controller. It is not proof of a sustained Manual.

A launch recognized during this program's own delivered push can retain that
specific recovery. Only the interrupted push request may clear during the
transition; leading-foot changes or a restarted push invalidate it. The original
receipt is never rewritten. Generic pop continuity remains strict for callers
without this owned-push proof.

The standalone plugin uses its existing automatic-push policy, original raw
axes/capture time and reskate.board.motion().velocity. Native acceleration owns
cadence and top speed. The module is wired to the development native program;
the public entrypoint remains gated until the remaining gameplay systems are
migrated and the exact package is verified in game.


## Original physics intervals

program_steps(cursor?) requires input.write, skater.control, input and
skater.read. It observes only the calling plugin's active input-program session;
it does not create or authorize a native action. Each cursor has exact decimal
string fields session, epoch and after. program_status().physics_cursor is the
original activation boundary. Omitting a cursor subscribes at the current tail
without replaying earlier intervals.

The returned page has status (baseline, ready, reset or ahead), cursor, lost
(an exact decimal count) and up to 32 rows. Missing ownership returns nil.
At most 256 intervals are retained in the existing bounded journal. Overflow,
same-owner reconfiguration and foreign sessions are explicit; readers must not
manufacture missing dt or silently attach to another episode.

Each row contains sequence, original at/seconds, pointer-free native context,
and the original input capture. Input includes raw axes/buttons/triggers plus
controls from the same native normalization: available, buttons, stick_buttons,
pad_buttons, triggers and direction. The input timestamp is not renewed by a
client read. A capture from after the interval is unavailable for that interval.
Consumers still check input freshness before applying a balance correction.

A definition may opt into original-step motion with observe_motion=true
(default false). This requires input, skater.read, events.physics and
events.physics.geometry in addition to the configuration permissions. Motion
is read once in the original physics callback, sharing the existing read when
a physical balance turn also needs it. Polling never rereads native geometry.

With both physics permissions each row includes motion. Its known flag is
false when motion was not requested, native data is unavailable, the native
state/owner changed during the read, or a component is nonfinite. Unknown
samples contain no vectors. Known samples contain three-number arrays:
board_position, board_up and board_forward from the native board-reference
body (body8), and velocity from the existing physics reader (board-root
velocity while riding). Board-reference position is not the board-root
position. root_known and, when true, root_position separately report the
authenticated motion-root body0 position. Missing root data never falls back
to body8. Neither position is a wheel contact or ramp clearance proof. Without the geometry permission,
the entire motion field is omitted even if the service supplies a sample.

A definition can independently request observe_contacts=true, with the same
input, skater.read, events.physics and events.physics.geometry permissions.
It acquires its own bounded subscription to the original board-contact
processor. Reconfiguration replaces that subscription; disable, bail, unload
and native owner replacement release it. Another consumer disabling its own
subscription cannot revoke this one.

With both physics permissions each history row also includes contacts.
Unknown samples contain only known=false. Known samples retain the original
publication identity, sampled_at, seconds, state, state_after and at most64
records. Publication is an exact decimal string; sampled_at is not renewed by
the history reader. Native state and timestep must agree with the original
physics row. The existing100ms contact freshness bound and exact cross-worker
record corroboration remain in force. These are guarded native observations,
not an atomic world snapshot.

With both physics permissions each row also includes publication. This is a
separately timed, read-only native observation; it never replaces row.context
or admits an action. When observe_motion is enabled, two guarded current-state
reads must retain the same owner, full native sample and original publisher.
Missing, future, expired or changing observations return only known=false.
A known publication contains at, state, mode, contacts, request_flags,
mismatches, motion and support. State/mode/contact differences from the original
publisher are retained explicitly in mismatches. The motion includes a known
root; support independently retains its original contact time and serial,
matching the live state and callback cadence. Unavailable support remains
unknown. These are correlated reads, not an atomic physics snapshot.

An original AIR frame and a later live ground observation therefore remain
distinct. Inconsistent body state stays excluded from the ordinary row.motion,
row.contacts and physical-balance admission. Polling replays the copied record
without reading live native state. Neither the live clock nor support can
create a new input edge or renew input authority. Without either physics
permission the entire publication field is omitted.

Each record contains point/normal arrays, bone, kind, categories,
packed_material, identity_valid, static_body, categories_known and owner_known.
world_group, shape_group, body_group and owner_group are small integers that
compare identities only inside this publication. Zero means unavailable.
They expose neither pointers nor persistent world/entity IDs. Consumers must
not compare them across publications or pass them as native action authority.
Owner facts use the existing authenticated allocation/generation and owner
table checks; absent ownership stays unknown, even on static geometry.

surface_revision is an exact decimal string for equality across publications
of the same subscription. It identifies a revalidated static shape, body and
owner incarnation; "0" means unknown. The native service retains at most128
incarnations per reader and never reuses an issued revision. A matching contact
renews continuity only at its original publication time, within100ms of the
previous observation. Client reads cannot extend that deadline. Missing reads,
owner replacement, clock reversal, native generation changes and subscription
retirement invalidate continuity. Capacity or counter exhaustion returns "0".
The revision is neither a world handle nor permission to act on a surface;
current support and action ownership must still be verified independently.
No new permissions or native writes are introduced.

No Luau runs in the contact hook. The original native processor runs exactly
once with unchanged arguments. The256-interval native history is fixed-size;
the client makes a bounded heap copy of at most32 intervals to avoid large
contact pages on its stack. Permission denial precedes native configuration;
without either physics permission the entire contacts field is omitted.

Native context exposes contact bits and request_flags as observations only.
They are not interpreted as a relative Switch stance or confirmed balance.
No owner pointer, selector pointer or native function is exposed.

The Lua physics consumer drains at most eight pages per call, rejects stale
ownership/history, and never replays a cached interval to match client FPS.
The balance model consumes each original admitted interval once. Native physical
support and action ownership remain separate prerequisites.


## Owned balance delivery

A program may declare balance={acquisition_ms,air_request_ms,
airborne_retention_ms,entry_cancel_buttons,cancel_buttons,
entry_cancel_triggers,cancel_triggers}. Each time bound is an integer from 1
through 2000ms. Button masks are 16 bits and trigger masks are two bits.
This configuration additionally requires input and skater.read, alongside
the existing input.write and skater.control permissions.

The balance_rear and balance_front actions require an original
opposed_axis pair and a ground or airborne context. Recognition reserves the
same native output stream used by the program. It delivers the existing stock
balance pressure; it cannot set contact or manufacture native support.
Subsequent original truck contacts must independently admit the balance episode.

reskate.input.program_hold("balance",active,{input_sequence="..."}) renews
or releases only that exact gesture, with the existing 100ms native input lease.
All four permissions are required, including for cancellation. Late callbacks
cannot cancel a replacement input. No gameplay duration limit is imposed.

Program status and each original physics row include balance:
pending, holding, releasing, supported, airborne, ended, direction,
recognized_at, and exact string identities input_sequence, episode,
integration_step. A hold receipt is not physical support. Integration requires
an original supported physics interval; a client callback is not a new interval.
These observations do not acknowledge animation, a trick or score banking.

reskate.input.program_end_balance("putdown"|"bail",{input_sequence="..."})
requires the same four permissions and current independently supported ownership.
Putdown retains owned neutral output until subsequent original contact confirms
physical exit; requesting putdown is not completion. Bail queues the existing owner-bound native
impact request, preserving No Bail and selector-delivery revalidation. Acceptance
means queued, never that the native bail happened. Repeated, stale, foreign and
unsupported requests refuse. Unload/replacement cancels only this program's
pending impact atomically by serial, and releases its reserved controller output.

The standalone development module combines this delivery with its Luau Manual
balance policy and original-RT Pivot binding. Vert handoff and authoritative native banking integration
remain migration work; the public entrypoint still does not
enable an incomplete gameplay implementation.


## Supported balance turns

The balance_turn_frontside and balance_turn_backside actions reuse the existing
native turn playback and successor-contact history. They require a declared
balance policy, original balanced context and a captured terminal button/trigger
press. The balanced tag records an independently supported owned episode at
the physical edge. Ground and landing triggers remain available to their own
contextual policy; they cannot be consumed by an ineligible Pivot rule or retagged
after entering balance. They cannot initiate an ordinary ground Revert: current independently
supported balance, the original same-owner physics frame, corroborated native
orientation and an unexpired balance renewal lease are mandatory.

An optional rule direction selects the normalized direction at the original
terminal edge (zero for neutral; 1–9 excluding 5 for directions). Later stick
motion cannot redirect that edge. The plugin owns directional bindings and
priorities; the native kernel retains exclusive journal consumption.

Native state101 entry retires the request deadline; a contiguous original
101-to100 return with a corroborated fakie change admits successor pressure.
The existing balance episode still needs two subsequent consecutive original
truck-contact observations to restore support. Neither phase admission nor
the fakie change proves physical board/body rotation or scoring.

The same original balance input and episode retain pressure through the turn.
Luau pauses dynamics while support is unavailable and retains the meter; it
does not reset balance duration at the successor. Cancellation, owner replacement,
native interlock loss, expired renewal and unload stop playback. Rejected and
held triggers cannot become delayed turns when support returns.


Balance receipts also include turn evidence: status (inactive, tracking, rejected
or observed), rejection reason, exact transition/episode/completed_step identities,
original started_at/completed_at, and independent board_radians/body_radians.
The existing physical verifier requires same-owner original board-reference and
hips observations, supported rotation and a settled successor. Delayed hips
convergence retains the original bounded window and unchanged tolerances.
Missing or invalid physical observation rejects the evidence without cancelling
an otherwise independently admitted native action. An observed turn is not
native trick scoring or a bank receipt. No pose pointer or arbitrary state access
is exposed; the same interval observation permissions apply.

## Directional policy migration

The development Arcade Controls plugin supplies one terminal-direction rule per
existing single-press flip. It reuses its migrated binding table; the SDK knows
no controller-direction-to-trick mapping. Native identities are shared with the
retained controller registry, and the same actor service checks rising flight.
The ground follow-up path preserves the identity of its own released pop even
after the native jump selector retires. Later stick changes cannot rewrite an
already consumed X press. Repeated/held variants require their separate existing
native execution contract; this change does not simulate them as single flips.


## Held native grabs

A rule with action="grab" declares a closed native grab name in grab and an
optional 18-bit cancel_controls mask. For example, grab="nosegrab" selects the
existing native Nose family, selector and actor profile. Raw actor IDs and
unknown names are refused. The rule must end in a captured button press; both
trigger channels must be captured for native hand input. Its own terminal button
cannot be a cancellation control. Permissions remain input.write and skater.control.

The plugin supplies bindings, directional selection and conflict policy. The SDK
uses the original journal edge, timestamp, release and native flight identity.
It forwards quick releases to the existing native lease: native actor advancement
and pose acknowledgment determine initialization/catch, not an invented pulse.
Only the existing hand/selector/foot controls are delivered. Stance mirroring
uses the same qualified native leading-foot convention as the retained adapter.

Grounded after_release requests can follow only this program's delivered native
Ollie/Nollie. A pre-admission release stays released. A held trigger already
claimed on the ground cannot become a new flight command merely through takeoff.
Uncorrelated observations grant no hand output; original landing, conflicting
controls, controller loss, focus loss or owner replacement cancel the lease.
Native service and controller reservations are acquired together, with rollback
on failure. A stale caller cannot cancel another session.

The development plugin now declares the existing basic BS and seven supported
single-press directional grabs. The unavailable Madonna binding is not mapped
to another trick. Repeated-grab/fingerflip bindings and complete grab-to-balance
combo acceptance are still migration work. Existing retained native playback is
preserved independently. Program request counts prove input admission only;
they do not prove native actor execution, animation completion or score banking.


### Input-bound cameras

A control plugin may reuse the existing camera writer while tying its lifetime
to its original controller program:

- camera.framing() requires camera permission and returns distance, height,
  pitch in radians and vertical fov in degrees from the existing native-camera
  measurement. It acquires no camera and changes no native setting.
- camera.bind_input(session, epoch) requires camera, input.write and
  skater.control. Pass the exact decimal strings from program_status().session
  and program_status().physics_cursor.epoch. The native service also binds the
  actual controller and native owner. Reconfiguration invalidates the old epoch,
  even if the native action session is reused.
- camera.input_anchor() requires camera and skater.read. It returns the current
  native entity root as position and quaternion rotation, or nil unless the
  caller's bound input owner is current. It reuses the existing native follow
  capture and verifies the same owner before and after; rendered animation
  offsets are not a camera anchor.
- Existing camera.set/look calls renew a bound camera for at most 150 ms.
  Camera application independently rechecks original input freshness, native
  owner, configuration epoch, focus and gameplay availability. No Lua callback
  runs on the camera application path.
- camera.release() or camera.bind_input(nil) releases both the caller's camera
  and binding through existing restoration. Unload uses the same cleanup.
  A failed/expired binding never falls back to unbound camera output. A plugin
  must explicitly release or rebind. Unbound upstream camera behavior is unchanged.

The development Arcade Controls program accepts reskate.camera as its optional
third constructor argument. Its Lua follow/orbit policy uses these general
interfaces and original program_press capture; replacement stick output never
feeds camera input. These APIs do not establish frame presentation or native
restoration acceptance; that remains an exact-candidate gameplay check.


## Native rail input methods

The closed rail_align, rail_nose and rail_tail actions select the retained
native right-stick alignment or pressure method. A rule must use one originally
captured button press, declared in control_order, and an airborne/rail context.
A grounded after_release rule can only follow its own released launch; it does
not admit ground skating to a rail. The plugin chooses bindings and priorities.

The native adapter retains the same original held button across continuous AIR
and rail-family physics observations. Release, conflicting controls, another
stick/action owner, missing or stale physics, owner replacement and OFF cancel
it. A published physics frame may precede listener dispatch; consuming its
unchanged original evidence is safe and the identical callback is idempotent.
No polling refreshes a native timestamp. These methods supply no geometry,
named grind, native actor completion or score authority. Named grind and lip
methods remain unsupported; no unrelated pressure action substitutes for them.


## Rail departure and follow-ups

An ollie/nollie rule with rail context requires its exact installed from-grind
recipe. Script-selected setup remains ground-only. The native rail selector owns
the resulting jump identity; original release and every native transition bind
subsequent requests to that transaction. The shared native continuation accepts
only the retained 400–406 to 701 to AIR progression and the existing owner,
selector, stance and generation checks.

Native Nollie/Quick Ollie may leave before physical release. In that case the
stick owner ends immediately; a read-only departure proof retains at most the
rule's original window for A release. It issues no extra pop. Missing release,
expiry, changed owner/selector/jump or interrupted physical history refuse
follow-up admission. The original timestamp is never renewed by polling.

Only the preceding admitted rail-pressure lease may retire its still-held
button when the pop replaces it. It remains a consumed command through the
same follow-up grab; releasing/repressing it makes a fresh conflicting input.
Grab release remains the original B release. Native action request receipts
still do not prove a physical trick, support, combo continuation or score bank.


## The game's own moves by name

input.program_moves lists the moves this build can ask the game for, each with
the place it starts from: grounded, or grab for a fingerflip or a body flip out of a held grab.
input.program_flips lists every flip a rule may name. Both are absent on an
older build. They need no permission to read.

A rule names one with action="move" and move="boneless". It takes the four
permissions of a claimed press. Plants and slides use context="grounded", a
fingerflip or body flip context="airborne". The last step is the press of a
captured button; for a body flip it may also be a direction, with the grab's
button as modifier.
When the move cannot start, the press goes to the held jump rule of that
button, so a jump is never lost to it. A move on the ground may share its button
with a held stick, which only turns a flight.

A plant that starts can still wait for the game. If the hand or foot has not come
after 400 ms, the press becomes the jump. A rule may set wait_ms, up to 2000. input.program_move_wait says that the
host knows it. An ordinary push keeps the feet for about 1.3 s, so with a shorter
wait a No Comply during a push is the jump at once. After a refusal, the presses
made before it do not ask for the same move again.

program_move({move="boneless",control=8,sequence=press.sequence,
valid_until=deadline}) starts one from a press the plugin judged itself. The
press must be the latest of its button and unused, or already claimed by the
same plugin. A body flip may name the press that holds its grab, however old.
It returns nil and a reason when refused, and leaves the press.

program_status().move holds name, phase, sequence and at. preparing: the
controls are being given. entered: the game shows the move. ended: a slide or
body flip that was entered is over. refused: the game did not do it, and the pad is given back.
Only entered, or ended, proves the move.

front_flip and back_flip keep the grab and hold the left stick up or down.
frontside_roll and backside_roll hold it down and to a side, and the same names
with _forward up and to a side; if the game does not take the first place of
the stick, two more are tried. The phase is entered when the game itself says
that the flip has started, and the stick then goes back. The game gives one a
flight, and only with air enough. It turns by itself from there, and records a
wipeout if the hands let go before the skater is upright and falling. So when
the player lets go early, the hands stay on until then, or until the landing.
ended: the turn is over. refused: it never started, and the grab goes on as an
ordinary grab. No spin or pose is written.
While a plant or slide starts it has
the whole pad; later presses wait as press_wait allows.

The service gives controls and three gameplay options (front foot controls and
No Comply), for as long as the move needs them. It writes no state, animation
or launch. The player's own settings are never changed.

press_wait.launch_ms (0 to 1000) keeps an Ollie's or Nollie's launch open for a
flip while the board rises and just past the top, counted from letting the
jump button go. Without it
the game closes the launch about 0.11 s after the takeoff, and a flip asked for
later only comes from the game's slower gesture in the air. Landing, a grab or a
move that steers the flight ends it early.

push_keep_ms (0 to 500, needs stick_push) keeps the push button down when a
reading of the skater fails or runs ahead of its physics step, for at most this
long after the last clean one. The stick, another button, a trick, the script's
own program_hold("push",false), or the board leaving the ground end the push at
once. With it a script leaves the hold alone when program_press has no valid
context, and only lets go when it means to.

keep_left_over_grab (true or false, false when left out) turns off the clearing
of a grab family that a landing left in the game. With it on, a grab straight
after one that was cut short by the landing can come out as another one.

## A second press for another flip

A flip rule may add upgrade="shove_it_360" and upgrade_ms, at most 500. A second
press of the same button within that time gives the second flip. The first press
is never kept back. While the game has not taken the first flip the second takes
its place; after that it waits its turn and follows. It needs press_wait.air_ms
of at least upgrade_ms.

## Original-input supported turns

With input.write, skater.control, input and skater.read, a program may declare
support_turn={waiting_ms=1500,publication_ms=150} alongside its balance policy.
The caller chooses these windows: waiting_ms is 1–2000 and publication_ms is
1–150. Omitting the declaration disables this path.

program_turn({control=17,sequence=press.sequence,valid_until=deadline,
side="frontside"}) requests the existing native supported-turn trajectory.
The optional reserve=true consumes that exact original press without starting
native execution. The same sequence, control and side may later be submitted
with reserve=false (the default) and an equal or earlier deadline. Only this
explicit reservation can be completed; a prior script claim cannot be converted.
Repeated reservation is idempotent and never extends its original lifetime.
Reservation does not prove physical support or produce turn output.

The sequence is an exact decimal string; valid_until is a positive, exact
numeric millisecond timestamp, bounded by the original press plus
balance.air_request_ms. Side is frontside or backside. Requests share the
20-operation control budget and require all four permissions.

The control must be captured and listed in control_order. The latest original
press on that channel must remain unclaimed, with its complete retained
press/release footprint. A completed quick tap remains usable; a later press
supersedes it. Claim and admission happen atomically. A prior script claim,
Pivot, transfer or another native rule cannot also execute this request.
The caller must select its gameplay context and deadline; the API does not
recognize a ramp, bind a ground trigger, or assert a landing Revert.

Execution independently requires fresh native state100, both trucks, no push,
an idle authenticated selector and uncontested native ownership. An AIR-origin
press must belong to the immediately preceding flight; a ground press cannot
cross an unrelated native action. An immediate AIR request without support is refused
without claiming the edge. An explicit reservation may instead retain the
same flight through landing, inside its unchanged deadline. It suppresses
automatic push renewal and competing balance admission while waiting; original
direction events stay in the sole bounded journal for a turn successor.
Expiry, controller loss, ownership changes, conflicting input, OFF and unload
retire the reservation. Retirement never makes the consumed edge reusable.

A supported-turn policy may select direct_control 16 or 17 with a direct
deadline of at most 150 ms from the original press. Without an
explicit trigger, a captured trigger still down at the first throw can
precede the pair. A direct_candidate on program_press identifies an
unclaimed rolling edge. If the policy skips that proposal it can pass
decline=true on program_turn for the original control and sequence. A
decline cannot reserve, turn, replay, or claim the trigger. On the next
controller observation an otherwise valid independent balance can proceed
without a turn if the original controls are clear.

Both direction edges must follow the parent in original journal order.
The controller claims their footprint once. A straddling throw cannot
continue a turn. One waiting pair can be replaced by a fresh equal or
higher priority command. The wait cannot renew deadlines or own sticks.
The original support phase must still be valid at delivery. program_status
reports the most recent such decision in turn_successor, with a revision,
parent and direction event sequences, owner and airborne generations, step,
direction, terminal and observation timestamps, and reason. Revisions may
skip when multiple decisions occur between reads. Admitted means only
that the native balance request was accepted. An eight-entry native
diagnostic journal retains these records through cancellation and teardown.
Development builds log the loss count on the next client-side drain.

program_press also reports balance_episode as an exact decimal string ("0"
when no owned physical balance existed at that original press). It is immutable
provenance, not permission to claim later support. claimed continues to report
script ownership; a native reservation is established by program_turn success,
and a competing program_press claim is refused.

The same native turn executor and original100→101→100 preparation retain an
opposing-direction balance request. Only actual final controller output can
acknowledge partial RS delivery; a later writer cannot supply false admission
evidence. Native return releases turn steering immediately. Independent
one-truck observations still establish balance, and the normal balance lease
continues its lifetime without a three-second gameplay timeout.

The original consumed turn control may remain held through that successor.
Release/repress is a new conflict and never inherits that exception. Missing
physics, ownership changes, conflicting controls, the bounded preparation
deadline, OFF or plugin unload cancel native ownership. No physical rotation,
trick identity, balance support or native banking is inferred from API success.


## Bounded clearance queries

An RT sweep may pass a three-number `landing` point and `require_lip=true`.
The latter requires all three ordered terminal strips. The host refuses a
malformed corridor, a spent final cast or a missing steep static face.
Only the clear receipt reports measured `landing_point` and `landing_normal`
arrays for that lip. These are vectors in world space. Body handles,
world identity and write authority remain native. The motion writer
rechecks the ticket, world, owner, deadline and corridor independently.
A clear sweep does not establish contact or grant score.

`reskate.input.program_clearance(request?)` is a read-only native ray transaction
for the calling plugin's existing input program. It requires `input.write`,
`skater.control`, `input`, `skater.read`, `world.raycast` and
`world.physics.observe`. Those permissions also apply to polling and cancellation.
The query does not consume its input, execute a trick or grant movement authority.
It requires the authenticated client-tick query scope; a call from an unavailable
native phase, including an unscoped draw callback, returns unavailable.

Begin with `operation="begin"`, exact decimal string fields `session`, `epoch`,
`sequence`, `step`, a physical `control` index (0–17), `valid_until` in exact
milliseconds, and `rays`. Session/epoch come from the active program's original
physics cursor. Sequence is a retained original press for that control; step
must match its current native observation at admission. The deadline cannot
exceed the original press plus 150 ms or the retained observation's freshness.
The query never renews either clock.

Supply the entire footprint as 1–128 `{from={x,y,z}, to={x,y,z}}` rays. Every ray
must be finite, nonzero and within the configured ray distance (at most 1,000 m).
The SDK copies the request. This is a collection of rays, not a capsule sweep or
a guarantee that an entire volume is free of collision.

A receipt contains `status` (`pending`, `clear` or `cancelled`), an exact decimal
`ticket`, `completed`, `count`, and this call's `native_casts` and logical `rays`.
Poll with `{operation="poll", ticket=receipt.ticket}`. Only all completed rays
with successful final ownership checks yield `clear`. Pending is never clearance.
Unavailable, obstructed, expired or replaced context returns `nil, reason`.

Each call shares the plugin's existing per-tick ray allowance and 64-native-cast
budget with other world probes. Failed casts count, including native cleanup
failures. Local skater/board exclusions remain authenticated across continuation;
a changed exclusion, world, input session or rider rejects the transaction.
No native result buffer or callback survives a call. Reconfiguration, disable,
plugin unload, ownership loss and expiry revoke the retained result.

Only one transaction is retained for the active input program. A successful
new begin replaces that program's earlier query. `nil` or
`{operation="cancel"}` cancels only the caller's transaction. Tickets do not
transfer between plugins or program generations.

```lua
-- Existing owned program and original input observation; no movement request.
local receipt, why = reskate.input.program_clearance({
    operation = "begin",
    session = status.physics_cursor.session,
    epoch = status.physics_cursor.epoch,
    control = control,
    sequence = press.sequence,
    step = press.current.step,
    valid_until = deadline,
    rays = footprint,
})
-- Later ticks may poll this exact ticket, within the original deadline.
if receipt and receipt.status == "pending" then
    receipt, why = reskate.input.program_clearance({
        operation = "poll", ticket = receipt.ticket,
    })
end
```

The caller still owns geometry sampling and gameplay eligibility. A future
native action must independently revalidate its own admission and physical
ownership; a displayed receipt or caller-provided `clear` boolean is not proof.
