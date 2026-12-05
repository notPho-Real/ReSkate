# Native ground Switch transaction

Baseline: `fa088ae3079097c9bb0814dc08d1074c88826ea1`, remote integrated HEAD
checked November 29, 2026. Work branch: `arcade-stage-rc51-switch`.
Supported build: 20260929. **No working toggle or native acceptance yet.**

The retained mirrorable controller resolves through the ChangeStance context
database to the shuffle superlayer, blendspace and master sequence. The master
sequence owns the persistent mirroring event; child clip appearance cannot prove
that the event ran. P14's EAT admission remains insufficient.

The supported executable's Boolean tag initialization saves the live property
into a separate snapshot. Evaluation mode 2 inverts that saved value into the
live animation model; it does not repeatedly toggle the live value. Exit reset
mode 0 preserves the written value. The initialization, evaluation and leave
callbacks are distinct. Their live tag instance and owning actor remain unbound.
This is an event lifecycle, not a standalone stance actuator.

The existing dev-only `arcadestancecapture` now also receives original actor
initialization and paired evaluation observations from the shared ActorController
hooks. It records asset identity, native start tick, initialization-parameter
identity, before/after ticks and duration under the captured local animation
model. The original actor observation reused existing hooks. Initialization may
itself evaluate the actor, so an evaluation row before its initialization row
must not be treated as an independent completed action. The concrete ActorControllerInitParams type is decoded read-only after native
initialization returns: orientation, position, scale, start tick, facing,
Mirrored and OrientationValid. Unknown or derived parameter types are not
queried or guessed. Parameter status is 0 absent, 1 unsupported, 2 unreadable or
invalid, 3 valid; numeric fields are meaningful only for status 3. Asset content
flags and actor-local mirroring have separate known/unknown indicators. None of
these values alone supplies an authoritative source/destination riding stance. Actor rows do not prove physical
feet, support, mirroring, or completion. The footer includes actor rows, rejected
observations, unpaired evaluations and combined capacity/contention loss; all-producer coverage remains
false. OFF observation is intentional. Contextual trigger priorities are unchanged.

Offline: the production readers and existing stance/lease tests pass 2,621
checks with C++20 and warnings as errors. The Windows production capture fixture
also checks initialization values, identity, model, epoch and loss. The previous
actor-observation commit `8bcb3399` passed Windows targeted tests (55/55),
preflight (149/149), and runtime/launcher builds in run `46318242032`.
The initialization decoding extension `16939da7` also passed targeted Windows
tests (55/55), preflight (149/149), policy, Linux, macOS and runtime/launcher
builds in run `46327690993`. Full integration and native acceptance remain
unrun. In the separately approved S03 session, the Core engineer installed the
verified diagnostic, ran one unchanged stock recovery reference, then restored
and rehashed the exact Core DLL. All 187 rollback snapshots were preserved;
game and launcher were stopped and the lease revoked. No second session is
authorized.

Further supported-build tracing:

- Actor initialization queries typed parameters, combines their Mirrored value
  with asset content flag bit 9 into actor-local mirroring, and applies transform
  parameters to child controllers according to content flags. It clears the
  child copy's Mirrored field. Calling the actor without its native ownership
  context is therefore not equivalent to invoking the authored transaction.
- The retained mirrorable controller has phase offset zero. Its ordinary native
  wrapper temporarily scopes mirroring while constructing and evaluating its
  child, then restores that scope. Native pose kernels use rig-provided paired
  channel maps. This scopes animation execution; it neither independently
  commits persistent stance nor establishes physical board support.
- The on-board StateFlow graph owns node selection, child construction, blending
  and initialization. Its retained asset has UsesGateNodes false. A separate
  external request path exists, but is guarded by a registry initialized only
  for the corresponding asset flag. It is not an authenticated direct Switch
  request API for this graph. Enabling that flag or fabricating a registry is
  not justified.
- The native branch constructor supplies the parent graph, construction context,
  inherited mirroring, transition tags and initialization overrides. The public
  standalone node factory supplies no parent graph. Substituting that factory
  would bypass the very ownership contract under investigation.

Two coordinated read-only exports authenticate the normal clip's compressed
resource, all 97 channel names, the native skeleton and its rest transforms.
Both slots are returned; installation and rollback history were unchanged.
All extracted data remains private. Forward kinematics of the named skeletal
feet preserves their longitudinal order along the board: right minus left is
about +0.343 m at the start and +0.318 m at the end. The root-frame half turn is
compensated by the body pose. Composed board orientation varies less than
0.005 degrees in the clip Reference frame across 0.1-frame samples. This agrees
with the retained stock recovery observation; it does not establish native
world-space travel, momentum, support or a usable forward-riding actuator.
The native mirror wrapper, blending, IK and physics still require correlation.

The sequence container and its exported native actor have different identities.
The capture must match ActorControllerAsset
`f1db78ce-c66b-4ac5-f1db-78cec66b4ac5`, not container
`d8dff324-1d72-6f86-d8df-f3241d726f86`. Its authored default initialization
has identity orientation with OrientationValid false, facing approximately
minus pi/2, scale one and Mirrored false. Live branch initialization may replace
these defaults; no source/destination stance is inferred from them alone.

The native physics input publisher separately reads animation mirroring,
board-backward animation state and preferred stance. Its exported frame flags
include board-backward XOR mirroring, mirroring itself, and mirroring with the
preferred-stance polarity applied. These are derived publications, not three
independent confirmations. A nearby container-copy call receives a leftover
mirroring argument but does not consume it; it is not a physical mirror API.

S03 retained 2,648 contiguous input records with zero drops, 181 actor rows,
zero rejected/unpaired actor observations, an advancing shuffle weight and the
persistent native mirroring setter event. None of those actor rows has the
master actor identity. This is inconclusive: foreign animation views were
silently excluded, and the asset factory has an optimized native controller
path that bypasses ordinary ActorController initialization/evaluation.

The follow-up diagnostic observes that exact supported-build factory before
and after its original invocation. It records asset GUID, actual content flags,
loop point, initialization type, construction view, returned runtime type and
whether the view matches the captured player. Foreign views remain explicitly
unattributed. It adds one fingerprint-checked dev-only hook, bounded to the same
five-second capture and 1,024 factory rows. Native arguments, allocation,
reference counts, returned smart-pointer slot and last-error are preserved.
The footer separately reports foreign actor views, factory rejection, unpaired
calls and capacity/contention loss. It never selects a controller or writes
animation/stance state. The production fixture exercises original forwarding,
foreign views, alternate/null results, owner/epoch changes, expiry and overflow.
The factory diagnostic at `9a1c0716` passed Windows preflight, targeted tests
and the runtime build (CI run 46342436359). Its later descendants require their
own Windows validation. The owner has authorized coordinating one bounded
stock reference with Core; no Switch hardware action has occurred since S03.

The diagnostic also observes the exact shuffle blendspace's original evaluation.
Its native owner keeps separate master and pose-subject controllers; the reader
records both, the master runtime/source identities and paired clock advancement.
A bounded thread-local scope correlates the original mirroring setter with that
evaluation, restores enclosing scope, and leaves foreign views unattributed.
This covers already-created controllers without inferring their initialization.
Unknown controller types stay opaque. No native evaluation is added or changed.
The expanded portable reader checks pass 2,646 assertions. Windows validation of
this descendant remains pending.

Static construction passes InitParamsND (one item, start zero) to the master;
it is derived from ClipInitParams and does not answer the concrete actor-parameter
query. Requiring concrete ActorControllerInitParams would reject this native
path. Its source mirroring must be recovered from the parent/wrapper and event
snapshot, not invented from an unsupported parameter status.

The production RT adapter now uses a narrow transaction coordinator. It retains
one original journal edge, explicit preferred/source/target riding stance, the
native entity/animation/board owner, absolute deadlines and one native request.
Duplicate polls do not advance it. Commit requires positive native animation
advancement and an owner/actor/graph-bound event with matching saved source and
target. Native exit is separate. Completion then requires persistent physical
riding lead relative to world travel, coherent native support, authoritative
relative stance, all downstream input-consumer evidence and confirmed cleanup.
Board-local axis polarity is not used to define the riding lead. OFF and context
cancellation release input immediately and restore only transaction-owned
changes; they never copy old stance bits over a completed native transition.
Unconfirmed cleanup faults closed and prevents another transaction.

The previous EAT predicate actuator has been removed from the production path.
The native operation port currently advertises no capabilities, so ordinary
RT Switch is unavailable until invocation, native physical support, commitment,
consumer interpretation and restoration are authenticated. No fallback reports
success. The coordinator and readers pass 3,448 focused offline checks including
both preferred stances/directions, repeated toggles, duplicate polling,
30/60/120Hz, contextual RT owners, interruptions, early publication, native exit,
physical/consumer mismatch and cleanup. These are logic tests, not gameplay
acceptance. The next stock reference must inform route A, B or C; a coordinator
is now implemented independently of the unresolved invocation function.

Critical remaining evidence:

- Original actor initialization, positive advancement, source snapshot, event
  commitment and exit for one continuous owner. The new observation is prepared
  for that boundary, not another predicate-injection trial.
- Native physics ownership and downstream stance consumers in both directions.

Route B is the current infrastructure direction: the Arcade coordinator owns
request/lifecycle while native facilities must own animation and physical stance.
Route A remains a possible native operation behind that interface. The existing
shuffle geometry does not yet justify using it for a forward toggle; route C
requires an appropriate existing pose trajectory and the same verified native
commitment interfaces. No native actuator is enabled until that evidence exists.
A coordinator is permitted, but cannot manufacture missing physical/state
interfaces. The Core/Vert engineer retains exclusive hardware authority.

At the coordinated handoff, first correlate a stock positive reference with the
master actor and event. Reject missing initialization, owner changes, stale or
lost records and early bit-only publication. Only then test a candidate through
Regular and Goofy natural/switch round trips, repeated RT, pushing, steering,
Ollie/Nollie, ascending Kickflip and Manual, with feet/support and native state as
primary evidence. Preserve travel/momentum and verify OFF during each lifecycle
phase. No ground Revert, heading write or cosmetic-only result qualifies.

The batched reference diagnostic now reads the actual ND initialization type,
item count/start/items, and observes StateFlow evaluation around the selected
shuffle. The enclosing graph's identity, current child, view and inherited or
explicit mirror byte remain distinct from persistent stance. Boolean-tag
callback observation binds the saved fifth-argument view, mode and source value
to the original setter. Mode2 inverts this saved source. Lookup follows bounded
native view inheritance without allocating pages or calling a native getter.
Unreadable/default-unverified sources remain unknown. All selected foreign-view
setter writes are retained explicitly with `local_view=false`; correlation does
not silently grant local-player ownership. These diagnostics are dev-only,
fingerprinted and preserve original invocation, results and last-error.

The current portable suite passes 3,481 checks in optimized and address/undefined
sanitizer builds. New cases cover ND values, malformed/incomplete reads, inherited
saved Boolean values, cycles and parent graph identity. Windows production-path
fixtures additionally exercise the actual scoped callbacks and original forwarding;
validation of this batched descendant is pending. This is evidence collection
for a selected native dependency, not a working stance-toggle claim.

Windows targeted validation of `641bfda2` passed, including the actual native
factory/StateFlow/tag callback fixture. Full preflight stopped at configuration:
the controller-publication harness still extracted removed EAT lease functions.
It now composes the current availability/request/control/delivery adapter instead.
The replacement passes 109 exact adapter checks locally; the complete generated
publication fixture also passes its unchanged stance routing, packet retirement,
binding and native publication checks. No failed preflight is counted as green.

Pre-handoff constructor audit corrected the StateFlow asset identity: constructor
`12ac020` installs primary table `61c0738`; `61c0758` is the type-name getter slot,
not the table start. The read-only follow-through similarly uses node asset
primary `61c0898` from constructor `12ad340`. This was caught against the pinned
executable before hardware; synthetic readers alone would not catch a wrong
shared constant. The corrected candidate requires its own Windows validation.

Exact diagnostic `89da8c38` passed Windows preflight (149/149), targeted tests,
policy, Linux, macOS, runtime and Deck packaging in run `46346497608`.
The verified dev DLL is `6d1bbdfdce9ef8aefa4468affe6810bfbd607898a522a3bd5ff059700f17426e`.
Core received the bounded S04 stock-reference handoff; its result and exact
restoration remain pending. This is diagnostic validation, not a working toggle.

An independent coordinator regression showed that unchanged travel could still
permit a physical board half-turn to count as completion. The coordinator now
rejects reversal of the identified nose-to-tail direction and refuses degenerate
physical directions. It still accepts either initial board-axis polarity and
does not use that axis sign or bone ordering to define riding stance. The old
implementation fails the half-turn regression; the corrected portable suite
passes 3,505 checks in optimized and address/undefined sanitizer builds. The
complete exact-adapter/publication fixture also passes. Windows validation of
this later coordinator change remains pending; it does not alter the S04 DLL.


### S04 result and actuator decision

Core completed the exact `89da8c38` reference and restored `7c2cd257` with
188/188 rollback snapshots and the score pack preserved. Input delivery was
2,650/2,650 with zero drops; 340 native samples and a 1.211-second passive tail
were retained. The private reference SHA256 is
`619fa6e9794fab1a864a55a347594cea14c57f552aa82de36afe47eb08f0a179`.
This session is closed and its hardware authority revoked.

1. **Learned:** all 11 observed factory results were ordinary controllers
   (`61b9ea0`); none matched master `f1db78ce-c66b-4ac5-f1db-78cec66b4ac5`.
   The selected blendspace produced no rows. The 175 ordinary actor rows and
   factory rows had no rejected, unpaired or foreign-view records. Thus the
   optimized path does not explain S03 from this capture. Missing construction,
   parent graph, initialization and exit remain missing, rather than inferred.
   The mirroring callback did authenticate mode2 inversion: saved view
   `1912300344` supplied false and the local view `5914429224` changed false to
   true. A later invocation set true again. The foreign view is independently
   correlated as the saved Boolean snapshot, not as the local physical pose owner.
2. **Actuator:** route C is now preferred for the pose trajectory, using the
   existing route B coordinator. Route A is not the sole dependency and is not
   justified as the forward actuator. S04's preceding turn changed travel-relative
   foot lead; the recovery itself did not exchange it. After recovery, right-minus-
   left ankle separation was approximately +0.344 m along the physical board and
   -0.344 m along travel. Named truck direction agreed with the physical board
   axis. Preferred Goofy, body orientation, animation mirroring, native relative
   stance publication and input interpretation remain separate observations.
   Mirroring/switch publication persisted, but native input interpretation was
   not tested. Weight advancement corroborates authored activity; a reset to
   weight1 is not an authenticated native exit.
3. **Missing interfaces:** appropriate existing pose trajectory, native animation
   and physics ownership, an owner-bound persistent commitment and downstream
   consumer proof, plus cancellation/restoration. Reusing the original recovery
   sequence through route B does not by itself supply these contracts.
4. **Proceeding now:** the coordinator already enforces original RT ownership,
   explicit source/target, arbitration, advancement/commit/exit boundaries,
   physical support, persistence and bounded OFF cleanup. The board-turn regression
   is fixed. Exact catalog ranges for existing foot-step sequences and switch
   push-transition sequences/resources are prepared for a separate private,
   closed-game read-only export; their names are not evidence of suitable motion.
   Native operations remain unavailable until those contracts can be bound.

No direct forward RT toggle, either preferred-stance round trip, downstream
trick behavior or native OFF acceptance has been established by S04.

The board-direction regression fix at `7270a87e` passed exact Windows preflight
(149/149), targeted tests, policy, Linux, macOS, runtime and Deck packaging in
run `46349544546`. Integration and release publication were skipped by policy.
No new hardware deployment was performed for that implementation change.


### Existing trajectory inspection after S04

The owner reaffirmed authorization for necessary work. Core completed two bounded
closed-game exports, S05 (eight records, 47,133 bytes) and S06 (three dependencies,
2,186 bytes), preserving the exact installation, score pack and all 188 snapshots.
The existing pinned decoders and authenticated rig/channel maps were reused;
extracted data remains private and is not repository content.

The existing switch-setup-from-push mongo clip has a board-fixed authored foot
crossing: right-minus-left longitudinal separation changes from about -0.919 m
to +0.306 m while decoded board rotation remains constant. It begins with the
left foot extended off the board, however. This is a possible component for
route C, not a demonstrated riding-to-riding transaction. The ordinary push
variant retains foot order. Both sequences contain setup-weight/motion tags,
not a persistent mirroring commitment. Their reference-frame curves do not
establish native world travel, support, blending or input interpretation.
The foot-step sequences' shared imported controller is still unresolved; its
identity differs from the separately decoded NullController. No placeholder
or pose classification is inferred merely from those names.

The selected remaining dependency is native animation/physics evaluation ownership.
S04's actual mode2 setter reached no selected blendspace. The existing diagnostic
now retains its enclosing StateFlow directly on every selected producer row and
captures a bounded call route only on an authenticated local mode2 value change.
It adds no hook or native write. At most four events per capture unwind 24 frames;
unknown/non-game frames remain explicitly unattributed and failed unwinds consume
the budget. Stack frames alone never establish ownership or acceptance.
The exact helper passes 35 portable production-path checks; actual scoped callback
and Windows compilation checks must pass before any coordinated native session.


### Production physics source

The coordinator now receives native anatomical foot bodies, the board's body8
orientation reference and separate motion-root velocity from the existing local
physics callback. A general supported-build reader checks body types, pool counts,
transforms and ownership again after reading. The source retains the original
input frame, owner and timestamp; polling cannot refresh it or attach its pose
to a later step. OFF, menu, owner loss, unreadable data and competing contexts
clear the source. It adds no hook, native call, input journal or pose write.

These are raw native physical-body observations. On-board animation ownership,
sole support and anatomical/nose-tail conventions still require correlation.
Their validity flags and native actuator capabilities remain unavailable; this
change cannot convert a body transform or derived bit into successful stance
completion. The immutable S07 diagnostic continues to use `4440fabf`, separately
from this later production implementation. That diagnostic passed all required
CI (149 Windows preflight and 55 targeted tests), with its exact DLL and
restoration protocol handed to Core.

The new production readers and coordinator pass 3,615 focused checks in optimized
and address/undefined sanitizer builds. Twelve checks execute the actual
physical callback and port-frame implementation; the existing exact publication
fixture also passes. Windows validation of this later change and native
acceptance remain pending.


### S07 result and deferred commitment binding

Core completed the exact `4440fabf` reference and restored the exact Core DLL,
settings and receipt, preserving all 189 rollback snapshots and the score pack.
The slot is closed. Reference SHA256:
`3542d48a1133fd3138495295ff0b6a3ed70dd96c927e6a09df0b0bb0794b6baf`.

1. **Learned:** one authenticated local mode2 inversion retained its complete
   24-frame route. It runs through deferred tag dispatch `11f5d70`, reached by
   `11f6930`/`11f7150`, outside the actor/StateFlow evaluator's stack scope.
   The absent parent scope therefore does not establish absent graph ownership.
   The 182 ordinary actor rows and 11 factory rows still do not identify the
   expected master; no selected blendspace row appeared. Factory results were
   ordinary controllers, so an optimized construction explanation remains
   unproven. The producer footer reports **three dropped observations**; this is
   not a complete transaction trace. One foreign setter is correlated with the
   saved Boolean source view, not with local physical ownership.
2. **Actuator:** retain route C's existing-clip composition through the route B
   coordinator. Route A alone remains unjustified for forward riding. All 337
   samples have physical body reads; 336 have stable repeated body bytes. The
   14 partial shuffle-weight samples keep right-minus-left separation positive
   along the physical board reference (about 0.211–0.359 m). At the end it is
   +0.344 m along the board and -0.344 m along world travel. These coordinate
   frames, preferred Goofy, body orientation, named nose/tail, mirroring,
   relative-stance publication and native input interpretation remain distinct.
   Saved mirroring inverts and the resulting publication persists. Authenticated
   native exit, sole support and downstream interpretation remain unproven;
   game-log milliseconds and observer nanoseconds are not aligned by assumption.
3. **Missing interfaces:** complete riding-to-riding pose entry/exit and physical
   support, native ownership of that trajectory, persistent source/target
   commitment, cancellation and consumer interpretation. A native event callback
   is not a complete actuator. Existing push-transition geometry remains a
   candidate component, not a validated supported riding trajectory.
4. **Implemented now:** production physical reads are bound to the original
   physics step (`32c87520`). The new supported-build tag binding follows the
   saved view back to its typed native collection, verifies exact tag membership,
   evaluation phase, asset and queue, and repeats identity reads. A second narrow
   operation binds that collection to an already lifetime-owned native actor's
   tag bundle. It accepts ordinary, alternate, optimized and sequence controller
   types; unknown owners stay unavailable. This supplies the coordinator's
   deferred commitment ownership check without relying on an evaluator stack.
   The existing dev callback retains the collection binding; it adds no hook,
   native invocation or state write, and does not label the actor as owned.

The shared evaluator path `11f4640` retains controller+48's tag bundle;
`11f7b10` resolves its per-model queue and `11f7a00` advances its collections.
Collection constructor `11f41d0` embeds the saved view at +e8. Native dispatch
selects tag callbacks from +80 using count+a8 and phase bytes+b8. The phase
array is byte-aligned: constructor `11f4510` places it after another count-sized
byte array. Treating that pointer as eight-byte aligned incorrectly rejects
valid odd-sized collections. These interfaces are read-only here. Refcounted
queue retention and leave processing mean an empty evaluator stack or completed
pose clock cannot stand in for native cancellation/exit.

The focused production-reader and stance suite passes 3,707 assertions with
warnings as errors, also under address/undefined sanitizers. The actual callback
fixture adds a typed deferred collection and an unrelated-view negative control.
Targeted Windows validation is required for that fixture. Use the existing
`[windows-test-diagnostic]` CI policy to compile and run it without a DLL build;
no new hardware session or deployment is part of this validation. Native ground
RT acceptance remains absent for both preferred-stance round trips.


### Owned native controller execution

Continued from `a081e077` (whose targeted Windows suite passed 55/55). The
supported factory transfers one atomic controller reference through its output
slot. Ordinary and optimized returned types have different evaluators but the
same output-slot/delta/context ABI. Evaluation produces an opaque job result;
its availability does not prove delivery to physical support. The optimized
factory can substitute a rig provider, so its retained provider must not be
assumed equal to the input provider.

The new general controller execution interface invokes that factory and the
returned type's evaluator, preserves typed initialization parameters, binds the
source asset GUID, construction owner, retained rig and model view, and refuses
duplicate original steps. Entry bytes and virtual targets are checked. It holds
the native reference until explicit retirement on the owning animation job;
there is no arbitrary-thread native destructor. Source asset/model lifetime and
the native job context are caller preconditions, not facts inferred from memory
readability. The Arcade port remains unavailable until those preconditions can
be supplied by the physical animation path.

Cancellation now has a concrete tag boundary: stop evaluation, allow original
native dispatch/leave processing, and observe the owned collections absent from
both queued and active lists with their phase arrays cleared. Foreign active
events do not need to finish. Native leave can re-arm kind2 tags, so a single
elapsed frame is insufficient. Unknown collection types, alternative queues,
cycles, changed identities or incomplete reads cannot authorize release. The
reference decrement follows the native atomic +8/+20 destruction contract.
The superficially similar rig-provider release at `487d430` calls a different
virtual interface and is deliberately not reused. Retiring a reference or its
tags does not establish physical cancellation or stance completion.

The focused suite passes 3,986 assertions with warnings as errors, including
both evaluator types, typed mirroring/ND inputs, duplicate steps, 30/60/120-style
native deltas, owner loss, missing output, failed invocation and pending/retired
native events. The same checks pass address/undefined sanitizers. These are
production-path tests with simulated native calls, not execution in the game.
The Windows-only invocation adapter still requires the targeted MSVC gate.

Next connection: native pose delivery through the local riding graph, followed
by supported entry/exit composition around the existing board-fixed foot-crossing
clip. No factory-context reconstruction, render-pose override, direct stance
write or board manipulation is enabled. Genuine forward-riding acceptance
remains outstanding; the owned-controller implementation is a component of the
selected coordinator route, not an accepted Switch actuator.


### Physical pose source and construction context

`4fe535d3` passed the targeted Windows suite (55/55), in addition to its
3,986 local assertions and sanitizer checks. Subsequent static analysis found
that the retained provider is a pair: controller `+38/+40`, copied from
construction `+8/+10`. Both identities are now checked. The optimized factory
may derive that pair; it is not required to equal the construction input.

The supported physical pose path is now identified independently of render
playback. `febe60` reads the local model view's `FeatureGameState` property
(`71e3608`), then runtime `+18` and pose definition `+20`. It queries native
joint transforms into the packet consumed by `ff15d0` / `47d7ac0`. Runtime
`61adc68` is constructed by `11fcc90`; `11fd3f0` publishes it and invokes
`11fd840` initialization. The latter retains provider `+10` and pose `+18`
through distinct reference interfaces. `11fcd90` destroys and unpublishes it.
These findings come from the pinned supported executable, not another build.

A general read-only source observer now authenticates the descriptor, getter,
occupied cell, runtime type and repeated identities. Shared defaults are refused;
inherited views retain their actual origin. The existing bounded factory
callback records construction and returned provider pairs alongside before/after
local and construction-view pose identities. Foreign or unavailable views stay
explicitly unattributed. No new hook, native invocation or property write is added.

This resolves how to observe the physical native context, not its lifetime lease
or safe replacement. The next native question is whether the observed factory
context and retained pair correspond to this physical source. Existing captures
omit these words, so replay cannot answer it. Route C through the existing
coordinator remains selected; the live RT actuator remains unavailable. Physical
entry/exit blending, support, commitment and downstream interpretation still
require implementation and exact-candidate acceptance.

The updated focused suite passes 4,062 assertions with warnings as errors and
address/undefined sanitizers. The actual factory wrapper fixture also checks
returned provider provenance and preserves an unavailable physical source; its
Windows validation is pending. A bounded ordinary push reference can answer the
remaining context correlation without another stock recovery timing experiment.


### Scoped native actor initialization parameters

The diagnostic runtime at `8d059f9a` built successfully. Its broad Windows test
job failed because the Manual fixture lacked two observer stubs. The fixture-only
repair `e03acde6` passed the tests-only workflow `46514283870`: 149 Windows
preflight tests and 55 targeted tests, with Linux and macOS checks also passing.
This does not relabel the earlier failed run or establish gameplay acceptance.

The initialization-parameter lifecycle is now closed from the supported binary.
Caller `f40790` constructs a `0x60`-byte stack object through `127d510`, supplies
it at construction context `+18`, and invokes non-deleting destructor `127db80`
after native construction and initialization. Constructor bases initialize the
native object header and shared-empty metadata; destruction delegates through
`1203b30`, `12c5a00` and `5d43ab0` to release that metadata. The deleting
destructor is a different interface and is not used for owned stack storage.

The new scoped parameter API calls these authenticated native entry points. It
accepts explicit orientation, position, scale, start tick, facing and mirroring;
it writes only its own freshly constructed parameter object. The callback runs
within that lifetime, and cleanup occurs on both success and failure. It must
run synchronously on the owning native animation job. No actor, view, stance or
physical pose is overwritten, and the callback must not retain the parameter
address. These clip initialization values do not establish persistent stance.

The focused production-interface suite passes 4,121 checks with strict warnings
and address/undefined sanitizers. Byte mismatches, invalid values, unexpected
native construction results, both mirroring inputs and unsuccessful callback
cleanup are covered. Windows validation of this new component remains pending.
The component is not part of the already verified diagnostic DLL. The selected
coordinator route still needs the live physical context correlation, native pose
delivery/composition, persistent commitment and bidirectional native acceptance.


### S08 physical context reference and native pose composition

S08 used the verified diagnostic runtime `8d059f9a` for one ordinary push and
release. Its retained capture has SHA-256
`389b0a72a17a8d1a634697233b262aff8d73b102117fbb0c19653358aeb3c33b`.
All seven factory rows correlate to the local physical pose owner and definition,
with stable source identities and matching construction/retained provider pairs.
The FeatureGameState provider is distinct from the controller provider in every
row; those interfaces must not be conflated. All seven returned ordinary
ActorController instances. This reference does not explain the missing master
shuffle through an optimized factory path. No master shuffle or new stance
commitment was observed in this ordinary-push reference.

