# Contextual trigger ownership

The core input owner maintains `TriggerJournal` in `UnifiedInput`. It reads
the existing `InputHistory`; adapters must not sample another set of edges.
`TriggerPress` retains its original press/release events, input context and
native owner/episode observation. Held state never becomes a fresh press on
takeoff, touchdown, owner replacement or Arcade OFF/ON.
LT and RT both cross the same strict30/31 physical dead zone for press, held
state and release; the journal is the sole threshold/edge producer.

Priority is established Manual Pivot, qualified landing Revert, eligible vert
transfer, then ordinary ground setup/Switch. LT setup is also available in
Manual/grind context without claiming the balance sticks. Ground RT must not
fall back to a Revert trajectory.

`TriggerRouting::qualify` receives the original record, current native context
and current time. It may return `landing_revert` or `transfer` with an absolute
deadline no later than original press + 500 ms. `ready=false` reserves the edge
while awaiting actual native contact; `ready=true` allows the existing action
adapter to attempt execution. Reservation consumes the same physical journal
footprint. Later polls cannot renew its deadline or assign a different action.
The original `trigger.native` always retains its flight provenance. Only a
transfer sets the request queue's continued-AIR episode gate: grounded native
observations retain prior flight numbers, which must not cancel Switch/Pivot.

Landing qualification belongs to the vert controller: at most 180 ms before a
geometry-corroborated touchdown and 250 ms after actual native contact. Ground
before takeoff is ineligible. The session requalifies the retained request
before using the shared auxiliary Revert actuator. A request/claim is not
native movement, support, stance, animation or scoring evidence.

`NativeGesture::Output::vert_trigger_owned` exposes only the currently held LT/RT
channels claimed for transfer or landing Revert. The session resolves that claim
before treating a trigger as a conflicting flip/grab/Manual modifier. A consumed
trigger therefore cannot cancel an existing trick or block an eligible follow-up;
another unclaimed channel still conflicts normally. This mask grants no native
actor, stick, support or trajectory permission. Native readiness and owner checks
remain in each action adapter.

The Switch transaction receives only the original ordinary-ground
`switch_stance` claim. The retired predicate-injection route is not its actuator.
The current route composes an existing native push-transition clip through the
authenticated local animation and physical-pose owner. It captures explicit
source/target relative stance, observes physical endpoint persistence before
graph commitment, and retains the resulting native pose for subsequent actions.
Board orientation, world travel, physical foot lead, preferred stance and
animation mirroring remain separately measured.

The transaction uses the existing input journal and finite request deadline.
RT release does not create another request or cancel an admitted transaction.
Competing actions settle the admitted source; OFF and menu withdrawal restore
the original convention through the opposite authored transaction when needed.
Cleanup uses the existing original-physics cleanup clock and its first deadline.
Owner replacement never permits writes to the replacement owner. A restored
source may still own a native pose; that receipt is distinct from complete OFF
release. Neither cancellation nor repeated polling can manufacture completion.

The input reservation withholds conflicting automatic push and movement
assistance during the transition. Once native completion is established, the
existing controls resume from the resulting stance. Established Manual Pivot,
qualified landing Revert and transfer priorities remain unchanged. Ground RT
has no Revert fallback and emits no synthetic B double-tap.

Production RT remains unavailable because downstream native consumers have not
been qualified. S29/S30 demonstrate bounded Regular physical lead exchange and
return through the development command, not RT or complete gameplay acceptance.
S30's short push tap did not qualify acceleration. Subsequent native dataflow
analysis identifies the Mirrored-only destination's opposed push axis. The
current unverified candidate pairs Mirrored and BoardBackwards commitment,
retains the native reflected pose without an extra parent conversion, and
selects clip conversion from the observed root/parent frame. Neither Boolean
alone identifies physical board orientation. Exit requires successor physics
with a valid measured root frame and forward native push axis; persistence
rejects absent, reversed or sideways push observations. Current board contact and authenticated body/joint ownership
are required; anchor enable bits are retained observations, since they were
clear before admission in ordinary supported riding. Native input publications
are correlated copies, not independent proof of stance or all trick consumers.
Both preferred stances, repeated RT, pushing, steering, tricks and OFF still
require exact-candidate native acceptance.

