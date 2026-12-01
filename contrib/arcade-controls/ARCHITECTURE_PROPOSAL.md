# Alternative controls through reusable SDK capabilities

Single Arcade Controls PR architecture draft; not submitted.
The owner will test the representative Luau/plugin implementation before submission.

Arcade Controls is an alternative control and gameplay plugin. Its bindings,
trick vocabulary, automatic-push policy, contextual choices and presentation belong
in Luau. The historical native implementation is an integration reference, not a
proposed built-in mode. The contribution is being prepared as one PR with clearly
separated SDK and plugin review sections.

## Existing APIs and the remaining gap

We can reuse controller replacement leases, native clips, launch shaping, camera
ownership, physics observations, world queries, menu pages and native trick/score
observation. Presentation already has a separate ordinary Luau preview using only
the menu permission.

The input snapshot API does not retain physical transitions between client ticks.
Physics events are delivered later; their callback is not a synchronous actuation
boundary. The existing replacement-pad lease also does not identify native action
initialization, completion or supported balance handoff. A delayed callback cannot
safely infer that its original controller input still owns the current rider.

The working implementation has a timestamped journal and native-rate admission.
The proposed migration preserves those semantics while removing gameplay policy
from the native layer.

## Proposed boundary

A controller session would belong to one plugin VM, one real controller route and
one rider generation. Its read side provides bounded history pages, original
timestamps and sequence identities, explicit lost-event counts, and cancellation.
A new session establishes held state without inventing press edges.

The plugin installs a bounded immutable description of matching rules and requested
supported actions. Tokens, recognition windows, priority and contextual choices
are plugin policy. Native code validates the description, evaluates it at existing
controller/native boundaries, and atomically claims complete event footprints.
It never runs Luau inside input, contact or physics hooks.

Execution remains a separate admission step. A typed request carries the original
input footprint, owner/episode, deadline and bounded parameters. A queued request
does not imply actor initialization. Receipts distinguish rejection, initialization,
completion, cancellation and expiry. Native IDs, function addresses and game memory
remain private; there is no arbitrary invocation or unrestricted state-write API.

Controller replacement, focus loss, unload, reload, script failure, map change,
rider replacement and bail revoke pending authority. A competing plugin receives
a refusal. Cleanup restores only state still owned by the departing session.
No held trigger becomes a fresh action after a transition.

Read and execution permissions should be separate, following the existing manifest,
validation and sandbox conventions. Denial, stale/foreign ownership, overflow,
interrupted delivery and unload require tests before a script API is accepted.

## Review sections within the single contribution

Two internal patches are isolated against official main
086fb03ea3ffe416f858fe48c34fcf4bb7aab6aa:

1. Read authenticated Boolean defaults only from descriptors listed by the active
   animation graph. Unlisted or unoccupied values remain unknown; defaults are
   never writable.
2. Reuse the existing bounded event journal and ordered sequence matcher without
   gameplay tokens or actions. The runtime adapter uses the same implementation;
   this is not a second recognition system.

These patches do not expose a new scripting permission. They are independently
reviewable foundations, not a claim that the proposed controller-session API exists.

## Design questions to explain in the PR

- Is a bounded native matching/admission kernel, configured by immutable plugin
  rules, the appropriate boundary for deterministic alternative controls?
- Should supported action requests and receipts extend an existing skater service,
  or have a separate owner-scoped service?
- Which read/control permission separation and lifetime conventions should this
  interface follow?

The alternative must preserve physical-edge order and native ownership without
requiring synchronous Luau callbacks in engine hooks. We would validate the smallest
supported action and its cancellation first, before migrating the whole catalog.

## Verification and distribution

The extracted journal/matcher and strict-warning correction passed full integrated
CI 46499845729 at 840c245b: 151 preflight and 141 integration tests. AC01 then
completed the native vert-to-Revert-to-Manual-to-ascending-Kickflip line with a
427-point pre-OFF bank and all 4,735 controller events retained without drops.
This validates the targeted integration path, not the unimplemented plugin action
API or full owner package. Exact identities and limitations are in
[the acceptance receipt](NATIVE_ACCEPTANCE.json).

Gameplay remains a separately distributed ordinary Luau mod. SDK patches exclude
the historical gameplay branch, research runners, private captures, extracted
assets and public-updater changes. No upstream PR or discussion has been submitted.


## Shared ownership implementation