The producer stream retained seven paired factory rows and 158 actor rows with
no producer drops or unpaired rows. The controller footer is explicitly
incomplete: its drop counter changed from 201 to 202, despite retaining all
2,650 expected rows. Therefore the whole capture is not lossless. This capture
contains no foreign or orphan factory rows; other foreign animation views remain
unattributed. Core closed the lease, restored the exact prior installation and
preserved all 193 snapshots and the score pack. No further hardware is queued.

The resulting actuator decision is unchanged but better supported. Route A's
stock recovery still lacks the required forward-riding trajectory. Route B's
owned actor/factory facilities are usable components, not an independent complete
actuator. Route C, composing existing clips through the authorized coordinator,
remains preferred. Construction ownership correlation is now established; the
missing interfaces are the serialized local graph evaluation/publication boundary,
supported entry/exit trajectory, and persistent stance/consumer commitment.

Implementation proceeds with authenticated native two-pose composition at
`10d50a0`, used by native BlendStack and other controllers. Its inputs are the
live job builder, retained provider/definition pair, two pose jobs and a weight.
It constructs native dependencies through `10d4f10` and processor `1174780`;
math `488c4d0` / `4885070` establishes weight zero selects the first pose and
weight one the second, including the native constructor's depth-based reorder.
The ordinary caller's remaining argument profile is preserved exactly. This is
a native job constructor, not a write to a render skeleton or physics buffer.

The owned-actor API now permits one such composition per evaluation step, only
with its actual evaluation context/builder and matching physical owner/definition.
It rejects stale steps, duplicate construction, unavailable sources and changing
identities. Invocation failures fault the actor; they never publish success or
retry in that step. Callers must already own the serialized evaluation and keep
all native dependencies alive until retirement; pointer checks cannot grant that
lifetime. No gameplay operation is enabled by this component alone.

The focused suite passes 4,239 strict-warning checks and the same checks under
address/undefined sanitizers, including weight endpoints, intermediate weights,
invalid inputs and identity changes during invocation. These simulated native
calls verify our production adapter, not physical gameplay. Targeted Windows
validation of the blend adapter remains pending. The preceding scoped-parameter
component passed Windows workflow `46518246396`, 55/55 tests after its typed-byte
comparison repair. Both preferred stances, physical travel/support, persistent
commitment, downstream tricks and OFF restoration still need exact-candidate
native acceptance.


### Physical native pose submission boundary

The blend component `070b15d5` passed targeted Windows workflow `46522596129`,
55/55 tests, including stance input and the actual producer wrappers. No runtime
DLL or hardware installation was requested for that component.

The physical publication dependency is now traced in the supported binary.
Model jobs `116b300`, `116b570` and `1228d60` read FeatureGameState's pose,
resolve the real root controller through `11f61d0`, evaluate it with the live
builder and model view, dispatch native events through `11f71d0`, and submit
the resulting job to that same physical pose through `11e5fc0`. The root getter
uses descriptor `7271e70` and runtime `+10`. It is distinct from the previously
examined definition getter `11f18c0`; no root-controller replacement is needed
at the submission boundary.

For the ordinary profile, submission builds the dependency graph through
`11e58b0`, executes kernels via `11e6290` / `11e37e0`, releases job resources
through `120af70`, and returns an empty task handle in the original output slot.
A different profile branch reaches `120d810` / `11e5cf0` and can queue work.
The adapter refuses that branch; an arbitrary elapsed frame is not a retirement
proof. Animation event retirement remains separate from pose-job execution.

The new production submission adapter authenticates the entry and three exact
native call sites. It accepts only the current local model view, matching
physical destination and unchanged ordinary native profile. The composer may
return a new job built in the current builder. Only that job argument changes;
the native output slot, destination, view, builder and profile are preserved,
and the original function is invoked exactly once even when admission fails.
Unknown, missing, empty, unchanged or foreign results cannot synthesize a
composition. The adapter returns the original native result and separately
reports whether the physical source identity still matches after return.
Neither report establishes stance completion.

The focused production-path tests exercise actor evaluation, native blend and
submission together, including all three callers, duplicate steps, wrong bytes,
foreign owners, queued profiles, invalid jobs and identity/profile changes.
All 4,390 checks pass with strict warnings in optimized and address/undefined
sanitizer builds. This adapter is not yet installed as a runtime hook. The
current native-delta/owner scope, source-asset lifetime, cancellation and native
stance commitments must be connected before enabling the Arcade port.

A bounded closed-game request for six existing entry/exit sequence and clip
metadata records is prepared with Core. It requires no launch, input, DLL or
preference change. The already decoded crossing clip starts with one foot away
from the board, so authored entry/exit and native support cannot be assumed.
No extracted assets enter the repository. Route C remains selected and the
bidirectional ground RT toggle remains unavailable pending the complete native
transaction and physical acceptance.


### Standalone clip execution

The selected foot-crossing asset is a `ClipControllerAsset`, not an actor sequence.
Supported-build constructor `1127db0` installs asset type `6197be8` and factory
interface `6197c70` at `+28`; slot `+18` invokes `10e7e40`. That factory calls
`10e46d0` and transfers one controller reference. Its native `ClipController`
(`618c138`) and `ExtendedClipController` (`618c2d8`) evaluate through `10ecd40`
and `10ed240`. Both use the shared `11f3fe0` owner/provider/definition/tag-bundle
initialization, native clock `+1c`, and `11f4640` / `11f7b10` tag queue path.
The extended type is not evidence that the authored clip loops.

Owned execution now supports this separate factory binding and both returned
runtime types, reusing the existing physical blend and retirement lifecycle.
Asset/runtime family mismatches are rejected. Standalone initialization currently
accepts only native defaults: actor mirroring parameters must not be silently
passed to a factory that queries a different parameter interface. No clip, pose,
heading or stance flags are rewritten. Asset/model lifetime must still be held by
the owning serialized native job.

Focused strict and sanitizer tests pass 4,562 checks, including both clip runtime
paths at half/one/two native tick deltas, repeated polling, physical composition,
wrong factory/type/owner rejection, cancellation and pending native tags. The
preceding submission adapter passed Windows run `46526627803`, 55/55 tests.
These results establish callable transaction components, not gameplay acceptance.
Runtime wiring, supported riding entry/exit, persistent stance commitment and
native downstream interpretation remain required before enabling ground RT.
Core has queued the six-range closed-game S09 asset read for the entry/exit
trajectory question; the Switch worktree has not accessed the hardware.


### Typed clip phase initialization

The standalone clip start contract is now authenticated. Native query `112abf0`
recognizes the base initialization interface; constructor `1129140` creates its
48-byte object, and `1129420` is the non-deleting cleanup. Caller `126aec0` uses
that object on its stack, writes the native start tick at `+28`, supplies it via
construction context `+18`, and destroys it after the child factory returns.
`10e46d0` consumes this same query and start field. The ND parameter interface
also answers the base query; actor mirroring parameters remain a different type.

A scoped clip parameter API now follows that lifecycle and accepts finite,
nonnegative native start ticks. The factory validates the typed parameters and
rechecks their context pointer before invocation. Initialization is separate from
positive native advancement; no actor clock or completion flag is directly
written. Focused strict and sanitizer tests pass 4,650 checks.

The root construction path also resolves S08's differing provider pointers:
FeatureGameState `+10` supplies a definition to `487c770`; that function creates
an owned provider/definition pair. All seven retained S08 factory correlations
have this source field equal to the physical pose's definition, while the actual
controller provider is distinct. The historical capture key `provider` for the
source field must not be used as the factory's construction-provider pointer.
This identity correlation does not grant a cross-job asset lifetime.


### Physical-source factory context

The construction adapter now follows `11f5480`: derive the native counted
provider/definition pair through `487c770` with its ordinary null optional
arguments, retain the physical pose through `18a80d0`, and supply the five-pointer
factory context with explicit parameters and model view. Temporary provider and
pose references close through `487d430` and `24f4090`, including failed factories
and source turnover. A returned controller owns its separate references and
continues through the existing evaluation/tag-retirement lifecycle. No original
controller slot is replaced.

The adapter requires an authenticated current local job and rechecks the complete
physical source before and after construction. These references do not retain an
asset bundle or the model view. That remaining ownership requirement is explicit;
a matching pointer or a passing callback cannot provide it. Focused sanitizer
checks pass 4,748, including actual production factory-path integration and source
turnover during the callback. Runtime invocation and native gameplay acceptance
remain unavailable until the complete transition and lifetime contracts are met.

### Clip event ownership

The standalone clip constructor `0x10E46D0` calls base `0x11F3FE0`, which
constructs the tag bundle at controller `+0x48`. Both clip evaluators
(`0x10ECD40`, `0x10ED240`) enter `0x11F4640` and `0x11F7B10`, matching the
existing deferred event path. The ownership reader now accepts both authenticated
clip runtime types with the same collection, queue, membership and repeated
identity checks. Tagless clips, foreign queues and replaced controllers remain
unattributed. This enables source attribution for authored clip events; it does
not supply an event, invoke a mirroring setter or establish stance completion.

### S10 trajectories and native pose mirroring

The three requested resources and their exact channel maps decode successfully.
Normal setup entry/exit and early mongo setup preserve foot order in the authored
board frame, with no board-axis turn. For fixed travel parallel to that axis,
these endpoints cannot supply the requested lead exchange. The earlier crossing
clip remains a candidate, but raw foot height and its separate sequence track
still require native support/placement authentication. These are authored curve
observations, not world-space gameplay acceptance.

Native `MirrorController` evaluation `0x10EE290` passes its child pose job,
current builder and retained provider/definition pair to `0x110DD80`. Owned
execution now exposes that same pose-job operation before final composition.
It refuses repeated mirroring, stale steps, changed ownership, missing bindings
and invalid native outputs; failure does not allow a retry. Its result feeds the
existing native blend path. This does not reproduce the parent controller's
whole evaluation context, change persistent mirroring or establish a supported
riding transition. Route C remains selected; support, asset/model lifetime and
persistent stance/consumer commitment still prevent enabling ground RT.

### Native physical animation job boundary

The three physical model callbacks expose a native batch in their second
argument. Its entries bind a model and the delta actually supplied to the root
controller. The SDK adapter now scopes that batch on the animation worker,
matches the local model uniquely, and admits only the corresponding native
submission call. Nested callbacks mask the enclosing scope, including when
their owner is unknown. This serial identifies an animation callback; it is not
a replacement input or physics clock.

The client retains its transaction lock through the native submission. OFF,
owner replacement, changed batch membership, duplicate submission, an unknown
profile or an unsupported source preserves the original call. A continuation
executes the original exactly once even when the client declines composition.
Only the job argument can change; destination, builder, view and profile remain
native. The adapter authenticates the supported image and all entry/call bytes
before installing through the SDK hook service.

Focused tests exercise the actual actor evaluation/blend/submission path with
native deltas0.5/1/2, nested scopes, unreadable or changing membership and
cancellation. A separate Windows test compiles the runtime adapter and checks
argument/return preservation, local ownership, OFF, duplicate callbacks and
LastError preservation. These are software checks, not physical acceptance.

This closes the current-job invocation boundary, not source-asset residency
across jobs or model teardown. No production client starts these hooks yet, and
the Arcade native port remains unavailable. Route C still requires a supported
riding trajectory, cancellation/retirement through native ownership and persistent
stance/trick commitment before ground RT can be enabled.

### Resident lifetime and per-job clip execution

The existing authenticated before-level-transition callback runs before native
level teardown. The animation service now closes admission at that boundary and
waits for the current composition to return and release its native references.
Active states13/21 admit work; an unobserved or departing level does not. This
reuses the established lifecycle instead of inferring residency from a readable
asset pointer or an asynchronous compartment-unload return.

A tagless clip sampler resolves its named asset inside that lease, checks its
exported GUID, native type, own Game compartment and empty authored tags, then
constructs the physical source and typed start parameters. Native evaluation,
optional native pose mirroring and blend submission all use the current native
builder/view/delta. The controller releases only after the synchronous original
submission returns. Only scalar animation phase survives across jobs. Unknown
retirement remains unavailable; no completion flag or arbitrary destructor is
substituted. Base construction at11F3FE0 authenticates the asset tag collection
at+30 and the resulting controller tag bundle.

The focused transaction tests pass5,510 checks under address and undefined
behavior sanitizers, including both runtime clip variants, native deltas0.5/1/2,
repeated jobs, physical-source/reference pairing and a threaded teardown barrier.
These checks establish software contracts, not a physical riding transition.

### Bounded physical composition trial

The development-only arcadestancepose command exercises the selected existing
crossing clip through that sampler, with Arcade OFF, one authenticated local
owner, a fixed authored interval and a1,500ms wall limit. Its blend returns to
the original graph before the passive observation tail. Unsupported construction,
missing positive advancement, source turnover, cancellation and failed retirement
end further composition. No persistent stance value is written.

Physical observations come only from the existing original physics listener
after body-layout authentication. Each copied observation keeps its physics
sequence and time; a native animation return is not labeled a new physics step.
Admission and continued composition refuse stale, changed-owner or non-riding
observations. The command cannot replace or extend a pending request.

The next native question is whether this authored crossing path actually changes
foot placement in the physical riding pose under native support and blending,
and restores coherently. Route C remains preferred. A passing pose trial alone
would still leave persistent mirroring/relative stance, support continuity and
downstream input interpretation to implement and accept before enabling RT.

### Guarded native property commitment

Supported setter11DD7A0 returns the local cell allocated by11DCFF0. That
allocator may copy an inherited/default value during initialization, but the
setter writes the requested Boolean to the target view's own occupied cell.
The SDK interface authenticates both function prefixes and the descriptor's
secondary setter slot, compares the source value, invokes once per transaction
serial, and verifies the returned local cell/key/page/value under the same
owning-job predicate. A lost owner after invocation is explicitly unverified;
it never causes a stale-model read, retry or copied-bit rollback.

This supplies the selected coordinator's native publication operation without
pretending that a property write is the full stance transaction. No runtime
client invokes it yet. Physical crossing/support, appropriate commitment timing
and persistent downstream interpretation still gate RT availability. Focused
strict and sanitizer tests pass5,584 checks, including both Boolean directions,
local/inherited/default sources, duplicates and failed publication.

The original-RT coordinator now accepts scoped native clip receipts alongside
persistent native actors. Scoped observations retain the exact clip asset and
monotonic job serial, and require retirement of each real controller. An address
change or reuse does not pretend that a native actor stayed alive across jobs.
Changed graphs/assets, unretired instances, rewound jobs, clock advancement on a
duplicate job and mismatched commit/exit receipts cancel. Physical support,
commitment, downstream interpretation and persistent target stance remain
independent gates. Strict and sanitizer coordinator tests pass5,676 checks.


Native property observation/publication is now exposed only inside the original
animation-job callback. Both clip sampling and property access authenticate the
same local owner, view, job serial and resident lifetime epoch. Named properties
also require their exact exported GUID, Boolean descriptor types and own Game
compartment. A refused publication consumes its transaction serial and cannot
become a delayed write on another job. No runtime client invokes publication yet.
The physical trial remains frozen at071871d0; these later source changes are not
part of that DLL or evidence of a completed stance toggle.

Offline inspection also identifies a separate native board-orientation wrapper:
factory103B3C0, construction104B7E0 and evaluator105BA40. Its child-event boundary
publishes the configured Boolean through the native setter and applies a deck
half-turn quaternion with configured child fixups in pose kernel104F650. This is
not authority to rotate the physical board. The original physics input frame
separately consumes BoardBackwards XOR Mirrored, Mirrored and the fakie producer;
those coordinate conventions must stay distinct in the physical trial.

### Resident asset ownership correction after S11

S11 ended before push or pose execution: its observer required a true
TwoFeetOnBoard value, but the captured value came from a zero-key asset default.
The old observer searched all compartment registries in reverse order, so that
selection is not proof of the property used by the local Game graph. Native
lookup41B5800 searches the Game registry first, then recursively searches its
imports in forward order through3DB78D0/3DB7F60. The corrected private observer
keeps other matches explicitly unattributed and never substitutes a later GUID
match for the first native reference. S11's log baseline also occurred after
that failed admission; its historical log rows do not establish an S11 action.
The Core engineer restored the exact prior installation and all194 snapshots.

The original riding input configuration independently identifies Mirrored as a
Static-compartment1 asset. Game lookup may legitimately import that descriptor.
Names alone did not establish its lifetime: Static teardown4649F60 and Game
teardown464B450 both queue compartment unload through41B4870. The animation
service now authenticates and hooks that wrapper, closes its resident lease
before the original can queue teardown, and waits for current controller
retirement. Static and Game assets can then use the same owning-job interfaces;
streamed and other compartments remain unsupported. No asset pointer persists
across jobs, and unload return cannot reopen admission. Native arguments,
return values and LastError are preserved.

Strict and address/undefined-behavior sanitizer runs each pass5,957 focused
checks, including imported Static properties/clips and concurrent teardown.
Windows validation remains pending for this change. No persistent stance
publication is enabled. Route C remains preferred; the immediate native
dependency is corrected read-only Game selection and clip residency, followed
by physical crossing/support under the bounded existing clip transaction.
Source/target riding configuration, coherent travel, persistent commitment and
downstream native interpretation still require native acceptance.

### Physical foot targets and support-control inputs

The retained physics IK configuration identifies LeftFootEffector and
RightFootEffector at+50/+58. InitializationFE56B0 resolves their skeleton
indices into core+698/+69C. FEBE60 queries those joints from the current
FeatureGameState pose through488D1A0 and places their positions in packet+320/
+330;47D7AC0 copies them to physics context+8A0/+8B0. The transform query walks
the skeleton parent chain. These are composed animation/IK targets; they are
not independently verified post-solver sole positions or board contacts.

The same IK configuration's LeftFootOnBoard/RightFootOnBoard fields+c0/+c8
refer to Float.IK.Physics.FootToDeck.Left.Reach and
Float.IK.Physics.FootToDeck.Right.Reach, with GUIDs
41b56c2b-f8a4-38e0-41b5-6c2bf8a438e0 and
ffdff150-8a22-bbb5-ffdf-f1508a22bbb5. Physics IK1012FC0 consumes their Float
interface67745308 from the current model view. Interface1182000 resolves
asset+60; getter11DD500 uses the existing occupied/inherited property lookup.
This establishes support-control inputs, not a contact or stance verdict.

The owning animation-job service now exposes a read-only occupied Float
observation with its supplying view. It authenticates GUID, Static/Game
residency, both descriptor types, the exact current job and bounded view
inheritance. Missing/default-only, cyclic, nonfinite and changing observations
remain unavailable. The existing bounded pose trial records these two controls
before and after submission, explicitly without claiming verified contact.
No support value is written and the ground RT actuator remains unavailable.

Strict and address/undefined-behavior sanitizer runs pass6,047 checks, including
foreign assets, inherited source attribution, owner expiry, recycled pages,
occupation loss and changed parent chains. The actual pose-controller fixture
also checks the exact two property identities; Windows validation of this new
observation is pending. Parent4ACFF1F5 has passed targeted Windows tests and
Windows preflight; its full runtime build is still running. The S12 read-only
worker remains frozen and queued with Core. Route C and its physical native
acceptance dependencies remain unchanged.

### S12 asset ownership and explicit native clip borrowing

Core completed S12 on the restored7C2CD257 installation and closed both native
processes afterward. Exact DLL, settings, installation receipt, launcher,
all194 rollback snapshots, score data and preferences were preserved. The
frozen observer initially failed before asset reads because its snapshot helper
lacked an import; a separately retained one-import correction produced12 rows.
These rows are offboard state504 with zero velocity. They establish asset
availability, not ordinary grounded support or a stance transition.

The selected authored crossing clip is tagless and has exactly one matching
registry candidate in compartment6, with its exact exported GUID. Native Game5
lookup cannot reach it. That registry candidate remains unattributed to a stock
local animation graph. TwoFeetOnBoard and IsPushing both resolve through Game5
but have zero keys/default false; neither is an occupied support observation.
Mirrored resolves through imported Static1. No input or pose trial occurred.

Route C remains selected: borrow the existing clip explicitly into the owned
local physical model transaction. The service now requires the requested
compartment and checks the returned asset's own compartment as well as GUID,
type and tags. Game5 may still import Static1; an explicit sublevel request
cannot substitute another compartment. The probe requests6. This is explicit
Arcade ownership, not evidence that a stock graph owns that clip.

Cached supported-build inspection closes the immediate lifetime dependency:
prepare-unload41CA7C0 and resource release/registry clear41CCF10 enter the native
resource critical section through41B06C0. Compartment destruction41B4B90 holds
the root critical section while destroying the registry and removing its root.
Their lock/unlock thunks resolve to the Windows critical-section imports.
The scoped resolver tries both native locks without waiting and checks the
compartment root, id and registry only after acquisition. Busy, missing or
changed contracts refuse sampling and release any partial acquisition before
the original submission. Successful borrowing lasts through synchronous
submission and controller retirement. The existing level lease still excludes
manager teardown; no native asset pointer becomes persistent transaction state.

Strict and address/undefined-behavior sanitizer runs pass6,317 checks, including
a previously running unload, unload queued during ownership, partial lock
cleanup, byte mismatches, wrong compartments, and native clip advancement and
retirement at30/60/120Hz. AB5C52E2 passed the Windows runtime build, targeted tests
and Windows preflight. Windows validation of this new borrowing path is pending.

The next bounded native trial must establish positive clip advancement and its
physical effect in explicit travel, board, body and foot frames, with occupied
support-control observations. Native physical support and persistent stance
commitment remain unverified; no RT actuator or success publication is enabled.

### Resident clip constructor preconditions

BEC1E273 passed the Windows runtime build,57 targeted tests and149 preflight
tests. The candidate was downloaded and verified but not installed. A final
constructor audit found that a resident ClipControllerAsset alone is
insufficient:10E46D0 decodes its primary data at+40 and unconditionally calls
that data's virtual interface, even after its missing-resource branch.
120AC90 also consumes the mapping at data+30 and the resource's retained
runtime at+28;517730 is the same retained-runtime getter.

The scoped sampler now refuses absent or unreadable primary data, mapping or
retained runtime before native construction. These are availability checks
under the previously authenticated lifetime locks, not independent asset
ownership evidence. Native code retains responsibility for its data semantics.
Ten negative dependency cases preserve the original submission exactly once
without constructing an actor or retaining a pose. Strict and sanitizer runs
pass6,367 checks. The corrected candidate still requires Windows validation.

The bounded physical trial remains pending; the previous DLL is held. This
change supplies a native invocation precondition, not a stance actuator or
evidence of physical acceptance.


### S13 ordinary riding admission and next implementation boundary

85491EA7 passed the Windows runtime build,57 targeted tests and149 preflight
checks. Core ran the bounded trial with DLL SHA-256
E39E331908821AADFA61A6BFB6B3ECA54A04F475842014F55E33D30AABB1F20A.
One normal mount reached state100; one ordinary push then established forward
travel at about4.978m/s. The selected compartment6 clip and its constructor
dependencies were available. The request nevertheless returned unavailable
before BEGIN: no native animation job, advancement or physical pose change was
recorded. The later accepted zero-strength command was cleanup, not animation
admission. Neither the capture nor that console response proves an actuator.

The237 external samples distinguish board-root travel, physical board axes,
named final-pose ankles, preferred Goofy, native Mirrored and BoardBackwards,
and derived input publications. The named right ankle stayed ahead relative
to world travel. Root and reference-body velocities agreed in the approach;
that does not establish the reference body's orientation or a fresh internal
physics observation. Stable external bytes do not establish an atomic step.
Core restored the exact prior installation and settings, retained all195
rollback snapshots, stopped both processes and returned the hardware.

Route C remains preferred: use the authored crossing trajectory through the
owned native animation submission, then verify physical support and persistent
native commitment. The immediate missing interface evidence is admission of
that submission, before testing its physical effect. Cached-executable checks
of the production job, submission, clip, Boolean and asset binders all pass;
this excludes a static fingerprint mismatch but not a live hook conflict.

The next bounded audit reuses that same DLL. Its compiled instruction pins
identify the exact level lifetime, original-step physical cache, current owner,
probe state and native-service readiness without changing them. It retains
unattributed or non-atomic reads explicitly. A missing prerequisite at the normal
mount closes the session before push or pose. The audit is not a replacement
physics observer and cannot manufacture a successful admission. No RT actuator
is enabled; native support, commitment and downstream gameplay acceptance remain
required.


Further supported-build inspection closes the alternate bone-cache question:
4776F80 passes the rig's body pool to4776BB0 with a destination at rig+2F20.
The latter copies board body8 to destination+6A0 and rig bodies1..25 to subsequent
64-byte slots. Thus getter476AF90's rig+35C0 cache is a derived publication of
the same rigid-body source. It cannot independently repair unknown physical
poses or supply missing support evidence. The existing reader is retained.


### S14 isolates the initialization conflict

The unchanged candidate passed the stationary and moving admission observations:
level epoch21 was open; the original physics cache was known, state100, and
owned by the authenticated local player; body prerequisites and moving travel
alignment passed. At the request, job, submission and clip binding completed,
then Boolean binding refused. No BEGIN or animation job occurred. Core restored
the original installation, preferences and score data and verified all196
rollback snapshots before releasing the hardware.

The existing trainer installs its state-write lookup observer at11DCFF0 during
its first update. The later Boolean binder required pristine bytes at that same
entry. This source conflict explains why the cached executable passed but the
live service stopped at Boolean authentication. The fix authenticates that
native contract during runtime initialization, before SDK instrumentation, and
retains it for the same supported image. A changed first observation stays
unavailable; no arbitrary detour is accepted and no trainer hook is bypassed.
Startup preparation neither installs animation hooks nor grants job authority.

The original-step rigid-body positions also agree with named final-pose ankles,
hips and board root in the stationary setup to less than0.7mm; named front-to-
back truck direction agrees with board body8's longitudinal axis. These separate
reads are not atomic support or transition evidence. The diagnostic's hips
vector is now explicitly named axis Z, rather than anatomical forward.

Optimized and address/undefined-behavior sanitizer suites each pass6,372 checks.
The new initialization regression fails with the previous Boolean binder.
Windows service tests and the changed runtime still require validation. Route C
remains selected; physical animation advancement, support, persistent commitment
and both preferred-stance gameplay round trips remain unverified.


### S15 native physical submission and cancellation ownership

1A47A5FA passed the Windows runtime build,57 targeted tests and149 preflight
tests. Core ran DLL SHA-256
26D57CF56B951FCC5A27D887A2379E3DF9BF1DCEA93AFFE64767679992F3E4DB
after a normal mount and one ordinary push. Three owned native jobs constructed,
advanced, composed and synchronously retired the selected tagless clip. Native
ticks advanced10 to12 to14 to16 with weights0.125,0.25,0.25. The original physics
steps then measured right-minus-left foot separation along world travel changing
from0.34417m to0.27357m. Board longitudinal axis and travel remained coherent
near4.97m/s. The leading foot did not exchange.

This establishes physical influence through the native submission, not a full
transition. The capture ended before the intended blend interval and recorded
no original-graph restoration tail. Mirrored and relative riding stance remained
false. FootToDeck values are IK controls, not independently authenticated contact.
Hips axis Z is not anatomical forward. External and internal clocks have different
epochs; their raw timestamps must not be compared. The worker's completed-window
receipt establishes bounded invocation only, not authored trajectory completion.

Source inspection found that production controller-route withdrawal also cancelled
the OFF-only physical probe, although the probe owns no controller route. This
coupling is removed; explicit mode reset still cancels both. The old capture cannot
uniquely identify its end cause. The next candidate records elapsed native phase,
explicit cancellation, deadline, level departure and whether the unmodified native
submission returned at the end of the blend interval. None of those fields
certifies physical completion or persistent stance.

The actual probe controller passes2,331 sanitizer checks, including a three-job
partial-run regression. The generated production Manual lifecycle passes702,486
checks including explicit OFF restoration. Exact-source negative controls fail
with the old cancellation coupling and when explicit OFF cancellation is removed.
These local checks mock platform/native boundaries; Windows compilation and native
trajectory validation remain necessary.