The ground engineer owns `arcade_input_events.h`, `arcade_trigger_input.h`,
`arcade_input_dispatch.h` and `arcade_input_session.h`. The vert engineer owns
the flight/landing qualifier and physical transfer controller. Shared runtime
wiring is integrated deliberately; do not merge competing input handlers.

P28 integration correction: an original native AIR publication can prove
departure within the existing100ms curved-support deadline before the body
observer obtains a correlated frame. Pending confirmation expires100ms after
that immutable native AIR start, not after the earlier ground sample; subsequent
publications cannot renew it. A skipped200→201/idle pair requires the same owner,
actor, episode and stance, exactly two original steps and the corresponding
action/mode/contact generations. History retention itself grants no transfer,
Revert or ground command. Existing fresh-frame qualification and exclusive
trigger consumption remain authoritative. No trajectory or actuator changes.


P29 landing support correction: contact-only original/live wheel-mask changes
may retain the first independently validated native static-support witness.
Owner, episode, actor, stance, action/mode/contact generations and elapsed
original steps must match the pending landing. That witness bounds physical
confirmation for100ms and cannot be renewed by later contacts. It neither
publishes a correlated input frame nor executes Revert. A subsequent admitted
frame must still establish supported landing; the original trigger and landing
input deadlines remain unchanged. No second transfer or Revert controller is added.

P30 vertical-lip correction: a correlated ground frame with only vertical lip
support does not retire the pending landing lineage. The first independently
validated curved support publication starts physical confirmation; subsequent
curved contacts cannot renew it. The original landing input deadline and100ms
confirmation duration are unchanged. LT/RT stay exclusively reserved for landing;
mixed frames never execute Revert or publish motion authority. Correlated supported
landing is still mandatory. Invalid geometry, owner/action lineage and stale
observations retain their rejection behavior. Native acceptance is pending.

P31 Manual ownership handoff: prepared RS may establish matching physical balance
before the normal Manual adapter owns its stick. A qualified landing101→100
reservation keeps its already queued matching successor in ground recognition
and waiting dispatch through that publication order. It does not admit a new
gesture, adopt the opposite balance, change input expiry or grant stick execution
without the normal Manual admission. Native sustained continuation is pending.

The consumed landing Manual throw retains neutral LS ownership across admission
while that same physical direction remains held. A release, changed direction,
new command, owner loss, stale frame, bail or OFF retires the reservation; a later
return to the direction is fresh steering. The original recognition time links
this reservation to its existing Manual actuator. It cannot admit support, alter
RS pressure, manufacture a trigger edge or renew a queued command. Runtime support
and balance correction accept this explicit neutral LS reservation without treating
it as another action. Other auxiliary writers retain their conflict checks.

When that original landing Revert returns from native101 to100, its LS trajectory
retires immediately for the queued successor, even if client Manual admission
trails by a poll. The existing preparation owns neutral LS and partial RS until
normal admission; it does not extend the Revert or fabricate balance. This boundary
does not change the established Manual/Pivot trajectory or trigger ownership.

P33 landing support after a busy reader: a correlated original ground frame that
predates the last unavailable-reader timestamp can retain independently measured
static support on the exact pending landing lineage. It cannot replace the current
observation or admit Revert, transfer or motion. Owner, actor, stance, generations,
cadence, geometry and the existing100ms confirmation bound still apply. The first
physical witness is immutable; a newer correlated original must confirm landing.
The LT/RT edge keeps its original deadline and exclusive owner.

P36 authenticates the native AIR→ground producer boundary: action, mode and
flip-wait generations each advance once. Both passive support paths require that
exact successor; preserving the AIR flip-wait generation is invalid. Further
wheel-mask changes must preserve the resulting wait generation. This changes no
trigger deadline, geometry predicate or motion authority.