The native control observer and controller routing kernel are now reusable SDK
types. The sole producer runs at the existing native callback with its original
sample clock. The historical controller consumes a session-local view under its
existing mutex; cancelling that view does not reset the shared producer. Native
consumer dispatch runs after releasing the observer mutex. Scene teardown
invalidates observations that overlap it. This removes a mode dependency before
the plugin session/action boundary is connected.

The route accepts the caller's physical sample type and neutral predicate, so
fixed stick/trigger thresholds remain gameplay policy. Transport admission is
separate from action admission: the original native owner proof does not grant
a new contact/action phase, and a read cursor cannot claim a trigger.

This stage adds no Luau native-command function. The next session adapter must
reuse these objects and the existing action/event journal, with plugin identity
and unload cleanup, rather than instantiate a competing recognition pipeline.


## Native action delivery observations

The first actuator boundary now distinguishes an accepted request from native
intent delivery, motion commit and confirmed advancing evaluation. The existing
flip bridge produces these observations at its current native sites, keyed by
the ticket returned when its lease is armed. A prediction-only commit is not
initialization; initialization is not animation completion or scoring.

This is internal groundwork for the typed action API, not a public command
surface. Script requests still need original-event claims, plugin/session
identity and current native owner/episode validation. The mode-specific caller
continues using the same actor and mutex while those boundaries are connected.

The read-only reskate.skater.control_state() exposes correlated, pointer-free
observations under skater.read. Original controller history and native state are
separate read capabilities; combining them in Luau does not create a consumed
input or a native execution lease. The remaining action session must bind these
inside the existing journal/admission path.

The native flip service now admits one internal execution session at a time.
Session acquisition alone does not arm an actor or authorize input. Only its
current identity may update permission or arm the existing actor; stale OFF
cleanup cannot withdraw a replacement owner. Its action tickets remain the
independent identity for delivery and cancellation. The legacy adapter exercises
this same boundary. No plugin receives raw session identities or native actor
calls in this stage; original journal claims and manifest permissions still
belong at the remaining plugin admission boundary.

Physical normalization is shared independently of the gameplay layout. Callers
provide validated signed-axis and byte-trigger gates; the existing controller
continues using its unchanged fixed values. This conversion does not create
edges, journal entries, timing windows or native action authority.

## Connected input execution boundary

The experimental input.program API now compiles bounded immutable bindings under
both input.write and skater.control. The original controller callback performs
recognition and complete-footprint consumption through the shared journal/matcher,
then requests the existing native flip service with original owner/episode proof.
No Lua runs on the input thread. Output reservation shares upstream's controller
replacement ownership; unload and context loss revoke it. Request receipts are
separate from physical execution and banking. See the input-program contract.

Native stick scheduling, strict gesture definitions and compiled recipes are now
shared skater capabilities. Existing gameplay aliases those exact types. The
upstream gesture loader owns the immutable execution catalog; display diagrams
cannot replace it because they omit native identity, context and hold sectors.
The initial input program supports only its documented flip actions. Launch,
balance, vert and other policy connections remain migration work, and the
separate Luau module is not yet the owner-playtest package.

The same program now offers original press claims to Luau policy. This is a
pointer-free view and atomic whole-footprint claim in the existing journal,
not a second input recorder. The policy receives original and current owner/
contact/action generations separately, plus native monotonic press/release time.
Native actions still require independent admission. Four permissions gate this
combined read/claim boundary; program compilation shares the existing control
budget, while cancellation remains unthrottled.


## Balance migration boundary

The original native balance input hold, subsequent truck-contact admission and
sole physical episode owner now reside in Engine/Game/Skater, reused by the preserved controller's adapters.
Button-conflict policy stays outside these capabilities. They retain their
native owner/contact/flight proof and initial-acquisition versus established-
continuation distinction. The episode retains independent board/hips Pivot
evidence, delayed supported convergence, owned pressure through contact rebound,
and positive physical putdown evidence. Gameplay-specific airborne retention is
a caller argument. The legacy adapter retains the complete original resume
diagnostic, including input lineage; it does not grant a new claim.
There is no new animation or Revert implementation.

The standalone Luau module now contains Manual dynamics and digital correction
policy. program_steps supplies original intervals and normalized controls from
the existing bounded journal, with exact ownership and loss reporting. The
policy does not advance on client elapsed time. Connecting the public balance
action and supported Pivot/landing handoff remains work; an observational row
is not an admission or scoring receipt.