Core restored the exact7C2CD257 installation, preferences and score data, verified
all197 rollback snapshots, stopped both processes and revoked the session. Route C
remains selected. The next bounded trial must retain the full native interval and
original-graph restoration evidence before increasing blend strength or adding
persistent commitment. Production RT remains unavailable; support, both toggle
directions and downstream gameplay acceptance remain unresolved.


### Ordinary riding pose retention

All130 retained S15 external samples pair state100 with native input mode1.
The production transaction already permits modes0 and1, and the existing input
policy identifies mode1 as ordinary riding. Its original-step physical cache
instead rejected every nonzero mode. The cache now retains modes0 and1 while
preserving owner, action/contact generations, freshness and cancellation checks.
This grants no support, anatomical-frame, stance or consumer authority and does
not enable the native port.

Strict and address/undefined-behavior sanitizer runs each pass6,438 checks,
including both modes at30/60/120Hz. Reinstating the old mode predicate fails the
new original-step retention regression. The actual Windows adapter fixture now
uses observed ordinary mode1 and rejects mode2. This follow-up requires its
Windows validation in the next necessary compiled candidate; it does not change
the E6CC3340 physical-probe DLL currently being validated.


E6CC3340 passed57 targeted Windows tests, but preflight stopped in the Manual
reservation source generator: its cancellation-stub replacement matched both
the new independent probe and native stance. The replacement now names the
native_stance namespace. All six generated variants compile under sanitizers;
the current variant passes711,617 checks, all five rollback controls fail for
their intended assertions, and every source-correspondence check passes.
The corrected candidate combines this test fix with ordinary mode1 retention.
The E6CC3340 DLL is held from hardware use pending a fully validated successor.


58D4FB09's actual Windows adapter regression then exposed the same old mode0
condition in the outer physics callback. The callback and cache now share the
ground-observation predicate, so their admission cannot diverge. The exact
callback, port, body reader and existing adapter fixture pass24 local sanitizer
checks across both ordinary modes; the previous callback fails that fixture.
Platform clock/memory and surrounding owner/tick boundaries are stubbed in this
local run. The focused cache suite also passes in strict and sanitizer builds;
Windows validation of the corrected callback remains required.


### S16 complete physical blend interval and support ownership

B3B7B4A3 passed the Windows runtime,57 targeted and149 preflight tests. The
25-percent diagnostic completed11 advancing/retired clip jobs over authored
ticks10..32, followed by the original submission at the34 boundary. All46
original-step observations retained coherent board direction and travel near
4.982m/s. Foot separation changed but did not cross. No cancellation, failure
or dropped rows occurred. This resolves S15's incomplete blend interval; it is
not persistent stance acceptance.

The ten one-truck external samples occurred before the pose request during
push recovery. All133 samples from the request onward retained four-wheel
records and a level physical board reference. Those external reads remain
non-atomic and cannot grant current-step support authority. The conditional
full-strength attempt then refused moving admission before invoking any clip:
the skater had stopped during the separate review. Core restored the exact
installation and settings, retained198 rollback records and closed authority.

The next diagnostic reuses this DLL and performs one fresh native push directly
before the full-strength interval. Initialization corroborates measured foot
placement with preferred stance and native mirroring; original-step rigid feet
remain the primary physical evidence. No persistent stance write is requested.

The isolated source now reuses Core's shared native-contact extraction from
ECABADCE, including its actual producer/legacy-adapter tests. Independent reader
tokens permit a stance coordinator to observe current board support without
enabling or retiring another feature's contact owner. The imported files are
unchanged; only runtime/test wiring is adapted to this branch. Strict and
address/undefined-behavior sanitizer runs each pass49 checks. This extraction
does not establish foot-sole contact or enable the unavailable RT actuator.


### Native input publication readback

The original-step stance cache now retains a read-only animation-to-physics
publication snapshot. The existing packet, context and export copies must agree
and remain unchanged across the read. The supported producer maps board-relative
polarity to BoardBackwards XOR Mirrored, mirroring directly, preferred polarity
to Goofy ? Mirrored : !Mirrored, and fakie independently. All201 retained S16
external samples agree with this mapping; their non-atomic reads corroborate the
contract but do not establish current-step authority. These are correlated
publications, not independent physical or downstream trick confirmations.

Strict and sanitizer checks pass828 orientation cases and6,462 stance cases.
The extracted actual callback/port/reader fixture passes26 sanitizer checks;
removing the port propagation makes that fixture fail. Platform boundaries are
stubbed locally. Windows validation remains pending for this checkpoint. No
commit write, native consumer authority or ground RT availability is added.


### Physical commitment and independent native receipt clocks

The coordinator now rejects a native commitment receipt until the current
original physics observation places the target foot ahead along world travel.
Positive animation advancement and changed native labels cannot replace that
physical boundary; side-by-side or unchanged source feet refuse commitment.

The S16 capture contains46 native job rows,11 with clip composition. All46
before/after snapshots retain the same physics source; those source reads
precede their jobs by13..99ms. The coordinator therefore retains each receipt
with its actual source step and timestamp while later physics observations
advance. Future/rewound sources and timestamps refuse; input polls cannot renew
the native lease or create another animation job. Persistent physical checks
continue after native exit without fabricating further clip execution.

The focused suite passes6,852 strict/sanitizer checks. Both directions and
preferred stances reject premature physical commitment;30/60/120Hz cases
cover intervening physics steps, native exit persistence and stale receipts.
Private negative controls fail when either the physical boundary is removed or
the old synchronous-step requirement is restored. These are coordinator tests,
not native acceptance; no actuator is enabled and the frozen S17 DLL is unchanged.


### Explicit physical coordinate frames

The port now carries the authenticated body8 board reference and physical hips
axis Z from the original-step reader. The coordinator can check board direction
against that fixed owned reference without inventing nose/tail labels. Optional
named nose/tail observations retain their separate check; neither source may
change convention during a transaction. Hips axis Z is explicitly a bone basis,
not anatomical forward. Left/right leading foot remains measured along world
travel, not inferred from board-local ordering.

Support and native stance/consumer authority are still separate unavailable
gates. The focused suite passes6,889 strict/sanitizer checks and the extracted
actual port fixture passes28 sanitizer checks. The source reader already checks
physical owners, body types/counts and finite orthonormal transforms; copying
those measured frames grants no animation or stance completion. S17 remains
frozen on its prior exact DLL.


### S17 startup source boundary

The single source-aligned full-strength request reached BEGIN, but sampled no
clip. Its admitted physical source was93ms old. The first animation job saw the
same source at104ms and latched restoration under the unchanged100ms freshness
limit. A new original physics observation arrived1ms later; the next job saw it
at12ms, but execution had already been cancelled. All46 job rows remain explicit;
this is not evidence against the native mirrored trajectory. Core restored the
exact installation and settings, verified199 rollback records and closed authority.

Pre-execution admission now forwards the original submission until a fresh
successor of the admitted physics step exists. The original1,500ms deadline,
100ms source lease, authored phase and owner/action exclusions do not change.
Unknown geometry, changed owner, wipeout or invalid delta still refuse. Once
any native clip advances, stale source evidence still cancels immediately and
cannot retry. Waiting rows retain their own explicit status.

The actual controller passes2,671 strict and sanitizer checks, including the
retained startup ordering at30/60/120Hz, both mirrored directions and waiting
cancellation/expiry. Private controls fail with the old startup latch or a
widened source lease. Route C remains selected. The next necessary DLL batches
this correction with the tested contact extraction, input-publication readback
and coordinator boundaries. A full-strength physical crossing, native stance
commitment and downstream gameplay acceptance remain missing; RT is unavailable.

### Delayed native exit and persistence

A focused production-coordinator replay exposed a second asynchronous boundary:
an authentic exit first received100ms after its native job is inside the existing
150ms observation lease, but at30/60/120Hz its subsequent physical persistence
interval can outlive that lease. The previous coordinator then cancelled a
completed native fact despite fresh physical/native-state evidence.

The coordinator now retains the exact first authenticated exit receipt. Only
that unchanged receipt may survive its observation lease; source step, timestamp,
owner, actor, asset, job and commitment fields remain unchanged. First receipt,
active-animation receipts and any modified exit receipt retain the original
lease. Fresh physical support, target foot lead, authoritative stance/consumer
state, owner, polling and whole-transaction deadline checks still govern every
persistence step. No additional native job or completion event is fabricated.

The delayed-exit regression failed before the fix. The strict ASan/UBSan stance
suite passes7086 checks after it, including all three rates, support/stance/
consumer/owner loss and an altered exit timestamp. This is coordinator
verification, not native gameplay acceptance. S18 remains pinned to60d1c814;
this offline change does not alter that diagnostic candidate or its artifact.

### S18 closure and native trajectory composition

S18 on60d1c814 completed11 advancing, composed, retired native clip jobs and
restored the original graph. Physical right-minus-left foot lead along travel
remained positive (.005928..389440m); no persistent stance commitment occurred.
The external AITrajectory placement frame turned180 degrees while the physical
board reference stayed fixed. External samples are not atomic support evidence.
Core closed the session, restored7c2cd257 and verified200 rollback snapshots.
This is a failed stance trajectory, not Switch acceptance.

Route C remains selected. Native composition10e1cc3..10e1da3 uses the concrete
rig definition's B8/C0 descriptors and provider occupation to give placement
and delta trajectory a separate weight. Mask constructor111f340 receives the
clip weight and trajectory weight zero; masked blend10d51f0 builds the native
job. Evaluator1122510 copies the scalar parameters before destructor111f4c0.
All entry prefixes and mask virtual dispatch are checked against build20260929.

The existing clip sampler now has an opt-in trajectory-preserving profile.
It requires both active native sets, authenticated owning definition and an
unchanged pair before and after composition. Missing interfaces refuse; they
never fall back to unrestricted blending. Native jobs retain the existing
synchronous submission and retirement lifecycle. No board transform, velocity
or persistent stance property is written. The bounded development command's
optional third Boolean selects this profile; existing requests default off.

The strict ASan/UBSan suite passes8072 stance/input checks and4735 actual probe
checks, including30/60/120Hz profile propagation, changed descriptors and owners,
duplicate polling, unsupported interfaces and cancellation. Windows validation
and native execution are still required. The next useful native question is
whether preserving placement allows this authored mirrored trajectory to exchange
the actual leading foot. Support, persistent commitment and downstream gesture
acceptance remain missing. Production ground RT remains unavailable.

### S19 validation and ordinary-ground commitment ownership

Exact candidate9988e3b0 passed Windows runtime build,57 targeted tests and150
Windows preflight tests in CI46819790045; packaging also passed. DLL SHA-256
813bb3357ed52c1bc63691af4b2d5a9963038bcf1080e0d71f0d5bd675b2a1a4
is50,460,672 bytes. Core completed the single S19 diagnostic; its authored
workers remain frozen. This establishes build validity, not a working toggle.

The automatic foot-derived stance publisher is not an ordinary-ground
commitment mechanism. At47daa98 the native publisher asks core+3b0, virtual
slot40, for the active physics state. Classifier481bec0 reduces it to its
hundred-family (capped at700);47dab1a writes the result to animation
output+18. The existing47d837c import copies that family to context+1418.
Consequently theff5aa8 requirement of500 excludes ordinary riding100.
It must not be bypassed by changing the family or invoking the gated helper.

Route C therefore requires explicit native property commitment under its
existing animation-job owner after physical transition verification. The native
Boolean setter is authenticated, but target property values, physical support
and the commitment boundary still require evidence. The foot classifier also
consumes evaluated animation-joint positions (fec5f3/fec61e to input packet
320/330, then47d8966/47d8984 to context8a0/8b0), not the independently
observed rigid-body feet. Those coordinate sources remain distinct.

### S19 result and native channel exclusion

S19 closed without physical acceptance. All11 native compositions constructed,
advanced, submitted and retired, with46 original physics rows and a forwarded
restoration job. Physical right-minus-left lead along travel remained positive
(+0.00635..+0.38964m); external AITrajectory placement reached179.996 degrees.
Mirrored, BoardBackwards and relative-switch publication remained false.
Core restored7c2cd257, verified201 rollback records, stopped both processes
and revoked the transport. Capture SHA-256
413e647701cd1fcbbc0a73d660992b23ce71e4fb5ff9f13e869add4701d8e105;
closure69935cb3e3dd91b2e7cd1edd52b1c6dd591bdefe4bc95f857fc346cfe989c88b.
These results do not establish atomic support or a persistent stance change.

Static follow-up found a qualification missing from the weighted-mask contract.
Native4886dbe weights translations only when both inputs mark the channel
active;4886df8 copies a solely active second input without reading its weight.
Rotation has the same branch at4886e0d..4886e36. Zero mask weight therefore
does not unconditionally preserve a channel. S19 did not capture the inputs'
activity bytes or the selected sets' named membership, so this is a possible
mechanism, not a proven explanation of that capture.

Route C remains selected. A second opt-in profile now excludes the two native
sets from a newly derived provider before native clip/mapping construction.
Allocation4882720 establishes definition+10, reference count+8, set count+18
and activity bytes+30. Exclusion487e137 clears the all-active summary and the
selected set byte. The implementation requires the authenticated concrete
definition, distinct active indices, exactly one provider reference, mode1,
all active bytes and unchanged ownership before writing. It changes only the
private provider's summary and two activity bytes. A partial failure retires
the scoped pair before any factory publication. Cached/shared providers refuse.

Clip construction10e47fe supplies that provider to120ac90/120b3e0.
Mapping construction120c360 consumes its active-set bytes; cache equality4880b80
compares those bytes for mode0. No persistent property, pose, board heading or
velocity is written. Native disposal and original-submission fallback remain
the existing sampler's responsibility. The older mask profile and exclusion
are mutually exclusive. The existing development command accepts exclusion
as its fourth Boolean argument; production RT remains unavailable.

Strict warnings, ASan and UBSan pass9295 stance/sampler checks and6800 actual
bounded-probe checks. Coverage includes30/60/120Hz, both mirrored requests,
repeated construction, corrupt byte contracts, shared/wrong owners, unsupported
operations, partial writes, conflicting profiles and restoration. These are
offline interface checks, not gameplay acceptance. Windows validation and
native evaluation of this profile remain outstanding.

A separate bounded read-only helper for Core's next justified loaded-game
session resolves the actual native definition's selected set names and channels.
It requires no candidate install or controller input. Until that evidence is
available, do not assume the selected sets cover AITrajectory or claim that
exclusion fixes S19. Physical foot exchange, coherent support, persistent native
commitment and downstream gesture acceptance remain required.


### Native commitment coordinate source

Candidate b7cdbe7f passed Windows runtime validation,57 targeted tests and150
preflight tests in CI46829551095. Core owns the bounded S20 session; its prepared
DLL and audit package remain frozen. No production stance acceptance is implied.

The existing original-step rigid-pose reader now also retains the optional rig
world motion target from the established client_source_spawn contract. This is
the distinct frame consumed by the native foot-derived classifier; neither hips
nor physical board8 substitutes for it. Finite orthonormal values must repeat
unchanged within the owned read. Unreadable/changing targets stay unavailable
without discarding valid rigid-body observations. Existing owner rechecks and
physics-source lease rules still apply. This read-only addition grants no
support, commitment or downstream consumer authority.

Strict warnings plus ASan/UBSan pass9308 focused checks, including missing,
changing and malformed targets and source-clock retention at30/60/120Hz.
Windows validation of this addition is pending; S20 uses the unchanged b7cdbe7f.

### S20: native exclusion result and remaining output boundary

Core completed the bounded S20 trial of b7cdbe7f, then restored7c2cd257 and its
exact preferences/score pack, preserved202 rollback records, stopped the game
and launcher and revoked the session lease. Capture SHA256:
6840a031f248487febbf3125b33fac6ba11651e1092e6570b37183751b6cbca8.
Closure SHA256:
c2824aad2e26642bfc3f0b5ca9b1e1e932cf11a444db93eae6251a096b18b733.

The independently reviewed definition audit identifies B8 set1 as
SkaterTrajectoryDS (AITrajectory translation/rotation/LandingY), and C0 set2
as Delta_Trajectory_Dof_Set. Hips, both leg chains, ankle/deck effectors,
board and ground have distinct retained sets. The audit is membership evidence,
not proof that evaluated output preserves the requested channel profile.

All11 attempted jobs constructed the tagless clip, advanced positive native
time10 through32, composed, retained the current owner and retired. Original
restoration was forwarded at job13. All46 original physics observations retained
the right foot ahead of travel: right-minus-left projection0.00688 to0.38944m.
Board-axis and travel alignment remained above0.9999999999; speed remained
4.966864 to4.966867m/s. This is a failed physical toggle, with no persistent
stance commit. The initial half-weight job nearly closes the lead, then later
full-weight jobs restore a positive lead; this matters for source/destination
pose selection, not just whether the clip executes.

Correction to an intermediate analysis: native GetTickCount64 and external
Linux monotonic timestamps are unaligned clocks. The external buffer did cover
native completion. Comparing samples within the external command clock still
shows an approximately180-degree animation placement change and a brief
skeleton lead crossing. Those non-atomic skeleton samples do not establish
physical support or override the original-step rigid-body result. Rig world
target reads were unavailable in the external reader; do not substitute hips
orientation for that missing classifier frame.

Offline decoded ankle, ankle-effector and deck-effector trajectories all cross
in the authored clip. The generic native mirroring kernel11a7b70 reflects translation Z and exchanges
paired chains; its selection for this rig was not established. Therefore, source alignment must account for both operations and the native
root/default transforms. A Boolean chosen from preferred stance or physical
lead alone does not authenticate that mapping. No polarity change is accepted
from this incomplete observation.

Route C remains preferred: existing authored transition clips composed through
the authenticated native animation/physics job, with source/target pose matching
and a separately verified persistent commitment boundary. Route A has not
provided a forward-riding actuator; route B's original recovery sequence still
does not establish the required forward transition. Missing interfaces are the
complete source/destination frame mapping, coherent support boundary and paired
stance commitment with downstream interpretation. Production RT remains off.

The sampler now independently verifies the actual returned controller provider
after construction, positive evaluation, optional mirroring and composition.
Both trajectory sets must remain excluded, all other sets active, and the
definition must remain the current local source definition. A factory-created
replacement provider is allowed if its authenticated profile is equivalent.
Readback never edits a shared provider. Changed/unreadable profiles forward the
original job and retire the known controller. This closes a specific ownership
gap; it does not assert that S20 reactivated those sets or fix physical stance.

Strict warnings plus ASan/UBSan pass9346 focused checks, including returned
provider replacement, construction/evaluation reactivation, malformed profiles,
both mirror requests and30/60/120Hz. Windows validation of these latest changes
is pending. No additional hardware retry is justified until the changed source
or capture resolves the remaining selected-actuator dependency.


### Evaluated trajectory frame dependency after S20

The next source change follows5086ea48fd5118cfbaae6ba1046c55af90e5f81a.
Supported-build110dd80 queries definition+20 for MirrorRigFeature key06185284.
A positive result selects110f500 /11124c0 /114b2b0, which does not receive the
counted provider. The decoded skater rig contains that feature with mode0.
Constructor1147220 fixes its reflection axis to Z; compiler114e400 produces
paired and single-channel operations executed by1148610. Quaternion operation6
negates X/Y, and translation operation11 negates Z. Execution tests actual
pose activity, so provider exclusion alone does not prove a channel is omitted.
Actual runtime feature selection and activity in S20 remain unproven.

The decoded default trajectory quaternion is approximately(0,-0.707107,0,0.707107).
Reflecting it produces the opposite quarter-turn, a half-turn difference. This
is a concrete explanation to test for S20's external placement observation,
not an established cause or permission to change board heading. The generic
mirror kernel previously discussed cannot be assumed to be the selected path.

A bounded reader now resolves the trajectory's three native SRT indices from
its definition descriptor, checks exact channel names, the pose's own absolute
or signed field-relative layout, data bounds, value sizes and repeated snapshots.
The existing serialized pose probe records these channels and activity before
and after original submission, including supplying view/inheritance and refusal
stage. The original physics observation records its independent world motion
target with its own step/time. Inactive channel values, motion targets and
rigid-body transforms remain distinct; none grants physical support authority.
No additional hook, animation mutation or persistent commitment is introduced.

The selected route remains C. The next bounded reference must determine whether
trajectory activity/rotation changes at the composition boundary and whether
the following original physics target changes in the same native clock. If the
trajectory remains unchanged, abandon that explanation and inspect the clip's
entry/exit and auxiliary targets rather than retrying exclusions. If it changes,
identify its native activity/placement owner before changing the actuator.
The unchanged physical foot order remains a failed toggle in either case.

Offline validation:9428 stance/reader assertions and6802 actual probe lifecycle
assertions pass strict clang warnings plus ASan/UBSan. The portable probe boundary
uses host memory reads, not native execution. Windows validation and the bounded
native trajectory observation are pending. Production Switch remains unavailable.

### Authored-channel mapping interface while S21 is prepared

Windows validation of0ab9922a succeeded in run46845918245. Its frozen S21
candidate remains unchanged while Core prepares a naturally initialized Regular
source. The stopped-process preference helper passed106 offline checks, including
committed WAL recovery and exact DB/WAL/SHM restoration; it does not initialize
or prove gameplay stance. Core retains exclusive hardware control.

Route C now has an optional native authored-channel mapping operation. Supported
constructor10e47fe invokes120ac90 with the actual provider/definition, primary
resource, mapping, delta flag and OnlyActivateModifiedDofs policy. Mode1 selects
uncached120c360. That builder derives default-channel activity from the second
Boolean; it does not remove authored board motion. Constructor10e4803 transfers
the retained mapping into controller+70 and releases the previous reference.
Both clip evaluators consume that slot. Mapping type61b0870 uses counted release
through120aea0; uncached destruction is120a490. Entry bytes and dispatch slots
are authenticated against the retained supported executable.

The implementation requests authored-only activity for a newly constructed,
uniquely owned clip before any evaluation. It preserves the original resource,
definition, provider and delta policy; no shared asset or cached map is edited.
An uncached native result is validated before one compare/exchange transfers its
reference. Refusal releases only authenticated owned allocations. Unknown or
aliased results remain quarantined and disable sampler reuse; they are not
reported as retired. A failed attempt cannot evaluate or retry on that actor.

This is an actuator interface, not a physical toggle or a default runtime change.
No console request or production RT route selects it yet. The S21 trajectory
observation still determines whether default activity is relevant to the observed
placement change. Board-authored channels, support and persistent native stance
remain separate unresolved dependencies. The offline body-only reflection model
is not a native composition contract.

Focused strict-warning ASan/UBSan tests cover both clip runtime types, both delta
policies, unique ownership, changed source/mapping, invalid allocation bounds,
failed construction, failed transfer, quarantine, pre-evaluation-only use and
the actual sampler at30/60/120Hz. Windows compilation of this new interface and
native behavior remain pending; the passing0ab9922a CI does not validate it.

The existing OFF-only bounded clip diagnostic now accepts an optional fifth
Boolean, authored_channels_only. Its default is false, so the frozen S21 request
and candidate remain unchanged. This selects the implemented native mapping
policy; it adds no independent playback loop, persistent commit or input route.
BEGIN records the choice. The same owner, lifetime, original-step admission,
native interval, cancellation and restoration rules apply.

Strict-warning ASan/UBSan validation passes10025 stance/sampler assertions and
12994 assertions through the actual bounded diagnostic with its existing
portable memory/logging boundary. The latter exercises both policy values,
both mirror choices, all existing trajectory profiles and30/60/120Hz. It does
not execute a native mapping or prove support.

The conditional offline model now restricts native mode0 reflection to the
selected clip's authenticated authored channels. Its Reference, board quaternion
and truck transforms are not authored. With trajectory excluded and inactive
values represented by rig defaults, this policy reverses the foot transition
while preserving board basis. This supports testing the interface; it does not
establish what the actual original native job supplies for inactive channels.
The frozen S21 observation must still be analyzed before a new hardware request.


### Regular source admission and occupied native Boolean observations

Candidate6a866c46 passed Windows runtime and all57 targeted suites in
CI46862088200. It remains unaccepted natively and production RT is unavailable.

S21 attempt4 successfully launched the unchanged0ab9922a candidate but refused
before the trial push or clip request. Saved/native preferred stance was Regular;
the occupied local values were Mirrored=true, BoardBackwards=true,
RidingFakie=false and IsRidingSwitch=false. Named feet were left-leading along
fixed board reference8 by0.342533m. The stationary, non-atomic read does not
establish travel lead, physical support or a successful transition. Exact capture
SHA256:60faead255190807f9e5979a102890e10a524954289536f610e7c4c56e8c199b.
Core restored the prior source and profile exactly and preserved204 rollbacks.

The frozen selector's false/false and preferred-XOR-Mirrored assumptions were
incorrect for this observed initialization. Its private correction retains the
exact occupied tuple and model ownership, selects the raw clip by measured foot
geometry, and still requires moving travel and first-original-step corroboration.
Independent Core review reproduced176 checks; input timing, clip profile, DLL,
bounds and restoration remain unchanged. No general stance formula follows.

The runtime now has a read-only occupied Boolean operation beside the existing
native job property APIs. It returns the supplying view, refuses asset defaults,
and validates descriptor residency, key, occupied cell, value and complete parent
path under the current job. A new local shadow also invalidates an inherited
sample even if parent pointers remain unchanged. This supplies the provenance
needed by source admission and later local commitment verification; it publishes
no property and grants no physical or consumer authority. The existing value-only
reader retains its behavior. Exact Windows validation of this addition is pending.

The same bounded development transaction now records these occupied values
before and after its existing animation submission: preferred stance, Mirrored,
BoardBackwards, RidingFakie and IsRidingSwitch. Every row retains the exact job
and supplying view; absent and inherited observations remain explicit. This
resolves a selected-actuator dependency: external polls cannot establish which
native property state accompanied a particular composed pose. No added hook,
property write, input route or relaxed admission is introduced. The existing
S21 candidate and source-only trial remain frozen.

Focused strict-warning ASan/UBSan validation passes10244 stance/native-reader
assertions and25154 assertions through the actual bounded controller with its
existing portable native-memory/logging boundary. These tests include missing,
local and inherited property observations, Boolean false values and both clip
policies at30/60/120Hz; they do not execute a native clip or prove stance support.
Exact Windows compilation of these additions remains pending.

### Corrected compressed channel ranges

Source4385f655 passes all57 targeted Windows suites in CI46877687133. No new
runtime DLL was built or installed. S21 attempt5 closed before any setup input
or pose request because its compositor focus check refused; Core restored the
prior installation/profile exactly and preserved205 rollback snapshots.

Comparing the retained S20 controls against decoded authored channels exposed
a decoder defect. The retained private decoder predates the integrated vector
range correction. The integrated scalar decoder also treated the second
quantization value as an endpoint. Supported native scalar reader116C850 uses
bias plus normalized encoded value times range in both8-bit and16-bit paths.
The two-key inline case instead stores actual endpoints. Vector reader116D220
uses the same range semantics for compressed channels. The owning route is
clip10ECD40,10D5A70, interface118A200, job118B5E0, processor1170230 and116C3F0.

The production parser now decodes scalar ranges correctly. Its existing pure
decoder is shared with a focused offline test, without a second implementation
or game data fixture. All172 strict-warning ASan/UBSan checks pass across
compressed8/16-bit, raw and inline scalar/vector forms, both time formats,
nonzero minima, malformed/truncated data and duplicate keys. Exact Windows
validation of this correction is pending.

Corrected decoding of the two retained push-transition resources preserves
their earlier foot-order results. For selected clip2411, maximum sampled
foot-to-board coordinate correction is0.190243m, while right-minus-left
longitudinal separation changes by less than2e-16m. The corrected authored-only
mirror model still reverses the foot trajectory with fixed board basis; its
inactive inputs remain rig defaults, not an observed native job. Eight
full-weight S20 samples match the corrected paired controls on the following
native job within6.89e-8; the previous decoder differs by up to0.444444418.
This is decoding corroboration, not atomic support or stance commitment.

Prior absolute geometry and support-control curves are superseded by this
correction; original artifacts remain preserved. The source-matched left-leading
trial remains relevant, with unchanged input, clip and DLL, but its handoff is
held for independent reconciliation review. Production RT remains unavailable.

### Paired native commitment boundary

Source995de6af passes all58 targeted Windows suites in CI46880562808. Core
independently reproduced the corrected decoder with explicit contraction off.
The previous default-contraction output differs by at most4.8e-7 in a numeric
lane; selected clip2411 sampled foot-to-board coordinates differ by at most
6.7e-8m. A separately labeled native compressed-key normalization model retains
the same endpoint exchange. This establishes range semantics and reproducible
offline geometry, not bit-exact native quaternion/interpolation/physics behavior.
The original files remain preserved; no physical admission threshold changed.

The superseding S21 handoff retains the same reviewed worker, input and0ab9922a
DLL. Core owns its next exclusive session. This branch has no hardware access.

Route C now has a paired native Boolean publication interface under the existing
animation-job owner and resident-asset lease. Both exact local occupied source
values, distinct exported assets/cells, supported setter and descriptor identities
must pass before either setter runs. The second setter requires the first local
target still present and its own original source unchanged. Both local targets
are rechecked after publication. Every attempted write retains its own receipt.

This is explicitly not an atomic native setter. A partial or unverifiable attempt
quarantines that publisher, reports failure and cannot retry or copy old flags
back. Owner loss prevents further model reads/writes. A preflight refusal consumes
the original serial without acquiring ownership. No gameplay caller selects
target values or invokes the pair yet; physical crossing, support and the
persistent commitment boundary still determine production admission.

Focused strict-warning ASan/UBSan validation passes10393 stance/native-interface
checks, including all paired source polarities, repeated round trips, duplicate
serials, unsupported/inherited/aliased sources, partial setters, changed ownership
and clobbered readback. Exact Windows compilation of the paired adapter remains
pending. Synthetic publication receipts do not establish a working Switch.

### Source readiness and stable paired cells

Source ae5c3624 passes all 58 targeted Windows suites in CI 46883953025.
S21 attempt 6 ended before the positive pose request: push intent was released,
but the returning foot was still raised and crossed the selected source order.
Nine retained post-release samples remain unsuitable. This attempt provides no
animation-actuator result. Core restored the original installation/profile and
preserved all 206 rollback records.

The private worker now has a bounded source-preparation check awaiting review.
It retains the original input recipe, DLL, native command and source selection,
and additionally requires both measured ankles near the exact stationary source
in board coordinates over multiple fresh external observations. This is posture
preparation, not a native contact assertion or atomic admission. The original
physics source remains separately corroborated by the existing receipt.

Paired publication now also pins both occupied local cell addresses through both
setters. A replaced view page after the first setter prevents the second write
and quarantines the partial attempt. Focused strict-warning ASan/UBSan validation
passes 10396 checks, including this page replacement regression. Production RT
remains unavailable pending native physical crossing, support and persistent
commitment; none of these offline checks establishes gameplay acceptance.

### Native solver-drive ownership observation

The source-preparation handoff is frozen for Core review. Core retains the
exclusive hardware role and is completing its current integration checkpoint;
no further diagnostic slot is open.

Supported initialization FDA8F8 constructs a native controller at core+1210,
with the core backlink and world at controller+0/+8. Physics IK1012FC0 creates
five joints in controller slots D0/E0/F0/100/110 to its anchor at120. The driven
handles come from core858/7E8/7D8/828/818 respectively. These are native slot
identities, not independently authenticated anatomical names. The same function
also publishes composed pose output through FC0C10/FC14C0. Pose output and solver
ownership are distinct observations.

The production original-physics cache now optionally retains these solver
links. The reader checks supported byte contracts, the current core/world,
bounded capacities, joint/body generations, body allocations, exact endpoint
associations and native enabled bits. It repeats the complete snapshot and
rejects changed owners, handles, tables or enablement. Disabled joints remain
explicit valid observations. No native setter, joint allocation, pose write or
enable change is introduced.

All 338 focused reader checks pass with strict warnings and ASan/UBSan,
including all enabled masks, foreign/recycled/aliased handles, wrong endpoints,
reversed native endpoint order, owner loss and changing snapshots. The full
stance-input executable passes10734 checks. Extracted actual adapter methods and
the production fixture pass32 sanitizer checks with only platform boundaries
substituted. This also corrected the fixture's undersized rig allocation for
the already-existing optional motion-target read. Exact Windows validation is
pending; no runtime build or deployment is requested by these results.

These joints establish observed solver ownership/enablement only. They do not
prove foot-sole contact, force convergence, physical crossing, persistent stance
or downstream interpretation. The production actuator and support verdict
remain unavailable. The next informative native trajectory capture still uses
the unchanged0ab9922a DLL and prepared Regular source.

### Anatomical solver bindings and body readiness

Source dd7a510b passed all 58 targeted Windows suites (CI46891714410).
The retained FF6460 body synchronization path ties core+6E8+16*i to
rig body i at stride130 through FC2C00. The five driven slots therefore map
to hips23, left foot16, left toes15, right foot20 and right toes19.
FEF770 constructs this handle array before publishing core+6E4 ready.
The reader now requires that readiness before and after each ownership snapshot,
and authenticates the body mapping with five additional supported-image pins.
All18 pins were compared directly against the supported executable.

Strict-warning sanitizer checks pass10749 overall, including353 drive-reader
checks and32 extracted production-adapter checks. Readiness loss during a
snapshot is refused. This anatomical attribution does not prove contact,
force convergence or a working stance transition.

Core independently approved the frozen preparation handoff with90 preparation,
22 focus and24 boundary checks. Its exclusive native slot remains conditional
on the Core integration checkpoint. The prepared trial retains the unchanged
0ab9922a DLL; these reader changes do not change that diagnostic.

### Reject deferred native body retirement

Source06dda936 passed targeted Windows CI46895222566. Native release26B5B40
disables a body and queues its index through26AFB20 before generation/allocation
retirement. A still-valid generated handle therefore cannot alone establish a
current riding drive. The reader now checks the existing native world+188
retirement bitset for the anchor and every driven body in both snapshots.
It does not require active-body bits: a valid disabled drive remains observable.

All20 supported-image fingerprints match. Strict-warning ASan/UBSan passes10771
stance-input checks, including375 drive-reader checks, and32 extracted actual
adapter checks. Regressions cover each queued driven body, queued anchor,
missing queue data and retirement during readback.

Core has completed its integration checkpoint and is operating the reviewed
S21 session7 exclusively. The frozen diagnostic still uses0ab9922a. A private
read-only receipt analyzer reproduces the retained S20 result:11 advancing
composed jobs, unchanged travel/board direction, no physical leading-foot
crossing. It separately classifies S21 attempt6 as no native pose transaction.
Neither analyzer result infers support, persistent stance or input acceptance.

### Original physical commitment receipt

Source8fa8645f passed all58 targeted Windows suites in CI46896740051.
Session7 restored the original installation and exact preferences/score state,
preserving all206 historical rollback records plus record207. It retained79
external samples and12 unready posture observations, but no positive pose begin.
The terminal contact/basis row was not retained; nearby passing collector rows
cannot establish what failed. No animation-actuator result follows.

The bounded pre-request preparation loop now preserves hard-refused rows and
resets readiness on every unready contact/basis observation, including duplicate
timestamps. Its positive selectors, posture tolerance, native command, input
events and all time limits are unchanged. Core independently passes136 supplied
preparation checks,22 focus checks and64 additional rate/contact/order checks.
The frozen907e9db7 worker awaits Core's next exclusive hardware boundary.

The production transaction now requires a commitment receipt to retain the
exact original-physics source used at that boundary. The source must match the
receipt's physics step, follow admission, already show the target leading foot,
and preserve support, travel and board direction. A later polling frame with
the target feet cannot retroactively validate an early property publication.

Strict-warning ASan/UBSan validation passes11275 stance-input checks and32
extracted actual-adapter checks. Both preferred stances, both directions and
30/60/120Hz reject missing, backdated, unsupported, side-by-side or incoherent
commit sources. Existing asynchronous valid commitments and repeated toggles
still pass. This closes an evidence gap in the coordinator; the native actuator,
support authority and gameplay acceptance remain unavailable.


### Source-matched native trajectory and next mapping dependency

S21 attempt8 finally exercised the frozen0ab9922a trajectory from the intended
natural Regular source. Core retained268 external samples and72 preparation
observations, then restored exact7c2cd257 installation/profile/score identities,
preserved all207 predecessors and closed with208 rollback records. The original
physics receipt at step10951 independently corroborates left-leading feet
(+0.345061m along travel), rather than relying on the preparation polls.

Eleven native jobs constructed, advanced, composed and retired the tagless clip
over authored10..32. Job13 forwarded the unmodified original submission; the
full bounded window ended without cancellation, failure or dropped rows. This
establishes execution and restoration of this pose experiment, not stance exit.

The physical leading foot did not cross. Conservatively post-return original
steps retain left-minus-right travel lead+0.151860..+0.392610m. Physical board
and travel directions remain aligned with their sources; speed ratio stays
0.999950..1.000000. Separately, native world motion-target Z reverses in jobs4..11
(dot approximately-1). This target frame is neither the physical board axis,
nose/tail identity nor anatomical body facing. Its reversal cannot by itself
establish a board turn or stance. The capture leaves support, native commitment
and subsequent trick interpretation unverified.

Route C remains preferred. Route A has no authenticated forward bidirectional
action; the original recovery sequence in route B has not established the
required physical transition. The next concrete dependency is the native
mapping policy already implemented and Windows-validated in6a866c46. A private
S22 comparison retains this successful Regular preparation, unmirrored clip,
trajectory exclusion, source criteria, input recipe and deadlines, selecting
only authored_channels_only=true. It tests whether activating unauthored
defaults accounts for the changed target frame and failed physical crossing.
The cause remains a hypothesis until that native comparison; the earlier
conditional reflection model is not native evidence.

The S22 package passes136 preparation,22 focus and184 exact-policy/unchanged
function checks. Its retained DLL passed Windows runtime and test CI46862088200.
Core alone reviews, binds and schedules hardware. No persistent publication or
production RT availability is enabled. While waiting, the current1d15ed28
coordinator and exact commitment-source change passed58 Windows tests in
run46904394458, in addition to11275 focused sanitizer checks and32 actual-adapter
checks. The implementation still needs coherent physical crossing, an
authenticated support boundary, persistent stance commitment and native
downstream acceptance before the working toggle can be claimed.


### Independent original-physics publication

The route C integration must serialize native sampling/commit/release while
still receiving original physics observations. The production adapter now
protects its physical cache with a separate mutex. Coordinator operations take
that mutex only to copy, publish permission or clear the source, and release it
before cancellation/cleanup can wait for a native submission. The original
physics callback never takes the coordinator lock. Permission and image/reader
initialization remain synchronized under the physical lock; OFF clears the
cache before cleanup and refuses a later original callback while disabled.

The actual adapter test holds the coordinator lock while another thread invokes
the real observe_physics implementation. That callback must finish and publish
its original-step source; the former shared-lock implementation would deadlock.
Both ordinary grounded modes pass, alongside owner/cancellation/lease checks.
The OFF case now also attempts a fresh physical callback and confirms the cache
stays empty. Strict-warning ASan/UBSan passes34 actual-adapter checks. This is
transaction infrastructure; native support and actuator availability remain off.
The reviewed S22 package and6a866c46 hardware candidate are unchanged.


### S22 mapping result and evaluated foot-target boundary

Source8e991b04 passed all58 targeted Windows suites in run46916080687.
Core completed the single S22 comparison with frozen6a866c46, then restored
exact7c2cd257 installation/preferences/scores, preserved208 predecessors and
closed with209 rollback records. Capture2eb0d390 and closured315b1c2 were
independently hash-checked. A copied local receipt decoder still expected the
preceding sequence label; Core recovered the retained successful envelope
offline with unchanged length/hash/schema checks. No gameplay rerun occurred.

The intended natural Regular source is independently corroborated at original
physics step6111: left-minus-right lead+0.345193m along travel. Eleven native
jobs advanced/composed/retired over authored10..32; job13 forwarded original
submission. Authored-only mapping removes the earlier world motion-target
half-turn: its Z remains aligned with its source, travel and physical board.
Travel/speed and physical board direction remain coherent.

Physical leading-foot exchange still fails. The conservative original-step
range is-0.000506..+0.347248m, with no opposite lead reaching the existing0.05m
classification threshold. The tiny negative value is a side-by-side ambiguity,
not a completed stance. Hips Z turns relative to the stable target, but it is
not independently named anatomical facing. No persistent native property was
published. The273 external samples precede the positive native BEGIN; they
cannot fill the missing evaluated-target observations during execution.

Route C remains selected. An additional offline comparison of the retained
decoded clip confirms that both global and deck auxiliary ankle targets cross
in the authored reference, alongside the anatomical ankle chains. This uses rig
defaults and does not establish the native view's composed frame. The remaining
specific dependency is where that target trajectory diverges before reaching
the original rigid-body feet.

The SDK now reads the existing evaluated foot-effector packet320/330 and its
context8A0/8B0 import within original physics. It retains resolved joint indices,
packet identity and both native vectors separately from rigid ankles. Six
supported-image fingerprints authenticate initialization, export and import.
Exact packet/context agreement, repeated snapshots, finite/bounded values and
the current local owner are required. Missing or changing targets remain
explicitly unknown and do not erase independent physical observations.

The production cache retains this optional observation; the existing bounded
pose diagnostic logs it with the original physics sequence and timestamp.
No new hook, target write, pose trajectory or stance publication is introduced.
It answers whether the native evaluated target already fails to cross or
whether later foot-placement/solver ownership prevents physical exchange.
Strict-warning ASan/UBSan passes11317 focused stance checks, including42
target-reader checks. Windows validation and native correlation remain pending;
production RT and native support/commitment/consumer acceptance remain off.

The retained source's actual placement and board-root world quaternions further
narrow the route C dependency. Its board-root local orientation is approximately
minus90 degrees about Y, while the clip's inactive authored default is plus90.
At authored frame24, global auxiliary left-minus-right projects-0.378214m along
source travel. The deck auxiliary difference projects-0.378212m through its
authored parent basis but+0.378212m through the observed source board basis.
Converting that vector between the two parent frames restores agreement without
changing the observed board orientation. Whole-body mirroring changes the
already-correct body/global trajectory too, so it is not the selected correction.

This calculation uses the last external source sample11.2ms before BEGIN.
It does not execute blending, native target selection, IK or physics and cannot
establish the during-job cause by itself. The native board-orientation wrapper's
configured child fixups are the next selected actuator dependency. Its pose
kernel requires an active board rotation channel; authored-only mapping leaves
that channel inactive. Both native initialization and child conversion must be
established before invocation. No arbitrary board-heading write is authorized
by this coordinate-frame result. The six target-reader pins were independently
matched against supported executablefbce74d5. The actual production adapter
also passes36 strict-warning ASan/UBSan checks.

### Native parent-frame preparation

Observeraa4e14a2 passed the test-only Windows run46924396135:150 tests passed.
Core supplied the existing14386 configuration export offline, SHA62418dc3.
It authenticates configuration40416a72-2219-d273-4041-6a722219d273, the deck
root, five child fixups and the local board-backwards pose channel. No further
hardware session or export was opened.

The selected route now initializes an unpublished native wrapper descriptor
through1036630, retains the existing configuration through3DC5BD0 and creates
its real controller through103B3C0. Its child and tag collection stay empty.
Native10576D0 resolves the parent, child indices and pose activity descriptor.
The stock evaluator105BA40 is not called; its event-driven persistent Boolean
and parity are not used as a stance actuator. Native controller and descriptor
destructors balance ownership after the consuming original submission returns.
Unknown runtime ownership is quarantined. No loaded asset is edited.

The native conversion kernel requires an active parent rotation. A selective
mapping transaction now builds two uncached native mappings with identical
resource/provider/delta inputs, differing only in defaults policy. It retains
native default values, copies authored activity and admits only the missing
parent channel. Native487F4D0 authenticates the counted activity-byte array;
120D17A/120D244 authenticate the defaults-policy writes. Both allocations must
be unique and uncached, their counts must agree, and the requested parent must
be inactive in the authored result and active in the native default result.
No authored rotation is replaced. Partial failure discards the unpublished
mapping; aliases or unknown ownership disable reuse.

Strict-warning ASan/UBSan passes12088 focused checks, including687 selective
mapping and84 configuration-lifetime checks. These test the production
interfaces with native calls substituted; they do not execute the native
configuration initializer or physics. Pose-job composition and integration
into the bounded candidate remain in progress. Production RT stays unavailable.

### Scoped native parent conversion candidate

The sampler now owns a real native parent configuration beside the clip for one
physical submission. Native construction resolves its parent and child indices
from the existing configuration and source definition. The descriptor base chain
initializes only its own storage; its empty native name requires no allocation.
The non-deleting destructor releases its retained fields and leaves that private
storage with the sampler. Constructor/destructor chain pins are checked.

The native builder registers the clip input through11E2570, retains the resolved
configuration through11E6CC0, schedules104F650 through11E4590 and finalizes its
opaque pose job through11E28B0. The result uses the existing native job type.
The stock wrapper evaluator and its persistent Boolean event are not invoked.
Composition refuses a busy builder, repeated serial, changed view, changed
configuration or a missing/aliased result. A clip with selective parent activity
cannot blend until this conversion succeeds. Controller/configuration ownership
lasts through the original synchronous physical submission and retires afterward.

The existing bounded dev diagnostic exposes this profile only when trajectory
exclusion and authored-channel mapping are both requested. It records parent
initialization/conversion independently of animation advancement. Its sixth
argument opts in; existing profiles keep their earlier behavior. Production
RT remains unavailable, and no native persistent stance commitment is claimed.

Strict-warning ASan/UBSan passes12970 focused checks, including174 configuration/job
checks and792 actual-sampler
checks across30/60/120Hz, both mirror profiles, repeat jobs, duplicate polling,
source loss, unsupported configuration, failed conversion and retirement. The
actual diagnostic controller passes30374 checks with clock/memory/logging test
boundaries. Native execution, Windows ABI and physical acceptance remain separate.
The88515704 Windows targeted run46928144133 exposed a selective-mapping test
failure that passes on macOS. The test now reports its exact case; this must be
resolved before deployment. No additional hardware session has occurred.

The23965c7b Windows build compiles the SDK and actual probe tests. Its mapping
negative-control report localizes the valid-case refusal before either native
builder call. Capability selection now uses explicit requires operands outside
the capturing lambda; Windows validation will determine whether that resolves
the discrepancy. Review also closed an exact-builder gap: parent conversion
now requires the same builder and view that evaluated the clip. Direct actor
tests reject conversion after either identity changes and reject blending before
conversion or mirroring afterward. Focused ASan/UBSan passes12988 checks.

### Goofy frame-publication observation correction

Core identified a separate production observation defect: plugin skater_frame
required mirroring and preferred mirroring to sum to one. The authenticated
publication is M and (G ? M : !M), so equal Boolean values are valid for Goofy.
The plugin and native orientation reader now share Boolean-domain validation;
context/export corroboration remains mandatory. No stance value is written and
this observation fix does not establish a completed physical transition.
Focused strict-warning ASan/UBSan passes908 orientation/publication checks.
The compiled S23 candidate remains frozen at2a494ed8, without this later fix.
Its targeted Windows run46932683652 passes58/58. Full run46933024662 is pending;
its early crash-report fixture failed with a partial-copy error writing a
minidump, separately from the passing stance tests. No S23 hardware lease opened.


### S23 source observation and endpoint ownership

Exact source3309eb23 completed Windows validation and produced candidate
DLL6ea642dc. Both bounded S23 sessions ended before moving-pose invocation.
The first source snapshot was explicitly torn; the second timed out during
source qualification. Neither session supplies a parent-conversion result.
Core restored exact7c2cd257/DLL02a21a49 and closed hardware ownership with211
rollback records. The unchanged candidate remains frozen for the next trial.

Offline inspection found a source-observer defect: it subtracted an earlier
physical board origin from later animation feet. Five retained collector poses
show one cached physics step of origin skew, within35 micrometres of velocity
multiplied by cached delta. The corrected private runner measures feet against
the board origin in the same stable pose and keeps the original physical board
axes. It preserves the existing posture tolerance, deadline, input recipe and
native admission checks. Exact successful/unready admission snapshots were not
retained in session2, so the collector correlation is not proof of each rejected
admission row. The correction retains every source snapshot and passes201
observer controls. Core review and the next exclusive slot remain pending.

The native sampler now supports an explicit zero-delta endpoint sample while
leaving the original native submission clock intact. Native evaluation at10ECD40
still produces its pose job with unchanged authored time for this case; the
sampler requires exact before/start/after agreement and no advancement. It keeps
the same owner, asset, tagless, mapping, parent conversion, original-submission
and retirement checks. Unexpected movement refuses composition. This is neither
an actor completion event nor a persistent stance write.

The production coordinator accepts a held receipt only for an already advanced
scoped clip at the same phase. Initial holds, phase jumps, relabelled duplicate
jobs, unscoped holds and forged exit receipts are rejected. Commitment still
requires the exact original-physics witness of target feet; completion still
requires native exit and persistent support, stance and consumer observations.
The implementation enables a future actuator to retain its endpoint while
waiting for those observations. No runtime caller selects this mode yet, and
production RT remains unavailable pending the physical/native contracts.

Strict-warning ASan/UBSan passes9432 affected sampler/coordinator checks,
including both preferred stances, both directions,30/60/120Hz, held-receipt
duplication, OFF, owner changes and premature publication. Windows validation
and native execution of the held sampler remain pending.


The endpoint sampler also accepts an optional authored end tick. It bounds only
the clip evaluator delta, checks the actual returned phase and refuses native
overshoot before composition. The original physical job keeps its own delta.
A fractional last step followed by explicit holds reaches the same endpoint at
30/60/120Hz without initializing a controller beyond the last observed phase.
Both native evaluator variants use min(remaining, delta) for their controller
clock; no live timer or completion flag is written.

The changed sampler and coordinator pass11187 strict-warning ASan/UBSan checks,
including3186 through native parent-conversion boundaries. Sourceb140bd3c passed
all58 targeted Windows suites in run46956468610. The subsequent bounded-endpoint
addition still needs its own Windows validation; native hold/endpoint execution
and a working stance toggle remain unverified.


### Original physics board-contact evidence

Sourceb3be3000 passed all58 targeted Windows suites in run46957967619.
The precedingb140bd3c also passed the Windows runtime and preflight jobs.
Neither result establishes native execution of endpoint hold or stance acceptance.

The transaction now retains a qualified native board-surface contact from the
existing shared contact service alongside the original rigid-body observation.
Owner, native state before/after, worker identity and original physics delta must
match. The contact serial, source timestamp and observing input step remain
separate; neither a new physics frame nor duplicate input polling renews the
contact lease. OFF and owner replacement release the subscription. Native hook
startup runs outside the transaction and physics-publication locks.

This evidence does not set native_support or enable the actuator. Board-ground
contact, actual rigid foot placement and sustained native riding must be evaluated
together; solver enablement and animation reach are not foot-to-deck contact.
Static tracing ofFE6130 identified forward, foot and wide-foot raycast queries.
Its record70 flag derives from eligibility and movement, and record72 marks a
fallback raycast adjustment. Neither flag was promoted to physical support.

The full strict-warning ASan/UBSan stance-input suite passes18553 checks; the
focused physics/coordinator driver passes2641. Coverage includes source clocks,
owner replacement, duplicate polls, OFF, cross-worker refusal, malformed contacts
and30/60/120Hz observation. Exact
Windows adapter validation and the queued frozen3309 native experiment remain
pending; the production Switch operation is still unavailable.


Contact ownership also follows the existing input owner generation. Pointer reuse
across an owner epoch releases the subscription; a new token begins empty and
cannot replace the already published original physics snapshot. The actual
adapter regression covers retirement, reacquisition and the required successor
physics observation. This adds no new owner clock or input engine.


The first Windows targeted build ofa686b13f exposed an unqualified contact-service
namespace in the adapter test fixture. The fixture now names the SDK namespace
explicitly. The generation follow-up also rejects a missing native selection
owner; its focused strict-warning sanitizer run passes2644 checks. Windows
validation is being rerun for the corrected fixture and generation lifecycle.


### Board inversion cannot establish completion

The corrected contact/owner adapter at9a14c374 passes all58 targeted Windows
suites in run46963932267. Native support and actuator acceptance remain off.
Core independently reviewed the frozen coherent-origin S23 runner and reproduced
its170 admission and31 origin checks; hardware remains queued behind Core CI.

The physical transaction now retains the existing rigid board reference's up
axis as well as its longitudinal axis. A roll can leave longitudinal direction,
travel and the leading foot unchanged. An inverted reference now cancels before
completion, and an inverted original commitment witness cannot be repaired by a
later upright sample. This reuses the authenticated full matrix already read
on the original physics step; it adds no native write or new observation clock.
Focused strict-warning ASan/UBSan passes2762 physics/coordinator checks, including
both preferred stances, both toggle directions and30/60/120Hz inversion cases.
Exact Windows validation of this small follow-up remains pending.


### S23 physical exchange and endpoint commitment

Source008134f2 passed58 targeted Windows suites in run46966819942; the earlier
a686b13f production runtime built successfully. The fixture failure recorded
above was corrected and independently passed at9a14c374.

Core ran and closed S23 session3 on unchanged3309eb23, then verified exact
7c2cd257 restoration. The coherent-origin observer admitted the source and retained
all77 admission snapshots. Eleven native jobs advanced phase10 through32, with
native parent380 conversion and normal original-graph restoration at job13.
Original rigid-body observations showed opposite foot lead on nine later steps:
source left-minus-right travel projection was+0.346320m and reached-0.380550m.
Speed ratio remained0.99999970..1.00000056; travel and physical board-reference
alignment remained essentially1. These are physical ankle observations relative
to world travel, not animation appearance or an assumed nose/tail convention.
The feet returned to the source configuration after playback released.

All five observed properties were occupied in the exact local animation-job view:
Regular preference, Mirrored=true, BoardBackwards=true, RidingFakie=false and
IsRidingSwitch=false. They remained unchanged. Foot support and persistent stance
acceptance are still unverified. Foreign views remain explicitly classified;
this capture had none. Wire integrity is recorded separately from unverified
per-line diagnostic-drain coverage.

RouteC remains selected. The pinned decoded paired-limb mirror, excluding the
trajectory, reverses the fixed-reference foot-lead curve; mirroring the trajectory
too does not. This is a candidate reverse profile, not native reverse acceptance.
The missing interface behavior is now persistent commitment and native-graph
release after the demonstrated physical trajectory, rather than foot activation.

The next bounded transaction extends the existing callback, with no additional
playback service or input engine. A development-only endpoint experiment reaches
phase34 through native advancement, then evaluates that endpoint with zero clip
delta while preserving the original job clock. Both authored foot-on-board
channels have settled at that phase; those channels do not prove physical support.
After returning from that native endpoint, fresh original physics must show
opposite foot lead, coherent board longitudinal/up axes and travel, speed within
five percent of the source, and ankle heights within the source envelope plus
5cm. The observations must span50ms with a newer physics step. Repeated jobs do
not renew evidence or the fixed1500ms deadline.

Only the captured Regular natural source is admitted to this first persistent
experiment. The existing verified local native Boolean setters change Mirrored
and BoardBackwards together, preserving their XOR in the input publication.
This tests whether native mirroring and board-frame compensation retain the new
riding configuration after release. The pair is not atomic: partial attempts are
quarantined, never retried or described as a successful rollback. No input stance
bit, heading, velocity, physical pose or completion flag is written. Production
RT remains unavailable until the complete native transaction is accepted.

The actual callback passes68289 focused checks at30/60/120Hz with strict compiler
warnings, AddressSanitizer and UndefinedBehaviorSanitizer. Native sampler and
setter results are fixture boundaries, so these tests establish control flow,
not game execution. Coverage includes premature/duplicate physical evidence,
wrong foot order, board direction/inversion, speed/height divergence, foreign or
changed views, owner/level/AIR/OFF cancellation, hold advancement errors, refusal
and partial-publication quarantine. Exact Windows validation is pending.

### Endpoint cancellation after native return

The endpoint candidate initially qualified its physical witness and native source
properties at job entry. The native submission can wait for original physics and
evaluate graph providers; a subsequent invalid observation could therefore pass
the old setter gate. A production-callback regression reproduced this: AIR during
the held submission still attempted the pair. The corrected gate rechecks the
occupied local source properties, Arcade exclusion and the newest original physics
after submission. Both the retained commitment witness and returned observation
must have the target physical configuration. A newer coherent observation remains
eligible; a changed owner, invalid pose, AIR, changed source property, reversed foot
configuration or Arcade activation cannot publish the pair. This correction does
not change the authored trajectory, source recipe, deadline or native interface.
The earlier DLL is retained as evidence and withdrawn from the next hardware trial.

### OFF ordering at the native pair

A separate production-lifecycle regression injects OFF immediately after the
first setter inside the real paired-publication algorithm. Revoking callback
interest at that point interrupted the pair despite unchanged native ownership.
The callback now retains its job interest only while the already-started pair
finishes under its transaction lock. A second OFF/deadline check prevents starting
a pair after revocation; OFF waits for this lock before returning. Native owner,
view and level checks remain independent, and actual owner loss after the first
setter still stops the second and quarantines the publisher. This does not make
the native setters atomic or authorize recovery writes.

Core requires the OFF correction in the next native diagnostic. The a6d55416
artifact remains historical; corrected964ba11b is the frozen S24 endpoint
candidate. Full CI46984580393 passes58 targeted suites,150 Windows preflight
tests and138 full Windows integration tests. The exact DLL and all775 gameplay
inputs match its provenance and source manifest. Core received the bounded
protocol for exclusive execution; no native commitment or S24 acceptance is
claimed.

### Physical persistence uses the original source clock

A focused production-coordinator regression reproduces premature completion
when two delayed consumer polls span50ms but the original physical observations
span less. Completion now measures its50ms persistence interval from the
original physical timestamps. It retains the native exit receipt, exact source
steps and existing freshness limits; duplicate polls cannot add physical time.
Both preferred stances, both directions and30/60/120Hz cover delayed polling,
49ms refusal and50ms completion. The focused coordinator passes2630 checks
with strict warnings, AddressSanitizer and UndefinedBehaviorSanitizer.

This correction affects the production coordinator, whose native operations
remain unavailable. S24's frozen endpoint probe already uses original physics
timestamps and does not execute this coordinator; its diagnostic source stays
964ba11b. No extra DLL build or hardware trial is required for this correction
before S24. Production integration must include it.


### S24 release failure and retained board-frame candidate

The original S24 endpoint sequence advanced positively, exchanged physical foot
lead, and published both local native properties. Both setter receipts completed
at job16. On job17 the native motion target reversed relative to world travel and
RidingFakie became true. The physical board-body8 axis and world velocity remained
coherent during the bounded native window. Foot lead briefly returned at the next
physics step, then became opposite again. A later external sample showed Mirrored
restored and a live recovery weight. Its slower, reversed velocity is not causally
attributed by these observations. This is a failed persistence result, not Switch
acceptance. Core closed the session and restored the exact prior installation;
all214 rollback sets remain preserved.

Static tracing explains an additional coordinate dependency. Ground updates mark
the rig placement frame for rebuilding on every step. The placement compensation
uses the evaluated, calibrated board-root pose, then composes the motion component
frame. The fixed physical board reference is a separate publication. S24's
external evaluated board-root and placement rotations changed by approximately a
half-turn while its physical board reference stayed fixed. These external snapshots
are not atomic original-job evidence. The exact calibrated root-map entry remains
unverified; no new call or write to this path is authorized by the trace.

RouteC remains the selected physical trajectory. The next bounded candidate
changes only Mirrored at the demonstrated endpoint and retains BoardBackwards as
an authenticated local invariant. Preserving their XOR was not sufficient evidence
for changing the board-frame property. The revised recipe tests that dependency;
it does not assert that a mirroring setter alone establishes physical stance.
No fakie provider, timer, pose, heading, velocity or derived input bit is written.
The authored clip, parent conversion, original physics gate and deadline stay the
same. Original-graph release must still retain the physical target, native state,
support and downstream behavior before production integration is enabled.

The shared native transaction now distinguishes a retained invariant from an
actual setter receipt. It verifies both postconditions and quarantines any partial
attempt without compensating writes. Both unchanged targets are refused. Focused
coverage exercises both invariant positions and polarities, repeated transitions,
duplicate serials, changed cells, missing occupancy and owner loss. The actual
bounded callback retains its OFF and original-submission cancellation checks.
The focused transaction passes354 checks and the callback passes91730 checks with
strict warnings, AddressSanitizer and UndefinedBehaviorSanitizer. These fixtures
do not establish native gameplay. A rebuilt Windows candidate and a coordinated
native persistence result remain required.


### Production travel and board coherence

A separate coordinator regression reproduced acceptance of severe slowdown,
acceleration or sideways travel because the previous check required only a
positive direction dot product. Fixed board axes likewise admitted a large turn
or roll short of inversion. The production coordinator now applies the existing
endpoint gate's bounded acceptance limits: speed within five percent of the
source and direction cosine greater than0.99. These are conservative transition
limits, not recovered native provider semantics. They only cancel an incoherent
transaction; they never adjust velocity or orientation. The checks apply to both
the original commitment witness and fresh post-transition observations.

Both preferred stances, both directions and30/60/120Hz cover the failures and an
allowed small variation. A coherent later poll cannot repair an incoherent
commitment witness. The production coordinator passes3381 strict sanitizer
checks. S25 remains frozen atcc1aa6d7: its endpoint gate already has these limits
and does not execute the production coordinator. Native acceptance remains open.


### Trajectory observer follows the retained native set

S24 retained unknown trajectory observations at the channel-read stage. The
reader incorrectly expected scale, rotation and translation. The earlier local
native definition audit identifies the actual set as AITrajectory.t,
AITrajectory.q and AITrajectory.LandingY. The corrected reader follows that order,
retains component counts, and reads LandingY as a scalar without consuming the
next channel. Names, occupied activity, layout identity and widths remain checked;
unsupported widths still return unknown. No mask, pose or native property changes.

The reader passes84 sanitizer checks and the callback retains91730 passing
checks. Corrected live values remain unverified. S25 stays frozen atcc1aa6d7 and
retains its unavailable channel observations explicitly; original physical and
motion-target observations still answer its selected persistence question.


### Original-step board-contact evidence

The bounded endpoint callback now borrows the existing shared native board-contact
service through its own reader token. The original physics callback joins a
qualified contact to its physical step while retaining the contact producer's
separate serial, timestamp, thread and timestep. It uses the same qualification
as the production physics cache without constructing an input frame while Arcade
is OFF. Unknown, foreign, stale and retired-reader observations remain unavailable.
The diagnostic logs the representative native wheel contact and eligible surface
count alongside the physical feet and motion frame; it does not infer foot-to-deck
contact, grant support authority or alter admission from these observations.

Reader preparation holds neither the transaction nor physics-publication lock
while installing the shared observer. Each bounded endpoint interval owns a
separate subscription. OFF, deadline and level departure release it, including
when no later animation job arrives. Late reads from a retired subscription
cannot attach to a new physical step. The actual callback and shared qualification
pass336 and91756 checks respectively with strict warnings and sanitizers.
Compile-time log formatting also passes. Native contact association remains to
be verified on the next changed candidate.

S25 remains frozen atcc1aa6d7. Full Windows run46997305368 passed58 targeted,
150 preflight and138 integration tests; the exact DLL and775 gameplay fingerprint
inputs match its source and provenance. Core received its qualified bounded
handoff. This later read-only contact connection is not in that artifact and does
not change S25's selected persistence question. Production Switch remains off.


### S25 release result and graph handoff interface

S25 ran the frozen cc1aa6d7 candidate in one exclusive session handed over by
Core. The exact wire payload and retained JSON agree; 1,490 log rows and 271
external samples returned without observer errors. Job16 published Mirrored
true to false through the native setter while retaining BoardBackwards true.
Twelve positively advancing jobs and three held jobs preceded publication.
Original graph submission resumed and all owned clip controllers retired.

The physical result failed. After release, left-foot lead returned to the source
configuration, approximately +0.345m along world travel by the last original
physics observation. Attributed native motion targets, physical board axes and
travel remained aligned; speed remained within the endpoint bound. Two earlier
waiting-job motion rows have excessive source age and remain explicitly
unattributed. These observations explain why the former two-property transaction
reversed its motion frame, but retaining that frame does not preserve the
required physical stance. Mirrored and relative intent remained changed through
the native tail. A later external OFF sample showed Mirrored restored; its
producer and timing are not yet attributed. No physical or downstream acceptance
is granted.

The exact Core predecessor DLL, launcher settings, install receipt and raw
profile main/WAL/SHM were restored. All218 rollback sets were verified, both
processes stopped and the lease revoked before Core resumed hardware.

RouteC remains selected, with an explicit native graph handoff now required.
Static supported-build inspection identifies a separate graph mirroring operation:
StateFlow interface+58 slot10 calls12A37F0, updates graph+A3 and forwards the target
to active node+78. Node method12A3890 updates node+AE and, unless node+B0 suppresses
propagation, forwards through the active controller's77C7888E interface and its
optional native pipeline. This is an existing native operation distinct from
writing Bool.Anim.Mirrored. Its live physical effect is still unverified.

The new general SDK interface authenticates both methods and interface tables,
borrows the exact graph/active-child/evaluation-view identity, requires matching
source mirroring, and invokes the native graph operation at most once per serial.
The initially supported graph shape has no MirroredSignal or OutputCurrentMirrored
asset binding. Changed children, suppression, cancellation and unsupported shapes
refuse before invocation. An incomplete attempted operation stays quarantined;
no compensating call or completion flag is synthesized. Readback confirms only
graph/node state. It cannot grant physical support, persistent stance or native
trick acceptance. Focused strict sanitizer coverage passes103 checks.

Runtime connection must borrow the graph during its original evaluation, preserve
the current model's ownership and cancellation, and hand the measured physical
endpoint to that operation. The graph itself must be independently identified;
an arbitrary actor or a foreign view cannot substitute. The separate original-step
board-contact observation and corrected trajectory reader remain pending live
verification. Ground RT continues to refuse while these operations are unqualified.


### S26 original graph handoff candidate

The measured endpoint now queues a handoff to the next original evaluation of
the independently identified on-board StateFlow graph. The shared SDK graph hook
replaces the feature-owned hook without discarding the producer observer's parent
scope or foreign views. Its mutation callback borrows the authenticated model job,
local view and resident lifetime; the lease ends before original graph evaluation
can submit its pose. Recursion, copied graph tickets and foreign views cannot
obtain graph mutation authority.

The bounded experiment observes the graph's actual source mirroring before any
clip advances. At the held physical endpoint it requires the same graph identity,
source mirror, original physical observations and property view. The native graph
setter propagates to its active node; only verified propagation proceeds to the
occupied Mirrored/retained BoardBackwards publication. Child publication may
already have supplied the target Mirrored value, so the Boolean transaction reads
that actual occupied source. It never infers graph mirroring from that property.
Changed local graphs cancel; incomplete attempted graph/property transactions
remain quarantined. No cached controller is dereferenced outside its own callback.

This changed candidate answers whether native graph propagation preserves the
measured exchanged riding configuration after original pose submission resumes
without reversing board or travel. S25 cannot answer it because it invoked only
the Boolean setter. RouteC remains preferred. There is still no production RT
acceptance, bidirectional acceptance or demonstrated physical support from this
new operation. Windows compilation and one exact-candidate native observation
are required before selecting the next gameplay implementation step.

Offline validation of the connected candidate passes127,260 actual controller
checks, including30/60/120Hz, both observed graph mirror polarities, duplicate
callbacks, missing/changed source graphs, foreign views, owner/level changes,
zero/nonfinite graph time, stale physical support, cancellation and partial
graph/property propagation. The actual SDK worker adapter passes617 checks;
its native call boundaries remain unexecuted in these fixtures. Strict warnings,
address/undefined sanitizers and compile-time log-format checks pass. These
results do not qualify the native actuator or the resulting riding stance.

The first Windows run47012484337 caught two shadowed fixture names in the
previously unbuilt contact observer and an include-order collision with a Windows
macro after sharing the graph hook. Fixture names are now distinct. The passive
graph observer declaration has a small general SDK header, so it does not import
unrelated clip implementation headers into the producer observer. These are
compile fixes; the selected graph transaction and frozen native contract are unchanged.

### Graph-owned target publication

Pre-handoff review reproduced a missing path before S26 hardware use. If the
native graph operation itself supplies target Mirrored, the following two
properties are already at their targets. The setter-only pair API intentionally
refuses two unchanged values; calling it would quarantine an otherwise verified
graph handoff. The new composed regression fails on that caller.

The general pair service now exposes explicit read-only retention with the same
occupied-cell, descriptor, view, owner and serial checks. It refuses any requested
change and produces no attempted or published setter receipt. The endpoint
callback selects this operation only after verified graph propagation and an
actual target readback. Changed, inherited or unavailable values still fail the
transaction. This does not infer physical success from a native property.

Strict-warning sanitizer checks pass472 pair,641 actual worker and139005 actual
controller checks, including graph-owned publication, OFF, owner loss and changed
or inherited targets. The original setter path retains its unchanged-pair refusal.
Windows validation of this correction remains required; b6917e8a is not a
qualified S26 hardware candidate. Production RT remains unavailable.

### S26 native result: graph state does not retain the riding pose

Source5ae1beff4668f51679175a2c5cd6b9dc98f76080 passed Windows run47016877644:
58 targeted,150 preflight and138 integration checks, with successful Linux,
macOS and policy jobs. The tested DLL hash was
bbd44c3979d9a2601945ee6cc6f2ae4c5806bd0d2d4aeef4c9e5bfcd7e148e5f.
One bounded native window completed; no retry was taken.

The local on-board graph's observed source mirror was0, independently of the
occupied Mirrored property being true. After12 advancing and3 held clip jobs,
job17 propagated graph/node mirror0 to1 with the original child identity and
no pipeline. The occupied Boolean transaction changed Mirrored true to false
and retained BoardBackwards true. No graph-owned target-retention fallback was
needed. The graph and relative riding intent remained changed after original
pose submission resumed.

Physical persistence failed. The first fresh original-step sample after the
bounded original return had left-minus-right foot separation+0.3692m along
world travel; the final observed sample was+0.3458m. Those have the original
leading foot, not the exchanged endpoint. Board-axis/travel alignment and speed
did not show a reversal in this window. This does not grant complete motion,
support, downstream trick, preferred-stance or bidirectional acceptance.
Two waiting motion rows remain explicitly unattributed because their source
age exceeded admission. Property changes do not substitute for physical stance.

The exact Core predecessor7c2cd2576b468baa6110f87058108fcf71fe6a6a,
DLL02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6,
launcher settings, install receipt and raw profile main/WAL/SHM were restored.
All221 rollback sets were verified; game and launcher stopped and the lease
revoked. Core independently verified closure receipt
bcb01608b1a05b3ac03c5d268e5c1281f0c8a39d4c3a11c3eaf9a6ebbc44cf53
before reclaiming the hardware.

RouteC remains preferred. The missing interface is persistent ownership of
the exchanged physical animation configuration when ordinary pose evaluation
resumes; repeating the graph setter or Boolean publication cannot resolve it.

Supported-build tracing distinguishes node+AE desired mirroring from node+AF
construction/evaluation mirroring. Initializer12A3BF0 establishes both. Evaluator
12A5170 scopes AF into the native construction-feature view. Setter12A3890
changes AE and forwards through a child interface when supplied, without
updating AF. This is a coordinate-basis distinction, not evidence that writing
AF would be a complete or safe actuator.

The node's initializer can create native mirror wrapper1272090, which retains
its child through native reference ownership. Its evaluator1278AD0 evaluates
that child and schedules native mirror pose operation110DD80. Its primary query
forwards unsupported interfaces to the child. Whether the live S26 child provides
the dynamic mirror interface is unknown; a wrapper type alone cannot establish
that contract. Lifecycle, physical board-frame behavior and propagation through
future native actions must be closed before attaching this operation.

Graph bindings now retain evaluation mirroring and child runtime-table identity
across admission and publication. Changes refuse or quarantine the operation;
no new native write or call is introduced. Existing graph evidence includes both
values, with unavailable observations explicit. Strict sanitizer tests pass125
graph checks and139005 actual bounded-controller checks. The latter uses private
macOS OS boundaries and aborting native-call declarations; it verifies controller
logic and log formats, not execution of native methods or a Windows DLL build.
Production ground RT remains unavailable.

### S27 implementation: compose the live original native pose

Route C now has a general native job operation that reflects each current original
pose, applies the existing native board-parent frame conversion, and blends with
the same original job using zero trajectory weight. The authored crossing remains
the transition into this configuration. This is neither frozen endpoint replay
nor replacement of a graph child. The physical result remains unverified.

The operation explicitly selects generic mirror constructor110DC70, with the
current definition's map, flags, types and rig dimensions. Its ABI is independently
matched to the native fallback caller110DD80. The compiled feature path is not
selected because its pairing has not been independently correlated. Supported
build fingerprints cover the constructor, kernels and definition accessors.

A full counted provider is retained through original submission. Provider channel
exclusion cannot remove activity already present in an original evaluated pose.
Native masked blending also copies a solely active transformed channel despite
zero weight. Therefore both branches derive from the same original job, protected
trajectory mappings must self-pair, and parent conversion must be disjoint from
those channels. These conditions preserve their activity relationship before the
zero-weight blend. Source, definition, configuration and protected descriptors
are rechecked. The native objects retire only after original submission returns;
unverifiable ownership remains quarantined.

The existing worker authenticates the exact borrowed local job and resident asset
lease. A development-only opt-in adds at most12 native ticks of this composition
after the previously verified physical endpoint and graph/property boundary,
within the unchanged1500ms experiment limit. It requires fresh exchanged feet,
coherent board/travel geometry and occupied target properties. Any refusal ends
composition and forwards the original. The ordinary diagnostic remains unchanged
without the opt-in. No production RT operation has been enabled.

Strict-warning ASan/UBSan checks pass206 focused composition assertions,
653 actual worker assertions and142665 actual probe assertions. The probe covers
30/60/120Hz, original-submission ownership, changed owner/view/residency, OFF,
stale or invalid physical observations, changed native properties, operation
failure and bounded restoration. macOS boundaries stub native calls; Windows
validation and native execution remain required.

The next bounded trial asks whether live original native pose composition retains
the exchanged foot lead relative to world travel while preserving board axis,
nose/tail identity, body support and momentum. Logs distinguish authored jobs,
live-original jobs and unmodified restoration. Changed mirroring or input labels
alone cannot pass. Both preferred stances, reverse direction, repeated toggles,
downstream actions and clean production OFF are still acceptance blockers.

### S27 native result: live physical configuration survives while composed

Source b43b3c1ac1cc4ffd3300245c54b20f176bda3241, development Windows run
47030445712, DLL SHA256
5ac0caee6c050f3cd37a064b631062b5c19692ef5efacef5fc7cc8dc5eaffeac.
The targeted58 and preflight150 Windows suites and runtime build passed.
One exclusive1500ms reference was run after the Core handoff; there was no retry.

The live-original reflection, existing parent conversion and trajectory-preserving
blend all executed successfully on jobs17–22, spanning12 native ticks. Every
operation retained current ownership and retired its private native references.
The capture contains1570 log rows and273 external samples, with no reported
native-window, observer or transport error. Foreign views remain in the record.

Four settled original-physics observations during live composition retain
left-minus-right foot lead between -0.349m and -0.344m along world travel.
Ankle heights remain near the source riding range; board reference/up and travel
alignment exceed0.999999, and speed ratios range0.999999–1.000044.
Independent native board-surface contact correlation passes with no unattributed
rows. These measurements establish a changed physical riding configuration in
this interval; they do not independently establish foot contact force or all
downstream behavior.

The original graph resumes without composition at job23. By job25 physical foot
lead is +0.365m, returning toward +0.346m. Thus graph/property commitment alone
still does not retain the pose. The graph's desired mirror remains1 while its
child evaluation basis remains0; the child's runtime table is image+618CA18.
The actual occupied Mirrored publication and input producer change, but neither
substitutes for physical evidence. The later OFF sample returns to the original
publication; no clean production OFF contract is inferred.

Route C is preferred: retain the live native pose operation for the owned riding
configuration, with explicit graph/evaluation basis and lifetime checks. A reverse
shuffle must blend from that reflected source pose, rather than reverting to the
untouched original during its entrance blend. Implementation can now close this
composition and ownership path without another stock-recovery experiment.
Source/target profiles, persistent ownership, reverse/preferred directions,
repeated RT, downstream actions and production OFF still need implementation and
native acceptance. Production ground RT remains unavailable.

The exact Core installation, raw profile main/WAL/SHM, plugin metadata and score
pack were restored. All222 predecessor rollback sets and the new set survive;
game and launcher are stopped. Private session S27-session1-b43b3c1a closure
SHA256 e30620622d2e262e18fe26b0a339cadf9489db466c60ded7b2bb36923291c19f
pins the raw receipt, analysis and restoration evidence. Hardware authority was
revoked and returned to Core.

### S28 implementation: retain the native pose and compose its return

S27 selects route C: use the existing authored crossing interval, authenticated
native pose composition and actual graph/property publication. The stock recovery
sequence remains unsuitable evidence for a forward toggle.

The generic pose session now retains exact owner, level, view, graph, node and
child identities across original jobs. Only original physics renews its100ms
lease. Desired graph mirroring remains distinct from the child's observed
evaluation basis; same-child native takeover removes the extra reflection.
A changed child or expired lease refuses. No native object reference survives
a job. Withdrawing this owner is not a claimed physical restoration.

The return clip entrance blends from the owned reflected original. Both native
operations share one original submission and keep separate composition and
retirement receipts. A refused source cannot execute the clip; a refused clip
retains the source pose for that submission without claiming clip success.

Source/target profiles require agreement between physical foot lead in world
travel and the occupied local preferred/relative stance properties. Mirroring
and board-backward values are recorded separately; the latter remains unchanged.
IsRidingSwitch is observed, never written. The authored return polarity is a
candidate until native validation, including both preferred profiles.

The existing bounded dev controller can run one forward-and-back window with
arcadestancecommit true true: maximum3000ms, authored ticks10–34 per direction,
50ms of fresh endpoint physics before each commit, and30 native ticks of
retained original pose at each destination. Each direction has its own serial.
The exact source graph/child must still own the return before publication.
The controller retains foreign graph/view observations and distinct reflected
source receipts; log draining uses heap storage for the longer bounded window.

Focused strict Clang ASan/UBSan checks pass:23,071 stance checks and308,820
actual-controller checks, including both preferred/relative profiles,
30/60/120Hz, duplicate jobs, stale physics, replaced graph children, refused
composition, owner loss and mode changes. The unchanged actual worker adapter
previously passed665 checks. Fixtures establish control flow, not native motion.

Remaining acceptance: native return trajectory and full handback, persistent
production coordinator integration, physical support and native interpretation
through pushing/steering/tricks, repeated RT toggles and OFF restoration.
Production RT remains unavailable. Core's AC12 closure is the hardware predecessor;
all224 existing rollback sets must be retained. No hardware authority transfers
from this offline implementation.

The handback receipt also records the actual original submission result,
current-owner readback and retired scope when native evaluation owns the returned
basis. An empty reflection receipt cannot stand in for that original path.
The actual-controller regression now passes309,672 sanitizer checks; both
reflected and original routes expose distinct real return receipts.

### Observed child mirroring contract and conservative lease correction

S27's actual child table618CA18 is the mirrorable wrapper constructed at10E5300.
Its query10E8B40 returns its+58 interface for77C7888E. That interface's slot10
is E77780: it stores the requested value at wrapper+70 and forwards through the
child+68 interface. The wrapper evaluator10EE290 instead scopes wrapper+71 and
uses+72 to select its native mirror pose operation. These construction values
are distinct from both requested mirror values and the parent node's AF byte.

This closes why changing the graph does not by itself establish physical
takeover. No wrapper memory write is added. The generic pose lease now refuses
a changed node evaluation convention even with the same child: that change
cannot prove the wrapper's separate pose convention. The first bounded return
admission also requires the observed graph and node construction values to
agree; an explicit verified reverse transaction remains the handback route.

The correction passes23,073 stance and309,672 actual-controller sanitizer
checks. It is an offline descendant of the exact c6068d5f Windows candidate.
The S28 native protocol requires the same graph/child and unchanged evaluation
basis throughout, so it can characterize that candidate's existing return path
without claiming the later refusal correction was compiled into its DLL.
The next production candidate must include and Windows-validate the correction.

The c6068d5f candidate is withheld: targeted Windows CI47041093257 failed while
compiling tests. A local variable named interface in the parent-configuration
header collided with the Windows macro exposed by the test include order.
It is now factory_type. The new round-trip test also stops shadowing an earlier
local submission variable. Neither correction changes the native ABI.

The focused suites compile with the Windows macro deliberately present and
shadow warnings promoted to errors;23,073 stance and309,692 actual-controller
sanitizer checks pass, including the initial mismatched-basis negative control.
The corrected Windows candidate includes the conservative child-basis correction
above. No failed candidate has been installed and no hardware lease is active.

### Original physics owner continuity for persistent stance

The production source now preserves a separate original owner/clock receipt
when native actions make a grounded pose unavailable. It uses the existing
input journal's exact owner generation, step and timestamp; no polling clock
or new input engine is introduced. Ground pose, publication and contact remain
unavailable in those states. Owner changes, unreadable sources, contradictory
duplicate observations, time reversal and OFF withdraw the prior evidence.
A later original landing callback can add separately measured ground evidence.

The affected sanitized stance suite passes23,742 checks, including30/60/120Hz
native-action continuity, duplicate polls, expiry, replacement owners and
ground re-entry. This is production infrastructure, not proof of reflection
compatibility with a native action or a grant of support/consumer authority.
The frozen S28 candidate remains4e3f0933 in CI47043006783; this follow-up is
not part of that DLL and does not trigger another full build.

The observed wrapper's remaining slots48/50 only forward to the child. Slot60
registers a callback10E9620 that reports70/71/72; it does not commit them.
The interface slot18 reaches the deleting destructor10E6A00, not a stance
setter. These paths therefore do not supply an authenticated physical handback.
No new wrapper writes or hooks were added.

The actual production adapter also passes254 ASan/UBSan checks with only OS,
logging and unused profile-declaration boundaries. It retains the exact
airborne owner step while its ground frame remains unavailable, accepts new
landing evidence and withdraws both receipts on OFF. The existing test's mixed
auto declaration was separated for different pointer/integer widths.

### Completed RT ownership remains reachable for restoration

The production coordinator now retains the exact restoration plan after its
successful owned-pose handoff. A refused subsequent RT request cannot overwrite
that plan. Explicit mode/controller/menu withdrawal reaches the retained owner
exactly once and waits for the port's real restoration/release receipt; another
retained-pose receipt cannot masquerade as OFF cleanup.

The final input route separately cancels only pending RT for competing native
actions. It preserves the completed stance's original physics observation and
contact subscription. Mode/controller withdrawal still closes both. The same
journal and contextual trigger priorities remain in use; no replacement input
engine or native state write is introduced.

Strict sanitized verification passes24,666 stance checks,256 actual adapter
checks,1,366 exact controller-publication checks,701,484 Manual lifecycle checks
and711,617 Manual reservation composition checks. Generated compositions use
the repository's existing source extraction boundaries and generators.
These are lifecycle results, not native restoration or gameplay acceptance.
The production native actuator remains unavailable until its missing native
execution/support/interpretation contracts are connected and verified.

### Unmodified native handback authenticates its own return

Candidate4e3f0933 passed Windows CI47043006783 (58 targeted tests,150
preflight tests and the development runtime), but remains withheld from
hardware. Offline review found that the real submission adapter only reported
a current source after composing a replacement pose. That incorrectly made
the intended unmodified-original handback unavailable.

The adapter now independently authenticates the unchanged original destination,
source identity, full submission profile and actual native return. The owning
continuation still requires its original job/owner/lease to remain current.
Composition remains a separate receipt and is required on the reflection route.
No successful composition, restoration or stance commitment is synthesized.

The regression drives the real continuation and submission algorithm through
the mirror session's original route across all three native callers. It checks
owner loss before/after return, provider/profile replacement, changed batch
timing, invalid original job and an unexpected native return. All six original
arguments and exactly-once native submission are preserved. Existing transform
tests now distinguish declined composition from unchanged original ownership.

Strict C++20 sanitizer checks pass24,786 stance checks,309,692 actual diagnostic
controller checks and665 actual worker checks. The next consolidated Windows
candidate includes this fix and the original owner-clock/retained restoration
changes. No hardware session or native acceptance has occurred for these changes.

### Production physical endpoint retains the measured board-relative height

The production observation now carries the authenticated fixed board-reference
center with its up axis. At commitment and during resulting-stance persistence,
the coordinator compares both rigid ankle heights to the admitted source range
with the existing diagnostic's0.05m tolerance. A current pose cannot repair a
bad commitment-boundary pose. Common board/foot translation remains valid;
world Y and a guessed foot-contact plane are not used.

Focused sanitizer checks pass25,246 stance checks and256 actual production
adapter checks, including both preferred stances and directions at30/60/120Hz.
The actual adapter test supplies a nonzero board center. This additional geometry
check does not create native support or consumer evidence and does not enable RT.
It is an offline production follow-up; frozen native candidate09c1b12e and its
S28 protocol remain unchanged while Windows qualification runs.

### S28 physical hold and polarity-specific return parent

Frozen candidate09c1b12e passed Windows CI47047401460:58 targeted checks,
150 preflight checks and the development runtime. Its DLL SHA256 was
6d24083fd1c2f7bc58c5cbb948a8b60ea7213dfb1f46e4c898964c4591f6eb8c.
The coordinated S28 trial used one bounded Regular round trip with30 native
ticks per destination. It proved only the first transition: the owned native
reflection held30 ticks, and13 settled physical observations placed the
left-minus-right ankles at approximately-0.349 to-0.344m along world travel.

The return failed. Jobs32 and33 advanced the authored clip with current,
composed and retired receipts. Nevertheless the rig motion target turned
through90 and180 degrees while physical board axis and world travel remained
coherent. Job34 published native fakie and the existing guard refused further
transition. This is a physical-coordinate failure, not permission to relax the
fakie guard or evidence of a completed round trip. Preferred stance, animation
mirroring, persistent relative stance, native input interpretation and physical
foot placement remain separately observed quantities.

The retained original board-parent quaternion agrees with the mirrored clip's
inactive board-root default. Applying the unmirrored destination half-turn to
that mirrored default is redundant. The offline coordinate model gives about
0.002 degrees of disagreement with the matching convention and180 degrees with
the opposite convention. The model is conditional coordinate evidence, not an
atomic native pose, contact or blending result.

The round-trip recipe now inherits the destination parent for the mirrored
clip and converts it for the unmirrored clip. The reflected entrance continues
to convert its own parent independently. Receipts distinguish requested parent
conversion from inherited state; unavailable conversion is never reported as
successful. The actual diagnostic controller passes335,908 strict ASan/UBSan
checks, including a return-time fakie negative control, both preferred stances,
both source stances and30/60/120Hz. The actual worker passes665 checks.

Route C remains preferred. Corrected return physics, persistent native
interpretation and eventual production RT execution remain unverified.
Production RT stays unavailable. The next compiled candidate is necessary
because the destination-parent choice changes native composition; the existing
binary and offline model cannot establish its resulting physical motion target.

S28 restored the exact7c2cd257 installation and preferences, stopped the game,
preserved all225 rollback sets and returned exclusive hardware authority.
Private closure SHA256:
a2cae93da13717ef4a7e882d2ba8f657e9ab41e64873222f237884aa7717abe9.
Private capture SHA256:
72d80a76de163cca7ad16734aeffee0abd62c625fb960e8893539501d430e0f3.
The failed return is retained in full; this session is not OFF or gameplay
acceptance.

### Production motion-target continuity follows the original physics source

The production adapter now retains the observed rig motion-target axis separately
from physical board, hips and feet. When present in the admitted source, it must
remain present and aligned throughout the transaction, at the exact commitment
witness and during persistence. This closes the S28 counterexample where coherent
board travel concealed a reversed native motion target. It grants neither
support nor native consumer authority.

Focused strict ASan/UBSan verification passes25,582 stance checks and258 actual
adapter checks. Regressions cover quarter-turn, half-turn, missing target,
incorrect commitment witness and post-exit divergence for both preferred/source
stances at30/60/120Hz. Frozen native candidate2447ce35 is unchanged; this is a
production follow-up for the eventual integrated actuator.

### S29 verifies the bounded Regular forward/return transaction

Candidate2447ce35 passed Windows CI47053832168:58 targeted tests,150
preflight tests and the development runtime. Exact DLL SHA256:
b030100f09caba04ce9efc00ac7acfe4ecb6fe55eaf1bb685be906c42425969d.

The single coordinated S29 capture contains native commitments at jobs17/47,
30 native ticks at each destination and an unmodified original tail. Measured
physical ankle lead exchanged relative to world travel and returned. The
physical board axis/up, supported ankle-height range, board surface contacts,
travel speed/direction and rig motion-target convention remained coherent.
The original view's preferred stance, animation mirroring, board-backwards,
fakie and relative-stance properties persisted at the expected destinations.
This verifies the bounded Regular transaction only. Production RT, Goofy,
repeated independent requests, pushing/tricks, camera and OFF remain unaccepted.

The worker verifier rejected a missing profile on job1. The actual producer
emits no profile before its first fresh original-physics successor; job1 was
explicitly waiting, with no clip construction, advancement, composition or
commitment. Offline review retains this untouched pre-admission row separately
and checks every admitted job.54 schema regressions reject missing in-flight
profiles, an executing wait, unknown motion, incomplete commitments and foreign
ownership. Both the worker error and initial failed analysis remain preserved.
No second hardware attempt was made.

Private raw capture SHA256:
0128ace7294d0cdec21f202101a3adf803942893a002d3ae9da243683dc51411.
Exact7c2cd257 installation, preferences and score pack were restored, processes
stopped, all226 rollback sets preserved, and transport revoked. Closure SHA256:
9fbf18f5e3bdeb59373908dab370165f8c78c17fe928474e7c48077672d38c56.

Route C remains selected. The proven native operations now form the shared
StanceNativeActuator: scoped authored clip sampling, independently owned
reflected entrance, polarity-specific destination parent, retained original
pose and authenticated graph/Boolean commitment. The existing native test
controller calls that same implementation. Source and destination profiles
remain explicit; a partial attempted commitment quarantines the actuator.
It owns no second input journal or animation hook. Physical admission,
commitment timing, restoration scheduling and consumer qualification remain
the coordinator's responsibilities; extracting these calls does not enable RT.

The actual controller and shared actuator pass336,480 ASan/UBSan checks,
including direct invalid-phase/foreign-view refusal and both preferred/source
profiles at30/60/120Hz. Windows validation of this extraction remains pending;
the S29 result belongs to the exact pre-extraction2447ce35 candidate.

### Original RT now composes with the native animation executor offline

StanceAnimationTransaction implements the animation-worker lifecycle behind
the existing StanceTransaction. It retains the exact request/owner, invokes the
shared actuator, waits for positively advanced authored phases, checks later
original physical endpoints before graph commitment, and transfers to the
bounded native pose owner. A repeated request preserves that existing pose
while waiting for its first fresh physical successor.

Cancellation before commitment requires returned native submissions and later
physical source persistence. After commitment, OFF uses the opposite authored
transaction. A partially sampled return first settles its existing source and
then returns to the original convention, sharing one cleanup deadline. Native
owner/property/geometry failures remain unavailable; no restoration receipt is
manufactured from a withdrawn flag. The coordinator distinguishes a physically
restored source that still owns a pose from complete OFF release.

The composed production input/animation/profile/pose-owner test passes17,579
strict ASan/UBSan checks, including three independent bidirectional requests,
duplicate polling, interruptions and early/middle/endpoint OFF at30/60/120Hz.
Its native ABI boundary is a fixture; this is not hardware acceptance.
The new test is in the existing targeted and full CMake suites.

Runtime integration must use the existing MotionCleanupProof observer because
OFF invalidates gameplay input continuity. StanceRestorationBinding links those
distinct clocks only through a matching original callback and exact local owner.
It cannot rebind an active owner or revive an expired cleanup generation.
The actual runtime port and cleanup publication are still being connected;
production RT remains unavailable until support and consumer contracts qualify.

### Production worker, cleanup clock and nonblocking controller receipts

The runtime port now calls the shared native animation transaction through one
composition client. Production and the bounded diagnostic cannot take over an
interested owner. A quarantined or unretired native operation keeps that exclusion.

The original physics callback joins its input frame to the existing cleanup
observer before publishing the same rigid-body reads. The exact cleanup clock
renews pose ownership throughout the transaction; OFF does not substitute an
input generation. Restoration switches to the explicitly linked cleanup frame
without enabling gameplay, and retains contacts until native ownership ends.
Fresh board identity remains separately observable during native actions; it
does not supply a grounded pose or admit RT.

Controller polling must not wait for animation submission: that submission may
need an original physics callback under the input lock. The port publishes copied
receipts under a short independent lock and queues exact-request cancellation.
The worker consumes cancellation with its original timeout. Unknown requests
cannot queue work, and input polls never advance animation.

Strict ASan/UBSan checks pass17,831 composed lifecycle checks,276 actual adapter
checks,25,582 coordinator checks,336,892 actual diagnostic/shared-actuator checks
and15 composition-client routing checks. OFF tests change to a distinct cleanup
generation and step; controller contention tests hold the actual animation lock.
These tests substitute the native ABI or platform boundary and do not establish
native gameplay acceptance.

Source/support and downstream interpretation remain explicitly unavailable in
the production capability gate. S29 remains the bounded Regular native result.
Windows validation of this integrated port and native action/Goofy/OFF acceptance
are outstanding. No new hardware session has been opened.

### Coherent native riding support is a separate measured predicate

The production support interface now combines the existing original-step board
surface contact with authenticated current hips, foot and toe solver ownership.
It requires enabled native joints, exact local owner/physics-step identity,
fresh contact and a contact normal aligned with the physical board up axis.
A side collision, disabled limb drive or stale contact remains unavailable.
This is coherent board/solver support, not a claim of measured sole collision
or force; physical lead, ankle height and travel remain separate endpoint checks.

The actual production adapter passes296 strict ASan/UBSan checks, including
positive support and each disabled joint/invalid-normal counterexample. This
test now reads current native headers directly, without historical portable
header copies. The new predicate still needs native observation through the
selected trajectory and resulting actions. Downstream consumer qualification
remains unavailable; production RT remains gated.

The next informative native dependency is ordinary push continuation while the
native pose is retained. It must observe graph/child ownership, native input
propagation, physical configuration and a subsequent supported return. It must
not compare normal push acceleration to a no-input constant-speed envelope.

### Bounded push continuation uses the shared native owner

The existing development-only round-trip command has an explicit push window.
Its first retained destination lasts90 native ticks; the reverse retains30.
The wall limit is5seconds. This interval permits only the native push foot and
speed change: board axis/up, travel direction, local graph/child ownership and
the rig motion-target convention remain checked. The return source must again
have the observed destination foot lead and supported height. Failure to settle
ends the trial; it does not extend the window or manufacture a return source.

The original physics rows now retain the authenticated drive-enable mask and
the existing input packet/context publication, plus original request words and
mode. These answer the selected support/push-consumer dependencies. Unknown
values and foreign views remain explicit. No input is emitted by this command;
one ordinary push must come from the coordinated external hardware protocol.

The actual diagnostic controller passes706,130 strict ASan/UBSan checks. The
new cases retain modeled native acceleration and temporarily moving feet while
rejecting side/inverted board frames, absent/changed motion targets and an
unsettled return foot. Both preferences/source stances and30/60/120Hz are covered
offline. This does not qualify native pushing or enable production RT.

One consolidated Windows validation is now necessary: the shared production
port, cleanup integration, support reader and bounded native push path change
compiled runtime code, and the prior2447ce35 binary cannot exercise them.
Existing targeted tests precede the runtime build; hardware follows only a
verified artifact and coordinated handoff.

### OFF promotes an existing cancellation without extending its deadline

A competing action may already be settling an interrupted second toggle when
OFF arrives. The input owner now promotes that exact cancellation to full native
restoration. The worker finishes its admitted source and, if needed, invokes the
same opposite authored transaction to restore the original native convention.
Both parts retain the first cleanup deadline. Repeated OFF cannot renew it.

The actual adapter likewise promotes a queued cancellation while its animation
worker is busy; a later action cancellation cannot downgrade OFF. The composed
lifecycle passes28,946 checks and the actual adapter passes304 checks under strict
ASan/UBSan. These include both preferences, both initial relative stances,
30/60/120Hz, early/middle/endpoint interruption and nonblocking queue promotion.

Windows run47074625885 exposed MSVC C4702 in test-only aborting ABI stubs. The
stubs now call a volatile fatal function pointer, keeping unexpected native
calls fatal without telling the compiler that production continuation is
unreachable. Warning policy and production native operations are unchanged.
A corrected Windows build is required; no failed artifact is eligible for HIL.

### A settled cancellation keeps the preceding native pose alive

A cancelled return can finish source restoration while that source still needs
the existing reflected native pose owner. It now stays in the retained worker
phase, with a separate source-restored cleanup receipt. It continues processing
native jobs and accepts a new original RT. Later OFF starts the authored return
from the measured source; it cannot reuse a completed cleanup as full release.

If OFF promotes an uncommitted cancellation clip whose source is already the
original native convention, it withdraws that clip and measures source settling.
It does not execute two unnecessary opposite transactions or extend the first
deadline. No native commitment receipt is manufactured.

The regression failed before this correction. Strict ASan/UBSan now passes69,942
composed lifecycle checks and304 actual adapter checks, covering cancellation
before/after commitment, retained jobs, fresh RT and delayed OFF for both
preferred/relative stances at30/60/120Hz.

Windows run47076870783 passed all60 targeted tests, then exposed the Manual
fixture's old four-argument stance observer at link time. The fixture now matches
the production cleanup-proof signature and still refuses fake readable bodies.
All12 affected Manual consumer/source/rollback tests pass in the cached strict
sanitizer build. This correction requires Windows revalidation before handoff.

### S30: retained push reference and corrected support observation

Source472b48b4e416ba1dbe65153fbc601d20a4f42fac passed Windows run47080559453:
60 targeted and150 preflight tests, runtime compilation, and Linux/macOS jobs.
DLL2217017cb99b148db193ebfc32b5360b5d013381d915a17ac19de4553a72392c
was used for one coordinated native session. The isolated branch remains
arcade-stage-rc51-switch, originally based on integratedfa088ae3.

The Regular development-command round trip committed at jobs17/77. The first
destination persisted90 native ticks and the return30, with original handback.
Physical foot lead exchanged relative to world travel and returned; board axes,
travel direction, rig motion target and the five occupied native properties
remained correlated. Board nose/tail identity is not inferred from an unnamed
bone axis. Six unknown input rows remain explicit; no foreign graph/property
rows were discarded. This is not production RT or gameplay acceptance.

S30 failed its support verifier because all264 authenticated anchor-drive
observations had enable mask0, including ordinary riding before admission and
original handback. The earlier all-five-enabled support requirement was an
unsupported assumption. The support reader now retains enablement as evidence
while requiring exact allocated joint/body ownership, generations, endpoint
identity, current board contact and an aligned contact normal. It asserts
coherent board/body support, not sole collision, force or active anchor drive.
Core independently reports no established all-five-enabled stock riding rule.
The actual adapter passes368 strict ASan/UBSan checks, including all32 masks,
each stale joint generation and invalid contact normals. Consumer qualification
and production RT remain unavailable.

The160ms destination X pulse produced eight occupied native push-intent and
eight later animation observations, but speed fell from3.829 to3.280m/s by the
return source. The frozen acceptance verifier failed; its original receipt and
failure remain retained. Existing native push documentation explains that taps
request current speed clamped to a minimum, while held input advances speed
steps. This pulse cannot qualify held-push acceleration. Its transient slowdown
is unresolved, not proof of a reverse force or permission to change velocity.
The next consumer check must use the established held-push contract, with
source/reference comparison, native target/intent observations and physical
travel, rather than relabel this capture as passing.

RouteC remains preferred: the authored transition plus authenticated native
graph/pose ownership. Missing acceptance concerns retained native action
behavior, both preferences, repeated original RT and OFF. No new invocation
experiment or stance-bit shortcut is warranted by S30.

The session is closed and transport revoked. Core source7c2cd2576b468baa6110f87058108fcf71fe6a6a
and DLL02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6
were exactly restored; all227 rollback sets and preference bytes were preserved.
Private closure receipt SHA256:
a7eaef69bf4615c29f18f514cf13a762360abf12f39b0013584a8af801ab285a.
No hardware lease remains. Native acceptance and owner readiness remain false.

### Native push direction closes a missing consumer dependency

Static tracing of the supported executable now connects the stance publication
to an actual native push consumer.47D1DF0 copies physical board body8 into
context+40. At47D1FA9..47D1FE4 it selects+1/-1 from context13C4 mask2000 and
writes signed board Z to context3A0.4745060 gates on the native push request,
uses requested speed17F4 (fallback17F0) and signed forward speed17FC, and
multiplies its increment by context3A0 at4745180. The sign constants and
body8 stride/offset were independently checked in the pinned image.

Replaying unmodified S30 original-step rows through this instruction dataflow
gives71 natural/original observations aligned with travel and59 destination
observations opposed to travel, including four native push-request rows.
Three unknown before-observations remain retained. This is an inference from
native instructions and measured board/input values, not directly sampled
context3A0 or a force measurement. It supplies a concrete defect in the
Mirrored-only recipe. A longer held X cannot be assumed to repair that axis.

The SDK now exposes a read-only native push-frame observation. It checks the
producer/consumer byte contracts, exact current context, physical board axis,
native sign and repeated values. It retains an opposed axis as evidence rather
than silently hiding it. The existing original-physics cache carries this
observation, and the bounded diagnostic records it beside the same job/step.
It grants no stance or consumer acceptance and performs no writes.

Strict ASan/UBSan tests pass1204 orientation/readback checks,370 actual production
adapter checks and706130 actual bounded-diagnostic checks. Cases include both
axis signs and native polarities, requested/not-requested push, stale/missing
values, wrong fingerprints, ownership loss and propagation without acceptance.
Windows validation is pending; no new DLL or hardware session is justified by
readback alone while the frame correction can still be investigated offline.

RouteC remains the selected animation/physical ownership mechanism, but its
Mirrored-only commitment cannot qualify forward native pushing. The corrective
dependency is the coupled animation board-frame transaction. S24's paired
Boolean failure remains a negative control: its calibrated evaluated root and
rig placement reversed. Repeating those setters without resolving the native
parent/root compensation is not the selected next experiment. No heading,
velocity, push-force, fakie-provider or derived stance field is overwritten.

### S31 candidate: measured parent frame and paired commitment

Continues isolated switch source5bdb2572; integrated baseline remainsfa088ae3.
The supported executable's FEFC10 constructor initializes SKATEBOARD_ROOT with
identity rotation/translation. F8D730 passes its records through FD8F90 and
47BE5D0 into the physics rig constructor.476CB70 resolves the skeletal index and
inverse calibration;476F370 consumes its evaluated matrix. FEEE40 supplies the
parent through the skeletal interface's key tree. This closes a concrete
initialization dependency without treating BoardBackwards as a physical axis.

A byte-checked, read-only reader now correlates the actual root mapping,
skeletal parent, identity source calibration and evaluated matrices in the
original physics callback. It refuses missing, changed, cyclic or unsupported
frames. Clip parent conversion follows the measured parent-relative axes;
preferred stance and Boolean labels do not choose that conversion. The reader
has offline contract coverage but still needs exact-candidate native readback.

RouteC remains preferred. The next candidate pairs native graph/Mirrored and
BoardBackwards publication to preserve the push XOR. Its persistent native
mirror explicitly inherits the parent frame instead of applying the additional
half-turn used by S30. This compensation is a hypothesis to test, not a proven
actuator. S24 remains the failed paired-state negative control: it lacked this
persistent pose owner and changed both root and placement world frames. No
board heading, velocity, push force or derived stance field is written.

The native service now distinguishes inherited and converted parent policies
and verifies the requested policy in each retained/return receipt. The Arcade
coordinator waits for successor original physics after commitment: physical
lead, coherent support/travel/motion target, measured root frame and forward
native push input must agree before exit. A prior exit flag is cleared when
the opposite transaction commits. The persistence boundary rejects unknown,
reversed and sideways push inputs. These checks do not certify actual pushing
or other native trick consumers.

Focused strict ASan/UBSan results:28175 input checks before the new push gate,
28256 with that gate;1462 orientation/root-reader checks;76566 animation
lifecycle checks;370 original-physics adapter checks;720560 bounded diagnostic
checks. Cases cover both preferences/directions, repeated toggles,30/60/120Hz,
duplicate polling, cancellation/OFF, stale exit, missing root, wrong parent
policy and opposed push. Synthetic boundary receipts remain explicitly
synthetic. Windows validation and native behavior remain pending.

The next bounded trial must first authenticate the root reader in supported
ordinary riding, then capture one paired round trip with actual parent/root,
physical feet, board axes, travel, motion target, native properties and push
inputs. Stop on missing source evidence or loss of coherent support; retain
unknown/foreign rows. Only if those remain coherent should the bounded held-push
comparison proceed. Both preferred stances and all requested downstream actions
remain acceptance blockers. Production RT and consumer authority remain gated.

### S31 native result and skeletal count correction

Exact source b154acafe39657d659bfbe681896cebf2cda6ec0 passed the Windows
development runtime build, 60 targeted tests and 150 preflight tests.
Full integration and its crash-reporter gate were skipped by isolated-branch
policy; these results do not qualify final integration or native gameplay.

The single coordinated Regular trial authenticated the loaded DLL, selected map,
local player and normal mount. The authored stance transaction never advanced:
the new root reader rejected the source, elapsed remained zero, and no native
commit occurred. The conditional held push timed out without sending input.
The untouched raw capture remains retained and the full offline verifier rejects
it. This is not evidence for or against the paired-frame actuator.

The independent initialization snapshot exposed the defect: rig+4650 contained
27 while the current SKATEBOARD_ROOT mapping was380. That field was incorrectly
treated as a skeletal count. Static authentication now follows the actual count:
skeletal virtual slot0 is FEED50, reading interface+40.476CB70 stores that result
at subobject+24A0, and476BB3E supplies rig+8E0, giving rig+2D80.
The corrected reader checks the getter and constructor bytes and requires both
count publications to agree before any indexed pose read. It does not relax the
index bound or use a guessed constant count. The captured identity calibration's
SIMD padding is retained separately from its geometric XYZ components.

The focused strict ASan/UBSan regression passes1504 checks, including mapped
root380, the rejected27 bound, count disagreement, wrong getter, missing memory,
owner loss and changed snapshots. Native readback of the corrected count and
the paired stance transaction remain pending. RouteC remains selected; production
RT and downstream consumer authority remain unavailable.

Core source7c2cd257 and its exact DLL, preferences and score pack were restored.
Both processes are stopped and all228 rollback sets are preserved; the session
transport is revoked. Closure SHA256:
46e81e8520bdf30d6199e9d6d69d94c15f637f0269e67534f46718c24a70d6fb.

### S32 result and allocated physics-pose index space

Source938289a35511d032ffcb62e671d77f6fbaa06a78 passed60 Windows targeted
tests,150 preflight tests and the development runtime build in47111800911.
The coordinated Regular source again refused admission:133 original pose jobs,
266 unknown root observations, zero animation attempts/advancement/commit.
The conditional push was withheld. The strict verifier rejects the capture;
this still does not test the selected paired native actuator.

S32 disproves the previous count interpretation. Both interface+40 and
rig+2D80 contain27, while the resolved root is380. These are sparse named
mapping entries, not a bound on animation pose indices. The prior S31 count
correction and its synthetic512 fixture did not establish that distinction.

The actual allocation is now traced independently:FD8F90 obtains the animation
definition's rig count, stores core+648 and supplies FD61B0. That constructor
allocates two count*64 buffers, stores the count at input+1C and initializes
every entry. Input+20 is step duration, not a count.47D3F90 publishes the input
at core+3C8; both47D7080 and47D7AC0 pass it with core+438 to476F370, which
retains the input at rig+4638 and indexes its first buffer by the resolved keys.

The reader now separately checks current core/rig/input ownership, allocation
count, sparse mapping count and indexed root/parent bounds. It verifies the
allocation/publication bytes, retains both counts in the existing diagnostic,
and refuses mismatches before indexed matrix reads.1,624 focused strict
ASan/UBSan checks pass, including sparse27/root380/pose395, coherent but
insufficient allocation, foreign rig/input, changed counts and out-of-range
keys. These tests qualify the reader correction, not native gameplay.

The additional bounded read-only S32 capture failed strict JSON serialization
on a nonfinite float. It retained stderr but no usable matrix snapshot.
Neither its parent mapping nor the location of that float is established.
The next reader preserves every selected raw read and explicitly identifies
nonfinite components; it remains unbound and has not run on hardware. Existing
transform checks remain strict pending that evidence.

RouteC remains selected. Missing acceptance is unchanged: native source-frame
readback, coherent paired animation/physical commitment, both preferred stances
and directions, sustained native pushing/steering and the required tricks.
Production RT and native consumer authority remain unavailable.

S32 closed normally and restored source7c2cd257, its exact DLL, preferences,
score pack and inactive plugin metadata. All230 rollback sets remain and both
processes are stopped. Shared transport authority is revoked. Closure SHA256:
1f59ddb113f25738bcdf0a924b262e45a8f719e7938a86827b624d2693abfe64.
Core owns the following AC14 session; Switch work continues offline.

The existing Engine/Game/Abi/linear_transform.h supplies the missing component
qualification: the fourth SIMD lanes are not spatial coordinates.476F370's
calibration product likewise broadcasts only XYZ into its geometric output.
The reader now validates all12 spatial components and preserves all16 raw
lanes. Snapshot equality compares transform bits, so an unchanged NaN in a
fourth lane does not invalidate otherwise valid geometry; a changed payload
still rejects the snapshot. Nonfinite XYZ, orthogonality, calibration, owner,
allocation and coherence checks remain enforced at their original bounds.
This does not establish which component caused the failed S32 serialization.

The expanded strict ASan/UBSan regression passes4,222 checks, covering NaN and
both infinities in every component of all four observed transforms, preservation
of non-coordinate payloads and changes between reads.101 offline snapshot-helper
checks also pass; failed spatial reads retain raw bytes and explicit nonfinite
markers. Core has been offered one bounded read-only snapshot during AC14 if it
fits its session; Switch retains no concurrent hardware access.


### S33 source capture distinguishes local and physics coordinates

Core collected one read-only grounded snapshot during its AC14 session using
sourcef4551ac1. Its SHA256 is
a8006ff6ee49292ca4a055cc472eb93edecbc2466f38af97124bb7e2e824454a.
The snapshot has395 allocated joints,27 sparse mappings, root380 and parent1.
Only calibrated matrix lane15 is nonfinite. All retained overlapping bytes
agree. Offline replay through939fc85a's production reader succeeds; this is
external, non-atomic source evidence, not a native stance acceptance result.

The observed physics root is approximately identity relative to the allocated
parent matrix, so the quarter-turn clip admission still refuses. Static tracing
identifies the error:1015700 visits core+640's sparse named map, which contains
root380 but not parent1. It writes composed transforms to input+0; unvisited
entries retain constructor initialization.1016019..10160B8 separately converts
the direct local pose SRT into input+8. Deriving a local root from an unpopulated
parent entry is invalid even when both indices lie within the allocation.

The reader now checks the writer-map owner against the rig mapping and reads
the named root's local matrix from input+8. It preserves the composed physics
root and calibration as separate observations. Neither array is written.
Eight additional supported-build byte contracts authenticate this source path.
The existing diagnostic identifies both arrays and no longer labels an
unpublished parent matrix as an evaluated animation frame.

Strict warnings, ASan and UBSan pass4,318 focused reader checks. They exercise
independent composed/local coordinates, an absent or unrelated parent entry,
local-array aliasing, writer-map mismatch and malformed or changing reads.
The actual local-array values still require one bounded source observation.
The next observer can reuse the restored baseline DLL; no new runtime build is
justified before that frame check.939fc85a passed60 targeted and150 preflight
Windows tests plus its development runtime build, but remains held from hardware
because it retains the disproven parent-frame calculation.

RouteC remains selected. Physical paired commitment, both preferences/directions,
downstream native gameplay and OFF restoration remain unaccepted; production RT
and native consumer authority remain unavailable.

### S33 stock source separates runtime and extracted defaults

Source3d0a3059 contains the checked native local-buffer reader. One coordinated
stock-only session used unchanged7c2cd257/DLL02a21a49, preserved the user's Goofy
preference, performed one ordinary Y mount, and captured one read-only snapshot.
There was no installation, console command, stance input or actuator invocation.
Normal closure and exact preference restoration preserved all231 rollback sets,
score assets and plugin metadata; Core independently verified the handback.

The source was ordinary state100 before and after. Both matrix allocations,
core ownership and sparse map remained unchanged. Root380 is allocated among395
poses; the named map has27 entries and does not publish parent1. The second
matrix array contains a near-identity local root too. Production reader replay
succeeds with104 reads and no missing or conflicting bytes. Its availability does
not satisfy the existing quarter-turn clip admission. Do not relax that gate
to turn this observation into an actuator success.

The final render skeleton's board root relative to placement uses another frame.
Native clip mapping120D100 reads definition slot90, whose supported getter
11E4C10 returns definition+138.120D114..120D149 copies that default pose's values
through its actual layout. Therefore the extracted clip's inactive default is
insufficient to choose the physical model's parent conversion. A checked SDK
reader now retains the current and definition-default rotation, native layout,
channel name/activity and source identity. The existing bounded DEV diagnostic
records these beside the separate physics-input frame before/after original
submission. It adds no hook, native invocation, pose write or admission bypass.

Strict ASan/UBSan passes4588 orientation checks, including distinct current and
default rotations, absolute/relative layouts, missing or changing storage,
invalid getter pins, channel bounds and malformed quaternions. The actual bounded
diagnostic controller also passes720560 strict-warning sanitizer checks with the
reader connected. Runtime-default native readback and Windows validation remain pending. RouteC is still selected;
the next dependency is the actual model/default coordinate relationship.
Production RT, paired-actuator execution, downstream gestures and both-preference
native acceptance remain unverified.

Private capture SHA256:
8eb09c956f826438c60e0300e5472130c9896994403b5fabc120e9eb46230f7d.
Closure SHA256:
681197209996904485a2224ec2cc61ca5ce35684b15c57cf0f1d58e97f1b77d5.

### Runtime default ownership and initialization

Source51656649 passed all60 targeted Windows suites in run47148177872.
This validation intentionally did not build or install a DLL.

The supported definition initializer487E190 calls487FA80 at487E58D, then
installs that returned pose into definition+138 at487E59C.487FA80 constructs
the pose with487C340;487C35C records its definition at pose+20. The root reader
now checks that owner on both current and default poses, rather than treating
a common layout as sufficient. Missing, foreign and changing default owners
refuse the observation. Strict ASan/UBSan passes4600 reader checks and720560
actual bounded-diagnostic checks.

The same default constructor fills rotation-type channels from constant6083DA0,
whose pinned executable value is(0,0,0,1), through487FC33. This is a type default,
not the extracted skeletal rest transform. The separate extracted quarter-turn
and the final render-relative quarter-turn therefore cannot be substituted for
this initialization contract. The observed S33 physics local root remains near
identity. These static facts do not prove that a particular live default has not
subsequently changed, or that clip parent conversion is now qualified.

The frozen S34 v2 observer already captures both poses' definition links and
their current/default values. It is unchanged; Core retains exclusive hardware
ownership. The offline replay preserves all captured reads and rejects conflicts
without filling missing bytes from static images. The next actuator policy must
use the authenticated live source/default relationship and actual native mapping
activity. The existing quarter-turn gate is unchanged pending that correlation;
no stance, consumer or hardware acceptance is claimed.

Private supported-image evidence:
487E190 disassembly SHA256
d7c96f7ae988c5c5694761c80f75bd030061e8592a12edb4838422676db59b62;
487FA80 disassembly SHA256
22c66fc786e78ada61b4d29e9c737ab3f082e344fabd6c34833e8f5ef1154494;
487C340 disassembly SHA256
adc7ed631c777fcc98a1280c01de8ec87dfccb88419170ad649df441930b5fe9.

### Inherited root activity is checked at native mapping construction

The shared actuator now requests zero native activity for the observed root
rotation when its selected policy inherits that channel. The sampler checks
the new private mapping before reference transfer and afterward; an authored,
out-of-range or changing channel refuses evaluation. It never clears authored
activity. Conflicting conversion/inheritance requests refuse construction, and
known rejected mappings retire through their existing ownership path.

Strict ASan/UBSan passes28322 stance-input/mapping/sampler checks and720572
actual diagnostic/shared-actuator checks. The guard is independent of the
pending source/default frame-policy decision. It proves mapping inactivity,
not subsequent mirrored activity or physical support; RT remains gated.


### S34 distinguishes animation rotation from physics input

Source de3c44b7 passed all60 targeted Windows suites in run47152217823.
One coordinated stock-only session then used the unchanged7c2cd257 DLL.
The ordinary mount reached state100. Normal closure, exact preference and file
restoration, and all232 rollback sets were independently verified. No stance
input, installation, native invocation or retry occurred.

The frozen external observer captured current and default root380/channel1141
from the same local FeatureGameState view and definition. Both rotations were
approximately+90Y (quaternion signs differ); the physical input's local root
remained near identity. Current/default angular separation is approximately
0.00135 degrees. Repeated source/definition and allocation links matched, with
3110 captured process bytes and no overlapping-byte conflicts.

This capture is incomplete: its final owner recheck used a shadowed Python
variable. The context lookup offset48 was overwritten by the property-cell
offset24. No final native owner path or state_after was captured. The original
strict review therefore refuses acceptance. Separate byte-layout replay uses
only retained bytes, satisfies the corrected production rotation reader in89
reads, and supplies no owner proof. The unnamed runtime channel is valid
metadata; channel index, layout, size and definition establish its identity.

The shared actuator now selects clip conversion from the owned animation job's
current/default rotations. The physical local matrix is retained separately
for physical observation and cannot select conversion. The SDK callback API
authenticates the current job, local supplying view, source and both pose owners
before and after reading. Inherited sources, missing/changing values, nonunit
or unsupported rotations and inconsistent channels remain unavailable.
The actual native mapping still checks inherited root inactivity before use.

RouteC remains selected. This is a correction to its admission coordinates,
not a successful transition claim. Production RT remains gated. The next exact
candidate must demonstrate clip advancement, coherent physical exchange, paired
commitment, persistent support and push basis before any downstream acceptance.

Strict-warning ASan/UBSan passes4604 rotation/physical reader checks,28706
stance-input/mapping checks,76566 production transaction checks at30/60/120Hz,
and720572 actual bounded-diagnostic/shared-actuator checks. An obsolete
transaction fixture initially mixed the two frames; it now supplies native
rotations independently and tests unsupported native rotations after commitment.
Windows must validate the actual worker/producer adapters and full runtime;
their platform-specific native calls cannot be built by the macOS ABI boundary.

Private capture SHA256:
474b5cdea928712fe4ae7c693a7c9e39d07f59133df139fcabdd70d9a8ce36bc.
Closure SHA256:
1cae888427a10a8c30473003a99918a07f7eaf3e64eb9f71a6288a89b626a9d7.

### S35 defers source matching until the explicit profile exists

The exact4b39a316 development DLL (SHA256
665b77e9107ceeaaf012ef6433a4debafa7600b15ad8e0d0fcc31fb53d6b9f67)
passed CI47160662536:60 targeted and150 Windows preflight tests. A coordinated
single Goofy trial verified the loaded DLL, selected native level and local
owner. The stationary negative passed. All250 current/default source-root
observations succeeded, including the unnamed channels; this closes the
reader availability question without establishing a stance actuator.

The moving request produced125 original pose and125 graph records, but zero
profile captures, clip attempts or commitments. Its first physics observation
was167ms old, so the existing pre-execution wait correctly forwarded native
work. The following source check nevertheless used the legacy Regular-only
fallback before a profile existed. It rejected Goofy and latched restoration,
preventing subsequent fresh graph callbacks from capturing the source. The
conditional destination push was withheld. No timing window was enlarged.

The profile-driven experiment now waits for its fresh owned graph profile
before checking that profile's source tuple. The legacy one-direction path
retains its existing check. Owner/view, geometry, post-start freshness,
cancellation and the original deadline remain enforced. A production-path
regression reproduces the167ms pre-profile delay for both preferences and both
directions at30/60/120Hz: it fails before the fix and passes afterward.
The full focused diagnostic reports721712 checks under strict warnings,
ASan and UBSan. These fixtures do not establish native gameplay.

RouteC remains selected; its shared authored-clip and paired native commitment
interfaces are unchanged. The next required compiled trial tests actual
admission/advancement and the physical commitment/push result. Production RT
and downstream consumer qualification remain unavailable.

S35 closed normally with exact installation, preferences, score pack and plugin
metadata restored. All233 prior rollback sets plus the new snapshot remain.
Closure SHA25631afe11a4e053d31745cbac1274d32856cee0970674afcbcd4ea33333016b381;
final preservation SHA2563d1db044edfd9d6d0023ed61856168b561418d4ff5af7b55995f287595132ea1.
The retained capture review and build necessity are under
S35-owned-source-frame in the private Switch evidence directory.


### S36 preserves fresh overlapping physics observations

The exact d0a63d80 development DLL (SHA256
0f8fb8b4afaa7e4b8dccd44688fff898f7d223133242a50c086fdff4a19e05f3)
passed CI47168820792:60 targeted and150 Windows preflight tests. The single
coordinated Goofy trial advanced the authored clip, committed the graph and
paired animation properties at job16, and delivered the conditionally gated
native push. This closes the prior admission failure, not gameplay acceptance.

The source was right-foot-leading along world travel (-.344m left-minus-right);
the committed endpoint was left-foot-leading (+.314m), reaching +.346m during
retention. The board longitudinal axis and world travel remained aligned with
their sources (dot products above .99999); speed changed from3.826 to3.775m/s.
Mirrored and BoardBackwards changed together while the native push axis retained
its forward sign. Preferred Goofy was unchanged; relative Switch published
independently. Physical board axis is not authenticated nose/tail identity,
and the hips bone basis is not anatomical facing.

Seven owned live submissions succeeded. At job23, original physics step4112
was53ms old and had been published49ms after step4111. The pose owner nevertheless
tested the cached predecessor's age first:102ms exceeded its100ms lease, so it
withdrew before consuming the current successor. This is a deterministic
source-lifecycle rejection with a still-current source, not evidence that a
longer timeout is needed. The trial then expired without a verified return.
Later native push/pose observations followed withdrawal and cannot qualify
the retained actuator.

The shared pose owner now requires the successor itself to be at most100ms old
and its timestamp to overlap the previous observation's100ms lease. Duplicate
tokens cannot advance timestamps; an actual observation gap, stale successor,
owner/view/level change, explicit withdrawal or changed graph still refuses.
Submission remains bound to the independently observed current graph job.
No duration, controller input, clip, pose, stance setter or physical guard changed.

The actual diagnostic regression fails before this correction and passes
afterward with1336980 strict ASan/UBSan checks, including delayed original
observations for both preferred stances and directions at30/60/120Hz.
The shared stance-input suite passes29156 checks and production animation
lifecycle passes76566. Native acceptance remains false; routeC and the existing
bounded push/return protocol remain selected. Production RT and downstream
consumer qualification remain unavailable.

The game closed normally; exact installation, preferences, score pack and plugin
metadata were restored. All235 prior rollback sets plus S36 remain. The session
was revoked and hardware returned to Core without retry.
Closure SHA2561240c4db14584a7568ae4278dc54d0cbe22b9e3cfae9e57d848cfa8083c4f40d;
final preservation SHA2563979c83783b378a0b3ec4377c29e7c4ae67330219d86283aab3ca6686959d86b.
Private capture review, focused receipts and build necessity are retained under
S37-physics-renewal.


### S37 validates the candidate but does not execute the native trial

CI47176079069 succeeded for source7df907f2 and development DLL SHA256
a3289ec6152938eeb03e64043ad2322813a71b9294e82da62c9a22050b6ce7f9.
The exact artifact, manifest and795-file gameplay fingerprint were verified.
The coordinated session stopped at setup guards: an early readiness check
preceded installation, the game replaced its startup window, and Steam held
compositor focus. Both setup attempts sent no gameplay input; no stance trial
ran. These are runner ordering failures, not evidence about the actuator.

The existing sequence now establishes the live game identity before binding
focus/setup/close and runs its explicit compositor-focus step before setup.
The read-only identity observer has a bounded25s live-window wait, preserves
startup observations and checks the same process start. Retained-receipt replay
accepts startup-to-live progression and rejects timeout, owner change, duplicate
and foreign windows. This does not change the native recipe or require a build.

Normal close and exact installation/preference restoration completed. All237
prior rollback sets plus the new238th remain; the transport was revoked and
Core independently accepted handback. Closure SHA256
137bb32fde860c5a951a717d0659f9dc5c56a259be1e5cbe5dd540ef63d573d0;
final preservation SHA256
78f10614e7e31d1ee87bdd0aaac1fa4b8ac0cef212f0da0d8614ddbe435bcdaf.

### OFF returns from current supported riding motion

Production-path review found that cancellation after a completed stance still
required the original RT admission's speed and heading. A subsequent ordinary
push or turn could therefore refuse the opposite restoration even while the
retained pose owner and current supported configuration remained valid.

After verified animation exit, restoration now takes its source from current
original physics. The existing owner, freshness, ordinary-ground, physical lead
and supported-height checks remain; the native push axis must follow current
travel. An unfinished transition still requires its original endpoint.
The return retains its original cleanup deadline and uses the same authored
opposite transaction. No heading, velocity, native flag or completion is written.

The focused production lifecycle regression fails before the correction.
Strict ASan/UBSan passes116994 checks after it: acceleration, turning and both
for both preferences/directions at30/60/120Hz, plus missing/opposed push,
missing support, wrong leading foot and unsupported height refusals.
This change still requires Windows compilation and exact-candidate native OFF
acceptance. It does not alter the bounded retained-push diagnostic, so its
outstanding question can reuse the verified7df907f2 DLL without another build.
Production RT and downstream consumer qualification remain unavailable.

### S38 separates native push direction from the animated rig target

Source7df907f2 / DLL a3289ec6 completed one bounded Goofy forward stance
trial. Job16 committed the owned graph and native Boolean pair. Jobs16–20
returned five current, retired native reflected submissions. Job21 then failed
the diagnostic's rig-target alignment guard: its target cosine was.97973108,
while physical board/up/travel cosines remained above.99999999.
The authenticated native signed push axis still followed travel. Physics age46ms
and overlapping publication gap52ms exclude the preceding lease-expiry defect.
Known graph identity and native property observations remained consistent;
unlogged private binding fields are not independently cleared by this evidence.

No return completed. The bounded request expired; push acceptance and persistent
gameplay acceptance remain false. Foreign graph records were retained, with none
observed in this capture. All390 external rig-target reads were explicitly
unavailable because their original drive prefix is hooked by the SDK itself;
the callback's original-physics target observations remain separate evidence.

The diagnostic now checks the authenticated signed push axis during its active
push interval, retaining board/up/travel alignment, owner, freshness, native
properties and finite target observations. Its return boundary still requires
the original rig-target alignment and opposite supported foot configuration.
This changes which coordinate frame answers the travel question; it does not
establish that S38's root motion was normal, loosen the return threshold, extend
the native window or qualify any consumer. A new bounded native run must show
whether retained pushing settles and returns or exposes an actuator defect.

The actual controller regression fails before the change and passes1336985
strict ASan/UBSan checks afterward, including the observed target yaw in both
preferences/directions at30/60/120Hz. Missing/opposed/nonfinite native push,
board/up/travel changes, missing target and unsettled feet/target remain refused.
RouteC remains selected. Production RT and consumer qualification stay unavailable.

S38 closed normally and restored exact installation, preferences, score and
plugin metadata; all240 rollback sets remain. Core independently accepted
handback. Closure SHA256
40a442ced2ac6f0b5c5c8bf736b7264a67136acaac25dd8f18a8501babda2b64;
final preservation SHA256
f40b8ce437e6fa25737fae24b9025e2a5e64468f400a40fdb819d1220891b6ed.
Private capture review and focused receipts are retained under
S38-motion-target and S39-push-frame.

### S39 observes the physical return; S40 isolates admission read races

Source9cf3c0dc / DLL88c6c41d passed Windows CI47194170480, including60
targeted tests,150 preflight tests and the development runtime/package build.
This also compiles the current-motion OFF correction; native OFF acceptance
remains open.

S39 observed Goofy right-foot lead(-.344m) become left-foot lead(+.344m)
and return to right-foot lead(-.344m), measured along world travel.
Native graph and paired properties committed at jobs17 and77. Forty-five
destination and15 return original submissions retained current ownership.
Physical board/travel alignment stayed above.99999986. These measurements
do not assign board nose/tail identity or derive body facing from an animated
target. The independent target reader returned180 usable observations and one
explicit unavailable observation; no foreign graph/view was observed.

The destination push was never sent. A104ms-old readiness scan exceeded the
runner's100ms input limit while neutral. The misleading exception said the
game exited; the same authenticated process remained live and closed normally.
Cleanup marked the native interval cancelled, so uninterrupted return,
pushing and full acceptance remain false. RouteC remains selected.

The source already contained neutral prerequisite refresh from734cba72; the
frozen worker had retained its predecessor. The worker now uses the exact
current replay, readiness and session functions. Fifty-nine offline tests,
including the captured104ms case, preserve the100ms input limit, failed-owner
latch, active-input refusal and original prerequisite deadline. No DLL change.

S40 then refused moving admission on a changing physical-board8 read:
repeated_bytes_stable=false. Its stationary source was stable. Only the stock
approach ran; no moving stance request or destination push was admitted.
The narrow offline correction records that current read as unavailable and
resets the existing admission streak, without interpreting its coordinates.
An unstable baseline, owner/state loss and invalid native properties still
abort. Three fresh observations spanning two cached periods and the original
1.5s deadline remain mandatory. Eighty-five checks cover the retained failure,
unchanged successful S39 admission, duplicate reads and30/60/120Hz. The next
informative trial reuses the same validated DLL; no consumer is qualified.

Both sessions closed normally and restored exact installation, preferences,
score pack and plugin metadata. S40 preserved all242 prior rollback sets,
243 total, and revoked transport before Core's next session. S39 closure SHA256
d3c59427772db2e0999eb30e1aef73ae0b6c1a9bb2374d6043f2091efa5d64d7;
S40 closure SHA256
18bf3b068a26b6d209bd2e599fdc5d79aa38be498871931cd8e2a073ede0c6d6.
Private evidence and runner tests remain under S40-readiness and
S41-source-observation. Production RT, both-preference push/trick behavior,
repeated toggles, camera and OFF acceptance remain unavailable.

### S41 delivers the push; S42 separates cached push input from physical pose

Source9cf3c0dc / DLL88c6c41d passed the corrected moving admission and
delivered the bounded destination push. Original physics measured speed rise
from3.757 to5.049m/s after the stance commitment. Jobs16..44 retained the
destination pose with current authenticated ownership. Job45 first reported
an unavailable native push frame; retention then failed before the return.
The job44 POSE sample's current_after=false is not the LIVE retention result:
the LIVE result remained current and retired. No return or push acceptance
is claimed. The native interval ended failed with no return commitment.

The reader required the native context's cached board axis to equal a current
rigid body8 read componentwise within.001. Supported-image instructions
47D1E3C..47D1E51 copy the native board matrix, and47D1FCF..47D1FE4 sign that
cached axis into the push input. They establish no atomic equality with a
later physical read. S41's physical board pitched about.003 at the first
unavailable sample. The rejected raw context values were not captured, so this
is a reproduced reader defect, not a uniquely proven S41 failure cause.

The corrected reader authenticates its own native producer snapshot. Physical
board/up/travel and support remain independently checked by the caller.
Internal signed-axis consistency, image fingerprints, owner identity, finite
values and double reads remain mandatory. Missing or incompatible inputs do
not become successful observations. The existing bounded diagnostic now names
failed-read reasons; it creates no additional native hook or experiment.

The regression fails before correction. The final reader tests pass4908
checks and the actual pose controller passes1336986 checks under ASan/UBSan.
Physical pitch, opposed push, board/up/travel changes, unavailable ownership
and changing native snapshots are covered. Private records are retained under
S42-push-observation, including the160-instruction /878-byte producer check.
RouteC remains selected. Production RT and downstream consumer qualification
remain unavailable pending the corrected native push/return trial.

S41 closed normally and restored the exact installation, preferences, score
and plugin metadata, preserving244 rollback sets. Closure SHA256
f098356940cbf2f79d35b607efc1836f8b8dc41ae4064c995f7b722ff743dd56;
final preservation SHA256
3989f972f800d61bfced528d7461ddf83d566685d5cbc994cd032e674565f061.
Authority was revoked before Core's AC21 session. No further Switch hardware
operation is authorized until the next coordinated exclusive handoff.

### S42 retains the push; S43 authenticates native action ownership

Source667cd18e / DLL76b40792 passed Windows CI47435411572:138 integration,
150 preflight and60 targeted tests. S42 delivered one destination push.
All45 retained jobs16..60 returned current owned submissions; the corrected
cached push reader stayed available. Speed rose from3.784 to6.134m/s, and
physical board-axis/travel alignment stayed above.999995. These observations
do not qualify pushing, persistent stance or the other native consumers.

At job60 the fixed90-tick return boundary rejected the still-opposed animated
rig target. Job61 first withdrew the owned pose; job62's target change therefore
cannot prove a supported return. No second commitment occurred. Physical foot
lead, animated root orientation, board orientation and travel remain distinct.
All unavailable and foreign-view observations remain in the original capture;
no foreign local-graph attribution was made. The session closed normally,
restored the exact installation/preferences and preserved247 rollback sets.
Core independently accepted closure7c03d211 and final preservationcc7cbfe4.

Pinned producer1016920 reads DoingTrick at physics config278 and
IsGenerallyPushing at150 through the owner's core630 provider and core610
model. Either true value retains the preceding riding-direction classification
at1016B2B. The cached physics config binds IsGenerallyPushing to
c393378c-9398-e6a0-c393-378c9398e6a0; Push.Node publishes that same property for
its active lifecycle. The short Anim.IsPushing event is a separate input.
S42 did not capture these two classification-hold inputs, so it cannot distinguish
an unfinished push from a persistent retained-pose defect.

The production port previously left competing_action false. It now reads those
authenticated native inputs and refuses ordinary-ground admission when either
is active or their observation is unavailable. The generic reader checks
producer bytes, config/property GUIDs, resident Boolean descriptors, owner,
inherited source views and repeated values. Zero-key defaults remain explicitly
identified; an absent allocated cell cannot become false. It writes nothing and
grants no completion.6478 strict ASan/UBSan orientation checks pass. The actual
production adapter passes380 checks; removing only the new admission assignment
reproduces the active-push regression. The adapter test now uses current native
headers, with only OS/logging/profile boundaries, and owns the full test image
range needed by both producer checks. Windows compilation and native validation
of this new admission guard remain pending.

A matching read-only external observer passes196 checks. Its bounded additions
preserve the preceding capture's input/timing AST. The next targeted capture can
reuse DLL76b40792, the existing90-tick boundary and5000ms native bound, after
Core's next exclusive session closes. No extra hold, input retry or DLL build is
needed to answer the action-lifecycle question. Private source contracts, tests
and preparation live under S43-native-action.

RouteC remains selected. If the action still owns the boundary, use its verified
exit and successor physical settling; if it has exited, correct the retained
pose composition. Neither outcome permits relaxing physical support, native
direction or commitment checks. Production RT, both-preference repetition,
steering/tricks, camera and OFF acceptance remain unavailable.


The native action observation now travels with the original physics pose and
its owner/step/lease. Duplicate input polls and duplicate callbacks cannot
replace it; an expired, unavailable or foreign observation blocks admission.
This avoids mixing a new action read with an older physical pose. The actual
adapter passes388 strict ASan/UBSan checks, including changed action values,
unavailable descriptors, duplicate callbacks and expired observations.

CI47448302734 did not run Windows preflight: the push diagnostic marker skips
that job on this isolated branch. It supplies no Windows validation. The
existing workflow_dispatch tests_only input is the appropriate test preflight
path; native acceptance and a new runtime build remain separate.


### OFF preserves an owned pose while native action exit is pending

The new action admission guard exposed a production lifecycle defect: OFF
during a native action rejected the cleanup clock before it could restore a
completed stance. The focused regression failed at that boundary.

The existing animation transaction now keeps one pending OFF timestamp while
its retained pose owner continues submitting. No opposite clip or state
commitment is allowed until a fresh owned ground observation clears the action
gate. A missing action observation remains blocked. The original1000ms cleanup
deadline includes the wait and return; repeated cancellation cannot extend it.
Owner changes, airborne transitions and lost physical support still fail.

Strict ASan/UBSan passes145922 production animation lifecycle checks and388
actual adapter checks. Coverage includes both preferences and toggle directions,
30/60/120Hz, action exit, repeated OFF, expiry and loss of owner/support.
Windows validation of this new lifecycle change and native OFF acceptance are
pending. Run47449257236 tests the preceding80787e9b action-reader/cache change
only. S43 can still reuse the validated667cd18e diagnostic DLL because its
read-only action characterization does not execute this production OFF path.

### S43 observes whole-Push ownership; S44 waits for native exit

S43 reused667cd18e and changed only the external read-only observation.
All373 native action observations were available. Runtime names independently
resolve c393378c-9398-e6a0-c393-378c9398e6a0 to
Animation/Dingo/Bool.State.Is.Push, and
aefbb9d8-9900-3ab4-aefb-b9d899003ab4 to
Animation/Dingo/Bool.Anim.DoingTrick. The latter used its authenticated
zero-key false default. All237 physical joins retain the same local model;
there were no unattributed model views, and unmatched rows remain retained.

Both inputs were false at admission, source capture and commitment. Whole-Push
was true at the fixed90-tick return boundary, while Anim.IsPushing was false.
Matched jobs21..84 held Whole-Push; job85 first observed it false,3761ms after
native begin. That exit followed pose withdrawal and therefore does not prove
that continued ownership will settle correctly. No second commitment occurred.

S43 closed normally and restored the original installation, preferences, score
and plugin metadata. All249 rollback sets were preserved. Core independently
verified closure493d254c, final preservationee8477d8 and restoref795f656.
The lease is revoked; Core's AC24 session owns the Deck.

The bounded diagnostic now caches the authenticated action inputs with original
physics. It retains the existing native pose through Whole-Push and admits the
opposite authored transaction only after an observed push, both action inputs
idle, and successor physical settling for50ms. The original5000ms deadline,
native signed push axis, physical board/travel and foot/target checks remain.
Missing state, replaced provider/model/config and foreign local views refuse
execution. Repeated polling cannot advance settling. No input, heading,
velocity, completion or action flag is written by this gate.

The former90-tick regression fails before correction. The actual diagnostic
passes2784486 strict ASan/UBSan checks after correction, covering both preferred
stances and directions at30/60/120Hz, action reactivation, duplicate polling,
unknown/foreign inputs, absent or unfinished push, unsettled target and expiry.
RouteC remains selected. A single changed-runtime Windows build is needed to
test whether the real retained pose settles after push exit and completes its
authored return inside the existing bound. Production RT and full gameplay
acceptance remain unavailable.

### Production OFF waits for a settled action exit

The S44 candidate2c604d07 passed full Windows CI47454608116:150 preflight,
138 integration,60 targeted and the early crash test, plus57 Linux integration
tests. Exact artifact15906418065 contains DLL82a1cd7b; its797-file source
fingerprint and manifest match2c604d07. It has not been installed or native
accepted. Core has exclusive AC25 scheduling priority.

An independent bounded review found no confirmed defect in the S44 controller.
It found two offline verifier correlations to correct: each motion-target phase
must use its own physics step, and an idle graph commitment must be joined to
its exact step/time rather than forbidding later action onset in the same job.
The corrected verifier passes79 checks and preserves all original physical,
contact, travel, native-commit and explicit-unattributed evidence requirements.

A separate production review exposed premature OFF return after action exit:
the first clear sample could still carry a moving foot. Pending OFF now keeps
its existing native pose until50ms of fresh original physics establishes a
supported target lead, coherent push frame and stable board/travel/motion target.
Renewed action or unsettled physical evidence resets this interval. Duplicate
polls cannot advance it. Ordinary idle OFF and the first1000ms cleanup deadline
remain unchanged; neither the diagnostic's5000ms bound nor a new request is
borrowed for cleanup.

The focused regression fails before this correction. Afterward,173234 actual
animation lifecycle checks and388 actual production-adapter checks pass under
strict ASan/UBSan. This later OFF change is not in the2c604d07 DLL. Its Windows
and native validation remain pending. Production RT and unsupported downstream
consumer authority remain unavailable; Core receives no unverified Switch code.

### Partial native push-input routing observation

The production adapter now joins its cached original-physics action, push,
support and native publication observations to the independently captured local
graph profile. The receipt retains both clocks, local owner and provider/model/
configuration identities. Forward, opposed, sideways and unavailable input
remain distinct. Same-step sources require the same timestamp; an older graph
step may share the current millisecond without becoming a newer observation.

This is evidence for the authenticated push-input path only. It grants no
consumer-success bits or interpretation authority and does not enable RT.
No additional memory read, hook, input or state write is introduced. The actual
adapter passes522 strict ASan/UBSan checks, including all four stance pairs,
opposed/sideways input, foreign or stale sources and absent action/support data.
Independent review found no false consumer-success publication. Windows and
native validation remain pending; the frozen S44 DLL is unchanged.

### Pending OFF checks both native submission boundaries

Independent review found an interleaving gap in the settling change: a renewed
action or unsettled entry could become clear during native submission, allowing
the returned observation to borrow the previous interval. The regression
reproduced that premature return before correction.

An authenticated unsettled callback entry now revokes the old interval before
retention. It cannot change transaction phase or start an opposite clip during
the submission. Only post-submission validation can begin a new settled interval
or admit return. The first1000ms deadline, owner/support cancellation and normal
idle OFF remain unchanged.

The actual animation target passes193454 strict ASan/UBSan checks. The new
regressions change the original snapshot inside retention for renewed action,
wrong foot lead and changed motion target across both preferences/directions
at30/60/120Hz. Independent review confirms the entry/return gap is closed.
This separate production change still needs Windows and native validation;
the frozen2c604d07 S44 experiment and Core candidate are unaffected.

### OFF timeout contains an already committed pose

Review found that an expired OFF attempt withdrew pose composition without
restoring paired native commitments. The existing native handback requires an
opposite authored transaction and measured endpoint; forwarding a native job or
calling a Boolean setter is not a substitute.

Expiry while waiting in the retained phase now reports unavailable cleanup and
enters a terminal retained-failure state. It preserves only the existing owner:
fresh matching graph, property, level, original-physics clock and native
submission guards still apply. It cannot sample, commit, adopt, start another
request or claim restoration. Invalid execution authority still withdraws.
Coordinator expiry reaches the existing serialized cancellation path with the
first cleanup timestamp, including when no animation callback arrived.
Repeated OFF cannot renew the1000ms restoration attempt.

The pre-fix timeout regressions fail. After correction, actual animation248414,
production-adapter526 and stance-input29159 checks pass under strict ASan/UBSan.
Independent review found no concrete defect in this scoped containment.
A callback-free expired owner can remain recorded until a callback rejects its
stale lease; polling cannot renew that lease.

This prevents timeout alone from discarding an owned committed configuration.
It is not clean OFF restoration, a manual recovery interface or native acceptance.
S43 contains about2687ms of contiguous whole-Push observations, with exit after
withdrawal. It does not establish a sufficient cleanup budget under continued
ownership. S44 must still test native action exit and the opposite transaction
inside its existing5000ms diagnostic bound. No diagnostic or Core code changed.

### Cached steering input ownership

The ordinary-ground path4834EE0 calls4839AC0, whose Turning path reaches4742AC0
through47455E0. It consumes context1844 Turning and1870 HardTurn; a nonzero1874
override replaces the computed scalar before47DF3D0. Producer1005200 selects
Turning sign from backwards timer5E0 independently of the paired stance flags.
The override is cleared before the conditional Balance/IsInKickTurn path.
47DF3D0 filters into the board holder and writes board-physics26B0/26B4; final
world response and producer-phase ordering remain unqualified.

A general read-only reader now authenticates the configured local owner,
provider/model, configuration and four descriptor GUID/type bindings, plus28
supported-build byte windows. It double-reads finite cached Turning, Damping,
HardTurn and override values. It does not read live graph cells, claim source-view
provenance or infer the earlier sign selection from a current backwards timer.

The existing original-physics observer caches this optional result with its
owner/step/time. Input and animation polling only copy it. Missing, foreign,
torn or stale evidence remains unavailable and never grants interpretation.
The actual orientation target passes6802 and actual production adapter574 strict
ASan/UBSan checks. Independent review found no concrete defect. No new hook,
write, diagnostic protocol or production gate was added. Windows and native
validation of these later changes remain pending.

### Passive launch-selection boundary

TrickLaunch.Default wraps the existing ground-trick PTM with the already
authenticated BoardBackwards configuration. Distinct Ollie/Nollie rows and their
AnimEndsFakie values do not establish effective launch mirroring. The inspected
six ordinary sequences have no direct BoardBackwards tag/import; inherited
child tags and the actual local wrapper still require native observation.

A new unwired read-only helper observes a current callback's PTM identity,
finite timing and selected database/clip/sequence/key. Nine interior byte
contracts avoid existing detoured entries. EF2F70 consumes key bit0 through a
temporary construction-view override; this is selection_mirrored, not final
pose mirroring or persistent stance. It leaves CurrentFlip, wrapper parity,
advancement, physical pop end and consumer authority unavailable.

Independent review corrected result+8 to a raw database pointer: native code
dereferences it without masking. Only clip/sequence object references are
tagged, and the clip-table address preserves bit2. The table length remains
unqualified; the helper reads one native-selected slot without inventing a count.
Its caller must independently authenticate the live temporary callback and local
owner; a matching PTM path alone is insufficient.

The actual orientation target passes6881 strict ASan/UBSan checks, including
raw-database bit changes. Independent review found no further concrete defect.
No runtime hook, flip eligibility, post-pop entry, intent write or diagnostic
protocol changed. Future observation must use a separate passive scope, never
the existing lease-gated flip actuator. Windows/native validation is pending.

### Bounded passive launch recorder

The existing development producer capture now observes the existing PTM
evaluate/commit callbacks through a separate nested TLS scope. It does not widen
ordinary-flip eligibility, invoke post-pop entry, add hooks or write native
state. Unavailable nested callbacks suspend outer attribution; ordinary-flip
actuator intervals are marked contaminated and cannot qualify as advancement.
Foreign views and no-commit timing remain explicit retained observations.

Preparation binds the occupied local CurrentFlip enum once by exact GUID/type
and configured graph membership, including signed -1 when generic discovery
omits it. Callback reads revalidate component-model/core-model equality,
provider, tagged graph membership, descriptor key, page and occupancy. The
OFF-independent original-physics cleanup receipt retains its original owner
generation, step and time. An observed generation break retires the binding
until another capture. Missing cells never imply an inherited/default value.

Selection ownership joins evaluation entry, commit and evaluation exit by
scope, asset pointer and GUID. Review found and closed a temporary same-GUID
asset replacement gap; the regression retains the replacement selection while
refusing advancement even after the original asset is restored. The selection
mirror bit remains a construction-key observation. Parent parity, effective
pose, physical pop end and consumer interpretation remain unavailable. The
clip-table length is still unqualified. No previous selection is reused for
callbacks without a matching commit. Initialization describes a duration
transition only; advancement describes stable positive PTM timing with a
matching successful commit and local enum/owner continuity, not physical
completion. Cross-capture completions remain unpaired counts in the old capture.

The actual producer adapter and unchanged flip wrappers pass 802 strict
ASan/UBSan checks, including original argument/return/last-error forwarding,
nested scopes, foreign views, expiry, owner/selection changes, unavailable
CurrentFlip and no native mutation. The existing orientation target passes
6881 checks. Removing only the new development blocks leaves the flip
implementation byte-identical to source 837e4284. That prior source's Windows
tests-only validation is green: 150 preflight and 60 targeted tests, with no DLL
build. Windows validation of this recorder and native acceptance remain pending.
The frozen 2c604d07 S44 candidate/protocol and Core candidate are unchanged.

### Original physics steps sharing a millisecond

The stance source cache accepts distinct original physics steps with the same
GetTickCount64 timestamp. The original producer increments its step for each
callback; millisecond equality is possible during catch-up and does not identify
a duplicate. Previously that valid successor cleared pose and ownership caches.
Backward steps/timestamps still withdraw the cache, and a repeated step requires
the exact original InputNativeContext, including time and action lineage.
A successor cannot borrow the prior pose; its own complete observation is cached.

The focused actual source target reproduced the previous rejection, then passed
29177 stance-input checks under ASan/UBSan after the correction. Regressions cover
same-millisecond successor ownership, pose/publication caching and exact duplicate
retention, plus backward time and changed same-step context rejection. Receipts:
S44-physics-same-ms. No interpretation gate, timeout bound, native operation or
hardware acceptance changed.


### Scoped launch parent observations

The development recorder now retains the current StateFlow node and its bounded
child chain at PTM entry and exit: direct BoardBackwards wrapper, or the supported
native mirror adapter followed by that wrapper. Both derived-view parent edges
are observed while their callbacks are live. The original graph context and a
distinct invocation serial prevent attribution from a prior graph-entry sample.
Unknown, changed and unavailable shapes remain explicit. Foreign views remain
unattributed even when a candidate chain repeats unchanged; no inherited enum,
effective mirroring, persistent stance or consumer authority is inferred.

The actual adapter passes953 ASan/UBSan checks. Independent review verified all14
supported-image byte windows. The advancement classifier and ordinary-flip
wrapper are unchanged. Prior recorder source13f3fa5e passes150 Windows preflight
and60 targeted tests; this extension still requires Windows validation.

### S44 owned push exit and failed return

The exact2c604d07 diagnostic completed one bounded native trial. All251 prior
rollback sets were preserved plus its own snapshot; original DLL, preference
files, settings, score assets and plugin metadata were restored, and hardware
authority was returned to Core before its deadline. No retry occurred.

The first commitment exchanged measured foot lead from-0.344m to+0.314m.
Owned continuation spans jobs16 through84; speed rose from3.784 to6.105m/s,
with board/travel cosine above0.999995. Native whole-Push spans jobs21 through84.
The first idle frame85 reports RidingFakie=true while the paired commitments
remain present. Its rig target is opposite the initial target. The retained
profile guard therefore rejects this context; no inverse profile, reverse
sampling or second commitment occurs. The five-second window ends failed with
zero dropped observations. All114 native jobs,368 external samples, unknown
pre-admission rows and failed tail are retained outside the repository.

S43 withdrew at job61 before action exit; S44 demonstrates ownership through
the entire push. Increasing the timeout alone cannot solve the observed guard
failure. Physical foot/body change and coherent travel remain positive evidence,
distinct from unresolved native interpretation and unsuccessful restoration.
The local root basis remains near its source convention while the composed
evaluated root and world rig target reverse. The graph mirror operation did run
successfully; absence of that operation is not the explanation. Node evaluation
mirroring is a distinct initialization value and cannot be forced to match the
graph flag. Further work must establish the actual destination frame and native
consumer contracts, without replacing the physical result with a label.


### Observed post-push inverse

The development push/return diagnostic now preserves an immutable initial
physical/profile/graph destination and captures its own fresh post-push inverse
source separately. Known preferred stance, occupied local properties, paired
commitment and pose ownership remain required. Derived RidingFakie is observed
through the authored interval, never written. Whole-Push exit, measured board
contact, coherent travel and feet, and stable actual root/target conventions
must precede the inverse. Duplicate polling cannot settle the source; changed
observations or backwards clocks reset it. Ordinary production profile and
commitment matching remain strict.

The return uses the existing authored native clip, native pose ownership and
authenticated graph/Boolean-pair operations. After native handback, a measured
candidate requires the original profile, all spatial target/evaluated/calibrated
root axes, current-job original graph binding and fresh physical feet/board
observations over 50ms. Momentum is compared with the inverse entrance, preserving
the push acceleration. This candidate does not establish foot support, full
restoration, native consumer interpretation or production RT acceptance.

Both retained directions independently validate properties against their actual
returned physics step. The setter's own step may still contain the prior relative
publication; the first successor and inverse admission require the target value.
Focused regressions cover missing after-properties, crossed-step publication,
duplicate contradictions, clock rollback, foreign roots, and physics advancing
only inside native submission. The actual diagnostic passes 3,276,049 ASan/UBSan
checks, including observed inverse sources at 30/60/120Hz; release-mode profile checks pass 960 with development helpers absent.

The fixed development push-window cap is now 6000ms. S44's later observed stable
source occurs around 4561ms, after that old diagnostic had already withdrawn.
S39's observed inverse, retained interval and settled original successor took
1138ms, projecting 5699ms under comparable scheduling. This is a bounded empirical
budget, not proof that an owned S44 source will settle or that the inverse works.
Input timing and production deadlines are unchanged. Windows compilation and
exact-candidate native validation remain pending. Core retains hardware priority.


### Supporting contact selection

The cached production observer now selects an aligned wheel/surface contact
from the existing authenticated snapshot using that same original callback's
physical board up. A side contact enumerated first no longer hides a later
supporting contact. Identity, clocks and contact counts are preserved, and input
polling cannot reselect from changing native memory. Without a supplied board
frame, diagnostic observation retains its original first-record behavior.

The actual producer regression failed for side-first ordering before the fix;
1001 ASan/UBSan checks pass afterward, including both orders, invalid normals,
foreign/stale/future records, missing pose and cached duplicate polling. This
does not grant interpretation or RT availability. It is later offline work,
outside frozen native candidate1b24ec60, and still needs Windows validation.


### Endpoint foot placement envelope

Production source admission now requires a measured nondegenerate physical board
frame. At commitment, persistence and settled OFF restoration, both rigid feet
must remain inside the admitted source's maximum absolute longitudinal/lateral
extent plus the existing0.05 endpoint tolerance. Each pose uses its own normalized
board axes and center. The envelope permits reflected signs and foot reassignment;
it is not a deck outline, sole-force observation or independent support verdict.

S44's first commitment, pre-Push endpoint and last owned pose fit this envelope.
Active Push moves a foot outside it, so retained action execution is deliberately
excluded. Both regular OFF and the restored-owned cancellation path check the
old bounds before accepting a new inverse source. Repeated native acceptance
must still compare net placement against the trial's initial configuration.

Focused transaction tests pass33850 checks and animation tests pass278824 under
ASan/UBSan, covering both preferred stances/directions and30/60/120Hz. Controls
include changed commitment witnesses, whole-frame motion, unknown/parallel axes,
sideways displacement, active Push and OFF recovery without baseline rebasing.
This remains later offline work outside frozen1b24ec60, with no new native reads,
physical writes or interpretation authority. Windows validation is pending.


### Uncomposed native handback before OFF completion

The committed return previously reported restoration after observing its
composed endpoint and withdrawing ownership. That did not observe the game's
unmodified submission. A focused production-path regression reproduces the
premature completion.

Restoration now remains pending through an explicit handback phase. The same
owner, graph binding, target properties, physical support and endpoint must
survive an uncomposed native submission. Fresh successor physics then establishes
at least50ms of persistence. Missing native return, composition, changed owners,
properties, physical state or clocks cannot report restoration. Duplicate jobs
do not advance physics or extend the first1000ms cleanup deadline. A restored
source that still owns an earlier stance remains a separate retained result.

Strict compilation and ASan/UBSan each pass362296 checks. Normal idle OFF still
passes for both preferred stances, both directions and30/60/120Hz. Exactly28
deliberately delayed30Hz action cases now exhaust the original deadline after
entering handback and report unavailable; they previously borrowed composed time.
Whole-Push OFF compatibility remains unqualified because observed native Push
can outlast this cleanup bound. No native operation, interpretation capability or
production RT availability is added.

The frozen1b24ec60 diagnostic passed full Windows integration (138 tests),
Windows preflight (150), targeted tests (60) and Linux integration (57).
Subsequent contact-order and endpoint-placement changes passed150 Windows
preflight and60 targeted tests atff076257. This later handback correction passed 150 Windows preflight and 60 targeted
tests at db0f1368; exact-candidate native acceptance remains pending. Core hardware
and packaging remain independent.


### S45 condition handoff interruption

The exact 1b24ec60 diagnostic completed one bounded session. The frozen checker
confirms the forward physical exchange at job 16: signed left/right foot lead
relative to world travel changes from -0.344032m to +0.313624m at 3.783882m/s.
The physical board longitudinal axis and travel remain aligned. Preferred Goofy,
animation mirroring, board-backwards publication and relative input interpretation
remain separate observations; this is not downstream gameplay acceptance.

The conditional destination push made no input writes. Its native prerequisite
reported READY at job 19, but the next input-readiness check observed age 103ms
against the unchanged 100ms bound. Context readiness and owner identity still
matched, and the worker neutralized and cancelled. There is no whole-Push
interval, observed inverse source, second commitment or verified handback in
this capture. All 5112 log rows, 173 external samples and unknown/unattributed
records are retained. S44's measured physical exchange, whole-Push acceleration
from 3.784 to 6.105m/s and coherent board/travel remain independent positive
evidence, not a result borrowed by S45.

Route C remains preferred: reuse the authored push-transition clip with verified
native pose, graph and paired-property ownership. The next implementation step
addresses the neutral readiness handoff without weakening freshness or extending
the original deadline; a refreshed handoff must revalidate its native condition.
The existing compiled diagnostic can then answer the still-missing post-Push
inverse question. Production RT, both preferred stances and directions, repeated
toggles, downstream native tricks and uncomposed OFF restoration remain pending.

The game closed normally and exact baseline 7c2cd257 was restored. Preferences,
installation files, score assets and plugin metadata matched the preflight;
all 254 prior rollback sets plus the new 255th were preserved. The Switch lease
was revoked and returned to Core before its deadline. No repeat was attempted;
Core retains hardware priority.


### Fresh neutral condition handoff

The existing lab input journal now holds the controller neutral while refreshing
stale readiness. A READY native condition cannot survive that wait: the predicate
must run again within the original phase deadline. Rejected READY observations
are retained, rereads are bounded, and the final writer still requires readiness
at most 100ms old. Neutralization time counts against the original condition
budget rather than creating a new deadline.

The actual session/replay regression first reproduced S45's zero-write failure.
All 62 robot tests and 100 conditioned-input caller tests pass after the change.
Negative controls cover a changed native condition, owner changes, failed or
stale observers, backwards clocks, capture failure, exhausted phase/session
budgets and repeated stale results. These are transport checks, not native stance
or gameplay acceptance. The next private capture also needs fresh native-job
correlation; readiness refresh alone cannot authorize an old pose record.


The private push prerequisite also rejects six reproduced false READY cases:
unchanged cached job, foreign epoch, released live owner, absent current ground,
reversed current travel and current whole-Push. It now indexes one immutable log
prefix, requires matching current-job graph/pose/support/action witnesses, and
compares them with a separately fresh live sample. A revalidated READY requires
a newer native job. Native and host clocks remain distinct; no atomic cross-clock
join is inferred. Unknown and foreign records remain in the capture.

The helper passes 21 replay tests with 49 subtests against retained S44/S45
inputs. Five assembled-callback tests cover full-sample brackets, predicate
computation time, refusal and deadlines. The next preparation passes 387 checks,
including every known rollback entry and full-width process bindings. Removing
only unreferenced score/UI definitions brings this private worker below the
unchanged loader cap. The original oversized revision remains preserved.

These changes reuse the already verified 1b24ec60 binary. No runtime compilation
or automatic deployment is needed for this host-only correction. Core has the
hardware; a fresh later closure and exclusive release are required for the one
prepared follow-up. Production RT remains unavailable pending native acceptance.


### Grounded action at the production commitment boundary
The production animation path previously withdrew its already adopted pose owner
when a grounded native action appeared between graph/paired commitment and the
first destination successor. The original commitment remained published. The
focused regression reproduces this with unchanged owner, graph and properties;
it is distinct from the development diagnostic's explicit stop.

Committed continuation now preserves its existing guarded owner through that
grounded action. A pending cancellation retains its first timestamp and whether
OFF has promoted its target. Manual cancellation returns to this request's prior
stance; OFF targets the original native convention. Input-first cancellation
cannot start an inverse from the cached pre-action endpoint. Action-held or
action-clear but unsettled feet cannot certify destination exit or start a return.
Fresh idle physical persistence is still required within the existing 1000ms
cleanup limit. Expiry reports unavailable while containing only the existing
owner, and cannot resume a return later.

The native profile, graph, original physics, support and destination convention
checks remain in force. This change does not qualify a moved post-push convention,
airborne recovery or downstream consumers. S44's changed motion target is not
physical board heading, but its post-Push stable convention was observed after
owned composition ended; that evidence cannot relax production interpretation.
The frozen 1b24ec60 push/observed-inverse experiment and Core candidate are unchanged.
Focused strict and ASan/UBSan runs each pass 392936 checks, including 144 new
cases across both preferred stances, both directions and 30/60/120Hz. Windows
run 47504059305 passes all 150 preflight and 60 targeted tests for 61c0cb12.
Production RT remains unavailable and exact-candidate native acceptance is pending.


### Outer graph continuity across a native launch

The existing nearest launch-parent observation does not establish whether the
outer on-board StateFlow keeps the node, child and inherited evaluation basis
borrowed by the stance owner. The retained source hierarchy places launch below
that graph, but static ancestry cannot prove runtime continuity. Before adding
an enabled-mode consumer fixture, the existing development-only producer wrapper
now records this exact graph on both sides of its original evaluation.

The bounded rows preserve the actual return value, full owner and property-view
identity, graph and child bindings, inherited mirroring and the original cleanup
physics receipt. Repeated reads must agree with each other and the initial graph.
Read completion independently bounds physics freshness and the fixed capture
window. Unknown or foreign views, owner changes, late returns, unpaired callbacks
and dropped rows remain explicit. No native write, hook, address, input operation
or production authority is added.

The actual adapter fixture passes 1104 strict sanitizer checks, including changed
node/child/basis, torn reads, lost ownership, expired receipts and bounded drains.
The private checker separately accounts for callback and inter-callback changes.
These synthetic checks do not establish native graph continuity, an Ollie,
physical support or safe ownership transfer. The next native reference must join
the original input and authenticated launch evidence without treating a state
number as action identity. Windows found a fixture-only shadowed name; its
correction in c1a377ce passes all 60 targeted tests in run 47506771461, including
the actual producer adapter. No runtime DLL was built or deployed.

The already frozen push/observed-inverse trial still uses 1b24ec60 and remains
first in the Switch queue after Core's exclusive release. A later recorder DLL
build is deferred until its specific native experiment is needed. Core's
owner-playtest candidate receives no unverified Switch functionality.

### S45 repeated native source with expired host readiness

The coordinated second attempt used the same verified 1b24ec60 diagnostic and
the frozen neutral-revalidation protocol. Forward physical exchange is again
verified at job 16: signed foot lead along travel changes from -0.343623m to
+0.313621m at 3.77507m/s. Owned composition persists through job 125, with
coherent physical board/travel direction. This capture contains no destination
Push acceleration; S44's separate positive acceleration evidence remains intact.

Four native READY observations at jobs 17, 18, 21 and 24 failed the unchanged
host readiness bound at ages 120, 124, 137 and 145ms. Native source receipts were
current at their own completion; their clocks remain distinct from the host
readiness observation. The subsequent native recheck reached elapsed step 22
against the existing limit of 18 and refused. Destination input_sent and
input_may_have_been_sent are both false, with no delivered destination input.
The capture's top-level input_sent refers to its earlier stock approach.

All 5660 log rows, 181 external observations and 506 unknown records are retained;
native dropped count is zero. No Push, inverse, second commitment or postwithdraw
handback is established. Route C remains selected, and production RT and
downstream gameplay remain unavailable. No native timing limit is relaxed and
no retry was made. Normal close and exact stock restoration completed in 576s,
preserving all 258 prior rollback sets plus the new 259th, exact preferences,
files and plugin metadata. Core independently accepted the hardware return.
This installation restoration does not establish in-game OFF handback.

Source inspection identifies redundant process-command reads in the host
readiness scan. An offline actual-wrapper replay reproduces repeated stale
handoffs with a slow scan and current native predicate. The capture does not
measure individual scan durations, so scan cost versus scheduling contention
remains unseparated. The selected correction reduces discovery work while
retaining the check-start timestamp, 100ms freshness, complete compositor
uniqueness proof, original phase deadline and fresh native revalidation.


The corrected discovery path passes 168 focused tests (68 robot and 100 existing
conditioned callers). Its actual-wrapper model reduces command-line reads from
100 to 2 while still reading all 100 ownership and comm records and the
compositor handler. Under the same modeled read costs, the old function rejects
four READY results without a write; the corrected function admits the first
READY with one write. These costs are a model, not Deck measurements. Negative
controls retain refusal for ambiguous compositors, missing required facts,
false game hints and stale evidence. After a positive game argv witness,
unrelated noncompositor argv is no longer needed and cannot veto readiness.
All other production definitions in the host robot remain unchanged.

### S51 original cancellation clock reaches the native adapter

The coordinator had the first cancellation time, but three calls omitted it
when entering the native adapter. The adapter's fallback clock could therefore
start cleanup later. Initial cancellation and retained-pose withdrawal now
forward their original time; escalation forwards the existing cleanup start.
No ownership, admission or cleanup limit changes.

The regression fails with the prior header. The corrected production coordinator
passes 6561 strict and sanitizer checks, including both preferred and relative
stances, delayed adapter entry, duplicate withdrawal and OFF/menu/owner-change
escalation at 8/16/33ms intervals. Existing animation integration passes 392936
sanitizer checks; all 28 bounded OFF-unavailable cases remain unavailable.
Windows targeted run 47517835468 passes all 60 tests on 5b6444dd, including
stance input and animation. No runtime DLL was built. Production RT remains
unavailable; native inverse, downstream interpretation and in-game OFF acceptance
are still required.

### S50 commit-frame admission refusal

The corrected host scan reached the successful native commitment itself: job 16,
original physics step 3216 at native time 2888782164. The helper required a newer
step and incorrectly classified the matching commit frame as a terminal refusal.
Job 17 later supplied owned physics step 3217 at 2888782212. That later log cannot
retroactively authorize the failed input.

Forward physical exchange again passes: signed foot lead along travel changes
from -0.3441m to +0.3136m. Jobs 16 through 107 retain owned composition and coherent
board/travel direction, with minimum cosine 0.999999993. All 212 known action rows
are idle. Destination input_sent and input_may_have_been_sent are false, with no
delivered writes; the top-level input flag belongs to the earlier stock approach.
No Push acceleration, inverse, second commitment or uncomposed restoration is
established by this capture. Prior positive S44 Push evidence is preserved.

All 4911 log rows, 178 external samples and 434 unknown records are retained.
The original rejected callback's external sample and read brackets were not saved.
Separately retained samples bracket its completion and may support qualified
offline replay, not an atomic reconstruction of that callback.

No retry followed. Normal close and exact stock restoration completed in 533s,
preserving all 260 prior rollback sets plus the new 261st, exact files, preferences,
score pack and plugin metadata. This installation return does not establish
in-game OFF restoration. Core resumes hardware priority. The next host correction
must wait on the exact committing step while keeping newer-step admission and
all ownership, physical support, freshness and original deadline requirements.

The scoped private admission correction passes 29 tests, also exercised against
the exact assembled worker class. A commit-frame WAIT occurs only after the
existing native and external owner, target-state, contact, action, geometry and
freshness guards pass. Only a newer step can produce READY; repeated pending
frames do not consume a READY watermark or extend the deadline. The retained
earlier external sample with an unpublished relative-stance value still rejects.
Qualified replay uses separately collected samples and synthetic read brackets;
it does not establish delivery or a historical atomic join. The next worker
retains the same runtime, physical inputs and all timing limits.
